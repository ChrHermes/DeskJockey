#pragma once
#include <stdint.h>
#include <stdlib.h>
namespace deskjockey {
enum class Gesture { None, Tap, Left, Right, Up, Down };
inline Gesture gesture(int dx, int dy) {
  int x = abs(dx), y = abs(dy);
  if (x < 12 && y < 12)
    return Gesture::Tap;
  if (x >= 35 && x * 10 >= y * 14)
    return dx < 0 ? Gesture::Left : Gesture::Right;
  if (y >= 35 && y * 10 >= x * 14)
    return dy < 0 ? Gesture::Up : Gesture::Down;
  return Gesture::None;
}
struct TouchSequence {
  bool down = false;
  int startX = 0, startY = 0, peakX = 0, peakY = 0;
  uint32_t seen = 0;
  void sample(int x, int y, uint32_t now) {
    if (!down) {
      startX = x;
      startY = y;
      peakX = peakY = 0;
      down = true;
    }
    int dx = x - startX, dy = y - startY;
    if (abs(dx) + abs(dy) > abs(peakX) + abs(peakY)) {
      peakX = dx;
      peakY = dy;
    }
    seen = now;
  }
  bool release(uint32_t now, Gesture &result) {
    if (!down || uint32_t(now - seen) <= 80)
      return false;
    down = false;
    result = gesture(peakX, peakY);
    return true;
  }
};
enum Page { Limits, Timer, ClockPage, Overview, PageCount };
enum Design { Mint, Retro, Signal, Paper, Orbit, DesignCount };
inline int limitButtonsTop(int design) { return design == Retro ? 215 : 194; }
inline int overviewTarget(int x, int y) {
  return y >= 132 ? Limits : x < 190 ? ClockPage : Timer;
}
inline int scaleBand(int index, int segments) {
  int position = 100 * index / segments;
  return position < 15 ? 0 : position < 27 ? 1 : position < 38 ? 2 : 3;
}
inline bool navigate(Gesture g, int &page, int (&themes)[PageCount], int overlay) {
  if (overlay)
    return false;
  if (g == Gesture::Left || g == Gesture::Right) {
    page = (page + (g == Gesture::Left ? 1 : PageCount - 1)) % PageCount;
    return true;
  }
  if (g == Gesture::Up || g == Gesture::Down) {
    themes[page] = (themes[page] + (g == Gesture::Up ? 1 : DesignCount - 1)) % DesignCount;
    return true;
  }
  return false;
}
struct Focus {
  enum State { Idle, Running, Paused, Finished } state = Idle;
  uint32_t duration = 25 * 60 * 1000UL, remaining = duration, last = 0;
  void tick(uint32_t now) {
    if (state == Running) {
      uint32_t elapsed = now - last;
      remaining = elapsed >= remaining ? 0 : remaining - elapsed;
      if (!remaining)
        state = Finished;
    }
    last = now;
  }
  void toggle(uint32_t now) {
    tick(now);
    if (state == Running)
      state = Paused;
    else {
      if (state != Paused)
        remaining = duration;
      state = Running;
    }
    last = now;
  }
  void stop() {
    state = Idle;
    remaining = duration;
  }
};
} // namespace deskjockey
