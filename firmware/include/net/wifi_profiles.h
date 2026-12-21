#pragma once
#include <stdint.h>
#include <string.h>

namespace deskjockey {
// Fixed-size records allow both networks to be replaced in one NVS write.
struct WifiProfile {
  char name[33] = {};
  char key[64] = {};

  bool valid() const {
    return name[0] && !name[32] && !key[63] && strlen(key) >= 8;
  }
};

struct WifiProfiles {
  WifiProfile primary, fallback;

  // Slot order is part of the existing NVS layout. Never rotate by recency.
  bool assign(const WifiProfile &candidate, bool secondary) {
    if (!candidate.valid() || (secondary && !primary.valid()))
      return false;
    const auto &other = secondary ? primary : fallback;
    if (!strcmp(candidate.name, other.name))
      return false;
    (secondary ? fallback : primary) = candidate;
    return true;
  }
  bool retryDue(bool setupOpen, uint32_t elapsed) const {
    return primary.valid() && !setupOpen && elapsed >= 16000;
  }
};

enum class WifiPhase { Idle, Queued, Disconnecting, Joining };
enum class WifiAction { Wait, Disconnect, Join, Save, Rollback };

struct WifiTrial {
  WifiPhase phase = WifiPhase::Idle;
  uint32_t since = 0;
  bool active() const { return phase != WifiPhase::Idle; }
  void start(uint32_t now) {
    phase = WifiPhase::Queued;
    since = now;
  }
  WifiAction tick(uint32_t now, bool connected, bool matches) {
    uint32_t elapsed = now - since;
    // Allow the HTTPS response to leave before changing radio channels.
    if (phase == WifiPhase::Queued && elapsed >= 800) {
      phase = WifiPhase::Disconnecting;
      since = now;
      return WifiAction::Disconnect;
    }
    if (phase == WifiPhase::Disconnecting && !connected) {
      phase = WifiPhase::Joining;
      since = now;
      return WifiAction::Join;
    }
    if (phase == WifiPhase::Joining && connected && matches) {
      phase = WifiPhase::Idle;
      return WifiAction::Save;
    }
    if (active() && elapsed >= 30000) {
      phase = WifiPhase::Idle;
      return WifiAction::Rollback;
    }
    return WifiAction::Wait;
  }
};
} // namespace deskjockey
