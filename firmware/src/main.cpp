#include "logic.h"
#include "net/standalone.h"
#include "render_clock.h"
#include "snapshot.h"
#include "time_logic.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <XPT2046_Touchscreen.h>
#include <atomic>
#include <esp_heap_caps.h>
#include <memory>
#include <new>
#include <time.h>
#if __has_include("config.local.h")
#include "config.local.h"
#endif
#ifndef DJ_SSID
#define DJ_SSID ""
#define DJ_PASSWORD ""
#define DJ_URL ""
#define DJ_TOKEN ""
#define DJ_CA ""
#endif
#ifndef DJ_MOCK_HTTP
#define DJ_MOCK_HTTP 0
#endif
using namespace deskjockey;
TFT_eSPI lcd;
TFT_eSprite canvas(&lcd);
#ifdef DJ_STANDALONE
constexpr int FRAME_BAND_HEIGHT = 60;
#else
constexpr int FRAME_BAND_HEIGHT = 240;
#endif
RenderClock renderClock;
bool framebufferReady = false;
uint32_t renderedFrames = 0, lastRenderUs = 0, maxRenderUs = 0;
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen touch(33, 36);
Preferences prefs;
Focus focus;
SemaphoreHandle_t lock;
struct Snapshot {
  String json;
  uint32_t received = 0;
  bool failed = false;
} shared;
String payload;
String ssid, password, bridgeUrl, deviceToken, ca;
bool networkFailed = false;
int resetOffset = 0;
int themes[2] = {0, 0};
JsonDocument data;
int page = 0, theme = 0, overlay = 0, brightness = 180;
bool dirty = true, pendingSave = false, diagnostic = false, calibrated = false;
uint32_t saveAt = 0;
// Affine calibration: raw x,y -> screen x,y. Stored per profile + rotation.
float ax = 0, bx = 0, cx = 0, ay = 0, by = 0, cy = 0;
int calIndex = -1, rx[5], ry[5];
const int tx[5] = {20, 300, 300, 20, 160}, ty[5] = {20, 20, 220, 220, 120};
String calKey() { return String("cal") + DJ_PROFILE + "r1"; }
void saveSoon() {
  pendingSave = true;
  saveAt = millis();
}
String shortText(String s, int n) {
  return s.length() > unsigned(n) ? s.substring(0, n - 1) + "~" : s;
}
void text(String s, int x, int y, int font = 2) {
  canvas.drawString(s, x, y, font);
}
String dateText(JsonVariantConst v) {
  if (v.isNull())
    return "unbekannt";
  time_t now = time(nullptr), stamp = v.as<int64_t>();
  if (now < 1700000000)
    return "Zeit nicht synchron";
  if (stamp <= now)
    return "erreicht: Refresh";
  if (stamp - now < 3600 * 6)
    return stamp - now < 60 ? String("<1 min")
                            : String((stamp - now) / 60) + " min";
  struct tm local;
  localtime_r(&stamp, &local);
  char b[24];
  strftime(b, sizeof b, "%d.%m. %H:%M", &local);
  return b;
}
void calibration() {
  Serial.println("DeskJockey calibration: target 1/5");
  calIndex = 0;
  dirty = true;
}
void solveCalibration() {
  float u = rx[1] - rx[0], v = ry[1] - ry[0], w = rx[3] - rx[0],
        z = ry[3] - ry[0], det = u * z - v * w;
  if (fabs(det) < 10000) {
    Serial.println("DeskJockey calibration: degenerate raw points, retry");
    calibration();
    return;
  }
  ax = 280 * z / det;
  bx = -280 * w / det;
  ay = -200 * v / det;
  by = 200 * u / det;
  cx = 20 - ax * rx[0] - bx * ry[0];
  cy = 20 - ay * rx[0] - by * ry[0];
  float ex = ax * rx[4] + bx * ry[4] + cx - 160,
        ey = ay * rx[4] + by * ry[4] + cy - 120;
  if (ex * ex + ey * ey > 625 ||
      pow(ax * rx[2] + bx * ry[2] + cx - 300, 2) +
              pow(ay * rx[2] + by * ry[2] + cy - 220, 2) >
          625) {
    Serial.println("DeskJockey calibration: validation failed, retry");
    calibration();
    return;
  }
  float values[] = {ax, bx, cx, ay, by, cy};
  prefs.putBytes(calKey().c_str(), values, sizeof values);
  calibrated = true;
  Serial.println("DeskJockey calibration: saved and validated");
  calIndex = -1;
  dirty = true;
}
void testImage() {
  canvas.fillSprite(TFT_BLACK);
  for (int y = 0; y < 240; y += 20)
    for (int x = 0; x < 320; x += 20)
      canvas.fillRect(x, y, 20, 20,
                      ((x + y) / 20) % 2 ? TFT_DARKGREY : TFT_WHITE);
  canvas.fillRect(0, 40, 106, 65, TFT_RED);
  canvas.fillRect(106, 40, 106, 65, TFT_GREEN);
  canvas.fillRect(212, 40, 108, 65, TFT_BLUE);
  canvas.drawRect(0, 0, 320, 240, TFT_YELLOW);
  canvas.setTextColor(TFT_YELLOW, TFT_BLACK);
  text("DeskJockey DJ-28", 8, 8);
  text("R / G / B   Landscape 320x240", 8, 115);
  text("USB: c=Kalibrieren d=UI", 8, 145);
}
String creditState(const char *state) {
  String s = state;
  if (s == "available")
    return "Verfuegbar";
  if (s == "empty")
    return "Leer";
  if (s == "unlimited")
    return "Unbegrenzt";
  if (s == "unavailable")
    return "Nicht verfuegbar";
  return "Unbekannt";
}
bool accountWarning() {
  auto c = data["codex"].as<JsonVariant>();
  return !c["limit_status"].isNull() || (c["spend_control_reached"] | false) ||
         (c["ordinary_usage_allowed"].is<bool>() &&
          !c["ordinary_usage_allowed"].as<bool>());
}
String ageText() {
  if (!clockValid(time(nullptr)))
    return "Zeit?";
  if (data["connection"]["fetched_at"].isNull())
    return "Alter?";
  return String(max(0L, long(time(nullptr)) -
                            data["connection"]["fetched_at"].as<long>())) +
         "s";
}
#ifdef DJ_STANDALONE
#include "net/setup_flow.h"
#include "net/qr_matrix.h"
#include <qrcode.h>
namespace wizard {
SetupView frame;
bool portal = false;
Step step = Step::Wait;
QrMatrix matrix;
void capture(esp_qrcode_handle_t qr) {
  matrix.capture(esp_qrcode_get_size(qr), [qr](int x, int y) {
    return esp_qrcode_get_module(qr, x, y);
  });
}
// Freeze one snapshot for all four display bands. Never use the console QR callback.
void prepare() {
  frame = standaloneView();
  step = setupStep(frame.ap, frame.connected, frame.directMode, frame.authenticated || frame.restoring,
                   frame.liveData && frame.hasLimits, frame.code.length(), portal);
  String payload;
  if (step == Step::Wifi)
    payload = wifiPayload(frame.ssid, frame.password);
  else if (step == Step::Portal && frame.seconds)
    payload = frame.address;
  else if (step == Step::Pending)
    payload = DEVICE_URL;
  if (payload.length()) {
    esp_qrcode_config_t cfg = {capture, 5, ESP_QRCODE_ECC_MED};
    if (esp_qrcode_generate(&cfg, payload.c_str()) != ESP_OK)
      matrix.side = 0;
  }
}
void clear() {
  frame = SetupView{};
  matrix = QrMatrix{};
}
void draw() {
  const auto &v = frame;
  canvas.fillSprite(TFT_BLACK);
  canvas.setTextColor(TFT_WHITE, TFT_BLACK);
  if (matrix.side) {
    canvas.fillRect(4, 33, matrix.extent, matrix.extent, TFT_WHITE);
    matrix.draw([](int x, int y, int size) {
      canvas.fillRect(4 + x, 33 + y, size, size, TFT_BLACK);
    });
  }
  String action;
  if (step == Step::Wifi) {
    text("1  Setup-WLAN", 6, 3, 4);
    text("WLAN scannen", 178, 40);
    text(v.ssid, 178, 69, 1);
    text("Passwort", 178, 94);
    text(v.password, 178, 115);
    text("Dann Weiter", 178, 158);
    action = "Weiter >";
  } else if (step == Step::Portal) {
    text("Web-Setup", 6, 3, 4);
    if (v.seconds) {
      text(v.address, 178, 42, 1);
      text("PIN", 178, 62);
      text(v.pin, 178, 81, 4);
      text("SHA256 Anfang", 178, 119);
      text(v.fingerprint.substring(0,16), 178, 141, 1);
      text(String(v.seconds) + " s", 178, 168);
    } else {
      text("Freigabe abgelaufen", 8, 92);
    }
    action = !v.seconds ? "Neu starten" : v.ap ? "WLAN-QR" : v.directMode ? "Zum Konto" : "";
  } else if (step == Step::Pending) {
    text("ChatGPT verbinden", 6, 3, 4);
    text("auth.openai.com", 178, 44);
    text("/codex/device", 178, 63);
    text("Code eingeben", 178, 93);
    // The built-in fixed-width font has a slashed zero.
    if (v.code.length() <= 11) {
      canvas.setTextSize(2);
      for (unsigned i = 0; i < v.code.length(); ++i) {
        canvas.setTextColor(isDigit(v.code[i]) ? TFT_CYAN : TFT_WHITE, TFT_BLACK);
        text(v.code.substring(i, i + 1), 178 + 12 * i, 117, 1);
      }
      canvas.setTextColor(TFT_WHITE, TFT_BLACK);
      canvas.setTextSize(1);
    } else {
      for (unsigned i = 0; i < v.code.length(); i += 16)
        text(v.code.substring(i, i + 16), 178, 116 + i, 1);
    }
    if (v.code.length() <= 11)
      text("Ziffern in Cyan", 178, 152);
    text(String(v.codeSeconds) + " s", 178, 175);
    action = "Neuer Code";
  } else {
    text("DeskJockey", 8, 5, 4);
    bool login = step == Step::Login;
    text(step == Step::Wait ? "WLAN wird verbunden ..." :
         login ? (v.starting ? "Code wird geladen ..." : "Mit ChatGPT verbinden") :
         "Limits werden geladen ...", 8, 54, 4);
    text(v.state.substring(0, 34), 8, 100);
    text(v.state.substring(34, 68), 8, 120);
    if (login && !v.starting && clockValid(time(nullptr))) {
      canvas.fillRoundRect(8, 148, 304, 48, 7, TFT_DARKCYAN);
      text("QR-Code anzeigen", 48, 159, 4);
    } else if (login && !v.starting)
      text("Warte auf Uhrzeit ...", 8, 160);
    action = "Web-Setup";
  }
  text("< Zurueck", 8, 216);
  text(action, 197, 216);
}
} // namespace wizard
#endif
#include "net/clip.h"
namespace panel {
constexpr uint16_t ink = 0x0883, card = 0x1106, mint = 0x67f7, sky = 0x86ff,
                   mist = 0xb618, silver = 0xc618, navy = 0x0010;
void bevel(int x, int y, int w, int h, bool inset = false) {
  uint16_t light = inset ? TFT_DARKGREY : TFT_WHITE;
  uint16_t shade = inset ? TFT_WHITE : TFT_DARKGREY;
  canvas.drawFastHLine(x,y,w,light);
  canvas.drawFastVLine(x,y,h,light);
  canvas.drawFastHLine(x,y+h-1,w,shade);
  canvas.drawFastVLine(x+w-1,y,h,shade);
}
void button(int x, int y, int w, int h, String label, bool active = false) {
  uint16_t bg = theme ? silver : active ? mint : card;
  canvas.fillRoundRect(x,y,w,h,theme ? 0 : 7,bg);
  if (theme) bevel(x,y,w,h,active);
  canvas.setTextColor(theme ? TFT_BLACK : active ? ink : TFT_WHITE,bg);
  text(label,x+(w-canvas.textWidth(label,2))/2,y+(h-16)/2);
}
void header(String title, String detail) {
  canvas.fillRect(0,0,320,26,theme ? navy : ink);
  canvas.setTextColor(TFT_WHITE,theme ? navy : ink);
  text(title,9,5);
  canvas.setTextColor(theme ? TFT_WHITE : mist,theme ? navy : ink);
  text(detail,theme ? 119 : 159,9,1);
  if (theme) {
    for (int x : {252,274,296}) {
      canvas.fillRect(x,3,20,20,silver);
      bevel(x,3,20,20);
    }
    canvas.fillRect(256,17,10,2,TFT_BLACK);
    canvas.drawRect(278,7,11,11,TFT_BLACK);
    canvas.drawFastHLine(278,8,11,TFT_BLACK);
    for (int i=0;i<2;++i) {
      canvas.drawLine(301+i,8,310+i,17,TFT_BLACK);
      canvas.drawLine(301+i,17,310+i,8,TFT_BLACK);
    }
  } else {
    for (int i=0;i<3;i++) {
      canvas.drawFastHLine(288,7+6*i,20,mist);
      canvas.fillCircle(i==1 ? 302 : 294,7+6*i,2,mint);
    }
  }
}
void focusPage() {
  const char *state = focus.state == Focus::Running ? "Konzentration" :
      focus.state == Focus::Paused ? "Pausiert" :
      focus.state == Focus::Finished ? "Fertig!" : "Bereit";
  header("Fokus",data["source"] == "mock" ? "MOCK" : "LOKAL");
  canvas.setTextColor(theme ? navy : mint, theme ? silver : ink);
  text(state,(320-canvas.textWidth(state,2))/2,37);
  char value[16];
  uint32_t sec = (focus.remaining+999)/1000;
  snprintf(value,sizeof(value),"%02lu:%02lu",(unsigned long)(sec/60),(unsigned long)(sec%60));
  canvas.setTextSize(2);
  canvas.setTextColor(theme ? TFT_BLACK : TFT_WHITE, theme ? silver : ink);
  text(value,(320-canvas.textWidth(value,4))/2,61,4);
  canvas.setTextSize(1);
  canvas.fillRect(18,127,284,7,theme ? TFT_DARKGREY : card);
  canvas.fillRect(18,127,284*(focus.duration-focus.remaining)/focus.duration,7,theme ? navy : mint);
  button(12,146,144,34,"25 min",focus.duration==1500000);
  button(164,146,144,34,"50 min",focus.duration==3000000);
  button(12,188,192,42,focus.state==Focus::Running ? "Pause" :
         focus.state==Focus::Paused ? "Weiter" : "Start",true);
  button(212,188,96,42,"Beenden");
}
void dashboard() {
  bool mock = data["source"] == "mock";
  String state = data["connection"]["state"] | "loading";
  bool offline = WiFi.status()!=WL_CONNECTED || networkFailed;
  String info = mock ? "MOCK" : offline ? "OFFLINE" :
      state == "ok" ? "LIVE  " + ageText() :
      state == "auth_required" ? "ANMELDEN" : "KEINE LIVE-DATEN";
  if (accountWarning()) info = "! " + info;
#ifdef DJ_STANDALONE
  auto net = standaloneView();
  if (net.restoring) info = "VERBINDE ...";
  if (net.storageError) info = "! SPEICHER";
#endif
  header(theme ? "Codex Usage" : "Codex",info);
  if (theme) {
    static const uint16_t palette[] = {silver,0x9492,0x632c,0x5224,0x942a,
                                      0xe66e,0xff73,0x2107,0x6333,0xc61f,TFT_WHITE,TFT_BLACK};
    retro::clip([](int x,int y,int c){ canvas.drawPixel(100+x,27+y,palette[c]); });
    bevel(7,113,306,2,true);
  }
  JsonVariant c = data["codex"];
  for (int i=0;i<2;++i) {
    JsonVariant w = c[i ? "weekly" : "five_hour"];
    float n = w["remaining_percent"] | -1.0f;
    String pct = n<0 ? "--" : n>0 && n<1 ? "<1%" : String(n,0)+"%";
    String label = i ? "Woche" : "5 Stunden";
    String reset = w["reset_at"].isNull() ? "" : "Reset " + dateText(w["reset_at"]);
    if (theme) {
      int y = 116+43*i;
      canvas.setTextColor(TFT_BLACK,silver);
      text(label,10,y);
      text(reset,104,y+5,1);
      bevel(9,y+18,238,21,true);
      for (int k=0;k<26;++k) {
        uint16_t col = k<16 ? 0x0440 : k<19 ? 0x9600 : k<22 ? 0xec20 : 0xb800;
        int filled = constrain(int(n*26/100+0.5f),0,26);
        if (n>0 && k<max(1,filled))
          canvas.fillRect(12+9*k,y+21,7,15,col);
      }
      text(pct,252,y+10,4);
    } else {
      int y = 31+i*81;
      uint16_t accent = n<0 ? mist : n<10 ? 0xfacb : n<30 ? 0xfde5 : i ? sky : mint;
      canvas.fillRoundRect(9,y,302,75,11,card);
      canvas.setTextColor(TFT_WHITE,card);
      text(label,22,y+9,4);
      canvas.setTextColor(accent,card);
      text(pct,296-canvas.textWidth(pct,4),y+9,4);
      canvas.fillRoundRect(22,y+41,274,8,4,0x31c8);
      int width = constrain(int(274*n/100),0,274);
      if (n>0) canvas.fillRoundRect(22,y+41,max(8,width),8,4,accent);
      canvas.setTextColor(mist,card);
      text(reset,22,y+54);
      text("frei",272,y+54);
    }
  }
  JsonVariant b = c["banked_resets"], cr = c["credits"];
  String balance = cr["state"]=="available" ? cr["balance"].as<String>() :
                   cr["state"]=="unlimited" ? "unbegr." : cr["state"]=="empty" ? "0" : "--";
  String count = b["available_count"].isNull() ? "--" : b["available_count"].as<String>();
  int warn = expiryWarning(b["next_known_expiry_at"] | int64_t(-1),time(nullptr));
  int y = theme ? 205 : 194;
  button(9,y,148,239-y,"Credits  "+shortText(balance,9));
  button(163,y,148,239-y,String(warn ? "! Resets  " : "Resets  ")+shortText(count,5));
  if (focus.state != Focus::Idle) {
    canvas.setTextColor(theme ? navy : mint,theme ? silver : ink);
    text(focus.state == Focus::Finished ? "Fertig!" :
        String(focus.state==Focus::Paused ? "|| " : "> ")+String((focus.remaining+59999)/60000)+"m",
        theme ? 10 : 86,theme ? 39 : 9,1);
  }
}
#ifdef DJ_STANDALONE
void settings(bool confirm) {
  auto v = standaloneView();
  header(confirm ? "Konto verwalten" : "Einstellungen",v.directMode ? "DIREKT" : "BRIDGE");
  canvas.setTextColor(theme ? TFT_BLACK : TFT_WHITE,theme ? silver : ink);
  if (confirm) {
    text("Konto wechseln?",12,40,4);
    text("Beide Aktionen entfernen das bisherige",12,78);
    text("Konto von diesem DeskJockey.",12,97);
    bool ready = v.connected && clockValid(time(nullptr));
    button(10,122,300,38,ready ? "Neues Konto per QR" : "WLAN und Uhrzeit erforderlich",ready);
    button(10,166,300,38,"Nur abmelden");
  } else {
    text(String(v.connected ? "WLAN OK" : "Offline") +
         (clockValid(time(nullptr)) ? "   /   Uhr OK" : "   /   Uhr wartet") +
         "   /   " + ageText(),12,32);
    text(v.storageError ? "Speicherfehler - Konto pruefen" :
         v.restoring ? "Konto wird verbunden ..." :
         v.saved ? "Anmeldung gespeichert" : v.directMode ? "Kein Konto gespeichert" : "Bridge aktiv",12,53);
    button(10,78,300,38,v.directMode ? (v.saved || v.authenticated ? "Konto wechseln / abmelden" : "Konto verbinden") : "Bridge einrichten",true);
    button(10,122,146,37,"Helligkeit "+String(brightness*100/255)+"%");
    button(164,122,146,37,"Kalibrieren");
    button(10,165,146,37,"Aktualisieren");
    button(164,165,146,37,"Web-Setup");
  }
  canvas.setTextColor(theme ? navy : mint,theme ? silver : ink);
  text("< Zurueck",12,214);
}
#endif
} // namespace panel

