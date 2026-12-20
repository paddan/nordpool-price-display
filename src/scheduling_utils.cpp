#include "scheduling_utils.h"
#include "price_state_utils.h"
#include "time_utils.h"

uint32_t nextBackoff(uint32_t previousMs) {
  if (!previousMs)
    return kFirstRetryMs;
  return previousMs >= kMaxRetryMs / 2 ? kMaxRetryMs : previousMs * 2;
}

time_t nextDailyFetch(time_t now, const PriceState &state, const char *area, bool justAttempted) {
  if (now < kValidEpochMin)
    return 0;
  const time_t today = localFetchTime(now);
  if (now < today)
    return today;
  if (coversInterval(state, deliveryDayStart(now, area, 1), deliveryDayStart(now, area, 2)))
    return localFetchTime(now, 1);
  return justAttempted ? now + kDailyRetrySec : now;
}

bool FetchSchedule::due(time_t now, uint32_t uptime, bool online, bool restored, bool hasCurrent) const {
  if (!online)
    return false;
  if (restored || (daily && now >= daily))
    return true;
  return retryMs ? uptime - lastAttemptMs >= retryMs : !hasCurrent;
}

void FetchSchedule::recordAttempt(time_t now, uint32_t uptime, bool failed, const PriceState &state,
                                  const char *area) {
  retryMs = failed ? nextBackoff(retryMs) : 0;
  lastAttemptMs = uptime;
  if (failed && daily && daily <= now) {
    daily = now + kDailyRetrySec;
  } else if (!failed || !daily) {
    daily = nextDailyFetch(now, state, area, true);
  }
}
