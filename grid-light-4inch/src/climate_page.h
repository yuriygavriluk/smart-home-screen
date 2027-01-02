// The page behind the Temperature tile: the schedule kept in the thermostat, and a
// temperature for now. The schedule itself is never written. A temperature set
// while the schedule runs is a "temporary hold": the thermostat keeps it until
// somebody ends it. The phone app does so when the next step of the schedule
// starts, and so does this, also after a restart.
#pragma once

static const int TEMP_STEP = 50, TEMP_MIN = 500, TEMP_MAX = 3500;  // 0.01 deg C; limits of the thermostat
static const uint32_t TEMP_SEND_MS = 2000;      // after the last tap on + or -
static const int TEMP_BACK = -1;                // asks for the schedule again
static volatile int tempWanted = 0;             // what the network task is to set; 0 = nothing
static String tempNote;                         // why it was not set; guarded by homeLock
static int tempDraft = 0;                       // being chosen with + and -
static uint32_t tempDraftAt = 0;
static int climateDay = 0;                      // the schedule shown: days from today

static void tempNoteClear() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  tempNote = "";
  xSemaphoreGive(homeLock);
}
static String degreesText(int t) { return String(t / 100.0f, 1) + "\u00b0"; }

// ---------- Schedule ----------
// The step of the schedule that starts next. False when there is none.
static bool nextStep(const Climate &c, time_t now, time_t &at, int &temp) {
  for (int d = 0; d <= 7; d++) {
    struct tm t;
    time_t midnight = localTime(now, d);
    localtime_r(&midnight, &t);
    const ClimateDay &day = c.week[(t.tm_wday + 6) % 7];
    for (int i = 0; i < day.count; i++) {
      at = localTime(now, d, day.step[i].at);
      temp = day.step[i].temp;
      if (at > now) return true;
    }
  }
  return false;
}

// ---------- Setting (network task) ----------
// When to end the hold set here. Kept in the board's memory, to outlast a restart.
static time_t holdUntil() {
  Preferences p;
  String v;
  if (p.begin("climate", true) && p.isKey("until")) v = p.getString("until");
  p.end();
  return atol(v.c_str());
}
static bool keepHoldUntil(time_t t) {
  if (t == holdUntil()) return true;
  Preferences p;
  if (p.begin("climate", false)) p.putString("until", String((long)t));
  p.end();
  return t == holdUntil();
}

// Why no temperature can be set now; empty when it can.
static String cannotSet(const Climate &c, time_t now) {
  time_t at;
  int temp;
  if (!climateFresh(c)) return "No fresh data";
  if (c.off) return "The thermostat is switched off";
  if (c.holiday) return "Holiday mode is on";
  if (isnan(c.target)) return "No fresh data";
  if (c.manual) return "";
  if (now < 1700000000) return "The clock is not set yet";
  return nextStep(c, now, at, temp) ? "" : "The schedule is not known";
}

static bool salusSet(const String &pairs) {
  String reply;
  if (!salusCall("setMultiDeviceAttributes2", salusDevice + pairs, reply)) return false;
  String code = elementText(reply, "retCode");
  return code.isEmpty() || code == "0";
}

// Sets what was asked for and reads it back. Returns what went wrong, or "".
static String setClimate(int wanted, time_t now) {
  String why = cannotSet(climate, now);
  if (why.length()) return why;
  if (WiFi.status() != WL_CONNECTED) return "Wi-Fi not connected";
  if (salusToken.isEmpty() && !salusLogin()) return climateError;
  if (wanted == TEMP_BACK) {
    salusSet("&name1=A88&value1=0");
  } else {
    String pairs = "&name1=A85&value1=" + String(wanted);
    if (!climate.manual) {
      time_t at;
      int temp;
      nextStep(climate, now, at, temp);
      // First of all: a hold without a known end could heat for days.
      if (!keepHoldUntil(at)) return "Not set: the screen's memory failed";
      pairs += "&name2=A88&value2=1";
    }
    salusSet(pairs);
  }
  // The cloud may report an error for a change it made, so only reading it back counts.
  if (!updateClimate()) return "Not sure it was set: " + climateError;
  bool done = wanted == TEMP_BACK ? !climate.hold : lroundf(climate.target * 100) == wanted && (climate.manual || climate.hold);
  return done ? "" : "The thermostat did not take it. Try again.";
}

// Goes back to the schedule once its next step has started. Called after each reading.
static void endHold(time_t now) {
  const time_t until = holdUntil();
  if (!until || now < 1700000000) return;
  if (!climate.hold) { if (now >= until) keepHoldUntil(0); return; }
  if (now < until || climate.manual) return;
  bool ok = salusSet("&name1=A88&value1=0") && updateClimate() && !climate.hold;
  Serial.printf("Back to the heating schedule: %s\n", ok ? "done" : "not yet");  // again at the next reading
  if (ok) keepHoldUntil(0);
}

// ---------- Page ----------
static void openClimate() {
  climateDay = 0;
  tempNoteClear();
  openView(View::Climate);
}

// Runs from loop(): sends the temperature once it has been chosen.
static void updateClimatePage() {
  if (tempDraft && millis() - tempDraftAt > TEMP_SEND_MS) {
    tempWanted = tempDraft;
    tempDraft = 0;
    uiDirty = true;
  }
  static uint32_t drawn = 0;
  if (view == View::Climate && (homeChanged || millis() - drawn > 30000)) { uiDirty = true; drawn = millis(); }
}

