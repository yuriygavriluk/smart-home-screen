// "City Drive": a 3D city seen from behind a car, with traffic, police and
// missions. Left alone, the car drives itself. The picture is worked out at 240x240 and shown doubled.
#pragma once
#pragma GCC push_options
#pragma GCC optimize("O2")

// ---------- The city ----------
// One unit is a car lane. Every 8 units there is a road 2 wide, in both
// directions; the 6x6 between roads holds four buildings, or a park.
static const float CITY = 8, LANE = .45f;
struct Color3 { uint8_t r, g, b; };
static uint32_t cityHash(int x, int y) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
static bool isPark(int bx, int by) { return cityHash(bx, by) % 5 == 0; }
// Height of the building on a square; 0 = road or park.
static float buildingAt(int x, int y, uint32_t *look = nullptr) {
  int u = x & 7, v = y & 7;
  if (u < 2 || v < 2 || isPark(x >> 3, y >> 3)) return 0;
  uint32_t h = cityHash((x >> 3) * 2 + (u > 4) + 1000, (y >> 3) * 2 + (v > 4));
  if (look) *look = h;
  return 1.2f + (h % 100) * (h % 7 ? .022f : .05f);
}
static bool blocked(float x, float y) {
  const float r = .13f;
  for (int i = 0; i < 4; i++)
    if (buildingAt(floorf(x + (i & 1 ? r : -r)), floorf(y + (i & 2 ? r : -r))) > 0) return true;
  return false;
}
static float roadNear(float v) { return floorf((v - 1) / CITY + .5f) * CITY + 1; }  // middle of the nearest road

// Directions: 0 = +x, 1 = +y, 2 = -x, 3 = -y. Cars keep to the right.
static const int DX[] = {1, 0, -1, 0}, DY[] = {0, 1, 0, -1};
static float laneShiftX(int d) { return -DY[d] * LANE; }
static float laneShiftY(int d) { return DX[d] * LANE; }
static float turnTo(float from, float to) {  // the short way round
  float d = fmodf(to - from, 2 * PI);
  return d > PI ? d - 2 * PI : d < -PI ? d + 2 * PI : d;
}

// ---------- The game ----------
struct Traffic { float x, y; int dir; uint32_t color; float stopped; };
struct Cop { float trail; bool on; };
static const int TRAFFIC = 9, COPS = 3, TRAIL = 128;
static Traffic traffic[TRAFFIC];
static Cop cops[COPS];
static struct { float x, y; } trail[TRAIL];  // where the player drove; the police follow it
static float trailLength = 0;
enum class DriveGame { Title, Drive, Wasted, Busted };
static DriveGame driveState = DriveGame::Title;
static float carX, carY, carA, camA, carV, steer, health, wantedFor, caughtFor, shake, stuckFor, crashPause;
static float markX, markY, bannerFor, stateFor;
static int autoDir, autoNext, wanted, missions;
static bool autoChosen, blinkOn;
static long money, bannerMoney;
static uint32_t driveFrameAt = 0, driveTouchAt = 0, drivePlayerAt = 0;
static int driveTouchX = 0;
static const float TRAIL_STEP = .2f;
static const uint32_t CAR_COLORS[] = {0x2F6FB5, 0xE0E4E8, 0xD9A520, 0x3B3F46, 0x3A8F5C, 0x8E3B8A};

static void placeTraffic(Traffic &t, bool anywhere) {
  float ahead = anywhere ? random(3, 14) : random(9, 14), side = random(-1, 2) * CITY;
  float x = carX + cosf(carA) * ahead - sinf(carA) * side, y = carY + sinf(carA) * ahead + cosf(carA) * side;
  t.dir = random(4);
  if (t.dir % 2) x = roadNear(x) + laneShiftX(t.dir); else y = roadNear(y) + laneShiftY(t.dir);
  t.x = x; t.y = y;
  t.color = CAR_COLORS[random(6)];
  t.stopped = 0;
}

static void placeMark() {  // on a road, one to three blocks away
  int d = random(4);
  do {
    markX = roadNear(carX) + random(-2, 3) * CITY;
    markY = roadNear(carY) + random(-2, 3) * CITY;
    if (d % 2) { markX += laneShiftX(d); markY += CITY / 2; } else { markY += laneShiftY(d); markX += CITY / 2; }
  } while (fabsf(markX - carX) + fabsf(markY - carY) < 9);
}

static void putCarOnRoad() {
  int d = autoDir;
  if (d % 2) carX = roadNear(carX) + laneShiftX(d); else carY = roadNear(carY) + laneShiftY(d);
  if (blocked(carX, carY)) { carX = roadNear(carX) + laneShiftX(d); carY = roadNear(carY) + laneShiftY(d); }
  carA = camA = d * PI / 2;
  carV = stuckFor = steer = crashPause = 0;
  trailLength = 0;
  for (auto &t : trail) t = {carX, carY};
  for (Cop &c : cops) c.on = false;
}

