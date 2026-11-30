# Reactive results and automatic facing

This pass builds on the recovered-content release at `38092d2`. It updates the stationary results actor in the browser, Nintendo DS, Nintendo 3DS and Dreamcast versions.

## Player-visible changes

The selected result animation controls facing. The fourth victory turns to the rear, returns to the front and finishes its existing dance. Other victories and defeat remain frontward. Results no longer expose a TURN button or an X turning shortcut. The browser keeps its existing level-and-settled-score selection; native ports use the equivalent selection without drawing from gameplay randomness.

A successful grab holds the pose that was actually displayed. Each body region keeps its own owner. The animation resumes after all fingers or controller holds have released and the local springs have settled. Rejected presses do not become captures later in the animation.

The browser has independent rounded rear contours with curved inner edges, fixed upper attachments, clipped highlights and a simple vertical cartoon crease. Pokes produce local compression, drags gain resistance near their limits, and release produces a bounded rebound. Belly and underarm contact paths follow their painted surfaces. Clothing, hands, towel sections and the Wolfman tail participate in the foreground contact blockers. Birthday Suit retains its flesh-colored briefs; the human thong retains its rear strap.

Native rear deformation changes each side's width and height independently. Diagonal drags retain lateral travel. The center, waistband attachment, legs and distant body stay anchored. The indexed renderers use the same inverse map for drawing and visible-pixel picking; Dreamcast uses the corresponding bounded forward map with local mesh subdivision. Existing atlas artwork, garment coverage and outfit IDs are retained.

DS and 3DS use two wider result navigation buttons. The full controls, including separate native side holds and the single-contact handheld screens, are documented in [Results body controls](RESULT_BODY_CONTROLS.md). Save warnings, retry behavior and chapter-closer navigation remain available.

## Implementation boundaries

- `core/mx_result_body.h` owns fixed-point local deformation, pointer/controller ownership and spring recovery.
- `core/mx_result_controls.h` owns the native result clock, eligible contact masks and controller edge handling. `art/mx_result_frames.h` maps its pose names to existing artwork for all three native ports.
- Browser result geometry and dynamics are conditional on the result body. Canonical gameplay frames, cutscenes and the looping credits retain their existing drawing paths.
- Native transitional montage frames draw normally but accept contacts only when the displayed frame has a validated surface. The rear plateau uses the existing `BACK_C` frame; front interaction uses `FLEX_A`.
- Neutral Dreamcast result actors retain the previous mesh topology. Active rear patches have bounded positive triangles, fixed UV limits and shared seams. Host raster interpolation can differ by one RGB level only in the pinned strips of an actively subdivided cheek; neutral, settled, center, opposite-side and outside regions remain exact in the regression fixtures.

## Verification

The focused suites are:

```sh
sh test/run_result_body_tests.sh
sh test/run_native_result_body_tests.sh
sh test/run_browser_result_body_tests.sh
sh test/run_browser_result_body_tests.sh --browser --out-dir out/result-body
```

The native fixture enters through actual win and loss transitions, checks all result clips and their milestones, and exercises ownership, rejected held inputs, navigation, disconnect and stereo timing. Its matrix includes Classic Red, Working Man, Wolfman and Birthday Suit in both selected art modes on all three ports. True alternate-art coverage requires the generated Golden Cels headers; fallback selection is recorded separately.

The browser fixture uses real Chromium touch IDs and waits for matching delivered moves. It checks independent acquisition, duplicate rejection, crossings, partial release, foreground occlusion, fixed anchors, visible inner/outer contour travel and same-time recovery. It covers portrait and landscape layouts, both art styles and representative garment materials. Skia pixel runs are supplemental evidence and do not replace browser input tests.

The integrated Host workflow runs `MX_SWEEPS_IN_MATRIX=1 sh test/run_tests.sh`; the separate physics matrix supplies the exhaustive sweeps. ROMs builds all native targets, generates and validates Golden Cels, reruns native and browser results tests, and performs the DS emulator boot check. Canonical art gates guard the original frames. Exact run IDs, source hashes, content-preservation evidence and package checksums belong to the delivered review archive.

SDK builds, software raster comparisons and emulator checks do not establish physical-console frame rate or physical-device touch behavior. Those measurements remain outside this pass.
