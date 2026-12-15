#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

work=$(mktemp -d "${TMPDIR:-/tmp}/mandex-native-polish.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-gcc}
build(){
  "$cc" -std=gnu99 -O1 -Wno-unused -Wno-misleading-indentation \
    "$@" -Itest/stubs -Icore -I"${MX_RESULT_ART_DIR:-art}" -Iart -Ids/source
}

build -DMX_FIXED -DMX_NATIVE_POLISH_WORK test/ds_render.c \
  ds/source/gfx.c ds/source/sfx.c ds/source/intro.c core/mx.c core/mx_meta.c core/cloth.c \
  -lm -o "$work/ds"
for unit in gfx intro; do
  build -DMX_FIXED -D__3DS__ -I3ds/shim -c "ds/source/$unit.c" -o "$work/n3-$unit.o"
  build -DMX_FIXED -DMX_SHARED_CUTSCENE -Dgfx_init=ds_gfx_init -Idreamcast/shim \
    -c "ds/source/$unit.c" -o "$work/dc-$unit.o"
done
build -D__3DS__ -DMX_N3DS_NO_SAVE=1 -DMX_NATIVE_POLISH_WORK -I3ds/shim \
  test/n3ds_render.c "$work/n3-gfx.o" "$work/n3-intro.o" \
  core/mx.c core/mx_meta.c core/cloth.c core/mx_snd.c -lm -o "$work/n3"
build -DMX_NATIVE_POLISH_WORK -Idreamcast/shim \
  test/dc_render.c "$work/dc-gfx.o" "$work/dc-intro.o" \
  core/mx.c core/mx_meta.c core/cloth.c core/mx_snd.c -lm -o "$work/dc"

failed=0
probe(){
  signal=$1
  port=$2
  shift 2
  env "$signal=1" "$@" "$work/$port" || failed=1
}
probe DS_NATIVE_WOBBLE_PROBE ds
probe N3DS_NATIVE_WOBBLE_PROBE n3
probe N3DS_TILE_CLIP_PROBE n3
probe N3DS_NATIVE_TILE_WORK_PROBE n3
probe N3DS_NATIVE_TILE_SCENE_PROBE n3
probe DS_NATIVE_MENU_PROBE ds
probe N3DS_NATIVE_MENU_PROBE n3
probe DS_NATIVE_RECORD_PROBE ds "MX_SAVE_PATH=$work/ds-record.sav"
probe DC_NATIVE_PARTICLE_RESET_PROBE dc
probe MX_NATIVE_REPLAY_PROBE ds "MX_SAVE_PATH=$work/ds-replay.sav"
probe MX_NATIVE_REPLAY_PROBE n3
probe MX_NATIVE_REPLAY_PROBE dc
exit "$failed"
