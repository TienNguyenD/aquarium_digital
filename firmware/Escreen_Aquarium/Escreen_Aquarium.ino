// ESCREEN AQUARIUM - be ca tu ve cho Escreen ESP32 1.47" (ST7789 172x320)
// Can thu vien: "GFX Library for Arduino". Board: ESP32 Dev Module.
//
// Nut BOOT: bam nhanh = tha thuc an
//           giu 1 giay = doi che do (xem mang VIEW)
// Mac dinh: dat khoi kinh len man hinh, cong USB nam ben PHAI nguoi nhin.
//
// Moi hinh deu duoc tinh bang code, khong dung anh. Chinh so ca o mang POPULATION.

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino_GFX_Library.h>
#include <Preferences.h>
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

// ---------- Cau hinh ----------
enum Kind { CLOWN, TANG, ANGEL, GOLD, BETTA, TETRA, KIND_COUNT };
static const uint8_t POPULATION[KIND_COUNT] = {2, 1, 1, 1, 1, 7};

static const int W = 320, H = 172;        // canh nam ngang
static const int BAND_H = 22, BANDS = 8;  // bo dem chia 8 dai de vua RAM
static const int EDGE = 24;               // ca it khi vao sat mep vi khoi kinh che mat

struct View { uint8_t rot; bool dark; const char *name; };
static const int VIEWS = 4;
static const View VIEW[VIEWS] = {
    {7, false, "khoi kinh, USB ben phai"},
    {7, true, "khoi kinh nen den, USB ben phai"},
    {5, false, "khoi kinh, USB ben trai"},
    {1, false, "nhin thang man hinh, USB ben phai"},
};

struct Col { uint8_t r, g, b; };
struct Fish;    // khai bao truoc cho Arduino IDE
struct Bubble;

static uint16_t *band[BANDS];
static uint16_t *scr[H];  // con tro tung dong cua canh
static int mode = 0;       // chi so trong VIEW
static bool dark = false;  // nen den
static float tNow = 0;        // thoi gian (giay)

// ---------- Toan ----------
static float sinTab[256];
static inline float fsin(float a) { return sinTab[(int)floorf(a * 40.743665f) & 255]; }
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static uint32_t rngState = 0x1234567;
static uint32_t rng() {
  rngState ^= rngState << 13;
  rngState ^= rngState >> 17;
  rngState ^= rngState << 5;
  return rngState;
}
static float rnd(float a, float b) { return a + (b - a) * (float)(rng() & 0xFFFF) / 65535.0f; }
static inline uint8_t noise8(int x, int y) {
  uint32_t n = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
  n = (n ^ (n >> 13)) * 1274126177u;
  return (uint8_t)(n >> 24);
}

// ---------- Ve diem ----------
static inline uint16_t pack(int r, int g, int b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline int c8(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
static inline Col mixc(Col a, Col b, float k) {
  int q = (int)(k * 256);
  return {(uint8_t)(a.r + (((b.r - a.r) * q) >> 8)), (uint8_t)(a.g + (((b.g - a.g) * q) >> 8)),
          (uint8_t)(a.b + (((b.b - a.b) * q) >> 8))};
}
static inline Col lit(Col c, float k) {
  int q = (int)(k * 256);
  return {(uint8_t)c8((c.r * q) >> 8), (uint8_t)c8((c.g * q) >> 8), (uint8_t)c8((c.b * q) >> 8)};
}
static inline void blend(int x, int y, Col c, int a) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H || a <= 0) return;
  uint16_t *p = scr[y] + x;
  if (a >= 250) { *p = pack(c.r, c.g, c.b); return; }
  int d = *p, r = (d >> 8) & 0xF8, g = (d >> 3) & 0xFC, b = (d << 3) & 0xF8;
  *p = pack(r + (((c.r - r) * a) >> 8), g + (((c.g - g) * a) >> 8), b + (((c.b - b) * a) >> 8));
}
// doan ngang co khu rang cua, tam cx, nua rong hw
static void softSpan(float cx, int y, float hw, Col c, int alpha) {
  int x0 = (int)floorf(cx - hw), x1 = (int)ceilf(cx + hw);
  for (int x = x0; x <= x1; ++x) {
    float d = (x - cx) / (hw + 0.01f);
    float cov = clampf(hw + 0.5f - fabsf(x - cx), 0, 1);
    blend(x, y, lit(c, 1.12f - 0.4f * d * d + 0.12f * (d < 0)), (int)(cov * alpha));
  }
}
static void disc(float cx, float cy, float r, Col c, int alpha) {
  for (int y = (int)floorf(cy - r); y <= (int)ceilf(cy + r); ++y)
    for (int x = (int)floorf(cx - r); x <= (int)ceilf(cx + r); ++x) {
      float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
      blend(x, y, c, (int)(clampf(r + 0.5f - d, 0, 1) * alpha));
    }
}

