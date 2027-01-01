// Apps behind the grid button on the main screen: the list of apps and the
// game 2048 (Animals is in pairs.h, Brown card in brown_card.h, City Drive in city_drive.h). To add an app: a new View, one line in APPS, and its draw and tap.
#pragma once
#include <Preferences.h>

// ---------- 2048: rules ----------
// The 16 squares hold powers of two: 0 = empty, 1 = "2", 2 = "4", 11 = "2048".
enum Direction { TO_LEFT, TO_RIGHT, TO_UP, TO_DOWN };
static uint8_t cells[16];
static uint32_t score = 0, best = 0, bestSaved = 0;
#ifdef SCREEN_TEST
static const char *GAME_STORE = "game2048test";  // keeps test scores out of the real record
#else
static const char *GAME_STORE = "game2048";
#endif

// Square number `k` of a row or column, counted from the side tiles move to.
static int squareAt(int dir, int line, int k) {
  switch (dir) {
    case TO_LEFT:   return line * 4 + k;
    case TO_RIGHT: return line * 4 + 3 - k;
    case TO_UP:     return k * 4 + line;
    default:     return (3 - k) * 4 + line;
  }
}

// Moves all tiles; `to` tells where each one went. False if nothing can move.
static bool slide(const uint8_t from[16], int dir, uint8_t out[16], uint8_t to[16], uint32_t &points) {
  memset(out, 0, 16);
  points = 0;
  for (int line = 0; line < 4; line++) {
    int used = 0;
    bool canJoin = false;  // a tile joins only once per move
    for (int k = 0; k < 4; k++) {
      int i = squareAt(dir, line, k);
      to[i] = i;
      if (!from[i]) continue;
      if (canJoin && out[squareAt(dir, line, used - 1)] == from[i]) {
        to[i] = squareAt(dir, line, used - 1);
        out[to[i]]++;
        points += 1UL << out[to[i]];
        canJoin = false;
      } else {
        to[i] = squareAt(dir, line, used++);
        out[to[i]] = from[i];
        canJoin = true;
      }
    }
  }
  return memcmp(from, out, 16) != 0;
}

static bool canMove(const uint8_t from[16]) {
  uint8_t out[16], to[16];
  uint32_t points;
  for (int dir = 0; dir < 4; dir++)
    if (slide(from, dir, out, to, points)) return true;
  return false;
}

static void addTile() {
  int empty[16], n = 0;
  for (int i = 0; i < 16; i++) if (!cells[i]) empty[n++] = i;
  if (n) cells[empty[random(n)]] = random(10) ? 1 : 2;
}

// ---------- 2048: play ----------
enum class Notice { None, Won, Over };
static Notice notice = Notice::None;
static bool wonBefore = false, askNew = false;
static uint8_t cellsBefore[16], movedTo[16];
static uint32_t movedAt = 0, noticeAt = 0;
static bool sliding = false, slidingRows = false;  // in rows or in columns
static const uint32_t SLIDE_MS = 130;

static void newGame() {
  memset(cells, 0, sizeof cells);
  score = 0;
  notice = Notice::None;
  wonBefore = askNew = sliding = false;
  addTile();
  addTile();
}

static void openGame() {
  static bool loaded = false;
  if (!loaded) {
    Preferences p;
    if (p.begin(GAME_STORE, true)) best = bestSaved = p.getUInt("best", 0);
    p.end();
    loaded = true;
    newGame();
  }
  askNew = false;
  openView(View::Game);
}

// Called from loop(); writes only after leaving the game or losing it.
static void saveBest() {
  if (best <= bestSaved || (view == View::Game && notice != Notice::Over)) return;
  bestSaved = best;
  Preferences p;
  if (p.begin(GAME_STORE, false)) p.putUInt("best", best);
  p.end();
}

