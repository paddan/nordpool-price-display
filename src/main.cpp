#include <Arduino.h>
#include <esp_idf_version.h>
#include <esp_task_wdt.h>
#include <time.h>

#include "app_types.h"
#include "display_ui.h"
#include "logging_utils.h"
#include "nordpool_ma_store.h"
#include "nordpool_client.h"
#include "price_cache.h"
#include "price_calculator.h"
#include "price_state_utils.h"
#include "scheduling_utils.h"
#include "time_utils.h"
#include "wifi_utils.h"

constexpr uint16_t kWifiPortalTimeoutSec = 120;

constexpr uint32_t kResetHoldMs = 2000;
constexpr uint32_t kResetPollIntervalMs = 50;
constexpr uint32_t kWatchdogTimeoutMs = 60000;
#ifndef CONFIG_CLOCK_RESYNC_INTERVAL_SEC
#define CONFIG_CLOCK_RESYNC_INTERVAL_SEC (6 * 60 * 60)
#endif

#ifndef CONFIG_CLOCK_RESYNC_RETRY_SEC
#define CONFIG_CLOCK_RESYNC_RETRY_SEC (10 * 60)
#endif

constexpr time_t kClockResyncIntervalSec =
    (CONFIG_CLOCK_RESYNC_INTERVAL_SEC > 0) ? (time_t)CONFIG_CLOCK_RESYNC_INTERVAL_SEC : (6 * 60 * 60);
constexpr time_t kClockResyncRetrySec =
    (CONFIG_CLOCK_RESYNC_RETRY_SEC > 0) ? (time_t)CONFIG_CLOCK_RESYNC_RETRY_SEC : (10 * 60);

#ifndef CONFIG_RESET_PIN
#define CONFIG_RESET_PIN -1
#endif

#ifndef CONFIG_RESET_ACTIVE_LEVEL
#define CONFIG_RESET_ACTIVE_LEVEL LOW
#endif

