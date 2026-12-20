#pragma once
#include <algorithm>
#include <stdint.h>
namespace deskjockey {
constexpr uint32_t AUTH_CODE_LIFETIME_MS = 900000;
inline uint32_t authCodeRemaining(uint32_t now, uint32_t started) {
  uint32_t age = now - started;
  return age >= AUTH_CODE_LIFETIME_MS ? 0 : AUTH_CODE_LIFETIME_MS - age;
}
inline bool authPollTransient(int status) {
  return status < 0 || status == 408 || status == 429 || status >= 500;
}
inline uint32_t authPollRetryWait(uint32_t remaining, uint32_t interval,
                                 uint32_t retryAfter) {
  return std::min(remaining, std::max(interval, std::max(10000U, retryAfter)));
}
} // namespace deskjockey
