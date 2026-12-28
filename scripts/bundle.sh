#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 scripts/prepare-audio.py
test -x build/emberwild
SDL=/opt/homebrew/opt/sdl3/lib/libSDL3.0.dylib
test -f "$SDL"
mkdir -p dist
stage=$(mktemp -d dist/.bundle.XXXXXX)
trap 'rm -rf "$stage"' EXIT
app="$stage/Emberwild 3D.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Frameworks" "$app/Contents/Resources"
cp build/emberwild "$app/Contents/MacOS/emberwild"
cp "$SDL" "$app/Contents/Frameworks/libSDL3.0.dylib"
chmod u+w "$app/Contents/Frameworks/libSDL3.0.dylib"
install_name_tool -id @rpath/libSDL3.0.dylib "$app/Contents/Frameworks/libSDL3.0.dylib"
install_name_tool -change "$SDL" @executable_path/../Frameworks/libSDL3.0.dylib "$app/Contents/MacOS/emberwild"
sh scripts/icon.sh
cp build/Emberwild.icns "$app/Contents/Resources/Emberwild.icns"
if test -d assets/audio; then
  mkdir "$app/Contents/Resources/audio"
  cp assets/audio/*.wav assets/audio/CREDITS.md assets/audio/SOURCES.json "$app/Contents/Resources/audio/"
fi
cp /opt/homebrew/opt/sdl3/LICENSE.txt "$app/Contents/Resources/SDL3-LICENSE.txt"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Emberwild 3D</string>
<key>CFBundleDisplayName</key><string>Emberwild 3D</string>
<key>CFBundleExecutable</key><string>emberwild</string>
<key>CFBundleIdentifier</key><string>local.emberwild.3d-preview</string>
<key>CFBundleIconFile</key><string>Emberwild.icns</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.3.5</string>
<key>CFBundleVersion</key><string>8</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
codesign --force --sign - "$app/Contents/Frameworks/libSDL3.0.dylib"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
if test -e "dist/Emberwild 3D.app"; then
  echo "Existing bundle preserved; move it aside before rebuilding." >&2
  exit 1
fi
mv "$app" "dist/Emberwild 3D.app"
echo "Open dist/Emberwild 3D.app"
