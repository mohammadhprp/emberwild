#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 scripts/prepare-audio.py
BLOOD_BIN="${BLOOD_BIN:-$(command -v blood || true)}"
export BLOOD_BIN
test -x "$BLOOD_BIN" || { echo "Set BLOOD_BIN to Blood 0.0.23." >&2; exit 1; }
"$BLOOD_BIN" --version
"$BLOOD_BIN" lint
"$BLOOD_BIN" test --release --guard
"$BLOOD_BIN" test --release --seeds 1234:64
clang -fsyntax-only -std=c11 -Wall -Wextra -Werror -DEMBERWILD_AUDIO=1 -I/opt/homebrew/include src/native/native3d.c
sh scripts/test-menu.sh
sh scripts/test-campfire.sh
sh scripts/test-progress.sh
sh scripts/test-audio.sh
python3 - <<'PY'
import hashlib,json,pathlib
root=pathlib.Path('assets/audio')
manifest=json.loads((root/'SOURCES.json').read_text())
assert len(manifest)==16
for item in manifest:
    assert hashlib.sha256((root/item['file']).read_bytes()).hexdigest()==item['asset_sha256']
assert hashlib.sha256(pathlib.Path('assets/icon.png').read_bytes()).hexdigest()=='b11e6a9a1a4b4c25f69c0ff5632188c7b4713989236c90b02a553080dc848cec'
print('Verified approved icon and all 16 local audio asset hashes')
PY
