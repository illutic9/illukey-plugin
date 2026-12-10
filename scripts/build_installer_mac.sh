#!/usr/bin/env bash
# Tạo bộ cài 1-click macOS Apple Silicon: dist/ILLUKEY-macOS-arm64-Installer.pkg
# Yêu cầu đã build sẵn:
#   - build/cmake/ILLUKEY_artefacts/Release/VST3/ILLUKEY.vst3
#   - build/cmake/ILLUKEY_artefacts/Release/AU/ILLUKEY.component
#   - dist/engine/ (kèm illukey-engine, ffmpeg, ffprobe, deno, torch_home/hub/checkpoints/beat_this-final0.ckpt)
set -euo pipefail
cd "$(dirname "$0")/.."

VERSION="${ILLUKEY_VERSION:-1.2.0}"
VST3_SRC="build/cmake/ILLUKEY_artefacts/Release/VST3/ILLUKEY.vst3"
AU_SRC="build/cmake/ILLUKEY_artefacts/Release/AU/ILLUKEY.component"
ENG_SRC="dist/engine"
STAGE="build/pkg"
OUT_PKG="dist/ILLUKEY-macOS-arm64-Installer.pkg"
OUT_PLUGIN_ONLY_PKG="dist/ILLUKEY-macOS-Plugin-Only.pkg"

for p in "$VST3_SRC" "$AU_SRC" "$ENG_SRC/illukey-engine"; do
  if [ ! -e "$p" ]; then
    echo "Thiếu file nguồn: $p" >&2
    exit 1
  fi
done

rm -rf "$STAGE"
mkdir -p "$STAGE/vst3/Library/Audio/Plug-Ins/VST3" \
         "$STAGE/au/Library/Audio/Plug-Ins/Components" \
         "$STAGE/engine/Library/Application Support/ILLUKEY" \
         "$STAGE/pkgs" "$STAGE/scripts"

cp -R "$VST3_SRC" "$STAGE/vst3/Library/Audio/Plug-Ins/VST3/"
cp -R "$AU_SRC"   "$STAGE/au/Library/Audio/Plug-Ins/Components/"
cp -R "$ENG_SRC"  "$STAGE/engine/Library/Application Support/ILLUKEY/engine"

# Ký ad-hoc toàn bộ bundle trước khi đóng gói
codesign --force --deep --sign - --timestamp=none "$STAGE/vst3/Library/Audio/Plug-Ins/VST3/ILLUKEY.vst3"
codesign --force --deep --sign - --timestamp=none "$STAGE/au/Library/Audio/Plug-Ins/Components/ILLUKEY.component"

cp installer/macos/postinstall "$STAGE/scripts/postinstall"
chmod +x "$STAGE/scripts/postinstall"

pkgbuild --root "$STAGE/vst3" \
         --identifier "com.blfillutic.illukey.vst3" \
         --version "$VERSION" \
         --install-location "/" \
         "$STAGE/pkgs/ILLUKEY-VST3.pkg"

pkgbuild --root "$STAGE/au" \
         --identifier "com.blfillutic.illukey.au" \
         --version "$VERSION" \
         --install-location "/" \
         "$STAGE/pkgs/ILLUKEY-AU.pkg"

pkgbuild --root "$STAGE/engine" \
         --scripts "$STAGE/scripts" \
         --identifier "com.blfillutic.illukey.engine" \
         --version "$VERSION" \
         --install-location "/" \
         "$STAGE/pkgs/ILLUKEY-Engine.pkg"

mkdir -p dist
rm -f "$OUT_PKG" "$OUT_PLUGIN_ONLY_PKG"

productbuild --distribution installer/macos/distribution.xml \
             --resources installer/macos \
             --package-path "$STAGE/pkgs" \
             "$OUT_PKG"

productbuild --distribution installer/macos/distribution_plugin_only.xml \
             --resources installer/macos \
             --package-path "$STAGE/pkgs" \
             "$OUT_PLUGIN_ONLY_PKG"

ls -lh "$OUT_PKG" "$OUT_PLUGIN_ONLY_PKG"
echo "Installers OK: $OUT_PKG & $OUT_PLUGIN_ONLY_PKG"
