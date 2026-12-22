// CA KY TU  <o)))><  cho Escreen ESP32 1.47" (ST7789 172x320) + khoi kinh
// Can thu vien: "GFX Library for Arduino". Board: ESP32 Dev Module.
//
// Mac dinh: dat khoi kinh len man hinh, cong USB nam ben PHAI nguoi nhin.
// Nut BOOT: bam 1 lan   = tha thuc an
//           bam 2 lan   = doi so ca (1 -> 2 -> 3)
//           giu 1 giay  = doi huong nhin (xem mang VIEW)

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

struct Col { uint8_t r, g, b; };
struct Fish;  // khai bao truoc cho Arduino IDE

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

static uint16_t *band[BANDS];
static bool dirty[BANDS], wasDirty[BANDS];  // chi gui phan man hinh co thay doi
static int view = 0, fishCount = 1;
static float tNow = 0;

// ---------- Tien ich ----------
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static uint32_t rngState = 0x1234567;
static float rnd(float a, float b) {
  rngState ^= rngState << 13;
  rngState ^= rngState >> 17;
  rngState ^= rngState << 5;
  return a + (b - a) * (float)(rngState & 0xFFFF) / 65535.0f;
}

// Cong sang: net chong len nhau khong bi toi di, hop voi nen den
static inline void glow(int x, int y, Col c, float a) {
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  int k = (int)(a * 256);
  if (k <= 3) return;
  int b = y / BAND_H;
  uint16_t *p = band[b] + (y - b * BAND_H) * W + x;
  int d = *p, r = (d >> 8) & 0xF8, g = (d >> 3) & 0xFC, bl = (d << 3) & 0xF8;
  int nr = (c.r * k) >> 8, ng = (c.g * k) >> 8, nb = (c.b * k) >> 8;
  if (nr > r) r = nr;
  if (ng > g) g = ng;
  if (nb > bl) bl = nb;
  *p = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (bl >> 3);
  dirty[b] = true;
}
static inline float inkAt(float d, float w) {  // loi net + quang sang mo
  float core = clampf(w * 0.5f + 0.5f - d, 0, 1);
  float halo = 1 - d / (w * 0.5f + 3.2f);
  halo = halo > 0 ? halo * halo * 0.34f : 0;
  return core > halo ? core : halo;
}
static void line(float x0, float y0, float x1, float y1, float w, Col c) {
  float m = w * 0.5f + 3.2f, dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy + 0.0001f;
  int xa = (int)floorf(fminf(x0, x1) - m), xb = (int)ceilf(fmaxf(x0, x1) + m);
  int ya = (int)floorf(fminf(y0, y1) - m), yb = (int)ceilf(fmaxf(y0, y1) + m);
  for (int y = ya; y <= yb; ++y)
    for (int x = xa; x <= xb; ++x) {
      float t = clampf(((x - x0) * dx + (y - y0) * dy) / l2, 0, 1);
      float ex = x - x0 - t * dx, ey = y - y0 - t * dy, d2 = ex * ex + ey * ey;
      if (d2 < m * m) glow(x, y, c, inkAt(sqrtf(d2), w));
    }
}
static void ring(float cx, float cy, float r, float w, Col c) {
  float m = r + w * 0.5f + 3.2f;
  for (int y = (int)floorf(cy - m); y <= (int)ceilf(cy + m); ++y)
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
};
static const int MAX_FISH = 3;
static Fish fish[MAX_FISH];