static void startDriving() {
  driveState = DriveGame::Drive;
  health = 100;
  wanted = 0;
  wantedFor = caughtFor = shake = stateFor = bannerFor = 0;
  autoChosen = false;
  putCarOnRoad();
  for (Traffic &t : traffic) placeTraffic(t, true);
  placeMark();
}

static void newCity() {
  carX = 321 + random(20) * CITY;
  carY = 325 + random(20) * CITY;
  autoDir = 1;
  money = missions = 0;
  startDriving();
}

static void addWanted() { wanted = min(5, wanted + 1); wantedFor = 0; }

static void crash(float damage) {
  if (carV > 1.2f) { health -= damage; shake = .4f; }
  if (health > 0) return;
  driveState = DriveGame::Wasted;
  stateFor = 0;
  money -= money / 10;
}

// Where the car should drive when nobody steers. Returns the wanted steering.
static float autopilot(float &speed) {
  const bool alongY = autoDir % 2;
  float along = alongY ? carY : carX, sign = alongY ? DY[autoDir] : DX[autoDir];
  float cross = roadNear(along), toCross = (cross - along) * sign;
  if (toCross > 2 || toCross < -2) autoChosen = false;
  if (!autoChosen && toCross > -.5f && toCross < 3.9f) {
    autoChosen = true;  // never back; mostly towards the mission
    int bestDir = autoDir;
    float bestScore = -1e9f;
    for (int turn = -1; turn <= 1; turn++) {
      int d = (autoDir + turn + 4) % 4;
      float score = DX[d] * constrain(markX - carX, -9.f, 9.f) + DY[d] * constrain(markY - carY, -9.f, 9.f) + random(40) * .1f;
      if (score > bestScore) { bestScore = score; bestDir = d; }
    }
    autoNext = bestDir;
  }
  if (autoChosen && autoNext != autoDir) {
    float shift = alongY ? laneShiftY(autoNext) : laneShiftX(autoNext);
    float toTurn = toCross + shift * sign;
    if (toTurn < 2.2f) speed = min(speed, 2.0f);
    if (toTurn < .55f) autoDir = autoNext;
  }
  const int d = autoDir;
  float laneX = roadNear(carX) + laneShiftX(d), laneY = roadNear(carY) + laneShiftY(d);
  for (const Traffic &t : traffic) {  // overtake
    float dx = t.x - carX, dy = t.y - carY, ahead = dx * DX[d] + dy * DY[d], side = -dx * DY[d] + dy * DX[d];
    if (t.dir != d || ahead < -.3f || ahead > 2.2f || fabsf(side) > 1) continue;
    laneX -= 2 * laneShiftX(d);
    laneY -= 2 * laneShiftY(d);
    break;
  }
  float aimX = d % 2 ? laneX : carX + DX[d] * 1.1f, aimY = d % 2 ? carY + DY[d] * 1.1f : laneY;
  float turn = turnTo(carA, atan2f(aimY - carY, aimX - carX));
  if (fabsf(turn) > .6f) speed = min(speed, 1.8f);
  return constrain(turn * 3, -1.f, 1.f);
}

static bool nobodySteers() { return !drivePlayerAt || millis() - drivePlayerAt > 6000; }

