// "Brown card": English for children. How to say what somebody has, with a, some
// and any: sentences, "not" and questions. First the card with the pattern, then
// 8 tasks: 4 times the missing word, 4 times the whole sentence from words.
#pragma once

// ---------- Sentences ----------
enum Form : uint8_t { PLUS, MINUS, ASK, MIXED };
enum Amount : uint8_t { ONE, STUFF, MANY };  // a ball, honey, balls
enum class Pic : uint8_t { Ball, Friend, Star, Cat, Dog, Rabbit, Honey, Milk, Juice };
struct Thing { const char *word; Amount amount; Pic pic; };
static const Thing THINGS[] = {
    {"ball", ONE, Pic::Ball}, {"friend", ONE, Pic::Friend}, {"star", ONE, Pic::Star},
    {"cat", ONE, Pic::Cat}, {"dog", ONE, Pic::Dog}, {"rabbit", ONE, Pic::Rabbit},
    {"honey", STUFF, Pic::Honey}, {"milk", STUFF, Pic::Milk}, {"juice", STUFF, Pic::Juice},
    {"balls", MANY, Pic::Ball}, {"friends", MANY, Pic::Friend}, {"stars", MANY, Pic::Star},
    {"cats", MANY, Pic::Cat}, {"dogs", MANY, Pic::Dog}, {"rabbits", MANY, Pic::Rabbit}};
static const int THING_COUNT = sizeof THINGS / sizeof THINGS[0];
static const char *WHO[] = {"I", "You", "We", "They", "He", "She"};
static const int WHO_COUNT = 6;
static bool heOrShe(int who) { return who >= 4; }

struct Sentence {
  Form form;
  int who, thing;
  String words[4];  // "do not" counts as one
  int verb, helper, article;  // where these words are; -1 = none
  String text() const {
    String s;
    for (const String &w : words) s += (s.length() ? " " : "") + w;
    return s + (form == ASK ? "?" : ".");
  }
};

static Sentence makeSentence(Form form, int who, int thing) {
  const bool he = heOrShe(who);
  const Thing &t = THINGS[thing];
  const String article = t.amount == ONE ? "a" : form == PLUS ? "some" : "any";
  Sentence s;
  s.form = form;
  s.who = who;
  s.thing = thing;
  if (form == PLUS) {
    s.words[0] = WHO[who]; s.words[1] = he ? "has" : "have"; s.words[2] = article; s.words[3] = t.word;
    s.verb = 1; s.helper = -1; s.article = 2;
    return s;
  }
  // "have a" stays together, so that every sentence has four parts.
  String person = WHO[who];
  if (form == ASK && person != "I") person.toLowerCase();
  s.words[0] = form == ASK ? (he ? "Does" : "Do") : person;
  s.words[1] = form == ASK ? person : he ? "does not" : "do not";
  s.words[2] = "have " + article;
  s.words[3] = t.word;
  s.verb = -1; s.helper = form == ASK ? 0 : 1; s.article = 2;
  return s;
}

// ---------- Tasks ----------
static const int TASKS = 8, MOST_TILES = 6;
struct Task {
  Sentence s;
  int gap;       // the missing word; -1 = build the whole sentence
  int placed;    // words already in place, when building
  String tiles[MOST_TILES];
  int tileCount;
  uint8_t used;  // one bit per tile
};
static Task task;
static int brownStep = PLUS, taskNumber = 0, wrongTile = -1;
static bool brownPlaying = false, brownDone = false, taskSolved = false, taskMissed = false;
static bool goodTasks[TASKS];  // right without a wrong tap
static uint8_t brownStars[4] = {};
static uint32_t wrongAt = 0, solvedAt = 0, brownDoneAt = 0;
static String brownHint;

// Words that look possible in the place of word `i` but are wrong there. "some" in a
// question is left out: "Do you have some milk?" is good English too.
static int wrongWords(const Sentence &s, int i, String out[2]) {
  int n = 0;
  if (i == s.verb) out[n++] = s.words[i] == "has" ? "have" : "has";
  else if (i == s.helper) {
    if (s.form == ASK) out[n++] = s.words[i] == "Does" ? "Do" : "Does";
    else out[n++] = s.words[i] == "does not" ? "do not" : "does not";
  } else if (i == s.article) {
    const String have = s.form == PLUS ? "" : "have ";
    for (const char *a : {"a", "some", "any"})
      if (s.words[i] != have + a && !(s.form == ASK && !strcmp(a, "some"))) out[n++] = have + a;
  }
  return n;
}

