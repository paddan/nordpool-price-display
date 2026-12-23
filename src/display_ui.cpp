#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <OpenFontRender.h>
#include <TFT_eSPI.h>
#include <qrcode.h>

#include "NotoSans_Bold.h"
#include "display_ui.h"
#include "time_utils.h"
#include "logging_utils.h"

namespace {
TFT_eSPI tft;
OpenFontRender ofr;
bool gOpenFontReady = false;

// Screen coordinate system:
// - X grows to the right
// - Y grows downward
//
// Quick tuning guide:
// - Increase X => move right, decrease X => move left
// - Increase Y => move down, decrease Y => move up
// - Increase W/H/font size => make larger

#ifdef ILI9488_DRIVER
// 4.0" ILI9488 — 480x320 landscape
constexpr int kScreenCenterX = 240;
constexpr int kPriceCenterY = 55;
constexpr int kPriceFontSize = 100;
constexpr int kCurrencyFontSize = 40;
constexpr int kChartX = 35;
constexpr int kChartY = 125;
constexpr int kChartW = 438;
constexpr int kChartH = 185;
constexpr int kClockLabelX = 474;
constexpr int kClockFontSize = 34;
constexpr int kErrorTitleY = 93;
constexpr int kErrorDetailY = 128;
constexpr int kWifiTitleY = 28;
constexpr int kWifiTextCenterX = 132;
constexpr int kWifiStep1Y = 80;
constexpr int kWifiApNameY = 105;
constexpr int kWifiPasswordLabelY = 138;
constexpr int kWifiPasswordY = 164;
constexpr int kWifiStep2Y = 207;
constexpr int kWifiStep3Y = 234;
constexpr int kWifiTimeoutY = 294;
constexpr int kWifiQrX = 265;
constexpr int kWifiQrY = 62;
constexpr int kWifiQrBox = 205;
constexpr int kWifiToutTitleY = 99;
constexpr int kWifiToutMsgY = 144;
constexpr int kWifiToutRetryY = 181;
#else
// 2.8" ILI9341 — 320x240 landscape
constexpr int kScreenCenterX = 160;
constexpr int kPriceCenterY = 44;
constexpr int kPriceFontSize = 86;
constexpr int kCurrencyFontSize = 34;
constexpr int kChartX = 30;
constexpr int kChartY = 106;
constexpr int kChartW = 286;
constexpr int kChartH = 126;
constexpr int kClockLabelX = 316;
// A larger clock would run into prices of 10 or more, so keep the bitmap fonts here.
constexpr int kClockFontSize = 0;
constexpr int kErrorTitleY = 70;
constexpr int kErrorDetailY = 96;
constexpr int kWifiTitleY = 20;
constexpr int kWifiTextCenterX = 95;
constexpr int kWifiStep1Y = 54;
constexpr int kWifiApNameY = 74;
constexpr int kWifiPasswordLabelY = 98;
constexpr int kWifiPasswordY = 120;
constexpr int kWifiStep2Y = 148;
constexpr int kWifiStep3Y = 168;
constexpr int kWifiTimeoutY = 210;
constexpr int kWifiQrX = 192;
constexpr int kWifiQrY = 48;
constexpr int kWifiQrBox = 123;
constexpr int kWifiToutTitleY = 74;
constexpr int kWifiToutMsgY = 108;
constexpr int kWifiToutRetryY = 136;
#endif

constexpr int kPriceCurrencyGapPx = 8;
constexpr int kDayLabelY = kChartY - 20;
constexpr int kAxisLabelX = kChartX - 8;
constexpr uint16_t kCurrentBarColor = TFT_WHITE;
// Two days at 15 minutes leave 1-2 px per bar, too thin to spot.
constexpr int kCurrentBarMinWidth = 3;
constexpr int kYAxisFontSize = 2;
constexpr int kTopXAxisFontSize = 2;
constexpr int kClockLabelY = 2;
constexpr int kClockSecondsGapPx = 2;
constexpr uint16_t kAverageLineColor = TFT_CYAN;

void formatPriceValue(float value, char *out, size_t outSize) {
  if (outSize == 0)
    return;
  snprintf(out, outSize, "%.2f", value);
}

void hardResetController() {
#ifdef TFT_RST
#if (TFT_RST >= 0)
  pinMode(TFT_RST, OUTPUT);
  digitalWrite(TFT_RST, HIGH);
  delay(5);
  digitalWrite(TFT_RST, LOW);
  delay(20);
  digitalWrite(TFT_RST, HIGH);
  delay(150);
#endif
#endif
}

void drawPriceText(float priceValue, const char *currencyText, uint16_t color) {
  char priceText[16];

  formatPriceValue(priceValue, priceText, sizeof(priceText));

  if (gOpenFontReady) {
    ofr.setFontColor(color, TFT_BLACK);
    ofr.setAlignment(Align::MiddleLeft);

    ofr.setFontSize(kPriceFontSize);
    const int priceWidth = (int)ofr.getTextWidth("%s", priceText);
    const int priceHeight = (int)ofr.getTextHeight("%s", priceText);
    ofr.setFontSize(kCurrencyFontSize);
    const int currencyWidth = (int)ofr.getTextWidth("%s", currencyText);
    const int currencyHeight = (int)ofr.getTextHeight("%s", currencyText);

    const int totalWidth = priceWidth + kPriceCurrencyGapPx + currencyWidth;
    const int startX = kScreenCenterX - (totalWidth / 2);
    const int priceY = kPriceCenterY;
    const int currencyY = kPriceCenterY + ((priceHeight - currencyHeight) / 2);

    ofr.setFontSize(kPriceFontSize);
    ofr.setCursor(startX, priceY);
    ofr.printf("%s", priceText);

    ofr.setFontSize(kCurrencyFontSize);
    ofr.setCursor(startX + priceWidth + kPriceCurrencyGapPx, currencyY);
    ofr.printf("%s", currencyText);
    return;
  }

  // Fallback if smooth font is unavailable.
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, TFT_BLACK);

