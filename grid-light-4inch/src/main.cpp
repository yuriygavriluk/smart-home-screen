// Smart home screen for the Guition ESP32-4848S040C_I (4" 480x480 touch display).
//
// Shows the time and one tile per device, refreshed once a minute:
//   Deye         green = grid power, red = no grid, grey = no fresh data,
//                plus a bar with the battery charge left   (Deye Cloud)
//                and, without grid, about how long it will last
//   Temperature  room temperature and whether heating is on (Salus RT310i)
//   Alerts       air raid alerts for the location             (alerts.in.ua)
//   beside the clock: the temperature outside                 (open-meteo.com)
// The tiles are drawn in home.h, the thermostat is read in salus.h.
//
// Wi-Fi: tap the gear (top right) to pick a network and type its password, or
// to set it up from a phone. The menu is in settings.h. On the first start it
// opens by itself.
//
// Logins live in the board's own memory (logins.h), not in the program.

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WiFiManager.h>
#include <ArduinoJson.h>
#include <time.h>
#include "display.h"
#include "logins.h"

// ---------- Settings ----------
static const char *SETUP_AP_NAME     = "GridLight-Setup";
static const uint32_t POLL_MS        = 60000;   // ask Deye Cloud once a minute
static const uint32_t RETRY_MS       = 15000;   // after an error, try again sooner
static const uint32_t LOGIN_RETRY_MS = 600000;  // after a rejected login, to avoid a lockout
static const char *TIME_ZONE         = "EET-2EEST,M3.5.0/3,M10.5.0/4";  // Kyiv
static const long  STALE_AFTER_S     = 20 * 60; // older inverter data counts as "no data"

// Grid counts as present when the inverter measures a real grid on its input.
static const float GRID_MIN_VOLTAGE   = 180.0f;  // V
static const float GRID_MIN_FREQUENCY = 45.0f;   // Hz

// Battery time left. Fitted to 33 power cuts of this home, 13-26 Dec 2026
// (100 Ah battery): the charge falls faster than the home's use alone explains,
// because the inverter itself draws power too.
static const float BATTERY_WH_PER_PERCENT = 50.0f;
static const float INVERTER_OWN_USE_W     = 70.0f;
static const float CHARGING_WH_PER_PERCENT = 57.0f;  // from 25 charges, 13-27 Dec 2026
static const int   BATTERY_RESERVE        = 20;     // %, assumed shut-off; Deye Cloud does not report it
static const float HOME_AVERAGE_S         = 3600;   // smooths out kettles and pumps

static LGFX tft;
static LGFX_Sprite canvas(&tft);  // drawn off-screen first, so updates do not flicker
static WiFiManager wm;
static volatile bool wifiBusy = false;    // Wi-Fi is being changed: no cloud requests now
static volatile bool refreshNow = false;  // ask the clouds again right away
static volatile bool updateReady = false; // a newer version can be installed

// ---------- Deye Cloud ----------
static String accessToken;
static String inverterSn;

struct Reading {
  bool   valid = false;
  float  gridVoltage = 0;
  float  gridFrequency = 0;
  int    soc = -1;
  float  homePower = NAN;     // W, what the home uses now
  float  homeAverage = NAN;   // W, over about the last hour
  float  batteryPower = NAN;  // W, below zero while charging
  time_t gridSince = 0;       // when the grid came or went; 0 = not known
  bool   gridSinceLong = false;  // no change found in the last week
  time_t collected = 0;   // when the inverter took the reading (Unix time)
};
static Reading last;
static String lastError;

// After a failed connection: find out where it breaks, log the details and
// return a short text for the screen.
static String diagnoseNetwork() {
  auto canConnect = [](IPAddress ip, uint16_t port) {
    WiFiClient c;
    bool ok = c.connect(ip, port, 3000);
    c.stop();
    return ok;
  };
  bool router = canConnect(WiFi.gatewayIP(), 80);
  bool internet = canConnect(IPAddress(1, 1, 1, 1), 443);
  Serial.printf("Network: \"%s\" %s ch %d, signal %d dBm, IP %s, router %s %s, "
                "DNS %s, internet %s\n",
                WiFi.SSID().c_str(), WiFi.BSSIDstr().c_str(), WiFi.channel(),
                WiFi.RSSI(), WiFi.localIP().toString().c_str(),
                WiFi.gatewayIP().toString().c_str(),
                router ? "reachable" : "NOT reachable",
                WiFi.dnsIP().toString().c_str(),
                internet ? "reachable" : "NOT reachable");
  if (!internet) return "No internet on " + WiFi.SSID();
  return "Deye Cloud unreachable";
}

