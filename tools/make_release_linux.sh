#!/bin/bash
# Build the Linux / Steam Deck release locally (nothing is uploaded or tagged). Run inside the WSL build
# tree (/root/ts3, synced by tools/wsl_sync.sh) after building linux-amd64-relwithdebinfo:
#   bash tools/make_release_linux.sh [version]
# Makes, from one folder (RecompLauncher's "same folder" rule):
#   dist/topspin3-v<version>-linux-x86_64.tar.gz   always
#   dist/topspin3-v<version>-linux-x86_64.AppImage only with an AppImage type-2 runtime in
#                                                   tools/appimage/runtime-x86_64 (not shipped in the repo)
# Folder: AppRun, topspin3.desktop, topspin3-port.png (+ .DirIcon), recomplauncher.json, README.txt,
# VERSION, licenses/, usr/bin/ (topspin3, librexruntime / librexgpu-xenos, topspin3.toml = the shipped
# settings). No portable.txt: beside the program is usr/bin, which updates replace (and a mounted AppImage
# is read only), so the game writes to RECOMPLAUNCHER_DATA or ~/.local/share/topspin3 (src/topspin3_launcher.cpp).
# No game files, nothing made from the game, no test tools. Built on Ubuntu 24.04 (needs glibc 2.38+;
# SteamOS 3.9 has 2.43) with -march=x86-64-v3 (AVX2).
set -eu
cd "$(dirname "$0")/.."
VERSION="${1:-0.1.0}"
BUILD="${BUILD:-out/build/linux-amd64-relwithdebinfo}"
SDK_OUT="${SDK_OUT:-third_party/rexglue-sdk/out/linux-amd64}"
NAME="topspin3-v$VERSION-linux-x86_64"
OUT="dist/$NAME"
# The schema lives in the Windows checkout's ../_shared (not synced into WSL): check from there.
CHECKOUT="${CHECKOUT:-/mnt/f/Xbox 360 Recomps/Top Spin 3}"
if [ -f "$CHECKOUT/../_shared/recomplauncher-docs/recomplauncher.schema.json" ]; then
  cmp -s packaging/recomplauncher.json "$CHECKOUT/packaging/recomplauncher.json" || { echo "manifest differs from $CHECKOUT: sync first"; exit 1; }
  (cd "$CHECKOUT" && python3 tools/check_manifest.py packaging/recomplauncher.json)
else
  python3 tools/check_manifest.py packaging/recomplauncher.json
fi
rm -rf "$OUT" && mkdir -p "$OUT/usr/bin" "$OUT/licenses"
cp "$BUILD/topspin3" "$SDK_OUT"/librexruntime*.so "$SDK_OUT"/librexgpu-xenos*.so "$OUT/usr/bin/"
strip --strip-debug "$OUT/usr/bin/topspin3" "$OUT"/usr/bin/*.so
cp config/topspin3.runtime.toml "$OUT/usr/bin/topspin3.toml"
cp packaging/AppRun packaging/topspin3.desktop packaging/topspin3-port.png packaging/recomplauncher.json \
   packaging/README.txt "$OUT/"
sed -i 's/\r$//' "$OUT/AppRun" "$OUT/topspin3.desktop"
chmod 755 "$OUT/AppRun" "$OUT/usr/bin/topspin3"
ln -s topspin3-port.png "$OUT/.DirIcon"
printf '%s' "$VERSION" > "$OUT/VERSION"
cp LICENSE "$OUT/licenses/topspin3-pc-port-GPL-3.0.txt"
cp third_party/rexglue-sdk/LICENSE "$OUT/licenses/rexglue-sdk.txt"
for dir in third_party/rexglue-sdk/thirdparty/*/; do
  lib=$(basename "$dir")
  found=$(find "$dir" -maxdepth 1 -type f -iregex '.*/\(license\|copying\|copyright\|notice\|unlicense\)[^/]*' | head -3)
  [ -n "$found" ] || found=$(find "$dir" -maxdepth 2 -type f -iregex '.*/\(license\|copying\|copyright\|unlicense\)[^/]*' | head -3)
  for f in $found; do cp "$f" "$OUT/licenses/$lib-$(basename "$f")"; done
done
tar -C dist -czf "dist/$NAME.tar.gz" "$NAME"
echo "release: dist/$NAME.tar.gz ($(du -h "dist/$NAME.tar.gz" | cut -f1))"
RUNTIME=tools/appimage/runtime-x86_64
if [ -f "$RUNTIME" ]; then
  rm -f "dist/$NAME.squashfs" "dist/$NAME.AppImage"
  mksquashfs "$OUT" "dist/$NAME.squashfs" -root-owned -noappend -comp zstd -quiet -no-progress
  cat "$RUNTIME" "dist/$NAME.squashfs" > "dist/$NAME.AppImage"
  rm "dist/$NAME.squashfs"
  chmod 755 "dist/$NAME.AppImage"
  echo "release: dist/$NAME.AppImage ($(du -h "dist/$NAME.AppImage" | cut -f1))"
else
  echo "no AppImage: put the AppImage type-2 runtime at $RUNTIME (see tools/appimage/README.txt)"
fi
