# Native background painting

The 3DS sky uses the existing gradient and soil colors to fill a 720-byte stack column, then copies the column into each BGR8 framebuffer in memory order. The original horizon still determines the gradient, and the soil still covers the last gradient row at an odd horizon. Cloud, mountain, scenery and stereo offsets are applied after the base as before.

The DS world renderer copies only the background rows above the opaque ground. A normal lower overview skips 32 rows (8 KiB) per redraw, and the lower aiming view skips 8 rows (2 KiB). The standalone `gfx_bg` still fills all 192 rows. The ground layer clips its first dirt row when the horizon is above the screen.

Run `test/run_background_tests.sh` for independent guarded pixel comparisons, deterministic work counts and production render parity. `--bench` adds six alternating reference and optimized host timing trials. The reference switches are `MX_N3DS_SKY_COLUMN=0` and `MX_DS_BG_SKY_ROWS=0`.

Both variants matched on 1,386 guarded DS backdrop pairs and 640 guarded 3DS sky bases. Production harnesses matched two-screen hashes on DS levels 1, 13 and 41 and all 21 captured 3DS images across both stereo eyes and the lower screen. One typical 3DS stereo frame replaced the original 122,400 short base-fill column runs with 1,120 contiguous copies plus three template fills.

The six x86_64 host trials had median times of 62.19 to 53.88 ms for 20,000 combined DS background and ground draws, and 687.35 to 346.45 ms for 800 complete 3DS stereo-plus-bottom sky draws. DS timings varied between trials. These are host CPU timings for the stated workloads. Console FPS remains unmeasured.
