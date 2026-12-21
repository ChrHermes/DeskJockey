#include "net/clip.h"
#include "logic.h"
#include "render_clock.h"
#include "snapshot.h"
#include "time_logic.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
#include <time.h>
using namespace deskjockey;
int main(int argc, char **argv) {
  // The retro illustration must stay between title bar and quota tracks.
  bool colors[12] = {};
  retro::clip([&](int x, int y, int c) {
    assert(x >= 0 && x < 120 && y >= 0 && y < 86);
    assert(c > 0 && c < 12);
    colors[c] = true;
  });
  for (int i = 1; i < 12; ++i)
    assert(colors[i]);
  // Regression: an unchanged mock view must stay on the LCD for a full minute.
  RenderClock display;unsigned frames=0;
  for(uint32_t ms=0;ms<=60000;ms+=5){
    if(display.due(ms,ms==0,false)){++frames;display.committed(ms);}
  }
  assert(frames==1);
  assert(display.due(60005,true,false)); // gestures/data invalidate immediately
  display.committed(60005);
  assert(!display.due(61004,false,true));
  assert(display.due(61005,false,true)); // a running focus still advances
  display.committed(0xFFFFFF00);
  assert(display.due(0x00000300,false,true)); // monotone rollover
  assert(gesture(2, 3) == Gesture::Tap);
  assert(gesture(-80, 10) == Gesture::Left);
  assert(gesture(80, 10) == Gesture::Right);
  assert(gesture(2, -40) == Gesture::Up);
  assert(gesture(2, 40) == Gesture::Down);
  assert(gesture(40, 40) == Gesture::None);
  assert(gesture(20, 0) == Gesture::None);
  TouchSequence touch;
  Gesture g;
  touch.sample(20, 20, 0);
  assert(!touch.release(50, g));
  touch.sample(21, 21, 60);
  assert(touch.release(141, g) && g == Gesture::Tap);
  assert(!touch.release(200, g));
  touch.sample(20, 20, 300);
  touch.sample(90, 22, 350);
  touch.sample(20, 20, 400);
  assert(touch.release(481, g) &&
         g == Gesture::Right); // return to start cannot become a tap
  int page = Limits, themes[PageCount] = {};
  assert(!navigate(Gesture::Right, page, themes, 1) && page == Limits);
  assert(navigate(Gesture::Right, page, themes, 0) && page == Overview);
  assert(navigate(Gesture::Down, page, themes, 0) && themes[Overview] == Orbit);
  assert(navigate(Gesture::Left, page, themes, 0) && page == Limits);
  assert(themes[Limits] == Mint && themes[Overview] == Orbit);
  for (int i = 0; i < PageCount; i++) {
    assert(page == i);
    int prior = themes[i];
    for (int t = 0; t < DesignCount; ++t) {
      assert(navigate(Gesture::Up, page, themes, 0));
      assert(themes[i] == (prior + t + 1) % DesignCount);
    }
    assert(navigate(Gesture::Left, page, themes, 0));
  }
  assert(page == Limits && overviewTarget(0, 60) == ClockPage);
  assert(overviewTarget(190, 60) == Timer && overviewTarget(150, 132) == Limits);
  for (int n : {26, 32}) {
    assert(scaleBand(0, n) == 0 && scaleBand(n-1, n) == 3);
    for (int k = 1; k < n; ++k)
      assert(scaleBand(k, n) >= scaleBand(k-1, n));
  }
  assert(expiryWarning(1797595200, 0) == -1);
  assert(expiryWarning(-1, 1797595200) == -1);
  assert(expiryWarning(1797595200, 1797595200) == 3);
  assert(expiryWarning(1797595200 + 86400, 1797595200) == 2);
  assert(expiryWarning(1797595200 + 172800, 1797595200) == 1);
  assert(expiryWarning(1797595200 + 172801, 1797595200) == 0);
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  struct tm local {};
  time_t winter = 1767225600, summer = 1782864000;
  localtime_r(&winter, &local);
  assert(local.tm_hour == 1 && local.tm_isdst == 0);
  localtime_r(&summer, &local);
  assert(local.tm_hour == 2 && local.tm_isdst == 1);
  time_t before = 1774745940, after = 1774746000;
  LimitReset spring(before, after);
  assert(std::string(spring.relative) == "Reset in 1 min");
  assert(std::string(spring.absolute) == "So, 29.03.  03:00 Uhr");
  constexpr int64_t now = 1797844397;
  LimitReset session(now, 1797852600), week(now, 1798021800);
  assert(std::string(session.relative) == "Reset in 2 h 17 min");
  assert(std::string(session.absolute) == "Mo, 21.12.  12:30 Uhr");
  assert(std::string(week.relative) == "Reset in 2 T 1 h 17 min");
  assert(std::string(week.absolute) == "Mi, 23.12.  11:30 Uhr");
  assert(std::string(LimitReset(now, now + 59).relative) == "Reset in <1 min");
  assert(std::string(LimitReset(now, now).relative) == "Termin erreicht");
  assert(std::string(LimitReset(now, now - 1).relative) == "Termin erreicht");
  assert(!LimitReset(now, 0).absolute[0] && !LimitReset(0, now).absolute[0]);
  assert(limitButtonsTop(Retro) == 215 && limitButtonsTop(Mint) == 194);
  localtime_r(&before, &local);
  assert(local.tm_hour == 1 && local.tm_min == 59);
  localtime_r(&after, &local);
  assert(local.tm_hour == 3 && local.tm_min == 0);
  Focus f;
  f.toggle(0);
  assert(f.state == Focus::Running);
  f.tick(1000);
  assert(f.remaining == 1499000);
  f.toggle(1000);
  assert(f.state == Focus::Paused);
  f.tick(100000);
  assert(f.remaining == 1499000);
  f.toggle(100000);
  f.tick(101000);
  assert(f.remaining == 1498000);
  f.tick(2000000);
  assert(f.state == Focus::Finished);
  f.stop();
  assert(f.state == Focus::Idle);
  f.duration = 50 * 60000;
  f.stop();
  assert(f.remaining == 3000000);
  f.toggle(0xFFFFFF00);
  f.tick(0x00000300);
  assert(f.remaining == 3000000 - 1024);
  // No wall-clock, page or network state enters this controller.
  for (int i = 1; i < argc; i++) {
    std::ifstream in(argv[i]);
    std::stringstream buffer;
    buffer << in.rdbuf();
    std::string json = buffer.str();
    JsonDocument d;
    assert(parseSnapshot(d, json.c_str(), json.size()));
    assert(d["source"] == "mock");
    std::string before;
    serializeJson(d, before);
    int theme = 0;
    theme = 1 - theme;
    std::string after;
    serializeJson(d, after);
    assert(before == after);
  }
  JsonDocument d;
  assert(!parseSnapshot(d, "{\"schema_version\":2}", 20));
  assert(!parseSnapshot(d, "{}", 9000));
  const char *live =
      R"({"schema_version":1,"source":"live","account":{},"connection":{"state":"loading"},"codex":null,"future_field":true})";
  assert(parseSnapshot(d, live, strlen(live), true));
  assert(!parseSnapshot(d, live, strlen(live), false));
  d["schema_version"] = 2;
  std::string invalid;
  serializeJson(d, invalid);
  assert(!parseSnapshot(d, invalid.c_str(), invalid.size()));
  authRequiredSnapshot(d, false);
  assert(d["codex"].isNull() && d["connection"]["state"] == "auth_required");
  std::string denied;
  serializeJson(d, denied);
  assert(parseSnapshot(d, denied.c_str(), denied.size()));
  std::cout << "DeskJockey: gestures, focus, rollover, shared snapshots OK\n";
}