static void stepDrive(float dt) {
  stateFor += dt;
  if (driveState == DriveGame::Title) return;
  if (driveState != DriveGame::Drive) {
    if (stateFor > 3.5f) startDriving();
    return;
  }
  bannerFor = max(0.f, bannerFor - dt);
  shake = max(0.f, shake - dt);
  crashPause = max(0.f, crashPause - dt);
  health = min(100.f, health + dt * 1.5f);

  // The player's car.
  float speed = 4.2f, want = 0;
  bool touched = millis() - driveTouchAt < 160;
  if (nobodySteers()) want = autopilot(speed);
  else {
    if (touched && driveTouchX < 190) want = -1;
    else if (touched && driveTouchX > 290) want = 1;
    else if (touched) speed = -1.2f;  // the middle brakes and backs up
    autoDir = ((int)lroundf(carA / (PI / 2)) % 4 + 4) % 4;
    autoChosen = false;
  }
  steer += constrain(want - steer, -6 * dt, 6 * dt);
  carV += constrain(speed - carV, -6 * dt, 2.4f * dt);
  carA += steer * 2.6f * constrain(carV / 1.8f, -1.f, 1.f) * dt;
  camA += turnTo(camA, carA) * min(1.f, 5 * dt);
  float nx = carX + cosf(carA) * carV * dt, ny = carY + sinf(carA) * carV * dt;
  bool hit = false;
  if (blocked(nx, carY)) { hit = true; nx = carX; }
  if (blocked(nx, ny)) { hit = true; ny = carY; }
  float moved = hypotf(nx - carX, ny - carY);
  carX = nx; carY = ny;
  if (hit) { if (carV > 2.4f) crash(8); carV = min(carV, 1.f); }
  stuckFor = moved < .2f * dt ? stuckFor + dt : 0;
  if (stuckFor > 3 && nobodySteers()) putCarOnRoad();
  trailLength += moved;
  while (moved > 0 && hypotf(carX - trail[0].x, carY - trail[0].y) > TRAIL_STEP) {
    memmove(trail + 1, trail, sizeof trail - sizeof trail[0]);
    float dx = carX - trail[1].x, dy = carY - trail[1].y, l = hypotf(dx, dy);
    trail[0] = {trail[1].x + dx / l * TRAIL_STEP, trail[1].y + dy / l * TRAIL_STEP};
    for (Cop &c : cops) c.trail += 1;  // the trail grew at its front
  }

  // Other cars.
  for (Traffic &t : traffic) {
    float dx = t.x - carX, dy = t.y - carY;
    if (hypotf(dx, dy) > 17) placeTraffic(t, false);
    if (t.stopped > 0) { t.stopped -= dt; }
    else {
      float step = 1.5f * dt;
      bool alongY = t.dir % 2;
      float along = alongY ? t.y : t.x, sign = alongY ? DY[t.dir] : DX[t.dir];
      int next = random(10) < 6 ? t.dir : (t.dir + (random(2) ? 1 : 3)) % 4;
      float at = roadNear(along) + (alongY ? laneShiftY(next) : laneShiftX(next));
      float before = (at - along) * sign;
      if (next != t.dir && before > 0 && before <= step) {
        (alongY ? t.y : t.x) = at;
        (alongY ? t.x : t.y) = roadNear(alongY ? t.x : t.y) + (alongY ? laneShiftX(t.dir) : laneShiftY(t.dir));
        t.dir = next;
      }
      t.x += DX[t.dir] * step;
      t.y += DY[t.dir] * step;
    }
    if (crashPause > 0 || hypotf(t.x - carX, t.y - carY) > .36f) continue;
    crash(12);
    addWanted();
    carV *= -.35f;
    t.stopped = 2.5f;
    crashPause = .8f;
  }

  // The police.
  wantedFor += dt;
  if (wanted && wantedFor > 16) { wanted--; wantedFor = 0; }
  float nearest = 99;
  for (int i = 0; i < COPS; i++) {
    Cop &c = cops[i];
    if (i >= wanted) { c.on = false; continue; }
    if (!c.on) {
      if (trailLength < 6 + i * 2) continue;
      c.on = true;
      c.trail = (5 + i * 2) / TRAIL_STEP;
    }
    float gap = (1.0f + i * .8f) / TRAIL_STEP;  // they catch up, then stay behind
    if (carV < 1) gap = (.45f + i * .5f) / TRAIL_STEP;
    float v = c.trail > 20 ? 5.f : 3.6f;
    c.trail = max(gap, c.trail - v / TRAIL_STEP * dt);
    c.trail = min(c.trail, TRAIL - 2.f);
    nearest = min(nearest, c.trail * TRAIL_STEP);
  }
  caughtFor = nearest < 1 && fabsf(carV) < .8f ? caughtFor + dt : 0;
  if (caughtFor > 2) { driveState = DriveGame::Busted; stateFor = 0; money -= money / 10; }

  // The mission: drive into the yellow light.
  if (hypotf(markX - carX, markY - carY) < .7f) {
    missions++;
    bannerMoney = missions % 3 ? 500 : 2500;
    money += bannerMoney;
    bannerFor = missions % 3 ? 2.5f : 4;
    if (missions % 2) { addWanted(); addWanted(); }
    placeMark();
  }
}

// ---------- The picture ----------
static const int HALF = 240, HORIZON = 104, MOST_WALLS = 3;
static const float VIEW = 160, CAM_UP = .5f, CAM_BACK = 1.05f;  // VIEW: pixels for one unit at distance 1
struct Wall { int16_t top, bottom; uint16_t wall, lit, dark; int32_t up, upStep; uint8_t across, seed; };
struct DriveBuffers { Wall walls[HALF][MOST_WALLS]; uint8_t count[HALF]; float nearest[HALF]; uint16_t line[2][480]; };
static DriveBuffers *gb = nullptr;
static float camX, camY, camCos, camSin;

static uint16_t mixed(Color3 a, Color3 b, float t) {  // towards b, as the canvas stores it
  t = constrain(t, 0.f, 1.f);
  uint8_t r = a.r + (b.r - a.r) * t, g = a.g + (b.g - a.g) * t, bl = a.b + (b.b - a.b) * t;
  return __builtin_bswap16((r & 0xF8) << 8 | (g & 0xFC) << 3 | bl >> 3);
}
static const Color3 HAZE = {238, 150, 104};