namespace {
PriceState gState;
PriceState gBuffer;
MarketKey gMarket;
AppSecrets gSecrets;
FetchSchedule gSchedule;
time_t gDisplayedAt = 0;
uint32_t gLastSyncMs = 0;
bool gWasOnline = false;
FetchError gError = FetchError::None;
constexpr int kConfigResetPin = CONFIG_RESET_PIN;
constexpr int kConfigResetActiveLevel = CONFIG_RESET_ACTIVE_LEVEL;

bool resetButtonPressed() {
  if (kConfigResetPin < 0)
    return false;
  return digitalRead(kConfigResetPin) == kConfigResetActiveLevel;
}

bool resetButtonHeld(uint32_t holdMs = kResetHoldMs) {
  if (!resetButtonPressed())
    return false;

  uint32_t elapsed = 0;
  while (elapsed < holdMs) {
    if (!resetButtonPressed())
      return false;
    delay(kResetPollIntervalMs);
    elapsed += kResetPollIntervalMs;
  }
  return true;
}

void handleResetRequest() {
  if (!resetButtonHeld())
    return;

  logf("Reset button held, clearing WiFi/config settings, price cache, and moving average");
  if (!priceCacheClear()) {
    logf("Price cache clear failed during reset");
  }
  if (!clearMovingAverageStore()) {
    logf("Moving average clear failed during reset");
  }
  wifiResetSettings();
  delay(250);
  ESP.restart();
}

void initWatchdog() {

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  const esp_task_wdt_config_t wdtConfig = {
      .timeout_ms = kWatchdogTimeoutMs,
      .idle_core_mask = 0,
      .trigger_panic = true,
  };
  esp_task_wdt_reconfigure(&wdtConfig);
#else
  esp_task_wdt_init(kWatchdogTimeoutMs / 1000, true);
#endif
  esp_task_wdt_add(NULL);
  logf("Watchdog started: %ums timeout", (unsigned)kWatchdogTimeoutMs);
}

void calculateState(PriceState &state) {
  const float rawMean = updateMovingAverage(gMarket, state);
  calculatePrices(state, rawMean, gSecrets.vatPercent, gSecrets.fixedCostPerKwh);
}

void render(time_t now, bool online) {
  gState.currentIndex = findPricePointIndex(gState, now);
  gDisplayedAt = now;
  displayDrawPrices(gState, gMarket.currency, online, gError);
  if (gState.currentIndex >= 0) {
    const auto &point = gState.points[gState.currentIndex];
    struct tm local;
    char slot[24] = {};
    if (localtime_r(&point.startsAt, &local))
      strftime(slot, sizeof(slot), "%Y-%m-%d %H:%M", &local);
    logf("Display: %s index=%d/%u raw=%.5f price=%.2f %s", slot, gState.currentIndex,
         static_cast<unsigned>(gState.count), point.rawPricePerKwh, point.price, gMarket.currency);
  } else {
    logf("Display: no current price, points=%u", static_cast<unsigned>(gState.count));
  }
}

void refreshPrices() {
  FetchError error = fetchNordPoolPriceInfo(gMarket, gSecrets.nordpoolResolutionMinutes, gBuffer);
  time_t now = time(nullptr);
  // Today alone would drop yesterday from the chart before tomorrow can take its place.
  if (error == FetchError::None)
    keepPreviousDay(gBuffer, gState);
  if (error == FetchError::None && wouldReduceCoverage(gBuffer, gState, now)) {
    if (findPricePointIndex(gBuffer, now) < 0) {
      logf("Fetched prices do not cover the current time");
      error = FetchError::NoCurrentPrice;
    } else {
      logf("Keeping existing longer coverage");
    }
  } else if (error == FetchError::None && hasNewPriceInfo(gBuffer, gState)) {
    calculateState(gBuffer);
    gState = gBuffer;
    if (!priceCacheSave(gMarket, gState))
      logf("Price cache save failed");
  }
  gError = error;
  now = time(nullptr);
  gSchedule.recordAttempt(now, millis(), error != FetchError::None, gState, gMarket.area);
  if (error != FetchError::None)
    logf("Fetch failed: error %u. Retry in %u s", static_cast<unsigned>(error),
         static_cast<unsigned>(gSchedule.retryMs / 1000));
  render(now, true);
}

void syncClock() {
  configTzTime(timezoneSpecForNordpoolArea(gMarket.area), "pool.ntp.org", "time.nist.gov");
  for (int i = 0; i < 20 && time(nullptr) < kValidEpochMin; ++i)
    delay(250);
  gLastSyncMs = millis();
}
} // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  if (kConfigResetPin >= 0)
    pinMode(kConfigResetPin, kConfigResetActiveLevel == LOW ? INPUT_PULLUP : INPUT_PULLDOWN);
  handleResetRequest();
  displayInit();
  loadAppSecrets(gSecrets);
  displaySetArea(gSecrets.nordpoolArea.c_str());
  displayDrawConnecting();
  gWasOnline = wifiConnectWithConfigPortal(gSecrets, kWifiPortalTimeoutSec);
  gSecrets.nordpoolApiUrl.toCharArray(gMarket.apiUrl, sizeof(gMarket.apiUrl));
  gSecrets.nordpoolArea.toCharArray(gMarket.area, sizeof(gMarket.area));
  gSecrets.nordpoolCurrency.toCharArray(gMarket.currency, sizeof(gMarket.currency));
  // The area can have changed in the portal.
  displaySetArea(gMarket.area);
  // Local chart labels must use the configured timezone even without Wi-Fi.
  setenv("TZ", timezoneSpecForNordpoolArea(gMarket.area), 1);
  tzset();
  if (gWasOnline) {
    displayDrawFetching();
    syncClock();
  }
  if (priceCacheLoad(gMarket, gBuffer)) {
    logf("Price cache loaded: %u points", static_cast<unsigned>(gBuffer.count));
    calculateState(gBuffer);
    gState = gBuffer;
  }
  const time_t now = time(nullptr);
  gSchedule.daily = nextDailyFetch(now, gState, gMarket.area, false);
  initWatchdog();
  if (gWasOnline &&
      (findPricePointIndex(gState, now) < 0 ||
       gState.resolutionMinutes != gSecrets.nordpoolResolutionMinutes || now >= gSchedule.daily))
    refreshPrices();
  else
    render(now, gWasOnline);
}

void loop() {
  esp_task_wdt_reset();
  handleResetRequest();
  const bool online = wifiReconnect();
  const bool restored = online && !gWasOnline;
  const bool changed = online != gWasOnline;
  gWasOnline = online;
  time_t now = time(nullptr);
  const auto syncInterval = now >= kValidEpochMin ? kClockResyncIntervalSec : kClockResyncRetrySec;
  if (online && (restored || (millis() - gLastSyncMs) / 1000 >= static_cast<uint32_t>(syncInterval))) {
    syncClock();
    now = time(nullptr);
  }
  if (changed ||
      (now / 60 != gDisplayedAt / 60 && findPricePointIndex(gState, now) != gState.currentIndex)) {
    render(now, online);
  } else if (now != gDisplayedAt) {
    displayRefreshClock();
    gDisplayedAt = now;
  }
  if (!gSchedule.daily && now >= kValidEpochMin)
    gSchedule.daily = nextDailyFetch(now, gState, gMarket.area, false);
  if (gSchedule.due(now, millis(), online, restored, gState.currentIndex >= 0))
    refreshPrices();
  delay(25);
}
