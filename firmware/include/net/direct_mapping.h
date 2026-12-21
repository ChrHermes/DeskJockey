#pragma once
#include <ArduinoJson.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
namespace deskjockey {
inline bool hasLiveLimits(JsonVariantConst snapshot) {
  auto codex = snapshot["codex"];
  return snapshot["source"] == "live" && snapshot["connection"]["state"] == "ok" &&
         (codex["five_hour"]["remaining_percent"].is<float>() ||
          codex["weekly"]["remaining_percent"].is<float>());
}
// UTC-only RFC3339 conversion. No local timezone or wall-clock inference.
inline int64_t utcExpiry(JsonVariantConst v) {
  if (v.is<int64_t>())
    return v.as<int64_t>() >= 0 ? v.as<int64_t>() : -1;
  if (!v.is<const char *>())
    return -1;
  int y, m, d, h, mi, s;
  const char *p = v.as<const char *>();
  int n = 0;
  if (sscanf(p, "%d-%d-%dT%d:%d:%d%n", &y, &m, &d, &h, &mi, &s, &n) != 6 ||
      y < 1970 || m < 1 || m > 12 || d < 1 || d > 31 || h < 0 || h > 23 ||
      mi < 0 || mi > 59 || s < 0 || s > 59)
    return -1;
  const int md[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool leap = (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
  if (d > md[m - 1] + (m == 2 && leap))
    return -1;
  p += n;
  if (*p == '.') {
    ++p;
    while (*p >= '0' && *p <= '9')
      ++p;
  }
  int offset = 0;
  if (*p == 'Z' && p[1] == 0) {
  } else if ((*p == '+' || *p == '-') && strlen(p) == 6) {
    int oh, om;
    if (sscanf(p + 1, "%d:%d", &oh, &om) != 2 || oh > 23 || om > 59)
      return -1;
    offset = (oh * 60 + om) * 60 * (*p == '-' ? -1 : 1);
  } else
    return -1;
  y -= m <= 2;
  int era = y / 400;
  unsigned yo = y - era * 400;
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yo * 365 + yo / 4 - yo / 100 + doy;
  return (int64_t(era) * 146097 + doe - 719468) * 86400 + h * 3600 + mi * 60 +
         s - offset;
}
// Keep the ArduinoJson member proxy so set() creates missing fields.
template <typename Member>
inline void setTimestamp(Member &&dst, int64_t stamp) {
  if (stamp < 0)
    dst.set(nullptr);
  else
    dst.set(stamp);
}
inline void mapDirectSnapshot(JsonDocument &out, JsonVariantConst raw,
                              JsonVariantConst details, int64_t fetched,
                              const char *label) {
  out.clear();
  out["schema_version"] = 1;
  out["source"] = "live";
  out["provider"] = "codex-direct-experimental";
  out["account"]["id"] = "work";
  out["account"]["label"] = label;
  out["account"]["plan"] = raw["plan_type"];
  out["connection"]["state"] = "ok";
  out["connection"]["fetched_at"] = fetched;
  out["calendar"]["state"] = "disabled";
  out["calendar"]["events"].to<JsonArray>();
  JsonObject c = out["codex"].to<JsonObject>();
  c["five_hour"] = nullptr;
  c["weekly"] = nullptr;
  auto rate = raw["rate_limit"];
  for (const char *key : {"primary_window", "secondary_window"}) {
    auto w = rate[key];
    const char *target = w["limit_window_seconds"] == 18000    ? "five_hour"
                         : w["limit_window_seconds"] == 604800 ? "weekly"
                                                               : nullptr;
    if (!target)
      continue;
    JsonVariantConst used = w["used_percent"];
    if (used.is<float>() && std::isfinite(used.as<double>()) &&
        used.as<double>() >= 0 && used.as<double>() <= 100)
      c[target]["remaining_percent"] = 100 - used.as<double>();
    else
      c[target]["remaining_percent"] = nullptr;
    setTimestamp(c[target]["reset_at"], utcExpiry(w["reset_at"]));
  }
  c["ordinary_usage_allowed"] =
      rate["allowed"].is<bool>() ? rate["allowed"] : JsonVariantConst();
  c["limit_status"] = raw["rate_limit_reached_type"]["type"];
  c["spend_control_reached"] = raw["spend_control"]["limit_reached"];
  auto cr = raw["credits"];
  const char *state = "unknown";
  const char *balance = cr["balance"].is<const char *>()
                            ? cr["balance"].as<const char *>()
                            : nullptr;
  if (cr.is<JsonObjectConst>() && cr["has_credits"].is<bool>() &&
      cr["unlimited"].is<bool>()) {
    if (cr["unlimited"] == true)
      state = "unlimited";
    else if (balance && strlen(balance) <= 96) {
      char *end;
      double value = strtod(balance, &end);
      if (end != balance && !*end && std::isfinite(value) && value >= 0 &&
          ((value > 0) == cr["has_credits"].as<bool>()))
        state = value > 0 ? "available" : "empty";
    } else if (!balance)
      state = cr["has_credits"] == true ? "available" : "unavailable";
  }
  c["credits"]["state"] = state;
  c["credits"]["balance"] = nullptr;
  if ((!strcmp(state, "available") || !strcmp(state, "empty")) && balance)
    c["credits"]["balance"] = balance;
  JsonObject b = c["banked_resets"].to<JsonObject>();
  JsonVariantConst count = raw["rate_limit_reset_credits"]["available_count"];
  // A successful detail lookup is fresher and carries its own authoritative
  // count.
  if (details["available_count"].is<int64_t>() &&
      details["available_count"].as<int64_t>() >= 0)
    count = details["available_count"];
  bool known = count.is<int64_t>() && count.as<int64_t>() >= 0;
  if (known)
    b["available_count"] = count;
  else
    b["available_count"] = nullptr;
  struct Row {
    int64_t expiry;
    JsonVariantConst value;
  };
  std::vector<Row> rows;
  for (JsonVariantConst r : details["credits"].as<JsonArrayConst>())
    if (r["status"] == "available" && r["reset_type"] == "codex_rate_limits")
      rows.push_back({utcExpiry(r["expires_at"]), r});
  std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
    return (a.expiry < 0 ? INT64_MAX : a.expiry) <
           (b.expiry < 0 ? INT64_MAX : b.expiry);
  });
  bool complete =
      known && count.as<int64_t>() == int64_t(rows.size()) &&
      rows.size() <= 12 &&
      (details["credits"].is<JsonArrayConst>() || count.as<int64_t>() == 0);
  int64_t next = -1;
  JsonArray items = b["items"].to<JsonArray>();
  for (size_t i = 0; i < rows.size(); i++) {
    if (rows[i].expiry < 0)
      complete = false;
    else if (next < 0 || rows[i].expiry < next)
      next = rows[i].expiry;
    if (i >= 12)
      continue;
    JsonObject item = items.add<JsonObject>();
    const char *title = rows[i].value["title"] | "Rate-Limit-Reset";
    std::string trimmed(title);
    if (trimmed.size() > 64)
      trimmed = trimmed.substr(0, 63) + "~";
    item["title"] = trimmed;
    setTimestamp(item["expires_at"], rows[i].expiry);
  }
  b["details_complete"] = complete;
  setTimestamp(b["next_known_expiry_at"], next);
}
} // namespace deskjockey
