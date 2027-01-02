// Settings menu behind the gear on the main screen: change Wi-Fi on the screen
// itself or with a phone, and restart. Closes by itself when left alone.
#pragma once
#include <esp_wifi.h>
#include "version.h"

enum class View { Home, Settings, Networks, Keyboard, Phone, Apps, Game, Pairs, Software, Cuts, BrownCard, DriveGame, Alert, City, Groups, Twinkly, Battery, Climate };
static View view = View::Home;
static bool uiDirty = true;
static uint32_t lastTouchAt = 0;
static const uint32_t MENU_TIMEOUT_MS  = 120000;
static const uint32_t PHONE_TIMEOUT_MS = 300000;

static void openView(View v) { view = v; uiDirty = true; lastTouchAt = millis(); }

// In apps.h, pairs.h, self_update.h, cuts.h, brown_card.h, city_drive.h, alert_page.h, location_page.h, twinkly.h, battery.h and climate_page.h.
static void drawApps();
static void drawGame();
static bool drawSlide();
static void drawPairs();
static bool drawTurns();
static void tapApps(int x, int y);
static void tapGame(int x, int y);
static void tapPairs(int x, int y);
static void drawSoftware();
static void tapSoftware(int x, int y);
static void drawCuts();
static void tapCuts(int x, int y);
static void updateCuts();
static void openCuts();
static void drawGroups();
static void drawTwinkly();
static void drawBatteryChart();
static void tapBattery(int x, int y);
static void openBattery();
static void drawClimateNow();
static void tapClimate(int x, int y);
static void openClimate();
static void tapTwinkly(int x, int y);
static void tapGroups(int x, int y);
static void drawBrownCard();
static void tapBrownCard(int x, int y);
static void drawDrive();
static void tapDrive(int x, int y);
static void drawAlertPage();
static void tapAlertPage(int x, int y);
static void openCityChoice();
static void drawCityChoice();
static void tapCityChoice(int x, int y);

// ---------- Joining a network ----------
struct WifiLogin { String ssid, password; };

// The network the board is on, or is trying to join.
static WifiLogin currentWifi() {
  wifi_config_t c = {};
  WifiLogin l;
  if (esp_wifi_get_config(WIFI_IF_STA, &c) != ESP_OK) return l;
  char buf[65] = {};
  memcpy(buf, c.sta.ssid, 32);
  l.ssid = buf;
  memset(buf, 0, sizeof buf);
  memcpy(buf, c.sta.password, 64);
  l.password = buf;
  return l;
}

// The networks that worked, last used first. The board keeps them itself, in its
// own memory: the framework holds only one, and did not always save a new one.
static const int MAX_SAVED_WIFI = 6;
static WifiLogin savedWifi[MAX_SAVED_WIFI];
static int savedWifiNext = 1;      // which one to try next
static bool savedWifiTrying = false;

// Puts a network first in the list; the oldest drops out when it is full.
static void putFirst(WifiLogin *list, int size, WifiLogin l) {
  int at = 0;
  while (at < size - 1 && list[at].ssid != l.ssid) at++;
  for (; at > 0; at--) list[at] = list[at - 1];
  list[0] = l;
}

static void rememberWifi(const WifiLogin &l) {
  savedWifiNext = 1;
  savedWifiTrying = false;
  if (l.ssid.isEmpty() || (l.ssid == savedWifi[0].ssid && l.password == savedWifi[0].password)) return;
  putFirst(savedWifi, MAX_SAVED_WIFI, l);
  Preferences p;
  if (!p.begin("wifi", false)) { Serial.println("Wi-Fi list not saved"); return; }
  for (int i = 0; i < MAX_SAVED_WIFI; i++) {
    p.putString(("s" + String(i)).c_str(), savedWifi[i].ssid);
    p.putString(("p" + String(i)).c_str(), savedWifi[i].password);
  }
  p.end();
}

static void loadWifi() {
  Preferences p;
  if (p.begin("wifi", true)) {
    for (int i = 0; i < MAX_SAVED_WIFI; i++)
      savedWifi[i] = {p.getString(("s" + String(i)).c_str(), ""), p.getString(("p" + String(i)).c_str(), "")};
    p.end();
  }
  if (savedWifi[0].ssid.isEmpty()) rememberWifi(currentWifi());  // saved by an older version
}

