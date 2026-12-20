#pragma once
#include "app_types.h"

// Returns null on success. A missing tomorrow is retried by the publication schedule.
const char *fetchNordPoolPriceInfo(const MarketKey &market, uint16_t resolutionMinutes, PriceState &out);
