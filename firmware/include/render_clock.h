#pragma once
#include <stdint.h>
namespace deskjockey {
// Static views have no periodic refresh. Clock-driven views update at most 1 Hz.
struct RenderClock {
  uint32_t last = 0;
  bool due(uint32_t now, bool invalidated, bool clockVisible) const {
    return invalidated || (clockVisible && uint32_t(now - last) >= 1000);
  }
  void committed(uint32_t now) { last = now; }
};
}