static void castWalls() {
  static const Color3 PAINT[] = {{196, 150, 120}, {150, 120, 130}, {210, 180, 150}, {120, 125, 150}, {176, 110, 96}, {140, 150, 150}};
  for (int c = 0; c < HALF; c++) {
    float k = (c - HALF / 2 + .5f) / VIEW, rx = camCos - camSin * k, ry = camSin + camCos * k;
    int x = floorf(camX), y = floorf(camY), sx = rx < 0 ? -1 : 1, sy = ry < 0 ? -1 : 1;
    float ddx = fabsf(rx) < 1e-5f ? 1e6f : fabsf(1 / rx), ddy = fabsf(ry) < 1e-5f ? 1e6f : fabsf(1 / ry);
    float tx = (sx < 0 ? camX - x : x + 1 - camX) * ddx, ty = (sy < 0 ? camY - y : y + 1 - camY) * ddy;
    int n = 0, top = 9999;
    gb->nearest[c] = 1e6f;
    for (int i = 0; i < 44 && n < MOST_WALLS; i++) {
      bool side = tx < ty;
      float d;
      if (side) { d = tx; tx += ddx; x += sx; } else { d = ty; ty += ddy; y += sy; }
      uint32_t look = 0;
      float h = buildingAt(x, y, &look);
      if (h <= 0 || d < .05f) continue;
      if (!n) gb->nearest[c] = d;
      int t = HORIZON - (int)((h - CAM_UP) * VIEW / d);
      if (t >= top) continue;
      top = t;
      Wall &w = gb->walls[c][n++];
      float fog = min(.85f, d / 30), at = side ? camY + d * ry : camX + d * rx;
      Color3 p = PAINT[look % 6], dark = {(uint8_t)(p.r * .62f), (uint8_t)(p.g * .6f), (uint8_t)(p.b * .7f)};
      w.top = max(t, -1);
      w.bottom = HORIZON + (int)(CAM_UP * VIEW / d);
      w.wall = mixed(side ? dark : p, HAZE, fog);
      w.lit = mixed({255, 224, 130}, HAZE, fog * .6f);
      w.dark = mixed({52, 58, 84}, HAZE, fog);
      w.across = (uint8_t)((int)floorf(at * 32) & 255);
      w.seed = look >> 8;
      w.upStep = d / VIEW * 65536;
      w.up = CAM_UP * 65536 + HORIZON * w.upStep;  // height above the street at row 0
      if (t < 0) break;
    }
    gb->count[c] = n;
  }
}

static uint16_t wallColor(const Wall &w, int row) {
  int up = (w.up - row * w.upStep) >> 11;  // 32 steps per unit, like `across`
  if (up < 14) return (w.across & 31) > 5 && up < 11 ? w.dark : w.wall;  // shop windows
  int a = w.across & 15, b = up & 15;
  if (a < 4 || a > 11 || b < 5 || b > 12) return w.wall;
  return (((w.across >> 4) * 7 + (up >> 4) * 13 + w.seed) * 37 >> 3 & 7) < 3 ? w.lit : w.dark;
}

