#include "net/wifi_profiles.h"
#include "net/usage_poll.h"
#include "net/setup_flow.h"
#include "net/direct_mapping.h"
#include "net/auth_poll.h"
#include "snapshot.h"
#include <cassert>
#include <iostream>
using namespace deskjockey;
void testWifiChange() {
  WifiProfiles profiles;
  WifiProfile home, work;
  strcpy(home.name, "home");
  strcpy(home.key, "test-only");
  strcpy(work.name, "work");
  strcpy(work.key, "test-only");
  assert(home.valid() && !profiles.primary.valid());
  assert(!profiles.assign(work, true));
  assert(profiles.assign(home, false));
  assert(profiles.assign(work, true));
  assert(!profiles.assign(home, true));
  assert(!profiles.assign(work, false));
  strcpy(work.key, "new-test-key");
  assert(profiles.assign(work, true));
  assert(!strcmp(profiles.fallback.key, "new-test-key"));
  assert(!strcmp(profiles.primary.name, "home"));
  assert(!strcmp(profiles.primary.key, "test-only"));
  strcpy(home.name, "new-home");
  assert(profiles.assign(home, false));
  assert(!strcmp(profiles.fallback.name, "work"));
  assert(!profiles.retryDue(true, 32000));
  assert(!profiles.retryDue(false, 15999));
  assert(profiles.retryDue(false, 16000));

  WifiTrial trial;
  trial.start(UINT32_MAX - 500);
  assert(trial.tick(100, true, true) == WifiAction::Wait);
  assert(trial.tick(400, true, true) == WifiAction::Disconnect);
  assert(trial.tick(500, true, true) == WifiAction::Wait);
  assert(trial.tick(600, false, false) == WifiAction::Join);
  assert(trial.tick(700, true, false) == WifiAction::Wait);
  assert(trial.tick(30600, false, false) == WifiAction::Rollback);
  assert(!trial.active());
  trial.start(0);
  assert(trial.tick(800, false, false) == WifiAction::Disconnect);
  assert(trial.tick(900, false, false) == WifiAction::Join);
  assert(trial.tick(2000, true, true) == WifiAction::Save);
  assert(!trial.active());
  // A connected station and cached live values must not hide a manual AP.
  assert(setupStep(true,true,true,true,true,false,false) == Step::Wifi);
  assert(setupStep(true,true,true,true,true,false,true) == Step::Portal);
}

