#!/bin/sh
# Actual native SDL F keydown events through the Blood entry point. Replay
# coordinates are ephemeral and never stored in the player's profile.
set -eu
cd "$(dirname "$0")/.."
exe=${1:-build/emberwild}
log=$(mktemp /tmp/emberwild-context.XXXXXX)
trap 'rm -f "$log"' EXIT
run(){
  EW_TEST_REALM="$1" EW_REALM="$1" EW_TEST_X="$((4096*$2+2048))" EW_TEST_Y="$((4096*$3+2048))" EW_SEED=47 EW_FRAMES=60 EW_CONTEXT_TEST=1 EW_BENCH=1 "$exe" >"$log" 2>&1
  cat "$log"
  if [ "$4" = 0 ]; then ! grep -q 'CONTEXT_START' "$log"; else
    test "$(grep -c "CONTEXT_START kind=$4 realm=0" "$log")" = 1
  fi
  grep -q 'active_routine=0 remaining=0' "$log"
}
run 0 10 29 8
run 0 32 14 10
run 0 20 18 0
for r in 1 2 3 4 5 6 7; do run "$r" 10 29 0; done
echo 'Native F key starts and stops valid river/forest activities; all other realms and invalid Greenwood site refuse them.'
