// BE CA + APP DIEN THOAI cho Escreen ESP32 1.47" (ST7789 172x320) + khoi kinh
// App Flutter "be_ca" ket noi qua Bluetooth: nghieng dien thoai de cho an, ve ca roi tha vao be.
// Can thu vien: "GFX Library for Arduino". Board: ESP32 Dev Module.
//
// Mac dinh: dat khoi kinh len man hinh, cong USB nam ben PHAI nguoi nhin.
// Nut BOOT: bam 1 lan   = tha thuc an
//           bam 2 lan   = doi so ca (1 -> 2 -> 3)
//           giu 1 giay  = doi huong nhin (xem mang VIEW)

#ifdef ARDUINO
#pragma GCC optimize("O2")
#endif
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino_GFX_Library.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#define TFT_SDA 23
#define TFT_SCK 18
#define TFT_CS 15
#define TFT_DC 2
#define TFT_RST 4
#define TFT_BLK 27
#define BTN_BOOT 0
Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_SDA, GFX_NOT_DEFINED);
Arduino_GFX *gfx = new Arduino_ST7789(bus, TFT_RST, 7, true, 172, 320, 34, 0, 34, 0);
Preferences prefs;
#endif

// ---------- Giao thuc Bluetooth (giong file lib/ble/tank_link.dart cua app) ----------
#define BLE_NAME "Be Ca Escreen"
#define UUID_SERVICE "5b1e0001-7a3c-4c59-9d2e-0f15be0ca001"
#define UUID_CMD "5b1e0002-7a3c-4c59-9d2e-0f15be0ca001"    // app ghi lenh
#define UUID_STATE "5b1e0003-7a3c-4c59-9d2e-0f15be0ca001"  // app doc trang thai
#define UUID_EVT "5b1e0004-7a3c-4c59-9d2e-0f15be0ca001"    // be bao su kien
enum { OP_FEED = 1, OP_ART_BEGIN = 2, OP_ART_DATA = 3, OP_ART_END = 4, OP_REMOVE = 5, OP_GLYPH = 6 };
enum { EV_STATE = 1, EV_ART_OK = 2, EV_ART_FAIL = 3 };
enum { FAIL_FULL = 1, FAIL_DATA = 2 };

struct Col { uint8_t r, g, b; };
struct Fish;  // khai bao truoc cho Arduino IDE
struct Art;

// ---------- Chinh o day ----------
static const Col FISH_COL[3] = {{70, 200, 255}, {255, 150, 60}, {190, 130, 255}};
static const Col BUBBLE_COL = {60, 160, 255};
static const Col WEED_COL = {40, 235, 150};
static const Col FOOD_COL = {255, 190, 70};
static const float FISH_SIZE = 1.0f;   // co ca
static const float FISH_SPEED = 26.0f; // diem anh / giay
static const float STROKE = 2.6f;      // do day net

static const int W = 320, H = 172;
static const int BAND_H = 22, BANDS = 8;
static const int EDGE = 22;  // mep co the bi khoi kinh che

struct View { uint8_t rot; const char *name; };
static const int VIEWS = 3;
static const View VIEW[VIEWS] = {
    {7, "khoi kinh, USB ben phai"},
    {5, "khoi kinh, USB ben trai"},
    {1, "nhin thang man hinh, USB ben phai"},
};

static uint16_t *canvas;            // chi mot dai 14 KB: Bluetooth can phan RAM con lai
static int bandNo = 0, bandTop = 0;  // dai dang ve
static bool dirty[BANDS], wasDirty[BANDS];  // chi gui phan man hinh co thay doi
static int view = 0, fishCount = 1;
static float tNow = 0;

// ---------- Tien ich ----------
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static float sinTab[256];
static inline float fsin(float a) { return sinTab[(int)floorf(a * 40.743665f) & 255]; }
static inline float fcos(float a) { return fsin(a + 1.5707963f); }
static uint32_t rngState = 0x1234567;
static float rnd(float a, float b) {
  rngState ^= rngState << 13;
  rngState ^= rngState >> 17;
  rngState ^= rngState << 5;
  return a + (b - a) * (float)(rngState & 0xFFFF) / 65535.0f;
}

