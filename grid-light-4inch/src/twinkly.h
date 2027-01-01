// App: turns a Twinkly light string on and off and sets its brightness, over the home's own Wi-Fi. The lamp
// answers a short broadcast with its address, and needs no password. Only a
// touch changes it. The requests run in a task of their own while the page is open, so a
// tap does not wait for the clouds.
#pragma once
#include <WiFiUdp.h>

static const uint32_t LAMP_POLL_MS = 4000;
enum class Lamp : uint8_t { Unknown, Off, On };
struct LampState { Lamp lamp = Lamp::Unknown; int bright = -1; String name, error; };  // bright in %, -1 = unknown
static LampState lampState;                 // guarded by homeLock
static volatile Lamp lampWanted = Lamp::Unknown;  // what a tap asked for
static volatile int brightWanted = -1;      // what the slider asked for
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

static int readBright() {
  JsonDocument doc;
  if (!lampCall("led/out/brightness", "", doc)) return -1;
  return doc["mode"] == "disabled" ? 100 : constrain(doc["value"] | -1, -1, 100);  // disabled: not dimmed
}

// One round of the task: what a touch asked for, and a look at the lamp.
static void lampRound() {
  const Lamp wanted = lampWanted;
  const int bright = brightWanted;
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
  if (ok) {
    s.lamp = lampMode == "off" ? Lamp::Off : Lamp::On;
    JsonDocument doc;
    if (bright >= 0) lampCall("led/out/brightness", "{\"mode\":\"enabled\",\"type\":\"A\",\"value\":" + String(bright) + "}", doc);
    s.bright = readBright();
    if (bright >= 0 && s.bright != bright) s.error = "Brightness not changed. Try again.";
  }
  s.name = lampSetting("name");
  xSemaphoreTake(homeLock, portMAX_DELAY);
  lampState = s;
  if (lampWanted == wanted) lampWanted = Lamp::Unknown;  // otherwise it was tapped again meanwhile
  if (brightWanted == bright) brightWanted = -1;
  xSemaphoreGive(homeLock);
  lampChecked = true;
  uiDirty = true;
}

static bool lampAsked() { return lampWanted != Lamp::Unknown || brightWanted >= 0; }

static void lampTask(void *) {
  uint32_t next = millis();
  while (view == View::Twinkly || lampAsked()) {
    if (lampAsked() || (int32_t)(millis() - next) >= 0) {
      lampRound();
      next = millis() + LAMP_POLL_MS;
    }
    delay(50);
  }
  lampRunning = false;
  vTaskDelete(nullptr);
}

// ---------- Page ----------
static const int LAMP_X = 240, LAMP_Y = 166, LAMP_R = 78;
static const int BAR_X = 40, BAR_Y = 400, BAR_W = 400;
static bool onSlider = false;     // the finger went down on the slider
static int slideTo = -1;         // where it is; sent to the lamp when it is lifted
static uint32_t slideAt = 0;

static void openTwinkly() {
  lampChecked = onSlider = false;
  slideTo = -1;
  xSemaphoreTake(homeLock, portMAX_DELAY);
  lampState = LampState();
  xSemaphoreGive(homeLock);
  openView(View::Twinkly);
}

// Runs from loop().
static void updateTwinkly() {
  if (slideTo >= 0 && millis() - slideAt > 150) {  // the finger was lifted
    brightWanted = slideTo;
    slideTo = -1;
  }
  if ((view != View::Twinkly && !lampAsked()) || lampRunning) return;
  lampRunning = true;
  if (xTaskCreatePinnedToCore(lampTask, "lamp", 8192, nullptr, 1, nullptr, 0) != pdPASS) lampRunning = false;
}

static void drawPowerSign(int x, int y, uint32_t color, uint32_t back) {
  canvas.fillSmoothCircle(x, y, 38, color);
  canvas.fillSmoothCircle(x, y, 29, back);
  canvas.fillRect(x - 13, y - 40, 27, 30, back);
  canvas.fillSmoothRoundRect(x - 4, y - 44, 9, 42, 4, color);
}

// The finger is on the slider. Steps of 5; never 0, which would look like a broken lamp.
static void holdLamp(int x) {
  if (!onSlider || view != View::Twinkly) return;
  const int to = constrain(((x - BAR_X) * 20 + BAR_W / 2) / BAR_W, 1, 20) * 5;
  lastTouchAt = slideAt = millis();
  if (to != slideTo) uiDirty = true;
  slideTo = to;
}

static void drawBright(int bright, bool on) {
  const int x = BAR_X + bright * BAR_W / 100;
  const uint32_t color = on ? C_WARM : C_MUTED;
  text(FONT_TEXT, C_MUTED, middle_left, "Brightness", BAR_X, BAR_Y - 42);
  text(FONT_TEXT, C_TEXT, middle_right, String(bright) + "%", BAR_X + BAR_W, BAR_Y - 42);
  canvas.fillSmoothRoundRect(BAR_X - 6, BAR_Y - 6, BAR_W + 12, 12, 6, C_KEY);
  canvas.fillSmoothRoundRect(BAR_X - 6, BAR_Y - 6, x - BAR_X + 12, 12, 6, color);
  canvas.fillSmoothCircle(x, BAR_Y, 18, color);
}

static void drawTwinkly() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  LampState s = lampState;
  const Lamp wanted = lampWanted;
  const int asked = slideTo >= 0 ? slideTo : (int)brightWanted;
  xSemaphoreGive(homeLock);
  const bool on = s.lamp == Lamp::On, known = s.lamp != Lamp::Unknown;
  titleBar("Twinkly");
  const uint32_t fill = on ? C_WARM : known ? C_KEY : C_TILE, sign = on ? 0x2B1A08 : known ? C_TEXT : C_GREY;
  canvas.fillSmoothCircle(LAMP_X, LAMP_Y, LAMP_R, fill);
  drawPowerSign(LAMP_X, LAMP_Y, sign, fill);
  String title = wanted == Lamp::On ? "Turning on..." : wanted == Lamp::Off ? "Turning off..."
               : on ? "On" : known ? "Off" : lampChecked ? "No data" : "Looking for the lamp...";
  canvas.loadFont(FONT_TITLE);
  text(canvas.textWidth(title) < 440 ? FONT_TITLE : FONT_TEXT, known || wanted != Lamp::Unknown ? C_TEXT : C_MUTED, middle_center, title, 240, 276);
  if (s.error.length() && wanted == Lamp::Unknown) wrappedText(C_MUTED, s.error, 36, 314, 408);
  else if (known && wanted == Lamp::Unknown) text(FONT_TEXT, C_MUTED, middle_center, on ? "Tap to turn it off" : "Tap to turn it on", 240, 314);
  if (s.bright >= 0) drawBright(asked >= 0 ? asked : s.bright, on);
  if (s.name.length()) text(FONT_TEXT, C_MUTED, middle_center, fitText(s.name, 440), 240, 452);
}

static void tapTwinkly(int x, int y) {
  if (backTapped(x, y)) { openView(View::Apps); return; }
  xSemaphoreTake(homeLock, portMAX_DELAY);
  onSlider = lampState.bright >= 0 && abs(y - BAR_Y) < 32;
  xSemaphoreGive(homeLock);
  if (onSlider) { holdLamp(x); return; }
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
