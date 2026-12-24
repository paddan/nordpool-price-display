#include <unity.h>
#include "chart_axis.h"
#include "price_data.h"
#include "price_calculator.h"
#include "price_state_utils.h"
#include "nordpool_ma_store.h"
#include "time_utils.h"
#include "scheduling_utils.h"
#include "ui_text.h"
#include <stdlib.h>
#include <string.h>
#include <string>
#include <math.h>

void setUp() {
  setenv("TZ", timezoneSpecForNordpoolArea("SE3"), 1);
  tzset();
}
void tearDown() {}

namespace {
MarketKey market() {
  MarketKey key;
  strcpy(key.area, "SE3");
  strcpy(key.currency, "SEK");
  strcpy(key.apiUrl, "https://example.com/api");
  return key;
}

time_t local(int month, int day, int hour = 0) {
  struct tm t = {};
  t.tm_year = 126;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_isdst = -1;
  return mktime(&t);
}

PriceState series(time_t start, int hours, int minutes = 60) {
  PriceState s;
  s.resolutionMinutes = minutes;
  s.count = hours * 60 / minutes;
  for (size_t i = 0; i < s.count; ++i) {
    s.points[i].startsAt = start + i * minutes * 60;
    s.points[i].rawPricePerKwh = 1.0f;
  }
  return s;
}

void test_midnight_and_unsynced_clock() {
  const auto s = series(local(1, 2), 24);
  TEST_ASSERT_EQUAL_INT(23, findPricePointIndex(s, local(1, 3) - 1));
  TEST_ASSERT_EQUAL_INT(-1, findPricePointIndex(s, local(1, 3)));
  TEST_ASSERT_EQUAL_INT(-1, findPricePointIndex(s, 0));
  TEST_ASSERT_EQUAL_INT(-1, findPricePointIndex(s, local(1, 2) - 1));
  TEST_ASSERT_EQUAL_INT(-1, findPricePointIndex(PriceState(), local(1, 2)));
}

void test_repeated_hour() {
  const auto start = local(10, 25);
  for (int minutes : {15, 30, 60}) {
    const auto s = series(start, 25, minutes);
    const auto first = start + 2 * 3600 + 900;
    const auto second = first + 3600;
    TEST_ASSERT_EQUAL_INT(2, localtime(&first)->tm_hour);
    TEST_ASSERT_EQUAL_INT(2, localtime(&second)->tm_hour);
    TEST_ASSERT_EQUAL_INT(60 / minutes, findPricePointIndex(s, second) - findPricePointIndex(s, first));
    TEST_ASSERT_TRUE(matchesUtcTime("2026-10-25T01:15:00Z", second));
  }
}

void test_cheapest_period_for_every_resolution() {
  for (int minutes : {15, 30, 60}) {
    const int perHour = 60 / minutes;
    auto s = series(local(1, 2), 48, minutes);
    for (size_t i = 0; i < s.count; ++i)
      s.points[i].price = 1;
    // Cheap hours that have passed must not count.
    for (int i = 0; i < 3 * perHour; ++i)
      s.points[2 * perHour + i].price = -1;
    // At 15 and 30 minutes the period starts between two full hours.
    const int expected = 26 * perHour + perHour / 2;
    for (int i = 0; i < 3 * perHour; ++i)
      s.points[expected + i].price = 0.5f;
    float average = 0;
    TEST_ASSERT_EQUAL_INT(expected, findCheapestPeriod(s, 10 * perHour, 180, average));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, average);

    // The period can start now, and it must fit before the prices end.
    const int last = static_cast<int>(s.count) - 3 * perHour;
    TEST_ASSERT_EQUAL_INT(last, findCheapestPeriod(s, last, 180, average));
    TEST_ASSERT_EQUAL_INT(-1, findCheapestPeriod(s, last + 1, 180, average));
    TEST_ASSERT_EQUAL_INT(-1, findCheapestPeriod(s, -1, 180, average));
  }
}

