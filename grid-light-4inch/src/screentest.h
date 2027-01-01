// Only in the "screentest" build, for checking the app from a PC (230400 baud):
//   tap X Y     same as touching the screen there
//   dump NAME   send the current screen
//   samples     draw and send the main screen with made-up values
#pragma once
#include <sys/time.h>

static void dumpCanvas(const char *name) {
  Serial.printf("\nSCREEN %s\n", name);
  for (int y = 0; y < 480; y++) {   // each row as count:colour pairs
    uint16_t color = canvas.readPixel(0, y);
    int run = 0;
    for (int x = 0; x < 480; x++) {
      uint16_t c = canvas.readPixel(x, y);
      if (c != color) { Serial.printf("%d:%x ", run, color); color = c; run = 0; }
      run++;
    }
    Serial.printf("%d:%x\n", run, color);
  }
  Serial.println("END");
}

// Deye reply in the shape Deye Cloud uses; a null value is left out.
static Reading fakeDeye(const char *volts, const char *hz, const char *soc, long ageSeconds,
                        const char *homeWatts, const char *batteryWatts = nullptr, long sinceSeconds = 0) {
  JsonDocument doc;
  doc["collectionTime"] = (long)time(nullptr) - ageSeconds;
  const char *a[][2] = {{"gridVoltageL1l2", volts}, {"gridFrequency", hz}, {"soc", soc},
                        {"totalConsumptionPower", homeWatts}, {"batteryPower", batteryWatts}};
  for (auto &kv : a) {
    if (!kv[1]) continue;
    JsonObject o = doc["dataList"].add<JsonObject>();
    o["key"] = kv[0];
    o["value"] = kv[1];
  }
  Reading r;
  parseReading(doc.as<JsonObject>(), r);
  r.homeAverage = homeAverage(Reading(), r);
  if (sinceSeconds) r.gridSince = time(nullptr) - sinceSeconds;
  return r;
}

static void check(const char *what, const String &got, const char *want) {
  Serial.printf("CHECK %s %s: got \"%s\", want \"%s\"\n", got == want ? "ok" : "FAILED", what, got.c_str(), want);
}
static void checkTimeLeft() {
  check("64% at 200 W in all", timeLeftText(84, 130), "~16 h left");
  check("25% at 250 W in all", timeLeftText(45, 180), "~5 h left");
  check("idle home", timeLeftText(100, 0), "~57 h left");
  check("half an hour", timeLeftText(23, 230), "~30 min left");
  check("longest text", timeLeftText(26, 140), "~90 min left");
  check("very short", timeLeftText(21, 3000), "~10 min left");
  check("at the reserve", timeLeftText(20, 100), "Battery low");
  check("no charge value", timeLeftText(-1, 100), "");
  check("empty use value", timeLeftText(84, fakeDeye("0", "0", "84", 60, "").homeAverage), "");
  check("missing use value", timeLeftText(84, fakeDeye("0", "0", "84", 60, nullptr).homeAverage), "");
  // A 2 kW kettle for one 5-minute reading must not halve a 100 W average's estimate.
  Reading before = fakeDeye("0", "0", "84", 300, "100"), kettle = fakeDeye("0", "0", "84", 0, "2000");
  check("average after a kettle", String(homeAverage(before, kettle), 0), "252");
  check("same reading again", String(homeAverage(kettle, kettle), 0), "2000");
  Reading blank = fakeDeye("0", "0", "84", 0, "");
  check("average kept without a value", String(homeAverage(before, blank), 0), "100");
  canvas.loadFont(FONT_TEXT);
  check("text fits the tile", canvas.textWidth(timeLeftText(26, 140)) <= TILE_W - 2 * PAD ? "yes" : "no", "yes");
}

// Thermostat reply in the shape the Salus cloud uses, with made-up values.
static Climate fakeClimate(const char *ns, const char *room, const char *target,
                           const char *heating, const char *off, const char *online) {
  String xml = "<?xml version=\"1.0\"?><ns1:reply xmlns:ns1=\"http://arrayent.com/zamapi/\">";
  const char *a[][2] = {{"desc", "Home name A84"}, {"A84", room}, {"A85", target},
                        {"A87", heating}, {"A88", ""}, {"A89", off}, {"online", online}};
  for (auto &kv : a)
    xml += String("<") + ns + "attrList><id>1</id><name>" + kv[0] + "</name>" +
           (*kv[1] ? String("<value>") + kv[1] + "</value>" : String("<value/>")) +
           "</" + ns + "attrList>";
  Climate c;
  bool ok = parseClimate(xml + "</ns1:reply>", c);
  Serial.printf("PARSE %d room %.2f target %.2f heat %d off %d online %d\n", ok, c.room, c.target, c.heating, c.off, c.online);
  c.fetchedAt = millis();
  return c;
}

// Yasno's replies in their real shape, for a day given as "2026-12-24".
static PlannedDay fakeDay(const char *date, const char *status, const char *slots) {
  JsonDocument doc;
  deserializeJson(doc, String("{\"today\":{\"slots\":") + slots + ",\"date\":\"" + date + "T00:00:00+02:00\",\"status\":\"" + status + "\"}}");
  Schedule s;
  parsePlanned(doc.as<JsonObjectConst>(), s);
  return s.planned[0];
}
static const char *CUT_13_20 = "[{\"start\":0,\"end\":780,\"type\":\"NotPlanned\"},{\"start\":780,\"end\":960,\"type\":\"Definite\"},"
                               "{\"start\":960,\"end\":1200,\"type\":\"Definite\"},{\"start\":1200,\"end\":1440,\"type\":\"NotPlanned\"}]";
static const char *CUT_0_5 = "[{\"start\":0,\"end\":300,\"type\":\"Definite\"},{\"start\":300,\"end\":1440,\"type\":\"NotPlanned\"}]";
static const char *CUT_19_24 = "[{\"start\":1140,\"end\":1440,\"type\":\"Definite\"}]";
static const char *CLEAR = "[{\"start\":0,\"end\":1440,\"type\":\"NotPlanned\"}]";

