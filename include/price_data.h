#pragma once
#include "app_types.h"
#include <ArduinoJson.h>

void buildPriceFilter(JsonDocument &filter, const char *area);
bool appendDeliveryDay(JsonVariantConst doc, const MarketKey &market, time_t start, time_t end,
                       PriceState &state);
bool encodePriceCache(JsonDocument &doc, const MarketKey &market, const PriceState &state);
bool decodePriceCache(JsonVariantConst doc, const MarketKey &market, PriceState &state);
bool validApiUrl(const char *url);
