#pragma once
#include "net/clip.h"
#include <math.h>

// All colors are authored in sRGB and rounded to the LCD's RGB565 format.
namespace panel {
constexpr uint16_t rgb(uint32_t c) {
  return ((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 31);
}
constexpr uint16_t silver = 0xc618, navy = 0x0010;
struct Palette {
  uint16_t bg, card, fg, muted, accent, second, rail, onAccent;
  int radius;
  const char *name;
};
constexpr Palette designs[DesignCount] = {
    {rgb(0x0b121b), rgb(0x16232f), TFT_WHITE, rgb(0xb7c9d6), rgb(0x62f5bb),
     rgb(0x8ddcff), rgb(0x304151), 0x0000, 11, "Mint"},
    {silver, silver, TFT_BLACK, rgb(0x343448), navy, navy, TFT_DARKGREY,
     TFT_WHITE, 0, "Retro"},
    {rgb(0x111113), rgb(0x232326), rgb(0xfff8ee), rgb(0xc5c3c0), rgb(0xFA4D0F),
     rgb(0xffae67), rgb(0x434044), 0x0000, 2, "Signal"},
    {rgb(0xf7f3e7), rgb(0xebe6d7), rgb(0x102541), rgb(0x435372), rgb(0x174cb8),
     rgb(0x196771), rgb(0xc8c9c7), TFT_WHITE, 1, "Papier"},
    {rgb(0x100d22), rgb(0x251d41), rgb(0xf6f1ff), rgb(0xc8bce7), rgb(0xc5a1ff),
     rgb(0xff92c9), rgb(0x463867), rgb(0x170e28), 15, "Orbit"}};
Palette colors = designs[Mint];
time_t frameTime = 0;
void selectDesign() { colors = designs[theme]; }
void centered(String s, int cx, int y, int f = 2, int zoom = 1) {
  canvas.setTextSize(zoom);
  text(s, cx - canvas.textWidth(s, f) / 2, y, f);
  canvas.setTextSize(1);
}
void bevel(int x, int y, int w, int h, bool inset = false) {
  uint16_t light = inset ? TFT_DARKGREY : TFT_WHITE;
  uint16_t shade = inset ? TFT_WHITE : TFT_DARKGREY;
  canvas.drawFastHLine(x, y, w, light);
  canvas.drawFastVLine(x, y, h, light);
  canvas.drawFastHLine(x, y + h - 1, w, shade);
  canvas.drawFastVLine(x + w - 1, y, h, shade);
}
void tile(int x, int y, int w, int h, bool selected = false) {
  uint16_t bg = selected && theme != Retro ? colors.accent : colors.card;
  if (colors.radius)
    canvas.fillRoundRect(x, y, w, h, colors.radius, bg);
  else
    canvas.fillRect(x, y, w, h, bg);
  if (theme == Retro)
    bevel(x, y, w, h, selected);
  if (theme == Paper)
    canvas.drawFastHLine(x, y, w, colors.fg);
  canvas.setTextColor(selected && theme != Retro ? colors.onAccent : colors.fg,
                      bg);
}
void button(int x, int y, int w, int h, String label, bool active = false) {
  tile(x, y, w, h, active);
  centered(label, x + w / 2, y + (h - 16) / 2);
}
void header(String title, String detail) {
  uint16_t bg = theme == Retro ? navy : colors.bg;
  canvas.fillRect(0, 0, 320, 26, bg);
  canvas.setTextColor(theme == Retro ? TFT_WHITE : colors.fg, bg);
  if (theme == Signal) {
    for (int i = 0; i < 3; i++)
      canvas.fillRect(10 + i * 5, 6, 3, 14, colors.accent);
  }
  text(title, theme == Signal ? 32 : 9, 5);
  canvas.setTextColor(theme == Retro ? TFT_WHITE : colors.muted, bg);
  text(detail, theme == Retro ? 119 : 159, 9, 1);
  if (theme == Retro) {
    for (int x : {252, 274, 296}) {
      canvas.fillRect(x, 3, 20, 20, silver);
      bevel(x, 3, 20, 20);
    }
    canvas.fillRect(256, 17, 10, 2, TFT_BLACK);
    canvas.drawRect(278, 7, 11, 11, TFT_BLACK);
    canvas.drawFastHLine(278, 8, 11, TFT_BLACK);
    for (int i = 0; i < 2; ++i) {
      canvas.drawLine(301 + i, 8, 310 + i, 17, TFT_BLACK);
      canvas.drawLine(301 + i, 17, 310 + i, 8, TFT_BLACK);
    }
  } else {
    for (int i = 0; i < 3; i++) {
      canvas.drawFastHLine(288, 7 + 6 * i, 20, colors.muted);
      canvas.fillCircle(i == 1 ? 302 : 294, 7 + 6 * i, 2, colors.accent);
    }
  }
}
String timerText() {
  unsigned seconds = (focus.remaining + 999) / 1000;
  char value[16];
  snprintf(value, sizeof(value), "%02u:%02u", seconds / 60, seconds % 60);
  return value;
}
const char *timerState() {
  switch (focus.state) {
  case Focus::Running:
    return "Laeuft";
  case Focus::Paused:
    return "Pause";
  case Focus::Finished:
    return "Fertig!";
  default:
    return "Bereit";
  }
}
void meter(int x, int y, int w, int h, int filled, uint16_t color,
           bool segmented = false) {
  filled = constrain(filled, 0, w);
  int radius = theme == Orbit || theme == Mint ? h / 2 : 0;
  if (radius)
    canvas.fillRoundRect(x, y, w, h, radius, colors.rail);
  else
    canvas.fillRect(x, y, w, h, colors.rail);
  if (filled > 0) {
    if (radius && filled >= h)
      canvas.fillRoundRect(x, y, filled, h, radius, color);
    else
      canvas.fillRect(x, y, filled, h, color);
  }
  if (segmented)
    for (int i = 1; i < 24; i++)
      canvas.drawFastVLine(x + i * w / 24, y, h, colors.card);
}
// One revolution, clockwise from twelve. Cache the unit circle, since the
// display is drawn in bands and sin/cos are expensive on the controller.
struct Circle {
  int8_t x[60], y[60];
  Circle() {
    for (int k = 0; k < 60; ++k) {
      x[k] = lroundf(100 * sinf(k * 0.104719755f));
      y[k] = lroundf(-100 * cosf(k * 0.104719755f));
    }
  }
};
void ring(int x, int y, int radius, float percent, uint16_t accent) {
  static const Circle unit;
  int count = percent > 0 ? max(1, int(percent * 0.6f + 0.5f)) : 0;
  for (int k = 0; k < 60; ++k)
    canvas.fillCircle(x + unit.x[k] * radius / 100,
                      y + unit.y[k] * radius / 100, k < count ? 2 : 1,
                      k < count ? accent : colors.rail);
}
void focusPage() {
  header("Fokus", data["source"] == "mock" ? "MOCK" : "LOKAL");
  float progress = 100.f * (focus.duration - focus.remaining) / focus.duration;
  if (theme == Orbit) {
    ring(72, 85, 47, progress, colors.second);
    canvas.setTextColor(colors.second, colors.bg);
    centered(String(progress, 0) + "%", 72, 74, 4);
    canvas.setTextColor(colors.fg, colors.bg);
    centered(timerText(), 218, 55, 4, 2);
    canvas.setTextColor(colors.accent, colors.bg);
    centered(timerState(), 218, 111);
  } else {
    canvas.setTextColor(colors.accent, colors.bg);
    centered(timerState(), 160, 37);
    canvas.setTextColor(colors.fg, colors.bg);
    centered(timerText(), 160, 61, 4, 2);
    meter(18, 124, 284, 9, int(2.84f * progress), colors.accent,
          theme == Signal || theme == Retro);
  }
  button(12, 146, 144, 34, "25 min", focus.duration == 1500000);
  button(164, 146, 144, 34, "50 min", focus.duration == 3000000);
  button(12, 188, 192, 42,
         focus.state == Focus::Running  ? "Pause"
         : focus.state == Focus::Paused ? "Weiter"
                                        : "Start",
         true);
  button(212, 188, 96, 42, "Beenden");
}
String statusText() {
  bool mock = data["source"] == "mock";
  String state = data["connection"]["state"] | "loading";
  bool offline = WiFi.status() != WL_CONNECTED || networkFailed;
  String info = mock                       ? "MOCK"
                : offline                  ? "OFFLINE"
                : state == "ok"            ? "LIVE  " + ageText()
                : state == "auth_required" ? "ANMELDEN"
                                           : "KEINE LIVE-DATEN";
  if (accountWarning())
    info = "! " + info;
#ifdef DJ_STANDALONE
  auto net = standaloneView();
  if (net.restoring)
    info = "VERBINDE ...";
  if (net.storageError)
    info = "! SPEICHER";
#endif
  return info;
}
String percent(float n) {
  return n < 0 ? "--" : n > 0 && n < 1 ? "<1%" : String(n, 0) + "%";
}
uint16_t limitColor(float n, int i) {
  return n < 0                  ? colors.muted
         : n < 15               ? rgb(theme == Paper ? 0xb1001a : 0xff4653)
         : n < 30               ? rgb(theme == Paper ? 0x974200 : 0xffb33e)
         : i && theme != Signal ? colors.second
                                : colors.accent;
}
void retroMeter(int x, int y, int count, int h, float n) {
  static const uint16_t scale[] = {rgb(0xcf1014), rgb(0xe97404), rgb(0xb7b700),
                                   rgb(0x008600)};
  bevel(x, y, 9 * count + 4, h + 6, true);
  int filled = constrain(int(n * count / 100 + 0.5f), 0, count);
  for (int k = 0; n > 0 && k < max(1, filled); k++)
    canvas.fillRect(x + 3 + 9 * k, y + 3, 7, h, scale[scaleBand(k, count)]);
}
float remaining(int i) {
  return data["codex"][i ? "weekly" : "five_hour"]["remaining_percent"] | -1.0f;
}
void dashboard() {
  header(theme == Retro ? "Codex Usage" : "Codex", statusText());
  if (theme == Retro) {
    static const uint16_t palette[] = {silver, 0x9492, 0x632c,    0x5224,
                                       0x942a, 0xe66e, 0xff73,    0x2107,
                                       0x6333, 0xc61f, TFT_WHITE, TFT_BLACK};
    retro::clip([](int x, int y, int c) {
      canvas.drawPixel(100 + x, 27 + y, palette[c]);
    });
    bevel(7, 113, 306, 2, true);
  }
  JsonVariant c = data["codex"];
  for (int i = 0; i < 2; ++i) {
    float n = remaining(i);
    String pct = percent(n);
    String label = i ? "Woche" : "5 Stunden";
    JsonVariant stamp = c[i ? "weekly" : "five_hour"]["reset_at"];
    LimitReset reset(frameTime, stamp | int64_t(0));
    if (theme == Retro) {
      int y = 115 + i * 49;
      canvas.setTextColor(TFT_BLACK, silver);
      text(label, 10, y);
      retroMeter(9, y + 16, 26, 12, n);
      text(pct, 252, y + 8, 4);
      int cy = y + 40;
      canvas.fillCircle(15, cy, 5, navy);
      canvas.fillCircle(15, cy, 4, TFT_WHITE);
      canvas.drawFastVLine(15, cy - 3, 4, navy);
      canvas.drawLine(15, cy, 17, cy + 2, navy);
      canvas.setTextColor(navy, silver);
      text(reset.relative, 26, cy - 3, 1);
      canvas.setTextColor(rgb(0x282834), silver);
      text(reset.absolute, 185, cy - 3, 1);
    } else if (theme == Orbit || theme == Paper) {
      int cx = i ? 238 : 82;
      uint16_t col = limitColor(n, i);
      if (theme == Orbit) {
        ring(cx, 95, 58, n, col);
        canvas.setTextColor(colors.fg, colors.bg);
        centered(label, cx, 70);
        canvas.setTextColor(col, colors.bg);
        centered(pct, cx, 96, 4);
      } else {
        if (i == 0) {
          canvas.drawFastVLine(160, 47, 126, colors.rail);
          canvas.drawFastHLine(10, 33, 300, colors.fg);
        }
        canvas.setTextColor(colors.fg, colors.bg);
        centered(label, cx, 50);
        canvas.setTextColor(col, colors.bg);
        centered(pct, cx, 81, 4, 2);
        meter(cx - 61, 142, 122, 5, n > 0 ? max(1, int(n * 1.22f)) : 0, col);
      }
      canvas.setTextColor(colors.fg, colors.bg);
      centered(reset.relative, cx, 162, 1);
      canvas.setTextColor(colors.muted, colors.bg);
      centered(reset.absolute, cx, 178, 1);
    } else {
      int y = 31 + 81 * i;
      uint16_t col = limitColor(n, i);
      tile(9, y, 302, 75);
      if (theme == Signal)
        canvas.fillRect(9, y, 4, 75, colors.accent);
      text(label, 22, y + 9, 4);
      canvas.setTextColor(col, colors.card);
      text(pct, 296 - canvas.textWidth(pct, 4), y + 9, 4);
      meter(22, y + 41, 274, 8, n > 0 ? max(1, int(274 * n / 100)) : 0, col,
            theme == Signal);
      canvas.setTextColor(colors.fg, colors.card);
      text(reset.relative, 19, y + 58, 1);
      canvas.setTextColor(colors.muted, colors.card);
      text(reset.absolute, 174, y + 58, 1);
    }
  }
  JsonVariant b = c["banked_resets"], cr = c["credits"];
  String balance = cr["state"] == "available"   ? cr["balance"].as<String>()
                   : cr["state"] == "unlimited" ? "unbegr."
                   : cr["state"] == "empty"     ? "0"
                                                : "--";
  String count =
      b["available_count"].isNull() ? "--" : b["available_count"].as<String>();
  int warn =
      expiryWarning(b["next_known_expiry_at"] | int64_t(-1), time(nullptr));
  int y = limitButtonsTop(theme);
  button(9, y, 148, 239 - y, "Credits  " + shortText(balance, 9));
  button(163, y, 148, 239 - y,
         String(warn > 0 ? "! Resets  " : "Resets  ") + shortText(count, 5));
  if (focus.state != Focus::Idle) {
    canvas.setTextColor(colors.accent, colors.bg);
    text(focus.state == Focus::Finished
             ? "Fertig!"
             : String(focus.state == Focus::Paused ? "|| " : "> ") +
                   String((focus.remaining + 59999) / 60000) + "m",
         theme == Retro ? 10 : 105, theme == Retro ? 39 : 9, 1);
  }
}
struct LocalClock {
  tm local{};
  bool valid;
  char hm[8] = "--:--", date[36] = "Zeit nicht synchron", seconds[4] = "--";
  LocalClock()
      : valid(clockValid(frameTime) && localtime_r(&frameTime, &local)) {
    if (!valid)
      return;
    strftime(hm, sizeof(hm), "%H:%M", &local);
    strftime(seconds, sizeof(seconds), "%S", &local);
    snprintf(date, sizeof(date), "%s, %02d.%02d.%04d",
             weekdayName(local.tm_wday), local.tm_mday, local.tm_mon + 1,
             local.tm_year + 1900);
  }
};
void dial(const tm &t, int cx, int cy, int r) {
  auto stroke = [&](float tick, int inner, int outer, uint16_t col,
                    int weight) {
    float angle = tick * 0.104719755f;
    float dx = sinf(angle), dy = -cosf(angle);
    if (weight) {
      for (int j = inner; j <= outer; j++)
        canvas.fillCircle(cx + lroundf(j * dx), cy + lroundf(j * dy), weight,
                          col);
    } else {
      canvas.drawLine(cx + lroundf(inner * dx), cy + lroundf(inner * dy),
                      cx + lroundf(outer * dx), cy + lroundf(outer * dy), col);
    }
  };
  canvas.fillCircle(cx, cy, r, theme == Retro ? TFT_WHITE : colors.card);
  for (int i = 0; i < 60; i++)
    stroke(i, r - (i % 5 == 0 ? 10 : 4), r - 2,
           i % 5 == 0 ? colors.fg : colors.muted, i % 5 == 0);
  stroke((t.tm_hour % 12) * 5 + t.tm_min / 12.f, -3, r / 2, colors.fg, 2);
  stroke(t.tm_min, -4, r - 15, colors.accent, 1);
  stroke(t.tm_sec, -12, r - 9, theme == Retro ? rgb(0xcc1515) : colors.second,
         0);
  canvas.fillCircle(cx, cy, 4, colors.accent);
}
void clockPage() {
  LocalClock now;
  header("Uhr", data["source"] == "mock" ? "MOCK" : "BERLIN");
  canvas.setTextColor(colors.fg, colors.bg);
  if (!now.valid) {
    centered(now.hm, 160, 79, 4, 2);
    centered(now.date, 160, 148);
    return;
  }
  if (theme == Retro || theme == Orbit) {
    if (theme == Retro)
      bevel(8, 38, 164, 162, true);
    dial(now.local, 90, 119, 74);
    centered(now.hm, 243, 79, 4);
    canvas.setTextColor(colors.accent, colors.bg);
    centered(now.date, 243, 116);
    centered("Berlin", 243, 144, 1);
  } else {
    if (theme == Signal) {
      tile(10, 48, 140, 96);
      tile(170, 48, 140, 96);
      char hours[3], minutes[3];
      strftime(hours, sizeof(hours), "%H", &now.local);
      strftime(minutes, sizeof(minutes), "%M", &now.local);
      centered(hours, 80, 61, 4, 3);
      canvas.setTextColor(colors.accent, colors.card);
      centered(minutes, 240, 61, 4, 3);
      for (int y : {82, 108})
        canvas.fillCircle(160, y, 4, colors.accent);
    } else {
      centered(now.hm, 145, 60, 4, 3);
      canvas.setTextColor(colors.accent, colors.bg);
      text(now.seconds, 251, 103, 4);
    }
    canvas.setTextColor(colors.fg, colors.bg);
    centered(now.date, 160, 158, 4);
    meter(14, 195, 292, 4, 292 * now.local.tm_sec / 59, colors.accent,
          theme == Signal);
  }
  for (int i = 0; i < 7; ++i) {
    int day = (i + 1) % 7;
    bool today = day == now.local.tm_wday;
    int x = 13 + 42 * i;
    if (today)
      canvas.fillRoundRect(x, 207, 40, 28, 4, colors.accent);
    canvas.setTextColor(today ? colors.onAccent : colors.muted,
                        today ? colors.accent : colors.bg);
    centered(weekdayName(day), x + 20, 213);
  }
}
void overview() {
  LocalClock now;
  header("Uebersicht", statusText());
  canvas.setTextColor(colors.fg, colors.bg);
  centered(now.hm, 96, 44, 4, 2);
  canvas.setTextColor(colors.muted, colors.bg);
  centered(now.date, 96, 101);
  tile(190, 36, 121, 88);
  centered("FOKUS", 250, 47, 1);
  canvas.setTextColor(colors.accent, colors.card);
  centered(timerText(), 250, 64, 4);
  canvas.setTextColor(colors.fg, colors.card);
  centered(timerState(), 250, 97);
  if (theme == Retro)
    bevel(9, 132, 302, 2, true);
  else
    tile(9, 133, 302, 99);
  for (int i = 0; i < 2; ++i) {
    int y = 146 + i * 43;
    float n = remaining(i);
    canvas.setTextColor(colors.fg, colors.card);
    text(i ? "Woche" : "5 Stunden", 20, y + 7);
    if (theme == Retro)
      retroMeter(104, y + 4, 15, 15, n);
    else
      meter(104, y + 10, 134, 10, n > 0 ? max(1, int(134 * n / 100)) : 0,
            limitColor(n, i), theme == Signal);
    String pct = percent(n);
    text(pct, 303 - canvas.textWidth(pct, 4), y + 2, 4);
  }
}
#ifdef DJ_STANDALONE
void settings(bool confirm) {
  auto v = standaloneView();
  header(confirm ? "Konto verwalten" : "Einstellungen",
         v.directMode ? "DIREKT" : "BRIDGE");
  canvas.setTextColor(colors.fg, colors.bg);
  if (confirm) {
    text("Konto wechseln?", 12, 40, 4);
    text("Beide Aktionen entfernen das bisherige", 12, 78);
    text("Konto von diesem DeskJockey.", 12, 97);
    bool ready = v.connected && clockValid(time(nullptr));
    button(10, 122, 300, 38,
           ready ? "Neues Konto per QR" : "WLAN und Uhrzeit erforderlich",
           ready);
    button(10, 166, 300, 38, "Nur abmelden");
  } else {
    text(String(v.connected ? "WLAN OK" : "Offline") +
             (clockValid(frameTime) ? "   /   Uhr OK" : "   /   Uhr wartet"),
         12, 32);
    text(v.storageError ? "Speicherfehler"
         : v.restoring  ? "Konto wird verbunden ..."
         : v.saved      ? "Anmeldung gespeichert"
         : v.directMode ? "Kein Konto gespeichert"
                        : "Bridge aktiv",
         12, 53);
    bool same = true;
    for (int choice : themes)
      same = same && choice == theme;
    tile(202, 29, 108, 44, same);
    centered(colors.name, 256, 32);
    centered(same ? "Alle Seiten" : "Fuer alle", 256, 55, 1);
    button(10, 78, 300, 38,
           v.directMode
               ? (v.saved || v.authenticated ? "Konto wechseln / abmelden"
                                             : "Konto verbinden")
               : "Bridge einrichten",
           true);
    button(10, 122, 146, 37,
           "Helligkeit " + String(brightness * 100 / 255) + "%");
    button(164, 122, 146, 37, "Kalibrieren");
    button(10, 165, 146, 37, "WLAN wechseln", true);
    button(164, 165, 146, 37, "Web-Setup");
  }
  canvas.setTextColor(colors.accent, colors.bg);
  text("< Zurueck", 12, 214);
  if (!confirm) text("Aktualisieren", 184, 214);
}
#endif
} // namespace panel
