#!/usr/bin/env bash
# Kiểm tra firmware không cần mạch. Cần: g++, node. Có python3 + Pillow thì xuất thêm PNG.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
for s in ../Escreen_*/Escreen_*.ino; do
  g++ -x c++ -std=gnu++2b -DARDUINO=10607 -Istub -Wall -fsyntax-only "$s"
  echo "Cú pháp ổn: $(basename "$s")"
done
g++ -std=gnu++2a -O1 -g -fsanitize=address,undefined simulator.cpp -o build/simulator
node packets.js | ./build/simulator build/khung
python3 - <<'PY' 2>/dev/null || echo "Ảnh ở build/*.ppm (cài Pillow để có PNG)"
import glob
from PIL import Image
for f in glob.glob("build/khung*.ppm"):
    Image.open(f).resize((960, 516), Image.NEAREST).save(f[:-3] + "png")
print("Ảnh ở firmware/simulator/build/khung*.png")
PY