// POST a JSON body to Deye Cloud. Returns true and fills `doc` when the
// response says success.
static bool deyePost(const String &path, const String &body, JsonDocument &doc,
                     bool withToken = true, const String &query = "") {
  WiFiClientSecure client;
  client.setCACert(DEYE_ROOT_CA);
  HTTPClient http;
  http.setTimeout(20000);
  String url = login("deye_url") + path + query;
  if (!http.begin(client, url)) {
    lastError = "HTTP start failed";
    return false;
  }
  http.addHeader("Content-Type", "application/json");
  if (withToken) http.addHeader("Authorization", "bearer " + accessToken);

  int status = http.POST(body);
  String payload = http.getString();
  http.end();

  if (status <= 0) {
    lastError = diagnoseNetwork();
    return false;
  }
  doc.clear();
  if (deserializeJson(doc, payload)) {
    lastError = "Bad reply (HTTP " + String(status) + ")";
    return false;
  }
  if (!doc["success"].as<bool>()) {
    lastError = String("Cloud: ") + (doc["msg"] | "error");
    Serial.printf("%s -> HTTP %d: %s\n", path.c_str(), status, payload.c_str());
    // An expired or rejected token: log in again on the next try.
    if (status == 401 || status == 403) accessToken = "";
    return false;
  }
  return true;
}

static bool deyeLogin() {
  JsonDocument doc, req;
  req["appSecret"] = login("deye_secret");
  req["email"] = login("deye_email");
  req["password"] = login("deye_hash");
  String body;
  serializeJson(req, body);
  if (!deyePost("/account/token", body, doc, false,
                "?appId=" + login("deye_app_id"))) return false;
  accessToken = doc["accessToken"].as<String>();
  Serial.println("Logged in to Deye Cloud.");
  return accessToken.length() > 0;
}

// Find the inverter's serial number (the first inverter in the first station).
static bool deyeFindInverter() {
  JsonDocument doc;
  if (!deyePost("/station/list", "{\"page\":1,\"size\":20}", doc)) return false;
  JsonArray stations = doc["stationList"];
  if (stations.size() == 0) {
    lastError = "No station in account";
    return false;
  }
  long stationId = stations[0]["id"];

  String body = String("{\"page\":1,\"size\":20,\"stationIds\":[") +
                stationId + "]}";
  if (!deyePost("/station/device", body, doc)) return false;
  for (JsonObject d : doc["deviceListItems"].as<JsonArray>()) {
    if (String(d["deviceType"] | "") == "INVERTER") {
      inverterSn = d["deviceSn"].as<String>();
      Serial.printf("Inverter %s in station %ld\n", inverterSn.c_str(),
                    stationId);
      return true;
    }
  }
  lastError = "No inverter found";
  return false;
}

// NAN unless the whole text is a number: an empty value must not become 0.
static float deyeNumber(const String &s) {
  char *end;
  float v = strtof(s.c_str(), &end);
  return end == s.c_str() || *end || !isfinite(v) ? NAN : v;
}

static bool parseReading(JsonObject dev, Reading &r) {
  r = Reading();
  r.collected = dev["collectionTime"] | 0L;
  bool haveV = false, haveF = false;
  for (JsonObject item : dev["dataList"].as<JsonArray>()) {
    String key = item["key"] | "";
    String value = item["value"] | "";
    if (key == "gridVoltageL1l2") { r.gridVoltage = value.toFloat(); haveV = true; }
    else if (key == "gridFrequency") { r.gridFrequency = value.toFloat(); haveF = true; }
    else if (key == "soc") r.soc = value.toInt();
    else if (key == "totalConsumptionPower") r.homePower = deyeNumber(value);
    else if (key == "batteryPower") r.batteryPower = deyeNumber(value);
  }
  if (!haveV || !haveF) {
    lastError = "Grid values missing";
    return false;
  }
  r.valid = true;
  return true;
}

static bool deyeRead(Reading &r) {
  JsonDocument doc;
  String body = "{\"deviceList\":[\"" + inverterSn + "\"]}";
  if (!deyePost("/device/latest", body, doc)) return false;
  JsonObject dev = doc["deviceDataList"][0];
  if (dev.isNull()) {
    lastError = "No inverter data";
    return false;
  }
  return parseReading(dev, r);
}

// Running average of the home's use, given the reading before this one.
static float homeAverage(const Reading &before, const Reading &r) {
  if (isnan(r.homePower)) return before.homeAverage;
  if (isnan(before.homeAverage)) return r.homePower;
  float seconds = constrain((long)(r.collected - before.collected), 0L, 3L * 3600);
  return before.homeAverage + (1 - expf(-seconds / HOME_AVERAGE_S)) * (r.homePower - before.homeAverage);
}

