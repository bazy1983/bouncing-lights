#include "Settings.h"

#include <LittleFS.h>

static const char* SETTINGS_PATH = "/settings.json";
static const uint32_t SAVE_DELAY_MS = 2000;  // batch rapid UI changes into one flash write

static const char* MOTION_NAMES[] = {"sync", "wave", "alternate", "rolling", "random"};
static const char* LIGHT_NAMES[] = {"solid", "perUnit", "rainbow", "angle", "flash"};

const char* motionModeName(MotionMode m) { return MOTION_NAMES[(int)m]; }
const char* lightModeName(LightMode m) { return LIGHT_NAMES[(int)m]; }

template <typename E, size_t N>
static bool parseEnum(const char* s, const char* (&names)[N], E& out) {
  if (!s) return false;
  for (size_t i = 0; i < N; i++) {
    if (strcmp(s, names[i]) == 0) {
      out = (E)i;
      return true;
    }
  }
  return false;
}

static String colorToHex(uint32_t c) {
  char buf[8];
  snprintf(buf, sizeof(buf), "#%06X", (unsigned)(c & 0xFFFFFF));
  return buf;
}

static bool hexToColor(const char* s, uint32_t& out) {
  if (!s) return false;
  if (*s == '#') s++;
  if (strlen(s) != 6) return false;
  char* end;
  uint32_t v = strtoul(s, &end, 16);
  if (*end) return false;
  out = v;
  return true;
}

void Settings::toJson(JsonObject o, bool includeSecrets) const {
  o["running"] = running;
  o["motionMode"] = motionModeName(motionMode);
  o["swingMs"] = swingMs;
  o["pauseMs"] = pauseMs;
  o["waveDelayMs"] = waveDelayMs;
  o["angleA"] = angleA;
  o["angleB"] = angleB;
  o["unitCount"] = unitCount;
  o["lightMode"] = lightModeName(lightMode);
  o["brightness"] = brightness;
  o["pixelsPerUnit"] = pixelsPerUnit;
  o["colorA"] = colorToHex(colorA);
  o["colorB"] = colorToHex(colorB);
  o["staSsid"] = staSsid;
  if (includeSecrets) o["staPassword"] = staPassword;

  JsonArray arr = o["units"].to<JsonArray>();
  for (int i = 0; i < MAX_UNITS; i++) {
    JsonObject u = arr.add<JsonObject>();
    u["centerOffset"] = units[i].centerOffset;
    u["reversed"] = units[i].reversed;
    u["color"] = colorToHex(units[i].color);
  }
}

void Settings::mergeJson(JsonObjectConst o) {
  if (o["running"].is<bool>()) running = o["running"];
  parseEnum(o["motionMode"].as<const char*>(), MOTION_NAMES, motionMode);
  if (o["swingMs"].is<int>()) swingMs = constrain(o["swingMs"].as<int>(), 1500, 30000);
  if (o["pauseMs"].is<int>()) pauseMs = constrain(o["pauseMs"].as<int>(), 0, 60000);
  if (o["waveDelayMs"].is<int>()) waveDelayMs = constrain(o["waveDelayMs"].as<int>(), 0, 10000);
  if (o["angleA"].is<float>()) angleA = constrain(o["angleA"].as<float>(), -95.0f, 95.0f);
  if (o["angleB"].is<float>()) angleB = constrain(o["angleB"].as<float>(), -95.0f, 95.0f);
  if (o["unitCount"].is<int>()) unitCount = constrain(o["unitCount"].as<int>(), 1, MAX_UNITS);

  parseEnum(o["lightMode"].as<const char*>(), LIGHT_NAMES, lightMode);
  if (o["brightness"].is<int>()) brightness = constrain(o["brightness"].as<int>(), 0, 255);
  if (o["pixelsPerUnit"].is<int>())
    pixelsPerUnit = constrain(o["pixelsPerUnit"].as<int>(), 1, MAX_PIXELS_PER_UNIT);
  hexToColor(o["colorA"].as<const char*>(), colorA);
  hexToColor(o["colorB"].as<const char*>(), colorB);

  if (o["staSsid"].is<const char*>()) staSsid = o["staSsid"].as<const char*>();
  if (o["staPassword"].is<const char*>()) staPassword = o["staPassword"].as<const char*>();

  JsonArrayConst arr = o["units"];
  for (size_t i = 0; i < arr.size() && i < MAX_UNITS; i++) {
    JsonObjectConst u = arr[i];
    if (u["centerOffset"].is<int>())
      units[i].centerOffset = constrain(u["centerOffset"].as<int>(), -1024, 1024);
    if (u["reversed"].is<bool>()) units[i].reversed = u["reversed"];
    hexToColor(u["color"].as<const char*>(), units[i].color);
  }
}

bool SettingsStore::begin() {
  if (!LittleFS.begin(true)) {  // format on first boot
    Serial.println("[settings] LittleFS mount failed, using defaults");
    return false;
  }
  if (!load()) Serial.println("[settings] no saved settings, using defaults");
  return true;
}

bool SettingsStore::load() {
  File f = LittleFS.open(SETTINGS_PATH, "r");
  if (!f) return false;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) {
    Serial.printf("[settings] parse error: %s\n", err.c_str());
    return false;
  }
  s_.mergeJson(doc.as<JsonObjectConst>());
  return true;
}

bool SettingsStore::saveNow() {
  JsonDocument doc;
  s_.toJson(doc.to<JsonObject>(), true);
  File f = LittleFS.open(SETTINGS_PATH, "w");
  if (!f) return false;
  serializeJson(doc, f);
  f.close();
  dirty_ = false;
  Serial.println("[settings] saved");
  return true;
}

void SettingsStore::loop() {
  if (dirty_ && millis() - dirtySince_ > SAVE_DELAY_MS) saveNow();
}
