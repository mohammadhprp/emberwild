#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 scripts/prepare-audio.py
# Build beside the game so local audio resource lookup uses the same path.
mkdir -p build
clang -std=c11 -O2 -Wall -Wextra -Werror -DEMBERWILD_AUDIO=1 -I/opt/homebrew/include tests/native/menu_test.c src/native/ew_audio.c -L/opt/homebrew/lib -lSDL3 -framework CoreText -framework CoreGraphics -framework CoreFoundation -o build/menu-test
SDL_AUDIODRIVER=dummy build/menu-test
