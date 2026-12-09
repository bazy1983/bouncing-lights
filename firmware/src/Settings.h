#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

#include "config.h"

enum class MotionMode : uint8_t {
  Sync,       // all units move together
  Wave,       // each unit starts waveDelayMs after the previous one
  Alternate,  // odd/even units move in opposite directions
  Rolling,    // start times spread evenly over one full cycle
  Random,     // random start time per unit (re-rolled when mode is chosen)
  COUNT
};

enum class LightMode : uint8_t {
  Solid,     // colorA on every unit
  PerUnit,   // each unit's own colour
  Rainbow,   // hue spread along the chain, slowly rotating
  Angle,     // blend colorA → colorB following the stick angle
  Flash,     // colorA, flashes colorB when a stick reaches an end
  COUNT
};

struct UnitSettings {
  int16_t centerOffset = 0;  // servo steps added to STS_CENTER for "upright"
  bool reversed = false;     // swap swing direction
  uint32_t color = 0xFF6000; // used by LightMode::PerUnit
};

struct Settings {
  // Motion
  bool running = true;
  MotionMode motionMode = MotionMode::Sync;
  uint16_t swingMs = 3000;
  uint16_t pauseMs = 2000;
  uint16_t waveDelayMs = 300;
  float angleA = -90;  // degrees from upright, side A
  float angleB = 90;   // degrees from upright, side B
  uint8_t unitCount = 1;

  // Lights
  LightMode lightMode = LightMode::Solid;
  uint8_t brightness = 128;
  uint8_t pixelsPerUnit = 1;
  uint32_t colorA = 0xFF6000;
  uint32_t colorB = 0x0040FF;

  // Network (optional: join an existing Wi-Fi; AP is always available as fallback)
  String staSsid;
  String staPassword;

  UnitSettings units[MAX_UNITS];

  void toJson(JsonObject obj, bool includeSecrets = false) const;
  // Applies only the keys present in obj; clamps values to safe ranges.
  void mergeJson(JsonObjectConst obj);
};

// Loads / saves settings to LittleFS (/settings.json).
class SettingsStore {
 public:
  bool begin();  // mounts LittleFS and loads; false if FS failed
  Settings& get() { return s_; }
  // Mark settings as changed; written to flash after a short quiet period.
  void markDirty() { dirtySince_ = millis(); dirty_ = true; }
  void loop();
  bool saveNow();

 private:
  bool load();
  Settings s_;
  bool dirty_ = false;
  uint32_t dirtySince_ = 0;
};

const char* motionModeName(MotionMode m);
const char* lightModeName(LightMode m);
