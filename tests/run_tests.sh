#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The decoder core's tests (no Max needed): streams from make_stream.py decoded by fm1screen_decode.c.
#   tests/run_tests.sh [REAL.wav]     (REAL.wav: a recording from an FM-1, checked too)
set -e
cd "$(dirname "$0")/.."
B=build/tests
mkdir -p "$B"
for m in 4 1 mix; do                     # 4-bit, 1-bit, and the two alternating
    f=$([ "$m" = 4 ] && echo b4 || ([ "$m" = 1 ] && echo b1 || echo mix))
    python3 tests/make_stream.py "$B/${f}_clean.wav" "$B/${f}_clean.argb" --frames 4 --bits $m
    python3 tests/make_stream.py "$B/${f}_damaged.wav" "$B/${f}_damaged.argb" --frames 6 --damage --bits $m
done
${CC:-cc} -O2 -Wall -Wextra -o "$B/decode_test" tests/decode_test.c "source/projects/fm1.screen~/fm1screen_decode.c" -lm
"$B/decode_test" "$B" "$@"
