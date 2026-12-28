#!/usr/bin/env python3
"""Materialize exact local CC0 PCM from checked-in lossless FLAC assets."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import wave

ROOT = Path(__file__).resolve().parent.parent / "assets" / "audio"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--out", type=Path, default=ROOT)
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)
manifest = json.loads((ROOT / "PACKED.json").read_text())["assets"]
sources = {r["file"]: r["asset_sha256"] for r in json.loads((ROOT / "SOURCES.json").read_text())}
assert len(manifest) == len(sources) == 11

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

for asset in manifest:
    name = asset["file"]
    assert Path(name).name == name and name in sources and asset["sha256"] == sources[name]
    parts = asset["parts"]
    # Always validate distributed source files, even if a PCM cache exists.
    for part in parts:
        assert Path(part["file"]).name == part["file"]
        packed = ROOT / "packed" / part["file"]
        assert packed.stat().st_size == part["bytes"] and digest(packed) == part["sha256"], packed.name
    dest = args.out / name
    if dest.exists():
        if digest(dest) != asset["sha256"]:
            raise SystemExit(f"Refusing to overwrite modified local audio: {dest.name}")
        continue
    with tempfile.TemporaryDirectory(prefix=".emberwild-audio-", dir=args.out) as tmp:
        tmp = Path(tmp)
        stage = tmp / name
        frames = 0
        with wave.open(str(stage), "wb") as target:
            target.setnchannels(2)
            target.setsampwidth(2)
            target.setframerate(32000)
            for i, part in enumerate(parts):
                decoded = tmp / f"part-{i}.wav"
                subprocess.run(["/usr/bin/afconvert", "-f", "WAVE", "-d", "LEI16",
                                str(ROOT / "packed" / part["file"]), str(decoded)], check=True)
                with wave.open(str(decoded), "rb") as source:
                    assert (source.getnchannels(), source.getsampwidth(), source.getframerate()) == (2, 2, 32000)
                    assert source.getnframes() == part["frames"]
                    target.writeframes(source.readframes(source.getnframes()))
                    frames += source.getnframes()
        assert frames == asset["frames"] and digest(stage) == asset["sha256"], name
        # The cache is private to the checkout; never overwrite another file.
        os.link(stage, dest)
    print(f"Restored {name} exactly")
print(f"Verified {len(manifest)} local CC0 audio assets")