void test_dst_delivery_and_schedule() {
  for (int month : {3, 10}) {
    const int day = month == 3 ? 29 : 25;
    const auto now = local(month, day - 1, 14);
    TEST_ASSERT_EQUAL_INT(local(month, day, 13), localFetchTime(now, 1));
    TEST_ASSERT_EQUAL_INT((month == 3 ? 23 : 25) * 3600,
                          deliveryDayStart(now, "SE3", 2) - deliveryDayStart(now, "SE3", 1));
  }
  setenv("TZ", timezoneSpecForNordpoolArea("FI"), 1);
  tzset();
  TEST_ASSERT_EQUAL_INT(local(1, 1, 1), deliveryDayStart(local(1, 2), "FI"));
  TEST_ASSERT_EQUAL_INT(local(1, 2, 1), deliveryDayStart(local(1, 2, 1), "FI"));
}

void test_coverage_ignores_expired_intervals() {
  const auto now = local(3, 28, 14);
  const auto fresh = series(local(3, 28), 47);
  TEST_ASSERT_FALSE(wouldReduceCoverage(fresh, series(local(3, 27), 48), now));
  TEST_ASSERT_FALSE(wouldReduceCoverage(fresh, series(local(3, 27), 48, 15), now));
  TEST_ASSERT_TRUE(wouldReduceCoverage(series(local(3, 28), 24), fresh, now));
  TEST_ASSERT_TRUE(wouldReduceCoverage(series(local(3, 29), 23), fresh, now));
  TEST_ASSERT_FALSE(hasNewPriceInfo(fresh, fresh));
}

void test_previous_day_stays_until_tomorrow_arrives() {
  // The days before and after both clock changes have 23, 24 or 25 hours.
  const struct {
    int month, day, hours, todayHours;
  } cases[] = {{1, 1, 48, 24}, {3, 28, 47, 23}, {3, 29, 47, 24}, {10, 24, 49, 25}, {10, 25, 49, 24}};
  for (const auto &c : cases) {
    const auto shown = series(local(c.month, c.day), c.hours, 15);
    const auto today = series(local(c.month, c.day + 1), c.todayHours, 15);
    const size_t offset = shown.count - today.count;

    auto fetched = today;
    for (size_t i = 0; i < fetched.count; ++i)
      fetched.points[i].rawPricePerKwh = shown.points[offset + i].rawPricePerKwh;
    keepPreviousDay(fetched, shown);
    TEST_ASSERT_FALSE(hasNewPriceInfo(fetched, shown));

    // A revised price for today replaces the old one.
    fetched = today;
    fetched.points[3].rawPricePerKwh = 9;
    keepPreviousDay(fetched, shown);
    TEST_ASSERT_EQUAL_INT(shown.count, fetched.count);
    TEST_ASSERT_EQUAL_INT(shown.points[0].startsAt, fetched.points[0].startsAt);
    TEST_ASSERT_EQUAL_INT(today.points[0].startsAt, fetched.points[offset].startsAt);
    TEST_ASSERT_EQUAL_FLOAT(9, fetched.points[offset + 3].rawPricePerKwh);
  }

  const auto shown = series(local(1, 1), 48);
  auto withTomorrow = series(local(1, 2), 48);
  keepPreviousDay(withTomorrow, shown);
  TEST_ASSERT_EQUAL_INT(48, withTomorrow.count);
  TEST_ASSERT_EQUAL_INT(local(1, 2), withTomorrow.points[0].startsAt);

  auto otherResolution = series(local(1, 2), 24, 15);
  keepPreviousDay(otherResolution, shown);
  TEST_ASSERT_EQUAL_INT(96, otherResolution.count);

  auto first = series(local(1, 2), 24);
  keepPreviousDay(first, PriceState());
  TEST_ASSERT_EQUAL_INT(24, first.count);
}

void test_missing_tomorrow_and_retries() {
  const auto now = local(1, 2, 14);
  for (int hours : {24, 25, 47}) {
    auto s = series(local(1, 2), hours);
    TEST_ASSERT_EQUAL_INT(now, nextDailyFetch(now, s, "SE3", false));
    TEST_ASSERT_EQUAL_INT(now + 600, nextDailyFetch(now, s, "SE3", true));
    TEST_ASSERT_EQUAL_INT(local(1, 2, 13), nextDailyFetch(local(1, 2, 10), s, "SE3", true));
  }
  TEST_ASSERT_EQUAL_INT(local(1, 3, 13), nextDailyFetch(now, series(local(1, 2), 48), "SE3", true));
  TEST_ASSERT_EQUAL_INT(0, nextDailyFetch(0, PriceState(), "SE3", false));
  TEST_ASSERT_EQUAL_UINT(30000, nextBackoff(0));
  TEST_ASSERT_EQUAL_UINT(60000, nextBackoff(30000));
  TEST_ASSERT_EQUAL_UINT(1800000, nextBackoff(960000));
  TEST_ASSERT_EQUAL_UINT(1800000, nextBackoff(1800000));
}

