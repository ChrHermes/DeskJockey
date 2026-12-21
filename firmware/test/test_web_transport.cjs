// Exercise the actual embedded page under delayed and failed fetches.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const html = fs.readFileSync('firmware/include/net/web_page.h', 'utf8');
const source = html.split('<script>')[1].split('</script>')[0];
const elements = new Map();
const element = id => {
  if (!elements.has(id)) elements.set(id, {
    value: '', disabled: false, textContent: '', className: '',
    classList: {add() {}, remove() {}, toggle() {}}
  });
  return elements.get(id);
};
const buttons = ['login', 'logout', 'refresh'].map(element);
let active = 0, maximum = 0, timerId = 0;
const waiting = [], timers = new Map(), requests = [];
const state = {csrf: 'test-only', wifi: true, clock: true, mode: 'direct',
  primary:'Home', secondary:'Office', login: 'connected', message: 'Live-Daten aktuell', snapshot: {codex: {}}};
const context = vm.createContext({
  document: {getElementById: element, querySelectorAll: () => buttons,
    activeElement: {matches: () => false}},
  AbortController,
  setTimeout: (fn, delay) => {const id = ++timerId; timers.set(id, {fn, delay}); return id;},
  clearTimeout: id => timers.delete(id),
  fetch: (path, options) => {
    requests.push({path, method: options.method, body: options.body}); maximum = Math.max(maximum, ++active);
    return new Promise((resolve, reject) => waiting.push({
      ok: () => {active--; resolve({ok: true, json: async () => state});},
      fail: () => {active--; reject(new TypeError('Failed to fetch'));}
    }));
  }
});
const tick = () => new Promise(resolve => setImmediate(resolve));
(async () => {
  vm.runInContext(source, context);
  await tick();
  assert.equal(active, 1);
  assert.equal([...timers.values()].filter(t => t.delay === 5000).length, 0);
  // An action while status is still in flight must wait, not open another TLS connection.
  const action = vm.runInContext("call('/api/refresh', {})", context);
  await tick(); assert.equal(active, 1); assert.equal(waiting.length, 1);
  waiting.shift().ok(); await tick();
  assert.equal(active, 1); waiting.shift().ok(); await action;
  assert.equal(maximum, 1);
  // A mutation with an unknown transport outcome is never automatically replayed.
  const click = buttons[0].onclick(); await tick();
  const count = requests.length;
  waiting.shift().fail(); await click; await tick();
  assert.equal(requests.length, count);
  assert.match(element('notice').textContent, /nicht automatisch wiederholt/);
  assert.equal(active, 0);
  assert([...timers.values()].some(t => t.delay === 5000));
  assert.equal(element('homeName').textContent, 'Home');
  assert.equal(element('workName').textContent, 'Office');
  element('workSsid').value = 'New office';
  element('workPassword').value = 'test-only';
  const save = () => element('workForm').onsubmit({preventDefault() {}, submitter:element('saveWork')});
  save(); await tick();
  assert.equal(requests.at(-1).path, '/api/config');
  assert.deepEqual(JSON.parse(requests.at(-1).body),
    {slot:'secondary', wifi_only:true, save_only:true, ssid:'New office', password:'test-only'});
  waiting.shift().ok(); await tick();
  assert.equal(element('workName').textContent, 'Office');
  assert.match(element('notice').textContent, /nicht bestätigt/);
  state.saved = true;
  element('workPassword').value = 'test-only';
  save(); await tick(); waiting.shift().ok(); await tick();
  assert.equal(element('workName').textContent, 'New office');
  assert.equal(element('workPassword').value, '');
  assert.equal(element('homeName').textContent, 'Home');
  element('ssid').value = 'Travel';
  element('password').value = 'test-only';
  element('mode').value = 'bridge';
  element('wifiForm').onsubmit({preventDefault() {}});
  await tick();
  assert.equal(requests.at(-1).path, '/api/config');
  assert.deepEqual(JSON.parse(requests.at(-1).body),
    {slot:'primary', ssid: 'Travel', password: 'test-only', wifi_only: true});
  waiting.shift().ok(); await tick();
  assert.equal(element('password').value, '');
  state.ssid = 'Home';
  state.wifi_failed = true;
  const check = vm.runInContext('state()', context);
  await tick(); waiting.shift().ok(); await check;
  assert.equal(element('ssid').value, 'Travel');
  assert.match(element('notice').textContent, /fehlgeschlagen/);
  console.log('DeskJockey web transport: serialized fetch, completion-based poll, no mutation replay OK');
})().catch(error => {console.error(error); process.exitCode = 1;});