// ---------- Nuoc va cat ----------
static const Col WATER_TOP = {24, 128, 178}, WATER_MID = {8, 66, 122}, WATER_LOW = {3, 26, 66};
static uint8_t rayTab[W + 100];

static float sandY(int x) { return H - 21 + 2.6f * fsin(x * 0.034f + 0.6f) + 1.3f * fsin(x * 0.083f); }
static float sandLine[W];

static void drawWater() {
  static const uint8_t bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  if (dark) {  // khoi kinh: nen den de phan nen trong suot
    for (int y = 0; y < H; ++y) memset(scr[y], 0, W * 2);
    return;
  }
  for (int i = 0; i < W + 100; ++i) {
    float v = fsin(i * 0.052f + tNow * 0.22f) + 0.7f * fsin(i * 0.117f - tNow * 0.31f) + 0.45f * fsin(i * 0.23f + tNow * 0.47f);
    v = clampf(v * 0.6f - 0.15f, 0, 1);
    rayTab[i] = (uint8_t)(v * 62);
  }
  for (int y = 0; y < H; ++y) {
    float k = (float)y / H;
    Col c = k < 0.45f ? mixc(WATER_TOP, WATER_MID, k / 0.45f) : mixc(WATER_MID, WATER_LOW, (k - 0.45f) / 0.55f);
    int fade = (int)(256 * clampf(1.0f - k * 1.15f, 0, 1));
    const uint8_t *ray = rayTab + (y * 90) / H;
    const uint8_t *bay = bayer + (y & 3) * 4;
    uint16_t *p = scr[y];
    for (int x = 0; x < W; ++x) {
      int l = (ray[x] * fade) >> 8, d = bay[x & 3];
      int r = c.r + (l >> 1) + (d >> 1), g = c.g + l + (d >> 2), b = c.b + l + (d >> 1);
      *p++ = pack(c8(r), c8(g), c8(b));
    }
  }
  // mat nuoc
  for (int x = 0; x < W; ++x) {
    float s = 5 + 1.6f * fsin(x * 0.07f + tNow * 1.3f) + 1.0f * fsin(x * 0.15f - tNow * 1.9f);
    for (int y = 0; y < (int)s; ++y) blend(x, y, {168, 226, 240}, 90);
    blend(x, (int)s, {235, 252, 255}, 200);
    blend(x, (int)s + 1, {150, 220, 240}, 90);
  }
}

static void drawSand() {
  float dim = dark ? 0.72f : 1.0f;
  for (int x = 0; x < W; ++x) {
    float top = sandLine[x];
    for (int y = (int)top; y < H; ++y) {
      float k = (y - top) / 28.0f;
      int n = noise8(x, y);
      Col c = mixc({222, 196, 142}, {134, 100, 70}, clampf(k, 0, 1));
      float l = 0.86f + n / 1100.0f + 0.05f * fsin(y * 1.1f + x * 0.09f);
      if (n > 246) l += 0.22f;
      if (n < 8) l -= 0.30f;
      // van sang lap lanh tren day
      float ca = fsin(x * 0.13f + tNow * 0.9f + y * 0.10f) + fsin(x * 0.07f - tNow * 0.7f - y * 0.16f);
      if (ca > 1.0f) l += (ca - 1.0f) * 0.22f;
      float cov = clampf(y - top + 1, 0, 1);
      blend(x, y, lit(c, l * dim), (int)(cov * 255));
    }
  }
}

static void drawRock(float cx, float base, float rx, float ry, Col c) {
  for (int y = (int)(base - ry); y <= (int)base + 5; ++y)
    for (int x = (int)(cx - rx) - 1; x <= (int)(cx + rx) + 1; ++x) {
      float dx = (x - cx) / rx, dy = (y - base) / ry;
      float bump = 0.05f * fsin(x * 0.45f + cx) + 0.04f * fsin(y * 0.6f + x * 0.22f);
      float d = dx * dx + dy * dy + bump;
      if (d > 1.0f) continue;
      float l = 0.62f - 0.55f * dy - 0.28f * dx + noise8(x >> 1, y >> 1) / 1500.0f;
      Col q = lit(c, clampf(l, 0.25f, 1.35f));
      if (dy < -0.45f && noise8(x, y + 77) > 120) q = mixc(q, {70, 140, 60}, 0.5f);  // reu
      blend(x, y, q, (int)(clampf((1.0f - d) * rx * 0.5f, 0, 1) * 255));
    }
}