void test_retry_and_wifi_restoration() {
  const time_t now = local(1, 2, 14);
  const auto today = series(local(1, 2), 24);
  FetchSchedule schedule;
  schedule.recordAttempt(now, 100, false, today, "SE3");
  TEST_ASSERT_FALSE(schedule.due(now + 599, 200, true, false, true));
  TEST_ASSERT_FALSE(schedule.due(now + 600, 200, false, false, true));
  TEST_ASSERT_TRUE(schedule.due(now + 600, 200, true, false, true));
  TEST_ASSERT_TRUE(schedule.due(now + 1, 200, true, true, true));
  schedule.recordAttempt(now + 600, UINT32_MAX - 9999, true, today, "SE3");
  TEST_ASSERT_FALSE(schedule.due(now + 629, 19999, true, false, false));
  TEST_ASSERT_TRUE(schedule.due(now + 630, 20000, true, false, false));
  schedule.recordAttempt(now + 630, 20000, true, today, "SE3");
  TEST_ASSERT_EQUAL_UINT(60000, schedule.retryMs);
  TEST_ASSERT_EQUAL_INT(now + 1200, schedule.daily);
  schedule.recordAttempt(now + 690, 80000, false, series(local(1, 2), 48), "SE3");
  TEST_ASSERT_EQUAL_UINT(0, schedule.retryMs);
  TEST_ASSERT_EQUAL_INT(local(1, 3, 13), schedule.daily);
  TEST_ASSERT_TRUE(schedule.due(local(1, 3), 90000, true, false, false));
}

void test_price_formula_and_bands() {
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 1.35f, calculatePrice(1, 25, 10));
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, -0.75f, calculatePrice(-1, 25, 50));
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 1.25f, calculatePrice(1, NAN, INFINITY));
  TEST_ASSERT_TRUE(classifyPrice(0.6f, 1) == PriceLevel::VeryCheap);
  TEST_ASSERT_TRUE(classifyPrice(0.9f, 1) == PriceLevel::Cheap);
  TEST_ASSERT_TRUE(classifyPrice(1, 1) == PriceLevel::Normal);
  TEST_ASSERT_TRUE(classifyPrice(1.15f, 1) == PriceLevel::Expensive);
  TEST_ASSERT_TRUE(classifyPrice(1.4f, 1) == PriceLevel::VeryExpensive);
  TEST_ASSERT_TRUE(classifyPrice(-1, 0) == PriceLevel::Unknown);
}

void test_decimal_input_accepts_comma() {
  TEST_ASSERT_EQUAL_FLOAT(84.5f, parseDecimal("84.5", 1));
  TEST_ASSERT_EQUAL_FLOAT(84.5f, parseDecimal("84,5", 1));
  TEST_ASSERT_EQUAL_FLOAT(-0.25f, parseDecimal(" -0,25 ", 1));
  TEST_ASSERT_EQUAL_FLOAT(0, parseDecimal("0", 1));
  for (const char *invalid : {"", " ", "abc", "84,5 kr", "1,2,3", "1.234,5"})
    TEST_ASSERT_EQUAL_FLOAT(1, parseDecimal(invalid, 1));
}

