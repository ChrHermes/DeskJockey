#pragma once
#include <stdint.h>
#include <stdio.h>
#include <time.h>
namespace deskjockey {
inline bool clockValid(int64_t now) { return now >= 1700000000; }
inline const char *weekdayName(int i) {
  static const char *days[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
  return days[i];
}

struct LimitReset {
  char relative[32] = "Reset unbekannt", absolute[24] = "";

  LimitReset(int64_t now, int64_t stamp) {
    if (stamp <= 0)
      return;
    if (!clockValid(now)) {
      snprintf(relative, sizeof(relative), "Uhr nicht synchron");
      return;
    }
    time_t when = stamp;
    tm local{};
    if (int64_t(when) != stamp || !localtime_r(&when, &local))
      return;
    snprintf(absolute, sizeof(absolute), "%s, %02d.%02d.  %02d:%02d Uhr",
             weekdayName(local.tm_wday), local.tm_mday, local.tm_mon + 1,
             local.tm_hour, local.tm_min);
    // Elapsed time stays independent of daylight saving transitions.
    int64_t seconds = stamp - now;
    if (seconds <= 0)
      snprintf(relative, sizeof(relative), "Termin erreicht");
    else if (seconds < 60)
      snprintf(relative, sizeof(relative), "Reset in <1 min");
    else if (seconds > 99 * 86400)
      snprintf(relative, sizeof(relative), "Reset in >99 Tagen");
    else {
      unsigned minutes = (seconds + 59) / 60;
      unsigned d = minutes / 1440, h = minutes / 60 % 24, m = minutes % 60;
      if (d)
        snprintf(relative, sizeof(relative), "Reset in %u T %u h %u min", d, h,
                 m);
      else if (h)
        snprintf(relative, sizeof(relative), "Reset in %u h %u min", h, m);
      else
        snprintf(relative, sizeof(relative), "Reset in %u min", m);
    }
  }
};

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
