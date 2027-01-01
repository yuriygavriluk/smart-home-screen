// The page in the settings to choose the location (location.h).
#pragma once

static String cityTyped;
static const int CITY_ROWS = 3, CITY_Y = 118, CITY_STEP = 50, CITY_KEYS_Y = 272;
static const int NO_CITY = -2, AUTOMATIC = -1;

static void openCityChoice() {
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
  titleBar("Location");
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
  placeChanged = true;
}

static void tapCityChoice(int x, int y) {
  if (backTapped(x, y)) { openView(View::Settings); return; }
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
    openView(View::Settings);
  }
}
