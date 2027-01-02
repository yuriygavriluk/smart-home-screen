// The main screen: clock on top, below it one tile per device.
#pragma once
#include "fonts_ui.h"

// Everything the screen shows. The network task fills it in, loop() draws it.
struct HomeState {
  Reading  deye;
  String   deyeError;
  Climate  climate;
  String   climateError;
  Schedule schedule;
  String   scheduleError;
  AlertState alert;
  String   alertError;
  Weather  weather;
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
static const int WIDE_Y = 360, WIDE_H = 104, CUTS_TILE_W = 328;  // the bottom row: power cuts, and alerts beside them

static void drawAlertTile(const HomeState &s);  // in alert_page.h

static void text(const uint8_t *font, uint32_t color, textdatum_t datum,
                 const String &s, int x, int y) {
  canvas.loadFont(font);
  canvas.setTextDatum(datum);
  canvas.setTextColor(color);
  canvas.drawString(s, x, y);
}

// Small text over several lines, broken at spaces to fit a tile.
static void wrappedText(uint32_t color, const String &s, int x, int y, int width = TILE_W - 2 * PAD) {
  canvas.loadFont(FONT_TEXT);
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(color);
  String line;
  for (int i = 0; i < (int)s.length();) {
    int sp = s.indexOf(' ', i);
    if (sp < 0) sp = s.length();
    String word = s.substring(i, sp), longer = line.length() ? line + " " + word : word;
    if (line.length() && canvas.textWidth(longer) > width) {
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
  if (updateReady) canvas.fillSmoothCircle(x + 13, y - 13, 7, C_WARM);
}

// The button that opens the apps.
static void drawAppsButton(int x, int y) {
  for (int i = 0; i < 4; i++)
    canvas.fillSmoothRoundRect(x - 14 + (i % 2) * 16, y - 14 + (i / 2) * 16, 12, 12, 3, C_MUTED);
}

static const int WEATHER_RIGHT = 350;

static void drawUmbrella(int x, int y) {
  const uint32_t color = 0x6CB6F5;
  canvas.fillSmoothCircle(x, y, 13, color);
  canvas.fillRect(x - 14, y + 1, 29, 14, C_BG);  // keeps the upper half
  for (int i = -1; i <= 1; i++) canvas.fillSmoothCircle(x + i * 9, y + 2, 4, C_BG);
  canvas.drawWideLine(x, y - 2, x, y + 11, 1, color);
  canvas.drawWideLine(x, y + 11, x - 3, y + 13, 1, color);
  canvas.drawWideLine(x - 3, y + 13, x - 6, y + 11, 1, color);
}

static void drawSnowflake(int x, int y) {
  for (int i = 0; i < 6; i++) {
    float a = i * PI / 3 + PI / 6, c = cosf(a), s = sinf(a);
    canvas.drawWideLine(x, y, lroundf(x + 12 * c), lroundf(y + 12 * s), 1, C_TEXT);
    for (float turn : {-.9f, .9f})
      canvas.drawWideLine(lroundf(x + 7 * c), lroundf(y + 7 * s), lroundf(x + 7 * c + 5 * cosf(a + turn)), lroundf(y + 7 * s + 5 * sinf(a + turn)), 1, C_TEXT);
  }
}

// Under the temperature, left of the day: what is coming in the next 6 hours.
static void drawComing(const Weather &w) {
  if (!weatherFresh(w)) return;
  const bool both = w.rain && w.snow;
  if (w.rain) drawUmbrella(both ? 298 : 311, 60);
  if (w.snow) drawSnowflake(both ? 323 : 311, 62);
}

static void drawHeader(const HomeState &s, time_t now, bool clockOk) {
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
  text(FONT_WORD, weatherFresh(s.weather) ? C_TEXT : C_MUTED, middle_right, weatherText(s.weather), WEATHER_RIGHT, 28);
  drawComing(s.weather);
  drawGear(442, 28);
  drawAppsButton(382, 28);
}

// Battery charge left, as a bar.
static void drawBattery(int x, int soc) {
  const int left = x + PAD, w = TILE_W - 2 * PAD, y = TILE_Y + 204, h = 16;
  text(FONT_TEXT, C_WHITE, middle_left, "Battery", left, y - 22);
  text(FONT_TEXT, C_WHITE, middle_right, String(soc) + "%", left + w, y - 22);
  canvas.fillSmoothRoundRect(left, y, w, h, h / 2, (uint32_t)0x18222B);
  int fill = w * constrain(soc, 0, 100) / 100;
  if (soc > 0) canvas.fillSmoothRoundRect(left, y, max(fill, h), h, h / 2, (uint32_t)0xFFFFFF);
}

// About how long the battery lasts at the recent use. Empty when unknown.
static String timeLeftText(int soc, float homeAverage) {
  if (soc < 0 || isnan(homeAverage)) return "";
  if (soc <= BATTERY_RESERVE) return "Battery low";
  float hours = (soc - BATTERY_RESERVE) * BATTERY_WH_PER_PERCENT /
                (max(homeAverage, 0.0f) + INVERTER_OWN_USE_W);
  if (hours < 1.5f) return "~" + String(max(1L, lroundf(hours * 6)) * 10) + " min left";
  return "~" + String(lroundf(hours)) + " h left";
}

static String sinceWhen(time_t since, time_t now) {
  struct tm t;
  localtime_r(&since, &t);
  char s[20];
  strftime(s, sizeof s, since >= localTime(now, 0) ? "since %H:%M" : since >= localTime(now, -6) ? "since %a %H:%M" : "since %d %b", &t);
  return s;
}

// Since when the grid is on or off. Empty when unknown.
static String sinceText(const Reading &r, time_t now) {
  if (r.gridSinceLong) return "for over a week";
  return r.gridSince ? sinceWhen(r.gridSince, now) : String();
}

// How fast the battery changes, in whole percent: real cuts differ from this by
// about 1% per hour. On battery it goes with timeLeftText(). Empty when it rests.
static String speedText(const Reading &r, bool gridOn) {
  float speed = gridOn ? -r.batteryPower / CHARGING_WH_PER_PERCENT
                       : -(max(r.homeAverage, 0.0f) + INVERTER_OWN_USE_W) / BATTERY_WH_PER_PERCENT;
  long n = isnan(speed) ? 0 : lroundf(speed);
  if (r.soc < 0 || !n || (gridOn && (n < 0 || r.soc >= 100))) return "";
  return (n > 0 ? "+" : "") + String(n) + "% per hour";
}

static long ageOf(const Reading &r, time_t now, bool clockOk) {
  return clockOk && r.collected ? (long)(now - r.collected) : 0;
}
static Grid gridState(const Reading &r, time_t now, bool clockOk) {
  if (!r.valid || ageOf(r, now, clockOk) > STALE_AFTER_S) return Grid::Unknown;
  return gridPresent(r) ? Grid::On : Grid::Off;
}

static void drawDeye(int x, const HomeState &s, time_t now, bool clockOk) {
  const Reading &r = s.deye;
  long age = ageOf(r, now, clockOk);
  Grid grid = gridState(r, now, clockOk);
  bool fresh = grid != Grid::Unknown, gridOn = grid == Grid::On;
  uint32_t color = !fresh ? C_GREY : gridOn ? C_GREEN : C_RED;
  int left = x + PAD;
  canvas.fillSmoothRoundRect(x, TILE_Y, TILE_W, TILE_H, 24, color);
  text(FONT_TEXT, C_WHITE, middle_left, "Deye", left, TILE_Y + 28);
  text(FONT_TITLE, C_WHITE, middle_left, !fresh ? "No data" : gridOn ? "Grid on" : "No grid", left, TILE_Y + 65);
  if (!fresh) {
    String why = s.deyeError.length() ? s.deyeError
               : r.valid ? "Inverter silent, last seen " + ageText(age) : "Asking Deye...";
    wrappedText(C_WHITE, why, left, TILE_Y + 108);
    return;  // an old battery level would only mislead
  }
  if (clockOk) text(FONT_TEXT, 0xDDE5EA, middle_right, ageText(age), x + TILE_W - PAD, TILE_Y + 28);
  const String lines[] = {clockOk ? sinceText(r, now) : String(),
                          gridOn ? String(r.gridVoltage, 0) + " V" : timeLeftText(r.soc, r.homeAverage),
                          speedText(r, gridOn)};
  int y = TILE_Y + 100;
  for (const String &line : lines) {
    if (line.isEmpty()) continue;
    text(FONT_TEXT, C_WHITE, middle_left, line, left, y);
    y += 26;
  }
  if (r.soc >= 0) drawBattery(x, r.soc);
}

static bool climateFresh(const Climate &c) {
  return c.valid && c.online && millis() - c.fetchedAt < STALE_AFTER_S * 1000UL;
}

static void drawClimate(int x, const HomeState &s) {
  const Climate &c = s.climate;
  bool fresh = climateFresh(c);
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
  canvas.fillSmoothRoundRect(left, TILE_Y + 172, w, 46, 23, c.heating ? C_WARM : (uint32_t)0x2A3642);
  text(FONT_TEXT, c.heating ? 0x2B1A08 : C_MUTED, middle_center, c.heating ? "Heating on" : "Heating off", left + w / 2, TILE_Y + 195);
}

static bool scheduleFresh(const Schedule &s, bool clockOk) {
  return clockOk && s.valid && millis() - s.fetchedAt < YASNO_STALE_MS;
}

// The big font, or a smaller one for a text too wide for the power cuts tile.
static const uint8_t *cutsFont(const String &value) {
  canvas.loadFont(FONT_TITLE);
  return canvas.textWidth(value) <= CUTS_TILE_W - 2 * PAD ? FONT_TITLE : FONT_WORD;
}

// When the light should come back, or when the next power cut is due.
// A tap opens the page with all of them (cuts.h).
static void drawSchedule(const HomeState &s, time_t now, bool clockOk) {
  const int left = 16 + PAD, right = 16 + CUTS_TILE_W - PAD;
  Outlook o = {"Power cuts", "No data", s.scheduleError.length() ? s.scheduleError : String("asking Yasno...")};
  bool fresh = scheduleFresh(s.schedule, clockOk);
  if (fresh) o = outlook(s.schedule, now, gridState(s.deye, now, clockOk));
  canvas.fillSmoothRoundRect(16, WIDE_Y, CUTS_TILE_W, WIDE_H, 24, C_TILE);
  text(FONT_TEXT, C_MUTED, middle_left, o.label, left, WIDE_Y + 22);
  text(FONT_TEXT, C_MUTED, middle_left, o.source, left, WIDE_Y + 84);
  text(cutsFont(o.value), fresh ? C_TEXT : C_MUTED, middle_left, o.value, left, WIDE_Y + 54);
  canvas.drawWideLine(right - 8, WIDE_Y + 14, right, WIDE_Y + 22, 2, C_MUTED);
  canvas.drawWideLine(right, WIDE_Y + 22, right - 8, WIDE_Y + 30, 2, C_MUTED);
}

static void renderHome() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  HomeState s = home;
  homeChanged = false;
  xSemaphoreGive(homeLock);
  time_t now = time(nullptr);
  bool clockOk = now > 1700000000;  // NTP has set the clock
  canvas.fillScreen(C_BG);
  drawHeader(s, now, clockOk);
  drawDeye(16, s, now, clockOk);
  drawClimate(248, s);
  drawSchedule(s, now, clockOk);
  drawAlertTile(s);
  canvas.pushSprite(0, 0);
}
