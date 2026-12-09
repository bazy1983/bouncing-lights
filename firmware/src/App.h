#pragma once
#include <Arduino.h>

#include "Lights.h"
#include "Motion.h"
#include "Settings.h"
#include "StsBus.h"

// Shared application state. The web server runs in its own task, so:
//  - anything touching settings/motion state takes `lock`
//  - only the main loop talks on the servo bus; the web server queues bus jobs.
struct App {
  SettingsStore store;
  sts::Bus bus;
  Motion motion;
  Lights lights;
  SemaphoreHandle_t lock = nullptr;

  enum class Job : uint8_t { None, Scan, ChangeId };
  volatile Job job = Job::None;
  uint8_t jobFrom = 0, jobTo = 0;
  bool jobBusy = false;
  String jobResult = "{}";  // JSON of the last finished job
};

extern App app;

// RAII helper for app.lock
struct AppLock {
  AppLock() { xSemaphoreTake(app.lock, portMAX_DELAY); }
  ~AppLock() { xSemaphoreGive(app.lock); }
};
