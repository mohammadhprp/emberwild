#!/bin/sh
# Same real simulation for all replays; skips visual rasterization and audio.
set -eu
cd "$(dirname "$0")/.."
exe=${1:-build/emberwild}
test -x "$exe"
run() {
  EW_FRAMES=36000 EW_METRICS=1 EW_SEED="$1" EW_REALM="$2" EW_AUTO=1 EW_AUDIO_TEST=0 EW_SCREENSHOT= "$exe" 2>&1 | grep '^TRAJECTORY ' | sed "s/^/seed=$1 realm=$2 /"
}
for realm in 0 1 2 3 4 5 6 7; do run 47 "$realm"; done
for seed in 1 12 1234 99999; do for realm in 2 4 5 6; do run "$seed" "$realm"; done; done
