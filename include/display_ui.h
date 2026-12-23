#pragma once
#include "app_types.h"

void displayInit();
void displayDrawPrices(const PriceState &state, const char *currency, bool online, const char *error);
void displayRefreshClock();
void displayDrawWifiConfigPortal(const char *apName, const char *password, uint16_t timeoutSeconds);
