// The page behind the Deye tile: the battery's charge through one day, from the
// inverter's own history. Times without grid are shaded.
#pragma once

static const int SLOT_MIN = 5, SLOTS = 24 * 60 / SLOT_MIN;  // the inverter reports about every 5 minutes
static const int SLOT_GAP = 6;           // the line goes on over half an hour without reports
static const int BATTERY_DAYS = 7;       // how far back the arrows go
static const uint32_t BATTERY_POLL_MS = 120000;
static const int PLOT_X = 70, PLOT_Y = 120, PLOT_W = 384, PLOT_H = 240;
static const uint32_t C_LINE = 0x6CB6F5, C_NO_GRID = 0x4A2429;

struct BatteryDay {
  time_t date = 0;             // its midnight; 0 = nothing asked yet
  bool valid = false;
  int8_t soc[SLOTS];           // %, -1 = no report
  int8_t off[SLOTS];           // 1 = no grid, 0 = grid, -1 = no report
  String error;
};
static BatteryDay batteryDay;                // guarded by homeLock
static volatile int batteryBack = 0;         // days before today
static volatile bool batteryAsked = false;   // read it now
static int batteryAt = -1;                   // the slot under the finger
static bool onChart = false;                 // the finger went down on the chart

// ---------- Reading ----------
static void fillBatteryDay(JsonArrayConst rows, BatteryDay &b) {
  memset(b.soc, -1, sizeof b.soc);
  memset(b.off, -1, sizeof b.off);
  for (JsonObjectConst row : rows) {
    time_t at = atol(row["time"] | "0");
    if (localTime(at, 0) != b.date) continue;
    struct tm t;
    localtime_r(&at, &t);
    const int slot = (t.tm_hour * 60 + t.tm_min) / SLOT_MIN;
    for (JsonObjectConst item : row["itemList"].as<JsonArrayConst>()) {
      String key = item["key"] | "";
      float v = deyeNumber(item["value"] | "");
      if (isnan(v)) continue;
      if (key == "soc" && v >= 0 && v <= 100) { b.soc[slot] = lroundf(v); b.valid = true; }
      else if (key == "gridVoltageL1l2") b.off[slot] = v < GRID_MIN_VOLTAGE;
    }
  }
  if (!b.valid) b.error = "Deye has no battery data for this day.";
}

// Runs in the network task. The regular Deye update logs in and finds the inverter.
static bool readBatteryDay(time_t now) {
  BatteryDay b;
  b.date = localTime(now, -batteryBack);
  bool ok = false;
  if (WiFi.status() != WL_CONNECTED) b.error = "No Wi-Fi";
  else if (accessToken.isEmpty() || inverterSn.isEmpty()) b.error = lastError.length() ? lastError : String("Connecting to Deye...");
  else {
    time_t next = localTime(b.date, 1);
    char from[11], to[11];
    struct tm t;
    localtime_r(&b.date, &t);
    strftime(from, sizeof from, "%Y-%m-%d", &t);
    localtime_r(&next, &t);
    strftime(to, sizeof to, "%Y-%m-%d", &t);
    JsonDocument doc;
    ok = deyePost("/device/history", "{\"deviceSn\":\"" + inverterSn + "\",\"granularity\":1,\"startAt\":\"" + from + "\",\"endAt\":\"" + to +
                  "\",\"measurePoints\":[\"soc\",\"gridVoltageL1l2\"]}", doc);
    if (ok) fillBatteryDay(doc["dataList"], b);
    else b.error = lastError;
  }
  xSemaphoreTake(homeLock, portMAX_DELAY);
  if (ok || batteryDay.date != b.date || !batteryDay.valid) batteryDay = b;  // a failed refresh keeps the chart
  xSemaphoreGive(homeLock);
  uiDirty = true;
  return ok;
}

// ---------- Page ----------
static void showBatteryDay(int back) {
  batteryBack = back;
  batteryAt = -1;
  batteryAsked = true;
}
static void openBattery() {
  onChart = false;
  showBatteryDay(0);
  openView(View::Battery);
}

static int slotX(int slot) { return PLOT_X + slot * PLOT_W / SLOTS; }
static int socY(int soc) { return PLOT_Y + PLOT_H - soc * PLOT_H / 100; }

// The report nearest to a slot, or -1 when there is none within half an hour.
static int nearestReport(const BatteryDay &b, int slot) {
  for (int d = 0; d <= SLOT_GAP; d++)
    for (int s : {slot - d, slot + d})
      if (s >= 0 && s < SLOTS && b.soc[s] >= 0) return s;
  return -1;
}

// How fast the charge changed in the hour around a report, not mixing times with
// and without grid. Empty when it rested, or when there are too few reports.
static String batterySpeed(const BatteryDay &b, int at) {
  int from = at, to = at;
  for (int s = at; s >= max(0, at - SLOT_GAP) && (b.off[s] < 0 || b.off[s] == b.off[at]); s--) if (b.soc[s] >= 0) from = s;
  for (int s = at; s <= min(SLOTS - 1, at + SLOT_GAP) && (b.off[s] < 0 || b.off[s] == b.off[at]); s++) if (b.soc[s] >= 0) to = s;
  if (to - from < SLOT_GAP - 1) return "";
  long n = lroundf((b.soc[to] - b.soc[from]) * 60.0f / SLOT_MIN / (to - from));
  return n ? String("  ") + (n > 0 ? "+" : "") + String(n) + "% per hour" : String();
}