// ---------- Cay ----------
static void blade(float xb, float yb, float h, float w, float lean, float ph, Col c, bool bulb) {
  float x = xb;
  int n = (int)h;
  for (int i = 0; i < n; ++i) {
    float k = i / h;
    x = xb + lean * k + fsin(tNow * 0.95f + ph + k * 2.6f) * k * k * (4 + h * 0.07f);
    float ww = bulb ? w * (1 - 0.35f * k) : w * (0.55f + 1.4f * k) * (1 - k * k * k);
    softSpan(x, (int)yb - i, ww < 0.4f ? 0.4f : ww, lit(c, 0.55f + 0.65f * k), 245);
  }
  if (bulb) {
    disc(x, yb - n, w * 1.15f, lit(c, 1.35f), 250);
    disc(x - 0.5f, yb - n - 0.7f, w * 0.4f, {255, 235, 240}, 190);
  }
}
static void leafy(float xb, float yb, float h, float ph, Col c) {
  int n = (int)h;
  for (int i = 0; i < n; ++i) {
    float k = i / h;
    float x = xb + fsin(tNow * 0.8f + ph + k * 2.1f) * k * k * 7;
    int y = (int)yb - i;
    softSpan(x, y, 0.8f, lit(c, 0.6f), 255);
    if (i > 5 && i % 6 == 0) {
      float len = 10.5f * (1 - 0.55f * k);
      for (int side = -1; side <= 1; side += 2) {
        float flap = 0.55f + 0.15f * fsin(tNow * 1.1f + ph + i);
        for (float j = 0; j < len; j += 0.7f) {
          float t = j / len, th = 2.1f * fsin(t * 3.0f + 0.12f);
          float ly = y - j * flap + j * j * 0.045f;
          for (int q = (int)floorf(-th); q <= (int)ceilf(th); ++q)
            blend((int)(x + side * j), (int)(ly + q), lit(c, 0.75f + 0.45f * k - q * 0.09f + (q == 0 ? 0.2f : 0)),
                  (int)(clampf(th + 0.6f - fabsf((float)q), 0, 1) * 240));
        }
      }
    }
  }
}

static void plantsBack() {
  float f = H - 16;
  static const Col g1 = {58, 150, 74}, g2 = {38, 118, 84};
  blade(8, f, 84, 2.1f, 6, 0.5f, g2, false);
  blade(27, f, 92, 2.2f, 7, 0.2f, g2, false);
  blade(34, f, 118, 2.4f, -4, 1.1f, g1, false);
  blade(42, f, 78, 2.0f, 9, 2.0f, g2, false);
  blade(272, f, 88, 2.2f, -8, 3.1f, g2, false);
  blade(280, f, 124, 2.5f, 3, 4.0f, g1, false);
  blade(288, f, 98, 2.2f, -5, 5.2f, g1, false);
  blade(308, f, 106, 2.3f, -6, 2.6f, g2, false);
  leafy(236, f, 74, 1.7f, {196, 66, 92});
  leafy(250, f, 52, 2.9f, {214, 88, 84});
  leafy(68, f, 58, 0.4f, {112, 186, 62});
  leafy(144, f, 36, 1.2f, {112, 186, 62});
}
static void plantsFront() {
  float f = H - 10;
  for (int i = 0; i < 13; ++i) {  // hai quy
    float k = (i - 6) / 6.0f;
    blade(104 + k * 8, f - 3 - (1 - k * k) * 3, 23 - 7 * k * k + (i % 3) * 2.5f, 1.8f, k * 13, i * 0.9f,
          i & 1 ? Col{214, 116, 176} : Col{176, 92, 190}, true);
  }
  blade(20, H - 3, 36, 2.0f, 7, 0.9f, {92, 184, 82}, false);
  blade(26, H - 2, 26, 1.8f, 11, 2.2f, {70, 158, 78}, false);
  blade(300, H - 3, 40, 2.0f, -8, 1.6f, {92, 184, 82}, false);
  blade(294, H - 2, 26, 1.8f, -12, 3.3f, {70, 158, 78}, false);
}

