#!/bin/sh
# Actual native SDL F keydown events through the Blood entry point. Replay
# coordinates are ephemeral and never stored in the player's profile.
set -eu
cd "$(dirname "$0")/.."
exe=${1:-build/emberwild}
log=$(mktemp /tmp/emberwild-context.XXXXXX)
trap 'rm -f "$log"' EXIT
run(){
  EW_AUTO="${6:-0}" EW_START_TICK="${5:-0}" EW_TEST_REALM="$1" EW_REALM="$1" EW_TEST_X="$((4096*$2+2048))" EW_TEST_Y="$((4096*$3+2048))" EW_SEED=47 EW_FRAMES=60 EW_CONTEXT_TEST=1 EW_BENCH=1 "$exe" >"$log" 2>&1
  cat "$log"
  if [ "$4" = 0 ]; then
    if grep -q 'CONTEXT_START' "$log"; then echo "Unexpected activity" >&2; return 1; fi
  else
    test "$(grep -c "CONTEXT_START kind=$4 realm=$1" "$log")" = 1
  fi
  grep -q 'active_routine=0 remaining=0' "$log"
  if [ "$4" != 0 ]; then
    grep -q 'CONTEXT_HINT code=7' "$log"
    grep -q 'CONTEXT_FINAL mode=0 routine=0' "$log"
  fi
  if [ "${6:-0}" = 1 ] && [ "$4" = 0 ]; then
    grep -q 'CONTEXT_HINT code=4' "$log"
    grep -q 'CONTEXT_FINAL mode=1 routine=0' "$log"
  fi
}
run 0 10 29 8
run 0 32 14 10
run 0 20 18 0
run 3 12 28 10 21600
run 4 8 25 8
run 6 8 25 8
run 7 32 24 10 21600
run 5 33 34 10
run 5 33 34 10 0 1
for r in 1 2 5; do run "$r" 10 29 0; done
run 4 23 23 0
run 3 20 18 0
run 6 20 18 0
run 7 20 18 0
run 0 10 29 8 0 1
run 0 32 14 10 0 1
run 1 10 29 0 0 1
echo 'Native F key starts and stops valid water/forest activities across eligible realms; invalid terrain and habitat refuse them.'
