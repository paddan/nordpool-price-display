# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

PlatformIO/Arduino firmware for a FireBeetle ESP32 that displays Nord Pool electricity prices on a TFT.

## Build / Flash / Monitor

Two PlatformIO environments select the display hardware at build time:

```bash
# 4.0" ILI9488 SPI (default)
pio run -e ili9488_spi
pio run -e ili9488_spi -t upload

# 2.8" ILI9341 8-bit parallel
pio run -e ili9341_parallel
pio run -e ili9341_parallel -t upload

pio device monitor -b 115200
```

There is no host test suite — the `test/` directory only contains a stub README. All `TFT_eSPI` pin and driver defines live in `platformio.ini` `build_flags`, not in a `User_Setup.h`. Adding/changing pins must be done there per environment.

## Architecture

The firmware is structured around a single global `PriceState` (`include/app_types.h`) that flows through fetch → cache → render. `src/main.cpp` orchestrates; the rest are leaf modules behind headers in `include/`.

Key behaviors that span multiple files and aren't obvious from any one of them:

- **Prices are stored raw, formula is applied late.** `price_cache` and the moving-average store (`nordpool_ma_store`, persisted to SPIFFS at `/nordpool_ma.bin`) keep `rawPricePerKwh`. On load, `prepareNordPoolCacheForCurrentFormula` re-runs `nordPoolRecalculatePricesFromRaw` with current VAT and `fixedCostPerKwh` before display. This means cache survives config changes — don't "fix" it by caching computed prices.
- **Level (CHEAP/NORMAL/EXPENSIVE/…) is ratio-based against a 72 h moving average** persisted across boots, not absolute thresholds. Resetting the device via the config-reset button clears this store too (see `handleResetRequest` in `main.cpp`).
- **Cache resolution may differ from configured resolution.** `updateCurrentIntervalFromClock` uses `gState.resolutionMinutes` (the active state), not `gSecrets.nordpoolResolutionMinutes`. Don't switch this to the configured value — it breaks current-interval matching after restart when user changed resolution.
- **Daily fetch at 13:00 local time** has three outcomes in `handleClockDrivenUpdates`, all of which reschedule in 10 min (`kRetryDailyIfUnchangedSec`): failure, fewer prices than current (keep existing), or unchanged. Only an updated fetch reschedules to the next 13:00. A separate retry loop in `loop()` does exponential backoff (30 s → 30 min, `kRetryOnErrorMaxMs`) whenever `gState` carries an error — these two mechanisms run in parallel and shouldn't be merged.
- **Timezone is derived from the Nord Pool area**, not configured separately (`timezoneSpecForNordpoolArea`): SE/NO/DK/SYS → CET/CEST, FI/EE/LV/LT → EET/EEST. NTP resync happens periodically (`CONFIG_CLOCK_RESYNC_INTERVAL_SEC`, default 6 h).
- **Boot without Wi-Fi is a first-class path.** `setup()` loads cache, sets source to `"no wifi"`, sets `gNeedsOnlineInit=true`, and returns. The main loop runs online init once Wi-Fi comes back. Don't add code that assumes `setup()` completed online initialization.
- **Hardware watchdog is 60 s** and `esp_task_wdt_reset()` lives at the top of `loop()`. Any new blocking work in the main loop must either stay under that or feed the WDT.
- **Error banner vs. fetch result:** `applyFetchedState` deliberately preserves old `gState.points` on a failed fetch and only updates `gState.error`, so stale prices keep showing with a red banner. Don't overwrite `gState` on fetch failure.

## Configuration model

Runtime settings (`AppSecrets`) are entered via the WiFiManager portal (`ElMeter-<chipid>` / `192.168.4.1`) and persisted in NVS by `wifi_utils`. Build-time settings (reset pin, clock resync intervals, TFT pins) are `-D` defines in `platformio.ini`. The reset button (`CONFIG_RESET_PIN`, held 2 s) clears Wi-Fi creds, NVS settings, price cache, and moving-average store together — keep these in sync if adding new persisted state.