void test_axis_has_readable_labels_for_every_span() {
  for (float span = 0.03f; span < 30; span *= 1.05f) {
    const auto axis = axisScale(span);
    const float labelStep = axis.tickStep * axis.ticksPerLabel;
    // A rounded label must show the value where it is drawn.
    const float precision = axis.decimals == 2 ? 100 : 1;
    TEST_ASSERT_FLOAT_WITHIN(0.001f, roundf(labelStep * precision), labelStep * precision);
    TEST_ASSERT_TRUE(span / labelStep >= 1);
    TEST_ASSERT_TRUE(span / labelStep <= 12);
  }
  // Prices in SEK keep whole numbers with half ticks.
  TEST_ASSERT_EQUAL_FLOAT(0.5f, axisScale(1.3f).tickStep);
  TEST_ASSERT_EQUAL_INT(2, axisScale(1.3f).ticksPerLabel);
  TEST_ASSERT_EQUAL_INT(0, axisScale(1.3f).decimals);
  TEST_ASSERT_EQUAL_FLOAT(2, axisScale(12.5f).tickStep);
}

void test_cache_preserves_raw_prices_and_rejects_wrong_market() {
  JsonDocument doc;
  auto source = series(local(10, 25), 49, 15);
  source.points[0].rawPricePerKwh = -0.08f;
  source.points[1].rawPricePerKwh = 1.88f / 1000.0f;
  source.points[2].rawPricePerKwh = 720.98f / 1000.0f;
  TEST_ASSERT_TRUE(encodePriceCache(doc, market(), source));
  std::string packed;
  serializeMsgPack(doc, packed);
  TEST_ASSERT_TRUE(deserializeMsgPack(doc, packed.data(), packed.size() - 1));
  TEST_ASSERT_FALSE(deserializeMsgPack(doc, packed));
  PriceState out;
  TEST_ASSERT_TRUE(decodePriceCache(doc, market(), out));
  TEST_ASSERT_FALSE(hasNewPriceInfo(source, out));
  calculatePrices(out, 1, 25, 20);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.10f, out.points[0].price);
  auto other = market();
  strcpy(other.area, "SE4");
  TEST_ASSERT_FALSE(decodePriceCache(doc, other, out));
  other = market();
  strcpy(other.currency, "EUR");
  TEST_ASSERT_FALSE(decodePriceCache(doc, other, out));
  other = market();
  strcpy(other.apiUrl, "https://other.example.com");
  TEST_ASSERT_FALSE(decodePriceCache(doc, other, out));
  doc["rawPrices"][1] = "n/a";
  TEST_ASSERT_FALSE(decodePriceCache(doc, market(), out));
  TEST_ASSERT_EQUAL_UINT(0, out.count);
  doc["rawPrices"][1] = 1;
  doc["version"] = 2;
  TEST_ASSERT_FALSE(decodePriceCache(doc, market(), out));
  doc["version"] = 3;
  doc["rawPrices"].remove(0);
  TEST_ASSERT_FALSE(decodePriceCache(doc, market(), out));
}

void test_history_rollover_and_identity() {
  auto s = series(local(1, 1), 48);
  MovingAverageStore store;
  TEST_ASSERT_TRUE(updateHistory(store, market(), s));
  TEST_ASSERT_FALSE(updateHistory(store, market(), s));
  TEST_ASSERT_EQUAL_UINT(48, store.count);
  s = series(local(1, 3), 48);
  for (size_t i = 0; i < s.count; ++i)
    s.points[i].rawPricePerKwh = 4;
  TEST_ASSERT_TRUE(updateHistory(store, market(), s));
  TEST_ASSERT_EQUAL_UINT(72, store.count);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 3.0f, movingAverageValue(store));
  s.points[0].rawPricePerKwh = 1;
  TEST_ASSERT_TRUE(updateHistory(store, market(), s));
  TEST_ASSERT_EQUAL_UINT(72, store.count);
  auto other = market();
  strcpy(other.area, "SE4");
  TEST_ASSERT_TRUE(updateHistory(store, other, s));
  TEST_ASSERT_EQUAL_UINT(48, store.count);
  strcpy(other.currency, "EUR");
  TEST_ASSERT_TRUE(updateHistory(store, other, s));
  TEST_ASSERT_TRUE(updateHistory(store, other, series(local(1, 5), 48, 15)));
  TEST_ASSERT_EQUAL_UINT(192, store.count);
}

std::string utc(time_t ts) {
  char text[32];
  strftime(text, sizeof(text), "%FT%TZ", gmtime(&ts));
  return text;
}

