#!/bin/bash
# Phát lại bộ dữ liệu CSI công khai (Wallhack1.8k, ESP32, 100 Hz, có nhãn) qua mã firmware thật trên máy tính
# và in bảng độ chính xác. Tải về data/ (đã gitignore; ~135 MB, dữ liệu KHÔNG đưa vào repo vì chỉ dùng cho nghiên cứu phi thương mại).
#   ./scripts/eval_dataset.sh            tải (nếu chưa có), biên dịch, chạy
# Cần: curl, unzip, g++ (C++17).
set -e
cd "$(dirname "$0")/.."
DIR=data/wallhack1.8k
URL=https://zenodo.org/api/records/13950918/files/wallhack1.8k.zip/content
if [ ! -d "$DIR/LOS" ]; then
  mkdir -p data
  echo "Đang tải Wallhack1.8k (~135 MB) từ Zenodo..." >&2
  curl -fL --retry 3 -o data/wallhack1.8k.zip "$URL"
  unzip -q -o data/wallhack1.8k.zip -d data
fi
mkdir -p build
g++ -O2 -std=c++17 -Itests/stubs -Ifirmware/WiRadar_C6 -o build/eval_dataset tests/eval_dataset.cpp
./build/eval_dataset "$DIR"
