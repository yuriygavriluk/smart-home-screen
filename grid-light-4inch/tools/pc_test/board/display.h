// A 480x480 picture in memory with the drawing functions the program uses. Texts use
// the real fonts, so widths are as on the board; edges are less smooth.
#pragma once
#include <Arduino.h>
enum textdatum_t { middle_left, middle_center, middle_right, top_left, top_center, top_right };
namespace lgfx { struct IFont { int size; }; }
namespace fonts { inline lgfx::IFont FreeSansBold12pt7b{20}, FreeSansBold18pt7b{30}, FreeSansBold24pt7b{40}; }
struct LGFX {
  bool init() { return true; } void setBrightness(int) {} void setClipRect(int, int, int, int) {} void clearClipRect() {}
  template <class T> bool getTouch(T *, T *) { return false; }
};
struct Color565 {  // as in LovyanGFX: 32 bits unsigned = 0xRRGGBB, otherwise 16 bits
  uint16_t v;
  Color565(uint32_t c) : v((c >> 8 & 0xF800) | (c >> 5 & 0x7E0) | (c >> 3 & 31)) {}
  Color565(unsigned long c) : Color565((uint32_t)c) {}
  Color565(int c) : v((uint16_t)c) {}
  Color565(uint16_t c) : v(c) {}
};
class LGFX_Sprite {
  uint16_t px[480 * 480] = {};
  const uint8_t *font = nullptr; int color = 0xFFFF; textdatum_t datum = top_left;
  static int be(const uint8_t *p) { return (int)((uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]); }
  const uint8_t *glyph(int c, const uint8_t *&bits) const {
    int n = be(font); bits = font + 24 + n * 28;
    for (int i = 0; i < n; i++) { const uint8_t *g = font + 24 + i * 28; if (be(g) == c) return g; bits += be(g + 4) * be(g + 8); }
    return nullptr;
  }
  static uint16_t swap(uint16_t c) { return (uint16_t)(c << 8 | c >> 8); }
  void dot(int x, int y, Color565 c) { if (x >= 0 && y >= 0 && x < 480 && y < 480) px[y * 480 + x] = swap(c.v); }
  static int next(const char *&s) { uint8_t c = *s++; if (c < 128) return c; return (c & 31) << 6 | (*s++ & 63); }
 public:
  LGFX_Sprite(LGFX *) {}
  void setColorDepth(int) {} void setPsram(bool) {} void *createSprite(int, int) { return px; } void *getBuffer() { return px; }
  void pushSprite(int, int) {}
  uint16_t readPixel(int x, int y) { return swap(px[y * 480 + x]); }
  void loadFont(const uint8_t *f) { font = f; } void unloadFont() { font = nullptr; } void setFont(const lgfx::IFont *) {} void setTextSize(float) {}
  void setTextDatum(textdatum_t d) { datum = d; } void setTextColor(Color565 c) { color = c.v; }
  int textWidth(const String &t) {
    if (!font) return 12 * t.length();
    int w = 0; const uint8_t *b;
    for (const char *s = t.c_str(); *s;) if (const uint8_t *g = glyph(next(s), b)) w += be(g + 12); else { puts("CHECK FAILED a letter is not in the font"); }
    return w;
  }
  void drawString(const String &t, int x, int y) {
    if (!font) return;
    int w = textWidth(t), up = be(font + 16), down = be(font + 20); const uint8_t *b;
    if (datum == middle_center || datum == top_center) x -= w / 2;
    if (datum == middle_right || datum == top_right) x -= w;
    if (datum <= middle_right) y -= (up + down) / 2;
    if (t.length() && (x < 0 || x + w > 480)) printf("CHECK FAILED text leaves the screen: \"%s\"\n", t.c_str());
    for (const char *s = t.c_str(); *s;) if (const uint8_t *g = glyph(next(s), b)) {
      int h = be(g + 4), gw = be(g + 8);
      for (int j = 0; j < h; j++) for (int i = 0; i < gw; i++) {
        int a = b[j * gw + i], X = x + be(g + 20) + i, Y = y + up - be(g + 16) + j;
        if (!a || X < 0 || Y < 0 || X > 479 || Y > 479) continue;
        int old = readPixel(X, Y), m = 0;
        for (auto [sh, mask] : {std::pair<int, int>{11, 31}, {5, 63}, {0, 31}}) { int p = old >> sh & mask, q = color >> sh & mask; m |= (p + (q - p) * a / 255) << sh; }
        dot(X, Y, (uint16_t)m);
      }
      x += be(g + 12);
    }
  }
  void fillScreen(Color565 c) { fillRect(0, 0, 480, 480, c); }
  void fillRect(int x, int y, int w, int h, Color565 c) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) dot(i, j, c); }
  void drawFastHLine(int x, int y, int w, Color565 c) { fillRect(x, y, w, 1, c); }
  void fillRoundRect(int x, int y, int w, int h, int r, Color565 c) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
      int dx = max(max(r - i, i - (w - 1 - r)), 0), dy = max(max(r - j, j - (h - 1 - r)), 0);
      if (dx * dx + dy * dy <= r * r) dot(x + i, y + j, c);
    }
  }
  void fillSmoothRoundRect(int x, int y, int w, int h, int r, Color565 c) { fillRoundRect(x, y, w, h, r, c); }
  void fillEllipse(int x, int y, int rx, int ry, Color565 c) { for (int j = -ry; j <= ry; j++) for (int i = -rx; i <= rx; i++) if ((long)i * i * ry * ry + (long)j * j * rx * rx <= (long)rx * rx * ry * ry) dot(x + i, y + j, c); }
  void fillCircle(int x, int y, int r, Color565 c) { fillEllipse(x, y, r, r, c); }
  void fillSmoothCircle(int x, int y, int r, Color565 c) { fillEllipse(x, y, r, r, c); }
  void drawCircle(int x, int y, int r, Color565 c) { for (int i = 0; i < 360; i++) dot(x + lround(r * cos(i * .0174533)), y + lround(r * sin(i * .0174533)), c); }
  void drawWideLine(int x1, int y1, int x2, int y2, int r, Color565 c) { int n = max(1, max(abs(x2 - x1), abs(y2 - y1))); for (int i = 0; i <= n; i++) fillCircle(x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n, r, c); }
  void fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3, Color565 c) {
    auto e = [](int ax, int ay, int bx, int by, int x, int y) { return (long)(bx - ax) * (y - ay) - (long)(by - ay) * (x - ax); };
    for (int y = max(0, min(y1, min(y2, y3))); y <= min(479, max(y1, max(y2, y3))); y++) for (int x = max(0, min(x1, min(x2, x3))); x <= min(479, max(x1, max(x2, x3))); x++) {
      long a = e(x1, y1, x2, y2, x, y), b = e(x2, y2, x3, y3, x, y), d = e(x3, y3, x1, y1, x, y);
      if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) dot(x, y, c);
    }
  }
};
