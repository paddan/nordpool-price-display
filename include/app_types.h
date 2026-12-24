#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

constexpr size_t kMaxPoints = 240;
constexpr size_t kApiUrlMaxLen = 127;

struct MarketKey {
  char apiUrl[kApiUrlMaxLen + 1] = {};
  char area[9] = {};
  char currency[9] = {};
};

enum class PriceLevel : uint8_t { VeryCheap, Cheap, Normal, Expensive, VeryExpensive, Unknown };

// Reasons that the display can show. The serial log has the details.
enum class FetchError : uint8_t { None, ClockNotSet, NoPrices, RequestFailed, InvalidData, NoCurrentPrice };

struct PricePoint {
  time_t startsAt = 0;
  float rawPricePerKwh = 0;
  float price = 0;
  PriceLevel level = PriceLevel::Unknown;
};

struct PriceState {
  uint16_t resolutionMinutes = 60;
  int currentIndex = -1;
  float runningAverage = 0;
  size_t count = 0;
  PricePoint points[kMaxPoints];
};
