// The small air raid tile on the main screen and the page behind it.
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
  const int mid = ALERT_X + ALERT_W / 2, place = fresh ? s.alert.place : currentPlace();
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
  const Place &p = PLACES[fresh ? a.place : currentPlace()];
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
    text(FONT_TEXT, C_MUTED, middle_left, (now > 1700000000 ? "alerts.in.ua, checked " + clockText(checked) : String("alerts.in.ua")) + ". Can be late.", 24, 414);
  }
  text(FONT_TEXT, C_MUTED, middle_left, "To change the city: Settings, Location", 24, 444);
}

static void tapAlertPage(int x, int y) {
  if (backTapped(x, y)) openView(View::Home);
}