// ---------- Ca ----------
struct Species {
  float len, hr;        // chieu dai than, ti le cao/dai
  float tail, tailH;    // dai duoi, xoe duoi
  float fork;           // do che duoi
  float dors, anal;     // vay lung, vay bung
  float speed;
  Col back, mid, belly, fin;
};
static const Species SPEC[KIND_COUNT] = {
    /*CLOWN*/ {31, 0.50f, 0.42f, 0.36f, 0.05f, 0.22f, 0.18f, 15, {214, 74, 12}, {255, 122, 20}, {255, 176, 70}, {255, 128, 24}},
    /*TANG */ {36, 0.56f, 0.42f, 0.50f, 0.45f, 0.17f, 0.15f, 21, {20, 48, 190}, {32, 92, 240}, {70, 146, 255}, {255, 214, 30}},
    /*ANGEL*/ {31, 0.74f, 0.42f, 0.44f, 0.12f, 1.25f, 1.35f, 11, {206, 178, 84}, {246, 236, 196}, {255, 252, 240}, {250, 222, 130}},
    /*GOLD */ {32, 0.56f, 0.75f, 0.62f, 0.55f, 0.36f, 0.26f, 12, {226, 72, 10}, {255, 140, 30}, {255, 214, 130}, {255, 156, 70}},
    /*BETTA*/ {27, 0.36f, 1.10f, 0.95f, 0.05f, 0.80f, 0.85f, 10, {70, 24, 150}, {116, 48, 214}, {170, 100, 240}, {226, 40, 128}},
    /*TETRA*/ {16, 0.33f, 0.42f, 0.42f, 0.65f, 0.26f, 0.22f, 25, {40, 70, 96}, {120, 150, 160}, {226, 232, 230}, {230, 120, 110}},
};

struct Fish {
  Kind kind;
  float x, y, vx, vy, tx, ty;
  float turn;   // -1..1 huong mat, di qua 0 khi quay dau
  float phase, scale, z, think, full;
};
static const int MAX_FISH = 24;
static Fish fish[MAX_FISH];
static int fishCount = 0;

static Col pattern(Kind k, float u, float v, Col c) {
  switch (k) {
    case CLOWN: {
      float bend = 0.10f * (1 - v * v);
      float d0 = fabsf(u - 0.42f - bend), d1 = fabsf(u + 0.22f - bend * 1.6f), d2 = fabsf(u + 0.86f);
      float d = d0 - 0.11f;
      if (d1 - 0.12f < d) d = d1 - 0.12f;
      if (d2 - 0.07f < d) d = d2 - 0.07f;
      if (d < 0) return {250, 250, 246};
      if (d < 0.07f) return {24, 14, 12};
      return c;
    }
    case TANG: {
      float e = (u + 0.12f) * (u + 0.12f) * 2.2f + (v + 0.12f) * (v + 0.12f) * 1.6f;
      if ((v < -0.45f && u < 0.55f && u > -0.95f) || (e > 0.42f && e < 0.95f && u < 0.05f && v < 0.55f)) return {10, 14, 48};
      return c;
    }
    case ANGEL: {
      if (fabsf(u - 0.56f) < 0.07f || fabsf(u - 0.02f) < 0.10f || fabsf(u + 0.62f) < 0.09f) return {34, 30, 40};
      return c;
    }
    case GOLD: {
      float s = fsin(u * 5.0f + 1.0f) + fsin(v * 3.0f + u * 2.0f);
      if (s > 1.15f) return mixc(c, {255, 250, 240}, 0.85f);
      return c;
    }
    case TETRA:
      if (v > -0.55f && v < 0.08f && u > -0.85f) return {40, 226, 255};
      if (v >= 0.08f && u < 0.12f) return {240, 36, 46};
      return c;
    default: return c;
  }
}

static float profile(float t) {  // t: 0 goc duoi, 1 mui
  if (t < 0.60f) {
    float s = t / 0.60f;
    return 0.26f + 0.74f * s * s * (3 - 2 * s);
  }
  float s = (t - 0.60f) / 0.40f;
  return sqrtf(clampf(1 - s * s, 0, 1));
}

