#pragma once
#include "app_types.h"

bool sameMarket(const MarketKey &a, const MarketKey &b);
int findPricePointIndex(const PriceState &state, time_t now);
bool coversInterval(const PriceState &state, time_t start, time_t end);
bool hasNewPriceInfo(const PriceState &fetched, const PriceState &current);
void keepPreviousDay(PriceState &fetched, const PriceState &current);
bool wouldReduceCoverage(const PriceState &fetched, const PriceState &current, time_t now);
