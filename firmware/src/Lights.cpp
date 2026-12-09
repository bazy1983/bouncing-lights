#include "Lights.h"

static const uint32_t FLASH_FADE_MS = 700;

void Lights::begin(SettingsStore& store, const Motion& motion) {
  store_ = &store;
  motion_ = &motion;
  FastLED.addLeds<WS2812B, LED_DATA_PIN, LED_COLOR_ORDER>(leds_, MAX_UNITS * MAX_PIXELS_PER_UNIT);
  // No FastLED power cap: its model assumes 5 V LEDs. 48 WS2815 pixels at full
  // white draw only ~10 W from the 12 V rail.
  FastLED.clear(true);
}

CRGB Lights::unitColor(uint8_t i, uint32_t nowMs) const {
  const Settings& s = store_->get();
  switch (s.lightMode) {
    case LightMode::PerUnit:
      return CRGB(s.units[i].color);
    case LightMode::Rainbow:
      return CHSV(i * 256 / s.unitCount + nowMs / 40, 255, 255);
    case LightMode::Angle:
      return blend(CRGB(s.colorA), CRGB(s.colorB), (uint8_t)(motion_->position01(i) * 255));
    case LightMode::Flash: {
      uint32_t age = motion_->msSinceEndpoint(i, nowMs);
      if (age >= FLASH_FADE_MS) return CRGB(s.colorA);
      return blend(CRGB(s.colorB), CRGB(s.colorA), (uint8_t)(age * 255 / FLASH_FADE_MS));
    }
    case LightMode::Solid:
    default:
      return CRGB(s.colorA);
  }
}

void Lights::update(uint32_t nowMs) {
  const Settings& s = store_->get();
  fill_solid(leds_, MAX_UNITS * MAX_PIXELS_PER_UNIT, CRGB::Black);
  // Pixels are packed: unit 0 uses [0, ppu), unit 1 uses [ppu, 2·ppu), …
  for (uint8_t i = 0; i < s.unitCount; i++) {
    CRGB c = unitColor(i, nowMs);
    for (uint8_t p = 0; p < s.pixelsPerUnit; p++) leds_[i * s.pixelsPerUnit + p] = c;
  }
  FastLED.setBrightness(s.brightness);
  FastLED.show();
}
