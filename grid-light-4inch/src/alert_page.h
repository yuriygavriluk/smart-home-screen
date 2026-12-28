// The small air raid tile on the main screen, the page behind it, and the page to
// choose the city.
#pragma once

static const int ALERT_X = 360, ALERT_W = 104;
static const uint32_t C_POSSIBLE = 0xE8B23A, C_DARK = 0x2B1A08;

static bool alertFresh(const AlertState &a) { return a.valid && millis() - a.fetchedAt < ALERTS_STALE_MS; }

// A triangle with "!" for danger, a tick for none.
static void drawAlertSign(int x, int y, bool danger, uint32_t color, uint32_t back) {
  if (!danger) {
    canvas.drawWideLine(x - 13, y, x - 4, y + 9, 3, color);
    canvas.drawWideLine(x - 4, y + 9, x + 13, y - 9, 3, color);
    return;
  }
  canvas.fillTriangle(x, y - 17, x - 20, y + 15, x + 20, y + 15, color);
  canvas.fillRect(x - 2, y - 6, 4, 11, back);
  canvas.fillRect(x - 2, y + 8, 4, 4, back);
}

struct AlertLook { uint32_t fill, color; const char *word; };
static AlertLook alertLook(const AlertState &a) {
  if (!alertFresh(a)) return {C_GREY, C_WHITE, "No data"};
  if (a.level == Danger::Alert) return {C_RED, C_WHITE, "Alert"};
  if (a.level == Danger::Possible) return {C_POSSIBLE, C_DARK, "Threat"};
  return {C_TILE, C_TEXT, "No alert"};
}

static void drawAlertTile(const HomeState &s) {
  const AlertLook l = alertLook(s.alert);
  const bool fresh = alertFresh(s.alert);
  const int mid = ALERT_X + ALERT_W / 2, place = fresh ? s.alert.place : alertPlace();
  canvas.fillSmoothRoundRect(ALERT_X, WIDE_Y, ALERT_W, WIDE_H, 24, l.fill);
  if (fresh) drawAlertSign(mid, WIDE_Y + 27, s.alert.level != Danger::None, s.alert.level == Danger::None ? C_GREEN : l.color, l.fill);
  else text(FONT_TITLE, l.color, middle_center, "?", mid, WIDE_Y + 27);
  text(FONT_TEXT, l.color, middle_center, l.word, mid, WIDE_Y + 60);
  text(FONT_TEXT, l.fill == C_TILE ? C_MUTED : l.color, middle_center, fitText(PLACES[place].name, ALERT_W - 10), mid, WIDE_Y + 84);
}

// A list cut at a comma so that it takes at most two lines: "..., and 3 more".
static String shortList(const String &list, int width) {
  canvas.loadFont(FONT_TEXT);
  String s = list;
  int left = 0;
  while (canvas.textWidth(left ? s + " and " + left + " more" : s) > width * 2 - 160) {
    int comma = s.lastIndexOf(", ");
    if (comma < 0) break;
    s = s.substring(0, comma);
    left++;
  }
  return left ? s + " and " + left + " more" : s;
}

static void drawAlertPage() {
  xSemaphoreTake(homeLock, portMAX_DELAY);
  AlertState a = home.alert;
  String error = home.alertError;
  homeChanged = false;  // the main screen is drawn anew anyway when it opens
  xSemaphoreGive(homeLock);
  const AlertLook l = alertLook(a);
  const bool fresh = alertFresh(a);
  const Place &p = PLACES[fresh ? a.place : alertPlace()];
  time_t now = time(nullptr);
  titleBar("Air raid alerts");
  canvas.fillSmoothRoundRect(16, 72, 448, 148, 24, l.fill);
  text(FONT_WORD, l.color, middle_left, p.name, 36, 100);
  String title = !fresh ? "No data" : a.level == Danger::None ? "No alert" : a.kind;
  canvas.loadFont(FONT_TITLE);
  bool big = canvas.textWidth(title) <= 408;
  text(big ? FONT_TITLE : FONT_TEXT, l.color, middle_left, big ? title : fitText(title, 408), 36, 140);
  if (!fresh) wrappedText(l.color, error.length() ? error : String("asking alerts.in.ua..."), 36, 174, 408);
  else if (a.level != Danger::None) {
    String since = a.since && now > 1700000000 ? sinceWhen(a.since, now) : String();
    text(FONT_TEXT, l.color, middle_left, since, 36, 174);
    text(FONT_TEXT, l.color, middle_left, fitText(a.threats, 408), 36, 200);
  }
  if (fresh) {
    int y = 246;
    if (*regionName(p.region)) {
      text(FONT_TEXT, C_MUTED, middle_left, String("Elsewhere in ") + regionName(p.region) + " region:", 24, y);
      y += 28;
      if (a.nearRed.isEmpty() && a.nearYellow.isEmpty()) text(FONT_TEXT, C_TEXT, middle_left, "no alerts", 24, y);
      for (bool red : {true, false}) {
        const String &list = red ? a.nearRed : a.nearYellow;
        if (list.isEmpty()) continue;
        canvas.fillSmoothCircle(32, y, 7, red ? C_RED : C_POSSIBLE);
        wrappedText(C_TEXT, shortList(list, 410), 50, y, 410);
        y += 56;
      }
    }
    time_t checked = now - (millis() - a.fetchedAt) / 1000;
    text(FONT_TEXT, C_MUTED, middle_left, (now > 1700000000 ? "alerts.in.ua, checked " + clockText(checked) : String("alerts.in.ua")) + ". Can be late.", 24, 390);
  }
  button(16, 414, 448, 54, chosenPlace < 0 ? "City: automatic. Change" : "Change city");
}

