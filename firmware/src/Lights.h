#pragma once
#include <FastLED.h>

#include "Motion.h"
#include "Settings.h"

// Drives the WS2815 chain: MAX_PIXELS_PER_UNIT slots per unit, in chain order.
class Lights {
 public:
  void begin(SettingsStore& store, const Motion& motion);
  void update(uint32_t nowMs);

 private:
  CRGB unitColor(uint8_t unit, uint32_t nowMs) const;

  SettingsStore* store_ = nullptr;
  const Motion* motion_ = nullptr;
  CRGB leds_[MAX_UNITS * MAX_PIXELS_PER_UNIT];
};
