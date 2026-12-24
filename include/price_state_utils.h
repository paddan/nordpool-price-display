#pragma once
#include "app_types.h"

bool sameMarket(const MarketKey &a, const MarketKey &b);
int findPricePointIndex(const PriceState &state, time_t now);
// Finds the cheapest run of the given length that starts at index from or later. Returns the index of its
// first interval and sets the average price, or returns -1 when too few intervals remain.
int findCheapestPeriod(const PriceState &state, int from, int minutes, float &averagePrice);
bool coversInterval(const PriceState &state, time_t start, time_t end);
bool hasNewPriceInfo(const PriceState &fetched, const PriceState &current);
void keepPreviousDay(PriceState &fetched, const PriceState &current);
bool wouldReduceCoverage(const PriceState &fetched, const PriceState &current, time_t now);
