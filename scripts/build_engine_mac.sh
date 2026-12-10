#!/usr/bin/env bash
# Đóng gói illukey-engine (PyInstaller onedir) cho macOS với mô hình custom KeyBPM-Lab v2.
# Kết quả: dist/engine/ (illukey-engine, _internal/, ffmpeg, ffprobe, deno, checkpoints/)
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

# 2) PyInstaller onedir
"$PY" -m PyInstaller --noconfirm --clean --console --name illukey-engine \
  --distpath "$WORK/dist" --workpath "$WORK/pyi" --specpath "$WORK" \
  --paths engine \
  --hidden-import analysis \
  --hidden-import keybpm.engine \
  --collect-all keybpm \
  --collect-all librosa \
  --collect-all lazy_loader \
  --collect-all yt_dlp --collect-all yt_dlp_ejs \
  --exclude-module essentia --exclude-module tensorboard \
  --exclude-module matplotlib --exclude-module tkinter --exclude-module PySide6 \
  engine/illukey_engine.py

rm -rf "$OUT"
mkdir -p "$(dirname "$OUT")"
cp -R "$WORK/dist/illukey-engine" "$OUT"
cp "$WORK/bin/ffmpeg" "$WORK/bin/ffprobe" "$WORK/bin/deno" "$OUT/"
cp -R engine/checkpoints "$OUT/checkpoints"

# 3) Ký ad-hoc từng file thực thi
find "$OUT" -type f \( -perm -u+x -o -name "*.dylib" -o -name "*.so" \) -print0 \
  | xargs -0 codesign --force --sign - --timestamp=none 2>/dev/null || true

echo "Engine OK: $OUT"
"$OUT/illukey-engine" version