static void drawRows(int from, int to, uint16_t *line) {
  static const Color3 SKY[] = {{44, 36, 92}, {150, 62, 120}, {246, 130, 84}, {255, 196, 120}};
  uint16_t *out = (uint16_t *)canvas.getBuffer();
  const int sun = HALF / 2 + (int)(turnTo(camA, .5f) * 150);
  const uint16_t sunColor = mixed({255, 240, 190}, HAZE, 0);
  for (int row = from; row < to; row++) {
    uint16_t sky = 0, asphalt = 0, walk = 0, paint = 0, white = 0, grass = 0;
    int32_t wx = 0, wy = 0, dx = 0, dy = 0;
    if (row <= HORIZON) {
      float t = row * 3.f / HORIZON;
      int i = min(2, (int)t);
      sky = mixed(SKY[i], SKY[i + 1], t - i);
    } else {
      float d = CAM_UP * VIEW / (row - HORIZON), fog = min(.85f, d / 30);
      asphalt = mixed({62, 60, 70}, HAZE, fog);
      walk = mixed({150, 142, 138}, HAZE, fog);
      paint = mixed({232, 180, 40}, HAZE, fog);
      white = mixed({220, 220, 215}, HAZE, fog);
      grass = mixed({70, 120, 60}, HAZE, fog);
      float k = (-HALF / 2 + .5f) / VIEW;
      wx = (int32_t)((camX + d * (camCos - camSin * k)) * 65536);
      wy = (int32_t)((camY + d * (camSin + camCos * k)) * 65536);
      dx = (int32_t)(-d * camSin / VIEW * 65536);
      dy = (int32_t)(d * camCos / VIEW * 65536);
    }
    for (int c = 0; c < HALF; c++, wx += dx, wy += dy) {
      uint16_t color;
      const Wall *w = gb->walls[c], *hit = nullptr;
      const int n = gb->count[c];
      if (!n || row < w[0].bottom || row <= HORIZON)
        for (int i = 0; i < n; i++) if (row >= w[i].top) { hit = &w[i]; break; }
      if (hit) color = wallColor(*hit, row);
      else if (row <= HORIZON) {
        int sdx = c - sun, sdy = row - 74;
        color = sdx * sdx + sdy * sdy < 400 ? sunColor : sky;
      } else {
        int u = wx >> 11 & 255, v = wy >> 11 & 255;  // 32 steps per unit, a block is 256
        if (u < 64 || v < 64) {
          if (u < 64 && v < 64) color = asphalt;
          else {
            int across = u < 64 ? u : v, along = u < 64 ? v : u;
            if (across < 6 || across > 57) color = walk;
            else if (along < 82 && along > 70 && (across >> 2 & 1)) color = white;    // crossings
            else if (along > 238 && along < 250 && (across >> 2 & 1)) color = white;
            else if (across >= 31 && across <= 32 && (along >> 4 & 1)) color = paint;
            else color = asphalt;
          }
        } else color = isPark(wx >> 19, wy >> 19) ? grass : walk;
      }
      line[c * 2] = line[c * 2 + 1] = color;
    }
    memcpy(out + row * 960, line, 960);
    memcpy(out + row * 960 + 480, line, 960);
  }
}

// Both processor cores draw: the other one takes the lower part. Its task stays
// after the first game and sleeps.
static TaskHandle_t rowsTask = nullptr;
static SemaphoreHandle_t rowsDone = nullptr;
static const int ROWS_SPLIT = 124;
static void drawCity() {
  castWalls();
  if (!rowsTask) {
    rowsDone = xSemaphoreCreateBinary();
    auto work = [](void *) {
      for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        drawRows(ROWS_SPLIT, HALF, gb->line[1]);
        xSemaphoreGive(rowsDone);
      }
    };
    if (xTaskCreatePinnedToCore(work, "drive", 4096, nullptr, 2, &rowsTask, 0) != pdPASS) rowsTask = nullptr;
  }
  if (rowsTask) xTaskNotifyGive(rowsTask);
  drawRows(0, ROWS_SPLIT, gb->line[0]);
  if (rowsTask) xSemaphoreTake(rowsDone, portMAX_DELAY);
  else drawRows(ROWS_SPLIT, HALF, gb->line[1]);
}

// From behind, from the front or from the side; `w` is the width in pixels.
enum class Seen { Back, Front, Side };
static void drawDriveCar(int x, int ground, float w, uint32_t color, Seen seen, bool police, float lean = 0) {
  auto px = [&](float v) { return (int)lroundf(v * w); };
  const uint32_t black = 0x14141A, glass = 0x2B3A4E, shine = 0x55708C;
  if (w < 5) { canvas.fillRect(x - px(.5f), ground - px(.7f), max(2, px(1)), max(2, px(.6f)), color); return; }
  if (police) color = 0xF2F4F7;
  auto roof = [&](float bottom, float top, float y1, float y2, uint32_t c, float dx = 0) {
    int a = x - px(bottom), b = x + px(bottom), d = x - px(top - dx), e = x + px(top + dx);
    canvas.fillTriangle(a, ground - px(y1), b, ground - px(y1), d, ground - px(y2), c);
    canvas.fillTriangle(b, ground - px(y1), e, ground - px(y2), d, ground - px(y2), c);
  };
  if (seen == Seen::Side) {
    canvas.fillEllipse(x, ground, px(1.15f), px(.08f) + 1, rgb(0x1C1C24));
    roof(.72f, .48f, .42f, .74f, color);
    roof(.62f, .42f, .44f, .69f, glass);
    canvas.fillRoundRect(x - px(1.1f), ground - px(.46f), px(2.2f), px(.34f), px(.1f), color);
    if (police) canvas.fillRect(x - px(.5f), ground - px(.44f), px(1), px(.3f), black);
    for (int s = -1; s <= 1; s += 2) {
      canvas.fillCircle(x + s * px(.68f), ground - px(.15f), px(.17f), black);
      canvas.fillCircle(x + s * px(.68f), ground - px(.15f), px(.08f), rgb(0xA0A6AE));
    }
  } else {
    canvas.fillEllipse(x, ground, px(.6f), px(.09f) + 1, rgb(0x1C1C24));
    for (int s = -1; s <= 1; s += 2) canvas.fillRect(x + s * px(.38f) - px(.1f), ground - px(.22f), px(.2f), px(.24f), black);
    roof(.45f, .33f, .5f, .82f, color, lean * .05f);
    roof(.39f, .29f, .52f, .78f, glass, lean * .05f);
    if (w > 40) canvas.fillTriangle(x - px(.3f), ground - px(.54f), x - px(.12f), ground - px(.54f), x - px(.16f), ground - px(.76f), shine);
    canvas.fillRoundRect(x - px(.5f), ground - px(.54f), px(1), px(.4f), px(.08f), color);
    canvas.fillRect(x - px(.46f), ground - px(.21f), px(.92f), px(.07f), black);
    const uint32_t light = seen == Seen::Back ? 0xFF2E2E : 0xFFF6C8;
    for (int s = -1; s <= 1; s += 2) canvas.fillRect(x + s * px(.36f) - px(.1f), ground - px(.44f), px(.2f), px(.1f) + 1, light);
    if (w > 30) {
      canvas.fillRect(x - px(.14f), ground - px(.36f), px(.28f), px(.1f), rgb(0xE8E8E0));
      if (seen == Seen::Back) canvas.fillRect(x - px(.5f), ground - px(.5f), px(1), max(1, px(.02f)), rgb(0x40101A));
    }
  }
  if (police) {
    canvas.fillRect(x - px(.2f), ground - px(.92f), px(.2f), px(.11f), blinkOn ? rgb(0xFF2020) : rgb(0x501010));
    canvas.fillRect(x, ground - px(.92f), px(.2f), px(.11f), blinkOn ? rgb(0x102060) : rgb(0x3070FF));
  }
}

