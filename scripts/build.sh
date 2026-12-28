#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
BLOOD_BIN="${BLOOD_BIN:-$(command -v blood || true)}"
export BLOOD_BIN
test -x "$BLOOD_BIN" || { echo "Set BLOOD_BIN to Blood 0.0.23." >&2; exit 1; }
mkdir -p build
sh scripts/verify.sh
"$BLOOD_BIN" build --release -o build/emberwild