static bool waitForWifi(uint32_t ms) {
  for (uint32_t t = millis(); millis() - t < ms; delay(100))
    if (WiFi.status() == WL_CONNECTED) return true;
  return false;
}

static void rejoin(const WifiLogin &l) {
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  WiFi.disconnect();
  delay(200);
  if (l.ssid.length()) WiFi.begin(l.ssid.c_str(), l.password.c_str());
}

// Tries the next saved network: the board may have moved to another place.
static void joinNextSaved() {
  if (savedWifiNext >= MAX_SAVED_WIFI || savedWifi[savedWifiNext].ssid.isEmpty()) savedWifiNext = 0;
  rejoin(savedWifi[savedWifiNext++]);
  savedWifiTrying = true;
}

// Tries a network. It is saved only once it works; otherwise the old one stays.
static bool joinWifi(const WifiLogin &wanted, const WifiLogin &old) {
  wifiBusy = true;
  showMessage("Connecting", "to " + wanted.ssid);
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  WiFi.disconnect();
  delay(300);
  WiFi.begin(wanted.ssid.c_str(), wanted.password.c_str());
  bool ok = waitForWifi(15000);
  Serial.printf("Wi-Fi \"%s\": %s\n", wanted.ssid.c_str(), ok ? "connected" : "FAILED");
  if (ok) {
    rememberWifi(wanted);
    showMessage("Connected", "to " + wanted.ssid);
  } else {
    rejoin(old);
    showMessage("Not connected", "Check the password", "and try again.");
  }
  delay(1800);
  if (!ok) waitForWifi(8000);  // back on the old network
  wifiBusy = false;
  refreshNow = true;
  return ok;
}

// ---------- Drawing helpers ----------
static const uint32_t C_KEY = 0x2A3642;

static void button(int x, int y, int w, int h, const String &label,
                   uint32_t fill = C_KEY, uint32_t color = C_TEXT) {
  canvas.fillSmoothRoundRect(x, y, w, h, min(h / 2, 12), fill);
  text(FONT_TEXT, color, middle_center, label, x + w / 2, y + h / 2);
}

