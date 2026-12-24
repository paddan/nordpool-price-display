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
#include "chart_axis.h"
#include "display_ui.h"
#include "price_state_utils.h"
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
constexpr int kPriceX = 6;
constexpr int kPriceCenterY = 55;
constexpr int kPriceFontSize = 100;
constexpr int kCurrencyFontSize = 34;
constexpr int kLevelFontSize = 20;
constexpr int kLevelHeight = 28;
constexpr int kCheapestY = 40;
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
#else
// 2.8" ILI9341 — 320x240 landscape
constexpr int kScreenCenterX = 160;
constexpr int kPriceX = 4;
constexpr int kPriceCenterY = 47;
// Leaves room for the level and the cheapest period to the right of the price.
constexpr int kPriceFontSize = 62;
constexpr int kCurrencyFontSize = 24;
// Smooth text of this size is hard to read here, so keep the bitmap font.
constexpr int kLevelFontSize = 0;
constexpr int kLevelHeight = 20;
constexpr int kCheapestY = 28;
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
#endif

// At the very top, since the price starts just below.
constexpr int kErrorBannerY = 0;
constexpr int kPriceGapPx = 10;
constexpr int kLevelPaddingPx = 6;
constexpr int kCheapestMinutes = 3 * 60;
// Share of the color that is left in bars that have passed, out of 255.
constexpr uint8_t kPastBarAlpha = 110;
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
    Rgb(255, 30, 30),   // VERY_EXPENSIVE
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

  // Bars grow from zero, so that their heights compare. The average can be outside the day's prices.
  range.minPrice = min(0.0f, state.runningAverage);
  range.maxPrice = max(0.0f, state.runningAverage);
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

// Draws the current price in white, with the currency and the price level stacked to the right of it.
// Returns the x coordinate where the block ends.
int drawCurrentPrice(const PricePoint &point, const char *currency) {
  static const char *const kLevelNames[] = {"VERY LOW", "LOW", "NORMAL", "HIGH", "VERY HIGH"};
  char priceText[16];
  formatPriceValue(point.price, priceText, sizeof(priceText));
  const int currencyY = kPriceCenterY - kLevelHeight / 2 - 4;
  const int levelY = kPriceCenterY + 6;

  int infoX;
  int right;
  if (gOpenFontReady) {
    ofr.setFontColor(TFT_WHITE, TFT_BLACK);
    ofr.setAlignment(Align::MiddleLeft);
    ofr.setFontSize(kPriceFontSize);
    infoX = kPriceX + (int)ofr.getTextWidth("%s", priceText) + kPriceGapPx;
    ofr.setCursor(kPriceX, kPriceCenterY);
    ofr.printf("%s", priceText);
    ofr.setFontColor(TFT_LIGHTGREY, TFT_BLACK);
    ofr.setFontSize(kCurrencyFontSize);
    right = infoX + (int)ofr.getTextWidth("%s", currency);
    ofr.setCursor(infoX, currencyY);
    ofr.printf("%s", currency);
  } else {
    // Fallback if smooth font is unavailable.
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextFont(4);
    tft.setTextSize(2);
    infoX = kPriceX + tft.textWidth(priceText) + kPriceGapPx;
    tft.drawString(priceText, kPriceX, kPriceCenterY);
    tft.setTextSize(1);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    right = infoX + tft.textWidth(currency);
    tft.drawString(currency, infoX, currencyY);
    tft.setTextDatum(TL_DATUM);
  }

  const int rank = static_cast<int>(point.level);
  if (rank < 0 || rank > 4)
    return right;
  const char *name = kLevelNames[rank];
  const Rgb &rgb = kLevelColors[rank];
  const uint16_t background = tft.color565(rgb.r, rgb.g, rgb.b);
  // The dark red of HIGH needs white text, the other colors need black.
  const uint16_t foreground = point.level == PriceLevel::Expensive ? TFT_WHITE : TFT_BLACK;
  const bool smooth = kLevelFontSize > 0 && gOpenFontReady;
  int textWidth;
  if (smooth) {
    ofr.setFontSize(kLevelFontSize);
    textWidth = (int)ofr.getTextWidth("%s", name);
  } else {
    tft.setTextFont(2);
    textWidth = tft.textWidth(name);
  }
  const int width = textWidth + 2 * kLevelPaddingPx;
  tft.fillRoundRect(infoX, levelY, width, kLevelHeight, 4, background);
  if (smooth) {
    ofr.setFontColor(foreground, background);
    ofr.setCursor(infoX + kLevelPaddingPx, levelY + kLevelHeight / 2);
    ofr.printf("%s", name);
  } else {
    tft.setTextColor(foreground, background);
    tft.setTextDatum(ML_DATUM);
    tft.drawString(name, infoX + kLevelPaddingPx, levelY + kLevelHeight / 2);
    tft.setTextDatum(TL_DATUM);
  }
  return max(right, infoX + width);
}