static Task makeTask(const Sentence &s, bool build) {
  Task t;
  t.s = s;
  t.placed = t.tileCount = t.used = 0;
  t.gap = -1;
  const int first = s.form == PLUS ? s.verb : s.helper;  // the two words to learn
  String wrong[2];
  if (build) {
    for (const String &w : s.words) t.tiles[t.tileCount++] = w;
    for (int i : {first, s.article}) {
      int n = wrongWords(s, i, wrong);
      t.tiles[t.tileCount++] = wrong[random(n)];
    }
  } else {
    t.gap = random(2) ? first : s.article;
    t.tiles[t.tileCount++] = s.words[t.gap];
    int n = wrongWords(s, t.gap, wrong);
    for (int i = 0; i < n; i++) t.tiles[t.tileCount++] = wrong[i];
  }
  for (int i = t.tileCount - 1; i > 0; i--) std::swap(t.tiles[i], t.tiles[random(i + 1)]);
  return t;
}

static void nextTask() {
  Form form = brownStep == MIXED ? (Form)((taskNumber + 1) % 3) : (Form)brownStep;
  int who, thing;
  do who = random(3) ? random(WHO_COUNT) : 4 + random(2);  // he and she are the hard ones
  while (form == ASK && who == 0);                         // no "Do I have"
  // One, stuff and many come equally often; never the same picture twice in a row.
  Amount amount = (Amount)random(3);
  do thing = random(THING_COUNT);
  while (THINGS[thing].amount != amount || THINGS[thing].pic == THINGS[task.s.thing].pic);
  task = makeTask(makeSentence(form, who, thing), taskNumber >= TASKS / 2);
  wrongTile = -1;
  taskSolved = taskMissed = false;
  brownHint = "";
  uiDirty = true;
}

static void startTasks() {
  taskNumber = 0;
  memset(goodTasks, 0, sizeof goodTasks);
  brownPlaying = true;
  brownDone = false;
  nextTask();
}

static int goodCount() {
  int n = 0;
  for (bool g : goodTasks) n += g;
  return n;
}
static int brownStarsFor(int good) { return good >= 7 ? 3 : good >= 5 ? 2 : 1; }

static void finishTasks() {
  brownDone = uiDirty = true;
  brownDoneAt = millis();
  int stars = brownStarsFor(goodCount());
  if (stars <= brownStars[brownStep]) return;
  brownStars[brownStep] = stars;
  Preferences p;
  if (p.begin(GAME_STORE, false)) p.putUChar(("brown" + String(brownStep)).c_str(), stars);
  p.end();
}

static void afterTask() {
  if (++taskNumber >= TASKS) { taskNumber = TASKS; finishTasks(); }
  else nextTask();
}

// The rule behind the word that belongs in place `i`.
static String hintFor(const Sentence &s, int i) {
  const String who = heOrShe(s.who) ? "he, she: " : s.form == ASK ? "you, we, they: " : "I, you, we, they: ";
  if (i == s.verb || i == s.helper) {
    return who + s.words[i];
  }
  if (i == s.article) {
    const Thing &t = THINGS[s.thing];
    if (t.amount == ONE) return String("one ") + t.word + ": a";
    return s.form == PLUS ? "sentence with + : some" : s.form == MINUS ? "sentence with not: any" : "question: any";
  }
  return s.form == ASK ? "A question starts with Do or Does" : "Who? Start with I, you, he, she...";
}

static void pickTile(int i) {
  if (taskSolved || (task.used >> i & 1)) return;
  int place = task.gap >= 0 ? task.gap : task.placed;
  uiDirty = true;
  if (task.tiles[i] != task.s.words[place]) {
    wrongTile = i;
    wrongAt = millis();
    taskMissed = true;
    brownHint = place == 3 ? "Now the thing in the picture" : hintFor(task.s, place);
    return;
  }
  wrongTile = -1;
  brownHint = "";
  task.used |= 1 << i;
  if (task.gap < 0 && ++task.placed < 4) return;
  taskSolved = true;
  solvedAt = millis();
  goodTasks[taskNumber] = !taskMissed;
}

