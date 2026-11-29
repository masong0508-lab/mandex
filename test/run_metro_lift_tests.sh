#!/bin/sh
set -eu
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
status=0
for mode in float fixed; do
  flags=
  if [ "$mode" = fixed ]; then flags=-DMX_FIXED; fi
  ${CC:-cc} -std=gnu99 -O2 $flags -I../core metro_lift_input_test.c -lm -o "$build/metro-$mode"
  "$build/metro-$mode" || status=1
done
node browser_metro_lift_test.js || status=1
exit "$status"
