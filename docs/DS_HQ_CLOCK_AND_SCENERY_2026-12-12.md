# Landlord HQ frame timing and rendering

The original DS game starts its screen transfers on line 192. DeSmuME missed the ARM7 poll at line 200 once per presentation during this run. With 420 completed renders, the mailbox counted only 646 of 1,066 display refreshes. That explains how the HUD could suggest about 39 FPS during a 23.57 FPS interval. Moving the poll to line 190 in the original game restored the clock used for audio, simulation catch-up and the HUD. The sequel [later moved its own poll to line 190](../sequel/docs/DS_COHERENT_INPUT_2026-12-12.md).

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

## Follow-up on pixel transfers

The DS now copies aligned sky rows, ground rows and full cached scenery in constant 64-byte blocks. Other lengths and alignments still use the library copy. The block path needs no extra frame storage. Define `MX_DS_BLOCK_COPY=0` to use the library throughout.

The same 420-render DeSmuME interval produced the following results. Both builds used the corrected clock.

| Sound | Previous refreshes | New refreshes | Previous ms | New ms | New rendered FPS |
| --- | ---: | ---: | ---: | ---: | ---: |
| Off | 966 | 938 | 38.44 | 37.33 | 26.79 |
| On | 977 | 939 | 38.88 | 37.37 | 26.76 |

The sound-off run still needs to save 20.66 ms to meet the 16.67 ms budget. The host comparison checked every byte of 26,640 two-screen gameplay frames across the first 60 levels. All matched the prior renderer. The copy test checks 272 combinations of buffer lengths and pointer alignments, including the bytes outside the copied region.

## Dispatch build

The touch screen skips sky and dirt transfers under opaque controls. The aiming view now copies 137 sky rows instead of 184. The overview omits 28 dirt rows. Keep the grass, flowers and fence because they can cross the edge of the interface. The bare ARM9 build copies an aligned 64-byte block in two eight-word transfers. Other targets retain the portable copy.

| Landlord HQ, sound off | Refreshes for 420 renders | Rendered FPS | ms per render |
| --- | ---: | ---: | ---: |
| Previous release | 938 | 26.79 | 37.33 |
| Expanded catalog, both changes disabled | 944 | 26.62 | 37.57 |
| Expanded catalog, both changes enabled | 935 | 26.87 | 37.21 |

Set both `MX_DS_WIDE_COPY=0` and `MX_DS_BACKDROP_CLIP=0` to reproduce the middle row. These changes save 0.36 ms against the same catalog and 0.12 ms against the previous release in this DeSmuME run. The remaining gap to 16.67 ms is 20.54 ms. The runs use adaptive simulation and include display waits, so small differences can vary with the build.

The portable renderer produced identical two-screen buffers with clipping enabled and disabled across 26,640 frames from campaign levels 1–60 and 12,072 frames from the new dispatch jobs. The native clock measurement uses the ARM9 copy path. No physical DS measurements were taken.

With sound enabled and the additional Golden Cels artwork, the same automatic launch took 949 refreshes with both changes disabled and 938 with both enabled. That reduced the mean from 37.77 to 37.33 ms per render.

## EEPROM follow-up

Rebuilding with an explicit SPI reset before each single-byte write-enable command changed the sound-off diagnostic to 926 refreshes for 420 renders, or 27.13 FPS and 36.85 ms per render. The gap to 16.67 ms is 20.18 ms. The cartridge routine runs outside active play. Code placement and adaptive simulation can change the measured interval, so the difference from 37.21 ms should not be attributed to faster drawing.

The same production game that loads the contracts now has a separate save check. Run `python3 test/ds_eeprom.py mandex.nds` with py-desmume 0.0.9. It uses an isolated temporary save, toggles Building Collapse twice across two processes and checks both v4 records and the unused tail of the cartridge.


## Shared scenery checks, 2026-12-13

Both cameras and the demolition meter now check the same material snapshot once per render. Each camera remembers which revision it last painted. A changed grid or room invalidates both, even if the touch display skipped the frame. Standing damage and spring motion still have separate checks.

| Landlord HQ, 420 post-launch renders | Refreshes | FPS | ms per render |
| --- | ---: | ---: | ---: |
| 5ab8ae6 with sound | 699 | 35.95 | 27.82 |
| Shared checks with sound | 619 | 40.59 | 24.63 |
| 5ab8ae6 without sound | 671 | 37.45 | 26.70 |
| Shared checks without sound | 639 | 39.32 | 25.43 |

To run the sound-enabled version, omit `-DMX_NOSOUND` from the command above. Compare each row with its own audio baseline. In this DeSmuME run, 7.96 ms per render remain to reach 16.67 ms with sound.

A second comparison held elapsed time constant. Over the first 900 refreshes after launch, with sound, rendered frames went from 621 to 701 and calls to `mx_update` went from 853 to 864. A separate host replay at matching simulation steps compared 59,166 pairs of top and bottom screens against 5ab8ae6. Every byte matched.