// Cong sang: net chong len nhau khong bi toi di, hop voi nen den
static inline void glow(int x, int y, Col c, float a) {
  if ((unsigned)x >= (unsigned)W || (unsigned)(y - bandTop) >= (unsigned)BAND_H) return;
  int k = (int)(a * 256);
  if (k <= 3) return;
  uint16_t *p = canvas + (y - bandTop) * W + x;
  int d = *p, r = (d >> 8) & 0xF8, g = (d >> 3) & 0xFC, bl = (d << 3) & 0xF8;
  int nr = (c.r * k) >> 8, ng = (c.g * k) >> 8, nb = (c.b * k) >> 8;
  if (nr > r) r = nr;
  if (ng > g) g = ng;
  if (nb > bl) bl = nb;
  *p = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (bl >> 3);
  dirty[bandNo] = true;
}
static inline float inkAt(float d, float w) {  // loi net + quang sang mo
  float core = clampf(w * 0.5f + 0.5f - d, 0, 1);
  float halo = 1 - d / (w * 0.5f + 3.2f);
  halo = halo > 0 ? halo * halo * 0.34f : 0;
  return core > halo ? core : halo;
}
static inline void clipRows(int &a, int &b) {
  if (a < bandTop) a = bandTop;
  if (b >= bandTop + BAND_H) b = bandTop + BAND_H - 1;
}
static void line(float x0, float y0, float x1, float y1, float w, Col c) {
  float m = w * 0.5f + 3.2f, dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy + 0.0001f;
  int xa = (int)floorf(fminf(x0, x1) - m), xb = (int)ceilf(fmaxf(x0, x1) + m);
  int ya = (int)floorf(fminf(y0, y1) - m), yb = (int)ceilf(fmaxf(y0, y1) + m);
  clipRows(ya, yb);
  for (int y = ya; y <= yb; ++y)
    for (int x = xa; x <= xb; ++x) {
      float t = clampf(((x - x0) * dx + (y - y0) * dy) / l2, 0, 1);
      float ex = x - x0 - t * dx, ey = y - y0 - t * dy, d2 = ex * ex + ey * ey;
      if (d2 < m * m) glow(x, y, c, inkAt(sqrtf(d2), w));
    }
}
static void ring(float cx, float cy, float r, float w, Col c) {
  float m = r + w * 0.5f + 3.2f;
  int ya = (int)floorf(cy - m), yb = (int)ceilf(cy + m);
  clipRows(ya, yb);
  for (int y = ya; y <= yb; ++y)
    for (int x = (int)floorf(cx - m); x <= (int)ceilf(cx + m); ++x) {
      float ex = x - cx, ey = y - cy, d2 = ex * ex + ey * ey;
      if (d2 < m * m) glow(x, y, c, inkAt(fabsf(sqrtf(d2) - r), w));
    }
}

// ---------- Ca ----------
struct Fish {
  float x, y, vx, vy, tx, ty;
  float turn;  // -1..1, di qua 0 khi quay dau
  float phase, think, puff, scale;
  Col col;
  bool on;
};
static const int MAX_GLYPH = 3;  // ca ky tu
static const int MAX_ART = 6;    // ca ve tu dien thoai
static const int MAX_FISH = MAX_GLYPH + MAX_ART;
static Fish fish[MAX_FISH];

// Ca ve tay: [1][id thap][id cao][so net] roi moi net: [r][g][b][day x10][so diem][x y]...
// x, y la so nguyen co dau, 127 = 50 don vi; dau ca o phia x duong.
static const int ART_BYTES = 488, ART_STROKES = 24, ART_POINTS = 180;
static const uint8_t GROWN = 30;  // an chung nay hat thi lon het co
struct Art {
  bool on;
  uint8_t fed;
  uint16_t id, len;
  uint8_t buf[ART_BYTES];
};
static Art art[MAX_ART];
static bool artChanged = false, fedChanged = false;

static bool validArt(const uint8_t *b, int n) {
  if (n < 4 || n > ART_BYTES || b[0] != 1 || b[3] < 1 || b[3] > ART_STROKES) return false;
  int p = 4, pts = 0;
  for (int i = 0; i < b[3]; ++i) {
    if (p + 5 > n) return false;
    int c = b[p + 4];
    if (c < 1) return false;
    p += 5 + c * 2;
    pts += c;
  }
  return p == n && pts <= ART_POINTS;
}
static float artScale(const Art &a) {
  float g = a.fed >= GROWN ? 1.0f : (float)a.fed / GROWN;
  return FISH_SIZE * (0.52f + 0.48f * g);
}

