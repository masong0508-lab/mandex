# Landlord HQ frame timing and rendering

The original DS game starts its screen transfers on line 192. DeSmuME missed the ARM7 poll at line 200 once per presentation during this run. With 420 completed renders, the mailbox counted only 646 of 1,066 display refreshes. That explains how the HUD could suggest about 39 FPS during a 23.57 FPS interval. Moving the poll to line 190 in the original game restored the clock used for audio, simulation catch-up and the HUD. The sequel retains its own line 200 build.

## Headless DeSmuME results

The diagnostic uses the standard wall_fast configuration with sound off, the default lower-screen schedule and the built-in launch at frame 180. The interval covers renders 181 through 600 at 59.826 Hz. These are emulator results. The adaptive simulation can advance a different number of steps in each run.

| Build | Independent refreshes | ARM7 ticks | Rendered FPS | ms per render |
| --- | ---: | ---: | ---: | ---: |
| 48e0375 | 1,066 | 646 | 23.57 | 42.42 |
| Poll at 190 only | 1,065 | 1,065 | 23.59 | 42.38 |
| Poll at 190 and optimized renderer | 966 | 966 | 26.01 | 38.44 |

The renderer saved 3.94 ms per frame against the corrected clock baseline. The remaining gap to 16.67 ms is 21.77 ms. The new clock check also verified each of the 1,271 refresh intervals between the first and 600th completed frames. No physical DS timing was measured.

## What changed

- Compile the main game loop in ARM mode alongside the renderer. Keep the intro and audio in Thumb mode.
- Store the upper screen through the facade pass in the unpacked title image's storage. A stable camera and sling pose qualify for reuse. Compare the grid and room data through the last wallpaper byte before every reuse. Always redraw masonry, rubble, actors, effects and the HUD. Returning to the title unpacks its image again.
- Build opaque runs for 20 landlord poses in 5,600 bytes at startup. Keep equipment and warnings live. Clipped sprites, other zooms and uninitialized caches use the original painter. The diagnostic ARM9 image grew by 20,480 bytes and its BSS grew by 5,600 bytes.
- Set MX_DS_SCENERY_CACHE=0 and MX_DS_LANDLORD_CACHE=0 for the reference painters. The host gate compares every byte for pose and scenery fixtures, then compares sampled two-screen hashes across eight levels. The clock gate counts display refreshes independently of the HUD.

## Reproduce

With devkitARM, ndstool and Python 3.12 with py-desmume 0.0.9 installed, run from the repository root.

```sh
out=$(mktemp -d)
MX_DS_SYMBOLS="$out/hq.sym" sh tools/build_ds_bare.sh "$out/raw.nds" -DMX_FPS_DEMO_LEVEL=39 -DMX_NOSOUND
python3 tools/ntr_patch.py "$out/raw.nds" "$out/hq.nds"
python3 test/ds_hq_clock.py "$out/hq.nds" "$out/hq.sym"
```
