#include "storage_utils.h"
#include <SPIFFS.h>
#include "logging_utils.h"

bool ensureSpiffsMounted() {
  static const bool mounted = SPIFFS.begin(true);
  if (!mounted)
    logf("SPIFFS mount failed");
  return mounted;
}

bool removeStoredFile(const char *path) {
  return ensureSpiffsMounted() && (!SPIFFS.exists(path) || SPIFFS.remove(path));
}
