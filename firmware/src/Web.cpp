#include "Web.h"

#include <ArduinoOTA.h>
#include <AsyncJson.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <WiFi.h>

#include "App.h"

static AsyncWebServer server(80);
static DNSServer dns;

static void sendJson(AsyncWebServerRequest* req, const JsonDocument& doc, int code = 200) {
  String out;
  serializeJson(doc, out);
  req->send(code, "application/json", out);
}

static void sendError(AsyncWebServerRequest* req, int code, const char* msg) {
  JsonDocument doc;
  doc["error"] = msg;
  sendJson(req, doc, code);
}

static void handleGetSettings(AsyncWebServerRequest* req) {
  JsonDocument doc;
  {
    AppLock l;
    app.store.get().toJson(doc.to<JsonObject>());
  }
  sendJson(req, doc);
}

static void handlePostSettings(AsyncWebServerRequest* req, JsonVariant& json) {
  if (!json.is<JsonObject>()) return sendError(req, 400, "expected a JSON object");
  JsonDocument doc;
  {
    AppLock l;
    Settings& s = app.store.get();
    MotionMode before = s.motionMode;
    s.mergeJson(json.as<JsonObjectConst>());
    if (s.motionMode != before) app.motion.onSettingsChanged();
    app.store.markDirty();
    s.toJson(doc.to<JsonObject>());
  }
  sendJson(req, doc);
}

static void handleStatus(AsyncWebServerRequest* req) {
  JsonDocument doc;
  {
    AppLock l;
    const Settings& s = app.store.get();
    JsonArray units = doc["units"].to<JsonArray>();
    for (uint8_t i = 0; i < s.unitCount; i++) {
      const sts::Feedback& fb = app.motion.feedback(i);
      JsonObject u = units.add<JsonObject>();
      u["id"] = FIRST_SERVO_ID + i;
      u["online"] = app.motion.online(i);
      u["angle"] = roundf(app.motion.angle(i) * 10) / 10;
      u["position"] = fb.position;
      u["load"] = fb.load / 10.0f;  // percent
      u["voltage"] = fb.voltage;
      u["temperature"] = fb.temperature;
      u["error"] = fb.error;
    }
  }
  doc["uptimeS"] = millis() / 1000;
  doc["apIp"] = WiFi.softAPIP().toString();
  doc["staConnected"] = WiFi.status() == WL_CONNECTED;
  doc["staIp"] = WiFi.localIP().toString();
  sendJson(req, doc);
}

static void handleGoto(AsyncWebServerRequest* req, JsonVariant& json) {
  int unit = json["unit"] | -1;
  if (unit < 0 || unit >= MAX_UNITS || !json["angle"].is<float>())
    return sendError(req, 400, "need unit and angle");
  {
    AppLock l;
    if (app.store.get().running) return sendError(req, 409, "stop motion first (running=false)");
    app.motion.setManualAngle(unit, json["angle"].as<float>());
  }
  req->send(204);
}

static bool queueJob(AsyncWebServerRequest* req, App::Job job, uint8_t from = 0, uint8_t to = 0) {
  AppLock l;
  if (app.jobBusy || app.job != App::Job::None) {
    sendError(req, 409, "a servo job is already running");
    return false;
  }
  app.jobFrom = from;
  app.jobTo = to;
  app.job = job;
  app.jobBusy = true;
  return true;
}

static void handleJobStatus(AsyncWebServerRequest* req) {
  String out;
  {
    AppLock l;
    out = String("{\"busy\":") + (app.jobBusy ? "true" : "false") + ",\"result\":" + app.jobResult + "}";
  }
  req->send(200, "application/json", out);
}

static void setupRoutes() {
  server.on("/api/settings", HTTP_GET, handleGetSettings);
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/settings", handlePostSettings));
  server.on("/api/status", HTTP_GET, handleStatus);
  server.addHandler(new AsyncCallbackJsonWebHandler("/api/unit/goto", handleGoto));

  server.on("/api/servo/scan", HTTP_POST, [](AsyncWebServerRequest* req) {
    if (queueJob(req, App::Job::Scan)) req->send(202);
  });
  server.addHandler(new AsyncCallbackJsonWebHandler(
      "/api/servo/change-id", [](AsyncWebServerRequest* req, JsonVariant& json) {
        int from = json["from"] | 0, to = json["to"] | 0;
        if (from < 0 || from > 253 || to < 1 || to > 253 || from == to)
          return sendError(req, 400, "need from (0-253) and to (1-253), different");
        if (queueJob(req, App::Job::ChangeId, from, to)) req->send(202);
      }));
  server.on("/api/servo/job", HTTP_GET, handleJobStatus);

  server.on("/api/save", HTTP_POST, [](AsyncWebServerRequest* req) {
    bool ok;
    {
      AppLock l;
      ok = app.store.saveNow();
    }
    req->send(ok ? 204 : 500);
  });

  // Web page lives under /www so settings.json is never served.
  server.serveStatic("/", LittleFS, "/www/").setDefaultFile("index.html");

  server.onNotFound([](AsyncWebServerRequest* req) {
    if (req->url().startsWith("/api/")) return sendError(req, 404, "not found");
    if (!LittleFS.exists("/www/index.html")) {
      return req->send(200, "text/plain",
                       "Web page not uploaded. Run: pio run -t uploadfs\n"
                       "The JSON API is available under /api/.");
    }
    // Captive portal: send phones' connectivity checks to the settings page.
    req->redirect("http://" + WiFi.softAPIP().toString() + "/");
  });
}

void webBegin() {
  const Settings& s = app.store.get();
  bool useSta = s.staSsid.length() > 0;
  WiFi.mode(useSta ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  if (useSta) WiFi.begin(s.staSsid.c_str(), s.staPassword.c_str());
  Serial.printf("[web] access point \"%s\" at %s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

  dns.start(53, "*", WiFi.softAPIP());
  if (MDNS.begin(MDNS_NAME)) MDNS.addService("http", "tcp", 80);

  ArduinoOTA.setHostname(MDNS_NAME);
  ArduinoOTA.setPassword(AP_PASSWORD);
  ArduinoOTA.begin();

  setupRoutes();
  server.begin();
}

void webLoop() {
  dns.processNextRequest();
  ArduinoOTA.handle();
}
