#include "Motion.h"

static const float STEPS_PER_DEG = STS_STEPS_PER_REV / 360.0f;
static const uint32_t SOFT_START_MS = 4000;      // gentle moves right after boot
static const float SOFT_START_DEG_PER_S = 45.0f;
static const uint8_t OFFLINE_AFTER_MISSES = 3;

static float easeInOut(float x) { return 0.5f - 0.5f * cosf(PI * x); }

void Motion::begin(sts::Bus& bus, SettingsStore& store) {
  bus_ = &bus;
  store_ = &store;
  startMs_ = millis();
  lastMs_ = startMs_;
  onSettingsChanged();

  const Settings& s = store_->get();
  for (uint8_t i = 0; i < s.unitCount; i++) {
    sts::Feedback fb;
    if (bus_->readFeedback(FIRST_SERVO_ID + i, fb)) {
      fb_[i] = fb;
      online_[i] = true;
      initUnit(i);
      Serial.printf("[motion] unit %u online at %.1f deg\n", i, current_[i]);
    } else {
      Serial.printf("[motion] unit %u (servo ID %u) not responding\n", i, FIRST_SERVO_ID + i);
    }
  }
}

// Start commanding a unit from where it physically is, so it never jumps.
void Motion::initUnit(uint8_t i) {
  uint8_t id = FIRST_SERVO_ID + i;
  current_[i] = stepsToAngle(i, fb_[i].position);
  manual_[i] = current_[i];
  bus_->setSpeedAcc(id, 0, 0);  // 0 = no limit; the firmware shapes the motion
  bus_->setTorque(id, true);
}

void Motion::onSettingsChanged() {
  for (uint8_t i = 0; i < MAX_UNITS; i++) randomOffset_[i] = random(1000) / 1000.0f;
}

void Motion::markAllOffline() {
  for (uint8_t i = 0; i < MAX_UNITS; i++) {
    online_[i] = false;
    missed_[i] = 0;
  }
}

void Motion::setManualAngle(uint8_t unit, float deg) {
  if (unit < MAX_UNITS) manual_[unit] = constrain(deg, -95.0f, 95.0f);
}

float Motion::profile(uint8_t i, uint32_t nowMs) const {
  const Settings& s = store_->get();
  const float swing = s.swingMs, pause = s.pauseMs;
  const float cycle = 2 * (swing + pause);

  float offset = 0;
  switch (s.motionMode) {
    case MotionMode::Wave: offset = (float)i * s.waveDelayMs; break;
    case MotionMode::Rolling: offset = cycle * i / s.unitCount; break;
    case MotionMode::Random: offset = cycle * randomOffset_[i]; break;
    default: break;
  }

  float t = fmodf((float)(nowMs - startMs_) - offset, cycle);
  if (t < 0) t += cycle;

  float p;
  if (t < swing) p = easeInOut(t / swing);                         // A → B
  else if (t < swing + pause) p = 1;                               // hold at B
  else if (t < 2 * swing + pause) p = 1 - easeInOut((t - swing - pause) / swing);  // B → A
  else p = 0;                                                      // hold at A

  if (s.motionMode == MotionMode::Alternate && (i % 2)) p = 1 - p;
  return p;
}

float Motion::position01(uint8_t i) const {
  const Settings& s = store_->get();
  float span = s.angleB - s.angleA;
  if (fabsf(span) < 1) return 0;
  return constrain((current_[i] - s.angleA) / span, 0.0f, 1.0f);
}

uint16_t Motion::angleToSteps(uint8_t i, float deg) const {
  const UnitSettings& u = store_->get().units[i];
  float dir = u.reversed ? -1 : 1;
  float steps = STS_CENTER + u.centerOffset + dir * deg * STEPS_PER_DEG;
  return (uint16_t)constrain(lroundf(steps), 0L, (long)STS_STEPS_PER_REV - 1);
}

float Motion::stepsToAngle(uint8_t i, uint16_t steps) const {
  const UnitSettings& u = store_->get().units[i];
  float dir = u.reversed ? -1 : 1;
  return dir * ((float)steps - STS_CENTER - u.centerOffset) / STEPS_PER_DEG;
}

void Motion::update(uint32_t nowMs) {
  const Settings& s = store_->get();
  float dt = (nowMs - lastMs_) / 1000.0f;
  lastMs_ = nowMs;

  // Entering manual mode: hold every unit where it is.
  if (wasRunning_ && !s.running)
    for (uint8_t i = 0; i < MAX_UNITS; i++) manual_[i] = current_[i];
  wasRunning_ = s.running;

  float maxSlew = (nowMs - startMs_ < SOFT_START_MS) ? SOFT_START_DEG_PER_S : MAX_SLEW_DEG_PER_S;
  float maxStep = maxSlew * dt;

  uint8_t ids[MAX_UNITS];
  uint16_t pos[MAX_UNITS];
  uint8_t n = 0;

  for (uint8_t i = 0; i < s.unitCount; i++) {
    float target;
    if (s.running) {
      float p = profile(i, nowMs);
      target = s.angleA + (s.angleB - s.angleA) * p;
      bool atEnd = (p <= 0.001f || p >= 0.999f);
      if (atEnd && !atEnd_[i]) arrivedMs_[i] = nowMs;
      atEnd_[i] = atEnd;
    } else {
      target = manual_[i];
    }

    // Slew limit: never move faster than maxSlew, even when settings jump.
    float delta = constrain(target - current_[i], -maxStep, maxStep);
    current_[i] += delta;

    if (online_[i]) {
      ids[n] = FIRST_SERVO_ID + i;
      pos[n] = angleToSteps(i, current_[i]);
      n++;
    }
  }

  bus_->syncWritePositions(ids, pos, n);

  // Poll one unit per tick for status (and to detect units plugged in later).
  if (s.unitCount == 0) return;
  pollIndex_ = (pollIndex_ + 1) % s.unitCount;
  uint8_t i = pollIndex_;
  sts::Feedback fb;
  if (bus_->readFeedback(FIRST_SERVO_ID + i, fb)) {
    fb_[i] = fb;
    missed_[i] = 0;
    if (!online_[i]) {
      online_[i] = true;
      initUnit(i);
      Serial.printf("[motion] unit %u came online\n", i);
    }
  } else if (online_[i] && ++missed_[i] >= OFFLINE_AFTER_MISSES) {
    online_[i] = false;
    Serial.printf("[motion] unit %u went offline\n", i);
  }
}