// The usual week as Yasno gave it for this group in December 2026.
static Schedule usualWeek() {
  Schedule s;
  s.valid = true;
  s.fetchedAt = millis();
  s.week[3].add(0, 120); s.week[3].add(240, 660); s.week[3].add(780, 1200); s.week[3].add(1320, 1440);
  s.week[4].add(0, 300); s.week[4].add(420, 840); s.week[4].add(960, 1380);
  return s;
}
static time_t clockTime(int day, int hour, int minute = 0) {
  struct tm t = {};
  t.tm_year = 126; t.tm_mon = 11; t.tm_mday = day; t.tm_hour = hour; t.tm_min = minute; t.tm_isdst = -1;
  return mktime(&t);
}

static void checkSchedule() {
  int widest = 0;
  auto say = [&](const char *what, const Schedule &s, time_t now, Grid g, const char *want) {
    Outlook o = outlook(s, now, g);
    check(what, o.label + " | " + o.value + " | " + o.source, want);
    canvas.loadFont(cutsFont(o.value));
    widest = max(widest, (int)canvas.textWidth(o.value));
    canvas.loadFont(FONT_TEXT);
    widest = max<int>(widest, canvas.textWidth(o.label) + 20);  // room for the arrow
    widest = max<int>(widest, canvas.textWidth(o.source));
  };
  Schedule plan = usualWeek(), none, week = usualWeek();  // 21 Dec 2026 is a Monday
  plan.planned[0] = fakeDay("2026-12-22", "ScheduleApplies", CUT_13_20);
  plan.planned[1] = fakeDay("2026-12-23", "ScheduleApplies", CUT_0_5);
  say("cut under way", plan, clockTime(22, 15), Grid::Off, "Light expected | At 20:00 | Yasno plan");
  say("cut began early", plan, clockTime(22, 12, 20), Grid::Off, "Light expected | At 20:00 | Yasno plan");
  say("light is late", plan, clockTime(22, 20, 40), Grid::Off, "Light is late | Due at 20:00 | Yasno plan");
  say("cut out of plan", plan, clockTime(22, 8), Grid::Off, "Light expected | Time not known | cut not in schedule");
  say("next cut", plan, clockTime(22, 8), Grid::On, "Next power cut | 13:00 - 20:00 | Yasno plan");
  say("light in spite of the plan", plan, clockTime(22, 15), Grid::On, "Power cut planned | Now, until 20:00 | Yasno plan");
  say("inverter silent", plan, clockTime(22, 15), Grid::Unknown, "Power cut planned | Now, until 20:00 | Yasno plan");
  say("tomorrow", plan, clockTime(22, 21), Grid::On, "Power cut tomorrow | 00:00 - 05:00 | Yasno plan");
  say("after midnight, old reply", plan, clockTime(23, 0, 5), Grid::Off, "Light expected | At 05:00 | Yasno plan");
  plan.planned[1] = fakeDay("2026-12-23", "WaitingForSchedule", "[]");
  plan.week[3] = DayCuts();
  say("last cut of today is over", plan, clockTime(22, 21), Grid::On, "Power cuts | No more today | Yasno plan");
  plan.planned[1] = fakeDay("2026-12-23", "ScheduleApplies", CUT_0_5);
  plan.planned[0] = fakeDay("2026-12-22", "ScheduleApplies", CUT_19_24);
  say("over midnight", plan, clockTime(22, 21), Grid::Off, "Light expected | At 05:00 | Yasno plan");
  plan.planned[1] = fakeDay("2026-12-23", "WaitingForSchedule", "[]");
  say("tomorrow not published", plan, clockTime(22, 21), Grid::Off, "Light expected | After 00:00 | Yasno plan");
  say("usual week", week, clockTime(24, 15), Grid::Off, "Light expected | At ~20:00 | usual schedule");
  say("usual, over midnight", week, clockTime(24, 23), Grid::Off, "Light expected | At ~05:00 | usual schedule");
  say("usual, next", week, clockTime(24, 12), Grid::On, "Next power cut | ~13:00 - 20:00 | usual schedule");
  say("empty day of the usual week, no light", week, clockTime(27, 1), Grid::Off, "Light expected | Time not known | no schedule yet");
  say("empty day of the usual week, light", week, clockTime(27, 1), Grid::On, "Power cuts | No schedule | Yasno has not published it");
  say("nothing at all", none, clockTime(27, 1), Grid::On, "Power cuts | No schedule | Yasno has not published it");
  none.planned[0] = fakeDay("2026-12-27", "WaitingForSchedule", CLEAR);
  say("clear but not confirmed", none, clockTime(27, 1), Grid::On, "Power cuts | No schedule | Yasno has not published it");
  none.planned[0] = fakeDay("2026-12-27", "ScheduleApplies", CLEAR);
  say("clear and confirmed", none, clockTime(27, 1), Grid::On, "Power cuts | None today | Yasno plan");
  none.planned[0] = fakeDay("2026-12-27", "EmergencyShutdowns", "[]");
  say("emergency, no light", none, clockTime(27, 1), Grid::Off, "Light expected | Time not known | no schedule");
  say("emergency, light", none, clockTime(27, 1), Grid::On, "Power cuts | Emergency cuts | no schedule");
  Serial.printf("widest text %d of %d px\n", widest, CUTS_TILE_W - 2 * PAD);
  check("texts fit the cuts tile", widest <= CUTS_TILE_W - 2 * PAD ? "yes" : "no", "yes");
}

// One day of Deye's history: a letter per 5 minutes, "o" on, "-" off, "?" no voltage.
static String historyCheck(const char *day, bool gridOn, int until = 1000) {
  JsonDocument doc;
  for (int i = 0; day[i]; i++) {
    JsonObject row = doc["dataList"].add<JsonObject>();
    row["time"] = String(1000000 + i * 300);
    JsonObject v = row["itemList"].add<JsonObject>(), w = row["itemList"].add<JsonObject>();
    v["key"] = "gridVoltageL1l2";
    v["value"] = day[i] == 'o' ? "241.10" : day[i] == '-' ? "19.10" : "";
    w["key"] = "totalConsumptionPower";
    w["value"] = "100";
  }
  time_t since = 1;
  Reading average;
  bool changed = scanHistory(doc["dataList"], gridOn, 1000000 + until * 300, since, average);
  return String(changed ? "changed" : "same") + " " + (since == 1 ? -1 : (int)(since - 1000000) / 300) + " " + String(average.homeAverage, 0);
}