static void drawFish(const Fish &f) {
  const Species &S = SPEC[f.kind];
  float L = S.len * f.scale, hl = L * 0.5f, hh = L * S.hr * 0.5f;
  float sx = fabsf(f.turn);
  if (sx < 0.16f) sx = 0.16f;
  float dir = f.turn < 0 ? -1 : 1;
  float ex = hl * sx;
  float wag = fsin(f.phase);
  float tl = S.tail * 2 * (0.80f + 0.20f * wag);  // duoi quat: co ngan theo phoi canh
  float tilt = clampf(f.vy / (fabsf(f.vx) + 9.0f), -0.45f, 0.45f) * dir;
  float hz = dark ? 0 : (1 - f.z) * 0.42f;
  float dim = 0.80f + 0.20f * f.z;
  Col water = mixc(WATER_MID, WATER_LOW, clampf(f.y / H, 0, 1));
#define TONE(c, l) mixc(lit(c, (l) * dim), water, hz)

  int d0 = (int)floorf(-ex * (1 + tl)) - 1, d1 = (int)ceilf(ex) + 1;
  for (int d = d0; d <= d1; ++d) {
    float u = d / ex;  // +1 mui, -1 goc duoi
    if (u > 1.02f || u < -1 - tl) continue;
    int px = (int)lroundf(f.x + d * dir);
    if ((unsigned)px >= (unsigned)W) continue;
    float back = (1 - u) * 0.5f;
    float cy = f.y + d * dir * tilt + fsin(f.phase - back * 2.2f) * back * back * L * 0.030f;

    if (u < -1) {  // vay duoi
      float q = (-1 - u) / tl;
      float half = hh * 0.26f + (L * S.tailH * 0.5f - hh * 0.26f) * sqrtf(q);
      if (f.kind == BETTA || f.kind == GOLD) half *= 1 + 0.10f * fsin(f.phase * 0.6f + q * 4);
      float droop = (f.kind == BETTA || f.kind == GOLD) ? q * q * L * 0.12f : 0;
      for (int y = (int)floorf(cy + droop - half); y <= (int)ceilf(cy + droop + half); ++y) {
        float v = (y - cy - droop) / (half + 0.01f), av = fabsf(v);
        float lim = 1 - S.fork * (1 - av) - 0.10f * av * av;
        float a = clampf((lim - q) * tl * ex + 0.4f, 0, 1) * clampf(half + 0.5f - fabsf(y - cy - droop), 0, 1);
        if (a <= 0) continue;
        float ray = 0.82f + 0.20f * fsin(v * 15 + 1) + 0.10f * wag;
        Col c = S.fin;
        int al = 215;
        if (f.kind == CLOWN && q > 0.72f) c = {30, 16, 14};
        if (f.kind == BETTA) { c = mixc(S.back, S.fin, clampf(q * 1.3f, 0, 1)); if (q > 0.84f) c = {90, 210, 255}; al = 205; }
        if (f.kind == GOLD) { c = mixc(S.fin, {255, 236, 214}, q * 0.8f); al = 215 - (int)(q * 90); }
        if (f.kind == TETRA) al = 120;
        blend(px, y, TONE(c, ray), (int)(a * al));
      }
      continue;
    }

    float h = hh * profile((u + 1) * 0.5f);
    // vay lung / vay bung
    float fd = 0, fa = 0;
    if (f.kind == ANGEL) {  // vay dai vuot ve sau
      if (u < 0.30f) {
        float s = (0.30f - u) / 1.10f;                       // cao dan toi u = -0.80 roi vat nhon
        float g = s < 1 ? s * sqrtf(s) : clampf((1 + u) / 0.20f, 0, 1);
        fd = S.dors * hh * g;
        fa = S.anal * hh * g;
      }
    } else if (f.kind == BETTA) {
      if (u < 0.35f) { float s = (0.35f - u) / 1.35f; fa = S.anal * hh * 2.0f * sqrtf(s); }
      if (u < 0.0f) fd = S.dors * hh * 1.6f * sqrtf(-u);
    } else {
      if (u < 0.50f && u > -0.80f) { float s = (u + 0.80f) / 1.30f; fd = S.dors * hh * 2 * sqrtf(clampf(s * (1 - s) * 4, 0, 1)); }
      if (u < 0.00f && u > -0.80f) { float s = (u + 0.80f) / 0.80f; fa = S.anal * hh * 2 * sqrtf(clampf(s * (1 - s) * 4, 0, 1)); }
    }
    Col fc = f.kind == TANG ? S.back : S.fin;
    float fr = 0.85f + 0.22f * fsin(u * 24);
    int fal = f.kind == TETRA ? 90 : 205;
    for (int side = 0; side < 2; ++side) {
      float fh = side ? fa : fd;
      if (fh < 0.3f) continue;
      fh *= 1 + 0.08f * fsin(f.phase * 0.5f + u * 3);
      for (int j = 0; j <= (int)ceilf(fh) + 1; ++j) {
        float a = clampf(fh + 0.5f - j, 0, 1), e = j / (fh + 0.01f);
        Col c = fc;
        if (f.kind == CLOWN && e > 0.68f) c = {30, 16, 14};
        if (f.kind == BETTA) c = e > 0.82f ? Col{90, 210, 255} : mixc(S.back, S.fin, clampf(e * 1.2f, 0, 1));
        if (f.kind == ANGEL && e < 0.9f && fabsf(u + 0.62f) < 0.09f) c = {60, 52, 60};
        int y = side ? (int)lroundf(cy + h + j - 1) : (int)lroundf(cy - h - j + 1);
        blend(px, y, TONE(c, fr), (int)(a * (f.kind == ANGEL ? 225 - (int)(e * 80) : fal)));
      }
    }
    // than
    for (int y = (int)floorf(cy - h); y <= (int)ceilf(cy + h); ++y) {
      float a = clampf(h + 0.5f - fabsf(y - cy), 0, 1);
      if (a <= 0) continue;
      float v = (y - cy) / (hh + 0.01f), vn = (y - cy) / (h + 0.01f);
      Col c = vn < 0 ? mixc(S.mid, S.back, clampf(-vn * 1.1f, 0, 1)) : mixc(S.mid, S.belly, clampf(vn, 0, 1));
      c = pattern(f.kind, u, f.kind == TETRA ? vn : v, c);
      float l = 1.0f - 0.30f * vn * vn;
      float gl = 1 - fabsf(vn + 0.42f) * 3.2f;
      if (gl > 0) l += gl * 0.22f;
      if (L > 24 && u < 0.35f) l += 0.06f * fsin(u * hl * 1.9f + ((y & 2) ? 1.6f : 0));  // vay
      if (u > 0.40f && u < 0.46f && L > 24) l -= 0.12f;                                // mang
      blend(px, y, TONE(c, l), (int)(a * 255));
    }
  }

  // vay nguc
  if (f.kind != TETRA && sx > 0.4f) {
    float fl = 0.35f + 0.45f * fsin(f.phase * 0.7f);
    float bx = f.x + 0.22f * ex * dir, by = f.y + hh * 0.30f + 0.22f * ex * dir * tilt;
    float len = L * 0.20f;
    for (float j = 0; j < len; j += 0.6f) {
      float th = len * 0.34f * fsin(j / len * 2.6f + 0.35f);
      for (int q = (int)-th; q <= (int)th; ++q)
        blend((int)lroundf(bx - dir * j * sx), (int)lroundf(by + j * fl + q), TONE(S.fin, 1.12f - 0.12f * (q & 1)), 190);
    }
  }
  // mat
  float eu = f.kind == ANGEL ? 0.66f : 0.64f;
  float er = clampf(hh * (f.kind == ANGEL ? 0.13f : 0.21f), 0.9f, 2.7f);
  float exx = f.x + eu * ex * dir, ey = f.y - hh * 0.16f + eu * ex * dir * tilt;
  if (er > 1.1f) disc(exx, ey, er, TONE((Col{250, 248, 235}), 1), 255);
  disc(exx + dir * 0.2f, ey, er * 0.66f, {8, 8, 14}, 255);
  if (er > 1.5f) blend((int)lroundf(exx + dir * 0.2f - 0.5f), (int)lroundf(ey - 0.9f), {255, 255, 255}, 235);
#undef TONE
}

