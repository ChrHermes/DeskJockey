// Host-side layout test and optional PPM contact sheet for all pages.
// Reuses TFT_eSPI font tables. Rounded corners and line rasterization are
// approximations; the controller also compares band rendering at boot.
#include "logic.h"
#include "time_logic.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <ctime>
#include <iostream>
#include <string>
#include <vector>
#define PROGMEM
#include "Font16.c"
#include "Font32rle.c"
#include "glcdfont.c"
using std::max;
using std::min;
using std::string;
using std::to_string;
using namespace deskjockey;
using String = std::string;
String fmt(const char *s) { return s; }
String fmt(int n) { return to_string(n); }
String fmt(float n, int) { return to_string(int(std::round(n))); }
#define String(...) fmt(__VA_ARGS__)
#define constrain(x, a, b) std::clamp(x, a, b)
constexpr int TFT_DARKGREY = 0x7bef, TFT_WHITE = 65535, TFT_BLACK = 0,
              WL_CONNECTED = 1;
int theme = 0;
bool networkFailed = false;
struct {
  int status() { return 1; }
} WiFi;
Focus focus;
JsonDocument data;
bool accountWarning() { return false; }
string ageText() { return "28s"; }
string shortText(string s, int n) { return s.substr(0, n); }

struct Screen {
  unsigned short a[240][320];
  int fg = 0, size = 1;
  void drawPixel(int x, int y, int c) {
    assert(x >= 0 && x < 320 && y >= 0 && y < 240);
    a[y][x] = c;
  }
  void fillRoundRect(int x, int y, int w, int h, int r, int c) {
    for (int i = 0; i < w; i++)
      for (int j = 0; j < h; j++) {
        int dx = max(0, r - min(i, w - 1 - i)),
            dy = max(0, r - min(j, h - 1 - j));
        if (dx * dx + dy * dy <= r * r)
          drawPixel(x + i, y + j, c);
      }
  }
  void fillRect(int x, int y, int w, int h, int c) {
    fillRoundRect(x, y, w, h, 0, c);
  }
  void drawFastHLine(int x, int y, int w, int c) { fillRect(x, y, w, 1, c); }
  void drawFastVLine(int x, int y, int h, int c) { fillRect(x, y, 1, h, c); }
  void drawRect(int x, int y, int w, int h, int c) {
    drawFastHLine(x, y, w, c);
    drawFastHLine(x, y + h - 1, w, c);
    drawFastVLine(x, y, h, c);
    drawFastVLine(x + w - 1, y, h, c);
  }
  void drawLine(int x, int y, int xx, int yy, int c) {
    int n = std::max(1, std::max(abs(xx - x), abs(yy - y)));
    for (int i = 0; i <= n; ++i)
      drawPixel(x + lround((xx - x) * i / double(n)),
                y + lround((yy - y) * i / double(n)), c);
  }
  void fillCircle(int x, int y, int r, int c) {
    for (int i = -r; i <= r; i++)
      for (int j = -r; j <= r; j++)
        if (i * i + j * j <= r * r + r / 2)
          drawPixel(x + i, y + j, c);
  }
  void setTextColor(int c, int) { fg = c; }
  void setTextSize(int s) { size = s; }
  int width(int c, int f) {
    return f == 1 ? 6 : f == 2 ? widtbl_f16[c - 32] : widtbl_f32[c - 32];
  }
  int textWidth(string s, int f) {
    int n = 0;
    for (int c : s)
      n += width(c, f);
    return n * size;
  }
} canvas;
std::vector<string> drawnText;
void text(string s, int x, int y, int f = 2) {
  drawnText.push_back(s);
  int t = canvas.size;
  assert(x >= 0 && x + canvas.textWidth(s, f) <= 320);
  for (int c : s) {
    int w = canvas.width(c, f);
    auto p = [&](int i, int j) {
      canvas.fillRect(x + t * i, y + t * j, t, t, canvas.fg);
    };
    if (f == 1) {
      for (int i = 0; i < 5; i++)
        for (int j = 0; j < 8; j++)
          if (font[c * 5 + i] & (1 << j))
            p(i, j);
    }
    if (f == 2) {
      auto a = chrtbl_f16[c - 32];
      for (int j = 0; j < 16; j++)
        for (int i = 0; i < w - 1; i++)
          if (a[j * ((w + 6) / 8) + i / 8] & (128 >> (i % 8)))
            p(i, j);
    }
    if (f == 4) {
      auto a = chrtbl_f32[c - 32];
      int n = 0;
      while (n < w * 26) {
        int v = *a++;
        for (int i = 0; i <= (v & 127); ++i, ++n)
          if (v & 128)
            p(n % w, n / w);
      }
    }
    x += w * t;
  }
}
#include "panel.h"
void drawPage(int p) {
  drawnText.clear();
  canvas.fillRect(0, 0, 320, 240, panel::colors.bg);
  switch (p) {
  case Limits:
    panel::dashboard();
    break;
  case Timer:
    panel::focusPage();
    break;
  case ClockPage:
    panel::clockPage();
    break;
  case Overview:
    panel::overview();
    break;
  }
}
int main(int argc, char **argv) {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  static_assert(panel::designs[Signal].accent == panel::rgb(0xFA4D0F));
  assert(!panel::LocalClock().valid);
  for (theme = 0; theme < DesignCount; theme++) {
    panel::selectDesign();
    for (int p = 0; p < PageCount; p++)
      drawPage(p);
    assert(panel::limitColor(4, 0) != panel::limitColor(90, 0));
  }
  panel::frameTime = 1797844397;
  assert(string(panel::LocalClock().hm) == "10:13");
  assert(string(panel::LocalClock().date) == "Mo, 21.12.2026");
  assert(panel::percent(.25f) == "<1%" && panel::percent(-1) == "--");
  for (theme = 0; theme < DesignCount; theme++) {
    panel::selectDesign();
    data["codex"]["five_hour"]["reset_at"] = 1797852600;
    data["codex"]["weekly"]["reset_at"] = 1798021800;
    drawPage(Limits);
    for (auto line : {"Reset in 2 h 17 min", "Mo, 21.12.  12:30 Uhr",
                      "Reset in 2 T 1 h 17 min", "Mi, 23.12.  11:30 Uhr"})
      assert(std::count(drawnText.begin(), drawnText.end(), line) == 1);
    for (int delta : {-1, 0, 59, 3600, 604740, 8639940}) {
      data["codex"]["five_hour"]["reset_at"] = panel::frameTime + delta;
      data["codex"]["weekly"]["reset_at"] = panel::frameTime + delta;
      drawPage(Limits);
    }
    for (float n : {0.f, 0.5f, 7.f, 100.f}) {
      data["codex"]["five_hour"]["remaining_percent"] = n;
      data["codex"]["weekly"]["remaining_percent"] = n;
      drawPage(Limits);
      drawPage(Overview);
    }
  }
  if (argc != 2 || string(argv[1]) != "--preview")
    return 0;
  focus.state = Focus::Running;
  focus.remaining = 1042000;
  deserializeJson(
      data,
      R"({"source":"mock","connection":{"state":"ok"},"codex":{"five_hour":{"remaining_percent":87,"reset_at":1797852600},"weekly":{"remaining_percent":24,"reset_at":1798021800},"credits":{"state":"available","balance":"125.50"},"banked_resets":{"available_count":2}}})");
  constexpr int w = 332 * PageCount + 12, h = 252 * DesignCount + 12;
  printf("P6\n%d %d\n255\n", w, h);
  static Screen screens[DesignCount][PageCount];
  for (theme = 0; theme < DesignCount; theme++) {
    panel::selectDesign();
    for (int p = 0; p < PageCount; p++) {
      drawPage(p);
      screens[theme][p] = canvas;
    }
  }
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      int a = x % 332, b = y % 252;
      int c = (a < 12 || b < 12) ? panel::rgb(0x44464b)
                                 : screens[y / 252][x / 332].a[b - 12][a - 12];
      putchar((c >> 11) * 255 / 31);
      putchar(((c >> 5) & 63) * 255 / 63);
      putchar((c & 31) * 255 / 31);
    }
}
