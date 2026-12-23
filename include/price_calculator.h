#pragma once
#include "app_types.h"

constexpr float kDefaultVatPercent = 25.0f;
constexpr float kDefaultFixedCostPerKwh = 0.0f;
float parseDecimal(const char *text, float fallback);
float normalizeVatPercent(float value);
float normalizeFixedCostPerKwh(float value);
float calculatePrice(float raw, float vatPercent, float fixedMinor);
PriceLevel classifyPrice(float price, float average);
void calculatePrices(PriceState &state, float averageRaw, float vatPercent, float fixedMinor);