// Shows when the cheapest remaining period starts, and its average price, below the clock.
void drawCheapestPeriod(const PriceState &state, int leftLimit) {
  float average = 0;
  const int start = findCheapestPeriod(state, state.currentIndex, kCheapestMinutes, average);
  if (start < 0)
    return;
  struct tm startLocal, nowLocal;
  if (!localtime_r(&state.points[start].startsAt, &startLocal) ||
      !localtime_r(&state.points[state.currentIndex].startsAt, &nowLocal))
    return;

  char title[16];
  snprintf(title, sizeof(title), "Cheapest %d h", kCheapestMinutes / 60);
  char startText[6] = "now";
  if (start != state.currentIndex)
    strftime(startText, sizeof(startText), "%H:%M", &startLocal);
  char priceText[16];
  formatPriceValue(average, priceText, sizeof(priceText));
  char detail[32];
  snprintf(detail, sizeof(detail), "%s %s", startLocal.tm_yday == nowLocal.tm_yday ? "today" : "tomorrow",
           priceText);

  tft.setTextFont(2);
  // A price of 10 or more can leave too little room.
  if (kClockLabelX - max(tft.textWidth(title), tft.textWidth(detail)) < leftLimit + 4)
    return;
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString(title, kClockLabelX, kCheapestY);
  tft.drawString(detail, kClockLabelX, kCheapestY + 42);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextFont(4);
  tft.drawString(startText, kClockLabelX, kCheapestY + 16);
  tft.setTextDatum(TL_DATUM);
}

void drawErrorScreen(const char *title, const char *detail) {
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_RED, TFT_BLACK);
  tft.setTextFont(4);
  tft.drawString(title, kScreenCenterX, kErrorTitleY);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.setTextFont(2);
  tft.drawString(detail, kScreenCenterX, kErrorDetailY);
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
  const AxisScale axis = axisScale(range.span);
  const int yTop = xAxisY - drawableH;
  const int yBottom = xAxisY;

  auto drawLabel = [](float value, int decimals, int rightX, int y) {
    char label[16];
    snprintf(label, sizeof(label), "%.*f", decimals, value);
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.setTextDatum(MR_DATUM);
    tft.setTextFont(kYAxisFontSize);
    if (tft.textWidth(label) >= kChartX)
      tft.setTextFont(1);
    // Move wide labels right, so that they start on the screen, but not into the chart.
    tft.drawString(label, constrain((int)tft.textWidth(label), rightX, kChartX - 1), y);
  };

  // Two-decimal labels need a full line of space to the labels at the ends.
  const int endGap = axis.decimals > 0 ? 16 : 8;
  const int firstTick = (int)ceilf(range.minPrice / axis.tickStep);
  const int lastTick = (int)floorf(range.maxPrice / axis.tickStep);
  for (int i = firstTick; i <= lastTick; ++i) {
    const float tick = i * axis.tickStep;
    const int yTick = priceToY(tick, range, xAxisY, drawableH);
    const bool hasLabel = i % axis.ticksPerLabel == 0;
    const int tickLen = hasLabel ? 6 : 3;
    tft.drawFastHLine(kChartX - tickLen, yTick, tickLen, TFT_DARKGREY);
    if (hasLabel && abs(yTick - yBottom) >= endGap && abs(yTick - yTop) >= endGap)
      drawLabel(tick, axis.decimals, kAxisLabelX, yTick);
  }

  tft.drawFastHLine(kChartX - 8, yBottom, 8, TFT_DARKGREY);
  tft.drawFastHLine(kChartX - 8, yTop, 8, TFT_DARKGREY);
  auto endDecimals = [&axis](float value) {
    if (value == 0)
      return 0;
    // One decimal would turn a small negative price into -0.0.
    return fabsf(value) < 0.1f ? 2 : max(1, axis.decimals);
  };
  drawLabel(range.minPrice, endDecimals(range.minPrice), kChartX - 3, yBottom);
  drawLabel(range.maxPrice, endDecimals(range.maxPrice), kChartX - 3, yTop);
  tft.setTextDatum(TL_DATUM);
}

