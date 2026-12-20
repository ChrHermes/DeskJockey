#pragma once
#include <ArduinoJson.h>
#include <math.h>
namespace deskjockey {
inline void authRequiredSnapshot(JsonDocument &d, bool mock) {
  d.clear();
  d["schema_version"] = 1;
  d["source"] = mock ? "mock" : "live";
  d["account"]["id"] = "work";
  d["account"]["label"] = "Geraeteauth";
  d["account"]["plan"] = nullptr;
  d["connection"]["state"] = "auth_required";
  d["connection"]["fetched_at"] = nullptr;
  d["codex"] = nullptr;
  d["calendar"]["state"] = "disabled";
  d["calendar"]["events"].to<JsonArray>();
}

inline bool optionalTimestamp(JsonVariantConst v) {
  return v.isNull() || (v.is<int64_t>() && v.as<int64_t>() >= 0);
}
inline bool optionalString(JsonVariantConst v, size_t bytes) {
  return v.isNull() ||
         (v.is<const char *>() && strlen(v.as<const char *>()) <= bytes);
}
inline bool oneOf(const char *value,
                  std::initializer_list<const char *> choices) {
  for (auto choice : choices)
    if (!strcmp(value, choice))
      return true;
  return false;
}
// Same parser runs on ESP32 and in host tests against contracts/fixtures.
inline bool parseSnapshot(JsonDocument &dest, const char *json, size_t length,
                          bool allowLive = true) {
  if (length > 8192)
    return false;
  JsonDocument d;
  if (deserializeJson(d, json, length, DeserializationOption::NestingLimit(12)))
    return false;
  if (!d["schema_version"].is<int>() || d["schema_version"].as<int>() != 1)
    return false;
  const char *source = d["source"] | "";
  if (strcmp(source, "mock") && (strcmp(source, "live") || !allowLive))
    return false;
  if (!d["connection"].is<JsonObject>() || !d["account"].is<JsonObject>())
    return false;
  if (!oneOf(d["connection"]["state"] | "",
             {"ok", "stale", "offline", "auth_required", "loading", "error"}) ||
      !optionalTimestamp(d["connection"]["fetched_at"]))
    return false;
  if (!optionalString(d["account"]["label"], 128))
    return false;
  JsonVariant c = d["codex"];
  if (!c.isNull() && !c.is<JsonObject>())
    return false;
  for (const char *key : {"five_hour", "weekly"}) {
    JsonVariant w = c[key], n = w["remaining_percent"];
    if (!w.isNull() && !w.is<JsonObject>())
      return false;
    if (!n.isNull() && (!n.is<float>() || !isfinite(n.as<float>()) ||
                        n.as<float>() < 0 || n.as<float>() > 100))
      return false;
    if (!optionalTimestamp(w["reset_at"]))
      return false;
  }
  if (!c.isNull()) {
    if (!oneOf(c["credits"]["state"] | "",
               {"available", "empty", "unlimited", "unavailable", "unknown"}) ||
        !optionalString(c["credits"]["balance"], 384))
      return false;
    JsonVariant b = c["banked_resets"];
    JsonVariant count = b["available_count"];
    if (!count.isNull() && (!count.is<int64_t>() || count.as<int64_t>() < 0))
      return false;
    if (!b["details_complete"].is<bool>() ||
        !optionalTimestamp(b["next_known_expiry_at"]))
      return false;
    JsonVariant rows = b["items"];
    if (!rows.is<JsonArray>() || rows.size() > 12)
      return false;
    for (JsonVariant item : rows.as<JsonArray>())
      if (!item.is<JsonObject>() || !optionalString(item["title"], 256) ||
          !optionalTimestamp(item["expires_at"]))
        return false;
  }
  dest = std::move(d);
  return true;
}
} // namespace deskjockey
