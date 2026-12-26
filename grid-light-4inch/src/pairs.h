// "Animals": a memory game. Turn over two cards at a time and find the pairs.
// Three levels; fewer tries give more stars.
#pragma once

// ---------- Rules ----------
static const int ANIMALS = 10, MOST_CARDS = 2 * ANIMALS;
static const int LEVEL_COLS[] = {4, 4, 5}, LEVEL_ROWS[] = {3, 4, 4};
struct Card { uint8_t animal; bool faceUp, found; uint32_t turnedAt; };  // turnedAt: 0 = lies still
static Card cards[MOST_CARDS];
static int pairsLevel = 0, tries = 0, pairsFound = 0, firstCard = -1, secondCard = -1;
static uint32_t bestTries[3] = {}, secondAt = 0, pairDoneAt = 0, pairsWonAt = 0;
static bool pairsWon = false, pairsWhole = true;  // pairsWhole: draw the whole screen
static uint32_t cardsToDraw = 0;                  // otherwise one bit per card
static const uint32_t TURN_MS = 160, LOOK_MS = 1000;

static int cardCount() { return LEVEL_COLS[pairsLevel] * LEVEL_ROWS[pairsLevel]; }

static void dealCards() {
  uint8_t kinds[ANIMALS];
  for (int i = 0; i < ANIMALS; i++) kinds[i] = i;
  for (int i = ANIMALS - 1; i > 0; i--) std::swap(kinds[i], kinds[random(i + 1)]);
  int n = cardCount();
  for (int i = 0; i < n; i++) cards[i] = {kinds[i / 2], false, false, 0};
  for (int i = n - 1; i > 0; i--) std::swap(cards[i], cards[random(i + 1)]);
  tries = pairsFound = 0;
  firstCard = secondCard = -1;
  pairsWon = false;
  pairsWhole = uiDirty = true;
}

static void turnCard(int i, bool up) {
  cards[i].faceUp = up;
  cards[i].turnedAt = max(1UL, millis());
  uiDirty = true;
}

// Two cards are open: keep them if they match, otherwise turn them back.
static void settlePair() {
  Card &a = cards[firstCard], &b = cards[secondCard];
  if (a.animal == b.animal) {
    a.found = b.found = true;
    cardsToDraw |= 1UL << firstCard | 1UL << secondCard;
    pairsFound++;
    pairDoneAt = millis();
    uiDirty = true;
  } else {
    turnCard(firstCard, false);
    turnCard(secondCard, false);
  }
  firstCard = secondCard = -1;
}

static void pickCard(int i) {
  if (cards[i].faceUp) return;
  if (secondCard >= 0) settlePair();  // no need to wait for the cards to turn back
  if (firstCard < 0) firstCard = i;
  else { secondCard = i; secondAt = millis(); tries++; }
  turnCard(i, true);
}

static int starsFor(int level, int n) {
  int pairs = LEVEL_COLS[level] * LEVEL_ROWS[level] / 2;
  return n * 4 <= pairs * 7 ? 3 : n * 2 <= pairs * 5 ? 2 : 1;
}

// Called from loop(): what happens after a pause.
static void updatePairs() {
  if (view != View::Pairs || pairsWon) return;
  if (secondCard >= 0) {
    bool same = cards[firstCard].animal == cards[secondCard].animal;
    if (millis() - secondAt > (same ? TURN_MS : LOOK_MS)) settlePair();
  } else if (pairsFound * 2 == cardCount() && millis() - pairDoneAt > 700) {
    pairsWon = pairsWhole = uiDirty = true;
    pairsWonAt = millis();
    uint32_t &record = bestTries[pairsLevel];
    if (record && (uint32_t)tries >= record) return;
    record = tries;
    Preferences p;
    if (p.begin(GAME_STORE, false)) p.putUInt(("pairs" + String(pairsLevel)).c_str(), record);
    p.end();
  }
}

static void openPairs() {
  static bool loaded = false;
  if (!loaded) {
    Preferences p;
    if (p.begin(GAME_STORE, true))
      for (int i = 0; i < 3; i++) bestTries[i] = p.getUInt(("pairs" + String(i)).c_str(), 0);
    p.end();
    loaded = true;
    dealCards();
  }
  pairsWhole = true;
  openView(View::Pairs);
}

