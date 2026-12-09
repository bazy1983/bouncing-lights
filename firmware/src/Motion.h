#pragma once
#include <Arduino.h>

#include "Settings.h"
#include "StsBus.h"

// Computes every stick's angle 50 times a second and sends them to the servos
// in one sync-write packet. Motion is shaped here (cosine ease in/out), not by
// the servo's own speed/acceleration, so all modes stay in step.
class Motion {
 public:
  void begin(sts::Bus& bus, SettingsStore& store);
  void update(uint32_t nowMs);

  // Current commanded angle in degrees (0 = upright, negative = side A).
  float angle(uint8_t unit) const { return current_[unit]; }
  // 0 at side A … 1 at side B, following the commanded angle.
  float position01(uint8_t unit) const;
  // Milliseconds since this unit last arrived at an end (for flash effects).
  uint32_t msSinceEndpoint(uint8_t unit, uint32_t nowMs) const { return nowMs - arrivedMs_[unit]; }

  // Manual control (used while settings.running == false): hold a unit at an angle.
  void setManualAngle(uint8_t unit, float deg);

  bool online(uint8_t unit) const { return online_[unit]; }
  const sts::Feedback& feedback(uint8_t unit) const { return fb_[unit]; }

  // Call when the motion mode changes (re-rolls random offsets).
  void onSettingsChanged();
  // Forget all units' state; they re-initialise from their real position when seen.
  void markAllOffline();

 private:
  float profile(uint8_t unit, uint32_t nowMs) const;  // 0..1 between A and B
  uint16_t angleToSteps(uint8_t unit, float deg) const;
  float stepsToAngle(uint8_t unit, uint16_t steps) const;
  void initUnit(uint8_t unit);

  sts::Bus* bus_ = nullptr;
  SettingsStore* store_ = nullptr;

  float current_[MAX_UNITS] = {};
  float manual_[MAX_UNITS] = {};
  float randomOffset_[MAX_UNITS] = {};  // 0..1 of a cycle
  bool atEnd_[MAX_UNITS] = {};
  uint32_t arrivedMs_[MAX_UNITS] = {};

  bool online_[MAX_UNITS] = {};
  uint8_t missed_[MAX_UNITS] = {};
  sts::Feedback fb_[MAX_UNITS];

  uint32_t startMs_ = 0;
  uint32_t lastMs_ = 0;
  uint8_t pollIndex_ = 0;
  bool wasRunning_ = true;
};
