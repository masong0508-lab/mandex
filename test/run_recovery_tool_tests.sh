#!/bin/sh
set -eu
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
for flags in '' '-DMX_FIXED'; do
  ${CC:-cc} -std=gnu99 -O2 $flags -I../core recovery_tool_test.c ../core/mx_meta.c -lm -o "$build/power"
  "$build/power"
done
node browser_breaker_test.js
