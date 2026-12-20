#include "nordpool_ma_store.h"
#include "logging_utils.h"
#include "storage_utils.h"
#include <SPIFFS.h>

namespace {
constexpr char kMovingAveragePath[] = "/nordpool_ma.bin";
}

float updateMovingAverage(const MarketKey &market, const PriceState &state) {
  MovingAverageStore store;
  const bool mounted = ensureSpiffsMounted();
  if (mounted && SPIFFS.exists(kMovingAveragePath)) {
    File file = SPIFFS.open(kMovingAveragePath, FILE_READ);
    if (!file || file.size() != sizeof(store) ||
        file.read(reinterpret_cast<uint8_t *>(&store), sizeof(store)) != sizeof(store))
      store.magic = 0;
  }
  if (updateHistory(store, market, state) && mounted) {
    File file = SPIFFS.open(kMovingAveragePath, FILE_WRITE);
    if (!file || file.write(reinterpret_cast<const uint8_t *>(&store), sizeof(store)) != sizeof(store))
      logf("Moving average save failed");
  }
  return movingAverageValue(store);
}

bool clearMovingAverageStore() { return removeStoredFile(kMovingAveragePath); }
