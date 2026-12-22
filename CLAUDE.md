# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

PlatformIO/Arduino firmware for a FireBeetle ESP32 or Seeed Studio XIAO ESP32-C6 that displays Nord Pool electricity prices on a TFT.

## Build / Flash / Monitor

Three PlatformIO environments select the board and display at build time:

```bash
# FireBeetle, 4.0" ILI9488 SPI (default)
pio run -e ili9488_spi
pio run -e ili9488_spi -t upload

# FireBeetle, 2.8" ILI9341 8-bit parallel
pio run -e ili9341_parallel
pio run -e ili9341_parallel -t upload

# XIAO ESP32-C6, 4.0" ILI9488 SPI
pio run -e xiao_esp32c6_ili9488_spi
pio run -e xiao_esp32c6_ili9488_spi -t upload

pio device monitor -b 115200
```

Run `pio test -e native` for the host Unity suite and build all three firmware targets after changes. The XIAO target pins its own platform and TFT_eSPI commit, patched by `scripts/patch_tft_espi_c6.py`. All `TFT_eSPI` pin and driver defines live in `platformio.ini` `build_flags`, not in a `User_Setup.h`. Adding/changing pins must be done there per environment.

## Architecture

The firmware keeps an active `PriceState` and a shared scratch buffer for reads and fetches. Keep the two separate until a complete replacement passes validation.

- Prices and moving averages are stored raw. `price_calculator.cpp` applies VAT and the fixed cost in minor currency units. Scope cache and history to the endpoint, area and currency.
- Store UTC instants and validate consecutive intervals when reading cache or API data. Use the active resolution for interval lookup. A missing interval has index -1, with no numerical price or marker.
- Delivery days start at midnight CET/CEST, including for FI/EE/LV/LT. Display dates and the 13:00 schedule follow the configured local timezone. Recompute DST after changing calendar fields.
- `FetchSchedule` keeps separate daily and error retry timers. Missing tomorrow after 13:00 schedules a ten-minute retry. A failed fetch keeps the active series. Check coverage by UTC end time and retain the current series if it covers more future time.
- Offline boot can render a cached chart. On Wi-Fi restoration synchronize time and refresh prices. The main loop and the start of each daily request feed the 60-second watchdog.
- `price_data.cpp` provides JSON filtering and cache encoding. `storage_utils.cpp` owns the SPIFFS mount. Update cache/history versions when changing their formats.
- The WiFiManager portal uses a random password shown on the TFT. Keep TLS hostname and CA verification enabled. See README.md for trust anchors and the upgrade path.

## Configuration model

Runtime settings (`AppSecrets`) are entered via the WiFiManager portal (`ElMeter-<chipid>` / `192.168.4.1`) and persisted in NVS by `wifi_utils`. Build-time settings (reset pin, clock resync intervals, TFT pins) are `-D` defines in `platformio.ini`. The reset button (`CONFIG_RESET_PIN`, held 2 s) clears Wi-Fi creds, NVS settings, price cache, and moving-average store together — keep these in sync if adding new persisted state.
