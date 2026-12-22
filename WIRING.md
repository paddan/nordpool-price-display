# Wiring

The FireBeetle ESP32 supports two display options. Select the matching build environment in PlatformIO. The Seeed Studio XIAO ESP32-C6 supports the SPI display and has [its own section](#seeed-studio-xiao-esp32-c6-with-40-ili9488-spi-envxiao_esp32c6_ili9488_spi).

---

## 4.0" ILI9488 SPI (`env:ili9488_spi` — default)

480×320, SPI interface.

### ILI9488 power

| Display pin | Connect to |
| --- | --- |
| VDD | ESP32 3V3 |
| GND | ESP32 GND |
| BL (backlight) | ESP32 3V3 |

### ILI9488 SPI and control pins

| Display pin | ESP32 GPIO |
| --- | --- |
| CS | GPIO14 |
| RST | GPIO27 |
| D/C | GPIO13 |
| SDI (MOSI) | GPIO23 |
| SCK | GPIO18 |
| SDO (MISO) | not connected |

### ILI9488 notes

- BL has no PWM dimming — connecting directly to 3V3 keeps the backlight on at full brightness.
- SDO/MISO is not used; leave it unconnected.
- The display module may include a separate XPT2046 touch controller block (TCS, TCK, TDI, TDO, PEN). Leave all touch pins unconnected — touch is not used.

---

## 2.8" ILI9341 parallel (`env:ili9341_parallel`)

320×240, 8-bit parallel interface.

The AZDelivery listing says "SPI", but this shield layout (`LCD_D0..D7`, `LCD_WR`, `LCD_RD`) is a parallel TFT interface. Use jumper wires; this shield does not plug directly into ESP32 headers.

### ILI9341 power

| Shield pin | Connect to |
| --- | --- |
| GND | ESP32 GND |
| 5V | ESP32 5V / USB VIN |
| 3V3 | leave unconnected (power input, not used here) |

Do not use 5V logic on ESP32 signal pins.

### ILI9341 control and data pins

| Shield pin | ESP32 GPIO |
| --- | --- |
| LCD_CS | GPIO14 |
| LCD_RS (D/C) | GPIO13 |
| LCD_RST | GPIO27 |
| LCD_WR | GPIO22 |
| LCD_RD | ESP32 3V3 (fixed HIGH, write-only mode) |
| LCD_D0 | GPIO26 |
| LCD_D1 | GPIO25 |
| LCD_D2 | GPIO21 |
| LCD_D3 | GPIO23 |
| LCD_D4 | GPIO19 |
| LCD_D5 | GPIO18 |
| LCD_D6 | GPIO5 |
| LCD_D7 | GPIO15 |

### ILI9341 notes

- `LCD_RD` must be held HIGH at 3.3V. If the shield has no 3.3V pin, use ESP32 `3V3`.
- Avoid `GPIO0`/`GPIO2` on the data bus — they are boot-strapping pins and can cause reset loops.
- Avoid `GPIO1`/`GPIO3` (UART TX/RX) — flashing can fail with "serial TX path seems down".
- SD card pins on this shield are not configured.

---

## Seeed Studio XIAO ESP32-C6 with 4.0" ILI9488 SPI (`env:xiao_esp32c6_ili9488_spi`)

The display and the Wi-Fi setup screen have been tested on hardware.

### XIAO power

| Display pin | Connect to |
| --- | --- |
| VDD | XIAO 3V3 |
| GND | XIAO GND |
| BL (backlight) | XIAO 3V3 |

### XIAO SPI and control pins

| Display pin | XIAO pin | GPIO | Build flag |
| --- | --- | --- | --- |
| CS | D3 | GPIO21 | `TFT_CS=21` |
| RST | D1 | GPIO1 | `TFT_RST=1` |
| D/C | D2 | GPIO2 | `TFT_DC=2` |
| SDI (MOSI) | D10 | GPIO18 | `TFT_MOSI=18` |
| SCK | D8 | GPIO19 | `TFT_SCLK=19` |
| SDO (MISO) | not connected | GPIO20 (reserved) | `TFT_MISO=20` |

### XIAO notes

- The silkscreen shows `D` numbers, which differ from the GPIO numbers. Build flags use GPIO numbers.
- D8 (SCK) and D5 sit directly opposite each other and are easy to mix up. With SCK on D5 the screen stays white.
- GPIO18 is MOSI here but SCK on the FireBeetle. Do not reuse the FireBeetle table.
- The optional reset button goes between D7 (GPIO17) and 3V3, which matches the default `CONFIG_RESET_PIN=17` and active HIGH.
- D9 (GPIO20) is reserved as MISO. Leave it unconnected, but do not set `TFT_MISO=-1`: that stops the SPI clock and the screen stays white.
- D0, D4, D5 and D6 stay free. D6 is UART0 TX and carries boot messages, so avoid it for display signals.
- Do not use GPIO3 or GPIO14 for anything else. They control the antenna switch and are not on the `D` pins.
- If the board resets when Wi-Fi starts, power the display from a separate 3.3V supply and connect the grounds.
- The 2.8" parallel display does not fit: it needs 12 GPIOs and the XIAO has 11 on its `D` pins.

---

## Optional reset button

Wire a button to clear saved Wi-Fi and Nord Pool settings:

- One side → configured `CONFIG_RESET_PIN`
- Other side → GND (if `CONFIG_RESET_ACTIVE_LEVEL=LOW`) or 3V3 (if `HIGH`)

The default `platformio.ini` sets `CONFIG_RESET_PIN=17` (active HIGH). Hold the button for 2 seconds during runtime or boot to clear all saved config and restart.

---

## General notes

- Pin assignments must match the `TFT_*` build flags in `platformio.ini`. If you change wiring, update both.
- `GPIO32`/`GPIO33` are not used because they are not exposed on many FireBeetle layouts.
- If the screen stays white, verify wiring continuity and that the correct build environment is selected.