// ---------- Animals, drawn from simple shapes ----------
static void drawAnimal(int kind, int x, int y, float r) {
  auto dot = [&](float dx, float dy, float size, uint32_t c) {
    canvas.fillSmoothCircle(lroundf(x + dx * r), lroundf(y + dy * r), max(1L, lroundf(size * r)), c);
  };
  auto line = [&](float x1, float y1, float x2, float y2, float half, uint32_t c) {
    canvas.drawWideLine(lroundf(x + x1 * r), lroundf(y + y1 * r), lroundf(x + x2 * r), lroundf(y + y2 * r), half * r, c);
  };
  auto triangle = [&](float x1, float y1, float x2, float y2, float x3, float y3, uint32_t c) {
    canvas.fillTriangle(lroundf(x + x1 * r), lroundf(y + y1 * r), lroundf(x + x2 * r), lroundf(y + y2 * r),
                        lroundf(x + x3 * r), lroundf(y + y3 * r), c);
  };
  const uint32_t DARK = 0x2A2430, WHITE = 0xFFFFFF, PINK = 0xF59AB0;
  auto eyes = [&](float dx, float dy, float size) {
    for (int s = -1; s <= 1; s += 2) {
      dot(s * dx, dy, size, DARK);
      dot(s * dx + size * .35f, dy - size * .35f, size * .35f, WHITE);
    }
  };
  auto cheeks = [&](float dx, float dy) { dot(-dx, dy, .15f, PINK); dot(dx, dy, .15f, PINK); };
  auto smile = [&](float dy) {
    line(-.24f, dy, -.1f, dy + .13f, .045f, DARK);
    line(-.1f, dy + .13f, .1f, dy + .13f, .045f, DARK);
    line(.1f, dy + .13f, .24f, dy, .045f, DARK);
  };
  switch (kind) {
    case 0:  // cat
      for (int s = -1; s <= 1; s += 2) {
        triangle(s * .95f, -1.15f, s * .95f, -.1f, s * .15f, -.85f, 0x7E8794);
        triangle(s * .82f, -.9f, s * .82f, -.35f, s * .4f, -.75f, PINK);
      }
      dot(0, 0, 1, 0x7E8794);
      for (int i = -1; i <= 1; i++) line(i * .22f, -.88f, i * .18f, -.58f, .06f, 0x59616D);
      eyes(.38f, -.1f, .18f);
      for (int s = -1; s <= 1; s += 2) {
        line(s * .5f, .3f, s * 1.12f, .18f, .03f, WHITE);
        line(s * .5f, .42f, s * 1.1f, .5f, .03f, WHITE);
      }
      dot(0, .24f, .11f, PINK);
      smile(.44f);
      break;
    case 1:  // dog
      dot(0, 0, .95f, 0xD9A566);
      for (int s = -1; s <= 1; s += 2) line(s * .85f, -.55f, s * .98f, .3f, .27f, 0x7A4B2A);
      eyes(.34f, -.18f, .16f);
      dot(0, .38f, .42f, 0xF6E3C5);
      line(0, .62f, 0, .82f, .13f, 0xEE6C7C);
      dot(0, .22f, .17f, DARK);
      smile(.42f);
      break;
    case 2:  // rabbit
      for (int s = -1; s <= 1; s += 2) {
        line(s * .38f, -.6f, s * .46f, -1.3f, .24f, WHITE);
        line(s * .38f, -.6f, s * .46f, -1.28f, .12f, PINK);
      }
      dot(0, .15f, .9f, WHITE);
      eyes(.35f, .02f, .15f);
      cheeks(.55f, .38f);
      dot(0, .3f, .1f, 0xEE6C7C);
      smile(.5f);
      break;
    case 3:  // bear
      for (int s = -1; s <= 1; s += 2) { dot(s * .72f, -.7f, .36f, 0x8A5A3A); dot(s * .72f, -.7f, .2f, 0xD9A882); }
      dot(0, 0, 1, 0x8A5A3A);
      eyes(.37f, -.16f, .14f);
      dot(0, .36f, .4f, 0xE3BC98);
      dot(0, .22f, .15f, DARK);
      smile(.45f);
      break;
    case 4:  // panda
      for (int s = -1; s <= 1; s += 2) dot(s * .74f, -.72f, .36f, DARK);
      dot(0, 0, 1, WHITE);
      for (int s = -1; s <= 1; s += 2) {
        line(s * .34f, -.2f, s * .46f, .06f, .24f, DARK);
        dot(s * .36f, -.1f, .13f, WHITE);
        dot(s * .36f, -.1f, .07f, DARK);
      }
      dot(0, .34f, .13f, DARK);
      smile(.54f);
      cheeks(.62f, .48f);
      break;
    case 5:  // frog
      for (int s = -1; s <= 1; s += 2) dot(s * .52f, -.72f, .4f, 0x5DB85A);
      line(-.25f, .1f, .25f, .1f, .82f, 0x5DB85A);
      for (int s = -1; s <= 1; s += 2) dot(s * .52f, -.74f, .28f, WHITE);
      eyes(.52f, -.72f, .17f);
      line(-.5f, .22f, -.25f, .42f, .05f, DARK);
      line(-.25f, .42f, .25f, .42f, .05f, DARK);
      line(.25f, .42f, .5f, .22f, .05f, DARK);
      cheeks(.74f, .2f);
      break;
    case 6:  // pig
      for (int s = -1; s <= 1; s += 2) triangle(s * .95f, -1.0f, s * .92f, -.2f, s * .2f, -.8f, 0xE87D9A);
      dot(0, 0, 1, 0xF7A8BC);
      eyes(.42f, -.2f, .14f);
      line(-.14f, .26f, .14f, .26f, .27f, 0xE87D9A);
      dot(-.16f, .26f, .09f, 0x9C3F5C);
      dot(.16f, .26f, .09f, 0x9C3F5C);
      smile(.62f);
      break;
    case 7:  // chick
      for (int i = -1; i <= 1; i++) line(0, -.85f, i * .22f, -1.2f, .08f, 0xF2A93B);
      dot(0, 0, 1, 0xFFD84D);
      eyes(.4f, -.14f, .15f);
      triangle(-.26f, .1f, .26f, .1f, 0, .46f, 0xF08A2C);
      cheeks(.64f, .24f);
      break;
    case 8:  // fox
      for (int s = -1; s <= 1; s += 2) {
        triangle(s * 1.0f, -1.25f, s * .95f, -.05f, s * .1f, -.8f, 0xE8702E);
        triangle(s * .92f, -1.05f, s * .88f, -.5f, s * .5f, -.85f, DARK);
      }
      dot(0, 0, .95f, 0xE8702E);
      for (int s = -1; s <= 1; s += 2) dot(s * .42f, .4f, .42f, WHITE);
      triangle(-.4f, .5f, .4f, .5f, 0, 1.05f, WHITE);
      eyes(.4f, -.12f, .14f);
      dot(0, .5f, .16f, DARK);
      break;
    default:  // owl
      for (int s = -1; s <= 1; s += 2) triangle(s * .9f, -1.15f, s * .95f, -.2f, s * .1f, -.85f, 0x7B5EA7);
      dot(0, 0, 1, 0x7B5EA7);
      for (int i = -1; i <= 1; i++) dot(i * .3f, .72f, .13f, 0xB49BD8);
      for (int s = -1; s <= 1; s += 2) dot(s * .4f, -.12f, .42f, 0xFFF3D6);
      eyes(.36f, -.12f, .23f);
      triangle(-.16f, .12f, .16f, .12f, 0, .46f, 0xF2A93B);
  }
}

