#pragma once
#include <stdint.h>
namespace deskjockey {
inline bool clockValid(int64_t now) { return now >= 1700000000; }
// -1 unknown, 0 normal, 1 <=48h, 2 <=24h, 3 reached.
inline int expiryWarning(int64_t expires, int64_t now) {
  if (!clockValid(now) || expires < 0)
    return -1;
  if (expires <= now)
    return 3;
  if (expires - now <= 86400)
    return 2;
  if (expires - now <= 172800)
    return 1;
  return 0;
}
} // namespace deskjockey