// ---------- Thuc an, bong bong ----------
struct Flake { float x, y, ph; bool on; };
static const int MAX_FLAKE = 14;
static Flake flake[MAX_FLAKE];
struct Bubble { float x, y, r, ph, sp; };
static const int MAX_BUB = 18;
static Bubble bub[MAX_BUB];

static void feed() {
  float cx = rnd(70, W - 70);
  int n = 7;
  for (int i = 0; i < MAX_FLAKE && n; ++i)
    if (!flake[i].on) { flake[i] = {cx + rnd(-34, 34), rnd(3, 14), rnd(0, 6), true}; --n; }
}
static void resetBubble(Bubble &b, bool any) {
  int src = rng() % 5;
  b.x = src < 3 ? 176 + rnd(-2, 2) : (src == 3 ? 52.0f : 262.0f);
  b.y = any ? rnd(10, H - 30) : H - 24 + rnd(0, 40);
  b.r = rnd(0.9f, 3.4f);
  b.sp = 16 + b.r * 7;
  b.ph = rnd(0, 6.28f);
}
static void drawBubble(const Bubble &b) {
  if (b.y > H - 24) return;
  float grow = b.r * (1.15f - 0.35f * b.y / H);
  float bx = b.x + fsin(tNow * 2.4f + b.ph) * 2.2f;
  for (int y = (int)(b.y - grow - 1); y <= (int)(b.y + grow + 1); ++y)
    for (int x = (int)(bx - grow - 1); x <= (int)(bx + grow + 1); ++x) {
      float d = sqrtf((x - bx) * (x - bx) + (y - b.y) * (y - b.y));
      float ring = clampf(1.1f - fabsf(d - grow + 0.4f), 0, 1);
      if (d < grow + 0.6f) blend(x, y, {190, 236, 255}, (int)(ring * 190 + 26));
    }
  if (grow > 1.6f) blend((int)(bx - grow * 0.35f), (int)(b.y - grow * 0.4f), {255, 255, 255}, 240);
}

// ---------- Mo phong ----------
static float schoolX = 80, schoolY = 70, schoolT = 0;

static void newTarget(Fish &f) {
  f.tx = rnd(EDGE + 8, W - EDGE - 8);
  float lo = 24, hi = H - 38;
  if (f.kind == CLOWN) lo = H * 0.45f;
  if (f.kind == BETTA) hi = H * 0.55f;
  f.ty = rnd(lo, hi);
  f.think = rnd(3.5f, 8);
}