// Dua diem (dx: huong toi mui, dy) cua ky tu o vi tri u vao man hinh.
// Ca than uon theo song chay tu dau xuong duoi.
static float fTilt;
static void place(const Fish &f, float u, float dx, float dy, float &ox, float &oy) {
  float s = f.scale;
  float back = clampf((48 - u) / 96, 0, 1);
  float amp = 0.8f + 4.2f * back * back;
  float wave = fsin(f.phase - back * 3.6f) * amp;
  float slope = -fcos(f.phase - back * 3.6f) * amp * 0.045f;  // ky tu nghieng theo song
  float lx = (u + dx - dy * slope) * s, ly = (dy + dx * slope + wave) * s;
  ox = f.x + lx * f.turn;
  oy = f.y + ly + lx * f.turn * fTilt;
}
static void stroke(const Fish &f, float u, float x0, float y0, float x1, float y1) {
  float ax, ay, bx, by;
  place(f, u, x0, y0, ax, ay);
  place(f, u, x1, y1, bx, by);
  line(ax, ay, bx, by, STROKE * (0.6f + 0.4f * f.scale), f.col);
}
static void chevron(const Fish &f, float u, float dir, float w, float h) {  // dir=1: mui nhon ve phia dau
  stroke(f, u, -dir * w, -h, dir * w, 0);
  stroke(f, u, dir * w, 0, -dir * w, h);
}
static void paren(const Fish &f, float u, float bulge, float h) {  // cong ve phia duoi: ")" khi ca quay trai
  float px = bulge * 0.5f, py = -h;
  for (int i = 1; i <= 6; ++i) {
    float a = -1 + i / 3.0f, x = bulge * 0.5f - bulge * (1 - a * a), y = a * h;
    stroke(f, u, px, py, x, y);
    px = x;
    py = y;
  }
}
static void setTilt(const Fish &f) { fTilt = clampf(f.vy / (fabsf(f.vx) + 18), -0.2f, 0.2f) * (f.turn < 0 ? -1 : 1); }
static void drawArt(const Fish &f, const Art &a) {
  setTilt(f);
  const uint8_t *b = a.buf + 4;
  for (int i = 0; i < a.buf[3]; ++i) {
    Col c = {b[0], b[1], b[2]};
    float w = b[3] * 0.1f * f.scale, px = 0, py = 0;
    if (w < 1.3f) w = 1.3f;
    int n = b[4];
    b += 5;
    for (int j = 0; j < n; ++j, b += 2) {
      float x, y;
      place(f, (int8_t)b[0] * (50.0f / 127), 0, (int8_t)b[1] * (50.0f / 127), x, y);
      if (j) line(px, py, x, y, w, c);
      else if (n == 1) line(x, y, x + 0.1f, y, w, c);
      px = x;
      py = y;
    }
  }
}
static void drawFish(const Fish &f) {
  setTilt(f);
  chevron(f, 46, 1, 4.5f, 7.0f);      // <   mieng
  // o   mat
  float ex, ey;
  place(f, 31, 0, 0, ex, ey);
  float r = 5.2f * f.scale, sx = fabsf(f.turn);
  if (sx > 0.85f) {
    ring(ex, ey, r, STROKE * (0.6f + 0.4f * f.scale), f.col);
  } else {  // khi quay dau mat thanh hinh bau duc
    float px = 5.2f, py = 0;
    for (int i = 1; i <= 10; ++i) {
      float a = i * 0.62831853f, x = cosf(a) * 5.2f, y = sinf(a) * 5.2f;
      stroke(f, 31, px, py, x, y);
      px = x;
      py = y;
    }
  }
  paren(f, 16, 6.0f, 10.5f);          // )
  paren(f, 3, 6.0f, 10.0f);           // )
  paren(f, -10, 5.5f, 8.6f);          // )
  chevron(f, -25, -1, 5.0f, 7.0f);    // >
  chevron(f, -40, 1, 5.5f, 8.2f);     // <   duoi
}

