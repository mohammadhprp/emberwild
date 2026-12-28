#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 scripts/prepare-audio.py
test -x build/emberwild
SDL_LINK=/opt/homebrew/opt/sdl3/lib/libSDL3.0.dylib
SDL=$SDL_LINK
SDL_LICENSE=LICENSES/SDL3.txt
if test -n "${SDL_RELEASE_DMG:-}"; then
  sh scripts/prepare-release-sdl.sh "$SDL_RELEASE_DMG"
  SDL=build/release-sdl/libSDL3.0.dylib
  SDL_LICENSE=build/release-sdl/LICENSE.txt
fi
test -f "$SDL" && test -f "$SDL_LICENSE"
mkdir -p dist
stage=$(mktemp -d dist/.bundle.XXXXXX)
trap 'rm -rf "$stage"' EXIT
app="$stage/Emberwild 3D.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Frameworks" "$app/Contents/Resources"
cp build/emberwild "$app/Contents/MacOS/emberwild"
cp "$SDL" "$app/Contents/Frameworks/libSDL3.0.dylib"
chmod u+w "$app/Contents/Frameworks/libSDL3.0.dylib"
install_name_tool -id @rpath/libSDL3.0.dylib "$app/Contents/Frameworks/libSDL3.0.dylib"
install_name_tool -change "$SDL_LINK" @executable_path/../Frameworks/libSDL3.0.dylib "$app/Contents/MacOS/emberwild"
sh scripts/icon.sh
cp build/Emberwild.icns "$app/Contents/Resources/Emberwild.icns"
if test -d assets/audio; then
  mkdir "$app/Contents/Resources/audio"
  cp assets/audio/*.wav assets/audio/CREDITS.md assets/audio/SOURCES.json "$app/Contents/Resources/audio/"
fi
cp "$SDL_LICENSE" "$app/Contents/Resources/SDL3-LICENSE.txt"
cp LICENSE "$app/Contents/Resources/EMBERWILD-LICENSE.txt"
cp LICENSES/Bloodshot.txt "$app/Contents/Resources/BLOODSHOT-LICENSE.txt"
cp THIRD_PARTY_NOTICES.md "$app/Contents/Resources/THIRD_PARTY_NOTICES.md"
if test -n "${SDL_RELEASE_DMG:-}"; then
  cp build/release-sdl/PROVENANCE.txt "$app/Contents/Resources/SDL3-PROVENANCE.txt"
fi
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
<key>CFBundleShortVersionString</key><string>0.3.7</string>
<key>CFBundleVersion</key><string>10</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
minimum=$(python3 - "$app/Contents/MacOS/emberwild" "$app/Contents/Frameworks/libSDL3.0.dylib" <<'PYMIN'
import subprocess,re,sys
versions=[]
for f in sys.argv[1:]:
    output=subprocess.check_output(["otool","-arch","arm64","-l",f],text=True)
    found=re.findall(r"^\s+minos\s+(\d+(?:\.\d+)+)\s*$",output,re.M)
    if not found: raise SystemExit(f"Cannot determine minimum system version: {f}")
    versions.extend(found)
print(max(versions,key=lambda v:tuple(map(int,v.split(".")))))
PYMIN
)
/usr/libexec/PlistBuddy -c "Add :LSMinimumSystemVersion string $minimum" "$app/Contents/Info.plist"
codesign --force --sign - "$app/Contents/Frameworks/libSDL3.0.dylib"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
if test -e "dist/Emberwild 3D.app"; then
  echo "Existing bundle preserved; move it aside before rebuilding." >&2
  exit 1
fi
mv "$app" "dist/Emberwild 3D.app"
echo "Open dist/Emberwild 3D.app"