static void initScene() {
  dark = VIEW[mode].dark;
  for (int y = 0; y < H; ++y) scr[y] = band[y / BAND_H] + (y % BAND_H) * W;
  for (int i = 0; i < BANDS; ++i) memset(band[i], 0, W * BAND_H * 2);
  for (int x = 0; x < W; ++x) sandLine[x] = sandY(x);
  fishCount = 0;
  for (int k = 0; k < KIND_COUNT; ++k)
    for (int i = 0; i < POPULATION[k] && fishCount < MAX_FISH; ++i) {
      Fish &f = fish[fishCount++];
      f.kind = (Kind)k;
      f.x = rnd(EDGE, W - EDGE);
      newTarget(f);
      f.y = f.ty;
      f.vx = rnd(-8, 8);
      f.vy = 0;
      f.turn = f.vx < 0 ? -1 : 1;
      f.phase = rnd(0, 6);
      f.scale = (k == CLOWN && i) ? 0.76f : rnd(0.92f, 1.08f);
      f.z = k == TETRA ? rnd(0.25f, 0.6f) : 0.35f + 0.65f * (float)((k * 3 + i) % 6) / 5;
      f.full = 0;
    }
  // xa ve truoc, gan ve sau
  for (int i = 1; i < fishCount; ++i)
    for (int j = i; j > 0 && fish[j].z < fish[j - 1].z; --j) { Fish t = fish[j]; fish[j] = fish[j - 1]; fish[j - 1] = t; }
  for (int i = 0; i < MAX_BUB; ++i) resetBubble(bub[i], true);
  for (int i = 0; i < MAX_FLAKE; ++i) flake[i].on = false;
}

static void step(float dt) {
  tNow += dt;
  if (tNow > 6283.1853f) tNow -= 6283.1853f;
  schoolT -= dt;
  if (schoolT < 0) { schoolX = rnd(50, W - 50); schoolY = rnd(38, H - 60); schoolT = rnd(4, 8); }

  for (int i = 0; i < MAX_FLAKE; ++i) {
    Flake &k = flake[i];
    if (!k.on) continue;
    k.y += dt * 11;
    k.x += fsin(tNow * 2 + k.ph) * dt * 7;
    if (k.y > H - 20) k.on = false;
  }
  for (int i = 0; i < MAX_BUB; ++i) {
    bub[i].y -= bub[i].sp * dt;
    if (bub[i].y < (dark ? -4 : 7)) resetBubble(bub[i], false);
  }

  for (int i = 0; i < fishCount; ++i) {
    Fish &f = fish[i];
    const Species &S = SPEC[f.kind];
    f.think -= dt;
    f.full -= dt;
    if (f.think < 0 || (fabsf(f.tx - f.x) < 7 && fabsf(f.ty - f.y) < 7)) newTarget(f);
    float gx = f.tx, gy = f.ty, sp = S.speed;
    if (f.kind == TETRA) {
      gx = schoolX + fsin(i * 2.4f + tNow * 0.35f) * 26;
      gy = schoolY + fsin(i * 1.7f + 1 + tNow * 0.28f) * 15;
    }
    // tim thuc an gan nhat; mieng ca nam truoc tam than
    float mouth = f.turn * S.len * f.scale * 0.45f;
    int best = -1;
    float bd = 1e9f;
    if (f.full < 0)
      for (int j = 0; j < MAX_FLAKE; ++j)
        if (flake[j].on) {
          float dx = flake[j].x - f.x - mouth, dy = flake[j].y - f.y, d = dx * dx + dy * dy;
          if (d < bd) { bd = d; best = j; }
        }
    if (best >= 0) {
      if (bd < 22) { flake[best].on = false; f.full = rnd(1.0f, 3.0f); }
      gx = flake[best].x - mouth * 0.8f;
      gy = flake[best].y;
      sp *= 2.3f;
    }
    float dx = gx - f.x, dy = gy - f.y, d = sqrtf(dx * dx + dy * dy) + 0.01f;
    float want = sp * clampf(d / 22, 0.22f, 1);
    float ax = dx / d * want - f.vx, ay = dy / d * want * 0.7f - f.vy;
    for (int j = 0; j < fishCount; ++j) {  // tranh nhau
      if (j == i) continue;
      float ox = f.x - fish[j].x, oy = f.y - fish[j].y, r = (S.len + SPEC[fish[j].kind].len) * 0.42f, q = ox * ox + oy * oy;
      if (q < r * r) { float m = sqrtf(q) + 0.1f, p = (1 - m / r) * 13; ax += ox / m * p; ay += oy / m * p; }
    }
    float rate = clampf(dt * (best >= 0 ? 3.2f : 1.5f), 0, 1);
    f.vx += ax * rate;
    f.vy += ay * rate;
    f.x = clampf(f.x + f.vx * dt, 14, W - 14);
    f.y = clampf(f.y + f.vy * dt, 18, H - 30);
    // quay dau muot, co vung chet de khong lac qua lac lai
    float face = f.vx > 1.6f ? 1 : (f.vx < -1.6f ? -1 : (f.turn < 0 ? -1.0f : 1.0f));
    float tr = dt * 3.4f;
    f.turn = f.turn < face ? (f.turn + tr > face ? face : f.turn + tr) : (f.turn - tr < face ? face : f.turn - tr);
    float v = sqrtf(f.vx * f.vx + f.vy * f.vy);
    f.phase += dt * (3.0f + v * (f.kind == TETRA ? 0.42f : 0.30f));
    if (f.phase > 628.31853f) f.phase -= 628.31853f;
  }
}