  tft.setTextFont(4);
  tft.setTextSize(3);

  const int priceWidth = tft.textWidth(priceText);
  const int priceHeight = tft.fontHeight();

  tft.setTextFont(2);
  tft.setTextSize(2);
  const int currencyWidth = tft.textWidth(currencyText);
  const int currencyHeight = tft.fontHeight();

  const int totalWidth = priceWidth + kPriceCurrencyGapPx + currencyWidth;
  const int startX = kScreenCenterX - (totalWidth / 2);
  const int priceY = kPriceCenterY - (priceHeight / 2);
  const int currencyY = priceY + (priceHeight - currencyHeight);

  tft.setTextFont(4);
  tft.setTextSize(3);
  tft.drawString(priceText, startX, priceY);

  tft.setTextFont(2);
  tft.setTextSize(2);
  tft.drawString(currencyText, startX + priceWidth + kPriceCurrencyGapPx, currencyY);

  tft.setTextSize(1);
  tft.setTextDatum(TL_DATUM);
}

struct ChartRange {
  float minPrice = 0.0f;
  float maxPrice = 1.0f;
  float span = 1.0f;
};

struct Rgb {
  uint8_t r;
  uint8_t g;
  uint8_t b;

  Rgb() : r(0), g(0), b(0) {}
  Rgb(uint8_t rr, uint8_t gg, uint8_t bb) : r(rr), g(gg), b(bb) {}
};

struct LevelBand {
  bool has = false;
  float minPrice = 0.0f;
  float maxPrice = 0.0f;
};

static const Rgb kLevelColors[] = {
    Rgb(170, 255, 170), // VERY_CHEAP / LOW
    Rgb(96, 210, 110),  // CHEAP
    Rgb(245, 190, 70),  // NORMAL
    Rgb(185, 55, 35),   // EXPENSIVE / HIGH
    Rgb(100, 0, 0),     // VERY_EXPENSIVE
};

uint8_t lerpU8(uint8_t a, uint8_t b, float t) {
  if (t <= 0.0f)
    return a;
  if (t >= 1.0f)
    return b;
  const float af = (float)a;
  const float bf = (float)b;
  int value = (int)lroundf(af + ((bf - af) * t));
  if (value < 0)
    value = 0;
  if (value > 255)
    value = 255;
  return (uint8_t)value;
}

uint16_t lerpRgb565(const Rgb &from, const Rgb &to, float t) {
  const uint8_t r = lerpU8(from.r, to.r, t);
  const uint8_t g = lerpU8(from.g, to.g, t);
  const uint8_t b = lerpU8(from.b, to.b, t);
  return tft.color565(r, g, b);
}

