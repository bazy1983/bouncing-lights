// Bouncing Lights — ESP32 controller
// Swings up to 16 sticks (Feetech STS3215 bus servos) through 180° and drives a
// WS2815 LED on top of each, configured from a phone via the built-in web page.

#include <Arduino.h>

#include "App.h"
#include "Web.h"
#include "config.h"

App app;

static const uint8_t SCAN_MAX_ID = 20;

// Bus jobs requested by the web page run here, between motion ticks, so they
// never collide with the motion loop on the half-duplex bus.
static void runBusJob() {
  App::Job job;
  uint8_t from, to;
  {
    AppLock l;
    job = app.job;
    from = app.jobFrom;
    to = app.jobTo;
  }
  if (job == App::Job::None) return;

  JsonDocument doc;
  if (job == App::Job::Scan) {
    JsonArray found = doc["found"].to<JsonArray>();
    for (uint8_t id = 0; id <= SCAN_MAX_ID; id++)
      if (app.bus.ping(id)) found.add(id);
    doc["job"] = "scan";
  } else if (job == App::Job::ChangeId) {
    doc["job"] = "change-id";
    doc["from"] = from;
    doc["to"] = to;
    if (!app.bus.ping(from)) {
      doc["ok"] = false;
      doc["error"] = "no servo answered at the old ID";
    } else if (app.bus.ping(to)) {
      doc["ok"] = false;
      doc["error"] = "another servo already uses the new ID";
    } else {
      doc["ok"] = app.bus.changeId(from, to) && app.bus.ping(to);
    }
  }

  String result;
  serializeJson(doc, result);
  AppLock l;
  app.motion.markAllOffline();  // re-detect units after any bus change
  app.jobResult = result;
  app.job = App::Job::None;
  app.jobBusy = false;
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n[boot] Bouncing Lights");

  app.lock = xSemaphoreCreateMutex();
  app.store.begin();
  app.bus.begin(Serial1, SERVO_RX_PIN, SERVO_TX_PIN, SERVO_BAUD);
  app.motion.begin(app.bus, app.store);
  app.lights.begin(app.store, app.motion);
  webBegin();
}

void loop() {
  static uint32_t nextTick = millis();
  uint32_t now = millis();

  if ((int32_t)(now - nextTick) >= 0) {
    nextTick += CONTROL_PERIOD_MS;
    if ((int32_t)(now - nextTick) > CONTROL_PERIOD_MS * 5) nextTick = now;  // fell behind
    {
      AppLock l;
      app.motion.update(now);
      app.lights.update(now);
      app.store.loop();
    }
    runBusJob();
  }
  webLoop();
}
