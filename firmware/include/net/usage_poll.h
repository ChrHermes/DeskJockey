#pragma once
#include <algorithm>
#include <stdint.h>
namespace deskjockey {
constexpr uint32_t USAGE_INTERVAL_MS = 30000;
constexpr uint32_t USAGE_COOLDOWN_MS = 5000;

// Keep the start-to-start cadence even when the ESP32 spends seconds in TLS.
// Never catch up by issuing multiple requests after a long operation.
inline uint32_t usageWait(uint32_t started, uint32_t finished) {
  const uint32_t elapsed = finished - started;
  return elapsed >= USAGE_INTERVAL_MS - USAGE_COOLDOWN_MS
             ? USAGE_COOLDOWN_MS
             : USAGE_INTERVAL_MS - elapsed;
}
inline uint32_t usageRetry(uint32_t previous, uint32_t retryAfter) {
  const uint32_t delay = previous >= 450000 ? 900000 : previous * 2;
  return std::max(delay, retryAfter);
}
} // namespace deskjockey