Rgb lerpRgb(const Rgb &from, const Rgb &to, float t) {
  return Rgb(lerpU8(from.r, to.r, t), lerpU8(from.g, to.g, t), lerpU8(from.b, to.b, t));
}

float clamp01(float v) {
  if (v < 0.0f)
    return 0.0f;
  if (v > 1.0f)
    return 1.0f;
  return v;
}

void computeLevelBands(const PriceState &state, LevelBand bands[5]) {
  for (size_t i = 0; i < state.count; ++i) {
    const int rank = static_cast<int>(state.points[i].level);
    if (rank < 0 || rank > 4)
      continue;

    LevelBand &band = bands[rank];
    if (!band.has) {
      band.has = true;
      band.minPrice = state.points[i].price;
      band.maxPrice = state.points[i].price;
      continue;
    }
    if (state.points[i].price < band.minPrice)
      band.minPrice = state.points[i].price;
    if (state.points[i].price > band.maxPrice)
      band.maxPrice = state.points[i].price;
  }
}

uint16_t barGradientColor(const PricePoint &point, const LevelBand bands[5], const ChartRange &range) {
  const int rank = static_cast<int>(point.level);
  if (rank < 0 || rank > 4 || !bands[rank].has) {
    // Fallback to global gradient if level is unknown.
    const float t = clamp01((point.price - range.minPrice) / range.span);
    constexpr int kSegments = (int)(sizeof(kLevelColors) / sizeof(kLevelColors[0])) - 1;
    const float scaled = t * (float)kSegments;
    int idx = (int)floorf(scaled);
    if (idx < 0)
      idx = 0;
    if (idx >= kSegments)
      idx = kSegments - 1;
    const float localT = scaled - (float)idx;
    return lerpRgb565(kLevelColors[idx], kLevelColors[idx + 1], localT);
  }

  const LevelBand &band = bands[rank];
  const float span = band.maxPrice - band.minPrice;
  if (span < 0.001f)
    return tft.color565(kLevelColors[rank].r, kLevelColors[rank].g, kLevelColors[rank].b);
  const float t = clamp01((point.price - band.minPrice) / span);

  // Keep color anchored in current level hue.
  // Only shift toward neighboring level hues when those levels are present.
  Rgb lowSide = kLevelColors[rank];
  Rgb highSide = kLevelColors[rank];
  constexpr float kLowerShift = 0.70f;
  constexpr float kHigherShift = 0.45f;

  if (rank > 0 && bands[rank - 1].has) {
    lowSide = lerpRgb(kLevelColors[rank], kLevelColors[rank - 1], kLowerShift);
  }
  if (rank < 4 && bands[rank + 1].has) {
    highSide = lerpRgb(kLevelColors[rank], kLevelColors[rank + 1], kHigherShift);
  }

  return lerpRgb565(lowSide, highSide, t);
}

ChartRange computeChartRange(const PriceState &state) {
  ChartRange range;
  if (state.count == 0)
    return range;

  // Start from the average, so that its line fits when it is outside the day's prices.
  range.minPrice = state.runningAverage;
  range.maxPrice = state.runningAverage;
  for (size_t i = 0; i < state.count; ++i) {
    if (state.points[i].price < range.minPrice)
      range.minPrice = state.points[i].price;
    if (state.points[i].price > range.maxPrice)
      range.maxPrice = state.points[i].price;
  }
  range.span = (range.maxPrice - range.minPrice);
  if (range.span < 0.001f)
    range.span = 0.001f;
  return range;
}

int priceToY(float price, const ChartRange &range, int xAxisY, int drawableH) {
  const float normalized = (price - range.minPrice) / range.span;
  return xAxisY - (int)(normalized * static_cast<float>(drawableH));
}

void drawErrorScreen(const char *errorText) {
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.setTextFont(4);
  tft.drawString("Fetch failed", kScreenCenterX, kErrorTitleY);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.setTextFont(2);
  tft.drawString(errorText, kScreenCenterX, kErrorDetailY);
}

