#pragma once
#include "app_types.h"

constexpr uint32_t kFirstRetryMs = 30000;
constexpr uint32_t kMaxRetryMs = 1800000;
constexpr time_t kDailyRetrySec = 600;
uint32_t nextBackoff(uint32_t previousMs);
time_t nextDailyFetch(time_t now, const PriceState &state, const char *area, bool justAttempted);

struct FetchSchedule {
  time_t daily = 0;
  uint32_t lastAttemptMs = 0;
  uint32_t retryMs = 0;

  bool due(time_t now, uint32_t uptime, bool online, bool restored, bool hasCurrent) const;
  void recordAttempt(time_t now, uint32_t uptime, bool failed, const PriceState &state, const char *area);
};