// Called from loop(): what happens after a pause.
static void updateBrownCard() {
  if (view != View::BrownCard || !brownPlaying || brownDone) return;
  if (wrongTile >= 0 && millis() - wrongAt > 700) { wrongTile = -1; uiDirty = true; }
  if (taskSolved && millis() - solvedAt > 2200) afterTask();  // time to read the sentence
}

static void openBrownCard() {
  static bool loaded = false;
  if (!loaded) {
    Preferences p;
    if (p.begin(GAME_STORE, true))
      for (int i = 0; i < 4; i++) brownStars[i] = p.getUChar(("brown" + String(i)).c_str(), 0);
    p.end();
    loaded = true;
  }
  brownPlaying = false;
  openView(View::BrownCard);
}

// ---------- Pictures ----------
// A plain number would be taken for a 16-bit colour.
static constexpr uint32_t rgb(uint32_t c) { return c; }
static const uint32_t C_BROWN = 0x6B4A32, C_CREAM = 0xF1DFC8, C_COCOA = 0x3A2618, C_KEYWORD = 0xFFD07A;

static void drawPic(Pic pic, int x, int y, float r, int variant = 0) {
  auto px = [&](float v) { return (int)lroundf(v * r); };
  auto box = [&](float x1, float y1, float w, float h, float round, uint32_t c) {
    canvas.fillSmoothRoundRect(x + px(x1), y + px(y1), px(w), px(h), px(round), c);
  };
  switch (pic) {
    case Pic::Cat:    drawAnimal(0, x, y + px(.1f), r * .8f); break;
    case Pic::Dog:    drawAnimal(1, x, y, r * .85f); break;
    case Pic::Rabbit: drawAnimal(2, x, y + px(.2f), r * .78f); break;
    case Pic::Star:   drawStar(x, y + px(.05f), r, 0xFFD84D); break;
    case Pic::Ball: {
      const uint32_t colors[] = {0xE5484D, 0x3E8EDE, 0x46A758};
      canvas.fillSmoothCircle(x, y, px(.95f), colors[variant % 3]);
      canvas.fillSmoothCircle(x, y, px(.36f), rgb(0xFFFFFF));
      for (int i = 0; i < 5; i++) {
        float a = (-90 + i * 72) * PI / 180;
        canvas.drawWideLine(x + px(cosf(a) * .36f), y + px(sinf(a) * .36f), x + px(cosf(a) * .88f), y + px(sinf(a) * .88f),
                            max(1.0f, .06f * r), rgb(0xFFFFFF));
      }
      break;
    }
    case Pic::Friend: {  // a child's face
      const uint32_t hair[] = {0x7A4B2A, 0xE0A63A, 0x2E2623}, skin = 0xF7CFA9, dark = 0x2A2430;
      const uint32_t h = hair[variant % 3];
      canvas.fillSmoothCircle(x, y - px(.12f), px(.95f), h);
      if (variant % 3 != 2) for (int s = -1; s <= 1; s += 2) canvas.fillSmoothCircle(x + s * px(.86f), y + px(.42f), px(.28f), h);
      canvas.fillSmoothCircle(x, y + px(.12f), px(.78f), skin);
      for (int s = -1; s <= 1; s += 2) {
        canvas.fillSmoothCircle(x + s * px(.3f), y + px(.05f), max(2, px(.1f)), dark);
        canvas.fillSmoothCircle(x + s * px(.48f), y + px(.32f), px(.13f), rgb(0xF59AB0));
        canvas.drawWideLine(x, y + px(.52f), x + s * px(.22f), y + px(.42f), max(1.0f, .05f * r), dark);
      }
      break;
    }
    case Pic::Honey:
      box(-.72f, -.55f, 1.44f, 1.5f, .35f, 0xF2A51F);
      box(-.6f, -.9f, 1.2f, .36f, .12f, 0xB5532A);
      box(-.5f, -.1f, 1.0f, .62f, .12f, 0xFFF3D6);
      canvas.fillSmoothCircle(x, y + px(.21f), px(.2f), rgb(0xF2A51F));
      break;
    case Pic::Milk:
      box(-.5f, -.45f, 1.0f, 1.4f, .22f, 0xF4F8FB);
      box(-.27f, -.95f, .54f, .7f, .1f, 0xF4F8FB);
      box(-.33f, -1.0f, .66f, .24f, .08f, 0x3E8EDE);
      box(-.5f, .1f, 1.0f, .45f, .02f, 0x9CCBF2);
      break;
    case Pic::Juice:
      canvas.drawWideLine(x + px(.1f), y + px(.3f), x + px(.45f), y - px(1.0f), max(1.5f, .07f * r), rgb(0xE5484D));
      box(-.6f, -.6f, 1.2f, 1.55f, .16f, 0xCFE3EC);
      box(-.5f, -.3f, 1.0f, 1.16f, .12f, 0xFF9B2F);
      canvas.fillSmoothCircle(x - px(.5f), y - px(.55f), px(.34f), rgb(0xF47B20));
      canvas.fillSmoothCircle(x - px(.5f), y - px(.55f), px(.25f), rgb(0xFFC56B));
  }
}

