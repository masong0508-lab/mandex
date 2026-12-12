#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

work=$(mktemp -d "${TMPDIR:-/tmp}/mandex-background.XXXXXX")
trap 'rm -rf "$work"' EXIT
cc=${CC:-gcc}
flags=(-std=gnu99 -O2 -ffunction-sections -fdata-sections -Itest/stubs -Icore -Iart -Ids/source)
ds=(-DMX_FIXED "${flags[@]}")
n3=(-I3ds/shim -D__3DS__ -DMX_N3DS_NO_SAVE=1 "${flags[@]}")
gc=(-Wl,--gc-sections -lm)

for source in mx mx_meta cloth; do
  "$cc" "${ds[@]}" -c "core/$source.c" -o "$work/ds-$source.o"
  "$cc" "${n3[@]}" -c "core/$source.c" -o "$work/n3-$source.o"
done
for source in gfx intro; do
  "$cc" "${n3[@]}" -DMX_FIXED -c "ds/source/$source.c" -o "$work/n3-$source.o"
done
for source in sfx intro; do
  "$cc" "${ds[@]}" -c "ds/source/$source.c" -o "$work/ds-$source.o"
done
"$cc" "${n3[@]}" -c core/mx_snd.c -o "$work/n3-mx_snd.o"

for mode in 0 1; do
  ds_mode=(-DMX_DS_BG_SKY_ROWS="$mode" -DMX_DS_BACKDROP_CLIP="$mode")
  n3_mode=(-DMX_N3DS_SKY_COLUMN="$mode")
  args=()
  if [[ $mode == 0 ]]; then args=(--reference); fi

  "$cc" "${ds[@]}" "${ds_mode[@]}" -DMX_DS_PROFILE_HOST -DMX_BACKGROUND_COUNT_WORK \
    test/ds_background_test.c "$work/ds-mx.o" "$work/ds-mx_meta.o" "$work/ds-cloth.o" \
    "${gc[@]}" -o "$work/ds-guard-$mode"
  "$work/ds-guard-$mode" "${args[@]}"
  "$cc" "${n3[@]}" "${n3_mode[@]}" -DMX_BACKGROUND_COUNT_WORK \
    test/n3ds_background_test.c "${gc[@]}" -o "$work/n3-guard-$mode"
  "$work/n3-guard-$mode" "${args[@]}"

  "$cc" "${ds[@]}" "${ds_mode[@]}" -DMX_DS_PROFILE_HOST test/ds_render.c ds/source/gfx.c \
    "$work/ds-"*.o "${gc[@]}" -o "$work/ds-render-$mode"
  for level in 0 12 40; do
    DS_PERF_BENCH=1 "$work/ds-render-$mode" "$work/ds-shot-$mode-$level" 520 "$level" \
      > "$work/ds-output-$mode-$level"
    grep '^DS_FRAME_HASH ' "$work/ds-output-$mode-$level" > "$work/ds-hash-$mode-$level"
  done

  "$cc" "${n3[@]}" "${n3_mode[@]}" test/n3ds_render.c "$work/n3-"*.o \
    "${gc[@]}" -o "$work/n3-render-$mode"
  "$work/n3-render-$mode" "$work/n3-shot-$mode" 1 > "$work/n3-output-$mode"

  if [[ ${1:-} == --bench ]]; then
    "$cc" "${ds[@]}" "${ds_mode[@]}" test/ds_background_test.c "$work/ds-mx.o" \
      "${gc[@]}" -o "$work/ds-bench-$mode"
    "$cc" "${n3[@]}" "${n3_mode[@]}" test/n3ds_background_test.c \
      "${gc[@]}" -o "$work/n3-bench-$mode"
  fi
done

for level in 0 12 40; do
  cmp "$work/ds-hash-0-$level" "$work/ds-hash-1-$level"
  printf 'DS level %d: ' "$((level+1))"
  cat "$work/ds-hash-1-$level"
done

cmp "$work/n3-output-0" "$work/n3-output-1"
expected=({title0,aim0,win,win_m2,win_m1,win_m0,title1}_{top,topR,bot}.ppm)
for mode in 0 1; do
  captures=("$work"/n3-shot-"$mode"_*.ppm)
  if (( ${#captures[@]} != ${#expected[@]} )); then
    printf '3DS mode %d produced %d PPMs, expected %d\n' "$mode" "${#captures[@]}" "${#expected[@]}" >&2
    exit 1
  fi
done
for capture in "${expected[@]}"; do
  cmp "$work/n3-shot-0_$capture" "$work/n3-shot-1_$capture"
done
printf '3DS full stereo + bottom: %d matching rendered images\n' "${#expected[@]}"

if [[ ${1:-} == --bench ]]; then
  for trial in 1 2 3 4 5 6; do
    # Alternate evaluation order to reduce warm-up bias. Timing is advisory.
    for mode in "$(( (trial+1)%2 ))" "$(( trial%2 ))"; do
      printf 'trial=%d mode=%d ' "$trial" "$mode"
      "$work/ds-bench-$mode" --bench
      printf 'trial=%d mode=%d ' "$trial" "$mode"
      "$work/n3-bench-$mode" --bench
    done
  done
fi