// Draws off-screen first, so the clock does not flicker when it updates every second.
bool drawSmoothClock(const char *text) {
  constexpr int kWidth = 4 * kClockFontSize;
  constexpr int kHeight = kClockFontSize;
  static TFT_eSprite sprite(&tft);
  if (!sprite.created() && !sprite.createSprite(kWidth, kHeight))
    return false;
  sprite.fillSprite(TFT_BLACK);
  ofr.setDrawer(sprite);
  ofr.setFontColor(TFT_LIGHTGREY, TFT_BLACK);
  ofr.setFontSize(kClockFontSize);
  // Left alignment keeps the digits still. Right alignment follows the shape of the last one.
  ofr.setAlignment(Align::MiddleLeft);
  ofr.setCursor(0, kHeight / 2);
  ofr.printf("%s", text);
  ofr.setDrawer(tft);
  sprite.pushSprite(kClockLabelX - kWidth, kClockLabelY);
  return true;
}

void drawClockLabel() {
  char text[9] = "--:--:--";
  const time_t now = time(nullptr);
  if (now >= kValidEpochMin) {
    struct tm tmNow;
    if (localtime_r(&now, &tmNow)) {
      strftime(text, sizeof(text), "%H:%M:%S", &tmNow);
    }
  }

  if (kClockFontSize > 0 && gOpenFontReady && drawSmoothClock(text))
    return;

  // Hours and minutes in the large bitmap font, seconds in the small one beside them.
  text[5] = '\0';
  const char *seconds = text + 6;
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.setTextDatum(TR_DATUM);
  tft.setTextFont(2);
  tft.drawString(seconds, kClockLabelX, kClockLabelY);
  const int minutesX = kClockLabelX - tft.textWidth(seconds) - kClockSecondsGapPx;
  tft.setTextFont(4);
  tft.drawString(text, minutesX, kClockLabelY);
  tft.setTextDatum(TL_DATUM);
}

void drawYAxis(const ChartRange &range, int xAxisY, int drawableH) {
  tft.setTextFont(kYAxisFontSize);

  auto drawAxisValueLabel = [&](float value, int y) {
    char label[12];
    snprintf(label, sizeof(label), "%.1f", value);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.setTextDatum(MR_DATUM);
    tft.drawString(label, kChartX - 3, y);
  };

  const int yTop = xAxisY - drawableH;
  const int yBottom = xAxisY;

  const float halfStart = ceilf(range.minPrice * 2.0f) / 2.0f;
  const float halfEnd = floorf(range.maxPrice * 2.0f) / 2.0f;

  const float tickStep = range.span > 12 ? ceilf(range.span / 10) : 0.5f;
  for (float tick = ceilf(halfStart / tickStep) * tickStep; tick <= halfEnd + 0.001f; tick += tickStep) {
    const int yTick = priceToY(tick, range, xAxisY, drawableH);
    const bool isWhole = fabsf(tick - roundf(tick)) < 0.01f;
    const int tickLen = isWhole ? 6 : 3;
    tft.drawFastHLine(kChartX - tickLen, yTick, tickLen, TFT_DARKGREY);

    if (!isWhole)
      continue;
    if (abs(yTick - yBottom) < 8 || abs(yTick - yTop) < 8)
      continue;

    char label[8];
    snprintf(label, sizeof(label), "%d", (int)roundf(tick));
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.setTextDatum(MR_DATUM);
    tft.drawString(label, kAxisLabelX, yTick);
  }

  tft.drawFastHLine(kChartX - 8, yBottom, 8, TFT_DARKGREY);
  tft.drawFastHLine(kChartX - 8, yTop, 8, TFT_DARKGREY);
  drawAxisValueLabel(range.minPrice, yBottom);
  drawAxisValueLabel(range.maxPrice, yTop);
  tft.setTextDatum(TL_DATUM);
}

void drawRunningAverage(const PriceState &state, const ChartRange &range, int xAxisY, int drawableH) {
  const int yAvg = priceToY(state.runningAverage, range, xAxisY, drawableH);
  for (int x = kChartX; x < (kChartX + kChartW); x += 6) {
    tft.drawFastHLine(x, yAvg, 3, kAverageLineColor);
  }
}

