#pragma once
#include <stdint.h>
#include <time.h>

constexpr time_t kValidEpochMin = 1700000000;
bool validResolution(int minutes);
uint16_t normalizeResolutionMinutes(int minutes);
const char *timezoneSpecForNordpoolArea(const char *area);
time_t deliveryDayStart(time_t now, const char *area, int dayOffset = 0);
time_t localFetchTime(time_t now, int dayOffset = 0);
bool matchesUtcTime(const char *iso, time_t expected);
