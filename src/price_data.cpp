#include "price_data.h"
#include "time_utils.h"
#include <math.h>
#include <string.h>

namespace {
constexpr int kCacheVersion = 3;

bool validRaw(float price) {
  // Reject implausible magnitudes before calculating chart scales.
  return isfinite(price) && fabsf(price) <= 1000.0f;
}

bool matches(JsonVariantConst value, const char *expected) {
  return value.is<const char *>() && value.as<JsonString>().size() == strlen(expected) &&
         !strcmp(value.as<const char *>(), expected);
}
} // namespace

bool validApiUrl(const char *url) {
  if (!url || strncmp(url, "https://", 8) || strlen(url) > kApiUrlMaxLen)
    return false;
  const char *host = url + 8;
  if (!*host || *host == '/' || *host == ':')
    return false;
  return !strpbrk(host, " \t\r\n@?#\\\"'<>");
}

void buildPriceFilter(JsonDocument &filter, const char *area) {
  filter["currency"] = true;
  filter["resolutionInMinutes"] = true;
  auto entry = filter["multiIndexEntries"].to<JsonArray>().add<JsonObject>();
  entry["deliveryStart"] = true;
  entry["deliveryEnd"] = true;
  entry["entryPerArea"][area] = true;
}

bool appendDeliveryDay(JsonVariantConst doc, const MarketKey &market, time_t start, time_t end,
                       PriceState &state) {
  const int step = state.resolutionMinutes * 60;
  auto entries = doc["multiIndexEntries"].as<JsonArrayConst>();
  if (!validResolution(state.resolutionMinutes) || !matches(doc["currency"], market.currency) ||
      !doc["resolutionInMinutes"].is<int>() ||
      doc["resolutionInMinutes"].as<int>() != state.resolutionMinutes || state.count > kMaxPoints ||
      end <= start || (end - start) % step || entries.size() != static_cast<size_t>((end - start) / step) ||
      entries.size() > kMaxPoints - state.count ||
      (state.count && state.points[state.count - 1].startsAt + step != start))
    return false;
  // ArduinoJson treats const char[N] keys as N-1 bytes, including any padding.
  const char *area = market.area;
  size_t count = state.count;
  for (JsonObjectConst item : entries) {
    const auto price = item["entryPerArea"][area];
    if (!price.is<float>() || !matchesUtcTime(item["deliveryStart"].as<const char *>(), start) ||
        !matchesUtcTime(item["deliveryEnd"].as<const char *>(), start + step))
      return false;
    const float raw = price.as<float>() / 1000.0f;
    if (!validRaw(raw))
      return false;
    state.points[count].startsAt = start;
    state.points[count++].rawPricePerKwh = raw;
    start += step;
  }
  // Publish only complete, continuous market days.
  state.count = count;
  return true;
}

bool encodePriceCache(JsonDocument &doc, const MarketKey &market, const PriceState &state) {
  if (!state.count || state.count > kMaxPoints || !validResolution(state.resolutionMinutes))
    return false;
  doc.clear();
  doc["version"] = kCacheVersion;
  doc["apiUrl"] = static_cast<const char *>(market.apiUrl);
  doc["area"] = static_cast<const char *>(market.area);
  doc["currency"] = static_cast<const char *>(market.currency);
  doc["resolutionMinutes"] = state.resolutionMinutes;
  doc["start"] = state.points[0].startsAt;
  auto prices = doc["rawPrices"].to<JsonArray>();
  time_t expected = state.points[0].startsAt;
  for (size_t i = 0; i < state.count; ++i) {
    if (state.points[i].startsAt != expected || !validRaw(state.points[i].rawPricePerKwh))
      return false;
    prices.add(state.points[i].rawPricePerKwh);
    expected += state.resolutionMinutes * 60;
  }
  return !doc.overflowed();
}

bool decodePriceCache(JsonVariantConst doc, const MarketKey &market, PriceState &state) {
  state.count = 0;
  state.currentIndex = -1;
  const int resolution = doc["resolutionMinutes"] | 0;
  if (doc["version"] != kCacheVersion || !matches(doc["apiUrl"], market.apiUrl) ||
      !matches(doc["area"], market.area) || !matches(doc["currency"], market.currency) ||
      !validResolution(resolution) || !doc["start"].is<time_t>())
    return false;
  const auto prices = doc["rawPrices"].as<JsonArrayConst>();
  time_t start = doc["start"].as<time_t>();
  if (!prices.size() || prices.size() > kMaxPoints || start < kValidEpochMin ||
      start > INT32_MAX - 3 * 86400 || start != deliveryDayStart(start, market.area))
    return false;
  const time_t end = start + static_cast<time_t>(prices.size()) * resolution * 60;
  if (end != deliveryDayStart(start, market.area, 1) && end != deliveryDayStart(start, market.area, 2))
    return false;
  size_t count = 0;
  for (JsonVariantConst raw : prices) {
    if (!raw.is<float>() || !validRaw(raw.as<float>()))
      return false;
    state.points[count].startsAt = start;
    state.points[count++].rawPricePerKwh = raw.as<float>();
    start += resolution * 60;
  }
  state.resolutionMinutes = static_cast<uint16_t>(resolution);
  state.count = count;
  return true;
}
