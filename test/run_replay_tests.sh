#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/mandex-replay.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
for mode in float fixed; do
  flags=""
  test "$mode" = fixed && flags="-DMX_FIXED"
  "${CC:-cc}" -std=c99 -O2 -Wall -Wextra $flags -Icore \
    test/replay_test.c core/mx.c -lm -o "$work/$mode"
  "$work/$mode"
done