// The line under the temperature.
static String climateLine(const Climate &c, time_t now, const String &note) {
  if (tempWanted) return tempWanted == TEMP_BACK ? "Going back to the schedule..." : "Setting...";
  if (tempDraft) return "";
  if (note.length()) return note;
  String why = cannotSet(c, now);
  if (why.length()) return why;
  if (c.manual) return "Manual mode: stays until you change it";
  time_t at;
  int temp;
  nextStep(c, now, at, temp);
  if (c.hold) {
    const time_t until = holdUntil();
    if (!until) return "Set with the phone, not by the schedule";
    if (until <= now) return "Going back to the schedule...";
    at = until;
  }
  const String when = (at >= localTime(now, 1) ? "tomorrow " : "") + clockText(at);
  return c.hold ? "Only until " + when + ", then the schedule" : "Schedule: " + degreesText(temp) + " from " + when;
}

static void drawClimatePage(time_t now) {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  Climate c = home.climate;
  String error = home.climateError, note = tempNote;
  homeChanged = false;  // the main screen is drawn anew anyway when it opens
  xSemaphoreGive(homeLock);
  titleBar("Temperature");
  if (!c.valid) {
    text(FONT_TITLE, C_MUTED, middle_left, "No data", 24, 110);
    wrappedText(C_MUTED, error.length() ? error : String("Asking Salus..."), 24, 150, 432);
    return;
  }
  const bool fresh = climateFresh(c), can = cannotSet(c, now).isEmpty();
  text(FONT_TEXT, C_TEXT, middle_left, "Room " + (fresh && !isnan(c.room) ? String(c.room, 1) + "\u00b0" : String("--")), 24, 88);
  if (fresh) text(FONT_TEXT, c.heating ? C_WARM : C_MUTED, middle_right, c.heating ? "Heating on" : "Heating off", 456, 88);
  const int chosen = tempDraft ? tempDraft : tempWanted > 0 ? (int)tempWanted : 0;
  text(FONT_TEMP, can ? C_TEXT : C_MUTED, middle_center, chosen ? degreesText(chosen) : fresh && !c.off && !isnan(c.target) ? String(c.target, 1) + "\u00b0" : String("--"), 240, 148);
  if (can) {
    for (int x : {24, 372}) {
      canvas.fillSmoothRoundRect(x, 112, 84, 72, 16, C_KEY);
      canvas.fillRect(x + 28, 146, 29, 5, C_TEXT);
      if (x > 200) canvas.fillRect(x + 40, 134, 5, 29, C_TEXT);
    }
  }
  text(FONT_TEXT, note.length() && !tempWanted && !tempDraft ? C_WARM : C_MUTED, middle_center, fitText(climateLine(c, now, note), 450), 240, 210);
  if (can && c.hold && !c.manual && !tempWanted && !tempDraft) button(130, 232, 220, 46, "Back to schedule");

  const time_t midnight = localTime(now, climateDay);
  struct tm t, n;
  localtime_r(&midnight, &t);
  localtime_r(&now, &n);
  const ClimateDay &day = c.week[(t.tm_wday + 6) % 7];
  const int minute = n.tm_hour * 60 + n.tm_min;
  for (int i = 0; i < day.count; i++) {
    const bool current = !climateDay && day.step[i].at <= minute && (i + 1 == day.count || day.step[i + 1].at > minute);
    const int x = 16 + i % 3 * 152, y = 294 + i / 3 * 54;
    canvas.fillSmoothRoundRect(x, y, 144, 46, 12, current ? C_GREY : C_TILE);
    text(FONT_TEXT, current ? C_TEXT : C_MUTED, middle_left, cutTime(day.step[i].at, true), x + 12, y + 23);
    text(FONT_TEXT, C_TEXT, middle_right, degreesText(day.step[i].temp), x + 134, y + 23);
  }
  if (!day.count) text(FONT_TEXT, C_MUTED, middle_center, "No schedule for this day", 240, 340);
  char name[24];
  strftime(name, sizeof name, climateDay ? "%A" : "Today, %A", &t);
  text(FONT_TEXT, C_TEXT, middle_center, name, 240, 436);
  if (climateDay) button(16, 410, 84, 52, "<");
  if (climateDay < 6) button(380, 410, 84, 52, ">");
}
static void drawClimateNow() { drawClimatePage(time(nullptr)); }

static void tapClimatePage(int x, int y, time_t now) {
  if (backTapped(x, y)) { openView(View::Home); return; }
  if (y >= 396) {
    if (x < 120 && climateDay) climateDay--;
    else if (x >= 360 && climateDay < 6) climateDay++;
    return;
  }
  xSemaphoreTake(homeLock, portMAX_DELAY);
  Climate c = home.climate;
  xSemaphoreGive(homeLock);
  if (!cannotSet(c, now).isEmpty()) return;
  if (y >= 104 && y < 192 && (x < 130 || x >= 350)) {
    const int from = tempDraft ? tempDraft : tempWanted > 0 ? (int)tempWanted : lroundf(c.target * 100) / TEMP_STEP * TEMP_STEP;
    tempDraft = constrain(from + (x < 130 ? -TEMP_STEP : TEMP_STEP), TEMP_MIN, TEMP_MAX);
    tempDraftAt = millis();
    tempNoteClear();
  } else if (c.hold && !c.manual && !tempWanted && !tempDraft && in(x, y, 130, 226, 220, 58)) {
    tempWanted = TEMP_BACK;
    tempNoteClear();
  }
}
static void tapClimate(int x, int y) { tapClimatePage(x, y, time(nullptr)); }