void drawRunningAverage(const PriceState &state, const ChartRange &range, int xAxisY, int drawableH) {
  const int yAvg = priceToY(state.runningAverage, range, xAxisY, drawableH);
  for (int x = kChartX; x < (kChartX + kChartW); x += 6) {
    tft.drawFastHLine(x, yAvg, 3, kAverageLineColor);
  }
}

// Draws a bar from zero, upwards for positive prices and downwards for negative ones.
void drawBar(int x, int w, float price, const ChartRange &range, int xAxisY, int drawableH, uint16_t color) {
  const int y = priceToY(price, range, xAxisY, drawableH);
  const int yZero = priceToY(0, range, xAxisY, drawableH);
  tft.fillRect(x, min(y, yZero), w, abs(yZero - y) + 1, color);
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
    uint16_t color = barGradientColor(p, bands, range);
    if ((int)i < state.currentIndex)
      color = tft.alphaBlend(kPastBarAlpha, color, TFT_BLACK);
    drawBar(x, w, p.price, range, xAxisY, drawableH, color);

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
  drawBar(x, w, state.points[current].price, range, xAxisY, drawableH, kCurrentBarColor);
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
  tft.drawString(error, 4, kErrorBannerY);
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
  // The display memory keeps noise or the previous image until something is drawn.
  tft.fillScreen(TFT_BLACK);
  ofr.setDrawer(tft);
  ofr.setBackgroundFillMethod(BgFillMethod::Block);
  gOpenFontReady = (ofr.loadFont(NotoSans_Bold, sizeof(NotoSans_Bold)) == 0);
  logf("Display OpenFontRender: %s", gOpenFontReady ? "ready" : "fallback");
}

void displayDrawStatus(const char *text) {
  tft.fillScreen(TFT_BLACK);
  drawCenteredLine(text, tft.height() / 2, 4, TFT_LIGHTGREY);
}

void displayDrawPrices(const PriceState &state, const char *currency, bool online, const char *error) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextWrap(false);
  tft.setTextSize(1);
  drawClockLabel();

  if (!state.count) {
    if (online)
      drawErrorScreen("Fetch failed", error ? error : "No prices");
    else
      drawErrorScreen("No Wi-Fi", "Restart the device to open Wi-Fi setup");
    return;
  }
  if (!online)
    error = "No Wi-Fi";
  if (error)
    drawFetchErrorBanner(error);

  const int xAxisY = kChartY + kChartH - 1;
  const int drawableH = kChartH - 4;
  const ChartRange range = computeChartRange(state);
  LevelBand bands[5];
  computeLevelBands(state, bands);

  if (state.currentIndex >= 0 && state.currentIndex < static_cast<int>(state.count)) {
    const int priceRight = drawCurrentPrice(state.points[state.currentIndex], currency);
    drawCheapestPeriod(state, priceRight);
  } else {
    drawCenteredLine("No current price", kPriceCenterY, 4, TFT_LIGHTGREY);
  }
  tft.setTextDatum(TL_DATUM);

  tft.drawRect(kChartX - 1, kChartY - 1, kChartW + 2, kChartH + 2, TFT_DARKGREY);
  tft.drawFastHLine(kChartX, priceToY(0, range, xAxisY, drawableH), kChartW, TFT_DARKGREY);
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