static void tapAlertPage(int x, int y) {
  if (backTapped(x, y)) openView(View::Home);
  else if (y >= 408) openCityChoice();
}

// ---------- Choosing the city ----------
static String cityTyped;
static View cityFrom = View::Settings;
static const int CITY_ROWS = 3, CITY_Y = 118, CITY_STEP = 50, CITY_KEYS_Y = 272;
static const int NO_CITY = -2, AUTOMATIC = -1;

static void openCityChoice() {
  cityFrom = view;
  cityTyped = "";
  openView(View::City);
}

// What the list offers for the letters typed: names that begin with them first.
static void cityMatches(const String &typedLetters, int (&rows)[CITY_ROWS]) {
  for (int &r : rows) r = NO_CITY;
  int n = 0;
  if (typedLetters.isEmpty()) {
    rows[0] = AUTOMATIC;
    rows[1] = placeNamed("Dnipro");
    rows[2] = placeNamed("Kyiv");
    return;
  }
  for (bool begins : {true, false})
    for (int i = 0; i < PLACE_COUNT && n < CITY_ROWS; i++) {
      int at = lettersOf(PLACES[i].name).indexOf(typedLetters);
      if (begins ? at == 0 : at > 0) rows[n++] = i;
    }
}

static void drawCityChoice() {
  titleBar("Alert city");
  canvas.fillSmoothRoundRect(16, 68, 448, 44, 12, C_TILE);
  String shown = cityTyped;
  if (shown.length()) shown[0] = toupper(shown[0]);
  text(FONT_TEXT, shown.length() ? C_TEXT : C_MUTED, middle_left, shown.length() ? shown + "|" : String("Type a city, or choose:"), 32, 90);
  int rows[CITY_ROWS];
  cityMatches(cityTyped, rows);
  if (rows[0] == NO_CITY) text(FONT_TEXT, C_MUTED, middle_center, "No such city in the list", 240, CITY_Y + 24);
  for (int i = 0; i < CITY_ROWS; i++) {
    if (rows[i] == NO_CITY) continue;
    const int y = CITY_Y + i * CITY_STEP, found = foundPlace;
    const bool now = rows[i] == chosenPlace;
    canvas.fillSmoothRoundRect(16, y, 448, CITY_STEP - 6, 12, now ? C_GREEN : C_KEY);
    String left = rows[i] == AUTOMATIC ? String("Automatic") : String(PLACES[rows[i]].name), right;
    if (rows[i] == AUTOMATIC) right = found >= 0 ? String("now ") + PLACES[found].name : String("not found: Dnipro");
    else if (*regionName(PLACES[rows[i]].region)) right = String(regionName(PLACES[rows[i]].region)) + " region";
    text(FONT_TEXT, C_TEXT, middle_left, left, 32, y + 22);
    canvas.loadFont(FONT_TEXT);
    text(FONT_TEXT, now ? C_WHITE : C_MUTED, middle_right, fitText(right, 400 - canvas.textWidth(left)), 448, y + 22);
  }
  for (int r = 1; r < 4; r++)
    for (int i = 0; LETTERS[r][i]; i++)
      button(rowLeft(r) + i * KEY_W + 2, CITY_KEYS_Y + (r - 1) * KEY_H + 2, KEY_W - 4, KEY_H - 6, String((char)toupper(LETTERS[r][i])));
  button(412, CITY_KEYS_Y + 2 * KEY_H + 2, 66, KEY_H - 6, "Del", C_TILE);
}

static void choosePlace(int place) {
  chosenPlace = place;
  savePlace(place);
  xSemaphoreTake(homeLock, portMAX_DELAY);
  home.alert = AlertState();  // what is known is about the old city
  home.alertError = "";
  xSemaphoreGive(homeLock);
  alertsNow = true;
}

static void tapCityChoice(int x, int y) {
  if (backTapped(x, y)) { openView(cityFrom); return; }
  if (y >= CITY_KEYS_Y) {
    int r = min((y - CITY_KEYS_Y) / KEY_H, 2) + 1;
    if (r == 3 && x >= 410) { if (cityTyped.length()) cityTyped.remove(cityTyped.length() - 1); return; }
    int i = x < rowLeft(r) ? -1 : (x - rowLeft(r)) / KEY_W;
    if (i >= 0 && i < (int)strlen(LETTERS[r]) && cityTyped.length() < 24) cityTyped += LETTERS[r][i];
  } else if (y >= CITY_Y) {
    int rows[CITY_ROWS], i = (y - CITY_Y) / CITY_STEP;
    cityMatches(cityTyped, rows);
    if (i >= CITY_ROWS || rows[i] == NO_CITY) return;
    choosePlace(rows[i]);
    openView(View::Alert);
  }
}
