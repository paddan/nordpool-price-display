#pragma once
#include "app_types.h"

void displayInit();
// Selects the language of the display. Call it before drawing anything.
void displaySetArea(const char *area);
void displayDrawConnecting();
void displayDrawFetching();
void displayDrawPrices(const PriceState &state, const char *currency, bool online, FetchError error);
void displayRefreshClock();
void displayDrawWifiConfigPortal(const char *apName, const char *password, uint16_t timeoutSeconds);