static void titleBar(const String &title) {
  canvas.fillScreen(C_BG);
  canvas.drawWideLine(34, 24, 22, 36, 2, C_TEXT);  // back arrow
  canvas.drawWideLine(22, 36, 34, 48, 2, C_TEXT);
  canvas.loadFont(FONT_TITLE);
  bool fits = canvas.textWidth(title) < 400;
  text(fits ? FONT_TITLE : FONT_TEXT, C_TEXT, middle_left, title, 56, 36);
}
static bool backTapped(int x, int y) { return x < 100 && y < 68; }
static bool in(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

// Shortens text to a width; keeps the end when `tail` is set.
static String fitText(String s, int width, bool tail = false) {
  canvas.loadFont(FONT_TEXT);
  if (canvas.textWidth(s) <= width) return s;
  while (s.length() && canvas.textWidth(s + "...") > width)
    s = tail ? s.substring(1) : s.substring(0, s.length() - 1);
  return tail ? "..." + s : s + "...";
}

// ---------- Settings ----------
static const int SETTING_Y = 76, SETTING_STEP = 65;

static void drawSettings() {
  bool on = WiFi.status() == WL_CONNECTED;
  titleBar("Settings");
  const char *labels[] = {"Wi-Fi network", "Set up Wi-Fi by phone", "Location", "Software", "Restart screen"};
  for (int i = 0; i < 5; i++) {
    int y = SETTING_Y + i * SETTING_STEP;
    canvas.fillSmoothRoundRect(16, y, 448, 57, 18, C_TILE);
    text(FONT_TEXT, C_TEXT, middle_left, labels[i], 36, y + 28);
    if (i == 2) text(FONT_TEXT, C_MUTED, middle_right, fitText(String(chosenPlace < 0 ? "auto: " : "") + PLACES[currentPlace()].name, 270), 444, y + 28);
    if (i == 3) text(FONT_TEXT, updateReady ? C_WARM : C_MUTED, middle_right, updateReady ? "update ready" : APP_VERSION, 444, y + 28);
    if (i == 0) text(FONT_TEXT, on ? C_MUTED : C_WARM, middle_right,
                     fitText(on ? WiFi.SSID() : String("Not connected"), 220), 444, y + 28);
  }
  if (on) {
    int s = WiFi.RSSI();
    text(FONT_TEXT, C_MUTED, middle_left, String("Signal: ") +
         (s > -60 ? "good" : s > -72 ? "fair" : "weak") + " (" + s + " dBm)", 36, 420);
    text(FONT_TEXT, C_MUTED, middle_left, "Address: " + WiFi.localIP().toString(), 36, 448);
  } else {
    text(FONT_TEXT, C_MUTED, middle_left, "Saved: " + fitText(currentWifi().ssid, 300), 36, 420);
  }
}

// ---------- Network list ----------
struct FoundWifi { String ssid; int rssi; bool open; };
static FoundWifi networks[20];
static int networkCount = 0, networkPage = 0;
static bool scanning = false;
static const int PER_PAGE = 5;

static void startScan() {
  networkCount = networkPage = 0;
  scanning = true;
  wifiBusy = true;  // no reconnect attempts meanwhile: they would block the scan
  if (WiFi.status() != WL_CONNECTED) { WiFi.disconnect(); delay(100); }
  WiFi.scanDelete();
  WiFi.scanNetworks(true);
  openView(View::Networks);
}

static void pollScan() {
  int n = WiFi.scanComplete();
  if (!scanning || n == WIFI_SCAN_RUNNING) return;
  for (int i = 0; i < n && networkCount < 20; i++) {  // strongest first
    String ssid = WiFi.SSID(i);
    bool known = ssid.isEmpty();
    for (int k = 0; k < networkCount; k++) known |= networks[k].ssid == ssid;
    if (!known) networks[networkCount++] = {ssid, (int)WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN};
  }
  WiFi.scanDelete();
  scanning = false;
  uiDirty = true;
}

static void drawNetworks() {
  titleBar("Choose Wi-Fi");
  if (scanning || !networkCount)
    text(FONT_TEXT, C_MUTED, middle_center, scanning ? "Searching..." : "No networks found", 240, 220);
  for (int i = 0; i < PER_PAGE && networkPage * PER_PAGE + i < networkCount; i++) {
    const FoundWifi &n = networks[networkPage * PER_PAGE + i];
    int y = 76 + i * 66;
    canvas.fillSmoothRoundRect(16, y, 448, 58, 16, C_TILE);
    text(FONT_TEXT, C_TEXT, middle_left, fitText(n.ssid, 300), 36, y + 29);
    if (n.open) text(FONT_TEXT, C_MUTED, middle_right, "open", 400, y + 29);
    int bars = n.rssi > -60 ? 4 : n.rssi > -70 ? 3 : n.rssi > -80 ? 2 : 1;
    for (int b = 0; b < 4; b++)
      canvas.fillRect(412 + b * 9, y + 40 - (6 + b * 6), 6, 6 + b * 6, b < bars ? C_TEXT : C_KEY);
  }
  button(16, 416, 218, 52, "Search again");
  if (networkCount > PER_PAGE) button(246, 416, 218, 52, "More");
}

// ---------- Keyboard ----------
static String typedFor, typed;
static bool shifted = false, symbols = false;
static const char *LETTERS[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
static const char *SYMBOLS[] = {"!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.<>/", "?~`"};
static const int KEY_Y = 138, KEY_H = 68, KEY_W = 48;

static int rowLeft(int row) { return row == 3 ? 72 : (480 - KEY_W * (int)strlen((symbols ? SYMBOLS : LETTERS)[row])) / 2; }

static void drawKeyboard() {
  titleBar(typedFor);
  canvas.fillSmoothRoundRect(16, 76, 448, 50, 12, C_TILE);
  text(FONT_TEXT, typed.length() ? C_TEXT : C_MUTED, middle_left,
       typed.length() ? fitText(typed, 410, true) + "|" : String("Password"), 32, 101);
  for (int r = 0; r < 4; r++) {
    const char *keys = (symbols ? SYMBOLS : LETTERS)[r];
    for (int i = 0; keys[i]; i++) {
      char c = shifted ? toupper(keys[i]) : keys[i];
      button(rowLeft(r) + i * KEY_W + 2, KEY_Y + r * KEY_H + 2, KEY_W - 4, KEY_H - 6, String(c));
    }
  }
  int y3 = KEY_Y + 3 * KEY_H + 2, y4 = KEY_Y + 4 * KEY_H + 2;
  if (!symbols) button(2, y3, 66, KEY_H - 6, "Shift", shifted ? C_TEXT : C_TILE, shifted ? C_BG : C_TEXT);
  button(412, y3, 66, KEY_H - 6, "Del", C_TILE);
  button(2, y4, 92, KEY_H - 6, symbols ? "abc" : "#+=", C_TILE);
  button(98, y4, 220, KEY_H - 6, "Space");
  bool ready = typed.length() >= 8;  // the shortest password Wi-Fi allows
  button(322, y4, 156, KEY_H - 6, "Connect", ready ? C_GREEN : C_TILE, ready ? C_WHITE : C_MUTED);
}

static void tapKeyboard(int x, int y) {
  if (y < KEY_Y) return;
  int row = min((y - KEY_Y) / KEY_H, 4);
  char add = 0;
  if (row == 4) {
    if (x < 96) { symbols = !symbols; shifted = false; }
    else if (x < 320) add = ' ';
    else if (typed.length() >= 8) {
      if (joinWifi({typedFor, typed}, currentWifi())) { typed = ""; openView(View::Home); }
      lastTouchAt = millis();
    }
  } else if (row == 3 && x >= 410) {
    if (typed.length()) typed.remove(typed.length() - 1);
  } else if (row == 3 && x < 70 && !symbols) {
    shifted = !shifted;
  } else {
    const char *keys = (symbols ? SYMBOLS : LETTERS)[row];
    int i = x < rowLeft(row) ? -1 : (x - rowLeft(row)) / KEY_W;
    if (i >= 0 && i < (int)strlen(keys)) {
      add = shifted ? toupper(keys[i]) : keys[i];
      if (row > 0) shifted = false;  // capital applies to one letter
    }
  }
  if (add && typed.length() < 63) typed += add;
}

// ---------- Setup by phone ----------
static WifiLogin beforePhone;

static void startPhoneSetup() {
  beforePhone = currentWifi();
  wifiBusy = true;
  showMessage("One moment", "Opening the setup network");
  wm.setConfigPortalBlocking(false);
  wm.setConfigPortalTimeout(0);
  wm.startConfigPortal(SETUP_AP_NAME, setupPassword().c_str());
  openView(View::Phone);
}

static void endPhoneSetup(bool connected) {
  if (!connected) wm.stopConfigPortal();
  WiFi.mode(WIFI_STA);
  if (connected) rememberWifi(currentWifi());
  else rejoin(beforePhone);
  wifiBusy = false;
  refreshNow = true;
  openView(View::Home);
}

static void drawPhone() {
  titleBar("Set up by phone");
  const String lines[] = {"1. On your phone, join this Wi-Fi:", SETUP_AP_NAME,
                          "2. Its password:", setupPassword(),
                          "3. Open this address in the browser:", "192.168.4.1"};
  for (int i = 0; i < 6; i++)
    text(i % 2 ? FONT_TITLE : FONT_TEXT, i % 2 ? C_TEXT : C_MUTED, middle_left,
         lines[i], 30, 104 + (i / 2) * 108 + (i % 2) * 40);
  text(FONT_TEXT, C_MUTED, middle_left, "Then choose your home network.", 30, 440);
}

// ---------- Taps and drawing for every page ----------
static void leaveNetworks() {
  bool wasOffline = WiFi.status() != WL_CONNECTED;
  scanning = false;
  wifiBusy = false;
  if (wasOffline) rejoin(savedWifi[0]);
}

static void handleTap(int x, int y) {
  lastTouchAt = millis();
  uiDirty = true;
  switch (view) {
    case View::Home:
      if (y < 125 && x >= 412) openView(View::Settings);
      else if (y < 125 && x > 320) openView(View::Apps);
      else if (y >= WIDE_Y) { if (x >= 352) openView(View::Alert); else openCuts(); }
      else if (y >= 125) { if (x < 240) openBattery(); else openClimate(); }
      break;
    case View::Settings:
      if (backTapped(x, y)) openView(View::Home);
      else if (y >= SETTING_Y) switch ((y - SETTING_Y) / SETTING_STEP) {
        case 0: startScan(); break;
        case 1: startPhoneSetup(); break;
        case 2: openCityChoice(); break;
        case 3: openView(View::Software); break;
        case 4: showMessage("Restarting"); delay(500); ESP.restart();
      }
      break;
    case View::Networks: {
      if (backTapped(x, y)) { leaveNetworks(); openView(View::Settings); break; }
      if (y >= 410) {
        if (x < 240) startScan();
        else if (networkCount > PER_PAGE) networkPage = (networkPage + 1) * PER_PAGE < networkCount ? networkPage + 1 : 0;
        break;
      }
      int i = y < 76 ? -1 : networkPage * PER_PAGE + (y - 76) / 66;
      if (i < 0 || i >= networkCount) break;
      typed = "";
      typedFor = networks[i].ssid;
      shifted = symbols = false;
      if (!networks[i].open) openView(View::Keyboard);
      else if (joinWifi({typedFor, ""}, currentWifi())) openView(View::Home);
      break;
    }
    case View::Keyboard:
      if (backTapped(x, y)) startScan();
      else tapKeyboard(x, y);
      break;
    case View::Phone:
      if (backTapped(x, y)) endPhoneSetup(false);
      break;
    case View::Apps: tapApps(x, y); break;
    case View::Game: tapGame(x, y); break;
    case View::Pairs: tapPairs(x, y); break;
    case View::Software: tapSoftware(x, y); break;
    case View::Cuts: tapCuts(x, y); break;
    case View::BrownCard: tapBrownCard(x, y); break;
    case View::DriveGame: tapDrive(x, y); break;
    case View::Alert: tapAlertPage(x, y); break;
    case View::City: tapCityChoice(x, y); break;
    case View::Groups: tapGroups(x, y); break;
    case View::Twinkly: tapTwinkly(x, y); break;
    case View::Battery: tapBattery(x, y); break;
    case View::Climate: tapClimate(x, y); break;
  }
}

// Runs from loop(): background work of the open page and the time-out.
static void updateSettings() {
  if (view == View::Networks) pollScan();
  if (view == View::Cuts || view == View::Alert) updateCuts();
  if (view == View::Phone && wm.process()) {
    endPhoneSetup(true);
    return;
  }
  if (view == View::Home) return;
  if (millis() - lastTouchAt < (view == View::Phone ? PHONE_TIMEOUT_MS : MENU_TIMEOUT_MS)) return;
  if (view == View::Phone) endPhoneSetup(false);
  else if (view == View::Networks || view == View::Keyboard) leaveNetworks();
  typed = "";
  openView(View::Home);
}

static void renderSettings() {
  uiDirty = false;
  if (view == View::Game && drawSlide()) return;
  if (view == View::Pairs && drawTurns()) return;
  switch (view) {
    case View::Home:     return;
    case View::Settings: drawSettings(); break;
    case View::Networks: drawNetworks(); break;
    case View::Keyboard: drawKeyboard(); break;
    case View::Phone:    drawPhone(); break;
    case View::Apps:     drawApps(); break;
    case View::Game:     drawGame(); break;
    case View::Pairs:    drawPairs(); break;
    case View::Software: drawSoftware(); break;
    case View::Cuts:     drawCuts(); break;
    case View::BrownCard: drawBrownCard(); break;
    case View::DriveGame: drawDrive(); break;
    case View::Alert:    drawAlertPage(); break;
    case View::City:     drawCityChoice(); break;
    case View::Groups:   drawGroups(); break;
    case View::Twinkly:  drawTwinkly(); break;
    case View::Battery:  drawBatteryChart(); break;
    case View::Climate:  drawClimateNow(); break;
  }
  canvas.pushSprite(0, 0);
}
