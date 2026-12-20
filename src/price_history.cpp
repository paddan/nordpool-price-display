#include "nordpool_ma_store.h"
#include "price_state_utils.h"
#include "time_utils.h"
#include <math.h>

bool updateHistory(MovingAverageStore &store, const MarketKey &market, const PriceState &state) {
  if (!state.count || !validResolution(state.resolutionMinutes))
    return false;
  const int step = state.resolutionMinutes * 60;
  const int window = kMovingAverageWindowHours * 60 / state.resolutionMinutes;
  bool valid = store.magic == kMovingAverageStoreMagic && store.version == kMovingAverageStoreVersion &&
               sameMarket(store.market, market) && store.resolutionMinutes == state.resolutionMinutes &&
               store.count > 0 && store.count <= window && store.head < window &&
               (store.count == window || store.head == store.count) && store.lastSlot % step == 0 &&
               store.lastSlot >= state.points[0].startsAt - step &&
               store.lastSlot <= state.points[state.count - 1].startsAt;
  for (int i = 0; valid && i < store.count; ++i)
    valid = isfinite(store.values[i]);
  if (!valid) {
    store = MovingAverageStore();
    store.market = market;
    store.resolutionMinutes = state.resolutionMinutes;
  }
  bool changed = false;
  for (size_t i = 0; i < state.count; ++i) {
    const auto &p = state.points[i];
    if (p.startsAt <= store.lastSlot) {
      // Correct revised prices already in the rolling window without counting them twice.
      const int age = static_cast<int>((store.lastSlot - p.startsAt) / step);
      if (age >= store.count)
        continue;
      const int pos = (store.head + window - 1 - age) % window;
      if (store.values[pos] == p.rawPricePerKwh)
        continue;
      store.values[pos] = p.rawPricePerKwh;
    } else {
      store.values[store.head] = p.rawPricePerKwh;
      store.head = static_cast<uint16_t>((store.head + 1) % window);
      if (store.count < window)
        ++store.count;
      store.lastSlot = p.startsAt;
    }
    changed = true;
  }
  return changed;
}

float movingAverageValue(const MovingAverageStore &store) {
  double sum = 0;
  for (size_t i = 0; i < store.count; ++i)
    sum += store.values[i];
  return store.count ? static_cast<float>(sum / store.count) : 0;
}
