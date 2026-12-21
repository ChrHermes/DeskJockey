#pragma once
static const char DJ_SETUP_PAGE[] PROGMEM=R"HTML(<!doctype html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>DeskJockey · Einrichtung</title><style>
:root{color-scheme:dark;font:16px system-ui;background:#111923;color:#edf2f7}body{max-width:760px;margin:32px auto;padding:0 20px}header{border-bottom:2px solid #6faeaa;padding-bottom:18px}h1{font-size:30px;margin:0}small,.hint{color:#b4c3ce}section{background:#1c2834;border:1px solid #344757;border-radius:12px;padding:20px;margin:18px 0}label{display:block;margin:12px 0 5px}input,select,textarea,button{box-sizing:border-box;font:inherit;border:1px solid #657886;border-radius:6px;padding:10px;width:100%;background:#101a24;color:inherit}button{background:#a9d6cb;color:#102222;cursor:pointer;margin-top:12px;font-weight:650}button.secondary{background:#2b3d4d;color:#eef3f8}button:disabled{opacity:.5;cursor:wait}.row{display:flex;gap:12px}.row>*{flex:1}code{font:26px ui-monospace;letter-spacing:3px;display:block;margin:15px 0}a{color:#bce6dd}pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:13px}.hidden{display:none}.error{color:#ffd4a5}footer{margin:28px 0;color:#9daeba}summary{cursor:pointer}
.profiles{display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:12px}.profile{padding:14px;border:1px solid #425366;border-radius:10px;overflow-wrap:anywhere}.profile.active{background:#183937;border-color:#85cbb4}.profile small{display:block;color:#a9d6cb;margin-bottom:6px}details{margin-top:20px}summary{font-weight:600}h2{margin-top:0}#workResult{overflow-wrap:anywhere}button:disabled{cursor:default}
</style><header><small>DJ-28 · Lokale Einrichtung</small><h1>DeskJockey</h1><p>Dein Schreibtisch. Deine Anzeige.</p></header>
<p id="notice" role="status">Verbindung zum Gerät …</p>
<section id="pair" class="hidden"><h2>Am Gerät freigeben</h2><p>Öffne „Web-Setup“ oder beim WLAN-Wechsel „Weiter“ auf dem Display und gib die dort angezeigte PIN ein.</p><form id="pairForm"><label for="pin">Einrichtungs-PIN</label><input id="pin" inputmode="numeric" autocomplete="one-time-code" maxlength="6" required><button>Verbinden</button></form></section>
<main id="admin" class="hidden"><section><h2>WLAN</h2><p id="status"></p>
<div class="profiles">
<div class="profile" id="homeCard"><small>Primär / Privat</small><strong id="homeName"></strong></div>
<div class="profile" id="workCard"><small>Sekundär / Arbeit</small><strong id="workName"></strong></div>
</div>
<form id="workForm"><h3>Sekundär / Arbeit einrichten</h3>
<p class="hint">Du kannst das Arbeitsnetz schon zu Hause hinterlegen. Die aktuelle Verbindung und dein Konto bleiben erhalten. Ist Privat beim Start nicht erreichbar, versucht DeskJockey nach 16 Sekunden das Arbeitsnetz.</p>
<label for="workSsid">WLAN-Name · 2,4 GHz</label><input id="workSsid" autocomplete="off" autocapitalize="none" spellcheck="false" maxlength="32" required>
<label for="workPassword">WLAN-Passwort</label><input id="workPassword" type="password" autocomplete="new-password" minlength="8" maxlength="63" required>
<button id="saveWork">Arbeitsnetz speichern</button>
<button id="joinWork" class="secondary hidden">Speichern und jetzt verbinden</button>
<p id="workResult" role="status"></p></form>
<details id="homeDetails"><summary>Primär / Privat ändern</summary><form id="wifiForm"><label for="ssid">WLAN-Name · 2,4 GHz</label><input id="ssid" autocomplete="off" maxlength="32" required><label for="password">WLAN-Passwort</label><input id="password" type="password" autocomplete="new-password" minlength="8" maxlength="63" required>
<p class="hint">Dein Konto bleibt angemeldet. Beim Verbinden wird das private Netz geprüft und die aktuelle Verbindung unterbrochen. Das Arbeitsnetz bleibt gespeichert.</p>
<button>Privates WLAN verbinden</button>
<details><summary>Erweitert · Kontoanzeige und Datenquelle</summary><label for="label">Kontobezeichnung auf dem Display</label><input id="label" value="Arbeit" maxlength="32"><label for="mode">Datenquelle</label><select id="mode"><option value="direct">Direkt · experimentell · ohne Bridge</option><option value="bridge">Bridge · HTTPS</option></select><p class="hint">Der Direktmodus nutzt das Codex-Protokoll 0.179.0 und interne Usage-Routen. Das Gerät speichert die Anmeldung verschlüsselt. Ein Wechsel zwischen Direkt und Bridge entfernt die lokale Anmeldung. Fokus und Bedienung laufen unabhängig vom Internet weiter.</p><details><summary>Optionale Bridge-Verbindung</summary><label>HTTPS-Basisadresse<input id="bridge_url" placeholder="https://bridge.example.invalid"></label><label>Individuelles Geräte-Secret<input id="bridge_token" type="password" autocomplete="new-password"></label><label>Eigene vertrauenswürdige CA · PEM<textarea id="bridge_ca" rows="3"></textarea></label></details><button id="providerSave">WLAN und Datenquelle speichern</button></details></form></details></section>
<section><h2>Codex-Konto</h2><p id="account"></p><p>Die Anmeldung erfolgt auf der offiziellen OpenAI-Seite. DeskJockey fragt kein ChatGPT-Passwort ab.</p><p>Am Display „QR-Code anzeigen“ wählen oder hier starten. Eine neue Anmeldung ersetzt das bisherige Konto.</p><div class="row"><button id="login">Gerätecode-Anmeldung starten</button></div><div id="device" class="hidden"><p>Öffne die offizielle Anmeldeseite und gib diesen kurzlebigen Code ein:</p><code id="code"></code><a href="https://auth.openai.com/codex/device" target="_blank" rel="noopener noreferrer">Offizielle OpenAI-Geräteanmeldung öffnen ↗</a><p class="hint" id="expires"></p></div><button id="logout" class="secondary">Auf diesem Gerät abmelden</button><button id="refresh" class="secondary">Kontowerte aktualisieren</button><pre id="values"></pre></section></main><footer>DeskJockey · DJ-28 · Lokale HTTPS-Einrichtung<br>Keine Einlösung von Reset-Guthaben, keine Käufe, keine Modellanfragen.</footer>
<script>
let initialized=false;
let csrf='',poll=null,queue=Promise.resolve(),acting=false,failures=0,loginAllowed=false;
const $=id=>document.getElementById(id);
const say=(t,error=false)=>{$('notice').textContent=t;$('notice').className=error?'error':''};
// One in-flight request per page, including button actions. Poll only after
// completion, never on a fixed interval that overlaps a slow TLS handshake.
function call(path,body){
 const run=async()=>{const controller=new AbortController();const timeout=setTimeout(()=>controller.abort(),20000);
 try{let r=await fetch(path,{method:body?'POST':'GET',headers:body?{'Content-Type':'application/json','X-DeskJockey-CSRF':csrf}:{},body:body?JSON.stringify(body):undefined,cache:'no-store',signal:controller.signal});let d=await r.json();if(!r.ok){const e=Error(d.error||'Anfrage nicht möglich');e.status=r.status;throw e;}return d;}
 catch(e){if(!e.status){const x=Error('Verbindung zum Gerät unterbrochen. Der Status wird erneut geprüft.');x.transport=true;throw x;}throw e;}
 finally{clearTimeout(timeout);}};
 const result=queue.then(run,run);queue=result.catch(()=>{});return result;
}
function schedule(){clearTimeout(poll);if(!acting)poll=setTimeout(state,Math.min(30000,5000*Math.pow(2,Math.min(failures,3))));}
async function state(){try{const d=await call('/api/state');failures=0;csrf=d.csrf;$('pair').classList.add('hidden');$('admin').classList.remove('hidden');$('status').textContent=(d.wifi?'Verbunden mit '+d.ssid:'WLAN noch nicht verbunden')+(d.clock?' · Uhr synchron':' · Uhr wird synchronisiert');$('account').textContent=d.message;loginAllowed=d.wifi&&d.clock&&d.login!=='pending'&&d.login!=='starting'&&d.mode==='direct';$('login').disabled=acting||!loginAllowed;$('device').classList.toggle('hidden',d.login!=='pending');$('code').textContent=d.user_code||'';$('expires').textContent=d.remaining?('Noch bis zu '+Math.ceil(d.remaining/60)+' Minuten gültig.'):'';$('values').textContent=d.snapshot&&d.snapshot.codex?JSON.stringify(d.snapshot.codex,null,2):'Noch keine aktuellen Kontowerte.';say(d.testing?'WLAN wird geprüft …':d.wifi_failed?'Verbindung fehlgeschlagen. Prüfe WLAN-Name und Passwort. Dein bisheriges WLAN bleibt gespeichert.':d.message,!!d.wifi_failed);
$('homeName').textContent=d.primary||'Nicht eingerichtet';
$('workName').textContent=d.secondary||'Nicht eingerichtet';
$('homeCard').classList.toggle('active',!!d.wifi&&d.ssid===d.primary);
$('workCard').classList.toggle('active',!!d.wifi&&d.ssid===d.secondary);
$('workForm').classList.toggle('hidden',!d.primary);
$('joinWork').classList.toggle('hidden',!d.ap);
if(!initialized){$('homeDetails').open=!d.primary;$('workSsid').value=d.secondary||'';$('mode').value=d.mode;$('label').value=d.label||'Arbeit';initialized=true;}}
 catch(e){if(e.status===403){csrf='';$('pair').classList.remove('hidden');$('admin').classList.add('hidden');say('Gerät am Display freigeben.');}else{failures++;say('Verbindung zum Gerät unterbrochen. Bei einem WLAN-Wechsel am Display fortfahren. Der Status wird erneut geprüft.',true);}}
 finally{schedule();}}
async function action(work){if(acting)return;acting=true;clearTimeout(poll);const buttons=[...document.querySelectorAll('button')];const disabled=buttons.map(b=>b.disabled);buttons.forEach(b=>b.disabled=true);
 try{await work();}catch(e){say(e.message+(e.transport?' Die Aktion wird nicht automatisch wiederholt.':''),true);}
 finally{buttons.forEach((b,i)=>b.disabled=disabled[i]);acting=false;$('login').disabled=!loginAllowed;schedule();}}
$('pairForm').onsubmit=e=>{e.preventDefault();action(async()=>{await call('/api/pair',{pin:$('pin').value});$('pin').value='';await state();});};
$('workForm').onsubmit=e=>{
  e.preventDefault();
  const join=e.submitter===$('joinWork');
  action(async()=>{
    const ssid=$('workSsid').value;
    $('workResult').textContent='';
    const data=await call('/api/config',{wifi_only:true,slot:'secondary',save_only:!join,ssid,password:$('workPassword').value});
    $('workPassword').value='';
    if(join){say('Arbeitsnetz wird geprüft. Weiter am Display.');return;}
    if(!data.saved)throw Error('Speichern wurde nicht bestätigt.');
    $('workName').textContent=ssid;
    $('workResult').textContent='Arbeitsnetz gespeichert. Die Zugangsdaten werden erst beim Verbindungsversuch geprüft.';
  });
};
$('wifiForm').onsubmit=e=>{e.preventDefault();action(async()=>{const advanced=e.submitter===$('providerSave');
const ids=advanced?['ssid','password','label','mode','bridge_url','bridge_token','bridge_ca']:['ssid','password'];
let body={slot:'primary',wifi_only:!advanced};for(const id of ids)body[id]=$(id).value;await call('/api/config',body);$('password').value='';$('bridge_token').value='';say('DeskJockey prüft das WLAN. Bei Erfolg endet das Setup-WLAN. Die Verbindung zu dieser Seite kann abbrechen. Weiter am Display.');});};
for(const name of ['login','logout','refresh'])$(name).onclick=()=>action(async()=>{await call('/api/'+name,{});await state();});
state();
</script></html>)HTML";
