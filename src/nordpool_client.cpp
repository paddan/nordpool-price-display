#include "nordpool_client.h"
#include "logging_utils.h"
#include "price_data.h"
#include "time_utils.h"
#include "trusted_roots.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <esp_task_wdt.h>

namespace {
constexpr int kTimeoutMs = 10000;
const char *fetchDate(const MarketKey &market, time_t start, time_t end, PriceState &out) {
  struct tm local;
  char date[11];
  if (!localtime_r(&start, &local) || !strftime(date, sizeof(date), "%Y-%m-%d", &local))
    return "Invalid delivery date";
  char url[256];
  const int len = snprintf(
      url, sizeof(url), "%s?date=%s&market=DayAhead&indexNames=%s&currency=%s&resolutionInMinutes=%u",
      market.apiUrl, date, market.area, market.currency, static_cast<unsigned>(out.resolutionMinutes));
  if (len < 0 || static_cast<size_t>(len) >= sizeof(url))
    return "API URL too long";

  WiFiClientSecure client;
  client.setCACert(kTrustedRoots);
  client.setHandshakeTimeout(10);
  HTTPClient http;
  http.useHTTP10(true);
  http.setReuse(false);
  http.setConnectTimeout(kTimeoutMs);
  http.setTimeout(kTimeoutMs);
  if (!http.begin(client, url))
    return "HTTP begin failed";
  http.addHeader("Accept-Encoding", "identity");
  const int status = http.GET();
  logf("Nord Pool GET %s status=%d", date, status);
  if (status != 200)
    return status == 204 ? "No prices published" : "Nord Pool request failed";
  JsonDocument filter;
  buildPriceFilter(filter, market.area);
  if (filter.overflowed())
    return "Insufficient JSON memory";
  // ArduinoJson reads via Stream::readBytes. On ESP32 Arduino 2.x its timeout
  // is independent of the socket timeout configured by HTTPClient.
  Stream &body = http.getStream();
  body.setTimeout(kTimeoutMs);
  JsonDocument doc;
  const auto error = deserializeJson(doc, body, DeserializationOption::Filter(filter));
  if (error) {
    logf("Nord Pool JSON %s: %s, length=%d", date, error.c_str(), http.getSize());
    return "Invalid API response";
  }
  return appendDeliveryDay(doc, market, start, end, out) ? nullptr : "Invalid price data";
}
} // namespace

const char *fetchNordPoolPriceInfo(const MarketKey &market, uint16_t resolutionMinutes, PriceState &out) {
  out.count = 0;
  out.currentIndex = -1;
  out.resolutionMinutes = resolutionMinutes;
  if (!validApiUrl(market.apiUrl))
    return "Invalid HTTPS URL";
  const time_t now = time(nullptr);
  if (now < kValidEpochMin)
    return "Clock not synced";
  const time_t start = deliveryDayStart(now, market.area);
  const time_t next = deliveryDayStart(now, market.area, 1);
  const time_t end = deliveryDayStart(now, market.area, 2);
  if (start <= 0 || next <= start || end <= next)
    return "Invalid delivery date";
  esp_task_wdt_reset();
  if (const char *error = fetchDate(market, start, next, out))
    return error;
  esp_task_wdt_reset();
  if (const char *error = fetchDate(market, next, end, out))
    logf("Tomorrow unavailable: %s", error);
  return nullptr;
}