static bool gridPresent(const Reading &r) {
  return r.gridVoltage >= GRID_MIN_VOLTAGE && r.gridFrequency >= GRID_MIN_FREQUENCY;
}

// Goes through one day of history, oldest first. True once the last change of the
// grid is in it; `since` then is the first reading after that change.
static bool scanHistory(JsonArrayConst rows, bool gridOn, time_t until, time_t &since, Reading &average) {
  bool changed = false;
  time_t first = 0;  // of the current stretch
  Reading before;
  for (JsonObjectConst row : rows) {
    Reading r;
    r.collected = atol(row["time"] | "0");
    float volts = NAN;
    for (JsonObjectConst item : row["itemList"].as<JsonArrayConst>()) {
      String key = item["key"] | "", value = item["value"] | "";
      if (key == "gridVoltageL1l2") volts = deyeNumber(value);
      else if (key == "totalConsumptionPower") r.homePower = deyeNumber(value);
    }
    if (!r.collected || r.collected > until) continue;
    r.homeAverage = homeAverage(before, r);
    before = r;
    if (isnan(volts)) continue;
    if ((volts >= GRID_MIN_VOLTAGE) != gridOn) { changed = true; first = 0; }
    else if (!first) first = r.collected;
  }
  if (first) since = first;
  average = before;
  return changed;
}

// Finds out from the inverter's history since when the grid is on or off, and
// the home's average use, which the board does not know after a start.
static bool readHistory(Reading &r) {
  time_t since = r.collected;
  for (int back = 0; back <= 7; back++) {
    char from[11], to[11];
    struct tm d;
    for (int end = 0; end < 2; end++) {
      localtime_r(&r.collected, &d);
      d.tm_mday += end - back;
      d.tm_hour = 12;
      mktime(&d);
      strftime(end ? to : from, sizeof from, "%Y-%m-%d", &d);
    }
    JsonDocument doc;
    String body = "{\"deviceSn\":\"" + inverterSn + "\",\"granularity\":1,\"startAt\":\"" + from + "\",\"endAt\":\"" + to +
                  "\",\"measurePoints\":[\"gridVoltageL1l2\",\"totalConsumptionPower\"]}";
    if (!deyePost("/device/history", body, doc)) return false;
    Reading average;
    bool changed = scanHistory(doc["dataList"], gridPresent(r), r.collected, since, average);
    if (!back && !isnan(average.homeAverage)) r.homeAverage = homeAverage(average, r);
    if (changed) { r.gridSince = since; return true; }
    if (back && !average.collected) return true;  // nothing recorded that day: not known
  }
  r.gridSinceLong = true;
  return true;
}

// One full update: log in and find the inverter if needed, then read it.
static bool updateFromCloud() {
  if (WiFi.status() != WL_CONNECTED) {
    lastError = "No Wi-Fi. Tap the gear to fix it";
    return false;
  }
  if (login("deye_url").isEmpty() || login("deye_hash").isEmpty()) {
    lastError = "Deye login not set up";
    return false;
  }
  if (accessToken.isEmpty() && !deyeLogin()) return false;
  if (inverterSn.isEmpty() && !deyeFindInverter()) return false;
  Reading r;
  if (!deyeRead(r)) return false;
  static bool historyRead = false;
  if (!last.valid || r.collected - last.collected > 900) historyRead = false;  // missed something
  r.homeAverage = homeAverage(last, r);
  if (!historyRead) {
    historyRead = readHistory(r);
    if (!historyRead) Serial.printf("Deye history failed: %s\n", lastError.c_str());  // again next time
  } else if (gridPresent(r) == gridPresent(last)) {
    r.gridSince = last.gridSince;
    r.gridSinceLong = last.gridSinceLong;
  } else {
    r.gridSince = r.collected;
  }
  last = r;
  lastError = "";
  Serial.printf("Grid %.1f V %.2f Hz since %ld%s, battery %d%% %.0f W, home %.0f W (average %.0f), collected %ld\n",
                r.gridVoltage, r.gridFrequency, (long)r.gridSince, r.gridSinceLong ? " (over a week)" : "",
                r.soc, r.batteryPower, r.homePower, r.homeAverage, (long)r.collected);
  return true;
}

#include "salus.h"
#include "yasno.h"
#include "location.h"
#include "alerts.h"
#include "weather.h"
#include "home.h"
#include "settings.h"
#include "cuts.h"
#include "battery.h"
#include "climate_page.h"
#include "alert_page.h"
#include "location_page.h"
#include "apps.h"
#include "self_update.h"
static String readLine() {
  String l = Serial.readStringUntil('\n');
  if (l.endsWith("\r")) l.remove(l.length() - 1);
  return l;
}

