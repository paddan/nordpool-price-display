#pragma once

// Texts on the display, in UTF-8. New characters must exist in the NotoSans_Bold.h subset.
struct UiText {
  const char *levels[5]; // From VeryCheap to VeryExpensive, in the order of PriceLevel.
  const char *cheapest;  // Followed by a number of hours.
  const char *hourUnit;
  const char *now;
  const char *today;
  const char *tomorrow;
  const char *noCurrentPrice;
  const char *noWifi;
  const char *reopenSetup;
  const char *fetchFailed;
  const char *noPrices;
  const char *clockNotSet;
  const char *requestFailed;
  const char *invalidData;
  const char *connecting;
  const char *fetching;
  const char *setupTitle;
  const char *setupScan;
  const char *setupPassword;
  const char *setupOpen; // Followed by the address of the portal.
  const char *setupSave;
  const char *setupTimeout; // Followed by a number of seconds.
  char dateSeparator;
  bool monthFirst;
};

// Chooses the language of the country that the price area belongs to. Unknown areas get Swedish, like the
// default area SE3.
const UiText &uiTextForArea(const char *area);