// The line above the chart: the value under the finger, or the day in short.
static String batteryText(const BatteryDay &b) {
  if (batteryAt >= 0) {
    int at = nearestReport(b, batteryAt);
    return at < 0 ? cutTime(batteryAt * SLOT_MIN, true) + "  no data" : cutTime(at * SLOT_MIN, true) + "  " + String(b.soc[at]) + "%" + batterySpeed(b, at);
  }
  int low = 101, high = -1;
  for (int8_t v : b.soc) if (v >= 0) { low = min(low, (int)v); high = max(high, (int)v); }
  return "Lowest " + String(low) + "%, highest " + String(high) + "%";
}

static void drawBatteryPlot(const BatteryDay &b, bool today) {
  bool anyOff = false;
  for (int s = 0, grid = -1, seen = -SLOT_GAP; s < SLOTS; s++) {
    if (b.off[s] >= 0) { grid = b.off[s]; seen = s; }
    if (grid != 1 || s - seen >= SLOT_GAP) continue;
    bool more = false;  // not past the newest report
    for (int n = s; n < SLOTS && n <= seen + SLOT_GAP; n++) more = more || b.off[n] >= 0;
    if (!more) continue;
    canvas.fillRect(slotX(s), PLOT_Y, slotX(s + 1) - slotX(s), PLOT_H, C_NO_GRID);
    anyOff = true;
  }
  for (int v = 0; v <= 100; v += 25) {
    canvas.fillRect(PLOT_X, socY(v), PLOT_W, 1, v ? C_KEY : C_MUTED);
    text(FONT_TEXT, C_MUTED, middle_right, String(v) + "%", PLOT_X - 8, socY(v));
  }
  for (int h = 0; h <= 24; h += 3) {
    const int x = PLOT_X + h * PLOT_W / 24;
    canvas.fillRect(x, PLOT_Y + PLOT_H, 1, 6, C_MUTED);
    text(FONT_TEXT, C_MUTED, middle_center, cutTime(h * 60, false), x, PLOT_Y + PLOT_H + 20);
  }
  int before = -1;
  for (int s = 0; s < SLOTS; s++) {
    if (b.soc[s] < 0) continue;
    const int from = before >= 0 && s - before <= SLOT_GAP ? before : s;
    canvas.drawWideLine(slotX(from), socY(b.soc[from]), slotX(s), socY(b.soc[s]), 1, C_LINE);
    before = s;
  }
  const int at = batteryAt >= 0 ? nearestReport(b, batteryAt) : today ? before : -1;
  if (batteryAt >= 0) canvas.fillRect(slotX(at >= 0 ? at : batteryAt), PLOT_Y, 1, PLOT_H, C_TEXT);
  if (at >= 0) {
    canvas.fillSmoothCircle(slotX(at), socY(b.soc[at]), 8, C_BG);
    canvas.fillSmoothCircle(slotX(at), socY(b.soc[at]), 6, C_LINE);
  }
  text(FONT_TEXT, batteryAt >= 0 ? C_TEXT : C_MUTED, middle_left, batteryText(b), 24, 88);
  if (anyOff) {
    canvas.fillRect(358, 80, 16, 16, C_NO_GRID);
    text(FONT_TEXT, C_MUTED, middle_left, "No grid", 382, 88);
  }
}

static void drawBatteryPage(time_t now) {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  BatteryDay b = batteryDay;
  xSemaphoreGive(homeLock);
  const int back = batteryBack;
  titleBar("Battery");
  const time_t date = localTime(now, -back);
  if (b.date == date && b.valid) {
    drawBatteryPlot(b, !back);
  } else {
    const bool failed = b.date == date && b.error.length();
    text(FONT_TITLE, C_MUTED, middle_left, failed ? "No data" : "Asking Deye...", 24, 110);
    if (failed) wrappedText(C_MUTED, b.error, 24, 150, 432);
  }
  struct tm t;
  localtime_r(&date, &t);
  char day[24];
  strftime(day, sizeof day, back > 1 ? "%A, %d %b" : back ? "Yesterday, %d %b" : "Today, %d %b", &t);
  text(FONT_TEXT, C_TEXT, middle_center, day, 240, 436);
  if (back < BATTERY_DAYS - 1) button(16, 410, 84, 52, "<");
  if (back) button(380, 410, 84, 52, ">");
}
static void drawBatteryChart() { drawBatteryPage(time(nullptr)); }

// The finger moves over the chart.
static void holdBattery(int x) {
  if (!onChart || view != View::Battery) return;
  const int at = constrain((x - PLOT_X) * SLOTS / PLOT_W, 0, SLOTS - 1);
  lastTouchAt = millis();
  if (at != batteryAt) uiDirty = true;
  batteryAt = at;
}

static void tapBattery(int x, int y) {
  onChart = y >= PLOT_Y - 10 && y < PLOT_Y + PLOT_H + 10 && x >= PLOT_X - 20;
  if (backTapped(x, y)) openView(View::Home);
  else if (onChart) holdBattery(x);
  else if (y >= 396 && x < 120 && batteryBack < BATTERY_DAYS - 1) showBatteryDay(batteryBack + 1);
  else if (y >= 396 && x >= 360 && batteryBack) showBatteryDay(batteryBack - 1);
}
