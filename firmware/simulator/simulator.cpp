// Chạy firmware Escreen_Fish_App trên máy tính, không cần mạch.
// Đọc các gói lệnh (mỗi dòng một gói, số thập phân) từ stdin rồi xuất ảnh PPM.
//   node packets.js | ./build/simulator build/khung
#include "../Escreen_Fish_App/Escreen_Fish_App.ino"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

static int accepted = 0;
static bool quiet = false;
static void sendEvent(uint8_t kind, uint8_t a, uint8_t b) {
  if (kind == EV_ART_OK) { ++accepted; printf("Be nhan ca %d\n", a | b << 8); }
  if (kind == EV_ART_FAIL) { if (!quiet) printf("Be tu choi ca, ma loi %d\n", a); }
}
static uint16_t screen[BANDS * BAND_H * W];
static void render() {
  for (int i = 0; i < BANDS; ++i) {
    renderBand(i);
    memcpy(screen + i * BAND_H * W, canvas, W * BAND_H * 2);
  }
}
static void save(const std::string &name) {
  FILE *f = fopen(name.c_str(), "wb");
  if (!f) { perror(name.c_str()); exit(1); }
  fprintf(f, "P6 %d %d 255\n", W, H);
  for (int i = 0; i < W * H; ++i) {
    int c = screen[i];
    unsigned char p[3] = {(unsigned char)((c >> 8) & 0xF8), (unsigned char)((c >> 3) & 0xFC), (unsigned char)((c << 3) & 0xF8)};
    fwrite(p, 1, 3, f);
  }
  fclose(f);
}

int main(int argc, char **argv) {
  std::string prefix = argc > 1 ? argv[1] : "khung";
  rngState = 987654321;  // co dinh de lan nao chay cung ra hinh giong nhau
  if (!beginScene()) return 1;
  for (std::string row; std::getline(std::cin, row);) {
    std::stringstream in(row);
    uint8_t b[256];
    int n = 0;
    for (int v; n < 256 && in >> v;) b[n++] = v;
    command(b, n);
  }
  int sent = accepted;
  auto t0 = std::chrono::steady_clock::now();
  const int frames = 1500;  // 60 giay
  for (int i = 0; i < frames; ++i) {
    if (i % 50 == 0 && i < 900) {
      uint8_t f[3] = {OP_FEED, (uint8_t)(i % 256), 6};
      command(f, 3);
    }
    step(0.04f);
    render();
    if (i == 25 || i == 300 || i == 1450) save(prefix + std::to_string(i) + ".ppm");
  }
  double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / frames;
  uint8_t st[64];
  int n = packState(st);
  printf("Trang thai:");
  for (int i = 0; i < n; ++i) printf(" %d", st[i]);
  printf("\n%.2f ms moi khung (tren may tinh)\n", ms);

  quiet = true;
  // Du lieu rac khong duoc lam hong bo nho (ASan se bao neu co)
  for (int i = 0; i < 100000; ++i) {
    uint8_t b[200];
    int m = 1 + (int)rnd(0, 198);
    for (int j = 0; j < m; ++j) b[j] = (uint8_t)rnd(0, 255);
    b[0] = 1 + (int)rnd(0, 5.9f);
    command(b, m);
    if (i % 5000 == 0) { step(0.04f); render(); }
  }
  puts("Chiu duoc 100000 goi rac");
  return sent > 0 ? 0 : 1;
}
