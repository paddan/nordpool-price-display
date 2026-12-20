#include "price_cache.h"
#include "price_data.h"
#include "storage_utils.h"
#include <SPIFFS.h>

namespace {
constexpr char kLegacyPath[] = "/price_cache.json";
constexpr char kCachePath[] = "/price_cache.msgpack";
constexpr char kTempPath[] = "/price_cache.tmp";
} // namespace

bool priceCacheLoad(const MarketKey &market, PriceState &state) {
  if (!ensureSpiffsMounted())
    return false;
  const char *path = SPIFFS.exists(kCachePath) ? kCachePath : kTempPath;
  if (!SPIFFS.exists(path))
    return false;
  File file = SPIFFS.open(path, FILE_READ);
  if (!file || file.size() > 8192)
    return false;
  JsonDocument doc;
  return !deserializeMsgPack(doc, file) && decodePriceCache(doc, market, state);
}

bool priceCacheSave(const MarketKey &market, const PriceState &state) {
  JsonDocument doc;
  if (!ensureSpiffsMounted() || !encodePriceCache(doc, market, state))
    return false;
  File file = SPIFFS.open(kTempPath, FILE_WRITE);
  if (!file)
    return false;
  const size_t written = serializeMsgPack(doc, file);
  file.flush();
  const bool complete = written == measureMsgPack(doc) && !file.getWriteError() && file.size() == written;
  file.close();
  if (!complete) {
    SPIFFS.remove(kTempPath);
    return false;
  }
  // SPIFFS rename requires a free destination. A complete temporary file is
  // recoverable on boot if power is lost between removal and rename.
  if (!removeStoredFile(kCachePath) || !SPIFFS.rename(kTempPath, kCachePath))
    return false;
  removeStoredFile(kLegacyPath);
  return true;
}

bool priceCacheClear() {
  const bool cleared = removeStoredFile(kCachePath);
  const bool tempCleared = removeStoredFile(kTempPath);
  return removeStoredFile(kLegacyPath) && tempCleared && cleared;
}
