#!/bin/sh
# Actual signed entry point, hidden windows and ephemeral replay profile only.
set -eu
cd "$(dirname "$0")/.."
app=${1:-dist/Emberwild 3D.app}
codesign --verify --deep --strict "$app"
test "$(/usr/libexec/PlistBuddy -c 'Print CFBundleIdentifier' "$app/Contents/Info.plist")" = local.emberwild.3d-preview
exe="$app/Contents/MacOS/emberwild"
log=$(mktemp /tmp/emberwild-3d-smoke.XXXXXX)
trap 'rm -f "$log"' EXIT
for realm in 0 1 2 3 4 5 6 7; do
  EW_OUTFIT=1 EW_SEED=47 EW_REALM="$realm" EW_VIEW=0 EW_FRAMES=240 EW_AUTO=0 EW_TOY=1 EW_MENU=0 EW_SCREENSHOT= EW_AUDIO_TEST=0 EW_BENCH=1 "$exe" >"$log" 2>&1
  cat "$log"
  grep -q 'toy_uses=1 ' "$log" || { echo "Missing manual toy activation in realm $realm" >&2; exit 1; }
done
EW_OUTFIT=1 EW_SEED=47 EW_REALM=0 EW_VIEW=0 EW_FRAMES=7200 EW_AUTO=1 EW_TOY=0 EW_MENU=0 EW_SCREENSHOT= EW_AUDIO_TEST=0 EW_BENCH=1 "$exe" >"$log" 2>&1
cat "$log"
grep -Eq 'stream_updates=[1-9][0-9]* ' "$log" || { echo 'No continuous seam observed' >&2; exit 1; }
grep -Eq 'routines=[1-9][0-9]* ' "$log" || { echo 'No actual routine observed' >&2; exit 1; }
grep -Eq 'encounters=[1-9][0-9]* ' "$log" || { echo 'No real encounter observed' >&2; exit 1; }
SDL_AUDIODRIVER=dummy EW_OUTFIT=1 EW_SEED=47 EW_REALM=0 EW_VIEW=0 EW_WIDTH=1000 EW_HEIGHT=700 EW_FRAMES=100 EW_AUTO=0 EW_TOY=0 EW_MENU=3 EW_AUDIO_TEST=1 EW_SCREENSHOT= EW_BENCH=1 "$exe" >"$log" 2>&1
cat "$log"
grep -q '8 realm beds, 7 music tracks, discovery 1' "$log"
grep -q 'dummy audio controls' "$log"
sh scripts/test-context.sh "$exe"
echo 'Signed native smoke: all eight manual toys, autonomous seam and encounter, resized settings/dummy audio passed.'
