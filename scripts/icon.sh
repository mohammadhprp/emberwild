#!/bin/sh
# Build the macOS icon set from the chosen original 1024px PNG, never overwrite it.
set -eu
cd "$(dirname "$0")/.."
src=assets/icon.png
test -f "$src"
mkdir -p build/Emberwild.iconset
for pt in 16 32 128 256 512; do
  sips -z "$pt" "$pt" "$src" --out "build/Emberwild.iconset/icon_${pt}x${pt}.png" >/dev/null
  px=$((pt * 2))
  sips -z "$px" "$px" "$src" --out "build/Emberwild.iconset/icon_${pt}x${pt}@2x.png" >/dev/null
done
iconutil -c icns build/Emberwild.iconset -o build/Emberwild.icns