#ifdef SCREEN_TEST
#include "screentest.h"
#endif

// ---------- Network task ----------
// Cloud requests can take many seconds, so they run beside the screen.
static void networkTask(void *) {
  uint32_t nextDeye = millis(), nextClimate = millis(), nextSchedule = millis();
  uint32_t nextAlerts = millis(), nextPlace = millis(), nextWeather = millis(), nextBattery = millis();
  uint32_t nextCheck = millis() + (onTrial ? 0 : 20000);
  for (;;) {
    if (wifiBusy) { delay(100); continue; }
    if (refreshNow) { refreshNow = false; nextDeye = nextClimate = nextSchedule = nextAlerts = nextPlace = nextWeather = millis(); }
    if (view == View::Battery && (batteryAsked || (int32_t)(millis() - nextBattery) >= 0)) {  // first: somebody waits for it
      batteryAsked = false;
      nextBattery = millis() + (readBatteryDay(time(nullptr)) ? BATTERY_POLL_MS : RETRY_MS);
    }
    if (const int wanted = tempWanted) {
      String note = setClimate(wanted, time(nullptr));
      Serial.printf("Temperature %d: %s\n", wanted, note.length() ? note.c_str() : "set");
      xSemaphoreTake(homeLock, portMAX_DELAY);
      home.climate = climate;
      tempNote = note;
      if (tempWanted == wanted) tempWanted = 0;  // otherwise another one was chosen meanwhile
      homeChanged = true;
      xSemaphoreGive(homeLock);
      nextClimate = millis() + RETRY_MS;
    }
    if (groupChosen) { groupChosen = false; yasnoGroup = ""; nextSchedule = millis(); }
    if (placeChanged) { placeChanged = false; nextAlerts = nextWeather = millis(); }
    if (chosenPlace < 0 && (int32_t)(millis() - nextPlace) >= 0) {  // before what needs it
      int before = currentPlace();
      nextPlace = millis() + (findPlace() ? PLACE_AGAIN_MS : PLACE_RETRY_MS);
      if (currentPlace() != before) nextAlerts = nextWeather = millis();
    }
    if ((int32_t)(millis() - nextAlerts) >= 0) {
      bool ok = updateAlerts();
      if (!ok) Serial.printf("Alerts update failed: %s\n", alertError.c_str());
      xSemaphoreTake(homeLock, portMAX_DELAY);
      home.alert = alertState;
      home.alertError = alertError;
      homeChanged = true;
      xSemaphoreGive(homeLock);
      nextAlerts = millis() + alertRetryMs;
    }
    if ((int32_t)(millis() - nextWeather) >= 0) {
      bool ok = updateWeather();
      xSemaphoreTake(homeLock, portMAX_DELAY);
      home.weather = weather;
      homeChanged = true;
      xSemaphoreGive(homeLock);
      nextWeather = millis() + (ok ? WEATHER_POLL_MS : WEATHER_RETRY_MS);
    }
    if ((int32_t)(millis() - nextDeye) >= 0) {
      bool ok = updateFromCloud();
      if (!ok) Serial.printf("Deye update failed: %s\n", lastError.c_str());
      xSemaphoreTake(homeLock, portMAX_DELAY);
      home.deye = last;
      home.deyeError = lastError;
      homeChanged = true;
      xSemaphoreGive(homeLock);
      nextDeye = millis() + (ok ? POLL_MS : RETRY_MS);
    }
    if ((int32_t)(millis() - nextClimate) >= 0) {
      bool ok = updateClimate();
      if (ok) endHold(time(nullptr));
      if (!ok) Serial.printf("Salus update failed: %s\n", climateError.c_str());
      xSemaphoreTake(homeLock, portMAX_DELAY);
      home.climate = climate;
      home.climateError = climateError;
      homeChanged = true;
      xSemaphoreGive(homeLock);
      nextClimate = millis() + (ok ? POLL_MS : climateLoginRejected ? LOGIN_RETRY_MS : RETRY_MS);
    }
    if ((int32_t)(millis() - nextSchedule) >= 0) {
      bool ok = updateSchedule();
      if (!ok) Serial.printf("Yasno update failed: %s\n", scheduleError.c_str());
      xSemaphoreTake(homeLock, portMAX_DELAY);
      home.schedule = schedule;
      home.scheduleError = scheduleError;
      homeChanged = true;
      xSemaphoreGive(homeLock);
      nextSchedule = millis() + (ok ? YASNO_POLL_MS : YASNO_RETRY_MS);
    }
    if (checkNow || (int32_t)(millis() - nextCheck) >= 0) {
      bool ok = WiFi.status() == WL_CONNECTED && checkForUpdate();
      checkNow = false;
      uiDirty = true;
      nextCheck = millis() + (ok ? UPDATE_CHECK_MS : onTrial ? RETRY_MS : UPDATE_RETRY_MS);
    }
    delay(100);
  }
}

