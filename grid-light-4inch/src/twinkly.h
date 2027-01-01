// App: turns a Twinkly light string on and off, over the home's own Wi-Fi. The lamp
// answers a short broadcast with its address, and needs no password. Only a tap
// switches it. The requests run in a task of their own while the page is open, so a
// tap does not wait for the clouds.
#pragma once
#include <WiFiUdp.h>

static const uint32_t LAMP_POLL_MS = 4000;
enum class Lamp : uint8_t { Unknown, Off, On };
struct LampState { Lamp lamp = Lamp::Unknown; String name, error; };
static LampState lampState;                 // guarded by homeLock
static volatile Lamp lampWanted = Lamp::Unknown;  // what a tap asked for
static volatile bool lampChecked = false;   // asked at least once since the page opened
static volatile bool lampRunning = false;
static String lampAddress, lampToken, lampMode;  // used by the task only

// ---------- Talking to the lamp ----------
static String lampSetting(const char *key) {
  Preferences p;
  String v;
  if (p.begin("lamp", true) && p.isKey(key)) v = p.getString(key);
  p.end();
  return v;
}
static void keepLampSetting(const char *key, const String &v) {
  if (v == lampSetting(key)) return;
  Preferences p;
  if (p.begin("lamp", false)) p.putString(key, v);
  p.end();
}

// The first lamp that answers: its address backwards, "OK", and its name.
static bool findLamp() {
  lampAddress = lampToken = "";
  WiFiUDP udp;
  if (!udp.begin(5556)) return false;
  for (int tries = 0; tries < 3 && lampAddress.isEmpty(); tries++) {
    udp.beginPacket(WiFi.broadcastIP(), 5555);
    udp.write((const uint8_t *)"\x01" "discover", 9);
    udp.endPacket();
    for (int i = 0; i < 20 && lampAddress.isEmpty(); i++) {
      delay(50);
      uint8_t reply[64] = {};
      if (udp.parsePacket() <= 0 || udp.read(reply, sizeof reply - 1) < 7 || memcmp(reply + 4, "OK", 2)) continue;
      lampAddress = udp.remoteIP().toString();
      keepLampSetting("name", (const char *)reply + 6);
    }
  }
  udp.stop();
  if (lampAddress.length()) keepLampSetting("address", lampAddress);
  Serial.printf("Lamp %s\n", lampAddress.length() ? "found" : "not found");
  return lampAddress.length();
}

// One request; a body makes it a POST. Returns the HTTP status.
static int askLamp(const String &path, const String &body, JsonDocument &doc) {
  HTTPClient http;
  http.setConnectTimeout(2500);
  http.setTimeout(4000);
  if (!http.begin("http://" + lampAddress + "/xled/v1/" + path)) return -1;
  if (lampToken.length()) http.addHeader("X-Auth-Token", lampToken);
  if (body.length()) http.addHeader("Content-Type", "application/json");
  int status = body.length() ? http.POST(body) : http.GET();
  String reply = http.getString();
  http.end();
  doc.clear();
  if (status == 200 && (deserializeJson(doc, reply) || doc["code"] != 1000)) return -2;
  return status;
}

static bool lampLogin() {
  static const char *LETTERS64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
  String challenge;  // any 32 bytes in base64
  for (int i = 0; i < 42; i++) challenge += LETTERS64[esp_random() % 62];
  JsonDocument doc;
  lampToken = "";
  if (askLamp("login", "{\"challenge\":\"" + challenge + "A=\"}", doc) != 200) return false;
  const String answer = doc["challenge-response"] | "";
  lampToken = doc["authentication_token"] | "";
  return lampToken.length() && askLamp("verify", "{\"challenge-response\":\"" + answer + "\"}", doc) == 200;
}

// Logs in when needed: a login lasts 4 hours, or until somebody else logs in.
static bool lampCall(const String &path, const String &body, JsonDocument &doc) {
  for (int tries = 0; tries < 2; tries++) {
    if (lampToken.isEmpty() && !lampLogin()) return false;
    int status = askLamp(path, body, doc);
    if (status == 200) return true;
    if (status != 401) return false;
    lampToken = "";
  }
  return false;
}

static bool readLampMode() {
  JsonDocument doc;
  if (!lampCall("led/mode", "", doc)) return false;
  lampMode = doc["mode"] | "";
  for (const char *show : {"movie", "playlist", "effect", "color", "demo"})
    if (lampMode == show) keepLampSetting("mode", lampMode);  // to come back to it
  return lampMode.length();
}

// On brings back what the lamp showed last. True when the lamp confirms it.
static bool switchLamp(bool on) {
  const String last = lampSetting("mode");
  const String modes[] = {!on ? String("off") : last.length() ? last : String("movie"), "movie", "effect"};
  for (int i = 0; i < (on ? 3 : 1); i++) {
    JsonDocument doc;
    if (!lampCall("led/mode", "{\"mode\":\"" + modes[i] + "\"}", doc)) continue;
    if (readLampMode() && (lampMode != "off") == on) return true;
  }
  return false;
}

