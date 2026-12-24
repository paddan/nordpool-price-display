# nordpool-price-display

ESP32 electricity price display for Nord Pool.

This project runs on a FireBeetle ESP32 or a Seeed Studio XIAO ESP32-C6 and shows:
- Current price as large white text (`#.##`) with the currency and the price level in words, for example `MYCKET LÅGT`.
- When the cheapest three remaining hours start, with their average price. The current interval counts. This is hidden when less than three hours of prices remain or a very long price leaves no room.
- Price bars from zero for today + tomorrow at 15/30/60-minute resolution. Passed intervals are dimmed and negative prices hang below the zero line. Yesterday stays until tomorrow's prices are available.
- Current interval as a white bar.
- A clock with seconds.
- Text, dates and decimal commas in the language of the price area: Swedish, Norwegian, Danish, Finnish, Estonian, Latvian or Lithuanian. The settings page and the serial log are in English.
- A red status banner on connection or fetch failure. The current price and white bar disappear when the clock or price interval is unavailable.

| 4.0" ILI9488, 480×320 | 2.8" ILI9341, 320×240 |
|---|---|
| ![Price display on the 4.0" screen](docs/images/ili9488.png) | ![Price display on the 2.8" screen](docs/images/ili9341.png) |

The images are rendered on a computer by the firmware's display code, with example prices for SE3 at 15-minute resolution.

## Hardware

Select the board and display at build time:

| Environment                | Board                                             | Display                               |
|----------------------------|---------------------------------------------------|---------------------------------------|
| `ili9488_spi` (default)    | FireBeetle ESP32 (`firebeetle32`)                 | 4.0" ILI9488, 480×320, SPI            |
| `ili9341_parallel`         | FireBeetle ESP32 (`firebeetle32`)                 | 2.8" ILI9341, 320×240, 8-bit parallel |
| `xiao_esp32c6_ili9488_spi` | Seeed Studio XIAO ESP32-C6 (`seeed_xiao_esp32c6`) | 4.0" ILI9488, 480×320, SPI            |

The display and Wi-Fi setup screen have been tested on the XIAO.

Wiring is documented in `WIRING.md`.

## Software Stack

- PlatformIO
- Arduino framework
- `TFT_eSPI`
- `OpenFontRender`
- `ArduinoJson`
- `WiFiManager`
- Nord Pool Data Portal API (configurable, default: `https://dataportal-api.nordpoolgroup.com/api/DayAheadPriceIndices`)

## Configuration

The device tries saved Wi-Fi credentials first. If that fails, it opens a WiFiManager portal for 120 seconds. Scan the QR code on the display to join `ElMeter-<chipid>`, or type the random password of 12 lowercase letters shown beside it. Visit `http://192.168.4.1`, set the options, then save. A new password is generated on each boot.

| Field | Description | Default |
|-------|-------------|---------|
| Nord Pool API URL | HTTPS endpoint without credentials, query or fragment | `https://dataportal-api.nordpoolgroup.com/api/DayAheadPriceIndices` |
| Nord Pool area | Dropdown: `SE1`–`SE4`, `NO1`–`NO5`, `DK1`–`DK2`, `FI`, `EE`, `LV`, `LT` | `SE3` |
| Currency | Dropdown: `SEK`, `EUR`, `NOK`, `DKK` | `SEK` |
| Resolution (minutes) | Dropdown: `15`, `30`, `60` | `60` |
| VAT (%) | VAT rate, with a decimal point or comma | `25` |
| Total fixed cost / kWh | Fixed cost per kWh in öre (SEK), øre (NOK, DKK) or cent (EUR), with a decimal point or comma. The label follows the selected currency. | `0` |

Settings are stored in NVS as soon as the form is saved, even without choosing a network. If the portal has closed, restart the device to open it again. Invalid endpoint settings fall back to the default. The HTTPS client verifies the host using the GTS R4/R1 and ISRG X1/X2 roots in `include/trusted_roots.h`. A custom endpoint must use a supported certificate chain and the same JSON schema. Update the trust anchors if the provider changes its CA.

**Upgrade note** — This version uses price cache v3 and history v4. It ignores earlier formats because they lack the market identity or unambiguous UTC timestamps. The first boot after upgrading needs Wi-Fi and a synchronized clock to repopulate prices. Saved Wi-Fi and price settings are retained.

Reset button:

- Hold the configured reset button for 2 seconds to clear saved Wi-Fi, Nord Pool settings, cached prices, and moving-average history, then restart.
- Configure the button pin with `CONFIG_RESET_PIN` in `platformio.ini` (`-1` disables this feature).
- Set `CONFIG_RESET_ACTIVE_LEVEL` to `LOW` (button to GND) or `HIGH` (button to 3V3).
- Clock resync interval can be tuned with `CONFIG_CLOCK_RESYNC_INTERVAL_SEC` (default `21600`) and retry delay with `CONFIG_CLOCK_RESYNC_RETRY_SEC` (default `600`).

## Build And Upload