void test_invalid_api_response_is_never_published() {
  auto key = market();
  auto start = local(1, 2);
  JsonDocument doc;
  doc["currency"] = "SEK";
  doc["resolutionInMinutes"] = 60;
  auto entries = doc["multiIndexEntries"].to<JsonArray>();
  for (int i = 0; i < 24; i++) {
    auto item = entries.add<JsonObject>();
    item["deliveryStart"] = utc(start + i * 3600);
    item["deliveryEnd"] = utc(start + (i + 1) * 3600);
    item["entryPerArea"]["SE3"] = i == 0 ? -135 : 0;
  }
  auto s = series(local(1, 1), 24);
  entries[23]["entryPerArea"]["SE3"] = "n/a";
  TEST_ASSERT_FALSE(appendDeliveryDay(doc, key, start, start + 86400, s));
  TEST_ASSERT_EQUAL_UINT(24, s.count);
  entries[23]["entryPerArea"]["SE3"] = 300;
  entries[23]["deliveryStart"] = utc(start);
  TEST_ASSERT_FALSE(appendDeliveryDay(doc, key, start, start + 86400, s));
  entries[23]["deliveryStart"] = utc(start + 23 * 3600);
  doc["currency"] = "EUR";
  TEST_ASSERT_FALSE(appendDeliveryDay(doc, key, start, start + 86400, s));
  doc["currency"] = "SEK";
  JsonDocument filter, filtered;
  buildPriceFilter(filter, key.area);
  std::string body;
  serializeJson(doc, body);
  TEST_ASSERT_FALSE(deserializeJson(filtered, body, DeserializationOption::Filter(filter)));
  TEST_ASSERT_TRUE(appendDeliveryDay(filtered, key, start, start + 86400, s));
  TEST_ASSERT_EQUAL_UINT(48, s.count);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, -0.135f, s.points[24].rawPricePerKwh);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0, s.points[25].rawPricePerKwh);
  entries.remove(3);
  PriceState empty;
  TEST_ASSERT_FALSE(appendDeliveryDay(doc, key, start, start + 86400, empty));
}

void test_language_follows_price_area() {
  TEST_ASSERT_EQUAL_STRING("idag", uiTextForArea("SE1").today);
  TEST_ASSERT_EQUAL_PTR(&uiTextForArea("SE1"), &uiTextForArea("SE4"));
  TEST_ASSERT_EQUAL_PTR(&uiTextForArea("SE3"), &uiTextForArea(""));
  const char *const areas[] = {"SE3", "NO5", "DK1", "FI", "EE", "LV", "LT"};
  for (const char *a : areas) {
    for (const char *b : areas)
      TEST_ASSERT_EQUAL(a == b, &uiTextForArea(a) == &uiTextForArea(b));
  }
}

void test_endpoint_requires_https() {
  TEST_ASSERT_TRUE(validApiUrl(market().apiUrl));
  TEST_ASSERT_FALSE(validApiUrl("http://example.org"));
  TEST_ASSERT_FALSE(validApiUrl("https:///path"));
  TEST_ASSERT_FALSE(validApiUrl("https://user@example.com/api"));
  TEST_ASSERT_FALSE(validApiUrl("https://example.com/\r\n"));
  TEST_ASSERT_FALSE(validApiUrl(nullptr));
}
} // namespace

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_midnight_and_unsynced_clock);
  RUN_TEST(test_repeated_hour);
  RUN_TEST(test_cheapest_period_for_every_resolution);
  RUN_TEST(test_dst_delivery_and_schedule);
  RUN_TEST(test_coverage_ignores_expired_intervals);
  RUN_TEST(test_previous_day_stays_until_tomorrow_arrives);
  RUN_TEST(test_missing_tomorrow_and_retries);
  RUN_TEST(test_retry_and_wifi_restoration);
  RUN_TEST(test_price_formula_and_bands);
  RUN_TEST(test_decimal_input_accepts_comma);
  RUN_TEST(test_axis_has_readable_labels_for_every_span);
  RUN_TEST(test_cache_preserves_raw_prices_and_rejects_wrong_market);
  RUN_TEST(test_history_rollover_and_identity);
  RUN_TEST(test_invalid_api_response_is_never_published);
  RUN_TEST(test_language_follows_price_area);
  RUN_TEST(test_endpoint_requires_https);
  return UNITY_END();
}