static void checkSinceAndSpeed() {
  time_t now = time(nullptr);  // Saturday, 26 December, 22:09
  Reading r;
  auto since = [&](time_t t) { r.gridSince = t; return sinceText(r, now); };
  check("since, unknown", since(0), "");
  check("since, today", since(now - 3600), "since 21:09");
  check("since, midnight", since(clockTime(26, 0, 0)), "since 00:00");
  check("since, yesterday", since(clockTime(25, 23, 59)), "since Fri 23:59");
  check("since, 6 days", since(clockTime(20, 9)), "since Sun 09:00");
  check("since, a week", since(clockTime(19, 9)), "since 19 Dec");
  r.gridSinceLong = true;
  check("since, longer", since(0), "for over a week");
  check("speed on battery", speedText(fakeDeye("0", "0", "80", 60, "130", "125"), false), "-4% per hour");
  check("speed, high use", speedText(fakeDeye("0", "0", "80", 60, "3000", "3100"), false), "-61% per hour");
  check("speed, use unknown", speedText(fakeDeye("0", "0", "80", 60, "", "125"), false), "");
  check("charging", speedText(fakeDeye("240", "50", "80", 60, "130", "-2130"), true), "+37% per hour");
  check("full", speedText(fakeDeye("240", "50", "100", 60, "130", "-113"), true), "");
  check("battery rests", speedText(fakeDeye("240", "50", "98", 60, "130", "-9"), true), "");
  check("battery value missing", speedText(fakeDeye("240", "50", "80", 60, "130"), true), "");
  check("history, went off", historyCheck("oooo---", false), "changed 4 100");
  check("history, short return", historyCheck("--o---", false), "changed 3 100");
  check("history, all day off", historyCheck("-----", false), "same 0 100");
  check("history, newest reading is the change", historyCheck("ooooo", false), "changed -1 100");
  check("history, value missing", historyCheck("oo-?--", false), "changed 2 100");
  check("history, later rows ignored", historyCheck("oo--oo", false, 3), "changed 2 100");
  check("history, empty", historyCheck("", true), "same -1 nan");
  canvas.loadFont(FONT_TEXT);
  int widest = max(canvas.textWidth("since Wed 20:00"), canvas.textWidth("+88% per hour"));
  widest = max<int>(widest, canvas.textWidth("Deye 19 min ago"));
  check("new texts fit the tile", widest <= TILE_W - 2 * PAD ? "yes" : "no", "yes");
}

static void checkCutsPage() {
  Schedule s = usualWeek();
  s.planned[0] = fakeDay("2026-12-22", "ScheduleApplies", CUT_13_20);
  s.planned[1] = fakeDay("2026-12-23", "ScheduleApplies", CLEAR);
  const char *want[] = {"Today | Yasno plan | 13:00 - 20:00", "Tomorrow | Yasno plan | No cuts",
                        "Thursday | usual | 00-02, 04-11, 13-20, 22-24", "Friday | usual | 00-05, 07-14, 16-23",
                        "Saturday |  | Not known yet", "Sunday |  | Not known yet", "Monday |  | Not known yet"};
  bool fits = true;
  for (int i = 0; i < 7; i++) {
    DayLine l = dayLine(s, clockTime(22, 15), i);
    check("day of the page", l.name + " | " + l.source + " | " + l.times, want[i]);
    canvas.loadFont(FONT_TEXT);
    fits = fits && canvas.textWidth(l.times) <= CUTS_W && 24 + canvas.textWidth(l.name) < CUTS_X;
  }
  canvas.loadFont(FONT_TEXT);
  check("page texts fit", fits && 24 + canvas.textWidth("Wednesday") < CUTS_X && canvas.textWidth("Emergency cuts, no times") <= CUTS_W ? "yes" : "no", "yes");
  check("after midnight, old reply", dayLine(s, clockTime(23, 0, 5), 0).times, "No cuts");
  s.planned[0] = fakeDay("2026-12-22", "EmergencyShutdowns", CUT_13_20);
  check("emergency", dayLine(s, clockTime(22, 15), 0).times, "Emergency cuts, no times");
  DayCuts c;
  c.add(0, 90); c.add(210, 420);
  check("two cuts", cutsText(c), "00:00 - 01:30, 03:30 - 07:00");
  c.add(570, 690); c.add(810, 930);
  check("half hours", cutsText(c).substring(0, 15), "00-01:30, 03:30");
  // Taps: the tile opens the page, the arrow leads back; elsewhere nothing happens.
  openView(View::Home);
  handleTap(240, 410); bool opened = view == View::Cuts;
  handleTap(240, 300); bool stayed = view == View::Cuts;
  handleTap(34, 36);   bool closed = view == View::Home;
  handleTap(360, 230);
  check("page opens and closes", String(opened) + stayed + closed + (view == View::Home), "1111");
}

static void checkSavedWifi() {
  WifiLogin list[3];
  auto put = [&](const char *ssid, const char *password) {
    putFirst(list, 3, {ssid, password});
    String s;
    for (auto &l : list) s += l.ssid + ":" + l.password + " ";
    return s;
  };
  check("networks, first", put("a", "1"), "a:1 : : ");
  check("networks, second", put("b", "2"), "b:2 a:1 : ");
  check("networks, back to the first", put("a", "1"), "a:1 b:2 : ");
  check("networks, new password", put("b", "3"), "b:3 a:1 : ");
  check("networks, full", put("c", "4"), "c:4 b:3 a:1 ");
  check("networks, oldest drops out", put("d", "5"), "d:5 c:4 b:3 ");
}