void drawFrame() {
#ifdef DJ_STANDALONE
  if (overlay == 4) {
    wizard::draw();
    return;
  }
#endif
  if (diagnostic) {
    testImage();
    return;
  }
  if (calIndex >= 0) {
    canvas.fillSprite(TFT_BLACK);
    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    text("DeskJockey Touch: " + String(calIndex + 1) + "/5", 30, 90);
    canvas.drawCircle(tx[calIndex], ty[calIndex], 8, TFT_YELLOW);
    canvas.drawFastHLine(tx[calIndex] - 12, ty[calIndex], 24, TFT_YELLOW);
    return;
  }
  uint16_t bg = theme ? panel::silver : panel::ink, fg = theme ? TFT_BLACK : TFT_WHITE;
  canvas.fillSprite(bg);
  canvas.setTextColor(fg, bg);
#ifdef DJ_STANDALONE
  if (overlay == 3 || overlay == 5) {
    panel::settings(overlay == 5);
    return;
  }
#endif
  if (overlay) {
    if (data["source"] == "mock")
      text("MOCK", 270, 8, 1);
    text(overlay == 1   ? "Reset-Guthaben"
         : overlay == 2 ? "Usage Credits"
                        : "DeskJockey DJ-28",
         8, 4, 4);
    if (overlay == 1) {
      JsonVariant b = data["codex"]["banked_resets"];
      text("Zuletzt: " +
               (b["available_count"].isNull()
                    ? String("unbekannt")
                    : b["available_count"].as<String>()) +
               " Resets",
           8, 35);
      int y = 65;
      int row = 0;
      for (JsonObject item : b["items"].as<JsonArray>()) {
        if (row++ < resetOffset)
          continue;
        if (y > 170)
          break;
        text(shortText(item["title"] | "Reset", 28), 8, y);
        text(dateText(item["expires_at"]), 8, y + 18);
        y += 43;
      }
      if (!(b["details_complete"] | false))
        text("Details unvollstaendig", 8, 185);
      text("Swipe: weitere Eintraege", 8, 202);
    }
    if (overlay == 2) {
      text(creditState(data["codex"]["credits"]["state"] | "unknown"), 8, 65);
      String amount = data["codex"]["credits"]["balance"] | "unbekannt";
      for (unsigned i = 0; i < amount.length(); i += 32)
        text(amount.substring(i, i + 32), 8, 95 + (i / 32) * 20);
    }
#ifndef DJ_STANDALONE
    if (overlay == 3) {
      text("WLAN: " +
               String(WiFi.status() == WL_CONNECTED ? "verbunden" : "offline"),
           8, 38);
      text("Bridge: " +
               String(networkFailed ? "nicht erreichbar" : "siehe Datenstatus"),
           8, 60);
      text(data["connection"]["state"] | "loading", 8, 82);
      if (accountWarning()) {
        text("Konto-/Spend-Control-Hinweis", 8, 104);
      } else
        text("Zeit: " + String(time(nullptr) > 1700000000 ? "synchron"
                                                          : "nicht synchron"),
             8, 104);
      text("Helligkeit + / - (hier tippen)", 8, 130);
      text("Kalibrieren (hier tippen)", 8, 158);
      text("Refresh (hier tippen)", 8, 182);
    }
#endif
    text("< Zurueck", 8, 218);
    return;
  }
  if (page)
    panel::focusPage();
  else
    panel::dashboard();
}
// Keep all intermediate clears/text/bar drawing off the physical LCD.
void render() {
  if (!framebufferReady)
    return;
#ifdef DJ_STANDALONE
  if (overlay == 4)
    wizard::prepare();
#endif
  uint32_t start = micros();
  for (int y = 0; y < 240; y += FRAME_BAND_HEIGHT) {
    // Logical coordinates stay 320x240. The viewport clips into this band.
    // Its logical height ends at the band bottom, avoiding fillSprite's fast
    // path writing beyond the smaller physical sprite in the first band.
    canvas.setViewport(0, -y, 320, y + FRAME_BAND_HEIGHT);
    drawFrame();
    canvas.resetViewport();
    canvas.pushSprite(0, y);
  }
#ifdef DJ_STANDALONE
  if (overlay == 4)
    wizard::clear();
#endif
  lastRenderUs = micros() - start;
  maxRenderUs = max(maxRenderUs, lastRenderUs);
  ++renderedFrames;
}
#ifdef DJ_STANDALONE
// Compare the actual TFT_eSPI rasterizer before WiFi consumes heap. Probe
// pixels remain in RAM; no mock values or setup credentials reach the LCD.
void prepareBandCanvas() {
  constexpr int scenes = 20;
  auto reference = std::unique_ptr<uint32_t[]>(
      new (std::nothrow) uint32_t[scenes * 240]);
  String original;
  serializeJson(data, original);
  int savedPage = page, savedTheme = theme, savedOverlay = overlay,
      savedCal = calIndex;
  bool savedDiagnostic = diagnostic;
  Focus savedFocus = focus;
  deserializeJson(data, R"({"schema_version":1,"source":"mock","account":{"label":"Renderprobe"},"connection":{"state":"ok","fetched_at":null},"codex":{"five_hour":{"remaining_percent":87,"reset_at":null},"weekly":{"remaining_percent":41,"reset_at":null},"credits":{"state":"available","balance":"125.50"},"banked_resets":{"available_count":2,"details_complete":false,"items":[{"title":"Renderprobe Reset","expires_at":null}],"next_known_expiry_at":null}}})");
  auto scene = [&](int n) {
    page = n < 4 ? n / 2 : 0;
    theme = n % 2;
    overlay = n >= 4 && n < 12 ? (n - 4) / 2 + 1 : 0;
    if (n >= 18) overlay = 5;
    diagnostic = n == 12;
    calIndex = n == 13 ? 0 : n == 14 ? 4 : -1;
    focus = savedFocus;
    focus.remaining = 61000;
    focus.state = n == 2 || n == 3 ? Focus::Running : Focus::Idle;
    if (n == 15 || n == 16) {
      page = 1;
      focus.state = n == 15 ? Focus::Paused : Focus::Finished;
    }
    data["codex"]["ordinary_usage_allowed"] = n != 17;
  };
  auto rowHash = [&](int y) {
    uint32_t h = 2166136261U;
    for (int x = 0; x < 320; ++x)
      h = (h ^ canvas.readPixelValue(x, y)) * 16777619U;
    return h;
  };
  bool check = reference && framebufferReady;
  if (check)
    for (int n = 0; n < scenes; ++n) {
      scene(n);
      canvas.resetViewport();
      drawFrame();
      for (int y = 0; y < 240; ++y)
        reference[n * 240 + y] = rowHash(y);
      delay(0);
    }
  canvas.deleteSprite();
  framebufferReady = canvas.createSprite(320, FRAME_BAND_HEIGHT) != nullptr;
  uint32_t mismatches = 0;
  if (check && framebufferReady)
    for (int n = 0; n < scenes; ++n) {
      scene(n);
      for (int y = 0; y < 240; y += FRAME_BAND_HEIGHT) {
        canvas.setViewport(0, -y, 320, y + FRAME_BAND_HEIGHT);
        drawFrame();
        for (int row = y; row < y + FRAME_BAND_HEIGHT; ++row)
          if (rowHash(row) != reference[n * 240 + row])
            ++mismatches;
      }
      delay(0);
    }
  canvas.resetViewport();
  deserializeJson(data, original);
  page = savedPage;
  theme = savedTheme;
  overlay = savedOverlay;
  calIndex = savedCal;
  diagnostic = savedDiagnostic;
  focus = savedFocus;
  Serial.printf("DeskJockey render bands: checked=%s scenes=%d row_mismatches=%u buffer=%u\n",
                check && framebufferReady ? "true" : "false", scenes,
                mismatches, 320U * FRAME_BAND_HEIGHT);
}
#endif
bool clockVisible() {
  if (diagnostic || calIndex >= 0 || overlay == 2)
    return false;
#ifdef DJ_STANDALONE
  if (overlay == 4)
    return true;
#endif
  if (overlay == 3 || overlay == 5)
    return true;
  if (overlay == 1) {
    if (!clockValid(time(nullptr)))
      return false;
    for (JsonVariant item :
         data["codex"]["banked_resets"]["items"].as<JsonArray>())
      if (!item["expires_at"].isNull())
        return true;
    return false;
  }
  if (page == 1)
    return focus.state == Focus::Running;
  if (focus.state == Focus::Running || data["source"] == "live")
    return true;
  return clockValid(time(nullptr)) &&
         (!data["codex"]["five_hour"]["reset_at"].isNull() ||
          !data["codex"]["weekly"]["reset_at"].isNull() ||
          !data["codex"]["banked_resets"]["next_known_expiry_at"].isNull());
}
std::atomic<bool> refreshRequested{false};
void network(void *) {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("deskjockey");
  WiFi.setAutoReconnect(true);
  if (ssid.length())
    WiFi.begin(ssid.c_str(), password.c_str());
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "0.pool.ntp.org",
               "1.pool.ntp.org", "2.pool.ntp.org");
  uint32_t next = 0, backoff = 30000;
  bool mdns = false;
  for (;;) {
    uint32_t now = millis();
    if (WiFi.status() == WL_CONNECTED && !mdns)
      mdns = MDNS.begin("deskjockey");
    if (bridgeUrl.length() && (int32_t(now - next) >= 0 || refreshRequested)) {
      bool requestRefresh = refreshRequested.exchange(false);
      bool ok = false;
      String result;
      if (WiFi.status() == WL_CONNECTED) {
        if (!mdns)
          mdns = MDNS.begin("deskjockey");
        WiFiClient plain;
        WiFiClientSecure tls;
        tls.setCACert(ca.c_str());
        HTTPClient http;
        String url = bridgeUrl;
        bool https = url.startsWith("https://");
        if ((https && ca.length() && time(nullptr) > 1700000000) ||
            (!https && DJ_MOCK_HTTP && url.startsWith("http://"))) {
          http.setConnectTimeout(2500);
          http.setTimeout(3000);
          http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
          if (https)
            http.begin(tls, url + (requestRefresh ? "/api/v1/refresh"
                                                  : "/api/v1/snapshot"));
          else
            http.begin(plain, url + (requestRefresh ? "/api/v1/refresh"
                                                    : "/api/v1/snapshot"));
          http.addHeader("Authorization", String("Bearer ") + deviceToken);
          int code = requestRefresh ? http.POST("") : http.GET();
          if (requestRefresh) {
            next = now + 1000;
            http.end();
            continue;
          }
          if (code == 401 || code == 403) {
            JsonDocument denied;
            authRequiredSnapshot(denied, !https);
            serializeJson(denied, result);
            ok = true; // discard prior account data on revoked device auth
          } else if (code == 200 && http.getSize() > 0 &&
                     http.getSize() <= 8192) {
            result = http.getString();
            JsonDocument parsed;
            ok = parseSnapshot(parsed, result.c_str(), result.length(), https);
          }
          http.end();
        }
      }
      xSemaphoreTake(lock, portMAX_DELAY);
      shared.failed = !ok;
      if (ok) {
        shared.json = result;
        shared.received = now;
      }
      xSemaphoreGive(lock);
      backoff = ok ? 30000 : min(uint32_t(backoff * 2), uint32_t(300000));
      next = now + backoff;
    }
    vTaskDelay(pdMS_TO_TICKS(40));
  }
}
void action(Gesture g, int x, int y) {
  if (overlay) {
#ifdef DJ_STANDALONE
    if (overlay == 3 || overlay == 5) {
      if (g != Gesture::Tap)
        return;
      auto v = standaloneView();
      if (y >= 207)
        overlay = overlay == 5 ? 3 : 0;
      else if (overlay == 5) {
        if (y >= 122 && y < 204 && standaloneAccountAction(y < 163)) {
          wizard::portal = false;
          overlay = y < 163 ? 4 : 3;
        }
      } else if (y >= 78 && y < 118) {
        if (v.directMode && (v.authenticated || v.saved || v.storageError))
          overlay = 5;
        else {
          wizard::portal = !v.directMode;
          if (wizard::portal) standaloneOpenSetup();
          overlay = 4;
        }
      } else if (y >= 122 && y < 160) {
        if (x >= 160)
          calibration();
        else {
          brightness = brightness >= 255 ? 40 : min(255, brightness + 43);
          ledcWrite(0, brightness);
          saveSoon();
        }
      } else if (y >= 165 && y < 204) {
        if (x < 160)
          standaloneRefresh();
        else {
          wizard::portal = v.connected;
          if (!v.ap) standaloneOpenSetup();
          overlay = 4;
        }
      }
      dirty = true;
      return;
    }
    if (overlay == 4) {
      if (g != Gesture::Tap)
        return;
      auto v = standaloneView();
      if (y >= 205 && x < 160) {
        overlay = 0;
      } else if (y >= 205 && wizard::step == Step::Pending) {
        standaloneRenewCode();
      } else if (y >= 205) {
        if (wizard::step == Step::Portal && !v.seconds)
          standaloneOpenSetup();
        else if (v.ap || v.directMode || !v.connected) {
          wizard::portal = wizard::step != Step::Portal;
          if (wizard::portal && !v.ap)
            standaloneOpenSetup();
        }
      } else if (y >= 148 && y < 196 && wizard::step == Step::Login &&
                 v.connected && v.directMode && !v.authenticated &&
                 !v.starting && clockValid(time(nullptr)))
        standaloneBeginLogin();
      dirty = true;
      return;
    }
#endif
    if (overlay == 1 && (g == Gesture::Up || g == Gesture::Down)) {
      int count = data["codex"]["banked_resets"]["items"].size();
      resetOffset = constrain(resetOffset + (g == Gesture::Up ? 2 : -2), 0,
                              max(0, count - 2));
      dirty = true;
      return;
    }
    if (g != Gesture::Tap)
      return;
    if (y > 210) {
      overlay = 0;
    }
#ifndef DJ_STANDALONE
    else if (overlay == 3) {
      if (y >= 125 && y < 150) {
        brightness = brightness >= 255 ? 40 : min(255, brightness + 43);
        ledcWrite(0, brightness);
        saveSoon();
      }
      if (y >= 150 && y < 180)
        calibration();
      if (y >= 180) {
        refreshRequested = true;
      }
    }
#endif
    dirty = true;
    return;
  }
  if (navigate(g, page, themes, overlay)) {
    theme = themes[page];
    saveSoon();
  } else if (g == Gesture::Tap) {
    if (y < 30) {
      overlay = 3;
    } else if (page) {
      if (y > 185) {
        if (x > 210)
          focus.stop();
        else
          focus.toggle(millis());
      } else if (y >= 145 && y < 180) {
        focus.duration = (x < 160 ? 25 : 50) * 60000UL;
        focus.stop();
        saveSoon();
      } else
        focus.toggle(millis());
    } else if (y >= (theme ? 205 : 194)) {
      overlay = x < 160 ? 2 : 1;
      resetOffset = 0;
    }
  }
  dirty = true;
}
void setup() {
  Serial.begin(115200);
  for (int pin : {5, 27, 4, 22, 16, 17}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  pinMode(26, OUTPUT);
  digitalWrite(26, LOW);
  prefs.begin("deskjockey", false);
#if !defined(DJ_FORCE_MOCK) && !defined(DJ_STANDALONE)
  ssid = prefs.getString("ssid", DJ_SSID);
  password = prefs.getString("password", DJ_PASSWORD);
  bridgeUrl = prefs.getString("url", DJ_URL);
  deviceToken = prefs.getString("token", DJ_TOKEN);
  ca = prefs.getString("ca", DJ_CA);
  if (strlen(DJ_SSID)) {
    ssid = DJ_SSID;
    password = DJ_PASSWORD;
    bridgeUrl = DJ_URL;
    deviceToken = DJ_TOKEN;
    ca = DJ_CA;
    for (auto pair :
         {std::make_pair("ssid", ssid), std::make_pair("password", password),
          std::make_pair("url", bridgeUrl),
          std::make_pair("token", deviceToken), std::make_pair("ca", ca)})
      if (prefs.getString(pair.first) != pair.second)
        prefs.putString(pair.first, pair.second);
  }
#endif
  page = prefs.getInt("page", 0) % 2;
  themes[0] = prefs.getInt("theme0", 0) % 2;
  themes[1] = prefs.getInt("theme1", 0) % 2;
  theme = themes[page];
  brightness = constrain(prefs.getInt("light", 180), 40, 255);
  focus.duration = prefs.getInt("minutes", 25) * 60000UL;
  focus.stop();
  float values[6];
  if (prefs.getBytes(calKey().c_str(), values, sizeof values) ==
      sizeof values) {
    ax = values[0];
    bx = values[1];
    cx = values[2];
    ay = values[3];
    by = values[4];
    cy = values[5];
    calibrated = true;
  }
  lcd.init();
  lcd.setRotation(1);
  // RGB332 costs 76,800 bytes; RGB565 full-screen exceeds many ESP32 heap
  // blocks.
  canvas.setColorDepth(8);
  framebufferReady = canvas.createSprite(320, 240) != nullptr;
  if (!framebufferReady) {
    lcd.fillScreen(TFT_BLACK);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.drawString("DeskJockey: Bildpuffer fehlt", 8, 80, 2);
    Serial.println("DeskJockey ERROR: framebuffer allocation failed");
  }
  ledcSetup(0, 5000, 8);
  ledcAttachPin(21, 0);
  ledcWrite(0, brightness);
  touchSPI.begin(25, 39, 32, 33);
  touch.begin(touchSPI);
  touch.setRotation(0);
  lock = xSemaphoreCreateMutex();
#ifdef DJ_STANDALONE
  deserializeJson(data,
                  "{\"schema_version\":1,\"source\":\"live\",\"account\":{"
                  "\"id\":\"work\",\"label\":\"Arbeit\"},\"connection\":{"
                  "\"state\":\"loading\",\"fetched_at\":null},\"codex\":null}");
#else
  if (!bridgeUrl.length())
    deserializeJson(
        data,
        R"({"schema_version":1,"source":"mock","account":{"label":"Demo"},"connection":{"state":"ok","fetched_at":null},"codex":{"five_hour":{"remaining_percent":87,"reset_at":null},"weekly":{"remaining_percent":41,"reset_at":null},"credits":{"state":"available","balance":"125.50"},"banked_resets":{"available_count":2,"details_complete":false,"items":[{"title":"Mock Reset","expires_at":null}],"next_known_expiry_at":null}}})");
  else
    deserializeJson(
        data, "{\"source\":\"live\",\"connection\":{\"state\":\"loading\"}}");
#endif
  if (!calibrated)
    calibration();
#if defined(DJ_STANDALONE)
  prepareBandCanvas();
  standaloneStart([](const String &json, bool failed) {
    xSemaphoreTake(lock, portMAX_DELAY);
    shared.json = json;
    shared.failed = failed;
    shared.received = millis();
    xSemaphoreGive(lock);
  });
  overlay = 4;
#elif defined(DJ_FORCE_MOCK)
  WiFi.mode(WIFI_OFF);
#else
  xTaskCreatePinnedToCore(network, "deskjockey-net", 16384, nullptr, 1, nullptr,
                          0);
#endif
  Serial.printf(
      "DeskJockey DJ-28 | profile=%s | %dx%d | source=%s | calibration=%s\n",
      DJ_PROFILE == 0 ? "ILI9341" : "ST7789", lcd.width(), lcd.height(),
      data["source"] == "mock" ? "MOCK" : "live/setup",
      calibrated ? "saved" : "required");
  Serial.println(
      "DeskJockey USB: d=Displaytest c=Kalibrierung h=Heap s=Status");
}
void loop() {
  static TouchSequence sequence;
  static int rawx = 0, rawy = 0;
  static uint32_t lastTick = 0;
  uint32_t now = millis();
  Focus::State previousFocus = focus.state;
  focus.tick(now);
  if (focus.state != previousFocus)
    dirty = true;
  static int64_t refreshedExpiry = -1;
  int64_t expiry =
      data["codex"]["banked_resets"]["next_known_expiry_at"] | int64_t(-1);
  if (bridgeUrl.length() && expiryWarning(expiry, time(nullptr)) == 3 &&
      expiry != refreshedExpiry) {
    refreshedExpiry = expiry;
    refreshRequested = true;
  }
  if (Serial.available()) {
    char c = Serial.read();
#ifdef DJ_STANDALONE
    if (c == 'l')
      Serial.printf("DeskJockey USB login queued=%s\n",
                    standaloneBeginLogin() ? "true" : "false");
    if (c == 't')
      Serial.printf("DeskJockey USB transport probe queued=%s\n",
                    standaloneTestTransport() ? "true" : "false");
#endif
    if (c == 'c')
      calibration();
    if (c == 'd') {
      diagnostic = !diagnostic;
      dirty = true;
    }
    if (c == 'h')
      Serial.printf("Heap: %u\n", ESP.getFreeHeap());
    if (c == 's') {
      Serial.printf("DJ_DIAG "
                    "{\"uptime_ms\":%u,\"heap\":%u,\"min_heap\":%u,\"profile\":"
                    "%d,\"width\":%d,\"height\":%d,\"mock\":%s,\"calibrated\":%"
                    "s,\"calibration_target\":%d,\"page\":%d,\"theme\":%d,"
                    "\"focus_state\":%d}\n",
                    millis(), ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                    DJ_PROFILE, lcd.width(), lcd.height(),
                    data["source"] == "mock" ? "true" : "false",
                    calibrated ? "true" : "false",
                    calIndex < 0 ? 0 : calIndex + 1, page, theme,
                    int(focus.state));
#ifdef DJ_STANDALONE
      {
        auto net = standaloneView();
        Serial.printf(
            "DJ_NET "
            "{\"wifi\":%s,\"ap\":%s,\"clock\":%s,\"status\":%d,\"reason\":%d,"
            "\"ssid_length\":%d,\"password_length\":%d,\"station\":%d,"
            "\"authenticated\":%s,\"direct_mode\":%s,\"live_data\":%s,"
            "\"saved\":%s,\"restoring\":%s,\"storage_error\":%s,"
            "\"has_limits\":%s,\"direct_reads\":%u,\"service_status\":%d,\"hostname_ok\":%s,\"ip\":\"%s\","
            "\"rssi_dbm\":%d,\"channel\":%d,\"largest_block\":%u,"
            "\"worker_stack_free\":%u,\"server_stack_free\":%u}\n",
            net.connected ? "true" : "false", net.ap ? "true" : "false",
            clockValid(time(nullptr)) ? "true" : "false", net.wifiStatus,
            net.reason, net.ssidLength, net.passwordLength, int(WiFi.status()),
            net.authenticated ? "true" : "false", net.directMode ? "true" : "false",
            net.liveData ? "true" : "false", net.saved ? "true" : "false",
            net.restoring ? "true" : "false", net.storageError ? "true" : "false",
            net.hasLimits ? "true" : "false",
            net.directReads, net.serviceStatus,
            net.hostnameOk ? "true" : "false", WiFi.localIP().toString().c_str(),
            int(WiFi.RSSI()), int(WiFi.channel()),
            heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
            net.workerStackFree, net.serverStackFree);
      }
#endif
      Serial.printf("DJ_RENDER "
                    "{\"frames\":%u,\"buffer_ready\":%s,\"buffer_bits\":8,"
                    "\"buffer_bytes\":%u,\"bands\":%u,\"last_us\":%u,\"max_us\":%u}\n",
                    renderedFrames, framebufferReady ? "true" : "false",
                    320U * FRAME_BAND_HEIGHT, 240U / FRAME_BAND_HEIGHT,
                    lastRenderUs, maxRenderUs);
    }
  }
  if (touch.touched()) {
    TS_Point p = touch.getPoint();
    if (p.z > 250) {
      rawx = p.x;
      rawy = p.y;
      int x = constrain(int(ax * p.x + bx * p.y + cx), 0, 319),
          y = constrain(int(ay * p.x + by * p.y + cy), 0, 239);
      sequence.sample(x, y, now);
      if (diagnostic && now - lastTick > 200) {
        Serial.printf("Touch x=%d y=%d z=%d\n", p.x, p.y, p.z);
        lastTick = now;
      }
    }
  }
  Gesture released;
  if (sequence.release(now, released)) {
    if (diagnostic) {
      // Raw-value test must not consume hidden calibration targets or UI
      // actions.
    } else if (calIndex >= 0) {
      rx[calIndex] = rawx;
      ry[calIndex] = rawy;
      calIndex++;
      if (calIndex == 5)
        solveCalibration();
      else
        Serial.printf("DeskJockey calibration: target %d/5\n", calIndex + 1);
      dirty = true;
    } else
      action(released, sequence.startX, sequence.startY);
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  networkFailed = shared.failed;
  if (shared.json.length() && shared.json != payload) {
    payload = shared.json;
    deserializeJson(data, payload);
    dirty = true;
  }
  xSemaphoreGive(lock);
  if (pendingSave && now - saveAt > 1500) {
    prefs.putInt("page", page);
    prefs.putInt("theme0", themes[0]);
    prefs.putInt("theme1", themes[1]);
    prefs.putInt("light", brightness);
    prefs.putInt("minutes", focus.duration / 60000);
    pendingSave = false;
  }
#ifdef DJ_STANDALONE
  static bool offered = false, wasAP = false, restoring = false;
  static uint32_t lastSetupCheck = 0;
  if (!diagnostic && calIndex < 0 && now - lastSetupCheck >= 250) {
    lastSetupCheck = now;
    auto v = standaloneView();
    if (restoring && !v.restoring && !v.authenticated)
      offered = false;
    restoring = v.restoring;
    if (wasAP && v.connected && v.directMode)
      wizard::portal = false;
    wasAP = v.ap;
    if (!offered && !overlay && (v.ap || v.connected)) {
      offered = true;
      if (v.ap || (v.directMode && !v.authenticated && !v.restoring)) {
        wizard::portal = false;
        overlay = 4;
        dirty = true;
      }
    }
    if (overlay == 4 && !wizard::portal && !v.starting && v.authenticated && v.liveData && v.hasLimits) {
      overlay = page = 0;
      theme = themes[0];
      dirty = true;
    }
  }
#endif
  if (renderClock.due(now, dirty, clockVisible())) {
    render();
    renderClock.committed(now);
    dirty = false;
  }
  delay(5);
}
