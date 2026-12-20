#pragma once
#include "app_types.h"

constexpr uint16_t kMovingAverageWindowHours = 72;
constexpr uint16_t kMaxMovingAverageWindowSamples = kMovingAverageWindowHours * 4;
constexpr uint32_t kMovingAverageStoreMagic = 0x4E504D41;
constexpr uint16_t kMovingAverageStoreVersion = 4;
struct MovingAverageStore {
  uint32_t magic = kMovingAverageStoreMagic;
  uint16_t version = kMovingAverageStoreVersion;
  MarketKey market;
  uint16_t resolutionMinutes = 0;
  uint16_t count = 0;
  uint16_t head = 0;
  time_t lastSlot = 0;
  float values[kMaxMovingAverageWindowSamples] = {};
};

bool updateHistory(MovingAverageStore &store, const MarketKey &market, const PriceState &state);
float movingAverageValue(const MovingAverageStore &store);
float updateMovingAverage(const MarketKey &market, const PriceState &state);
bool clearMovingAverageStore();
