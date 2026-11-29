#!/bin/sh
set -eu
cd "$(dirname "$0")"
scratch=$(mktemp -d "${TMPDIR:-/tmp}/mandex-ds-shock.XXXXXX")
trap 'rm -rf "$scratch"' EXIT HUP INT TERM
for mode in 0 1; do
  gcc -std=gnu99 -O2 -Wno-unused-function -DMX_FIXED -DMX_DS_RING_ANGLE_STEP="$mode" \
    -Istubs -I../core -I../art -I../ds/source ds_render.c \
    ../ds/source/gfx.c ../ds/source/sfx.c ../ds/source/intro.c \
    ../core/mx.c ../core/mx_meta.c ../core/cloth.c -lm -o "$scratch/render-$mode"
  DS_RING_ANGLE_PROBE=1 "$scratch/render-$mode"
  DS_PARTICLE_EDGE_PROBE=1 "$scratch/render-$mode" > "$scratch/pixels-$mode"
done
cmp "$scratch/pixels-0" "$scratch/pixels-1"
cat "$scratch/pixels-1"
echo 'DS_RING_RENDER_PASS exact pixel parity against original angle formula'