static void drawPaw(int x, int y, float r, uint32_t c) {
  canvas.fillSmoothCircle(x, lroundf(y + .3f * r), lroundf(.48f * r), c);
  for (int i = 0; i < 4; i++) {
    float a = (-150 + i * 40) * PI / 180;
    canvas.fillSmoothCircle(lroundf(x + cosf(a) * .85f * r), lroundf(y + .3f * r + sinf(a) * .95f * r), lroundf(.21f * r), c);
  }
}

static void drawStar(int x, int y, float r, uint32_t c) {
  for (int i = 0; i < 5; i++) {
    float a = (-90 + i * 72) * PI / 180, b = 126 * PI / 180;  // each point is half of a kite
    canvas.fillTriangle(lroundf(x + cosf(a) * r), lroundf(y + sinf(a) * r),
                        lroundf(x + cosf(a + b) * r * .5f), lroundf(y + sinf(a + b) * r * .5f),
                        lroundf(x + cosf(a - b) * r * .5f), lroundf(y + sinf(a - b) * r * .5f), c);
  }
}

// ---------- Drawing ----------
static const int CARDS_Y = 74, CARD_GAP = 6;
static int cardSize() {
  int c = LEVEL_COLS[pairsLevel], r = LEVEL_ROWS[pairsLevel];
  return min((480 - (c + 1) * CARD_GAP) / c, (480 - CARDS_Y - (r + 1) * CARD_GAP) / r);
}
static void cardPlace(int i, int &x, int &y) {
  int c = LEVEL_COLS[pairsLevel], r = LEVEL_ROWS[pairsLevel], step = cardSize() + CARD_GAP;
  x = (480 - c * step + CARD_GAP) / 2 + i % c * step;
  y = CARDS_Y + (480 - CARDS_Y - r * step + CARD_GAP) / 2 + i / c * step;
}