static void drawPalm(int x, int ground, float h) {
  const uint32_t trunk = 0x6A4630, leaf = 0x2C5E3A, leaf2 = 0x3F7F48;
  int w = max(2, (int)(h * .06f)), top = ground - (int)h;
  canvas.fillTriangle(x - w, ground, x + w, ground, x + w, top, trunk);
  for (int i = 0; i < 6; i++) {
    float a = (i * 60 + 15) * PI / 180;
    int lx = x + w + (int)(cosf(a) * h * .42f), ly = top + (int)(sinf(a) * h * .14f + h * .1f);
    canvas.fillTriangle(x + w, top - (int)(h * .07f), x + w, top + (int)(h * .04f), lx, ly, i % 2 ? leaf : leaf2);
  }
}

struct Thing3 { float d, side; uint8_t kind, index; };  // kind: 0 palm, 1 car, 2 police, 3 mission
static void drawThings() {
  static Thing3 things[56];
  int n = 0;
  auto add = [&](float x, float y, int kind, int index, float from, float to) {
    float dx = x - camX, dy = y - camY, d = dx * camCos + dy * camSin, s = -dx * camSin + dy * camCos;
    if (n == 56 || d < from || d > to || fabsf(s) > d * .9f + .6f) return;
    int c = HALF / 2 + (int)(s / d * VIEW);
    if (gb->nearest[constrain(c, 0, HALF - 1)] < d - .1f) return;  // behind a house
    things[n++] = {d, s, (uint8_t)kind, (uint8_t)index};
  };
  add(markX, markY, 3, 0, .3f, 26);
  for (int i = 0; i < TRAFFIC; i++) add(traffic[i].x, traffic[i].y, 1, i, .45f, 20);
  for (int i = 0; i < COPS; i++)
    if (cops[i].on) { auto &p = trail[(int)cops[i].trail]; add(p.x, p.y, 2, i, .3f, 20); }
  int bx = (int)floorf(camX) >> 3, by = (int)floorf(camY) >> 3;
  for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) {  // palms along the pavements
    float x = (bx + i) * CITY, y = (by + j) * CITY;
    for (float v : {3.4f, 6.6f}) {
      add(x + .08f, y + v, 0, 0, .6f, 13); add(x + 1.92f, y + v, 0, 0, .6f, 13);
      add(x + v, y + .08f, 0, 0, .6f, 13); add(x + v, y + 1.92f, 0, 0, .6f, 13);
    }
    if (isPark(bx + i, by + j)) add(x + 5, y + 5, 0, 0, .6f, 13);
  }
  std::sort(things, things + n, [](const Thing3 &a, const Thing3 &b) { return a.d > b.d; });
  bool carDrawn = false;
  auto ownCar = [&] {
    carDrawn = true;
    float d = max(.7f, (carX - camX) * camCos + (carY - camY) * camSin);
    float s = -(carX - camX) * camSin + (carY - camY) * camCos;
    drawDriveCar(240 + (int)(s / d * VIEW * 2), HORIZON * 2 + (int)(CAM_UP * VIEW * 2 / d), .36f * VIEW * 2 / d, 0xD81E2C, Seen::Back, false,
               constrain(turnTo(camA, carA) * 3 + steer, -1.5f, 1.5f));
  };
  for (int i = 0; i < n; i++) {
    const Thing3 &t = things[i];
    float size = VIEW * 2 / t.d;
    if (!carDrawn && t.d < CAM_BACK) ownCar();
    int x = 240 + (int)(t.side * size), ground = HORIZON * 2 + (int)(CAM_UP * size);
    if (t.kind == 0) drawPalm(x, ground, size * 1.25f);
    else if (t.kind == 1) {
      float a = turnTo(camA, traffic[t.index].dir * PI / 2);
      drawDriveCar(x, ground, size * .34f, traffic[t.index].color, fabsf(a) < .8f ? Seen::Back : fabsf(a) > 2.3f ? Seen::Front : Seen::Side, false);
    } else if (t.kind == 2) drawDriveCar(x, ground, size * .36f, 0, Seen::Back, true);
    else {
      int w = size * .32f, h = size * .9f;
      for (int y = ground - h; y < ground; y += 4) canvas.drawFastHLine(x - w, y, w * 2, rgb(0xFFD23C));
      canvas.fillEllipse(x, ground, w, max(1, w / 4), rgb(0xFFD23C));
    }
  }
  if (!carDrawn) ownCar();
}