static void play(int dir) {
  uint8_t out[16];
  uint32_t points;
  askNew = false;
  uiDirty = true;
  memcpy(cellsBefore, cells, 16);
  if (!slide(cellsBefore, dir, out, movedTo, points)) { sliding = false; return; }
  memcpy(cells, out, 16);
  score += points;
  best = max(best, score);
  addTile();
  sliding = true;
  slidingRows = dir == TO_LEFT || dir == TO_RIGHT;
  movedAt = noticeAt = millis();
  if (!canMove(cells)) notice = Notice::Over;
  else if (!wonBefore && *std::max_element(cells, cells + 16) >= 11) {
    wonBefore = true;
    notice = Notice::Won;
  }
}

// ---------- 2048: drawing ----------
static const int BOARD_X = 46, BOARD_Y = 84, CELL = 87, GAP = 8, BOARD_W = 4 * CELL + 5 * GAP;
static const int GAME_TOP = 72;  // swipes start below the buttons

static void drawTile(int x, int y, int v) {
  static const uint32_t FILL[] = {0x141C24, 0x33424F, 0x3B5A70, 0x2F6F86, 0x2B7F7F, 0x2F8763, 0x86B86B,
                                  0xCDB95A, 0xE9A650, 0xEC8A55, 0xEA7466, 0xF5D568, 0xBC97E6};
  canvas.fillSmoothRoundRect(x, y, CELL, CELL, 12, FILL[min(v, 12)]);
  if (!v) return;
  String s(1UL << v);
  text(s.length() < 4 ? FONT_TITLE : s.length() == 4 ? FONT_NUMBER : FONT_TEXT,
       v < 6 ? C_WHITE : (uint32_t)0x1A1410, middle_center, s, x + CELL / 2, y + CELL / 2);
}

static int cellX(int i) { return BOARD_X + GAP + (i % 4) * (CELL + GAP); }
static int cellY(int i) { return BOARD_Y + GAP + (i / 4) * (CELL + GAP); }

// One step of the movement. Redraws only the rows or columns that change: a
// whole screen takes too long to look smooth. False when the tiles have arrived.
static bool drawSlide() {
  float t = (millis() - movedAt) / (float)SLIDE_MS;
  if (!sliding || t >= 1) return sliding = false;
  t = 1 - (1 - t) * (1 - t);  // slows down at the end
  const int length = 4 * CELL + 3 * GAP;
  for (int line = 0; line < 4; line++) {
    int dir = slidingRows ? TO_LEFT : TO_UP, first = squareAt(dir, line, 0);
    bool moves = false;
    for (int k = 0; k < 4; k++) {
      int i = squareAt(dir, line, k);
      moves |= cellsBefore[i] && movedTo[i] != i;
    }
    if (!moves) continue;
    int x = cellX(first), y = cellY(first), w = slidingRows ? length : CELL, h = slidingRows ? CELL : length;
    canvas.fillRect(x, y, w, h, C_TILE);
    for (int k = 0; k < 4; k++) drawTile(cellX(squareAt(dir, line, k)), cellY(squareAt(dir, line, k)), 0);
    for (int k = 0; k < 4; k++) {
      int i = squareAt(dir, line, k), to = movedTo[i];
      if (cellsBefore[i])
        drawTile(cellX(i) + (cellX(to) - cellX(i)) * t, cellY(i) + (cellY(to) - cellY(i)) * t, cellsBefore[i]);
    }
    tft.setClipRect(x, y, w, h);
    canvas.pushSprite(0, 0);
    tft.clearClipRect();
  }
  uiDirty = true;  // next step
  return true;
}

static void drawGame() {
  titleBar("2048");
  const char *labels[] = {"Score", "Best"};
  for (int i = 0; i < 2; i++) {
    text(FONT_TEXT, C_MUTED, middle_center, labels[i], 214 + i * 104, 22);
    text(FONT_TEXT, C_TEXT, middle_center, String(i ? best : score), 214 + i * 104, 50);
  }
  button(376, 12, 88, 48, askNew ? "Sure?" : "New", askNew ? C_WARM : C_KEY, askNew ? 0x2B1A08 : C_TEXT);

  canvas.fillSmoothRoundRect(BOARD_X, BOARD_Y, BOARD_W, BOARD_W, 18, C_TILE);
  for (int i = 0; i < 16; i++) drawTile(cellX(i), cellY(i), cells[i]);
  if (notice == Notice::None) return;
  bool won = notice == Notice::Won;
  canvas.fillSmoothRoundRect(60, 180, 360, 196, 24, C_BG);
  text(FONT_TITLE, C_TEXT, middle_center, won ? "You made 2048!" : "Game over", 240, 222);
  text(FONT_TEXT, C_MUTED, middle_center, "Score " + String(score), 240, 266);
  button(130, 300, 220, 54, won ? "Keep playing" : "Play again", C_GREEN, C_WHITE);
}

