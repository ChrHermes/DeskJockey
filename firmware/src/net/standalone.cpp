#ifdef DJ_STANDALONE
#include "net/standalone.h"
#include "device_secrets.local.h"
#include "net/auth_poll.h"
#include "net/wifi_profiles.h"
#include "net/usage_poll.h"
#include "net/direct_mapping.h"
#include "net/trusted_roots.h"
#include "net/provider_roots.h"
#include "net/web_page.h"
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <esp_https_server.h>
#include <esp_heap_caps.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <esp_tls.h>
#include <mbedtls/base64.h>
#include "net/session_store.h"
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
namespace deskjockey {
namespace {
const char *CLIENT =
    "app_EMoamEEZ73f0CkXaXp7hrann"; // public Codex 0.179.0 OAuth client
const char *AUTH = "https://auth.openai.com";
const char *USAGE = "https://chatgpt.com/backend-api/wham/usage";
const char *RESETS =
    "https://chatgpt.com/backend-api/wham/rate-limit-reset-credits";
SemaphoreHandle_t mutex;
PublishSnapshot publish;
SetupView view;
WifiProfiles profiles;
httpd_handle_t server = nullptr;
String adminSession, csrf;
uint32_t pairedUntil = 0, setupUntil = 0;
uint32_t pairWindow = 0;
int pairAttempts = 0;
std::atomic<int> command{0};
std::atomic<bool> loggedOut{false};
String pendingConfig, cacheJson, loginCode, loginId, accessToken, refreshToken,
    accountId;
String pendingCredentials, acceptedTransfer;
String ssid, password, mode = "direct", label = "Arbeit", bridgeUrl,
                       bridgeToken, bridgeCA;
String loginState = "signed_out", message = "WLAN einrichten";
uint32_t loginStarted = 0, nextAuth = 0, authInterval = 5000, nextPoll = 0,
         backoff = USAGE_INTERVAL_MS, lastManual = 0, blockedUntil = 0,
         lastMaintenance = 0, retryAfterMs = 0;
int64_t accessExpiry = 0, refreshedExpiry = -1;
std::atomic<bool> busyLogin{false};
bool mdns = false;
std::atomic<int> disconnectReason{0};
std::atomic<bool> setupClientReady{false};
uint32_t disconnectedSince = 0, lastReconnect = 0;
class Guard {
public:
  Guard() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(mutex); }
};
String randomHex(int bytes) {
  String s;
  for (int i = 0; i < bytes; i++) {
    char b[3];
    snprintf(b, 3, "%02x", uint8_t(esp_random()));
    s += b;
  }
  return s;
}
bool equal(const String &a, const String &b) {
  if (a.length() != b.length())
    return false;
  uint8_t n = 0;
  for (size_t i = 0; i < a.length(); i++)
    n |= a[i] ^ b[i];
  return n == 0;
}
bool active(uint32_t deadline) {
  return deadline && int32_t(deadline - millis()) > 0;
}
void uiMessage(const String &state, const String &text) {
  Guard g;
  loginState = state;
  message = text;
  view.state = text;
}
void emit(const String &json, bool failed = false) {
  bool liveData, hasLimits;
  {
    JsonDocument diagnostic;
    liveData = !deserializeJson(diagnostic, json) &&
               diagnostic["source"] == "live" &&
               diagnostic["connection"]["state"] == "ok" &&
               diagnostic["codex"].is<JsonObjectConst>();
    hasLimits = liveData && hasLiveLimits(diagnostic.as<JsonVariantConst>());
  }
  {
    Guard g;
    cacheJson = json;
    view.liveData = liveData;
    view.hasLimits = hasLimits;
    if (hasLimits && mode == "direct" && view.authenticated)
      ++view.directReads;
  }
  publish(json, failed);
}
void empty(const char *state) {
  String displayLabel;
  {
    Guard g;
    displayLabel = label;
  }
  JsonDocument d;
  d["schema_version"] = 1;
  d["source"] = "live";
  d["account"]["id"] = "work";
  d["account"]["label"] = displayLabel;
  d["account"]["plan"] = nullptr;
  d["connection"]["state"] = state;
  d["connection"]["fetched_at"] = nullptr;
  d["codex"] = nullptr;
  d["calendar"]["state"] = "disabled";
  d["calendar"]["events"].to<JsonArray>();
  String s;
  serializeJson(d, s);
  emit(s);
}
void stale(const char *state) {
  String old;
  {
    Guard g;
    old = cacheJson;
  }
  JsonDocument d;
  if (deserializeJson(d, old)) {
    empty(state);
    return;
  }
  d["connection"]["state"] = state;
  String s;
  serializeJson(d, s);
  emit(s, true);
}
void wipe(String &s) {
  for (size_t i = 0; i < s.length(); i++)
    s.setCharAt(i, 0);
  s = "";
}
void clearAuth() {
  bool removed = sessionStore::erase();
  wipe(accessToken);
  wipe(refreshToken);
  wipe(accountId);
  {
    Guard g;
    wipe(pendingCredentials);
    wipe(acceptedTransfer);
    wipe(loginCode);
    wipe(loginId);
  }
  busyLogin = false;
  accessExpiry = 0;
  {
    Guard g;
    view.authenticated = view.restoring = view.saved = false;
    view.storageError = !removed;
    view.hasLimits = view.liveData = false;
  }
  empty("auth_required");
}
String escape(const String &s) {
  String out;
  for (size_t i = 0; i < s.length(); i++) {
    unsigned char c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
      out += char(c);
    else {
      char hex[4];
      snprintf(hex, 4, "%%%02X", c);
      out += hex;
    }
  }
  return out;
}
class LimitedSink : public Stream {
public:
  String value;
  size_t limit;
  explicit LimitedSink(size_t n) : limit(n) {}
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *p, size_t n) override {
    if (value.length() + n > limit)
      return 0;
    return value.concat((const char *)p, n) ? n : 0;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};
// The only direct remote routes; no consumption, purchase, model or thread
// route.
int request(const String &url, const String &body, String &response,
            bool bearer = false, bool form = false, bool bridge = false) {
  bool allowed =
      bridge ? url == bridgeUrl + "/api/v1/snapshot"
             : url == String(AUTH) + "/api/accounts/deviceauth/usercode" ||
                   url == String(AUTH) + "/api/accounts/deviceauth/token" ||
                   url == String(AUTH) + "/oauth/token" || url == USAGE ||
                   url == RESETS;
  if (!allowed || !url.startsWith("https://") || time(nullptr) < 1700000000)
    return -1;
  Serial.printf("DeskJockey transport stage=init stack_free=%u heap8=%u\n",
                uxTaskGetStackHighWaterMark(nullptr),
                heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  uint32_t started = millis();
  WiFiClientSecure client;
  if (bridge && bridgeCA.length())
    client.setCACert(bridgeCA.c_str());
  else if (bridge)
    client.setCACertBundle(DJ_TRUSTED_ROOTS);
  else
    client.setCACert(DJ_PROVIDER_CA_PEM);
  Serial.printf("DeskJockey transport stage=trust-ready stack_free=%u\n",
                uxTaskGetStackHighWaterMark(nullptr));
  client.setHandshakeTimeout(30);
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.setUserAgent("DeskJockey DJ-28/0.2 direct-experimental");
  if (!http.begin(client, url))
    return -1;
  if (bearer) {
    http.addHeader("Authorization",
                   String("Bearer ") + (bridge ? bridgeToken : accessToken));
    if (!bridge)
      http.addHeader("ChatGPT-Account-Id", accountId);
  }
  const char *collected[] = {"Retry-After"};
  http.collectHeaders(collected, 1);
  retryAfterMs = 0;
  http.addHeader("Accept", "application/json");
  int code;
  Serial.printf("DeskJockey transport stage=send stack_free=%u\n",
                uxTaskGetStackHighWaterMark(nullptr));
  if (body.length()) {
    http.addHeader("Content-Type", form ? "application/x-www-form-urlencoded"
                                        : "application/json");
    code = http.POST(body);
  } else
    code = http.GET();
  String retry = http.header("Retry-After");
  if (retry.length() && retry.toInt() > 0)
    retryAfterMs = min(uint32_t(retry.toInt()), uint32_t(86400)) * 1000;
  LimitedSink sink(24576);
  if (code > 0) {
    if (http.getSize() > 24576 || http.writeToStream(&sink) < 0)
      code = -2;
    else
      response = std::move(sink.value);
  }
  char tlsErrorText[64];
  // Arduino 2.x can retain a positive socket/result value in lastError().
  // Positive HTTP results already prove that TLS completed successfully.
  int tlsError = code > 0 ? 0 : client.lastError(tlsErrorText, sizeof(tlsErrorText));
  if (tlsError > 0)
    tlsError = 0;
  http.end();
  Serial.printf("DeskJockey transport stage=done status=%d tls_error=%d elapsed_ms=%u stack_free=%u\n",
                code, tlsError, uint32_t(millis() - started),
                uxTaskGetStackHighWaterMark(nullptr));
  {
    Guard g;
    view.serviceStatus = code;
  }
  return code;
}
bool decodeClaims(const String &jwt, JsonDocument &out) {
  int a = jwt.indexOf('.'), b = jwt.indexOf('.', a + 1);
  if (a < 1 || b <= a || b - a > 12000)
    return false;
  String part = jwt.substring(a + 1, b);
  part.replace('-', '+');
  part.replace('_', '/');
  while (part.length() % 4)
    part += '=';
  std::vector<unsigned char> decoded(part.length() + 1);
  size_t n = 0;
  if (mbedtls_base64_decode(decoded.data(), decoded.size(), &n,
                            (const unsigned char *)part.c_str(), part.length()))
    return false;
  return !deserializeJson(out, decoded.data(), n);
}
bool receiveTokens(JsonVariantConst token) {
  const char *at = token["access_token"] | "";
  if (!strlen(at) || strlen(at) > 12000)
    return false;
  JsonDocument claims;
  if (!decodeClaims(token["id_token"].is<const char *>()
                        ? String(token["id_token"].as<const char *>())
                        : String(at),
                    claims))
    return false;
  JsonVariantConst auth = claims["https://api.openai.com/auth"];
  // Never derive an alternative authority or route from unverified JWT
  // metadata.
  if (auth["chatgpt_account_is_fedramp"] == true)
    return false;
  String id = auth["chatgpt_account_id"] | "";
  if (!id.length())
    id = accountId;
  if (!id.length() || id.length() > 128)
    return false;
  if (accountId.length() && id != accountId)
    return false;
  if (loggedOut)
    return false;
  accessToken = at;
  accountId = id;
  if (token["refresh_token"].is<const char *>())
    refreshToken = token["refresh_token"].as<String>();
  bool saved = sessionStore::save(accountId, refreshToken);
  if (saved) {
    String savedId, savedToken;
    saved = sessionStore::load(savedId, savedToken) &&
            savedId == accountId && savedToken == refreshToken;
    wipe(savedId);
    wipe(savedToken);
  }
  if (!saved)
    sessionStore::erase();
  {
    Guard g;
    view.saved = saved;
    view.storageError = !saved;
    view.restoring = false;
    view.authenticated = true;
  }
  JsonDocument ac;
  if (decodeClaims(accessToken, ac) && ac["exp"].is<int64_t>())
    accessExpiry = ac["exp"].as<int64_t>();
  else
    accessExpiry = time(nullptr) + 300;
  return true;
}
void deferUsage() {
  backoff = usageRetry(backoff, retryAfterMs);
  blockedUntil = millis() + backoff;
  if (!blockedUntil) ++blockedUntil; // zero is reserved for immediate refresh
}
bool refreshAccess() {
  if (!refreshToken.length())
    return false;
  String response;
  String body = "grant_type=refresh_token&client_id=" + escape(CLIENT) +
                "&refresh_token=" + escape(refreshToken);
  int code =
      request(String(AUTH) + "/oauth/token", body, response, false, true);
  wipe(body);
  if (code != 200) {
    if (code == 400 || code == 401) {
      clearAuth();
      uiMessage("signed_out", "Anmeldung erforderlich");
    } else {
      deferUsage();
    }
    return false;
  }
  JsonDocument token;
  bool ok = !deserializeJson(token, response) &&
            receiveTokens(token.as<JsonVariantConst>());
  wipe(response);
  if (!ok)
    clearAuth();
  return ok;
}
void beginLogin() {
  loggedOut = false;
  clearAuth();
  backoff = USAGE_INTERVAL_MS;
  blockedUntil = 0;
  refreshedExpiry = -1;
  if (mode != "direct") {
    uiMessage("error", "Bridge-Anmeldung auf dem Bridge-Host");
    return;
  }
  if (WiFi.status() != WL_CONNECTED || time(nullptr) < 1700000000) {
    uiMessage("error", "WLAN und synchronisierte Uhr erforderlich");
    return;
  }
  String response;
  JsonDocument req;
  req["client_id"] = CLIENT;
  String body;
  serializeJson(req, body);
  uiMessage("starting", "Anmeldung wird vorbereitet");
  int code = request(String(AUTH) + "/api/accounts/deviceauth/usercode", body,
                     response);
  JsonDocument d;
  if (code != 200 || deserializeJson(d, response)) {
    uiMessage("error", code == 404 ? "Device-Code-Anmeldung nicht freigegeben"
                                   : "Anmeldung konnte nicht gestartet werden");
    return;
  }
  String id = d["device_auth_id"] | "",
         uc = d["user_code"] | d["usercode"] | "";
  if (!id.length() || id.length() > 256 || !uc.length() || uc.length() > 32) {
    uiMessage("error", "Unbekannte Anmeldeantwort");
    return;
  }
  unsigned sec = d["interval"].is<const char *>()
                     ? strtoul(d["interval"], nullptr, 10)
                     : d["interval"] | 5U;
  authInterval = constrain(sec, 5U, 60U) * 1000;
  loginStarted = millis();
  nextAuth = millis() + authInterval;
  busyLogin = true;
  {
    Guard g;
    loginId = id;
    loginCode = uc;
    loginState = "pending";
    message = "Geraetecode auf der offiziellen OpenAI-Seite bestaetigen";
    view.state = message;
  }
  wipe(response);
}
void pollLogin() {
  if (!authCodeRemaining(millis(), loginStarted)) {
    clearAuth();
    uiMessage("expired", "Geraetecode abgelaufen");
    return;
  }
  String id, uc;
  {
    Guard g;
    id = loginId;
    uc = loginCode;
  }
  JsonDocument req;
  req["device_auth_id"] = id;
  req["user_code"] = uc;
  String body, response;
  serializeJson(req, body);
  int code =
      request(String(AUTH) + "/api/accounts/deviceauth/token", body, response);
  wipe(body);
  wipe(id);
  wipe(uc);
  nextAuth = millis() + authInterval;
  if (code == 403 || code == 404) {
    uiMessage("pending", "Geraetecode auf der offiziellen OpenAI-Seite bestaetigen");
    return;
  }
  if (authPollTransient(code)) {
    // Keep the existing code/session through temporary transport/service
    // failures. Retry within its original 15-minute lifetime, never extend it.
    nextAuth = millis() + authPollRetryWait(
        authCodeRemaining(millis(), loginStarted), authInterval, retryAfterMs);
    uiMessage("pending", "Anmeldedienst kurz nicht erreichbar; erneuter Versuch");
    return;
  }
  if (code != 200) {
    clearAuth();
    uiMessage("error", "Anmeldung fehlgeschlagen; erneut starten");
    return;
  }
  JsonDocument d;
  if (deserializeJson(d, response) ||
      !d["authorization_code"].is<const char *>() ||
      !d["code_verifier"].is<const char *>()) {
    clearAuth();
    uiMessage("error", "Unbekannte Anmeldeantwort");
    return;
  }
  body = "grant_type=authorization_code&client_id=" + escape(CLIENT) +
         "&code=" + escape(d["authorization_code"].as<String>()) +
         "&redirect_uri=" + escape(String(AUTH) + "/deviceauth/callback") +
         "&code_verifier=" + escape(d["code_verifier"].as<String>());
  wipe(response);
  code = request(String(AUTH) + "/oauth/token", body, response, false, true);
  wipe(body);
  JsonDocument tokens;
  bool ok = code == 200 && !deserializeJson(tokens, response) &&
            receiveTokens(tokens.as<JsonVariantConst>());
  wipe(response);
  if (!ok || loggedOut) {
    clearAuth();
    uiMessage("error", "Token-Austausch nicht abgeschlossen; erneut anmelden");
    return;
  }
  busyLogin = false;
  {
    Guard g;
    wipe(loginCode);
    wipe(loginId);
  }
  uiMessage("connected", "Angemeldet; Kontowerte werden geladen");
  nextPoll = 0;
}
void pollSnapshot(uint32_t &started) {
  if (loggedOut) {
    empty("auth_required");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    stale("offline");
    return;
  }
  if (time(nullptr) < 1700000000) {
    uiMessage("waiting", "Zeit noch nicht synchronisiert");
    return;
  }
  String response;
  int code;
  if (mode == "bridge") {
    if (!bridgeUrl.length()) {
      empty("auth_required");
      return;
    }
    code = request(bridgeUrl + "/api/v1/snapshot", "", response, true, false,
                   true);
    JsonDocument d;
    if (code == 200 && !deserializeJson(d, response) &&
        d["schema_version"] == 1 && d["source"] == "live" &&
        response.length() <= 8192) {
      emit(response);
      return;
    }
    if (code == 401 || code == 403) {
      empty("auth_required");
      return;
    }
    stale("offline");
    return;
  }
  if (!accessToken.length() && refreshToken.length()) {
    if (!refreshAccess()) {
      if (refreshToken.length())
        uiMessage("waiting", "Kontoverbindung wird erneut versucht");
      return;
    }
  }
  if (!accessToken.length()) {
    empty("auth_required");
    return;
  }
  if (accessExpiry <= time(nullptr) + 60 && !refreshAccess()) {
    if (accessToken.length())
      stale("stale");
    return;
  }
  auto readUsage = [&]() {
    started = millis();
    Serial.printf("DeskJockey usage start_ms=%u\n", started);
    return request(USAGE, "", response, true);
  };
  code = readUsage();
  if (code == 401 && refreshToken.length()) {
    if (!refreshAccess()) {
      if (accessToken.length())
        stale("stale");
      return;
    }
    code = readUsage();
  }
  if (code == 401) {
    clearAuth();
    uiMessage("signed_out", "Anmeldung erforderlich");
    return;
  }
  JsonDocument raw;
  if (code != 200 || deserializeJson(raw, response) ||
      !raw["plan_type"].is<const char *>()) {
    stale(code == 429 ? "stale" : "error");
    uiMessage("error", code == 403
                           ? "Zugriff vom Dienst abgelehnt"
                           : "Kontowerte voruebergehend nicht verfuegbar");
    deferUsage();
    return;
  }
  if (raw["account_id"].is<const char *>() &&
      raw["account_id"].as<String>() != accountId) {
    clearAuth();
    uiMessage("error", "Kontozuordnung stimmt nicht ueberein");
    return;
  }
  bool throttled = false;
  JsonDocument details;
  JsonVariantConst count = raw["rate_limit_reset_credits"]["available_count"];
  if (!count.is<int64_t>() || count.as<int64_t>() > 0) {
    String extra;
    int detailCode = request(RESETS, "", extra, true);
    if (detailCode == 200)
      deserializeJson(details, extra);
    else if (detailCode == 429 || retryAfterMs)
      throttled = true;
  }
  JsonDocument normalized;
  mapDirectSnapshot(normalized, raw.as<JsonVariantConst>(),
                    details.as<JsonVariantConst>(), time(nullptr),
                    label.c_str());
  String json;
  serializeJson(normalized, json);
  if (json.length() > 8192) {
    stale("error");
    deferUsage();
    uiMessage("error", "Anzeigeantwort zu gross");
    return;
  }
  if (loggedOut)
    return;
  emit(json);
  bool limits = hasLiveLimits(normalized.as<JsonVariantConst>());
  if (throttled || !limits) {
    deferUsage();
  } else {
    backoff = USAGE_INTERVAL_MS;
    blockedUntil = 0;
  }
  if (limits)
    uiMessage("connected", "Live-Daten aktuell");
  else
    uiMessage("error", "Keine Limitwerte erhalten. Neuer Versuch folgt.");
}
String header(httpd_req_t *r, const char *key, size_t max = 1024) {
  size_t n = httpd_req_get_hdr_value_len(r, key);
  if (!n || n > max)
    return "";
  std::vector<char> b(n + 1);
  if (httpd_req_get_hdr_value_str(r, key, b.data(), b.size()) != ESP_OK)
    return "";
  return String(b.data());
}
bool allowedHost(httpd_req_t *r) {
  String h = header(r, "Host", 128);
  h.toLowerCase();
  if (h.endsWith(":443"))
    h.remove(h.length() - 4);
  return h == "deskjockey.local" || h == "deskjockey.local:443" ||
         h == "192.168.4.1" || h == WiFi.localIP().toString();
}
esp_err_t respond(httpd_req_t *r, const String &body,
                  const char *status = "200 OK",
                  const char *type = "application/json") {
  httpd_resp_set_status(r, status);
  httpd_resp_set_type(r, type);
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(r, "Referrer-Policy", "no-referrer");
  httpd_resp_set_hdr(r, "Content-Security-Policy",
                     "default-src 'self'; style-src 'unsafe-inline'; "
                     "script-src 'unsafe-inline'; frame-ancestors 'none'; "
                     "form-action 'self'; base-uri 'none'");
  httpd_resp_set_hdr(r, "Connection", "close");
  esp_err_t result = httpd_resp_send(r, body.c_str(), body.length());
  {
    Guard g;
    view.serverStackFree = uxTaskGetStackHighWaterMark(nullptr);
  }
  // Close in this request's processing path. An asynchronous close queued by
  // descriptor can race the next connection when a browser immediately polls.
  return result == ESP_OK ? ESP_FAIL : result;
}
esp_err_t error(httpd_req_t *r, const char *text,
                const char *status = "403 Forbidden") {
  JsonDocument d;
  d["error"] = text;
  String s;
  serializeJson(d, s);
  return respond(r, s, status);
}
bool authorized(httpd_req_t *r, bool mutation) {
  if (!allowedHost(r))
    return false;
  String cookie = header(r, "Cookie");
  String session, token;
  uint32_t until;
  {
    Guard g;
    session = adminSession;
    token = csrf;
    until = pairedUntil;
  }
  if (!active(until) || !session.length() ||
      cookie.indexOf("DJSession=" + session) < 0)
    return false;
  if (mutation) {
    String origin = header(r, "Origin", 160);
    if (origin != "https://" + header(r, "Host", 128) ||
        !equal(header(r, "X-DeskJockey-CSRF", 64), token))
      return false;
  }
  return true;
}
bool bodyJson(httpd_req_t *r, JsonDocument &d, int limit = 6144) {
  if (r->content_len <= 0 || r->content_len > limit)
    return false;
  String body;
  body.reserve(r->content_len);
  char buffer[512];
  int left = r->content_len;
  while (left) {
    int n = httpd_req_recv(r, buffer, min(left, 512));
    if (n <= 0)
      return false;
    body.concat(buffer, n);
    left -= n;
  }
  bool ok = !deserializeJson(d, body);
  wipe(body);
  return ok;
}
esp_err_t pageHandler(httpd_req_t *r) {
  if (!allowedHost(r))
    return error(r, "Host nicht erlaubt");
  return respond(r, FPSTR(DJ_SETUP_PAGE), "200 OK", "text/html; charset=utf-8");
}
esp_err_t pairHandler(httpd_req_t *r) {
  if (!allowedHost(r) ||
      header(r, "Origin", 160) != "https://" + header(r, "Host", 128))
    return error(r, "Ursprung nicht erlaubt");
  JsonDocument d;
  if (!bodyJson(r, d))
    return error(r, "Ungueltige Anfrage", "400 Bad Request");
  String pin;
  bool permitted;
  {
    Guard g;
    if (uint32_t(millis() - pairWindow) > 60000) {
      pairAttempts = 0;
      pairWindow = millis();
    }
    permitted = active(setupUntil) && pairAttempts++ < 5;
    pin = view.pin;
  }
  if (!permitted || !equal(d["pin"].as<String>(), pin))
    return error(r, "PIN oder Einrichtungsfenster ungueltig");
  String cookie;
  {
    Guard g;
    adminSession = randomHex(24);
    csrf = randomHex(16);
    pairedUntil = millis() + 1800000;
    cookie = "DJSession=" + adminSession +
             "; Secure; HttpOnly; SameSite=Strict; Path=/; Max-Age=1800";
  }
  httpd_resp_set_hdr(r, "Set-Cookie", cookie.c_str());
  return respond(r, "{\"ok\":true}");
}
esp_err_t stateHandler(httpd_req_t *r) {
  if (!authorized(r, false))
    return error(r, "Am Geraet freigeben");
  JsonDocument d;
  {
    Guard g;
    d["csrf"] = csrf;
    d["wifi"] = view.connected;
    d["testing"] = view.wifiTesting;
    d["wifi_failed"] = view.wifiFailed;
    d["address"] = view.address;
    d["ssid"] = ssid;
    d["primary"] = profiles.primary.name;
    d["secondary"] = profiles.fallback.name;
    d["ap"] = view.ap;
    d["mode"] = mode;
    d["label"] = label;
    d["login"] = loginState;
    d["helper_transfer"] = acceptedTransfer;
    d["message"] = message;
    d["clock"] = time(nullptr) > 1700000000;
    d["diagnostics"]["saved"] = view.saved;
    d["diagnostics"]["authenticated"] = view.authenticated;
    d["diagnostics"]["live_data"] = view.liveData;
    d["diagnostics"]["has_limits"] = view.hasLimits;
    d["diagnostics"]["direct_reads"] = view.directReads;
    d["diagnostics"]["service_status"] = view.serviceStatus;
    d["diagnostics"]["free_heap"] = ESP.getFreeHeap();
    d["diagnostics"]["hostname_ok"] = view.hostnameOk;
    if (busyLogin) {
      d["user_code"] = loginCode;
      d["remaining"] = authCodeRemaining(millis(), loginStarted) / 1000;
    }
    JsonDocument snapshot;
    if (!deserializeJson(snapshot, cacheJson))
      d["snapshot"] = snapshot;
  }
  String s;
  serializeJson(d, s);
  return respond(r, s);
}
// Caller holds Guard. Only the two Wi-Fi records share this NVS entry.
bool persistProfiles(const WifiProfiles &updated, bool secondaryOnly = false) {
  Preferences p;
  if (!p.begin("deskjockey-net", false))
    return false;
  bool saved = p.putBytes("networks", &updated, sizeof(updated)) == sizeof(updated);
  WifiProfiles verify;
  if (saved)
    saved = p.getBytes("networks", &verify, sizeof(verify)) == sizeof(verify) &&
            memcmp(&updated, &verify, sizeof(verify)) == 0;
  if (saved) {
    if (secondaryOnly) profiles.fallback = updated.fallback;
    else profiles = updated;
    if (p.isKey("ssid")) p.remove("ssid");
    if (p.isKey("password")) p.remove("password");
  }
  p.end();
  return saved;
}

esp_err_t configHandler(httpd_req_t *r) {
  if (!authorized(r, true))
    return error(r, "Sitzung oder Ursprung ungueltig");
  JsonDocument d;
  if (!bodyJson(r, d))
    return error(r, "Ungueltige Konfiguration", "400 Bad Request");
  String s = d["ssid"] | "", pw = d["password"] | "", m = d["mode"] | "direct",
         l = d["label"] | "Arbeit", url = d["bridge_url"] | "";
  if (!s.length() || s.length() > 32 || pw.length() < 8 || pw.length() > 63 ||
      (m != "direct" && m != "bridge") || !l.length() || l.length() > 32)
    return error(r, "WLAN-Name, Passwort oder Modus ungueltig",
                 "400 Bad Request");
  if (m == "bridge" &&
      (!url.startsWith("https://") || url.indexOf('@') >= 0 ||
       url.indexOf('?') >= 0 || String(d["bridge_token"] | "").length() < 32))
    return error(r, "Bridge benoetigt HTTPS und ein individuelles Secret",
                 "400 Bad Request");
  String slot = d["slot"] | "primary";
  bool secondary = slot == "secondary";
  bool saveOnly = d["save_only"] | false;
  if ((!d["slot"].isNull() && !d["slot"].is<const char *>()) ||
      (slot != "primary" && !secondary) || (saveOnly && !secondary) ||
      (secondary && !(d["wifi_only"] | false)) ||
      (!d["save_only"].isNull() && !d["save_only"].is<bool>()))
    return error(r, "Ungueltige WLAN-Auswahl", "400 Bad Request");
  WifiProfile input;
  strlcpy(input.name, s.c_str(), sizeof(input.name));
  strlcpy(input.key, pw.c_str(), sizeof(input.key));
  bool busy, valid, stored = false;
  {
    Guard g;
    busy = view.wifiTesting;
    WifiProfiles updated = profiles;
    valid = updated.assign(input, secondary);
    if (!busy && valid && saveOnly)
      stored = persistProfiles(updated, true);
  }
  if (busy)
    return error(r, "WLAN-Pruefung laeuft", "409 Conflict");
  if (!valid)
    return error(r, "Erst Privat einrichten und unterschiedliche WLAN-Namen verwenden",
                 "400 Bad Request");
  if (saveOnly) {
    if (!stored)
      return error(r, "WLAN konnte nicht gespeichert werden", "500 Internal Server Error");
    return respond(r, "{\"ok\":true,\"saved\":true}");
  }
  if (!d["mode"].is<const char *>())
    d["wifi_only"] = true;
  String cfg;
  serializeJson(d, cfg);
  bool queued = false;
  {
    Guard g;
    int expected = 0;
    queued = !view.wifiTesting && (!busyLogin || (d["wifi_only"] | false)) &&
             command.compare_exchange_strong(expected, 1);
    if (queued) {
      pendingConfig = cfg;
      view.wifiTesting = true;
      view.wifiFailed = false;
    }
  }
  if (!queued)
    return error(r, "Geraet arbeitet; bitte erneut versuchen", "409 Conflict");
  return respond(r, "{\"ok\":true}");
}
esp_err_t helperLoginHandler(httpd_req_t *r) {
  if (!authorized(r, true))
    return error(r, "Sitzung oder Ursprung ungueltig");
  JsonDocument d;
  if (!bodyJson(r, d, 32768))
    return error(r, "Ungueltige Uebergabe", "400 Bad Request");
  String id = d["transfer_id"] | "";
  bool valid = id.length() == 32;
  for (size_t i = 0; i < id.length(); ++i)
    valid = valid && ((id[i] >= '0' && id[i] <= '9') ||
                      (id[i] >= 'a' && id[i] <= 'f'));
  for (const char *key : {"access_token", "refresh_token", "id_token"}) {
    JsonVariantConst v = d["tokens"][key];
    valid = valid && v.is<const char *>() &&
            strlen(v.as<const char *>() ? v.as<const char *>() : "") > 0 &&
            strlen(v.as<const char *>() ? v.as<const char *>() : "") <= 12000;
  }
  if (!valid)
    return error(r, "Ungueltige Uebergabe", "400 Bad Request");
  String body;
  serializeJson(d, body);
  bool queued;
  {
    Guard g;
    int expected = 0;
    queued = !view.wifiTesting && command.compare_exchange_strong(expected, 6);
    if (queued) {
      pendingCredentials = body;
      loggedOut = false;
    }
  }
  wipe(body);
  if (!queued)
    return error(r, "Geraet arbeitet; bitte warten", "409 Conflict");
  return respond(r, "{\"queued\":true}", "202 Accepted");
}
esp_err_t actionHandler(httpd_req_t *r) {
  if (!authorized(r, true))
    return error(r, "Sitzung oder Ursprung ungueltig");
  String path = r->uri;
  if (path == "/api/login") {
    bool starting;
    {
      Guard g;
      starting = view.wifiTesting || loginState == "starting";
    }
    int expected = 0;
    if (busyLogin || starting || !command.compare_exchange_strong(expected, 2))
      return error(r, "Anmeldung oder andere Aktion laeuft bereits",
                   "409 Conflict");
  } else if (path == "/api/logout") {
    {
      Guard g;
      loggedOut = true;
      if (command.exchange(3) == 1) {
        wipe(pendingConfig);
        view.wifiTesting = false;
      }
    }
    empty("auth_required");
  } else if (path == "/api/refresh") {
    if (lastManual && millis() - lastManual < 10000)
      return error(r, "Bitte zehn Sekunden warten", "429 Too Many Requests");
    int expected = 0;
    if (!command.compare_exchange_strong(expected, 4))
      return error(r, "Geraet arbeitet; bitte warten", "409 Conflict");
    lastManual = millis();
  } else
    return error(r, "Nicht gefunden", "404 Not Found");
  return respond(r, "{\"ok\":true}");
}
esp_err_t awaitInitialRequest(httpd_handle_t handle, int fd) {
  // Browsers also open speculative TLS connections without sending HTTP.
  // Bound those here so an idle preconnection cannot occupy our only TLS slot
  // indefinitely. This runs on the server thread after the TLS handshake.
  auto *tls = static_cast<esp_tls_t *>(httpd_sess_get_transport_ctx(handle, fd));
  if (tls && mbedtls_ssl_check_pending(&tls->ssl))
    return ESP_OK;
  fd_set readable;
  FD_ZERO(&readable);
  FD_SET(fd, &readable);
  timeval timeout{2, 0};
  if (select(fd + 1, &readable, nullptr, nullptr, &timeout) <= 0)
    shutdown(fd, SHUT_RDWR);
  return ESP_OK;
}
void startServer() {
  httpd_ssl_config_t cfg = HTTPD_SSL_CONFIG_DEFAULT();
  cfg.httpd.core_id =
      0; // keep expensive TLS handshakes away from the core-1 TFT/touch loop
  // Synchronous mbedTLS work can span multiple seconds. At idle priority the
  // RTOS still schedules IDLE0, keeping its watchdog active and fed. Do not
  // disable or unregister the watchdog to accommodate a background handshake.
  cfg.httpd.task_priority = tskIDLE_PRIORITY;
  // Keep one TLS context within DJ-28's RAM budget. Extra TCP connections wait
  // in the backlog; they must not evict an active TLS/HTTP request.
  cfg.httpd.max_open_sockets = 1;
  // With the pool full, queue new connections instead of evicting a request
  // that has already completed its TLS handshake but has not been processed.
  cfg.httpd.lru_purge_enable = false;
  cfg.httpd.open_fn = awaitInitialRequest;
  cfg.httpd.max_uri_handlers = 10;
  cfg.httpd.stack_size = 10240; // ESP-IDF HTTPS default; measure low-water mark
  cfg.httpd.recv_wait_timeout = 4;
  cfg.httpd.send_wait_timeout = 4;
  cfg.cacert_pem = (const uint8_t *)DJ_WEB_CERT;
  cfg.cacert_len = sizeof(DJ_WEB_CERT);
  cfg.prvtkey_pem = (const uint8_t *)DJ_WEB_KEY;
  cfg.prvtkey_len = sizeof(DJ_WEB_KEY);
  if (httpd_ssl_start(&server, &cfg) != ESP_OK) {
    uiMessage("error", "HTTPS-Webserver konnte nicht starten");
    return;
  }
  const struct {
    const char *path;
    httpd_method_t method;
    esp_err_t (*fn)(httpd_req_t *);
  } routes[] = {{"/", HTTP_GET, pageHandler},
                {"/api/pair", HTTP_POST, pairHandler},
                {"/api/state", HTTP_GET, stateHandler},
                {"/api/config", HTTP_POST, configHandler},
                {"/api/helper-login", HTTP_POST, helperLoginHandler},
                {"/api/login", HTTP_POST, actionHandler},
                {"/api/logout", HTTP_POST, actionHandler},
                {"/api/refresh", HTTP_POST, actionHandler}};
  for (const auto &route : routes) {
    httpd_uri_t u = {};
    u.uri = route.path;
    u.method = route.method;
    u.handler = route.fn;
    httpd_register_uri_handler(server, &u);
  }
}
// Keep the radio on one channel throughout phone association and DHCP.
bool startHotspot(const String &name, const String &pass) {
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  if (!WiFi.mode(WIFI_AP)) return false;
  wifi_config_t config{};
  config.ap.ssid_len = name.length();
  memcpy(config.ap.ssid, name.c_str(), name.length());
  memcpy(config.ap.password, pass.c_str(), pass.length());
  config.ap.authmode = WIFI_AUTH_WPA2_PSK;
  config.ap.pairwise_cipher = WIFI_CIPHER_TYPE_CCMP;
  config.ap.channel = 6;
  config.ap.max_connection = 2;
  config.ap.beacon_interval = 100;
  if (esp_wifi_set_config(WIFI_IF_AP, &config) != ESP_OK) return false;
  auto *ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  for (int i = 0; ap && i < 30; ++i) {
    esp_netif_dhcp_status_t status;
    if (esp_netif_dhcps_get_status(ap, &status) == ESP_OK &&
        status == ESP_NETIF_DHCP_STARTED &&
        WiFi.softAPIP() == IPAddress(192,168,4,1) && WiFi.softAPSSID() == name)
      return true;
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  return false;
}
void openSetup(bool startAP) {
  String pass = "Dj" + randomHex(6), pin = String(100000 + esp_random() % 900000),
         name = "DeskJockey-" + String(uint16_t(ESP.getEfuseMac()), HEX) + "-" +
                randomHex(1);
  if (startAP) {
    setupClientReady = false;
    bool ready = startHotspot(name, pass);
    Serial.printf("DeskJockey setup AP ready=%d channel=%d\n", int(ready), int(WiFi.channel()));
    if (!ready) {
      WiFi.mode(WIFI_STA);
      WiFi.setAutoReconnect(true);
      Guard g;
      view.apFailed = true;
      view.state = "Setup-WLAN nicht bereit";
      return;
    }
  }
  {
    Guard g;
    setupUntil = millis() + 600000;
    pairedUntil = 0;
    adminSession = "";
    pairAttempts = 0;
    view.pin = pin;
    view.apFailed = false;
    view.ap = startAP;
    view.ssid = startAP ? name : "";
    view.password = startAP ? pass : "";
    view.fingerprint = String(DJ_WEB_FINGERPRINT).substring(0, 32);
    view.address = startAP ? "https://192.168.4.1" : "https://deskjockey.local";
  }
}
WifiTrial trial;
WifiProfile candidate;
JsonDocument trialConfig;
bool fallbackActive = false, keepAP = false, offeredAP = false;

void connectProfile(const WifiProfile &profile) {
  WifiProfile copy;
  {
    Guard g;
    copy = profile;
  }
  lastReconnect = millis();
  WiFi.begin(copy.name, copy.key);
}

bool storeNetwork() {
  const char *slot = trialConfig["slot"] | "primary";
  bool secondary = !strcmp(slot, "secondary");
  {
    Guard g;
    WifiProfiles updated = profiles;
    if (!updated.assign(candidate, secondary) || !persistProfiles(updated))
      return false;
    fallbackActive = secondary;
    ssid = candidate.name;
    password = candidate.key;
  }
  // An ordinary network change must never touch account or provider settings.
  if (!(trialConfig["wifi_only"] | false)) {
    String target = trialConfig["mode"] | "direct";
    if (target != mode) {
      clearAuth();
      loggedOut = false;
    }
    Guard g;
    mode = target;
    label = trialConfig["label"] | "Arbeit";
    bridgeUrl = trialConfig["bridge_url"] | "";
    while (bridgeUrl.endsWith("/"))
      bridgeUrl.remove(bridgeUrl.length() - 1);
    bridgeToken = trialConfig["bridge_token"] | "";
    bridgeCA = trialConfig["bridge_ca"] | "";
    Preferences p;
    p.begin("deskjockey-net", false);
    p.putString("mode", mode);
    p.putString("label", label);
    p.putString("url", bridgeUrl);
    p.putString("token", bridgeToken);
    p.putString("ca", bridgeCA);
    p.end();
  }
  return true;
}

void startTrial(uint32_t now) {
  String config;
  {
    Guard g;
    config = std::move(pendingConfig);
  }
  bool parsed = !deserializeJson(trialConfig, config);
  wipe(config);
  if (!parsed) {
    trialConfig.clear();
    Guard g;
    view.wifiTesting = false;
    view.wifiFailed = true;
    return;
  }
  strlcpy(candidate.name, trialConfig["ssid"] | "", sizeof(candidate.name));
  strlcpy(candidate.key, trialConfig["password"] | "", sizeof(candidate.key));
  trial.start(now);
}

void updateTrial(uint32_t now) {
  if (!trial.active()) return;
  bool connected = WiFi.status() == WL_CONNECTED;
  WifiAction action = trial.tick(now, connected, connected && WiFi.SSID() == candidate.name);
  if (action == WifiAction::Disconnect) {
    WiFi.setAutoReconnect(false);
    if (!view.ap) WiFi.disconnect();
  } else if (action == WifiAction::Join) {
    WiFi.setAutoReconnect(true);
    connectProfile(candidate);
  } else if (action == WifiAction::Save || action == WifiAction::Rollback) {
    bool success = action == WifiAction::Save && storeNetwork();
    trialConfig.clear();
    candidate = WifiProfile{};
    WiFi.setAutoReconnect(true);
    if (success) {
      keepAP = false;
      nextPoll = 0;
    } else {
      disconnectedSince = 0;
      WiFi.disconnect();
      if (view.ap) {
        WiFi.setAutoReconnect(false);
        WiFi.mode(WIFI_AP);
        keepAP = true;
      } else if (profiles.primary.valid()) {
        connectProfile(fallbackActive ? profiles.fallback : profiles.primary);
      }
    }
    Guard g;
    view.wifiTesting = false;
    view.wifiFailed = !success;
    message = view.state = success ? "WLAN verbunden" : "WLAN nicht gespeichert. Bitte erneut versuchen.";
  }
}
void worker(void *) {
  Preferences p;
  p.begin("deskjockey-net", true);
  if (!p.isKey("networks") || p.getBytesLength("networks") != sizeof(profiles) ||
      p.getBytes("networks", &profiles, sizeof(profiles)) != sizeof(profiles) ||
      !profiles.primary.valid()) {
    profiles = WifiProfiles{};
    p.getString("ssid", profiles.primary.name, sizeof(profiles.primary.name));
    p.getString("password", profiles.primary.key, sizeof(profiles.primary.key));
  }
  if (!profiles.fallback.valid()) profiles.fallback = WifiProfile{};
  ssid = profiles.primary.name;
  password = profiles.primary.key;
  mode = p.getString("mode", "direct");
  label = p.getString("label", "Arbeit");
  bridgeUrl = p.getString("url", "");
  bridgeToken = p.getString("token", "");
  bridgeCA = p.getString("ca", "");
  p.end();
  if (mode == "direct" && sessionStore::load(accountId, refreshToken)) {
    Guard g;
    view.saved = view.restoring = true;
  }
  Serial.printf("DeskJockey WiFi stored lengths: ssid=%u password=%u\n",
                unsigned(ssid.length()), unsigned(password.length()));
  WiFi.persistent(false);
  WiFi.onEvent(
      [](WiFiEvent_t event, WiFiEventInfo_t info) {
        disconnectReason = info.wifi_sta_disconnected.reason;
        Serial.printf("DeskJockey WiFi disconnect reason=%u\n",
                      info.wifi_sta_disconnected.reason);
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  // Arduino-ESP32 2.x copies this into the station netif inside mode().
  // Setting only the cached value afterwards leaves DHCP using esp32-xxxxxx.
  WiFi.onEvent([](WiFiEvent_t event) {
    if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED)
      Serial.println("DeskJockey setup client joined");
    if (event == ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED) {
      setupClientReady = true;
      Serial.println("DeskJockey setup client DHCP assigned");
    }
    if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) {
      setupClientReady = false;
      Serial.println("DeskJockey setup client left");
    }
  });
  WiFi.setHostname("deskjockey");
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  if (!ssid.length())
    openSetup(true);
  else {
    connectProfile(profiles.primary);
    openSetup(false);
  }
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "0.pool.ntp.org",
               "1.pool.ntp.org", "2.pool.ntp.org");
  startServer();
  empty("auth_required");
  offeredAP = view.ap;
  bool hadClock = false, wasConnected = false;
  for (;;) {
    uint32_t now = millis();
    int cmd = command.exchange(0);
    if (cmd == 9 || cmd == 10) {
      // A local account change closes the previous browser's admin session.
      {
        Guard g;
        pairedUntil = setupUntil = 0;
        wipe(adminSession);
        wipe(csrf);
      }
      cmd = cmd == 9 ? 2 : 3;
    }
    if (cmd == 1)
      startTrial(now);
    if (cmd == 11) {
      keepAP = offeredAP = true;
      openSetup(true);
    }
    if (cmd == 12) {
      keepAP = false;
      offeredAP = true;
      Guard g;
      setupUntil = pairedUntil = 0;
      wipe(adminSession);
      wipe(csrf);
    }
    updateTrial(now);
    // A poll may have succeeded since the tap. Never replace a completed login.
    if (cmd == 2 || (cmd == 8 && busyLogin && !loggedOut && !accessToken.length()))
      beginLogin();
    if (cmd == 3) {
      loggedOut = true;
      clearAuth();
      uiMessage("signed_out", "Auf diesem Geraet abgemeldet");
    }
    if (cmd == 4 && !active(blockedUntil))
      nextPoll = 0;
    if (cmd == 5)
      openSetup(WiFi.status() != WL_CONNECTED);
    if (cmd == 6) {
      String incoming;
      {
        Guard g;
        incoming = std::move(pendingCredentials);
      }
      JsonDocument credentials;
      bool parsed = !deserializeJson(credentials, incoming);
      wipe(incoming);
      clearAuth();
      if (parsed && !loggedOut && receiveTokens(credentials["tokens"]) && !loggedOut) {
        {
          Guard g;
          mode = "direct";
          view.directMode = true;
          acceptedTransfer = credentials["transfer_id"].as<String>();
        }
        Preferences settings;
        settings.begin("deskjockey-net", false);
        settings.putString("mode", "direct");
        settings.end();
        uiMessage("connected", "Browser-Anmeldung uebernommen; Kontowerte werden geladen");
        backoff = USAGE_INTERVAL_MS;
        blockedUntil = 0;
        refreshedExpiry = -1;
        nextPoll = 0;
      } else {
        clearAuth();
        uiMessage("error", "Browser-Anmeldung konnte nicht uebernommen werden");
      }
      credentials.clear();
    }
    if (cmd == 7) {
      String response;
      int status = request(USAGE, "", response);
      wipe(response);
      Serial.printf("DeskJockey transport probe http_status=%d\n", status);
    }
    bool connected = !trial.active() && WiFi.status() == WL_CONNECTED;
    if (connected != wasConnected) {
      wasConnected = connected;
      if (connected) {
        nextPoll = 0;
        Guard g;
        ssid = WiFi.SSID();
        password = fallbackActive ? profiles.fallback.key : profiles.primary.key;
      } else if (mdns) {
        MDNS.end();
        mdns = false;
      }
    }
    if (connected) {
      offeredAP = false;
      disconnectedSince = 0;
      disconnectReason = 0;
    } else if (!trial.active() && profiles.primary.valid()) {
      if (!disconnectedSince)
        disconnectedSince = lastReconnect = now;
      if (!offeredAP && !view.ap && uint32_t(now - disconnectedSince) >= 32000) {
        offeredAP = true;
        openSetup(true);
      } else if (profiles.retryDue(view.ap, now - lastReconnect)) {
        {
          Guard g;
          fallbackActive = !fallbackActive && profiles.fallback.valid();
        }
        connectProfile(fallbackActive ? profiles.fallback : profiles.primary);
      }
    }
    if (connected && !mdns) {
      Serial.println("DeskJockey mDNS starting");
      mdns = MDNS.begin("deskjockey");
      Serial.printf("DeskJockey mDNS ready=%d\n", int(mdns));
      if (mdns)
        MDNS.addService("https", "tcp", 443);
      if (accessToken.length())
        uiMessage("connected", "WLAN verbunden");
      else if (refreshToken.length())
        uiMessage("waiting", "Gespeichertes Konto verbinden");
      else
        uiMessage("signed_out", mode == "direct"
                                  ? "WLAN verbunden; bitte anmelden"
                                  : "WLAN verbunden; Bridge wird geladen");
      nextPoll = 0;
    }
    bool closeAP = false;
    {
      Guard g;
      view.connected = connected;
      view.wifiStatus = int(WiFi.status());
      view.reason = disconnectReason.load();
      view.ssidLength = ssid.length();
      view.passwordLength = password.length();
      view.workerStackFree = uxTaskGetStackHighWaterMark(nullptr);
      view.directMode = mode == "direct";
      const char *actualHostname = nullptr;
      auto *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
      view.hostnameOk = netif &&
                        esp_netif_get_hostname(netif, &actualHostname) == ESP_OK &&
                        actualHostname && !strcmp(actualHostname, "deskjockey");
      view.seconds = active(setupUntil) ? uint32_t(setupUntil - now) / 1000 : 0;
      if (connected && !view.ap)
        view.address = "https://deskjockey.local";
      if (view.ap && ((connected && !keepAP) || !active(setupUntil))) {
        keepAP = false;
        offeredAP = true;
        pairedUntil = setupUntil = 0;
        wipe(adminSession);
        wipe(csrf);
        view.ap = false;
        view.password = "";
        view.ssid = "";
        view.address = "https://deskjockey.local";
        closeAP = true;
      }
    }
    if (closeAP) {
      WiFi.mode(WIFI_STA);
      WiFi.setAutoReconnect(true);
      if (!connected && !trial.active() && profiles.primary.valid()) {
        disconnectedSince = 0;
        connectProfile(fallbackActive ? profiles.fallback : profiles.primary);
      }
    }
    if (uint32_t(now - lastMaintenance) >= 1000) {
      lastMaintenance = now;
      String current;
      {
        Guard g;
        current = cacheJson;
      }
      JsonDocument snapshot;
      if (!deserializeJson(snapshot, current) && time(nullptr) >= 1700000000) {
        int64_t fetched = snapshot["connection"]["fetched_at"] | int64_t(0);
        if (snapshot["connection"]["state"] == "ok" && fetched &&
            time(nullptr) - fetched > 300)
          stale("stale");
        int64_t expiry =
            snapshot["codex"]["banked_resets"]["next_known_expiry_at"] |
            int64_t(-1);
        if (expiry >= 0 && expiry <= time(nullptr) &&
            expiry != refreshedExpiry && !active(blockedUntil)) {
          refreshedExpiry = expiry;
          nextPoll = 0;
        }
      }
    }
    bool synced = time(nullptr) >= 1700000000;
    if (synced && !hadClock)
      nextPoll = 0;
    hadClock = synced;
    if (busyLogin && loggedOut)
      clearAuth();
    if (connected && busyLogin && command.load() == 0 && int32_t(now - nextAuth) >= 0)
      pollLogin();
    if (!trial.active() && !busyLogin && !active(blockedUntil) && !active(nextPoll)) {
      uint32_t started = millis();
      pollSnapshot(started);
      const uint32_t finished = millis();
      if (mode == "bridge")
        nextPoll = finished + 30000 + esp_random() % 1000;
      else if (active(blockedUntil))
        nextPoll = blockedUntil;
      else
        nextPoll = finished + usageWait(started, finished);
      if (!nextPoll) ++nextPoll;
    }
    vTaskDelay(pdMS_TO_TICKS(40));
  }
}
} // namespace
void standaloneStart(PublishSnapshot callback) {
  publish = callback;
  mutex = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(worker, "deskjockey-direct", 16384, nullptr,
                          tskIDLE_PRIORITY,
                          nullptr, 0);
}
void standaloneOpenSetup() {
  int expected = 0;
  command.compare_exchange_strong(expected, 5);
}
bool standaloneWifiSetup() {
  Guard g;
  if (view.wifiTesting) return false;
  int expected = 0;
  if (!command.compare_exchange_strong(expected, 11)) return false;
  view.wifiFailed = view.apFailed = false;
  return true;
}
void standaloneCloseSetup() {
  int expected = 0;
  if (!command.compare_exchange_strong(expected, 12) && expected == 11)
    command.compare_exchange_strong(expected, 12);
}
void standaloneRefresh() {
  int expected = 0;
  command.compare_exchange_strong(expected, 4);
}
bool standaloneAccountAction(bool replace) {
  Guard g;
  if (view.wifiTesting || !view.directMode || (replace && (!view.connected || time(nullptr) < 1700000000)))
    return false;
  int expected = 0;
  return command.compare_exchange_strong(expected, replace ? 9 : 10);
}
void standaloneRenewCode() {
  Guard g;
  if (busyLogin && loginCode.length() && !view.authenticated && !loggedOut) {
    int expected = 0;
    command.compare_exchange_strong(expected, 8);
  }
}
bool standaloneBeginLogin() {
  if (busyLogin)
    return false;
  {
    Guard g;
    if (loginState == "starting" || view.authenticated || view.restoring)
      return false;
  }
  int expected = 0;
  return command.compare_exchange_strong(expected, 2);
}
bool standaloneTestTransport() {
  int expected = 0;
  return command.compare_exchange_strong(expected, 7);
}
SetupView standaloneView() {
  if (!mutex)
    return SetupView{};
  Guard g;
  SetupView result = view;
  result.clientReady = view.ap && setupClientReady.load();
  int queued = command.load();
  result.starting = loginState == "starting" || queued == 2 || queued == 8 || queued == 9;
  if (!result.starting && busyLogin && loginCode.length()) {
    result.codeSeconds = authCodeRemaining(millis(), loginStarted) / 1000;
    if (result.codeSeconds)
      result.code = loginCode;
  }
  return result;
}
} // namespace deskjockey
#endif
