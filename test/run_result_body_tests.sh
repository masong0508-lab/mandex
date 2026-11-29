#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

work=$(mktemp -d "${TMPDIR:-/tmp}/mandex-result-body.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
for fixed in '-UMX_FIXED' '-DMX_FIXED'; do
  "$cc" -std=c99 -O2 -Wall -Wextra -Werror "$fixed" -Icore \
    test/result_body_test.c -o "$work/body"
  "$work/body"
done
"$cc" -std=gnu99 -O2 -DMX_FIXED -ffunction-sections -fdata-sections \
  -Itest/stubs -Icore -I"${MX_RESULT_ART_DIR:-art}" -Iart -Ids/source \
  test/result_body_render_test.c ds/source/gfx.c -Wl,--gc-sections -o "$work/render"
"$work/render"
