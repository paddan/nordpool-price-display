#include "time_utils.h"
#include <string.h>

namespace {
bool eastern(const char *area) {
  return !strcmp(area, "FI") || !strcmp(area, "EE") || !strcmp(area, "LV") || !strcmp(area, "LT");
}
} // namespace

bool validResolution(int minutes) { return minutes == 15 || minutes == 30 || minutes == 60; }

uint16_t normalizeResolutionMinutes(int minutes) {
  return validResolution(minutes) ? static_cast<uint16_t>(minutes) : 60;
}

const char *timezoneSpecForNordpoolArea(const char *area) {
  return eastern(area) ? "EET-2EEST,M3.5.0/3,M10.5.0/4" : "CET-1CEST,M3.5.0/2,M10.5.0/3";
}

time_t deliveryDayStart(time_t now, const char *area, int dayOffset) {
  // Nord Pool delivery dates always start at midnight CET/CEST, also for FI and the Baltics.
  struct tm local;
  if (now < kValidEpochMin || !localtime_r(&now, &local))
    return 0;
  const int startHour = eastern(area) ? 1 : 0;
  local.tm_mday += dayOffset - (local.tm_hour < startHour ? 1 : 0);
  local.tm_hour = startHour;
  local.tm_min = local.tm_sec = 0;
  local.tm_isdst = -1;
  return mktime(&local);
}

time_t localFetchTime(time_t now, int dayOffset) {
  struct tm local;
  if (now < kValidEpochMin || !localtime_r(&now, &local))
    return 0;
  local.tm_mday += dayOffset;
  local.tm_hour = 13;
  local.tm_min = local.tm_sec = 0;
  local.tm_isdst = -1;
  return mktime(&local);
}

bool matchesUtcTime(const char *iso, time_t expected) {
  struct tm utc;
  char stamp[20];
  if (!iso || !gmtime_r(&expected, &utc) || !strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%S", &utc) ||
      strncmp(iso, stamp, 19))
    return false;
  const char *suffix = iso + 19;
  if (*suffix == '.' && suffix[1] == '0') {
    ++suffix;
    while (*suffix == '0')
      ++suffix;
  }
  return !strcmp(suffix, "Z") || !strcmp(suffix, "+00:00");
}
