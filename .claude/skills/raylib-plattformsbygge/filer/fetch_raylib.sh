#!/usr/bin/env bash
# Hämtar raylibs C-källkod (med GLFW) från Go-proxyn och packar upp den i
# third_party/raylib. Paketet gen2brain/raylib-go innehåller hela raylib.
# MALL: byt VERSION och SHA256 om du vill ha en annan raylib. Lista versionerna med
# curl -s https://proxy.golang.org/github.com/gen2brain/raylib-go/raylib/@v/list
set -euo pipefail
VERSION="v0.63.0"   # raylib 6.2
SHA256="94e162ce276d566abf03d2bdc024a6efcff69bfdf108cc6f16776ea8939c2bff"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$HERE/third_party/raylib"
if [ -f "$DEST/src/raylib.h" ]; then
  echo "raylib finns redan i $DEST"; exit 0
fi
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
URL="https://proxy.golang.org/github.com/gen2brain/raylib-go/raylib/@v/${VERSION}.zip"
echo "Hämtar $URL"
curl -sSfL -o "$TMP/raylib.zip" "$URL"
echo "$SHA256  $TMP/raylib.zip" | sha256sum -c -
(cd "$TMP" && unzip -q raylib.zip)
SRC="$TMP/github.com/gen2brain/raylib-go/raylib@${VERSION}"
mkdir -p "$DEST/src"
cp "$SRC"/*.c "$SRC"/*.h "$DEST/src/"
cp -r "$SRC/platforms" "$SRC/external" "$DEST/src/"
cp "$SRC/LICENSE" "$DEST/LICENSE"
cp "$HERE/tools/rglfw.c" "$DEST/src/rglfw.c"
echo "raylib klar i $DEST"