static void sampleScreens() {
  wifiBusy = true;  // keep live data out
  timeval tv = {1798315758, 0};
  settimeofday(&tv, nullptr);
  checkTimeLeft();
  checkSchedule();
  checkSinceAndSpeed();
  checkSavedWifi();
  checkCutsPage();
  const char *names[] = {"on_heating", "off_idle", "battery_low", "stale", "errors"};
  for (int i = 0; i < 5; i++) {
    home = HomeState();
    if (i == 0) { home.deye = fakeDeye("232.80", "50.00", "84", 60, "106", "-2130", 4000); home.climate = fakeClimate("", "2150", "2200", "1", "0", "1"); }
    if (i == 1) { home.deye = fakeDeye("0.00", "0.00", "26", 1100, "140", "150", 90000); home.climate = fakeClimate("ns1:", "2230", "2100", "0", "0", "1"); }
    if (i == 2) { home.deye = fakeDeye("0.00", "0.00", "20", 60, "180", "200", 30000); home.climate = fakeClimate("", "-1050", "500", "0", "1", "1"); }
    if (i == 3) { home.deye = fakeDeye("0.00", "0.00", "50", 7200, "150"); home.climate = fakeClimate("", "5000", "2100", "0", "0", "0"); }
    if (i == 4) { home.deyeError = "No internet on home-network_plus"; home.climateError = "Salus login failed"; }
    // The made-up date is a Saturday, 26 December, 22:09.
    home.schedule = usualWeek();
    if (i == 0) home.schedule.planned[1] = fakeDay("2026-12-27", "ScheduleApplies", CUT_13_20);
    if (i == 1) { home.schedule.planned[0] = fakeDay("2026-12-26", "ScheduleApplies", CUT_19_24);
                  home.schedule.planned[1] = fakeDay("2026-12-27", "ScheduleApplies", CUT_0_5); }
    if (i == 3) home.schedule.planned[0] = fakeDay("2026-12-26", "EmergencyShutdowns", "[]");
    if (i == 4) { home.schedule = Schedule(); home.scheduleError = "Yasno unreachable"; }
    renderHome();
    dumpCanvas(names[i]);
    if (i == 1 || i == 4) {  // the page behind the bottom tile
      drawCuts();
      canvas.pushSprite(0, 0);
      dumpCanvas(i == 1 ? "cuts" : "cuts_no_data");
    }
  }
  Serial.printf("loop stack never used: %u bytes\n", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  wifiBusy = false;
  refreshNow = true;
}

static void checkLine(const char *what, std::initializer_list<uint8_t> row, int dir, const char *want) {
  uint8_t from[16] = {}, out[16], to[16];
  uint32_t points;
  std::copy(row.begin(), row.end(), from);
  bool moved = slide(from, dir, out, to, points);
  check(what, String(out[0]) + out[1] + out[2] + out[3] + " " + points + (moved ? " moved" : " still"), want);
}

// Rules, whole random games, and the game's screens. Leaves a new game behind.
static void gameTest() {
  checkLine("2 2 2 2 joins in pairs", {1, 1, 1, 1}, TO_LEFT, "2200 8 moved");
  checkLine("2 2 4 joins once", {1, 1, 2, 0}, TO_LEFT, "2200 4 moved");
  checkLine("2 2 2 to the right", {1, 1, 1, 0}, TO_RIGHT, "0012 4 moved");
  checkLine("gap between equals", {3, 0, 0, 3}, TO_LEFT, "4000 16 moved");
  checkLine("nothing to do", {1, 2, 1, 2}, TO_LEFT, "1212 0 still");
  checkLine("already there", {1, 0, 0, 0}, TO_UP, "1000 0 still");
  uint32_t oldBest = best;
  int bad = 0, moves = 0;
  for (int g = 0; g < 200; g++) {
    newGame();
    while (notice != Notice::Over && moves < 200000) {
      uint32_t before = 0, after = 0;
      for (uint8_t c : cells) before += c ? 1UL << c : 0;
      notice = Notice::None;
      play(random(4));
      if (!sliding) continue;
      moves++;
      for (uint8_t c : cells) after += c ? 1UL << c : 0;
      if (after != before + 2 && after != before + 4) bad++;
    }
    for (uint8_t c : cells) if (!c) bad++;  // a lost board is full
  }
  Serial.printf("200 games, %d moves\n", moves);
  check("random games keep the rules", String(bad), "0");
  const char *names[] = {"game_all_tiles", "game_won", "game_over"};
  for (int i = 0; i < 3; i++) {
    newGame();
    for (int k = 0; k < 16; k++) cells[k] = k + 1;
    score = 123456;
    best = 234567;
    if (i) notice = i == 1 ? Notice::Won : Notice::Over;
    drawGame();
    dumpCanvas(names[i]);
  }
  newGame();
  memset(cells, 0, 16);
  for (int i = 0; i < 16; i++) if (i % 4 != 1) cells[i] = 5;  // the most that can move
  memcpy(cellsBefore, cells, 16);
  uint8_t out[16];
  uint32_t points;
  slide(cellsBefore, TO_LEFT, out, movedTo, points);
  uint32_t t0 = millis();
  drawGame();
  uint32_t t1 = millis();
  canvas.pushSprite(0, 0);
  uint32_t t2 = millis();
  sliding = slidingRows = true;
  movedAt = millis() - 25;
  drawSlide();
  Serial.printf("whole screen: draw %lu ms, show %lu ms; slide step, all rows: %lu ms\n",
                (unsigned long)(t1 - t0), (unsigned long)(t2 - t1), (unsigned long)(millis() - t2));
  dumpCanvas("game_sliding");
  newGame();
  best = oldBest;
  uiDirty = true;
}

// Runs the Animals game for a while, as loop() does.
static void runPairs(uint32_t ms) {
  for (uint32_t t = millis(); millis() - t < ms; delay(5)) {
    updatePairs();
    if (uiDirty) renderSettings();
  }
}
static void tapCard(int i) {
  int x, y;
  cardPlace(i, x, y);
  touchDown(x + cardSize() / 2, y + cardSize() / 2);
}
static int cardWith(int animal, int skip) {
  for (int i = 0; i < cardCount(); i++) if (i != skip && cards[i].animal == animal) return i;
  return -1;
}

// Plays Animals by tapping, checks the rules and saves its screens.
static void animalsTest() {
  int bad = 0, total = 0;
  openPairs();
  for (int g = 0; g < 300; g++) {
    pairsLevel = g % 3;
    dealCards();
    int seen[ANIMALS] = {};
    for (int i = 0; i < cardCount(); i++) seen[cards[i].animal]++;
    int kinds = 0;
    for (int n : seen) { if (n == 2) kinds++; else if (n) bad++; }
    if (kinds * 2 != cardCount()) bad++;
    while (pairsFound * 2 < cardCount()) {
      pickCard(random(cardCount()));
      if (secondCard >= 0 && random(2)) settlePair();
      int up = 0;
      for (int i = 0; i < cardCount(); i++) up += cards[i].faceUp && !cards[i].found;
      if (up > 2) bad++;
      if (secondCard >= 0 && pairsFound * 2 == cardCount() - 2) settlePair();
    }
    total += tries;
  }
  Serial.printf("300 games, %d tries\n", total);
  check("random games keep the rules", String(bad), "0");
  check("stars", String(starsFor(0, 10)) + starsFor(0, 11) + starsFor(0, 15) + starsFor(0, 16), "3221");

  pairsLevel = 0;
  dealCards();
  runPairs(50);
  dumpCanvas("animals_start");
  int a = 0, twin = cardWith(cards[0].animal, 0), other = twin == 1 ? 2 : 1;
  tapCard(a); runPairs(300);
  tapCard(a); runPairs(100);
  check("same card twice does not count", String(tries), "0");
  tapCard(other); runPairs(500);
  check("two different stay open to look at", String(cards[a].faceUp) + cards[other].faceUp, "11");
  dumpCanvas("animals_open");
  runPairs(1000);
  check("then turn back", String(cards[a].faceUp) + cards[other].faceUp + " " + tries, "00 1");
  tapCard(a); runPairs(200);
  tapCard(other); runPairs(200);
  tapCard(twin); runPairs(200);
  check("a third card turns the two back", String(cards[a].faceUp) + cards[other].faceUp + cards[twin].faceUp, "001");
  tapCard(a); runPairs(400);
  check("a pair stays open", String(cards[a].found) + cards[twin].found + " " + tries, "11 3");
  dumpCanvas("animals_pair");
  for (int i = 0; i < cardCount(); i++) {
    if (cards[i].found) continue;
    tapCard(i); runPairs(200);
    tapCard(cardWith(cards[i].animal, i)); runPairs(200);
  }
  runPairs(1500);
  check("won, best kept", String(pairsWon) + " " + tries + " " + bestTries[0], "1 8 8");
  dumpCanvas("animals_won");
  touchDown(240, 350);
  runPairs(100);
  check("next level", String(pairsLevel) + " " + pairsFound, "1 0");
  dumpCanvas("animals_level2");
  touchDown(420, 36);  // level button
  for (int i = 0; i < cardCount(); i++) { cards[i].animal = i % 10; cards[i].faceUp = true; }
  uint32_t t0 = millis();
  runPairs(1);
  Serial.printf("level 3, all open: %lu ms\n", (unsigned long)(millis() - t0));
  dumpCanvas("animals_all");
  dealCards();
  runPairs(100);
  t0 = millis();
  tapCard(7);
  int steps = 0;
  while (uiDirty) { renderSettings(); steps++; }
  Serial.printf("turning a card: %d steps in %lu ms\n", steps, (unsigned long)(millis() - t0));
  pairsLevel = 0;
  dealCards();
}

static int tileWith(const String &word) {
  for (int i = 0; i < task.tileCount; i++) if (task.tiles[i] == word && !(task.used >> i & 1)) return i;
  return -1;
}
static void tapTile(int i) {
  TilePlace at[MOST_TILES];
  placeTiles(at);
  touchDown(at[i].x + at[i].w / 2, at[i].y + 25);
}
static void showBrown(const char *name) { drawBrownCard(); canvas.pushSprite(0, 0); dumpCanvas(name); }

static void brownCardTest() {
  auto say = [](Form f, int who, int thing) { return makeSentence(f, who, thing).text(); };
  check("I +", say(PLUS, 0, 0), "I have a ball.");
  check("honey +", say(PLUS, 0, 6), "I have some honey.");
  check("friends +", say(PLUS, 4, 10), "He has some friends.");
  check("friend -", say(MINUS, 4, 1), "He does not have a friend.");
  check("honey -", say(MINUS, 4, 6), "He does not have any honey.");
  check("friends -", say(MINUS, 3, 10), "They do not have any friends.");
  check("ball ?", say(ASK, 1, 0), "Do you have a ball?");
  check("honey ?", say(ASK, 5, 6), "Does she have any honey?");
  int bad = 0, wide = 0, rows = 0;
  // Every sentence, both kinds of task: one right way only, and all of it fits.
  for (int f = 0; f < 3; f++) for (int who = 0; who < WHO_COUNT; who++) for (int thing = 0; thing < THING_COUNT; thing++) {
    Sentence s = makeSentence((Form)f, who, thing);
    wide = max(wide, wordWidth(s.text()));
    for (int k = 0; k < 6; k++) {
      task = makeTask(s, k % 2);
      TilePlace at[MOST_TILES];
      rows = max(rows, placeTiles(at));
      for (int i = 0; i < task.tileCount; i++) {
        if (at[i].x < 4 || at[i].x + at[i].w > 476) bad++;
        for (int j = 0; j < i; j++) if (task.tiles[i] == task.tiles[j]) bad++;
        if (f == ASK && task.tiles[i].endsWith("some")) bad++;
      }
      if (k % 2) { for (const String &w : s.words) if (tileWith(w) < 0) bad++; }
      else if (tileWith(s.words[task.gap]) < 0 || task.tileCount < 2) bad++;
      for (int i = 0; i < 3; i++) if (canvas.loadFont(FONT_TEXT), canvas.textWidth(hintFor(s, i)) > 440) bad++;
    }
  }
  check("tasks have one right way", String(bad), "0");
  check("tiles fit", rows <= 3 ? "yes" : "no", "yes");
  Serial.printf("widest sentence %d px\n", wide);
  check("sentences fit", wide <= 440 ? "yes" : "no", "yes");
  wide = 0;
  for (auto &step : EXAMPLES) for (const Example &e : step) wide = max(wide, wordWidth(makeSentence(e.form, e.who, e.thing).text()));
  check("examples fit the card", CARD_TEXT_X + wide <= 466 ? "yes" : String(wide), "yes");

  uint8_t oldStars[4];
  memcpy(oldStars, brownStars, 4);
  openBrownCard();
  memset(brownStars, 0, 4);
  const char *cards[] = {"brown_plus", "brown_minus", "brown_ask", "brown_mix"};
  for (int i = 0; i < 4; i++) { touchDown(16 + i * TAB_STEP + 50, 100); showBrown(cards[i]); }
  touchDown(70, 100);
  touchDown(240, 440);
  check("play starts", String(brownPlaying) + brownStep + taskNumber, "100");
  // Whole rounds, one step after another; one wrong tap in the first task.
  int wrongForms = 0, rounds = 0;
  for (int step = 0; step < 4; step++) {
    brownStep = step;
    startTasks();
    while (!brownDone && rounds < 1000) {
      rounds++;
      if (step < 3 && task.s.form != step) wrongForms++;
      if ((taskNumber < 4) != (task.gap >= 0)) wrongForms++;
      if (step == 1 && taskNumber == 0) showBrown("brown_gap");
      if (step == 1 && taskNumber == 0) {
        int wrong = tileWith(task.s.words[task.gap]) ? 0 : 1;
        tapTile(wrong);
        check("a wrong tap gives a hint", String(taskSolved) + (wrongTile == wrong) + (brownHint.length() > 0), "011");
        showBrown("brown_wrong");
      }
      if (task.gap >= 0) tapTile(tileWith(task.s.words[task.gap]));
      else for (int i = 0; i < 4; i++) {
        if (step == 1 && taskNumber == 4 && i == 2) showBrown("brown_build");
        tapTile(tileWith(task.s.words[i]));
      }
      if (!taskSolved) wrongForms++;
      if (step == 2 && taskNumber == 7) showBrown("brown_right");
      solvedAt = millis() - 3000;
      updateBrownCard();
    }
    if (step == 1) { check("one mistake, still 3 stars", String(goodCount()) + " " + brownStars[1], "7 3"); showBrown("brown_done"); }
  }
  check("rounds of 8 tasks", String(rounds) + " " + wrongForms, "32 0");
  check("stars by right answers", String(brownStarsFor(8)) + brownStarsFor(6) + brownStarsFor(4), "321");
  brownStep = PLUS;
  brownDoneAt = millis() - 1000;
  touchDown(240, 344);
  check("next card", String(brownPlaying) + brownStep, "01");
  startTasks();
  touchDown(34, 36);
  check("back to the card", String(brownPlaying) + (view == View::BrownCard), "01");
  touchDown(34, 36);
  check("back to the apps", String(view == View::Apps), "1");
  drawApps();
  dumpCanvas("apps");
  // All pictures.
  canvas.fillScreen(C_BG);
  for (int i = 0; i < THING_COUNT; i++) drawThing(i, i == 3 ? MINUS : PLUS, 80 + i % 4 * 108, 70 + i / 4 * 112, i < 9 ? 42 : 27);
  dumpCanvas("brown_pictures");
  brownStep = PLUS;
  brownPlaying = false;
  memcpy(brownStars, oldStars, 4);
  openView(View::Home);
}

static void driveTest() {
  Serial.printf("internal memory free: %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  randomSeed(7);
  openDrive();
  Serial.printf("with the game open: %u, buffers %u in %s memory\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)sizeof(DriveBuffers), esp_ptr_internal(gb) ? "internal" : "outer");
  auto show = [](const char *name) { drawDrive(); canvas.pushSprite(0, 0); dumpCanvas(name); };
  stateFor = 3.2f;
  show("drive_title");
  touchDown(240, 240);
  check("a tap starts", String(driveState == DriveGame::Drive), "1");
  // Ten minutes on its own: it never enters a house and gets around.
  int inside = 0, wasted = 0, busted = 0, chased = 0, slow = 0, shots = 0;
  const int STEPS = 12000;
  for (int i = 0; i < STEPS; i++) {
    DriveGame before = driveState;
    stepDrive(.05f);
    if (driveState != before) { wasted += driveState == DriveGame::Wasted; busted += driveState == DriveGame::Busted; }
    inside += blocked(carX, carY);
    chased += cops[0].on;
    slow += driveState == DriveGame::Drive && fabsf(carV) < .3f;
    if (i % 200 == 0) delay(1);
    if (shots == 0 && i > 160) { show("drive_drive"); shots++; }
    if (shots == 1 && bannerFor > 1 && missions % 3 == 0 && missions) { show("drive_mission"); shots++; }
    if (shots == 2 && cops[0].on && i % 100 == 0) { camA = carA + 2.6f; show("drive_police"); camA = carA; shots++; }
  }
  check("never inside a house", String(inside), "0");
  Serial.printf("10 minutes: %d missions, $%ld, wasted %d, busted %d, chased %d%%, standing %d%%\n", missions, money, wasted, busted,
                chased * 100 / STEPS, slow * 100 / STEPS);
  check("missions get done", missions >= 10 ? "yes" : "no", "yes");
  check("keeps moving", slow * 100 / STEPS < 10 ? "yes" : "no", "yes");
  startDriving();
  uint32_t city = 0, things = 0, hud = 0, push = 0, walls = 0;
  for (int i = 0; i < 20; i++) { uint32_t a = micros(); castWalls(); walls += micros() - a; }
  Serial.printf("walls %lu us\n", (unsigned long)walls / 20);
  const int FRAMES = 60;
  for (int i = 0; i < FRAMES; i++) {
    stepDrive(.05f);
    drawDrive();
    uint32_t a = micros(); drawCity();
    uint32_t b = micros(); drawThings();
    uint32_t c = micros(); drawDriveHud();
    uint32_t d = micros(); canvas.pushSprite(0, 0);
    uint32_t e = micros();
    city += b - a; things += c - b; hud += d - c; push += e - d;
  }
  Serial.printf("one picture: city %lu, things %lu, texts %lu, show %lu ms\n", (unsigned long)city / FRAMES / 1000, (unsigned long)things / FRAMES / 1000,
                (unsigned long)hud / FRAMES / 1000, (unsigned long)push / FRAMES / 1000);
  // Steering by hand.
  startDriving();
  touchDown(400, 240);
  for (int i = 0; i < 10; i++) { touchMove(400, 240); stepDrive(.05f); }
  check("holding right steers right", String(steer > .9f), "1");
  touchMove(60, 240);
  for (int i = 0; i < 10; i++) { touchMove(60, 240); stepDrive(.05f); }
  check("holding left steers left", String(steer < -.9f), "1");
  driveState = DriveGame::Drive;
  carV = 4; health = 5;
  crash(12);
  wanted = 5;
  check("no health left", String(driveState == DriveGame::Wasted), "1");
  show("drive_wasted");
  driveState = DriveGame::Busted;
  show("drive_busted");
  touchDown(34, 36);
  updateDrive();
  check("back to the apps, memory given back", String(view == View::Apps) + (gb == nullptr), "11");
  drawApps();
  dumpCanvas("apps");
  openView(View::Home);
}

// One alert in the shape alerts.in.ua uses.
static void addAlert(JsonDocument &doc, const char *uid, const char *type, const char *title, const char *region,
                     const char *kind, const char *level, const char *since, const char *threat = nullptr) {
  JsonObject a = doc["alerts"].add<JsonObject>();
  a["location_uid"] = uid; a["location_type"] = type; a["location_title_en"] = title; a["location_oblast"] = region;
  a["alert_type"] = kind; a["alert_level"] = level; a["started_at"] = since;
  if (threat) a["threats"][0]["threat_type"] = threat;
}
static const char *DNIPRO_REGION = "Дніпропетровська область";

static void alertsTest() {
  wifiBusy = true;
  timeval tv = {1798315758, 0};  // Saturday, 26 December, 22:09
  settimeofday(&tv, nullptr);
  const int oldChoice = chosenPlace, oldFound = foundPlace;
  // What one alert with this number means for a city: - none, ? possible, ! alert.
  auto meaning = [&](const char *city, const char *uid, const char *level = "red") {
    JsonDocument doc;
    addAlert(doc, uid, "raion", "X raion", "", "air_raid", level, "2026-12-26T19:21:18.934Z");
    AlertState s;
    parseAlerts(doc["alerts"], placeNamed(city), s);
    return String(s.level == Danger::None ? "-" : s.level == Danger::Possible ? "?" : "!");
  };
  check("Dnipro: region, district, community, city", meaning("Dnipro", "9") + meaning("Dnipro", "44") + meaning("Dnipro", "332") + meaning("Dnipro", "5332"), "!!!!");
  check("Dnipro: other places", meaning("Dnipro", "48") + meaning("Dnipro", "5351") + meaning("Dnipro", "22") + meaning("Dnipro", "33"), "----");
  check("Dnipro: yellow level", meaning("Dnipro", "44", "yellow"), "?");
  check("Kharkiv has its own alerts", meaning("Kharkiv", "22") + meaning("Kharkiv", "124") + meaning("Kharkiv", "1293") + meaning("Kharkiv", "6293"), "--!!");
  check("Kyiv: city, region", meaning("Kyiv", "31") + meaning("Kyiv", "14") + meaning("Kyiv", "0"), "!--");
  check("UTC time", String((long)utcTime("2026-12-26T20:09:18.934Z")), "1798315758");
  check("UTC time, leap day", String((long)utcTime("2024-02-29T00:00:00.000Z")), "1709164800");
  check("bad time", String((long)utcTime("")), "0");
  auto named = [](const char *n) { int i = placeNamed(n); return String(i < 0 ? "?" : PLACES[i].name); };
  check("spellings", named("Kiev") + " " + named("Odessa") + " " + named("Zaporizhzhya") + " " + named("Kryvyy Rih") + " " + named("Dnipropetrovsk") + " " + named("Kharkov"),
        "Kyiv Odesa Zaporizhzhia Kryvyi Rih Dnipro Kharkiv");
  check("not a city", named("Warsaw") + named("") + named("A"), "???");
  chosenPlace = foundPlace = -1;
  String place = PLACES[currentPlace()].name;
  foundPlace = placeNamed("Poltava");
  place += String(" ") + PLACES[currentPlace()].name;
  chosenPlace = placeNamed("Lviv");
  check("default, found, chosen", place + " " + PLACES[currentPlace()].name, "Dnipro Poltava Lviv");
  auto search = [](const char *t) {
    int rows[CITY_ROWS];
    String s;
    cityMatches(t, rows);
    for (int r : rows) s += r == NO_CITY ? String("-,") : r == AUTOMATIC ? String("auto,") : String(PLACES[r].name) + ",";
    return s;
  };
  check("search, nothing typed", search(""), "auto,Dnipro,Kyiv,");
  check("search, start of a name", search("dn"), "Dnipro,Bilhorod-Dnistrovskyi,Novodnistrovsk,");
  check("search, two words", search("krivyi") + search("kryvyir"), "-,-,-,Kryvyi Rih,-,-,");

  canvas.loadFont(FONT_TEXT);
  int wide = 0, tile = 0;
  for (const Place &p : PLACES) {
    wide = max<int>(wide, canvas.textWidth(p.name));
    if (canvas.textWidth(p.name) > ALERT_W - 10) tile++;
  }
  Serial.printf("widest city %d px, %d of %d are shortened on the tile\n", wide, tile, PLACE_COUNT);
  bool words = true;
  for (const char *w : {"No alert", "No data", "Threat", "Alert"}) words = words && canvas.textWidth(w) <= ALERT_W - 10;
  check("words fit the tile", words ? "yes" : "no", "yes");
  check("last line fits", canvas.textWidth("alerts.in.ua, checked 20:00. Can be late.") <= 440 ? "yes" : "no", "yes");
  canvas.loadFont(FONT_TITLE);
  check("kinds fit", canvas.textWidth("Air raid alert") <= 408 && canvas.textWidth("Possible threat") <= 408 ? "yes" : "no", "yes");

  // The screens.
  for (int i = 0; i < 4; i++) {
    home = HomeState();
    home.deye = fakeDeye("232.80", "50.00", "84", 60, "106", "-2130", 4000);
    home.climate = fakeClimate("", "2150", "2200", "1", "0", "1");
    home.schedule = usualWeek();
    chosenPlace = i == 1 ? placeNamed("Korsun-Shevchenkivskyi") : placeNamed("Dnipro");
    JsonDocument doc;
    doc["alerts"].to<JsonArray>();
    if (i == 0) {
      addAlert(doc, "44", "raion", "Dnipro raion", DNIPRO_REGION, "air_raid", "yellow", "2026-12-26T17:00:00.000Z", "drones");
      addAlert(doc, "332", "hromada", "Dniprovska terytorialna hromada", DNIPRO_REGION, "air_raid", "red", "2026-12-26T19:21:18.934Z", "ballistic_missiles");
      addAlert(doc, "5332", "city", "Dnipro city", DNIPRO_REGION, "air_raid", "red", "2026-12-26T19:20:18.934Z", "cruise_missiles");
      for (const char *d : {"Synelnykove raion", "Nikopol raion", "Pavlohrad raion", "Kryvyi Rih raion", "Samarivskyi raion", "Kamianka raion"})
        addAlert(doc, "48", "raion", d, DNIPRO_REGION, "air_raid", "red", "2026-12-26T19:21:18.934Z");
      addAlert(doc, "351", "hromada", "Nikopolska terytorialna hromada", DNIPRO_REGION, "artillery_shelling", "yellow", "2026-12-26T19:21:18.934Z");
      addAlert(doc, "5351", "city", "Nikopol city", DNIPRO_REGION, "artillery_shelling", "yellow", "2026-12-26T19:21:18.934Z");
      addAlert(doc, "124", "raion", "Kharkiv raion", "Харківська область", "air_raid", "red", "2026-12-26T19:21:18.934Z");
    }
    if (i == 1) addAlert(doc, "24", "oblast", "Cherkasy Oblast", "Черкаська область", "air_raid", "yellow", "2026-12-25T19:21:18.934Z", "tactic_aircraft_activity");
    parseAlerts(doc["alerts"], currentPlace(), home.alert);
    home.alert.fetchedAt = millis();
    if (i == 0) {
      const AlertState &s = home.alert;
      check("the worst level counts", String((int)s.level) + " " + s.kind + ", " + sinceWhen(s.since, time(nullptr)) + ", " + s.threats, "2 Air raid alert, since 21:20, drones, ballistic missiles, cruise missiles");
      check("nearby, red", s.nearRed, "Synelnykove district, Nikopol district, Pavlohrad district, Kryvyi Rih district, Samarivskyi district, Kamianka district");
      check("nearby, community not repeated", s.nearYellow, "Nikopol");
      canvas.loadFont(FONT_TEXT);
      check("long list is cut", shortList(s.nearRed, 410), "Synelnykove district, Nikopol district and 4 more");
    }
    if (i == 3) {
      check("fresh data", String(alertFresh(home.alert)), "1");
      home.alert.fetchedAt = millis() - ALERTS_STALE_MS;
      check("old data is no data", alertLook(home.alert).word, "No data");
      home.alertError = "alerts.in.ua unreachable";
    }
    const char *names[] = {"red", "yellow", "none", "no_data"};
    renderHome();
    dumpCanvas((String("alert_home_") + names[i]).c_str());
    drawAlertPage();
    canvas.pushSprite(0, 0);
    dumpCanvas((String("alert_page_") + names[i]).c_str());
  }
  // Taps. Nothing is saved: the choice below is put back at the end.
  openView(View::Home);
  handleTap(410, 410); bool page = view == View::Alert;
  handleTap(240, 440); bool city = view == View::Alert;  // no button there any more
  handleTap(34, 36); handleTap(442, 28); handleTap(240, 234); city = city && view == View::City;
  for (int x : {168, 312}) handleTap(x, x == 168 ? 300 : 440);  // R, N
  String typedText = cityTyped;
  handleTap(445, 440); handleTap(445, 440);
  check("typing and deleting", typedText + "/" + cityTyped, "rn/");
  handleTap(72 + 4 * 48 + 24, 440);  // B
  handleTap(7 * 48 + 24, 300);       // I
  check("typed", cityTyped, "bi");
  drawCityChoice();
  canvas.pushSprite(0, 0);
  dumpCanvas("alert_city_typed");
  cityTyped = "";
  chosenPlace = -1;
  foundPlace = placeNamed("Poltava");
  drawCityChoice();
  canvas.pushSprite(0, 0);
  dumpCanvas("alert_city");
  handleTap(240, 190);
  bool chosen = view == View::Settings && PLACES[chosenPlace].uid == 332;
  Preferences p;
  p.begin("alerts", true);
  bool saved = p.getInt("city", 0) == 332;
  p.end();
  check("page, city list, choice, saved", String(page) + city + chosen + saved, "1111");
  handleTap(34, 36); bool back = view == View::Home;
  handleTap(240, 410); bool cuts = view == View::Cuts;
  openView(View::Settings);
  drawSettings();
  dumpCanvas("settings");
  handleTap(240, 234); bool fromSettings = view == View::City;
  handleTap(34, 36); bool backToSettings = view == View::Settings;
  check("back, cuts, from settings, back", String(back) + cuts + fromSettings + backToSettings, "1111");
  handleTap(240, 300);
  check("software still opens", String(view == View::Software), "1");
  openView(View::Home);
  chosenPlace = oldChoice;
  foundPlace = oldFound;
  savePlace(oldChoice);
  wifiBusy = false;
  refreshNow = true;
}

static bool ignoreFinger = true;

static void testCommands() {
  if (!Serial.available()) return;
  Serial.setTimeout(3000);
  String cmd = readLine();
  if (loginCommand(cmd, readLine)) { refreshNow = true; return; }
  int x, y, x2, y2;
  if (sscanf(cmd.c_str(), "tap %d %d", &x, &y) == 2) { touchDown(x, y); Serial.println("OK"); }
  else if (sscanf(cmd.c_str(), "swipe %d %d %d %d", &x, &y, &x2, &y2) == 4) {
    touchDown(x, y);
    for (int i = 1; i <= 10; i++) touchMove(x + (x2 - x) * i / 10, y + (y2 - y) * i / 10);
    String s;
    for (uint8_t c : cells) s += String(c) + " ";
    int steps = 0;
    uint32_t t = millis();
    while (sliding) { renderSettings(); steps++; }
    if (steps) Serial.printf("%d steps in %lu ms\n", steps, (unsigned long)(millis() - t));
    Serial.printf("board %sscore %lu best %lu\nOK\n", s.c_str(), (unsigned long)score, (unsigned long)best);
  }
  else if (cmd.startsWith("updates ")) {  // where to look for updates; "off" = nowhere
    updateSite = cmd.substring(8);
    checkNow = true;
    while (checkNow) delay(20);
    Serial.println("OK");
  }
  else if (cmd == "install") { installUpdate(); Serial.println("OK"); }
  else if (cmd == "games") gameTest();
  else if (cmd == "animals") { animalsTest(); Serial.println("DONE"); }
  else if (cmd == "brown") { brownCardTest(); Serial.println("DONE"); }
  else if (cmd == "drive") { driveTest(); Serial.println("DONE"); }
  else if (cmd == "alerts") { alertsTest(); Serial.println("DONE"); }
  else if (cmd == "stack") Serial.printf("loop stack never used: %u bytes\nOK\n", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  else if (cmd.startsWith("dump ")) dumpCanvas(cmd.substring(5).c_str());
  else if (cmd == "samples") sampleScreens();
  else if (cmd == "finger") ignoreFinger = !ignoreFinger;  // real touches are ignored at first
  else if (cmd == "list") {
    for (int i = 0; i < networkCount; i++) Serial.printf("net %d %s\n", i, networks[i].ssid.c_str());
    Serial.println("OK");
  }
}