// One thing or three; crossed out when somebody does not have it.
static void drawThing(int thing, Form form, int x, int y, float r) {
  const Thing &t = THINGS[thing];
  float half = r;
  if (t.amount == MANY) {
    half = r * 2;
    for (int i = -1; i <= 1; i++) drawPic(t.pic, x + lroundf(i * r * 1.35f), y, r * .62f, i + 1);
  } else drawPic(t.pic, x, y, r);
  if (form != MINUS) return;
  for (int s = -1; s <= 1; s += 2)
    canvas.drawWideLine(x - lroundf(half), y - s * lroundf(r * .95f), x + lroundf(half), y + s * lroundf(r * .95f), max(2.0f, r * .07f), rgb(0xFF5A5A));
}

static void drawForm(Form form, int x, int y) {
  const uint32_t c = form == PLUS ? C_GREEN : form == MINUS ? C_RED : (uint32_t)0x3E7CC4;
  canvas.fillSmoothCircle(x, y, 26, c);
  if (form == ASK) { text(FONT_TITLE, C_WHITE, middle_center, "?", x, y + 1); return; }
  canvas.fillSmoothRoundRect(x - 13, y - 3, 26, 6, 2, C_WHITE);
  if (form == PLUS) canvas.fillSmoothRoundRect(x - 3, y - 13, 6, 26, 2, C_WHITE);
}

// ---------- The card ----------
static int wordWidth(const String &s) { canvas.loadFont(FONT_WORD); return canvas.textWidth(s); }

// The words that make the pattern are yellow, the rest is white.
static void patternText(const String &s, int x, int y) {
  static const char *KEYS[] = {"a", "some", "any", "have", "has", "do", "does", "not"};
  const int space = wordWidth("a a") - 2 * wordWidth("a");
  for (int i = 0; i < (int)s.length();) {
    int end = s.indexOf(' ', i);
    if (end < 0) end = s.length();
    String w = s.substring(i, end), low = w;
    low.toLowerCase();
    bool key = false;
    for (const char *k : KEYS) key |= low == k;
    text(FONT_WORD, key ? C_KEYWORD : C_WHITE, middle_left, w, x, y);
    x += wordWidth(w) + space;
    i = end + 1;
  }
}

struct Example { Form form; uint8_t who, thing; };
static const Example EXAMPLES[4][3] = {  // who: 0 I, 1 you, 3 they, 4 he; thing: 0 ball, 1 friend, 6 honey, 10 friends
    {{PLUS, 0, 0}, {PLUS, 0, 6}, {PLUS, 4, 10}},
    {{MINUS, 4, 1}, {MINUS, 4, 6}, {MINUS, 0, 10}},
    {{ASK, 1, 0}, {ASK, 4, 6}, {ASK, 3, 10}},
    {{PLUS, 0, 6}, {MINUS, 0, 6}, {ASK, 1, 6}}};