// ---------- Start and main loop ----------
// Wi-Fi can also be set over the USB cable: send three lines at 115200 baud:
// "wifi", the network name, the password. Saved on the board only.
static void checkSerialWifi() {
  if (!Serial.available()) return;
  Serial.setTimeout(3000);
  String command = readLine();
  if (loginCommand(command, readLine)) { refreshNow = true; return; }
  if (command != "wifi") return;
  String ssid = readLine(), password = readLine();
  if (ssid.isEmpty()) return;
  joinWifi({ssid, password}, currentWifi());
}

void setup() {
#ifdef SCREEN_TEST
  Serial.begin(230400);  // screens are sent to the PC
#else
  Serial.begin(115200);
#endif
  bool panelOk = tft.init();
  tft.setBrightness(200);
  canvas.setColorDepth(16);
  canvas.setPsram(true);
  bool canvasOk = canvas.createSprite(480, 480) != nullptr;
  Serial.printf("Display %s, canvas %s, free PSRAM %u\n",
                panelOk ? "ok" : "FAILED", canvasOk ? "ok" : "FAILED",
                (unsigned)ESP.getFreePsram());
  startTrial();

  WiFi.mode(WIFI_STA);
  wm.setTitle("Grid Light Wi-Fi");
  wm.setShowInfoUpdate(false);
  loadWifi();
  loadPlace();
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  WifiLogin wifi = savedWifi[0];
  if (wifi.ssid.length()) {
    showMessage("Connecting", "to " + wifi.ssid);
    WiFi.begin(wifi.ssid.c_str(), wifi.password.c_str());
    // Start anyway if it fails: loop() keeps trying, and the gear is there.
    bool ok = waitForWifi(12000);
    Serial.printf("Wi-Fi \"%s\": %s\n", wifi.ssid.c_str(), ok ? WiFi.localIP().toString().c_str() : "not connected");
  }

  configTzTime(TIME_ZONE, "pool.ntp.org", "time.google.com");
  renderHome();
  xTaskCreatePinnedToCore(networkTask, "network", 16384, nullptr, 1, nullptr, 0);
  if (wifi.ssid.isEmpty()) startScan();
}

SET_LOOP_TASK_STACK_SIZE(16 * 1024);  // the usual 8 KB is tight for drawing and the schedule

void loop() {
  static time_t shownMinute = 0;
  static uint32_t releasedAt = 0, lastJoin = 0;
  static bool pressed = true;  // a touch counts only after a release

  int32_t x, y;
  if (tft.getTouch(&x, &y)) {
#ifdef SCREEN_TEST
    if (!pressed) Serial.printf("finger %d,%d%s\n", (int)x, (int)y, ignoreFinger ? " ignored" : "");
    if (!ignoreFinger) pressed ? touchMove(x, y) : touchDown(x, y);
#else
    pressed ? touchMove(x, y) : touchDown(x, y);
#endif
    pressed = true;
    releasedAt = millis();
  } else if (millis() - releasedAt > 40) {
    pressed = false;
  }

#ifdef SCREEN_TEST
  testCommands();
#else
  checkSerialWifi();
#endif
  updateSettings();
  saveBest();
  updatePairs();
  updateBrownCard();
  updateDrive();
  updateTwinkly();
  updateClimatePage();
  watchTrial();
#ifndef SCREEN_TEST
  autoUpdate();
#endif

  // Keep trying the saved networks in turn, for example while the router restarts.
  if (WiFi.status() == WL_CONNECTED || wifiBusy) {
    lastJoin = millis();
    if (savedWifiTrying && !wifiBusy) { rememberWifi(currentWifi()); refreshNow = true; }
  } else if (millis() - lastJoin > 20000) {
    lastJoin = millis();
    joinNextSaved();
  }

  if (view != View::Home) {
    if (uiDirty) renderSettings();
  } else {
    // Redraw when there is new data, and every minute for the clock.
    time_t minute = time(nullptr) / 60;
    if (uiDirty || homeChanged || minute != shownMinute) {
      uiDirty = false;
      shownMinute = minute;
      renderHome();
    }
  }

  delay(view == View::DriveGame ? 1 : 10);
}
