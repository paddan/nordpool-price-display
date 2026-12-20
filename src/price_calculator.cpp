#include "price_calculator.h"
#include <math.h>

float normalizeVatPercent(float value) {
  return isfinite(value) && value >= 0 && value <= 100 ? value : kDefaultVatPercent;
}

float normalizeFixedCostPerKwh(float value) {
  return isfinite(value) && fabsf(value) <= 10000 ? value : kDefaultFixedCostPerKwh;
}

float calculatePrice(float raw, float vatPercent, float fixedMinor) {
  return raw * (1.0f + normalizeVatPercent(vatPercent) / 100.0f) +
         normalizeFixedCostPerKwh(fixedMinor) / 100.0f;
}

PriceLevel classifyPrice(float price, float average) {
  if (average <= 0.0001f)
    return PriceLevel::Unknown;
  const float ratio = price / average;
  if (ratio <= 0.60f)
    return PriceLevel::VeryCheap;
  if (ratio <= 0.90f)
    return PriceLevel::Cheap;
  if (ratio < 1.15f)
    return PriceLevel::Normal;
  if (ratio < 1.40f)
    return PriceLevel::Expensive;
  return PriceLevel::VeryExpensive;
}

void calculatePrices(PriceState &state, float averageRaw, float vatPercent, float fixedMinor) {
  state.runningAverage = calculatePrice(averageRaw, vatPercent, fixedMinor);
  for (size_t i = 0; i < state.count; ++i) {
    auto &p = state.points[i];
    p.price = calculatePrice(p.rawPricePerKwh, vatPercent, fixedMinor);
    p.level = classifyPrice(p.price, state.runningAverage);
  }
}
