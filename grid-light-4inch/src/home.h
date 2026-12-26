// The main screen: clock on top, below it one tile per device.
#pragma once
#include "fonts_ui.h"

// Everything the screen shows. The network task fills it in, loop() draws it.
struct HomeState {
  Reading  deye;
  String   deyeError;
  Climate  climate;
  String   climateError;
};
static HomeState home;
static SemaphoreHandle_t homeLock = xSemaphoreCreateMutex();
static volatile bool homeChanged = true;

// Calm dark theme (0xRRGGBB). Only the Deye tile uses strong colours.
static const uint32_t C_BG     = 0x10161D;
static const uint32_t C_TILE   = 0x1C252F;
static const uint32_t C_WHITE  = 0xFFFFFF;
static const uint32_t C_TEXT   = 0xE8EDF2;
static const uint32_t C_MUTED  = 0x8C9BAA;
static const uint32_t C_GREEN  = 0x23915B;
static const uint32_t C_RED    = 0xCF3F3F;
static const uint32_t C_GREY   = 0x3B4753;
static const uint32_t C_WARM   = 0xF0A35A;

static const int TILE_Y = 112, TILE_W = 216, TILE_H = 236, PAD = 20;
static const int WIDE_Y = 360, WIDE_H = 104;  // full-width tile at the bottom

static void text(const uint8_t *font, uint32_t color, textdatum_t datum,
                 const String &s, int x, int y) {
  canvas.loadFont(font);
  canvas.setTextDatum(datum);
  canvas.setTextColor(color);
  canvas.drawString(s, x, y);
}

// Small text over several lines, broken at spaces to fit a tile.
static void wrappedText(uint32_t color, const String &s, int x, int y) {
  canvas.loadFont(FONT_TEXT);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(color);
  String line;
  for (int i = 0; i < (int)s.length();) {
    int sp = s.indexOf(' ', i);
    if (sp < 0) sp = s.length();
    String word = s.substring(i, sp), longer = line.length() ? line + " " + word : word;
    if (line.length() && canvas.textWidth(longer) > TILE_W - 2 * PAD) {
      canvas.drawString(line, x, y);
      y += 27;
      longer = word;
    }
    line = longer;
    i = sp + 1;
  }
  canvas.drawString(line, x, y);
}

// Full-screen notice.
static void showMessage(const String &title, const String &l1 = "", const String &l2 = "") {
  canvas.fillScreen(C_BG);
  text(FONT_TITLE, C_TEXT, middle_center, title, 240, 190);
  text(FONT_TEXT, C_MUTED, middle_center, l1, 240, 246);
  text(FONT_TEXT, C_MUTED, middle_center, l2, 240, 276);
  canvas.pushSprite(0, 0);
}

static String ageText(long seconds) {
  if (seconds < 90) return "just now";
  if (seconds < 3600) return String(seconds / 60) + " min ago";
  return String(seconds / 3600) + " h ago";
}

// The button that opens the settings menu.
static void drawGear(int x, int y) {
  for (int i = 0; i < 4; i++) {
    float a = i * PI / 4, dx = cosf(a) * 13, dy = sinf(a) * 13;
    canvas.drawWideLine(lroundf(x - dx), lroundf(y - dy), lroundf(x + dx), lroundf(y + dy), 3, C_MUTED);
  }
  canvas.fillSmoothCircle(x, y, 11, C_MUTED);
  canvas.fillSmoothCircle(x, y, 5, C_BG);
}

static void drawHeader(time_t now, bool clockOk) {
  char clock[8] = "--:--", day[16] = "", date[16] = "";
  if (clockOk) {
    struct tm t;
    localtime_r(&now, &t);
    strftime(clock, sizeof clock, "%H:%M", &t);
    strftime(day, sizeof day, "%A", &t);
    strftime(date, sizeof date, "%d %B", &t);
  }
  text(FONT_CLOCK, C_TEXT, middle_left, clock, 18, 54);
  text(FONT_TEXT, C_TEXT, middle_right, day, 458, 62);
  text(FONT_TEXT, C_MUTED, middle_right, date[0] == '0' ? date + 1 : date, 458, 88);
  drawGear(442, 28);
}

// Battery charge left, as a bar.
static void drawBattery(int x, int soc) {
  const int left = x + PAD, w = TILE_W - 2 * PAD, y = TILE_Y + 194, h = 18;
  text(FONT_TEXT, C_WHITE, middle_left, "Battery", left, y - 22);
  text(FONT_TEXT, C_WHITE, middle_right, String(soc) + "%", left + w, y - 22);
  canvas.fillSmoothRoundRect(left, y, w, h, h / 2, (uint32_t)0x18222B);
  int fill = w * constrain(soc, 0, 100) / 100;
  if (soc > 0) canvas.fillSmoothRoundRect(left, y, max(fill, h), h, h / 2, (uint32_t)0xFFFFFF);
}

static long ageOf(const Reading &r, time_t now, bool clockOk) {
  return clockOk && r.collected ? (long)(now - r.collected) : 0;
}
static bool isFresh(const Reading &r, time_t now, bool clockOk) {
  return r.valid && ageOf(r, now, clockOk) <= STALE_AFTER_S;
}