// ---------- Bong bong, thuc an, rong ----------
struct Bubble { float x, y, r, ph; bool on; };
static const int MAX_BUB = 12;
static Bubble bub[MAX_BUB];
struct Food { float x, y, ph; bool on; };
static const int MAX_FOOD = 64;
static Food food[MAX_FOOD];

static void addBubble(float x, float y, float r) {
  for (int i = 0; i < MAX_BUB; ++i)
    if (!bub[i].on) { bub[i] = {x, y, r, rnd(0, 6.28f), true}; return; }
}
static void feed() {
  float cx = rnd(90, W - 90);
  int n = 4;
  for (int i = 0; i < MAX_FOOD && n; ++i)
    if (!food[i].on) { food[i] = {cx + rnd(-30, 30), rnd(2, 12), rnd(0, 6), true}; --n; }
}
// Hat do tu dien thoai: x 0..255 theo be ngang be
static void pour(int x, int n) {
  float cx = EDGE + (W - 2 * EDGE) * x / 255.0f;
  for (int i = 0; i < MAX_FOOD && n > 0; ++i)
    if (!food[i].on) { food[i] = {clampf(cx + rnd(-14, 14), 8, W - 8), rnd(-14, 0), rnd(0, 6), true}; --n; }
}
static void weed(float x, float h, float ph) {
  float px = x, py = H - 3;
  int n = (int)(h / 4);
  for (int i = 1; i <= n; ++i) {
    float k = (float)i / n, y = H - 3 - i * 4;
    float nx = x + fsin(i * 0.72f + ph) * 4.2f + fsin(tNow * 1.1f + ph + k * 2.0f) * k * k * 9;
    line(px, py, nx, y, STROKE, WEED_COL);
    px = nx;
    py = y;
  }
}

// ---------- Mo phong ----------
static void newTarget(Fish &f) {
  float m = EDGE + 52 * f.scale;
  // thuong boi sang phia ben kia cho co canh qua lai
  f.tx = f.x < W / 2 ? rnd(W * 0.55f, W - m) : rnd(m, W * 0.45f);
  if (rnd(0, 1) < 0.2f) f.tx = rnd(m, W - m);
  f.ty = rnd(26, H - 62);
  f.think = rnd(6, 11);
}
static void spawn(int i) {
  Fish &f = fish[i];
  bool drawn = i >= MAX_GLYPH;
  f.scale = drawn ? artScale(art[i - MAX_GLYPH]) : FISH_SIZE * (i == 0 ? 1.0f : (i == 1 ? 0.72f : 0.58f));
  f.col = FISH_COL[drawn ? 0 : i];
  f.x = rnd(90, W - 90);
  f.y = drawn ? 20 : 45 + i * 30;
  f.on = true;
  newTarget(f);
  f.vx = f.tx > f.x ? 5 : -5;
  f.vy = drawn ? 14 : 0;
  f.turn = f.vx < 0 ? -1 : 1;
  f.phase = rnd(0, 6);
  f.puff = rnd(1, 3);
}
static void setGlyphs(int n) {
  fishCount = n < 0 ? 0 : (n > MAX_GLYPH ? MAX_GLYPH : n);
  for (int i = 0; i < MAX_GLYPH; ++i) {
    if (i < fishCount && !fish[i].on) spawn(i);
    fish[i].on = i < fishCount;
  }
}
// Tra ve 0 neu xong, khac 0 la ma loi
static int addArt(const uint8_t *b, int n) {
  if (!validArt(b, n)) return FAIL_DATA;
  uint16_t id = b[1] | (b[2] << 8);
  int slot = -1;
  for (int i = 0; i < MAX_ART; ++i)
    if (art[i].on && art[i].id == id) slot = i;
  for (int i = 0; i < MAX_ART && slot < 0; ++i)
    if (!art[i].on) slot = i;
  if (slot < 0) return FAIL_FULL;
  Art &a = art[slot];
  if (!a.on || a.id != id) a.fed = 0;
  a.on = true;
  a.id = id;
  a.len = n;
  memcpy(a.buf, b, n);
  spawn(MAX_GLYPH + slot);
  for (int i = 0; i < 4; ++i) addBubble(fish[MAX_GLYPH + slot].x + rnd(-24, 24), rnd(26, 44), rnd(2, 4.5f));
  artChanged = true;
  return 0;
}
static bool removeArt(uint16_t id) {
  for (int i = 0; i < MAX_ART; ++i)
    if (art[i].on && art[i].id == id) {
      art[i].on = false;
      fish[MAX_GLYPH + i].on = false;
      for (int k = 0; k < 3; ++k) addBubble(fish[MAX_GLYPH + i].x + rnd(-16, 16), fish[MAX_GLYPH + i].y, rnd(2, 4.5f));
      artChanged = true;
      return true;
    }
  return false;
}
static void initScene() {
  for (int i = 0; i < 256; ++i) sinTab[i] = sinf(i * 6.2831853f / 256);
  for (int i = 0; i < MAX_FISH; ++i) fish[i].on = false;
  setGlyphs(fishCount);
  for (int i = 0; i < MAX_ART; ++i)
    if (art[i].on) spawn(MAX_GLYPH + i);
  for (int i = 0; i < MAX_BUB; ++i) bub[i].on = false;
  for (int i = 0; i < MAX_FOOD; ++i) food[i].on = false;
}