static void render() {
  drawWater();
  plantsBack();
  drawRock(186, H - 14, 26, 23, {112, 116, 128});
  drawRock(163, H - 11, 14, 13, {128, 110, 104});
  drawSand();
  drawRock(222, H - 7, 9, 7, {140, 128, 118});
  drawRock(64, H - 6, 7, 5, {120, 116, 122});
  for (int i = 0; i < fishCount; ++i)
    if (fish[i].z < 0.62f) drawFish(fish[i]);
  for (int i = 0; i < MAX_BUB; ++i) drawBubble(bub[i]);
  plantsFront();
  for (int i = 0; i < fishCount; ++i)
    if (fish[i].z >= 0.62f) drawFish(fish[i]);
  for (int i = 0; i < MAX_FLAKE; ++i)
    if (flake[i].on) disc(flake[i].x, flake[i].y, 1.3f, i & 1 ? Col{255, 170, 60} : Col{236, 92, 60}, 255);
}

static bool beginScene() {
  for (int i = 0; i < 256; ++i) sinTab[i] = sinf(i * 6.2831853f / 256);
  for (int i = 0; i < BANDS; ++i) {
    band[i] = (uint16_t *)malloc(W * BAND_H * 2);
    if (!band[i]) return false;
  }
  initScene();
  return true;
}

#ifdef ARDUINO
// ---------- Phan cung ----------
void setup() {
  Serial.begin(115200);
  pinMode(TFT_BLK, OUTPUT);
  digitalWrite(TFT_BLK, LOW);
  pinMode(BTN_BOOT, INPUT_PULLUP);
  rngState = esp_random() | 1;
  prefs.begin("aquarium", false);
  mode = prefs.getInt("view", 0) % VIEWS;
  if (!gfx->begin(40000000)) Serial.println("LOI: khong khoi dong duoc man hinh");
  gfx->setRotation(VIEW[mode].rot);
  gfx->fillScreen(0);
  if (!beginScene()) {
    Serial.println("LOI: thieu RAM");
    while (true) delay(1000);
  }
  digitalWrite(TFT_BLK, HIGH);
  Serial.printf("Be ca san sang: %s, RAM trong %u\n", VIEW[mode].name, (unsigned)ESP.getFreeHeap());
}

static void handleButton() {
  static uint32_t downAt = 0;
  static bool down = false, held = false;
  bool now = digitalRead(BTN_BOOT) == LOW;
  uint32_t ms = millis();
  if (now && !down) { down = true; held = false; downAt = ms; }
  if (now && down && !held && ms - downAt > 1000) {
    held = true;
    mode = (mode + 1) % VIEWS;
    prefs.putInt("view", mode);
    gfx->setRotation(VIEW[mode].rot);
    initScene();
    Serial.printf("Che do: %s\n", VIEW[mode].name);
  }
  if (!now && down) {
    down = false;
    if (!held && ms - downAt > 25) { feed(); Serial.println("Cho ca an"); }
  }
}

void loop() {
  static uint32_t last = millis(), stat = millis();
  static int frames = 0;
  uint32_t now = millis();
  float dt = (now - last) / 1000.0f;
  last = now;
  handleButton();
  step(dt > 0.08f ? 0.08f : dt);
  render();
  for (int i = 0; i < BANDS; ++i) gfx->draw16bitRGBBitmap(0, i * BAND_H, band[i], W, i == BANDS - 1 ? H - i * BAND_H : BAND_H);
  ++frames;
  if (now - stat > 5000) {
    Serial.printf("%.1f fps, RAM trong %u\n", frames * 1000.0f / (now - stat), (unsigned)ESP.getFreeHeap());
    frames = 0;
    stat = now;
  }
}
#endif
