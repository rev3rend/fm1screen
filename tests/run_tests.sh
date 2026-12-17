#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The decoder core's tests (no Max needed): streams from make_stream.py decoded by fm1screen_decode.c.
#   tests/run_tests.sh [REAL.wav]     (REAL.wav: a recording from an FM-1, checked too)
set -e
cd "$(dirname "$0")/.."
B=build/tests
mkdir -p "$B"
python3 tests/make_stream.py "$B/clean.wav" "$B/clean.argb" --frames 4
python3 tests/make_stream.py "$B/damaged.wav" "$B/damaged.argb" --frames 6 --damage
${CC:-cc} -O2 -Wall -Wextra -o "$B/decode_test" tests/decode_test.c "source/projects/fm1.screen~/fm1screen_decode.c" -lm
"$B/decode_test" "$B/clean.wav" "$B/clean.argb" "$B/damaged.wav" "$B/damaged.argb" "$@"