#include "pairs.h"
#include "brown_card.h"
#include "city_drive.h"
#include "twinkly.h"

// ---------- List of apps ----------
static void icon2048(int x, int y) {
  static const uint32_t C[] = {0x2F6F86, 0xE9A650, 0xCDB95A, 0x2F8763};
  for (int i = 0; i < 4; i++)
    canvas.fillSmoothRoundRect(x - 33 + (i % 2) * 35, y - 33 + (i / 2) * 35, 31, 31, 7, C[i]);
}

static void iconAnimals(int x, int y) { drawAnimal(0, x, y + 4, 32); }

struct App { const char *name; void (*icon)(int x, int y); void (*open)(); };
static const App APPS[] = {{"2048", icon2048, openGame}, {"Animals", iconAnimals, openPairs},
                           {"Brown card", iconBrownCard, openBrownCard}, {"City Drive", iconDrive, openDrive},
                           {"Twinkly", iconTwinkly, openTwinkly}};
static const int APP_COUNT = sizeof APPS / sizeof APPS[0], APP_W = 138, APP_STEP = 155;

static void drawApps() {
  titleBar("Apps");
  for (int i = 0; i < APP_COUNT; i++) {
    int x = 16 + (i % 3) * APP_STEP, y = 84 + (i / 3) * APP_STEP;
    canvas.fillSmoothRoundRect(x, y, APP_W, APP_W, 22, C_TILE);
    APPS[i].icon(x + APP_W / 2, y + 54);
    text(FONT_TEXT, C_TEXT, middle_center, APPS[i].name, x + APP_W / 2, y + 114);
  }
}

static void tapApps(int x, int y) {
  if (backTapped(x, y)) { openView(View::Home); return; }
  for (int i = 0; i < APP_COUNT; i++)
    if (in(x, y, 16 + (i % 3) * APP_STEP, 84 + (i / 3) * APP_STEP, APP_W, APP_W)) { APPS[i].open(); return; }
}

// ---------- Touch ----------
static void tapGame(int x, int y) {
  if (backTapped(x, y)) openView(View::Apps);
  else if (in(x, y, 366, 0, 114, GAME_TOP)) {
    // A second tap confirms, so that one stray tap cannot end a good game.
    if (askNew || !score || notice == Notice::Over) newGame();
    else askNew = true;
  } else if (notice != Notice::None && millis() - noticeAt > 800 && in(x, y, 130, 300, 220, 54)) {
    // The pause keeps a fast swipe from pressing the button unseen.
    if (notice == Notice::Over) newGame();
    notice = Notice::None;
  }
}

static bool swiping = false;
static int swipeX, swipeY;

// A finger was put down.
static void touchDown(int x, int y) {
  swiping = view == View::Game && notice == Notice::None && y >= GAME_TOP;
  swipeX = x;
  swipeY = y;
  if (swiping) lastTouchAt = millis();
  else handleTap(x, y);
}

// The finger is still down: one move per swipe.
static void touchMove(int x, int y) {
  if (view == View::DriveGame) holdDrive(x);
  if (view == View::Twinkly) holdLamp(x);
  if (view == View::Battery) holdBattery(x);
  int dx = x - swipeX, dy = y - swipeY;
  if (!swiping || max(abs(dx), abs(dy)) < 36) return;
  swiping = false;
  play(abs(dx) > abs(dy) ? (dx < 0 ? TO_LEFT : TO_RIGHT) : (dy < 0 ? TO_UP : TO_DOWN));
}