void drawBars(const PriceState &state, const ChartRange &range, const LevelBand bands[5], int xAxisY,
              int drawableH) {
  int lastDay = -1;
  const int pointCount = (int)state.count;
  for (size_t i = 0; i < state.count; ++i) {
    const PricePoint &p = state.points[i];
    const int x0 = kChartX + (((int)i * kChartW) / pointCount);
    const int x1 = kChartX + ((((int)i + 1) * kChartW) / pointCount);
    const int x = x0;
    const int w = max(1, x1 - x0);
    const int y = priceToY(p.price, range, xAxisY, drawableH);
    const int h = xAxisY - y + 1;

    if (h > 0) {
      tft.fillRect(x, y, w, h, barGradientColor(p, bands, range));
    }

    struct tm local;
    if (!localtime_r(&p.startsAt, &local) || local.tm_yday == lastDay)
      continue;
    lastDay = local.tm_yday;
    char dayText[6];
    strftime(dayText, sizeof(dayText), "%d/%m", &local);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.setTextFont(kTopXAxisFontSize);
    tft.setTextDatum(TC_DATUM);
    tft.drawString(dayText, x, kDayLabelY);
    tft.setTextDatum(TL_DATUM);
  }

  // Draw the current bar last, since it can be wider than its slot.
  const int current = state.currentIndex;
  if (current < 0 || current >= pointCount)
    return;
  const int x0 = kChartX + ((current * kChartW) / pointCount);
  const int slotW = kChartX + (((current + 1) * kChartW) / pointCount) - x0;
  const int w = max(kCurrentBarMinWidth, slotW);
  const int x = constrain(x0 - (w - slotW) / 2, kChartX, kChartX + kChartW - w);
  const int y = priceToY(state.points[current].price, range, xAxisY, drawableH);
  tft.fillRect(x, y, w, xAxisY - y + 1, kCurrentBarColor);
}

void drawXAxisTicks(const PriceState &state) {
  if (state.count == 0)
    return;

  const int pointCount = (int)state.count;
  // Ticks hang down from the top interior edge of the chart.
  const int tickTopY = kChartY;
  // Labels sit just above the chart top border (2 px gap before border at kChartY-1).
  const int labelY = tickTopY - 10;

  tft.setTextFont(1);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.setTextDatum(TC_DATUM);

  for (size_t i = 0; i < state.count; ++i) {
    const PricePoint &p = state.points[i];
    struct tm local;
    if (!localtime_r(&p.startsAt, &local) || local.tm_min != 0)
      continue;
    const int hour = local.tm_hour;
    const int x = kChartX + (((int)i * kChartW) / pointCount);
    const bool isMajor = (hour % 6 == 0);

    if (isMajor) {
      // Tall tick hanging down from top of chart.
      tft.drawFastVLine(x, tickTopY, 8, TFT_LIGHTGREY);
      if (hour != 0) // Skip "00" — date label is shown at that position
      {
        char label[3];
        strftime(label, sizeof(label), "%H", &local);
        tft.drawString(label, x, labelY);
      }
    } else {
      // Short tick hanging down from top of chart.
      tft.drawFastVLine(x, tickTopY, 4, TFT_LIGHTGREY);
    }
  }

  tft.setTextDatum(TL_DATUM);
}

void drawCenteredLine(const char *text, int y, uint8_t font, uint16_t color, int centerX = kScreenCenterX) {
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(font);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawString((text != nullptr) ? text : "", centerX, y);
}

// Draws dark modules on white, with the four-module border that scanners need.
void drawWifiQrCode(esp_qrcode_handle_t qr) {
  constexpr int kQuietModules = 4;
  const int size = esp_qrcode_get_size(qr);
  const int scale = kWifiQrBox / (size + 2 * kQuietModules);
  const int side = scale * (size + 2 * kQuietModules);
  const int left = kWifiQrX + (kWifiQrBox - side) / 2;
  const int top = kWifiQrY + (kWifiQrBox - side) / 2;

  tft.fillRect(left, top, side, side, TFT_WHITE);
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      if (esp_qrcode_get_module(qr, x, y))
        tft.fillRect(left + (x + kQuietModules) * scale, top + (y + kQuietModules) * scale, scale, scale, TFT_BLACK);
    }
  }
}

void drawFetchErrorBanner(const char *error) {
  tft.setTextFont(2);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.drawString(error, 4, kClockLabelY + 5);
}
} // namespace

void displayInit() {
  hardResetController();
  tft.init();
  tft.writecommand(0x11); // SLPOUT
  delay(120);
  tft.writecommand(0x29); // DISPON
  delay(20);
  tft.setRotation(1);
  ofr.setDrawer(tft);
  ofr.setBackgroundFillMethod(BgFillMethod::Block);
  gOpenFontReady = (ofr.loadFont(NotoSans_Bold, sizeof(NotoSans_Bold)) == 0);
  logf("Display OpenFontRender: %s", gOpenFontReady ? "ready" : "fallback");
}

