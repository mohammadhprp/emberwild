#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
clang -std=c11 -O2 -Wall -Wextra -Werror -DEMBERWILD_AUDIO=1 -I/opt/homebrew/include tests/native/campfire_test.c src/native/ew_audio.c -L/opt/homebrew/lib -lSDL3 -framework CoreText -framework CoreGraphics -framework CoreFoundation -o build/campfire-test
build/campfire-test