static void step(float dt) {
  static float weedPuff = 2;
  tNow += dt;
  if (tNow > 6283.1853f) tNow -= 6283.1853f;
  weedPuff -= dt;
  if (weedPuff < 0) { addBubble(rnd(0, 1) < 0.5f ? 92 : 224, H - 40, rnd(2.4f, 4.2f)); weedPuff = rnd(3, 7); }

  for (int i = 0; i < MAX_BUB; ++i) {
    Bubble &b = bub[i];
    if (!b.on) continue;
    b.y -= (13 + b.r * 3.2f) * dt;
    if (b.y < -10) b.on = false;
  }
  for (int i = 0; i < MAX_FOOD; ++i) {
    Food &k = food[i];
    if (!k.on) continue;
    k.y += dt * 12;
    if (k.y > H - 6) k.on = false;
  }

  for (int i = 0; i < MAX_FISH; ++i) {
    Fish &f = fish[i];
    if (!f.on) continue;
    f.think -= dt;
    if (f.think < 0 || (fabsf(f.tx - f.x) < 10 && fabsf(f.ty - f.y) < 10)) newTarget(f);
    float gx = f.tx, gy = f.ty, sp = FISH_SPEED * (i ? 1.15f : 1.0f), mouth = f.turn * 48 * f.scale;
    int best = -1;
    float bd = 1e9f;
    for (int j = 0; j < MAX_FOOD; ++j)
      if (food[j].on) {
        float dx = food[j].x - f.x - mouth, dy = food[j].y - f.y, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = j; }
      }
    if (best >= 0) {
      if (bd < 90) {
        food[best].on = false;
        if (rnd(0, 1) < 0.4f) addBubble(f.x + mouth, f.y - 6, 2.6f);
        if (i >= MAX_GLYPH && art[i - MAX_GLYPH].fed < GROWN) {
          ++art[i - MAX_GLYPH].fed;
          fedChanged = true;
        }
      }
      float side = food[best].x > f.x ? 1 : -1;
      gx = food[best].x - side * 46 * f.scale;
      gy = food[best].y;
      sp *= 2.1f;
    }
    float dx = gx - f.x, dy = gy - f.y, d = sqrtf(dx * dx + dy * dy) + 0.01f;
    float want = sp * clampf(d / 30, 0.25f, 1);
    float ax = dx / d * want - f.vx, ay = dy / d * want * (best >= 0 ? 0.8f : 0.45f) - f.vy;
    if (i >= MAX_GLYPH) {  // lon len tu tu
      float s = artScale(art[i - MAX_GLYPH]);
      f.scale += (s - f.scale) * clampf(dt * 1.5f, 0, 1);
    }
    for (int j = 0; j < MAX_FISH; ++j)
      if (j != i && fish[j].on) {
        float oy = f.y - fish[j].y, ox = f.x - fish[j].x;
        if (fabsf(oy) < 26 && fabsf(ox) < 80) ay += (oy >= 0 ? 1 : -1) * (26 - fabsf(oy)) * 0.8f;
      }
    float rate = clampf(dt * (best >= 0 ? 3.0f : 1.4f), 0, 1);
    f.vx += ax * rate;
    f.vy += ay * rate;
    f.x = clampf(f.x + f.vx * dt, 40, W - 40);
    f.y = clampf(f.y + f.vy * dt, 18, H - 26);
    float face = f.vx > 2.5f ? 1 : (f.vx < -2.5f ? -1 : (f.turn < 0 ? -1.0f : 1.0f));
    if (best >= 0 && fabsf(food[best].x - f.x) > 8) face = food[best].x > f.x ? 1 : -1;  // quay lai phia thuc an
    float tr = dt * 3.0f;
    f.turn = f.turn < face ? fminf(f.turn + tr, face) : fmaxf(f.turn - tr, face);
    f.phase += dt * (2.6f + sqrtf(f.vx * f.vx + f.vy * f.vy) * 0.13f);
    if (f.phase > 628.31853f) f.phase -= 628.31853f;
    f.puff -= dt;
    if (f.puff < 0) {
      addBubble(f.x + f.turn * 56 * f.scale, f.y - 5, rnd(2.4f, 5.6f) * (0.5f + 0.5f * f.scale));
      f.puff = rnd(0, 1) < 0.45f ? 0.45f : rnd(2.5f, 5.5f);
    }
  }
}