// Dua diem (dx: huong toi mui, dy) cua ky tu o vi tri u vao man hinh.
// Ca than uon theo song chay tu dau xuong duoi.
static float fTilt, fCos;
static void place(const Fish &f, float u, float dx, float dy, float &ox, float &oy) {
  float s = f.scale;
  float back = clampf((48 - u) / 96, 0, 1);
  float amp = 0.8f + 4.2f * back * back;
  float wave = sinf(f.phase - back * 3.6f) * amp;
  float slope = -cosf(f.phase - back * 3.6f) * amp * 0.045f;  // ky tu nghieng theo song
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
static void drawFish(const Fish &f) {
  fTilt = clampf(f.vy / (fabsf(f.vx) + 18), -0.2f, 0.2f) * (f.turn < 0 ? -1 : 1);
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
static const int MAX_FOOD = 8;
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
static void weed(float x, float h, float ph) {
  float px = x, py = H - 3;
  int n = (int)(h / 4);
  for (int i = 1; i <= n; ++i) {
    float k = (float)i / n, y = H - 3 - i * 4;
    float nx = x + sinf(i * 0.72f + ph) * 4.2f + sinf(tNow * 1.1f + ph + k * 2.0f) * k * k * 9;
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
static void initScene() {
  for (int i = 0; i < MAX_FISH; ++i) {
    Fish &f = fish[i];
    f.scale = FISH_SIZE * (i == 0 ? 1.0f : (i == 1 ? 0.72f : 0.58f));
    f.col = FISH_COL[i];
    f.x = rnd(90, W - 90);
    f.y = 45 + i * 30;
    newTarget(f);
    f.vx = f.tx > f.x ? 5 : -5;
    f.vy = 0;
    f.turn = f.vx < 0 ? -1 : 1;
    f.phase = rnd(0, 6);
    f.puff = rnd(1, 3);
  }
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

  for (int i = 0; i < fishCount; ++i) {
    Fish &f = fish[i];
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
      if (bd < 90) { food[best].on = false; addBubble(f.x + mouth, f.y - 6, 2.6f); }
      float side = food[best].x > f.x ? 1 : -1;
      gx = food[best].x - side * 46 * f.scale;
      gy = food[best].y;
      sp *= 2.1f;
    }
    float dx = gx - f.x, dy = gy - f.y, d = sqrtf(dx * dx + dy * dy) + 0.01f;
    float want = sp * clampf(d / 30, 0.25f, 1);
    float ax = dx / d * want - f.vx, ay = dy / d * want * (best >= 0 ? 0.8f : 0.45f) - f.vy;
    for (int j = 0; j < fishCount; ++j)
      if (j != i) {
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

static void render() {
  for (int i = 0; i < BANDS; ++i) {
    wasDirty[i] = dirty[i];
    if (dirty[i]) memset(band[i], 0, W * BAND_H * 2);
    dirty[i] = false;
  }
  weed(92, 46, 0.0f);
  weed(224, 36, 2.1f);
  for (int i = 0; i < MAX_BUB; ++i)
    if (bub[i].on) ring(bub[i].x + sinf(tNow * 2.2f + bub[i].ph) * 2.4f, bub[i].y, bub[i].r, 1.7f, BUBBLE_COL);
  for (int i = 0; i < MAX_FOOD; ++i)
    if (food[i].on) {
      float x = food[i].x + sinf(tNow * 2 + food[i].ph) * 3;
      line(x, food[i].y, x + 0.5f, food[i].y, 3.2f, FOOD_COL);
    }
  for (int i = fishCount - 1; i >= 0; --i) drawFish(fish[i]);
}

static bool beginScene() {
  for (int i = 0; i < BANDS; ++i) {
    band[i] = (uint16_t *)malloc(W * BAND_H * 2);
    if (!band[i]) return false;
    dirty[i] = true;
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
  prefs.begin("glyphfish", false);
  view = prefs.getInt("view", 0) % VIEWS;
  fishCount = 1 + (prefs.getInt("fish", 1) + MAX_FISH - 1) % MAX_FISH;
  if (!gfx->begin(40000000)) Serial.println("LOI: khong khoi dong duoc man hinh");
  gfx->setRotation(VIEW[view].rot);
  gfx->fillScreen(0);
  if (!beginScene()) {
    Serial.println("LOI: thieu RAM");
    while (true) delay(1000);
  }
  digitalWrite(TFT_BLK, HIGH);
  Serial.printf("San sang: %s, %d ca, RAM trong %u\n", VIEW[view].name, fishCount, (unsigned)ESP.getFreeHeap());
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
        fishCount = fishCount % MAX_FISH + 1;
        prefs.putInt("fish", fishCount);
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
  step(dt > 0.1f ? 0.1f : dt);
  render();
  for (int i = 0; i < BANDS; ++i)
    if (dirty[i] || wasDirty[i])
      gfx->draw16bitRGBBitmap(0, i * BAND_H, band[i], W, i == BANDS - 1 ? H - i * BAND_H : BAND_H);
  ++frames;
  if (now - stat > 5000) {
    Serial.printf("%.1f fps, RAM trong %u\n", frames * 1000.0f / (now - stat), (unsigned)ESP.getFreeHeap());
    frames = 0;
    stat = now;
  }
}
#endif
