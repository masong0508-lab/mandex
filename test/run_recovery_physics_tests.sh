#!/bin/sh
set -eu
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
for mode in float fixed; do
  flags=''
  if [ "$mode" = fixed ]; then flags=-DMX_FIXED; fi
  for interval in 0 3; do
    ${CC:-cc} -std=gnu99 -O2 -Wall -Wno-unused-function $flags \
      -DMX_SUPPORT_INTERVAL=$interval recovery_physics_test.c -lm -o "$build/test"
    "$build/test"
  done
done
node browser_recovery_physics_test.js