static void drawCard(int i) {
  Card &c = cards[i];
  int x, y, size = cardSize(), w = size;
  cardPlace(i, x, y);
  bool face = c.faceUp;
  if (c.turnedAt) {  // narrow on edge halfway, then the other side comes
    float t = (millis() - c.turnedAt) / (float)TURN_MS;
    if (t >= 1) c.turnedAt = 0;
    else { w = max(6, (int)(size * fabsf(1 - 2 * t))); if (t < .5f) face = !face; }
  }
  if (c.turnedAt) uiDirty = true;  // next step
  canvas.fillRect(x, y, size, size, C_BG);
  canvas.fillSmoothRoundRect(x + (size - w) / 2, y, w, size, min(14, w / 2),
                             !face ? (uint32_t)0x2F6F86 : c.found ? (uint32_t)0x9FD9AE : (uint32_t)0xD5E6EE);
  if (c.turnedAt) return;
  if (face) drawAnimal(c.animal, x + size / 2, y + size / 2 + size / 20, size * .32f);
  else drawPaw(x + size / 2, y + size / 2, size * .25f, 0x6FAFC4);
}

static int drawnTries = -1;
static void drawPairsHeader() {
  drawnTries = tries;
  canvas.fillRect(210, 0, 150, 70, C_BG);
  const char *labels[] = {"Tries", "Best"};
  for (int i = 0; i < 2; i++) {
    uint32_t n = i ? bestTries[pairsLevel] : tries;
    text(FONT_TEXT, C_MUTED, middle_center, labels[i], 244 + i * 76, 22);
    text(FONT_TEXT, C_TEXT, middle_center, i && !n ? String("-") : String(n), 244 + i * 76, 50);
  }
}

static void showPart(int x, int y, int w, int h) {
  tft.setClipRect(x, y, w, h);
  canvas.pushSprite(0, 0);
  tft.clearClipRect();
}

// Redraws only the cards that change. False when the whole screen is needed.
static bool drawTurns() {
  if (pairsWhole) return false;
  for (int i = 0; i < cardCount(); i++) {
    if (!cards[i].turnedAt && !(cardsToDraw >> i & 1)) continue;
    int x, y;
    cardPlace(i, x, y);
    drawCard(i);
    showPart(x, y, cardSize(), cardSize());
  }
  cardsToDraw = 0;
  if (drawnTries != tries) { drawPairsHeader(); showPart(210, 0, 150, 70); }
  return true;
}

static void drawPairs() {
  pairsWhole = false;
  cardsToDraw = 0;
  titleBar("Animals");
  drawPairsHeader();
  button(366, 12, 98, 48, "Level " + String(pairsLevel + 1));
  for (int i = 0; i < cardCount(); i++) drawCard(i);
  if (!pairsWon) return;
  canvas.fillSmoothRoundRect(60, 140, 360, 256, 24, C_BG);
  text(FONT_TITLE, C_TEXT, middle_center, "Well done!", 240, 182);
  int stars = starsFor(pairsLevel, tries);
  for (int i = 0; i < 3; i++) drawStar(160 + i * 80, 246, 34, i < stars ? 0xFFD84D : C_KEY);
  text(FONT_TEXT, C_MUTED, middle_center, String(tries) + " tries", 240, 300);
  button(130, 324, 220, 54, pairsLevel < 2 ? "Next level" : "Play again", C_GREEN, C_WHITE);
}

static void tapPairs(int x, int y) {
  if (backTapped(x, y)) { openView(View::Apps); return; }
  if (in(x, y, 356, 0, 124, 70)) { pairsLevel = (pairsLevel + 1) % 3; dealCards(); return; }
  if (pairsWon) {
    if (millis() - pairsWonAt < 500 || !in(x, y, 130, 324, 220, 54)) return;
    if (pairsLevel < 2) pairsLevel++;
    dealCards();
    return;
  }
  for (int i = 0; i < cardCount(); i++) {
    int cx, cy;
    cardPlace(i, cx, cy);
    if (in(x, y, cx, cy, cardSize(), cardSize())) pickCard(i);
  }
}
