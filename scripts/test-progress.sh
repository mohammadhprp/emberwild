#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
scratch=$(mktemp -d /tmp/emberwild-progress-test.XXXXXX)
trap 'rm -rf "$scratch"' EXIT
cc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined -DEW_PROGRESS_TESTING -I src/native src/native/ew_progress.c tests/progress/test_progress.c -o "$scratch/test"
"$scratch/test"
