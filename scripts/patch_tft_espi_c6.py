"""Route the ESP32-C6 to the TFT_eSPI C3 driver header.

The pinned TFT_eSPI commit handles the C6 in TFT_eSPI.cpp and in the C3 driver,
but TFT_eSPI.h still includes the original ESP32 header for it. Remove this
script when a pinned TFT_eSPI version includes the C3 header for the C6.
"""

from pathlib import Path

Import("env")  # noqa: F821 - provided by PlatformIO

OLD = """#elif defined(CONFIG_IDF_TARGET_ESP32C3)
  #include "Processors/TFT_eSPI_ESP32_C3.h\""""
NEW = """#elif defined(CONFIG_IDF_TARGET_ESP32C3) || defined(CONFIG_IDF_TARGET_ESP32C6)
  #include "Processors/TFT_eSPI_ESP32_C3.h\""""


def patch_header():
    header = Path(env.subst("$PROJECT_LIBDEPS_DIR"), env["PIOENV"], "TFT_eSPI", "TFT_eSPI.h")  # noqa: F821
    # Keep the file's own line endings.
    source = header.read_bytes().decode("utf-8")
    newline = "\r\n" if "\r\n" in source else "\n"
    old = OLD.replace("\n", newline)
    new = NEW.replace("\n", newline)

    if new not in source:
        if source.count(old) != 1:
            raise SystemExit(f"{header}: expected ESP32-C3 include not found, check the TFT_eSPI version")
        header.write_bytes(source.replace(old, new).encode("utf-8"))
        print("Patched TFT_eSPI.h for ESP32-C6")


# PlatformIO does not install libraries before cleaning, so the header can be missing.
if not env.IsCleanTarget():  # noqa: F821
    patch_header()
