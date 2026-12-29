#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/mandex-tnt-idle.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
for mode in fixed float; do
  case "$mode" in
    fixed) flags='-DMX_FIXED -DMX_MAX_CHUNKS=16' ;; # DS/DSi
    float) flags='-DMX_MAX_CHUNKS=48' ;;           # 3DS and Dreamcast
  esac
  "${CC:-cc}" -std=gnu99 -O2 -Wall -Wextra -Wno-unused-function $flags \
    test/tnt_idle_scan_test.c -lm -o "$work/$mode"
  "$work/$mode"
done
node test/browser_tnt_idle_scan_test.js