// Ve mot dai; tra ve true neu can gui dai nay ra man hinh
static bool renderBand(int n) {
  bandNo = n;
  bandTop = n * BAND_H;
  wasDirty[n] = dirty[n];
  dirty[n] = false;
  memset(canvas, 0, W * BAND_H * 2);
  weed(92, 46, 0.0f);
  weed(224, 36, 2.1f);
  for (int i = 0; i < MAX_BUB; ++i)
    if (bub[i].on) ring(bub[i].x + fsin(tNow * 2.2f + bub[i].ph) * 2.4f, bub[i].y, bub[i].r, 1.7f, BUBBLE_COL);
  for (int i = 0; i < MAX_FOOD; ++i)
    if (food[i].on) {
      float x = food[i].x + fsin(tNow * 2 + food[i].ph) * 3;
      line(x, food[i].y, x + 0.5f, food[i].y, 3.2f, FOOD_COL);
    }
  for (int i = MAX_FISH - 1; i >= 0; --i)
    if (fish[i].on && fabsf(fish[i].y - bandTop - BAND_H * 0.5f) < BAND_H * 0.5f + 60 * fish[i].scale + 6) {
      if (i >= MAX_GLYPH) drawArt(fish[i], art[i - MAX_GLYPH]);
      else drawFish(fish[i]);
    }
  return dirty[n] || wasDirty[n];
}

static bool beginScene() {
  canvas = (uint16_t *)malloc(W * BAND_H * 2);
  if (!canvas) return false;
  for (int i = 0; i < BANDS; ++i) dirty[i] = true;
  initScene();
  return true;
}

// ---------- Lenh tu app ----------
static uint8_t rx[ART_BYTES];
static int rxTotal = 0, rxLen = 0, rxSeq = 0;
static bool glyphChanged = false;
static void sendEvent(uint8_t kind, uint8_t a, uint8_t b);

static void command(const uint8_t *d, int n) {
  if (n < 1) return;
  switch (d[0]) {
    case OP_FEED:
      if (n >= 3) pour(d[1], d[2] > 10 ? 10 : d[2]);
      break;
    case OP_ART_BEGIN:
      if (n >= 3) { rxTotal = d[1] | (d[2] << 8); rxLen = rxSeq = 0; }
      break;
    case OP_ART_DATA:
      if (n < 3 || d[1] != (uint8_t)rxSeq || rxLen + n - 2 > rxTotal || rxLen + n - 2 > ART_BYTES) { rxTotal = -1; break; }
      memcpy(rx + rxLen, d + 2, n - 2);
      rxLen += n - 2;
      ++rxSeq;
      break;
    case OP_ART_END: {
      uint16_t sum = 0;
      for (int i = 0; i < rxLen; ++i) sum = sum * 31 + rx[i];
      int err = FAIL_DATA;
      if (n >= 3 && rxTotal == rxLen && sum == (uint16_t)(d[1] | (d[2] << 8))) err = addArt(rx, rxLen);
      if (err) sendEvent(EV_ART_FAIL, err, 0);
      else sendEvent(EV_ART_OK, rx[1], rx[2]);
      rxTotal = rxLen = 0;
      break;
    }
    case OP_REMOVE:
      if (n >= 3) removeArt(d[1] | (d[2] << 8));
      break;
    case OP_GLYPH:
      if (n >= 2) { setGlyphs(d[1]); glyphChanged = true; }
      break;
  }
}
// [1][so ca ky tu][toi da ca ve][so ca ve] {[id thap][id cao][lon %]}...
static int packState(uint8_t *o) {
  int n = 4;
  o[0] = 1;
  o[1] = fishCount;
  o[2] = MAX_ART;
  o[3] = 0;
  for (int i = 0; i < MAX_ART; ++i)
    if (art[i].on) {
      ++o[3];
      o[n++] = art[i].id & 255;
      o[n++] = art[i].id >> 8;
      o[n++] = art[i].fed >= GROWN ? 100 : art[i].fed * 100 / GROWN;
    }
  return n;
}

