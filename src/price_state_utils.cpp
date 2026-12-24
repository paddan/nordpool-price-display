#include "price_state_utils.h"
#include "time_utils.h"
#include <string.h>

namespace {
time_t coverageEnd(const PriceState &state) {
  return state.count ? state.points[state.count - 1].startsAt + state.resolutionMinutes * 60 : 0;
}
} // namespace

bool sameMarket(const MarketKey &a, const MarketKey &b) {
  return !strncmp(a.apiUrl, b.apiUrl, sizeof(a.apiUrl)) && !strncmp(a.area, b.area, sizeof(a.area)) &&
         !strncmp(a.currency, b.currency, sizeof(a.currency));
}

int findPricePointIndex(const PriceState &state, time_t now) {
  if (!state.count || !validResolution(state.resolutionMinutes) || now < kValidEpochMin ||
      now < state.points[0].startsAt || now >= coverageEnd(state))
    return -1;
  // Both cache and network readers validate that intervals are consecutive.
  const size_t index = (now - state.points[0].startsAt) / (state.resolutionMinutes * 60);
  return index < state.count ? static_cast<int>(index) : -1;
}

int findCheapestPeriod(const PriceState &state, int from, int minutes, float &averagePrice) {
  if (from < 0 || !validResolution(state.resolutionMinutes))
    return -1;
  const int length = minutes / state.resolutionMinutes;
  if (length < 1)
    return -1;
  int best = -1;
  for (int start = from; start + length <= static_cast<int>(state.count); ++start) {
    float sum = 0;
    for (int i = 0; i < length; ++i)
      sum += state.points[start + i].price;
    const float average = sum / length;
    if (best < 0 || average < averagePrice) {
      best = start;
      averagePrice = average;
    }
  }
  return best;
}

bool coversInterval(const PriceState &state, time_t start, time_t end) {
  return start < end && state.count && state.points[0].startsAt <= start && coverageEnd(state) >= end;
}

bool wouldReduceCoverage(const PriceState &fetched, const PriceState &current, time_t now) {
  if (findPricePointIndex(fetched, now) < 0)
    return true;
  return findPricePointIndex(current, now) >= 0 && coverageEnd(fetched) < coverageEnd(current);
}

bool hasNewPriceInfo(const PriceState &fetched, const PriceState &current) {
  if (fetched.count != current.count || fetched.resolutionMinutes != current.resolutionMinutes)
    return true;
  for (size_t i = 0; i < fetched.count; ++i) {
    if (fetched.points[i].startsAt != current.points[i].startsAt ||
        fetched.points[i].rawPricePerKwh != current.points[i].rawPricePerKwh)
      return true;
  }
  return false;
}

void keepPreviousDay(PriceState &fetched, const PriceState &current) {
  if (!fetched.count || fetched.count >= current.count ||
      fetched.resolutionMinutes != current.resolutionMinutes ||
      coverageEnd(fetched) != coverageEnd(current))
    return;
  // Both series are consecutive and end together, so only the earlier intervals are missing.
  const size_t earlier = current.count - fetched.count;
  for (size_t i = fetched.count; i-- > 0;)
    fetched.points[i + earlier] = fetched.points[i];
  for (size_t i = 0; i < earlier; ++i)
    fetched.points[i] = current.points[i];
  fetched.count = current.count;
}
