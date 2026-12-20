#pragma once
#include "app_types.h"

bool priceCacheSave(const MarketKey &market, const PriceState &state);
bool priceCacheLoad(const MarketKey &market, PriceState &state);
bool priceCacheClear();