#ifdef ARDUINO
// ---------- Bluetooth ----------
struct Packet { uint8_t len, data[200]; };
static QueueHandle_t inbox;
static BLECharacteristic *stateCh, *evtCh;
static volatile bool linked = false;

class LinkEvents : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { linked = true; }
  void onDisconnect(BLEServer *) override {
    linked = false;
    BLEDevice::startAdvertising();
  }
};
class CommandEvents : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {  // chay o luong Bluetooth: chi xep hang
    Packet p;
    size_t n = c->getLength();
    if (n < 1 || n > sizeof(p.data)) return;
    p.len = n;
    memcpy(p.data, c->getData(), n);
    xQueueSend(inbox, &p, 0);
  }
};
static void sendEvent(uint8_t kind, uint8_t a, uint8_t b) {
  if (!linked) return;
  uint8_t e[3] = {kind, a, b};
  evtCh->setValue(e, 3);
  evtCh->notify();
}
static void publishState() {
  uint8_t o[4 + MAX_ART * 3];
  stateCh->setValue(o, packState(o));
  sendEvent(EV_STATE, 0, 0);
}
static void startBluetooth() {
  inbox = xQueueCreate(16, sizeof(Packet));
  BLEDevice::init(BLE_NAME);
  BLEDevice::setMTU(247);
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new LinkEvents());
  BLEService *svc = server->createService(UUID_SERVICE);
  BLECharacteristic *cmd = svc->createCharacteristic(UUID_CMD, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  cmd->setCallbacks(new CommandEvents());
  stateCh = svc->createCharacteristic(UUID_STATE, BLECharacteristic::PROPERTY_READ);
  evtCh = svc->createCharacteristic(UUID_EVT, BLECharacteristic::PROPERTY_NOTIFY);
  evtCh->addDescriptor(new BLE2902());
  svc->start();
  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(UUID_SERVICE);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();
  publishState();
}

// ---------- Luu vao bo nho mach ----------
static void loadArt() {
  char key[4] = "f0";
  uint8_t fed[MAX_ART] = {0};
  prefs.getBytes("fed", fed, sizeof(fed));
  for (int i = 0; i < MAX_ART; ++i) {
    key[1] = '0' + i;
    Art &a = art[i];
    a.on = false;
    size_t n = prefs.isKey(key) ? prefs.getBytesLength(key) : 0;
    if (n < 4 || n > ART_BYTES) continue;
    prefs.getBytes(key, a.buf, n);
    if (!validArt(a.buf, n)) continue;
    a.len = n;
    a.id = a.buf[1] | (a.buf[2] << 8);
    a.fed = fed[i];
    a.on = true;
  }
}
static void saveFed() {
  uint8_t fed[MAX_ART];
  for (int i = 0; i < MAX_ART; ++i) fed[i] = art[i].fed;
  prefs.putBytes("fed", fed, sizeof(fed));
}
static void saveArt() {
  char key[4] = "f0";
  for (int i = 0; i < MAX_ART; ++i) {
    key[1] = '0' + i;
    if (art[i].on) {
      static uint8_t old[ART_BYTES];
      size_t n = prefs.isKey(key) ? prefs.getBytesLength(key) : 0;
      if (n == art[i].len && prefs.getBytes(key, old, n) == n && !memcmp(old, art[i].buf, n)) continue;
      prefs.putBytes(key, art[i].buf, art[i].len);
    } else if (prefs.isKey(key)) {
      prefs.remove(key);
    }
  }
  saveFed();
}
static void syncApp() {  // nhan lenh, bao app, luu
  static uint32_t stateAt = 0, fedAt = 0;
  static bool fedUnsaved = false;
  static Packet p;
  uint32_t ms = millis();
  while (xQueueReceive(inbox, &p, 0) == pdTRUE) command(p.data, p.len);
  if (artChanged || glyphChanged) {
    if (artChanged) saveArt();
    if (glyphChanged) prefs.putInt("fish", fishCount);
    artChanged = glyphChanged = false;
    publishState();
  }
  if (fedChanged && ms - stateAt > 1500) {
    fedChanged = false;
    if (!fedUnsaved) fedAt = ms;
    fedUnsaved = true;
    stateAt = ms;
    publishState();
  }
  if (fedUnsaved && ms - fedAt > 60000) {  // it ghi de ben bo nho
    fedUnsaved = false;
    saveFed();
  }
}

