#pragma once
#include "app_types.h"

// Returns FetchError::None on success. A missing tomorrow is retried by the publication schedule.
FetchError fetchNordPoolPriceInfo(const MarketKey &market, uint16_t resolutionMinutes, PriceState &out);
