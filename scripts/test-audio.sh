#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 scripts/prepare-audio.py
scratch=$(mktemp -d /tmp/emberwild-audio-tests.XXXXXX)
trap 'rm -rf "$scratch"' EXIT
clang -std=c11 -O2 -Wall -Wextra -Werror -Isrc/native -I/opt/homebrew/include tests/audio/dummy_sdl_test.c -L/opt/homebrew/lib -lSDL3 -o "$scratch/dummy"
SDL_AUDIODRIVER=dummy "$scratch/dummy" "$PWD/assets/audio"