// ---------- Phan cung ----------
void setup() {
  Serial.begin(115200);
  pinMode(TFT_BLK, OUTPUT);
  digitalWrite(TFT_BLK, LOW);
  pinMode(BTN_BOOT, INPUT_PULLUP);
  rngState = esp_random() | 1;
  prefs.begin("glyphfish", false);
  view = prefs.getInt("view", 0) % VIEWS;
  fishCount = prefs.getInt("fish", 1);
  if (fishCount < 0 || fishCount > MAX_GLYPH) fishCount = 1;
  loadArt();
  if (!gfx->begin(40000000)) Serial.println("LOI: khong khoi dong duoc man hinh");
  gfx->setRotation(VIEW[view].rot);
  gfx->fillScreen(0);
  if (!beginScene()) {
    Serial.println("LOI: thieu RAM");
    while (true) delay(1000);
  }
  startBluetooth();
  digitalWrite(TFT_BLK, HIGH);
  Serial.printf("San sang: %s, %d ca ky tu, RAM trong %u\n", VIEW[view].name, fishCount, (unsigned)ESP.getFreeHeap());
}

static void handleButton() {
  static uint32_t downAt = 0, upAt = 0;
  static bool down = false, held = false, pending = false;
  bool now = digitalRead(BTN_BOOT) == LOW;
  uint32_t ms = millis();
  if (now && !down) { down = true; held = false; downAt = ms; }
  if (now && down && !held && ms - downAt > 1000) {
    held = true;
    pending = false;
    view = (view + 1) % VIEWS;
    prefs.putInt("view", view);
    gfx->setRotation(VIEW[view].rot);
    gfx->fillScreen(0);
    Serial.printf("Huong nhin: %s\n", VIEW[view].name);
  }
  if (!now && down) {
    down = false;
    if (!held && ms - downAt > 25) {
      if (pending) {
        pending = false;
        setGlyphs(fishCount % MAX_GLYPH + 1);
        glyphChanged = true;
        Serial.printf("So ca: %d\n", fishCount);
      } else {
        pending = true;
        upAt = ms;
      }
    }
  }
  if (pending && !down && ms - upAt > 350) {
    pending = false;
    feed();
    Serial.println("Cho ca an");
  }
}

void loop() {
  static uint32_t last = millis(), stat = millis();
  static int frames = 0;
  uint32_t now = millis();
  float dt = (now - last) / 1000.0f;
  last = now;
  handleButton();
  syncApp();
  step(dt > 0.1f ? 0.1f : dt);
  for (int i = 0; i < BANDS; ++i)
    if (renderBand(i)) gfx->draw16bitRGBBitmap(0, i * BAND_H, canvas, W, i == BANDS - 1 ? H - i * BAND_H : BAND_H);
  ++frames;
  if (now - stat > 5000) {
    Serial.printf("%.1f fps, RAM trong %u, app %s\n", frames * 1000.0f / (now - stat), (unsigned)ESP.getFreeHeap(),
                  linked ? "da ket noi" : "chua ket noi");
    frames = 0;
    stat = now;
  }
}
#endif