void displayDrawPrices(const PriceState &state, const char *currency, const char *error) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextWrap(false);
  tft.setTextSize(1);
  drawClockLabel();

  if (!state.count) {
    drawErrorScreen(error ? error : "No prices");
    return;
  }
  if (error)
    drawFetchErrorBanner(error);

  const int xAxisY = kChartY + kChartH - 1;
  const int drawableH = kChartH - 4;
  const ChartRange range = computeChartRange(state);
  LevelBand bands[5];
  computeLevelBands(state, bands);

  if (state.currentIndex >= 0 && state.currentIndex < static_cast<int>(state.count)) {
    const auto &current = state.points[state.currentIndex];
    drawPriceText(current.price, currency, barGradientColor(current, bands, range));
  } else {
    drawCenteredLine("No current price", kPriceCenterY, 4, TFT_LIGHTGREY);
  }
  tft.setTextDatum(TL_DATUM);

  tft.drawRect(kChartX - 1, kChartY - 1, kChartW + 2, kChartH + 2, TFT_DARKGREY);
  tft.drawFastHLine(kChartX, xAxisY, kChartW, TFT_DARKGREY);
  drawYAxis(range, xAxisY, drawableH);
  drawBars(state, range, bands, xAxisY, drawableH);
  drawXAxisTicks(state);
  drawRunningAverage(state, range, xAxisY, drawableH);
}

void displayRefreshClock() { drawClockLabel(); }

void displayDrawWifiConfigPortal(const char *apName, const char *password, uint16_t timeoutSeconds) {
  const char *ap = (apName != nullptr && apName[0] != '\0') ? apName : "ElMeter";
  char timeoutBuf[24];
  snprintf(timeoutBuf, sizeof(timeoutBuf), "Portal timeout: %us", (unsigned)timeoutSeconds);

  tft.fillScreen(TFT_BLACK);
  tft.setTextWrap(false);
  drawCenteredLine("Wi-Fi Setup Mode", kWifiTitleY, 4, TFT_CYAN);
  drawCenteredLine("1) Scan the code or join:", kWifiStep1Y, 2, TFT_LIGHTGREY, kWifiTextCenterX);
  drawCenteredLine(ap, kWifiApNameY, 2, TFT_WHITE, kWifiTextCenterX);
  drawCenteredLine("Password:", kWifiPasswordLabelY, 2, TFT_LIGHTGREY, kWifiTextCenterX);
  drawCenteredLine(password, kWifiPasswordY, 4, TFT_YELLOW, kWifiTextCenterX);
  drawCenteredLine("2) Open 192.168.4.1", kWifiStep2Y, 2, TFT_LIGHTGREY, kWifiTextCenterX);
  drawCenteredLine("3) Choose settings, then save", kWifiStep3Y, 2, TFT_LIGHTGREY, kWifiTextCenterX);
  drawCenteredLine(timeoutBuf, kWifiTimeoutY, 2, TFT_YELLOW);

  // The generated AP name and password contain no characters that need escaping here.
  char payload[96];
  snprintf(payload, sizeof(payload), "WIFI:T:WPA;S:%s;P:%s;;", ap, password);
  esp_qrcode_config_t config = ESP_QRCODE_CONFIG_DEFAULT();
  config.display_func = drawWifiQrCode;
  config.max_qrcode_version = 6;
  config.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  if (esp_qrcode_generate(&config, payload) != ESP_OK)
    logf("Wi-Fi QR code failed, use the password on the display");
}

void displayDrawWifiConfigTimeout(uint16_t timeoutSeconds) {
  char timeoutBuf[40];
  snprintf(timeoutBuf, sizeof(timeoutBuf), "Timed out after %us", (unsigned)timeoutSeconds);

  tft.fillScreen(TFT_BLACK);
  tft.setTextWrap(false);
  drawCenteredLine("Wi-Fi Setup Timed Out", kWifiToutTitleY, 4, TFT_RED);
  drawCenteredLine(timeoutBuf, kWifiToutMsgY, 2, TFT_LIGHTGREY);
  drawCenteredLine("Press reset or reboot to retry", kWifiToutRetryY, 2, TFT_LIGHTGREY);
}
