#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

work=$(mktemp -d "${TMPDIR:-/tmp}/mandex-native-results.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-gcc}
build(){
  "$cc" -std=gnu99 -O1 -Wno-unused -Wno-misleading-indentation \
    "$@" -Itest/stubs -Icore -I"${MX_RESULT_ART_DIR:-art}" -Iart -Ids/source
}

build -DMX_FIXED -DMX_NATIVE_POLISH_WORK -DMX_RESULT_TEST test/ds_render.c \
  ds/source/gfx.c ds/source/sfx.c ds/source/intro.c core/mx.c core/mx_meta.c core/cloth.c \
  -lm -o "$work/ds"
for unit in gfx intro; do
  build -DMX_FIXED -D__3DS__ -I3ds/shim -c "ds/source/$unit.c" -o "$work/n3-$unit.o"
  build -DMX_FIXED -DMX_SHARED_CUTSCENE -Dgfx_init=ds_gfx_init -Idreamcast/shim \
    -c "ds/source/$unit.c" -o "$work/dc-$unit.o"
done
build -D__3DS__ -DMX_NATIVE_POLISH_WORK -DMX_RESULT_TEST -I3ds/shim \
  test/n3ds_render.c "$work/n3-gfx.o" "$work/n3-intro.o" \
  core/mx.c core/mx_meta.c core/cloth.c core/mx_snd.c -lm -o "$work/n3"
build -DMX_NATIVE_POLISH_WORK -DMX_RESULT_TEST -Idreamcast/shim \
  test/dc_render.c "$work/dc-gfx.o" "$work/dc-intro.o" \
  core/mx.c core/mx_meta.c core/cloth.c core/mx_snd.c -lm -o "$work/dc"


cd "$work"
failed=0
DS_RESULT_PROBE=1 MX_SAVE_PATH="$work/results.sav" "$work/ds" "$work/ds" || failed=1
N3DS_RESULT_PROBE=1 "$work/n3" "$work/n3" 1 || failed=1
DC_RESULT_PROBE=1 "$work/dc" || failed=1
exit "$failed"