static void drawDeye(int x, const HomeState &s, time_t now, bool clockOk) {
  const Reading &r = s.deye;
  long age = ageOf(r, now, clockOk);
  bool fresh = isFresh(r, now, clockOk);
  bool gridOn = fresh && r.gridVoltage >= GRID_MIN_VOLTAGE &&
                r.gridFrequency >= GRID_MIN_FREQUENCY;
  uint32_t color = !fresh ? C_GREY : gridOn ? C_GREEN : C_RED;
  int left = x + PAD;
  canvas.fillSmoothRoundRect(x, TILE_Y, TILE_W, TILE_H, 24, color);
  text(FONT_TEXT, C_WHITE, middle_left, "Deye", left, TILE_Y + 28);
  text(FONT_TITLE, C_WHITE, middle_left, !fresh ? "No data" : gridOn ? "Grid on" : "No grid", left, TILE_Y + 74);
  if (!fresh) {
    String why = s.deyeError.length() ? s.deyeError
               : r.valid ? "Inverter silent, last seen " + ageText(age) : "Asking Deye...";
    wrappedText(C_WHITE, why, left, TILE_Y + 114);
    return;  // an old battery level would only mislead
  }
  String details = gridOn ? String(r.gridVoltage, 0) + " V" : String();
  if (clockOk) details += (gridOn ? ", " : "") + ageText(age);
  text(FONT_TEXT, C_WHITE, middle_left, details, left, TILE_Y + 114);
  if (r.soc >= 0) drawBattery(x, r.soc);
}

static void drawClimate(int x, const HomeState &s) {
  const Climate &c = s.climate;
  bool fresh = c.valid && c.online && millis() - c.fetchedAt < STALE_AFTER_S * 1000UL;
  int left = x + PAD, w = TILE_W - 2 * PAD;
  canvas.fillSmoothRoundRect(x, TILE_Y, TILE_W, TILE_H, 24, C_TILE);
  text(FONT_TEXT, C_MUTED, middle_left, "Temperature", left, TILE_Y + 28);
  if (!fresh) {
    text(FONT_TEMP, C_MUTED, middle_left, "--", left, TILE_Y + 84);
    String why = s.climateError.length() ? s.climateError
               : c.valid && !c.online ? "Thermostat offline"
               : c.valid ? "No fresh data" : "Asking Salus...";
    wrappedText(C_MUTED, why, left, TILE_Y + 136);
    return;
  }
  text(FONT_TEMP, C_TEXT, middle_left, isnan(c.room) ? String("--") : String(c.room, 1) + "\u00b0", left, TILE_Y + 84);
  if (c.off) text(FONT_TEXT, C_MUTED, middle_left, "Thermostat off", left, TILE_Y + 136);
  else if (!isnan(c.target)) text(FONT_TEXT, C_MUTED, middle_left, "Target " + String(c.target, 1) + "\u00b0", left, TILE_Y + 136);
  // Warm pill while the boiler runs, quiet one otherwise.
  canvas.fillSmoothRoundRect(left, TILE_Y + 170, w, 46, 23, c.heating ? C_WARM : (uint32_t)0x2A3642);
  text(FONT_TEXT, c.heating ? 0x2B1A08 : C_MUTED, middle_center, c.heating ? "Heating on" : "Heating off", left + w / 2, TILE_Y + 193);
}

static String powerText(float watts) {
  if (isnan(watts)) return "--";
  long w = lroundf(watts);
  return labs(w) < 1000 ? String(w) + " W" : String(w / 1000.0f, 1) + " kW";
}
static String energyText(float kwh) {
  if (isnan(kwh)) return "--";
  return String(kwh, kwh < 9.95f ? 1 : 0) + " kWh";
}

// A big number with a small unit, such as "4.5 kWh". Returns its width.
static int valueWidth(const String &s) {
  int sp = s.indexOf(' ');
  canvas.loadFont(FONT_TITLE);
  int w = canvas.textWidth(sp < 0 ? s : s.substring(0, sp));
  if (sp < 0) return w;
  canvas.loadFont(FONT_TEXT);
  return w + 6 + canvas.textWidth(s.substring(sp + 1));
}
static void drawValue(const String &s, int x, int y) {
  int sp = s.indexOf(' ');
  text(FONT_TITLE, C_TEXT, middle_left, sp < 0 ? s : s.substring(0, sp), x, y);
  if (sp >= 0) text(FONT_TEXT, C_TEXT, middle_right, s.substring(sp + 1), x + valueWidth(s), y + 5);
}

static const int SOLAR_X = 142;  // where the solar column starts, from the left text edge

static void drawEnergy(const HomeState &s, time_t now, bool clockOk) {
  const Reading r = isFresh(s.deye, now, clockOk) ? s.deye : Reading();
  const int left = 16 + PAD, right = 464 - PAD, label = WIDE_Y + 28, value = WIDE_Y + 68;
  canvas.fillSmoothRoundRect(16, WIDE_Y, 448, WIDE_H, 24, C_TILE);
  text(FONT_TEXT, C_MUTED, middle_left, "Home use", left, label);
  drawValue(powerText(r.homePower), left, value);
  if (r.solarTotal > 0 || r.solarPower > 0) {  // false for NAN: no panels, no column
    text(FONT_TEXT, C_MUTED, middle_left, "Solar", left + SOLAR_X, label);
    drawValue(powerText(r.solarPower), left + SOLAR_X, value);
  }
  text(FONT_TEXT, C_MUTED, middle_right, "Used today", right, label);
  String today = energyText(r.homeToday);
  drawValue(today, right - valueWidth(today), value);
}

static void renderHome() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  HomeState s = home;
  homeChanged = false;
  xSemaphoreGive(homeLock);
  time_t now = time(nullptr);
  bool clockOk = now > 1700000000;  // NTP has set the clock
  canvas.fillScreen(C_BG);
  drawHeader(now, clockOk);
  drawDeye(16, s, now, clockOk);
  drawClimate(248, s);
  drawEnergy(s, now, clockOk);
  canvas.pushSprite(0, 0);
}
