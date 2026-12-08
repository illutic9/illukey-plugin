#!/usr/bin/env bash
# Đóng gói illukey-engine (PyInstaller onedir) cho macOS.
# Kết quả: dist/engine/  (illukey-engine, _internal/, ffmpeg, ffprobe, deno, torch_home/)
# Dùng:  PYTHON=python3.12 scripts/build_engine_mac.sh
set -euo pipefail
cd "$(dirname "$0")/.."
PY="${PYTHON:-python3}"
OUT=dist/engine
WORK=build/engine

mkdir -p "$WORK/bin"

# 1) ffmpeg + ffprobe (static, arm64) và deno
if [ ! -x "$WORK/bin/ffmpeg" ]; then
  if [ -n "${FFMPEG_DIR:-}" ]; then
    cp "$FFMPEG_DIR/ffmpeg" "$FFMPEG_DIR/ffprobe" "$WORK/bin/"
  else
    # Bản static arm64 (LGPL/GPL tuỳ nguồn — xem README phần giấy phép)
    curl -fL -o "$WORK/ffmpeg.zip"  "https://ffmpeg.martin-riedl.de/redirect/latest/macos/arm64/release/ffmpeg.zip"
    curl -fL -o "$WORK/ffprobe.zip" "https://ffmpeg.martin-riedl.de/redirect/latest/macos/arm64/release/ffprobe.zip"
    unzip -o "$WORK/ffmpeg.zip"  -d "$WORK/bin"
    unzip -o "$WORK/ffprobe.zip" -d "$WORK/bin"
  fi
fi
if [ ! -x "$WORK/bin/deno" ]; then
  curl -fL -o "$WORK/deno.zip" https://github.com/denoland/deno/releases/latest/download/deno-aarch64-apple-darwin.zip
  unzip -o "$WORK/deno.zip" -d "$WORK/bin"
fi
chmod +x "$WORK/bin/"*

# 2) Checkpoint Beat This (đóng gói sẵn để chạy offline)
CKPT_DIR="$WORK/torch_home/hub/checkpoints"
mkdir -p "$CKPT_DIR"
if [ ! -s "$CKPT_DIR/beat_this-final0.ckpt" ]; then
  curl -fL -o "$CKPT_DIR/beat_this-final0.ckpt" \
    "https://huggingface.co/oulianov/beat_this/resolve/main/final0.ckpt" \
  || curl -fL -o "$CKPT_DIR/beat_this-final0.ckpt" \
    "https://cloud.cp.jku.at/public.php/dav/files/7ik4RrBKTS273gp/final0.ckpt"
fi

# 3) PyInstaller onedir (khởi động nhanh hơn onefile vì không phải giải nén mỗi lần)
"$PY" -m PyInstaller --noconfirm --clean --console --name illukey-engine \
  --distpath "$WORK/dist" --workpath "$WORK/pyi" --specpath "$WORK" \
  --paths engine \
  --hidden-import analysis \
  --collect-all yt_dlp --collect-all yt_dlp_ejs \
  --collect-all beat_this --collect-all soxr --collect-all rotary_embedding_torch \
  --exclude-module essentia --exclude-module tensorboard \
  --exclude-module matplotlib --exclude-module tkinter --exclude-module PySide6 \
  engine/illukey_engine.py

rm -rf "$OUT"
mkdir -p "$(dirname "$OUT")"
cp -R "$WORK/dist/illukey-engine" "$OUT"
cp "$WORK/bin/ffmpeg" "$WORK/bin/ffprobe" "$WORK/bin/deno" "$OUT/"
cp -R "$WORK/torch_home" "$OUT/"

# 4) Ký ad-hoc từng file thực thi (Apple Silicon bắt buộc có chữ ký, ad-hoc là đủ chạy local)
find "$OUT" -type f \( -perm -u+x -o -name "*.dylib" -o -name "*.so" \) -print0 \
  | xargs -0 codesign --force --sign - --timestamp=none 2>/dev/null || true

echo "Engine OK: $OUT"
"$OUT/illukey-engine" version