// ---------- Texts and the map ----------
static void driveText(const String &s, int x, int y, uint32_t color, const lgfx::IFont *font, textdatum_t datum = middle_center, float size = 1) {
  canvas.unloadFont();
  canvas.setFont(font);
  canvas.setTextSize(size);
  canvas.setTextDatum(datum);
  canvas.setTextColor(rgb(0x000000));
  const int o = size > 1 ? 4 : 2;
  // A full outline for big words, a shadow for the small ones: it is much faster.
  if (font == &fonts::FreeSansBold24pt7b) for (int i = 0; i < 3; i++) canvas.drawString(s, x + (i & 1 ? o : -o), y + (i & 2 ? o : -o));
  canvas.drawString(s, x + o, y + o);
  canvas.setTextColor(color);
  canvas.drawString(s, x, y);
  canvas.setTextSize(1);
}

static void drawRadar() {
  const int cx = 74, cy = 400, r = 58;
  uint16_t *out = (uint16_t *)canvas.getBuffer();
  const uint16_t road = mixed({168, 168, 176}, HAZE, 0), house = mixed({58, 62, 72}, HAZE, 0), park = mixed({60, 100, 62}, HAZE, 0);
  const float scale = .17f, c = cosf(camA) * scale, s = sinf(camA) * scale;
  for (int y = -r; y < r; y += 2) for (int x = -r; x < r; x += 2) {
    if (x * x + y * y > r * r) continue;
    float wx = carX - y * c - x * s, wy = carY - y * s + x * c;
    int u = (int)floorf(wx), v = (int)floorf(wy);
    uint16_t color = (u & 7) < 2 || (v & 7) < 2 ? road : isPark(u >> 3, v >> 3) ? park : house;
    uint16_t *p = out + (cy + y) * 480 + cx + x;
    p[0] = p[1] = p[480] = p[481] = color;
  }
  for (int i = 0; i < 4; i++) canvas.drawCircle(cx, cy, r + i, rgb(0x101014));
  auto dot = [&](float x, float y, uint32_t color, int size) {
    float dx = x - carX, dy = y - carY, up = (dx * camCos + dy * camSin) / scale, right = (-dx * camSin + dy * camCos) / scale;
    float l = hypotf(up, right), k = l > r - 6 ? (r - 6) / l : 1;  // at the edge when it is far
    canvas.fillRect(cx + (int)(right * k) - size, cy - (int)(up * k) - size, size * 2, size * 2, color);
  };
  dot(markX, markY, 0xFFD23C, 5);
  for (Cop &p : cops) if (p.on) dot(trail[(int)p.trail].x, trail[(int)p.trail].y, blinkOn ? 0xFF3030 : 0x4080FF, 4);
  canvas.fillTriangle(cx, cy - 8, cx - 6, cy + 6, cx + 6, cy + 6, rgb(0xFFFFFF));
  canvas.fillRect(cx - r, cy + r + 8, r * 2, 8, rgb(0x101014));
  canvas.fillRect(cx - r + 1, cy + r + 9, (int)((r * 2 - 2) * max(0.f, health) / 100), 6, health > 35 ? rgb(0x5DB85A) : rgb(0xE04040));
}