static const char *RULES[4][2] = {
    {"I, you, we, they:  have", "he, she:  has"},
    {"I, you, we, they:  do not have", "he, she:  does not have"},
    {"you, we, they:  Do ... have?", "he, she:  Does ... have?"},
    {"with + :  some", "with not and ? :  any"}};
static const int TAB_W = 106, TAB_STEP = 114, CARD_TEXT_X = 80;

static void drawLesson() {
  titleBar("Brown card");
  const char *tabs[] = {"+", "-", "?", "Mix"};
  for (int i = 0; i < 4; i++) {
    int x = 16 + i * TAB_STEP;
    canvas.fillSmoothRoundRect(x, 72, TAB_W, 56, 14, i == brownStep ? C_BROWN : C_KEY);
    text(FONT_WORD, i == brownStep ? C_WHITE : C_MUTED, middle_center, tabs[i], x + TAB_W / 2, 90);
    for (int k = 0; k < 3; k++) drawStar(x + TAB_W / 2 - 20 + k * 20, 115, 8, k < brownStars[i] ? 0xFFD84D : 0x4A5866);
  }
  canvas.fillSmoothRoundRect(8, 136, 464, 268, 22, C_BROWN);
  for (int i = 0; i < 3; i++) {
    const Example &e = EXAMPLES[brownStep][i];
    int y = 170 + i * 58;
    drawThing(e.thing, e.form, 44, y, THINGS[e.thing].amount == MANY ? 15 : 22);
    patternText(makeSentence(e.form, e.who, e.thing).text(), CARD_TEXT_X, y);
  }
  canvas.drawFastHLine(28, 322, 424, rgb(0x8D6A4E));
  for (int i = 0; i < 2; i++) text(FONT_TEXT, C_CREAM, middle_left, RULES[brownStep][i], 28, 346 + i * 32);
  canvas.fillSmoothRoundRect(110, 414, 260, 56, 14, C_GREEN);
  text(FONT_WORD, C_WHITE, middle_center, "Play", 240, 442);
}

// ---------- Playing ----------
static const int TILE_ROW = 60, TILES_Y = 298;
struct TilePlace { int x, y, w; };

// Rows of tiles, each row in the middle. Returns how many rows there are.
static int placeTiles(TilePlace out[MOST_TILES]) {
  int row = 0, first = 0, x = 0;
  auto center = [&](int end) { for (int i = first; i < end; i++) out[i].x += (480 - (x - 12)) / 2; };
  for (int i = 0; i < task.tileCount; i++) {
    int w = max(72, wordWidth(task.tiles[i]) + 32);
    if (x + w > 456) { center(i); first = i; x = 0; row++; }
    out[i] = {x, TILES_Y + row * TILE_ROW, w};
    x += w + 12;
  }
  center(task.tileCount);
  return row + 1;
}

// The sentence so far; a missing word is an empty box.
static void drawSentence() {
  const String end = task.s.form == ASK ? "?" : ".";
  const int space = 7;
  int box = 60, total = 0;
  if (task.gap >= 0) for (int i = 0; i < task.tileCount; i++) box = max(box, wordWidth(task.tiles[i]) + 12);
  auto shown = [&](int i) { return taskSolved || (task.gap >= 0 ? i != task.gap : i < task.placed); };
  const int parts = task.gap >= 0 || taskSolved ? 4 : task.placed + 1;
  for (int i = 0; i < parts; i++) total += (i ? space : 0) + (shown(i) ? wordWidth(task.s.words[i]) : box);
  if (parts == 4) total += wordWidth(end);
  int x = 240 - total / 2;
  const int y = 228;
  for (int i = 0; i < parts; i++) {
    if (shown(i)) {
      bool learned = taskSolved && i != 3 && task.s.words[i] != WHO[task.s.who] && !(task.s.form == ASK && i == 1);
      text(FONT_WORD, learned ? C_KEYWORD : C_WHITE, middle_left, task.s.words[i], x, y);
      x += wordWidth(task.s.words[i]);
    } else {
      canvas.fillSmoothRoundRect(x, y - 20, box, 40, 8, rgb(0x8D6A4E));
      x += box;
    }
    x += space;
  }
  if (parts == 4) text(FONT_WORD, C_WHITE, middle_left, end, x - space, y);
}