int main() {
  testWifiChange();
  assert(usageWait(0, 0) == 30000);
  assert(usageWait(1234, 8234) == 23000);
  assert(usageWait(UINT32_MAX - 999, 6000) == 23000);
  assert(usageWait(1, 29501) == 5000);
  assert(usageWait(0, 40000) == 5000);
  assert(usageRetry(30000, 0) == 60000);
  assert(usageRetry(60000, 0) == 120000);
  assert(usageRetry(480000, 0) == 900000);
  assert(usageRetry(30000, 1800000) == 1800000);
  assert(setupStep(true,false,true,false,false,false,false) == Step::Wifi);
  assert(setupStep(true,false,true,false,false,false,true) == Step::Portal);
  assert(setupStep(false,false,true,false,false,false,false) == Step::Wait);
  assert(setupStep(false,true,false,false,false,false,false) == Step::Portal);
  assert(setupStep(false,true,true,false,false,false,false) == Step::Login);
  assert(setupStep(false,true,true,false,false,true,false) == Step::Pending);
  assert(setupStep(false,true,true,true,false,false,false) == Step::Fetch);
  assert(setupStep(false,true,true,true,true,false,false) == Step::Ready);
  assert(setupStep(false,true,true,true,true,false,true) == Step::Portal);
  assert(wifiPayload(std::string("DeskJockey-abcd-12"), std::string("0123456789ab"))
         == "WIFI:T:WPA;S:DeskJockey-abcd-12;P:0123456789ab;;");
  assert(authPollTransient(-1) && authPollTransient(408) &&
         authPollTransient(429) && authPollTransient(503));
  assert(!authPollTransient(200) && !authPollTransient(400) &&
         !authPollTransient(401) && !authPollTransient(403) &&
         !authPollTransient(404));
  assert(authPollRetryWait(900000, 5000, 0) == 10000);
  assert(authPollRetryWait(900000, 60000, 0) == 60000);
  assert(authPollRetryWait(900000, 5000, 120000) == 120000);
  assert(authPollRetryWait(100, 5000, 120000) == 100);
  assert(authPollRetryWait(0, 5000, 0) == 0);
  assert(authCodeRemaining(900001, 1) == 0);
  assert(authCodeRemaining(900002, 1) == 0);
  assert(authCodeRemaining(3, UINT32_MAX - 6) == 899990);
  JsonDocument raw, details, out, parsed;
  deserializeJson(
      raw,
      R"({"plan_type":"plus","rate_limit":{"allowed":true,"primary_window":{"used_percent":59,"limit_window_seconds":604800,"reset_at":2000000000},"secondary_window":{"used_percent":13,"limit_window_seconds":18000,"reset_at":1}},"credits":{"has_credits":true,"unlimited":false,"balance":"125.50"},"rate_limit_reset_credits":{"available_count":2}})");
  deserializeJson(
      details,
      R"({"available_count":2,"credits":[{"id":"NEVER-EXPOSE-ID","status":"available","reset_type":"codex_rate_limits","expires_at":"2026-12-25T18:00:00Z"},{"id":"NEVER-EXPOSE-ID","status":"available","reset_type":"codex_rate_limits","expires_at":"2026-12-24T18:00:00+01:00"}]})");
  mapDirectSnapshot(out, raw.as<JsonVariantConst>(),
                    details.as<JsonVariantConst>(), 1797595200, "Arbeit");
  assert(hasLiveLimits(out.as<JsonVariantConst>()));
  JsonDocument probe = out;
  probe["connection"]["state"] = "stale";
  assert(!hasLiveLimits(probe.as<JsonVariantConst>()));
  probe["connection"]["state"] = "ok";
  probe["codex"]["weekly"] = nullptr;
  probe["codex"]["five_hour"]["remaining_percent"] = 0;
  assert(hasLiveLimits(probe.as<JsonVariantConst>()));
  probe["codex"]["five_hour"] = nullptr;
  assert(!hasLiveLimits(probe.as<JsonVariantConst>()));
  assert(out["codex"]["five_hour"]["remaining_percent"] == 87);
  assert(out["codex"]["weekly"]["remaining_percent"] == 41);
  assert(out["codex"]["five_hour"]["reset_at"] == 1);
  assert(out["codex"]["weekly"]["reset_at"] == 2000000000);
  JsonVariantConst bank = out["codex"]["banked_resets"];
  assert(bank["items"][0]["expires_at"] == 1798131600);
  assert(bank["next_known_expiry_at"] == 1798131600);
  assert(out["codex"]["credits"]["state"] == "available");
  assert(out["codex"]["banked_resets"]["available_count"] == 2);
  assert(out["codex"]["banked_resets"]["details_complete"] == true);
  std::string json;
  serializeJson(out, json);
  assert(json.find("NEVER-EXPOSE") == std::string::npos);
  assert(parseSnapshot(parsed, json.c_str(), json.size()));
  assert(parsed["codex"]["five_hour"]["reset_at"] == 1);
  assert(parsed["codex"]["weekly"]["reset_at"] == 2000000000);
  raw["rate_limit"]["secondary_window"]["reset_at"] = nullptr;
  details.clear();
  mapDirectSnapshot(out, raw.as<JsonVariantConst>(),
                    details.as<JsonVariantConst>(), 1797595200, "Arbeit");
  assert(out["codex"]["banked_resets"]["available_count"] == 2);
  assert(out["codex"]["banked_resets"]["details_complete"] == false);
  assert(out["codex"]["five_hour"]["reset_at"].isNull());
  assert(out["codex"]["weekly"]["reset_at"] == 2000000000);
  raw["rate_limit"]["secondary_window"]["limit_window_seconds"] = nullptr;
  mapDirectSnapshot(out, raw.as<JsonVariantConst>(),
                    details.as<JsonVariantConst>(), 1, "Arbeit");
  assert(out["codex"]["five_hour"].isNull());
  raw["credits"]["balance"] = "0";
  mapDirectSnapshot(out, raw.as<JsonVariantConst>(),
                    details.as<JsonVariantConst>(), 1, "Arbeit");
  assert(out["codex"]["credits"]["state"] == "unknown");
  raw["credits"]["has_credits"] = false;
  mapDirectSnapshot(out, raw.as<JsonVariantConst>(),
                    details.as<JsonVariantConst>(), 1, "Arbeit");
  assert(out["codex"]["credits"]["state"] == "empty");
  raw["credits"]["balance"] = nullptr;
  mapDirectSnapshot(out, raw.as<JsonVariantConst>(),
                    details.as<JsonVariantConst>(), 1, "Arbeit");
  assert(out["codex"]["credits"]["state"] == "unavailable");
  JsonDocument stamp;
  stamp["time"] = "2026-12-24T18:00:00+01:00";
  int64_t berlin = utcExpiry(stamp["time"]);
  stamp["time"] = "2026-12-24T17:00:00Z";
  assert(utcExpiry(stamp["time"]) == berlin);
  stamp["time"] = "2026-02-30T00:00:00Z";
  assert(utcExpiry(stamp["time"]) < 0);
  stamp["time"] = nullptr;
  assert(utcExpiry(stamp["time"]) < 0);
  std::cout << "DeskJockey direct mapping: windows, credits, reset details, "
               "UTC, bounded contract OK\n";
}
