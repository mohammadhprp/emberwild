#!/bin/sh
# Extract only the official verified SDL3 Apple Silicon framework slice.
set -eu
cd "$(dirname "$0")/.."
test "$#" -eq 1 || { echo "Usage: $0 /path/to/SDL3-3.4.22.dmg" >&2; exit 1; }
image=$1
expected=9f5e89a9280b25ed82fc74f647d56fc75e5aac10da3e79851db43c9725365231
test "$(shasum -a 256 "$image" | awk '{print $1}')" = "$expected" || { echo 'SDL upstream image checksum mismatch' >&2; exit 1; }
work=$(mktemp -d /tmp/emberwild-release-sdl.XXXXXX)
mounted=0
cleanup() {
  if test "$mounted" -eq 1; then hdiutil detach "$work/mount" >/dev/null || return; fi
  rmdir "$work/mount" 2>/dev/null || true
  rmdir "$work" 2>/dev/null || true
}
trap cleanup EXIT
mkdir "$work/mount"
hdiutil attach -readonly -nobrowse -mountpoint "$work/mount" "$image" >/dev/null
mounted=1
source="$work/mount/SDL3.xcframework/macos-arm64_x86_64/SDL3.framework/Versions/A/SDL3"
test -f "$source"
mkdir -p build/release-sdl
lipo "$source" -thin arm64 -output build/release-sdl/libSDL3.0.dylib
cp "$work/mount/LICENSE.txt" build/release-sdl/LICENSE.txt
test "$(lipo -archs build/release-sdl/libSDL3.0.dylib)" = arm64
{
  echo 'SDL3 3.4.22 official upstream macOS xcframework, arm64 slice'
  echo 'https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22'
  echo "Source DMG SHA256: $expected"
  echo "Extracted arm64 binary SHA256: $(shasum -a 256 build/release-sdl/libSDL3.0.dylib | awk '{print $1}')"
} > build/release-sdl/PROVENANCE.txt
cat build/release-sdl/PROVENANCE.txt
