#pragma once
#include "app_types.h"

void displayInit();
void displayDrawPrices(const PriceState &state, const char *currency, const char *error);
void displayRefreshClock();
void displayDrawWifiConfigPortal(const char *apName, const char *password, uint16_t timeoutSeconds);
void displayDrawWifiConfigTimeout(uint16_t timeoutSeconds);