static void drawDriveHud() {
  char s[24];
  time_t now = time(nullptr);
  snprintf(s, sizeof s, "$%08ld", money);
  driveText(s, 466, 30, 0x7FD48A, &fonts::FreeSansBold18pt7b, middle_right);
  driveText(clockText(now), 466, 62, 0xF0F0F0, &fonts::FreeSansBold12pt7b, middle_right);
  if (wanted) for (int i = 0; i < 5; i++) {
    drawStar(334 + i * 31, 94, 14, 0x000000);
    drawStar(334 + i * 31, 94, 11, i < wanted && (wantedFor > 3 || blinkOn) ? 0xFFFFFF : 0x50505A);
  }
  drawRadar();
  if (bannerFor > 0) {
    bool big = missions % 3 == 0;
    if (big) driveText("MISSION PASSED!", 240, 170, 0xFFC93C, &fonts::FreeSansBold24pt7b);
    driveText("+ $" + String(bannerMoney), 240, big ? 220 : 170, 0xFFFFFF, &fonts::FreeSansBold18pt7b);
  } else if (stateFor < 5 && driveState == DriveGame::Drive) {
    driveText("Drive to the yellow light.", 305, 448, 0xFFFFFF, &fonts::FreeSansBold12pt7b);
  }
}

static void drawDriveTitle() {
  drawCity();
  drawThings();
  driveText("CITY", 240, 100, 0xFFFFFF, &fonts::FreeSansBold24pt7b, middle_center, 2);
  driveText("DRIVE", 240, 186, 0xFFFFFF, &fonts::FreeSansBold24pt7b, middle_center, 2);
  driveText("SMART HOME", 240, 262, 0xFF6FB0, &fonts::FreeSansBold18pt7b);
  if (stateFor < 3) {
    canvas.fillRect(90, 424, 300, 12, rgb(0x101014));
    canvas.fillRect(92, 426, (int)(296 * stateFor / 3), 8, rgb(0xFFFFFF));
    driveText("Loading...", 240, 398, 0xFFFFFF, &fonts::FreeSansBold12pt7b);
  } else if (fmodf(stateFor, 1) < .6f) driveText("TAP TO START", 240, 410, 0xFFFFFF, &fonts::FreeSansBold18pt7b);
}

static void drawDrive() {
  if (!gb) return;
  float a = camA + (shake > 0 ? sinf(millis() * .09f) * shake * .12f : 0), back = CAM_BACK;
  camCos = cosf(a);
  camSin = sinf(a);
  while (back > .3f && blocked(carX - camCos * back, carY - camSin * back)) back -= .1f;
  camX = carX - camCos * back;
  camY = carY - camSin * back;
  blinkOn = millis() / 180 % 2;
  if (driveState == DriveGame::Title) { drawDriveTitle(); return; }
  drawCity();
  drawThings();
  drawDriveHud();
  if (driveState == DriveGame::Drive) return;
  canvas.fillRect(0, 190, 480, 100, rgb(0x0A0A0C));
  bool wasted = driveState == DriveGame::Wasted;
  driveText(wasted ? "WASTED" : "BUSTED", 240, 240, wasted ? 0xE03030 : 0x4C8DFF, &fonts::FreeSansBold24pt7b, middle_center, 2);
}

// ---------- Opening, touch and time ----------
static void closeDrive() { free(gb); gb = nullptr; }

static void openDrive() {
  if (!gb) gb = (DriveBuffers *)heap_caps_malloc(sizeof(DriveBuffers), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!gb) gb = (DriveBuffers *)ps_malloc(sizeof(DriveBuffers));  // slower
  newCity();
  driveState = DriveGame::Title;
  driveFrameAt = millis();
  drivePlayerAt = driveTouchAt = 0;
  openView(View::DriveGame);
}

static void tapDrive(int x, int y) {
  if (backTapped(x, y)) { openView(View::Apps); return; }
  if (driveState == DriveGame::Title) {
    if (stateFor > 1) startDriving();
    drivePlayerAt = 0;  // it drives itself until somebody steers
  } else {
    drivePlayerAt = driveTouchAt = millis();
    driveTouchX = x;
  }
}

// The finger stays down.
static void holdDrive(int x) {
  if (!drivePlayerAt) return;
  drivePlayerAt = driveTouchAt = lastTouchAt = millis();
  driveTouchX = x;
}

// Called from loop(): the next picture. It films itself for up to 10 minutes.
static void updateDrive() {
  static uint32_t openedTouch = 0, keptSince = 0;
  if (view != View::DriveGame) { if (gb) closeDrive(); return; }
  uint32_t now = millis();
  if (lastTouchAt != openedTouch) keptSince = now;
  if (now - keptSince < 600000) lastTouchAt = now;
  openedTouch = lastTouchAt;
  stepDrive(min(.1f, (now - driveFrameAt) / 1000.f));
  driveFrameAt = now;
  uiDirty = true;
}

static void iconDrive(int x, int y) {
  canvas.fillSmoothRoundRect(x - 42, y - 28, 84, 60, 12, rgb(0xF0A35A));
  drawDriveCar(x, y + 24, 50, 0xD81E2C, Seen::Back, false);
}
#pragma GCC pop_options
