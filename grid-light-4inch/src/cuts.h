// The page behind the bottom tile: every power cut known for the next 7 days.
#pragma once

static const int CUTS_Y = 76, CUTS_STEP = 57;
static const int CUTS_X = 162, CUTS_W = 296;  // times and the bar from midnight to midnight

static String cutTime(int minutes, bool full) {
  char s[8];
  snprintf(s, sizeof s, full || minutes % 60 ? "%02d:%02d" : "%02d", minutes / 60, minutes % 60);
  return s;
}

// "13:00 - 20:00", or shorter when the day has more cuts than fit: "00-02, 04-11".
static String cutsText(const DayCuts &c) {
  String s;
  for (bool full : {true, false}) {
    s = "";
    for (int i = 0; i < c.count; i++)
      s += (i ? ", " : "") + cutTime(c.cut[i].from, full) + (full ? " - " : "-") + cutTime(c.cut[i].to, full);
    canvas.loadFont(FONT_TEXT);
    if (canvas.textWidth(s) <= CUTS_W) return s;
  }
  return fitText(s, CUTS_W);  // the bar still shows them all
}

// What a day's line says: its name, where the times come from, and the times.
struct DayLine { String name, source, times; DayKind kind; DayCuts cuts; };
static DayLine dayLine(const Schedule &s, time_t now, int day) {
  DayLine l;
  l.kind = cutsOfDay(s, now, day, l.cuts);
  time_t midnight = localTime(now, day);
  struct tm t;
  localtime_r(&midnight, &t);
  char name[12];
  strftime(name, sizeof name, "%A", &t);
  l.name = day == 0 ? "Today" : day == 1 ? "Tomorrow" : name;
  l.source = l.kind == DayKind::Plan ? "Yasno plan" : l.kind == DayKind::Usual ? "usual" : "";
  l.times = l.kind == DayKind::Emergency ? "Emergency cuts, no times"
          : l.kind == DayKind::Unknown ? "Not known yet"
          : l.cuts.count ? cutsText(l.cuts) : "No cuts";
  return l;
}

static void drawCuts() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  Schedule s = home.schedule;
  String error = home.scheduleError;
  homeChanged = false;  // the main screen is drawn anew anyway when it opens
  xSemaphoreGive(homeLock);
  time_t now = time(nullptr);
  titleBar("Power cuts");
  if (s.byHand && s.group.length()) button(330, 12, 134, 46, "Group " + s.group);
  if (!scheduleFresh(s, now > 1700000000)) {
    text(FONT_TITLE, C_MUTED, middle_left, "No data", 24, 110);
    wrappedText(C_MUTED, error.length() ? error : String("asking Yasno..."), 24, 150, 432);
    return;
  }
  for (int day = 0; day < 7; day++) {
    DayLine l = dayLine(s, now, day);
    const int y = CUTS_Y + day * CUTS_STEP, bar = y + 33, h = 12;
    text(FONT_TEXT, C_TEXT, middle_left, l.name, 24, y + 14);
    text(FONT_TEXT, C_MUTED, middle_left, l.source, 24, y + 38);
    text(FONT_TEXT, l.cuts.count ? C_TEXT : C_MUTED, middle_left, l.times, CUTS_X, y + 14);
    if (l.kind != DayKind::Plan && l.kind != DayKind::Usual) continue;
    canvas.fillRect(CUTS_X, bar, CUTS_W, h, C_GREEN);
    for (int i = 0; i < l.cuts.count; i++) {
      int from = CUTS_X + l.cuts.cut[i].from * CUTS_W / 1440, to = CUTS_X + l.cuts.cut[i].to * CUTS_W / 1440;
      canvas.fillRect(from, bar, to - from, h, C_RED);
    }
    if (day == 0) {  // now
      struct tm t;
      localtime_r(&now, &t);
      canvas.fillRect(CUTS_X + (t.tm_hour * 60 + t.tm_min) * CUTS_W / 1440 - 1, bar - 4, 3, h + 8, C_WHITE);
    }
  }
}

static bool groupByHand() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  bool b = home.schedule.valid && home.schedule.byHand;
  xSemaphoreGive(homeLock);
  return b;
}
// The tile opens the schedule, or the choice of the group while there is none.
static void openCuts() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  bool none = home.schedule.valid && home.schedule.group.isEmpty() && home.schedule.groups.length();
  xSemaphoreGive(homeLock);
  openView(none ? View::Groups : View::Cuts);
}

static void tapCuts(int x, int y) {
  if (backTapped(x, y)) openView(View::Home);
  else if (x >= 320 && y < 68 && groupByHand()) openView(View::Groups);
}

// ---------- Choosing the group, when Yasno does not know the address ----------
static const int GROUPS_Y = 112, GROUP_STEP = 60, GROUP_COLS = 6;

// Number `i` of the list, in its order; empty after the last.
static String groupNumber(int i) {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  String list = home.schedule.groups;
  xSemaphoreGive(homeLock);
  for (int from = 0, to; (to = list.indexOf(',', from)) >= 0; from = to + 1)
    if (!i--) return list.substring(from, to);
  return "";
}

static void drawGroups() {
  titleBar("Your power group");
  text(FONT_TEXT, C_MUTED, middle_left, "It is on your bill, or on yasno.ua by address", 24, 86);
  String now;
  xSemaphoreTake(homeLock, portMAX_DELAY);
  now = home.schedule.group;
  xSemaphoreGive(homeLock);
  for (int i = 0; i < 6 * GROUP_COLS; i++) {
    String g = groupNumber(i);
    if (g.isEmpty()) break;
    button(16 + i % GROUP_COLS * 75, GROUPS_Y + i / GROUP_COLS * GROUP_STEP, 70, GROUP_STEP - 6, g, g == now ? C_GREEN : C_KEY);
  }
}

static void tapGroups(int x, int y) {
  if (backTapped(x, y)) { openView(View::Home); return; }
  if (y < GROUPS_Y || x < 16 || x >= 16 + GROUP_COLS * 75) return;
  String g = groupNumber((y - GROUPS_Y) / GROUP_STEP * GROUP_COLS + (x - 16) / 75);
  if (g.isEmpty()) return;
  saveGroup(g);
  groupChosen = true;
  xSemaphoreTake(homeLock, portMAX_DELAY);
  home.schedule = Schedule();  // the old group's
  home.scheduleError = "";
  xSemaphoreGive(homeLock);
  openView(View::Home);
}

// Runs from loop(): new data, and the mark for the time now.
static void updateCuts() {
  static time_t shown = 0;
  time_t minute = time(nullptr) / 60;
  if (homeChanged || minute != shown) uiDirty = true;
  shown = minute;
}