// One round of the task: a switch if one was asked for, otherwise a look at the lamp.
static void lampRound() {
  const Lamp wanted = lampWanted;
  LampState s;
  bool ok = false;
  if (WiFi.status() != WL_CONNECTED || wifiBusy) {
    s.error = "Wi-Fi not connected";
  } else {
    if (lampAddress.isEmpty()) lampAddress = lampSetting("address");
    for (int tries = 0; tries < 2 && !ok; tries++) {  // the lamp may have got a new address
      if ((lampAddress.isEmpty() || tries) && !findLamp()) break;
      ok = wanted == Lamp::Unknown ? readLampMode() : switchLamp(wanted == Lamp::On);
    }
    if (!ok) s.error = lampAddress.isEmpty() ? "Lamp not found. Is it plugged in, and on the same Wi-Fi as this screen?"
                                            : "The lamp does not answer as expected. Try again.";
  }
  if (ok) s.lamp = lampMode == "off" ? Lamp::Off : Lamp::On;
  s.name = lampSetting("name");
  xSemaphoreTake(homeLock, portMAX_DELAY);
  lampState = s;
  if (lampWanted == wanted) lampWanted = Lamp::Unknown;  // otherwise it was tapped again meanwhile
  xSemaphoreGive(homeLock);
  lampChecked = true;
  uiDirty = true;
}

static void lampTask(void *) {
  uint32_t next = millis();
  while (view == View::Twinkly || lampWanted != Lamp::Unknown) {
    if (lampWanted != Lamp::Unknown || (int32_t)(millis() - next) >= 0) {
      lampRound();
      next = millis() + LAMP_POLL_MS;
    }
    delay(50);
  }
  lampRunning = false;
  vTaskDelete(nullptr);
}

// ---------- Page ----------
static void openTwinkly() {
  lampChecked = false;
  xSemaphoreTake(homeLock, portMAX_DELAY);
  lampState = LampState();
  xSemaphoreGive(homeLock);
  openView(View::Twinkly);
}

// Runs from loop().
static void updateTwinkly() {
  if (view != View::Twinkly || lampRunning) return;
  lampRunning = true;
  if (xTaskCreatePinnedToCore(lampTask, "lamp", 8192, nullptr, 1, nullptr, 0) != pdPASS) lampRunning = false;
}

static void drawPowerSign(int x, int y, uint32_t color, uint32_t back) {
  canvas.fillSmoothCircle(x, y, 38, color);
  canvas.fillSmoothCircle(x, y, 29, back);
  canvas.fillRect(x - 13, y - 40, 27, 30, back);
  canvas.fillSmoothRoundRect(x - 4, y - 44, 9, 42, 4, color);
}

static const int LAMP_X = 240, LAMP_Y = 222, LAMP_R = 92;

static void drawTwinkly() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  LampState s = lampState;
  xSemaphoreGive(homeLock);
  const Lamp wanted = lampWanted;
  const bool on = s.lamp == Lamp::On, known = s.lamp != Lamp::Unknown;
  titleBar("Twinkly");
  const uint32_t fill = on ? C_WARM : known ? C_KEY : C_TILE, sign = on ? 0x2B1A08 : known ? C_TEXT : C_GREY;
  canvas.fillSmoothCircle(LAMP_X, LAMP_Y, LAMP_R, fill);
  drawPowerSign(LAMP_X, LAMP_Y, sign, fill);
  String title = wanted == Lamp::On ? "Turning on..." : wanted == Lamp::Off ? "Turning off..."
               : on ? "On" : known ? "Off" : lampChecked ? "No data" : "Looking for the lamp...";
  canvas.loadFont(FONT_TITLE);
  text(canvas.textWidth(title) < 440 ? FONT_TITLE : FONT_TEXT, known || wanted != Lamp::Unknown ? C_TEXT : C_MUTED, middle_center, title, 240, 354);
  if (s.error.length() && wanted == Lamp::Unknown) wrappedText(C_MUTED, s.error, 36, 396, 408);
  else if (known && wanted == Lamp::Unknown) text(FONT_TEXT, C_MUTED, middle_center, on ? "Tap to turn it off" : "Tap to turn it on", 240, 396);
  if (s.name.length()) text(FONT_TEXT, C_MUTED, middle_center, fitText(s.name, 440), 240, 452);
}

static void tapTwinkly(int x, int y) {
  if (backTapped(x, y)) { openView(View::Apps); return; }
  if ((x - LAMP_X) * (x - LAMP_X) + (y - LAMP_Y) * (y - LAMP_Y) > (LAMP_R + 12) * (LAMP_R + 12)) return;
  xSemaphoreTake(homeLock, portMAX_DELAY);
  if (lampState.lamp != Lamp::Unknown && lampWanted == Lamp::Unknown)
    lampWanted = lampState.lamp == Lamp::On ? Lamp::Off : Lamp::On;
  xSemaphoreGive(homeLock);
}

static void iconTwinkly(int x, int y) {
  static const uint32_t C[] = {0xFFD166, 0xEF6F6C, 0x6CB6F5, 0x7FD48A, 0xC792EA};
  static const int8_t AT[][2] = {{-34, -14}, {-17, 4}, {0, 10}, {17, 4}, {34, -14}};
  for (int i = 0; i < 4; i++) canvas.drawWideLine(x + AT[i][0], y + AT[i][1] - 12, x + AT[i + 1][0], y + AT[i + 1][1] - 12, 1, C_MUTED);
  for (int i = 0; i < 5; i++) {
    canvas.fillRect(x + AT[i][0] - 3, y + AT[i][1] - 11, 7, 6, C_GREY);
    canvas.fillEllipse(x + AT[i][0], y + AT[i][1] + 4, 7, 10, C[i]);
  }
}
