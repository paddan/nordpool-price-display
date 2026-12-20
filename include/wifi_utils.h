#pragma once

#include "price_calculator.h"
#include <stdint.h>
#include <WString.h>

struct AppSecrets {
  String nordpoolApiUrl;
  String nordpoolArea;
  String nordpoolCurrency;
  uint16_t nordpoolResolutionMinutes = 60;
  float vatPercent = kDefaultVatPercent;
  // Stored as minor currency units per kWh.
  float fixedCostPerKwh = kDefaultFixedCostPerKwh;
};

void loadAppSecrets(AppSecrets &out);
bool wifiConnectWithConfigPortal(AppSecrets &secrets, uint16_t portalTimeoutSeconds);
bool wifiReconnect();
void wifiResetSettings();
