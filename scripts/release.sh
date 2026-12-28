#!/bin/sh
# Build and verify a local distributable DMG from an already tested bundle.
set -eu
cd "$(dirname "$0")/.."
app=${1:-dist/Emberwild 3D.app}
codesign --verify --deep --strict "$app"
version=$(/usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$app/Contents/Info.plist")
minimum=$(/usr/libexec/PlistBuddy -c 'Print LSMinimumSystemVersion' "$app/Contents/Info.plist")
test "$(lipo -archs "$app/Contents/MacOS/emberwild")" = arm64
test "$(lipo -archs "$app/Contents/Frameworks/libSDL3.0.dylib")" = arm64
mkdir -p dist/releases
name="Emberwild-$version-macos-arm64.dmg"
dest="dist/releases/$name"
test ! -e "$dest" && test ! -e "$dest.sha256"
work=$(mktemp -d /tmp/emberwild-release.XXXXXX)
mounted=0
cleanup() {
  if test "$mounted" -eq 1; then hdiutil detach "$work/mount" >/dev/null || return; fi
  rm -rf "$work"
}
trap cleanup EXIT
mkdir "$work/volume" "$work/mount"
ditto "$app" "$work/volume/Emberwild.app"
ln -s /Applications "$work/volume/Applications"
cat > "$work/volume/Read Me.txt" <<INFO
Emberwild $version — Apple Silicon (arm64)
Minimum deployment target: macOS $minimum
Drag Emberwild.app into Applications and open it.

This community build is ad-hoc signed, not Developer ID signed or notarized.
macOS may block a downloaded app under Gatekeeper. Never disable system
security or install untrusted copies; verify the published SHA-256 first.

The game is local-only, with no network or telemetry.
INFO
hdiutil create -quiet -volname Emberwild -srcfolder "$work/volume" -format UDZO -imagekey zlib-level=9 "$work/$name"
hdiutil verify "$work/$name"
hdiutil attach -readonly -nobrowse -mountpoint "$work/mount" "$work/$name" >/dev/null
mounted=1
mounted_app="$work/mount/Emberwild.app"
codesign --verify --deep --strict "$mounted_app"
test "$(readlink "$work/mount/Applications")" = /Applications
cmp "$app/Contents/MacOS/emberwild" "$mounted_app/Contents/MacOS/emberwild"
python3 - "$mounted_app/Contents/Resources/audio" <<'PY'
import hashlib,json,pathlib,sys
root=pathlib.Path(sys.argv[1]); items=json.loads((root/'SOURCES.json').read_text())
assert len(items)==16
for item in items:
    assert hashlib.sha256((root/item['file']).read_bytes()).hexdigest()==item['asset_sha256']
assert not list(root.rglob('*.flac'))
print('Verified all 16 exact audio files on the mounted DMG')
PY
EW_FRAMES=240 EW_SEED=47 EW_REALM=0 EW_TOY=1 EW_BENCH=1 "$mounted_app/Contents/MacOS/emberwild" >"$work/smoke.log" 2>&1
cat "$work/smoke.log"
grep -q 'toy_uses=1 ' "$work/smoke.log"
hdiutil detach "$work/mount" >/dev/null
mounted=0
mv "$work/$name" "$dest"
(cd dist/releases && shasum -a 256 "$name" > "$name.sha256" && shasum -c "$name.sha256")
echo "Ready: $dest"