static void drawTask() {
  titleBar("");
  for (int i = 0; i < TASKS; i++) {
    bool past = i < taskNumber || (i == taskNumber && taskSolved);
    canvas.fillSmoothCircle(130 + i * 40, 36, i == taskNumber ? 11 : 8, past ? (goodTasks[i] ? C_GREEN : C_WARM) : i == taskNumber ? C_TEXT : C_KEY);
  }
  drawForm(task.s.form, 62, 126);
  drawThing(task.s.thing, task.s.form, 240, 126, 46);
  canvas.fillSmoothRoundRect(8, 190, 464, 76, 20, C_BROWN);
  drawSentence();
  if (taskSolved) {
    text(FONT_TITLE, 0x5FD08F, middle_center, taskMissed ? "Right!" : "Great!", 240, 340);
    return;
  }
  text(FONT_TEXT, brownHint.length() ? C_WARM : C_MUTED, middle_center,
       brownHint.length() ? brownHint : String(task.gap >= 0 ? "Which word is missing?" : "Tap the words in order"), 240, 282);
  TilePlace at[MOST_TILES];
  placeTiles(at);
  for (int i = 0; i < task.tileCount; i++) {
    if (task.used >> i & 1) continue;
    canvas.fillSmoothRoundRect(at[i].x, at[i].y, at[i].w, 50, 12, i == wrongTile ? C_RED : C_CREAM);
    text(FONT_WORD, i == wrongTile ? C_WHITE : C_COCOA, middle_center, task.tiles[i], at[i].x + at[i].w / 2, at[i].y + 25);
  }
}

static void drawBrownDone() {
  titleBar("Brown card");
  canvas.fillSmoothRoundRect(40, 96, 400, 344, 24, C_BROWN);
  text(FONT_TITLE, C_WHITE, middle_center, "Well done!", 240, 146);
  int good = goodCount(), stars = brownStarsFor(good);
  for (int i = 0; i < 3; i++) drawStar(150 + i * 90, 222, 38, i < stars ? 0xFFD84D : 0x8D6A4E);
  text(FONT_TEXT, C_CREAM, middle_center, String(good) + " of " + String(TASKS) + " right the first time", 240, 292);
  button(110, 320, 260, 48, brownStep < MIXED ? "Next card" : "Play again", C_GREEN, C_WHITE);
  button(110, 378, 260, 48, brownStep < MIXED ? "Play again" : "Show the card", 0x8D6A4E, C_WHITE);
}

static void drawBrownCard() {
  if (!brownPlaying) drawLesson();
  else if (brownDone) drawBrownDone();
  else drawTask();
}

static void tapBrownCard(int x, int y) {
  if (backTapped(x, y)) {
    if (brownPlaying) brownPlaying = false;
    else openView(View::Apps);
    return;
  }
  if (!brownPlaying) {
    if (y >= 66 && y < 132 && x >= 16) brownStep = min(3, (x - 16) / TAB_STEP);
    else if (y >= 408) startTasks();
  } else if (brownDone) {
    if (millis() - brownDoneAt < 500 || x < 110 || x >= 370) return;
    bool upper = y >= 320 && y < 372, lower = y >= 374 && y < 430;
    if (upper && brownStep < MIXED) { brownStep++; brownPlaying = false; }
    else if (upper || (lower && brownStep < MIXED)) startTasks();
    else if (lower) brownPlaying = false;
  } else if (taskSolved) {
    if (millis() - solvedAt > 500) afterTask();
  } else {
    TilePlace at[MOST_TILES];
    placeTiles(at);
    for (int i = 0; i < task.tileCount; i++)
      if (in(x, y, at[i].x - 4, at[i].y - 4, at[i].w + 8, 58)) { pickTile(i); return; }
  }
}

static void iconBrownCard(int x, int y) {
  canvas.fillSmoothRoundRect(x - 42, y - 28, 84, 60, 12, C_BROWN);
  text(FONT_WORD, C_WHITE, middle_center, "a", x - 20, y);
  text(FONT_WORD, C_KEYWORD, middle_center, "any", x + 14, y + 2);
}