Use PlatformIO Core 6.2.0. Both FireBeetle environments pin `espressif32@7.1.3`, TFT_eSPI 2.5.43, ArduinoJson 7.4.3 and the tested OpenFontRender and WiFiManager revisions. Check both environments before updating. The parallel TFT driver fails to compile against espressif32 9.0.0 because it calls `gpio_input_get()`.

The XIAO environment pins `espressif32@9.0.0`, because 7.1.3 has no Arduino support for the ESP32-C6. It also pins a TFT_eSPI master commit, because release 2.5.43 has no ESP32-C6 driver. `scripts/patch_tft_espi_c6.py` adds the one header include that the commit lacks. The board has 4 MB flash, so the environment uses the `min_spiffs.csv` partition table. It has two app partitions of 1.9 MB, which firmware updates through the portal need, and 128 KB for stored prices.

```bash
# 4.0" ILI9488 SPI (default)
platformio run -e ili9488_spi
platformio run -e ili9488_spi -t upload

# 2.8" ILI9341 parallel
platformio run -e ili9341_parallel
platformio run -e ili9341_parallel -t upload

# XIAO ESP32-C6 with 4.0" ILI9488 SPI
platformio run -e xiao_esp32c6_ili9488_spi
platformio run -e xiao_esp32c6_ili9488_spi -t upload

# Serial monitor
platformio device monitor -b 115200
```

## Tests

Run `pio test -e native` with a C++17 compiler on macOS or Linux. The Unity suite exercises the same time, scheduling, price, JSON, cache and history code used by the firmware. GitHub Actions runs the suite and builds all three firmware environments on pushes and pull requests.

For local formatting, run `clang-format -i src/*.cpp include/[a-z]*.h test/test_prices/*.cpp` from the repository root. This excludes the generated font.

## Runtime Behavior

- Wi-Fi reconnects in the background. The device uses the configured timezone even offline. It requests NTP updates every six hours and retries after ten minutes if the clock is unset.
- A compatible cache covering the current interval can skip the initial fetch. A change of resolution triggers a refresh. The old resolution remains usable until replacement data arrives.
- Interval timestamps are UTC. The chart and clock use CET/CEST for SE, NO and DK or EET/EEST for FI, EE, LV and LT. Nord Pool delivery days start at midnight CET/CEST in every area.
- The device accepts complete delivery days with matching currency, area, resolution, numeric prices and consecutive start/end timestamps. A 15-minute day has 92, 96 or 100 intervals depending on daylight saving time.
- The display checks the active interval every minute. Without a matching interval it says that the current price is missing and shows no white bar. The device requests a refresh when coverage runs out.
- Publication checks start at 13:00 local time. If tomorrow is missing or incomplete, the device keeps any valid prices and checks again every ten minutes. Fetch errors independently trigger retries after 30 seconds, doubling up to 30 minutes. Reconnecting triggers an immediate refresh.
- The task watchdog has a 60-second timeout. Each of the two daily HTTP requests starts with a watchdog reset.
- Displayed prices use `raw_per_kWh * (1 + VAT / 100) + fixed_minor_per_kWh / 100`. The MessagePack cache in `/price_cache.msgpack` stores the first UTC instant, resolution and raw prices without decimal rounding. Only changed series are written. Changing VAT or fixed costs recalculates prices without invalidating the cache.
- Price levels compare against up to 72 hours of consecutive raw samples including published future prices. A nonpositive or near-zero adjusted mean uses a chart-relative gradient. The history resets on a gap or change in market or resolution.
- The cache and moving average are scoped to the endpoint, area and currency. Reset clears both stores along with the saved settings.

## Project Structure

| Files under `src/` | Responsibility |
|---|---|
| `main.cpp`, `scheduling_utils.cpp` | Device lifecycle, publication checks and error retries |
| `display_ui.cpp` | TFT rendering and portal instructions |
| `nordpool_client.cpp`, `price_data.cpp` | HTTPS, JSON validation and cache format |
| `price_calculator.cpp`, `price_history.cpp` | Price formula, level bands and rolling history |
| `ui_text.cpp` | Display texts for each language |
| `chart_axis.cpp` | Tick spacing and labels for the price axis |
| `price_state_utils.cpp`, `time_utils.cpp` | Interval lookup, coverage and local calendar boundaries |
| `price_cache.cpp`, `nordpool_ma_store.cpp`, `storage_utils.cpp` | Shared SPIFFS mount, price cache and binary history |
| `wifi_utils.cpp`, `logging_utils.cpp` | WiFiManager portal, NVS settings, reconnects and serial logging |

Shared types and interfaces live in `include/`. The native test suite lives in `test/test_prices/`.

## Notes

- `include/NotoSans_Bold.h` only has the characters listed at its top. Extend the subset before using others in `ui_text.cpp`.
- SPIFFS reports a benign mount error on first boot after flashing — `SPIFFS.begin(true)` formats the partition automatically.
- If the display stays white, verify wiring continuity and that the correct build environment is selected.
