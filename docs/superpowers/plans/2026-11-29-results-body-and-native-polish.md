# Results Body Interaction and Native Polish Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Deliver anchored, accurately contacted, multi-touch results interaction plus verified rendering and playability improvements on all four ports.

**Architecture:** Reuse the browser's posed vector rig and native indexed/HD atlases with five bounded local deformation regions. Keep result controls and contact ownership separate, and isolate native rendering corrections from later frontend interaction integration.

**Tech Stack:** Existing browser JavaScript/Canvas/Pointer Events; C99/C fixed-point native front ends; Node, Python/Playwright and host native renderer harnesses; GitHub Actions console builds.

**Spec:** `docs/superpowers/specs/2026-11-29-results-body-and-native-polish-design.md`

## Global Constraints

- Preserve campaign IDs 0–1109, contract IDs 1110–1205, all 18 finale sectors, Secret City, authored level grids, enemies, art assets, soundtrack bytes and existing save encoding.
- Preserve both Classic and Golden Cels, human/Wolfman and outfits; conditional results rendering must not change generated canonical atlases.
- Preserve 60 Hz gameplay, simulation/collision arithmetic and event ordering. The wobble bound is named, not changed.
- No new native framebuffer, texture, per-cell runtime buffer or hot-path heap allocation. Results state has five bounded regions; hidden/idle work must be bounded.
- Main remains the development target. No feature branch/PR, force push or overwrite of a newer remote head. Controller owns staging and serial commits; workers edit only assigned paths.
- Every Critical/Important review finding must be addressed before publication. Actual browser input/pixel gates, native builds and final package checks are required before delivery. Host timings are not physical hardware FPS evidence.

## Review Focus

1. A second non-primary touch, crossed fingers, duplicate-region touches and partial release must retain independent cheek ownership (Task 2).
2. Resize/rotation/visibility loss or navigation during a grab must leave no stale pointer, spring, gameplay input or accidental Continue action (Tasks 2, 4).
3. Rear cape/hip yaw, human/Wolfman, both art styles and outfits must match visible contact anatomy and keep root/head/feet fixed (Tasks 2–4).
4. Native X/shoulder/trigger shortcuts and simultaneous menu/touch input must not run gameplay controls after a result navigation transition (Task 4).
5. Save failures, lower/tied replay scores and last-shard visual fixtures must preserve progress and truthful feedback; full-grid comparison must prove newly visible displaced edge tiles (Tasks 1, 2).

---

### Task 1: Native drawing efficiency and visible correctness

**Files:** Modify `3ds/main.c`, `ds/source/main.c`, `dreamcast/main.c`, `core/mx.h`, `core/mx.c`, `test/n3ds_render.c`, `test/ds_render.c`, `test/dc_render.c`; create `test/run_native_polish_tests.sh`, `docs/NATIVE_POLISH_2026-11-29.md`.

**Interfaces:** Produces `test/run_native_polish_tests.sh` (no arguments: focused correctness and deterministic work/memory counts). Exposes `MX_WOB_MAX_OFFSET_CELLS` in `core/mx.h`, value 3, consumed by the existing core clamp and native visible scans. No results-interaction interface is added here. Controller integrates this runner into common CI later.

- [ ] Add failing actual-renderer probes for three-cell displaced standing tiles at all four boundaries, both zooms and fractional camera positions, against a full-grid reference. Assert the omitted fixture contains visible pixels.
- [ ] Add failing work/storage checks around exact 3DS tile reference tests for all materials, variants, damage, both styles, the four production tones and arbitrary 0/1/127/179/256/300 brightness. Guard framebuffers and include stereo/back/bottom scene captures.
- [ ] Add production frontend probes for unchanged opaque menu pixels with eliminated covered-world draws, strict DS record labels for first/improved/equal/lower scores, and Dreamcast retry/district particle reset with immediate slot reuse.
- [ ] Run the new focused runner, preserve expected failing output, then implement packed tone cache with arbitrary-tone fallback, conservative wobble windows, covered-world skip, transient DS new-best flag and shared DC particle reset. Do not alter result input or body drawing.
- [ ] Run `sh test/run_native_polish_tests.sh` plus affected existing render/menu regressions. Record exact pixel, storage and work results; timing is optional and must be labelled host-only.
- [ ] Write task report and self-review; controller stages owned paths, commits and dispatches an independent scoped review before Task 4 edits native frontends.

### Task 2: Browser anchored multi-touch result actor

**Files:** Modify `web/index.html`, `test/browser_recovery_presentation_test.js`, `test/browser_recovery_presentation_live.py` only as required to preserve their real coverage; create `test/browser_result_body_test.js`, `test/browser_result_body_live.py`, `test/run_browser_result_body_tests.sh`, `docs/RESULT_BODY_CONTROLS.md` (browser section initially).

**Interfaces:** Produces `resultBodyReset()`, `resultBodyTurn()`, `resultBodyDown(event,x,y)`, `resultBodyMove(event,x,y)`, `resultBodyUp(pointerId)`, `resultBodyTick(dt)` inside the existing single HTML. Use a five-region fixed state object and renderer-generated contact records; interface internals may be named descriptively. Preserve `drawResultActor(win,elapsed,variant)` for credits; any optional results context must be forwarded by existing live-test wrappers. Runner accepts `--browser --out-dir PATH` to require real Chromium and save screenshots.

- [ ] Add failing Node tests for independent opposing two-cheek drags, non-primary IDs, ownership crossing/duplicate rejection, partial release, bounded deformation and exact settling, anchored root/feet, and result-only activity with unchanged score/RNG/save data.
- [ ] Add failing input tests for missing body taps causing the current automatic transition; specify misses as no-ops, captured release over buttons as no-op, and fresh button/keyboard navigation while a grab is active. Cover turn/load/blur/hidden/logical and CSS resize/orientation/lost-capture reset.
- [ ] Add failing persistent save-warning tests: storage throw on a win, `SAVE AGAIN` retries without another award, failed retry stays visible and successful save clears it.
- [ ] Implement results-exclusive input, actor layout and front/back staging, shared visible contact geometry from `drawSpin`, independent local belly/underarm/cheek deformation with attached clothing/detail, and damped recovery. Preserve entry celebrations and noninteractive credits. No new surfaces or pixel readbacks; zero work outside results.
- [ ] Add real Chromium CDP multi-touch tests and captures for 390×844 and 960×540, Classic/Golden Cels, front/rear, win/loss. Exercise two different cheek directions, one-finger release, another finger on Continue, wrong/empty/hidden contacts, resizing and buttons. Check actual painted changes and fixed anchors, not only internal counters.
- [ ] Run Node and existing presentation/portrait/input regressions. Attempt the live runner only with a usable installed browser; report environment absence accurately and retain the mandatory CI live gate. Write report; controller commits owned paths and sends scoped review.

### Task 3: Shared native body solver and indexed rendering

**Files:** Create `core/mx_result_body.h`, `test/result_body_test.c`, `test/result_body_render_test.c`, `test/run_result_body_tests.sh`; modify `ds/source/gfx.c`, `ds/source/gfx.h` only for a conditional results path. Do not edit native main files or their existing renderer test files while Task 1 owns them.

**Interfaces:** Header-only `MxResultBody`, five region IDs `MX_RB_BELLY`, `MX_RB_PIT_L`, `MX_RB_PIT_R`, `MX_RB_CHEEK_L`, `MX_RB_CHEEK_R`; functions `mx_result_body_reset`, `mx_result_body_turn`, `mx_result_body_begin`, `mx_result_body_drag`, `mx_result_body_release`, `mx_result_body_tick`, and a shared bounded source/displacement sampling helper. Use explicit integer/Q8 positions, owner IDs, one owner per region and exact zero neutral. Document signatures in the report for Task 4. Expose DS indexed result draw and pick through `gfx.h`, with active frame/art/anchor/scale parameters and source-opacity checks.

- [ ] Write and run failing pure tests for two opposing cheek owners, duplicate owner/region rejection, crossed pointers, release one, bounded long drags, settled exact zero and fixed head/feet/hands/midline.
- [ ] Write failing guarded indexed-pixel tests for front/rear human/Wolfman frame picking, opacity/miss rejection, actual separate cheek changes, clothing/detail following the same source warp, and no differences at fixed anchors or a neutral field.
- [ ] Implement compact integer local springs and smooth side-clipped fields with a stable inverse sampler shared by draw/pick. Preserve source anchors and avoid folds, holes and midline bleed under maximum opposed drags. Idle rendering uses the existing fast path.
- [ ] Run `sh test/run_result_body_tests.sh` in normal/fixed compilation with production indexed renderer and guarded buffers. Report static memory and bounded work; no new texture/framebuffer/heap. Self-review and controller commit/review before Task 4 consumes the API.

### Task 4: Native result interaction and controls across ports

**Dependencies:** Tasks 1 and 3 committed and independently reviewed. Task 2 browser control guide may be appended only after its worker finishes.

**Files:** Modify `ds/source/main.c`, `3ds/main.c`, `dreamcast/main.c`, `test/ds_render.c`, `test/n3ds_render.c`, `test/dc_render.c`, `docs/RESULT_BODY_CONTROLS.md`; create `test/run_native_result_body_tests.sh`.

**Interfaces:** Consume Task 3 header and indexed sampling API exactly as documented. Produce one results input/layout path per port and native renderer probes selected by `DS_RESULT_PROBE`, `N3DS_RESULT_PROBE`, `DC_RESULT_PROBE`. Runner no arguments exercises actual frontend control/pixel probes; it must also work when generated Cel headers are present.

- [ ] Add failing actual-input/frame probes for front/rear contacts and local deformation, touch crossing an action button without activating it, fresh navigation, held L/R sides and independent release, result-to-title/load transitions with simultaneous controls, and Dreamcast disconnect.
- [ ] Integrate a fixed lower-screen actor and explicit Turn/Continue-or-Retry/Menu touch rectangles on DS/3DS; reserve the existing score/star/warning panels and bypass the covered lower-world renderer. Keep A/START/B progression and cutscene handoffs.
- [ ] Integrate 3DS direct framebuffer sampling and Dreamcast results-only texture mesh deformation with sufficiently dense samples at each cheek center. Use the same anatomical field and exact transform/anchor mapping. Step once outside the stereo/painter loops, and reset ownership on pose/load/leave.
- [ ] Wire X/Turn, independent L/R or triggers, belly hold, D-pad/stick pulls; scope debug/performance/gameplay shortcuts to their proper states. Controller holds and physical stylus ownership cannot steal another owner.
- [ ] Run `sh test/run_native_result_body_tests.sh`, actual existing menu/render/cloth regressions, and record Classic/Cel/human/Wolfman/outfit coverage. Keep hardware multi-touch limitations explicit. Write report and controller commit/review.

### Task 5: Combined review, CI, preservation and release

**Files:** Modify `test/run_tests.sh`, `.github/workflows/roms.yml`, relevant browser/render workflow path filters, `README.md`; add any focused results/native-polish workflow needed so actual CI cannot skip required probes. Controller owns these shared files.

**Interfaces:** Consume the four stable new runners; no product behavior changes except reviewed integration fixes. Native Cel probes execute after generated atlases exist; real browser multi-touch must be a ROM prerequisite. Package continues to include all four ports, six music tracks and archive save tools.

- [ ] Record baseline protected content/art/audio/save inventory and verify it after integration, including unchanged generated packed data within HTML and canonical atlas bake outputs.
- [ ] Wire focused runners into host/browser/native gates, with real result-body Chromium checks and generated-Cel native probes before packaging. Extend path filters for every new runner/header/script.
- [ ] Run the combined `MX_SWEEPS_IN_MATRIX=1 sh test/run_tests.sh` once on the reviewed candidate; handle concrete failures through scoped fixes, not broader speculative rewrites. Run meaningful real browser checks if locally possible and inspect output screenshots.
- [ ] Obtain one broad independent final review including this plan's Review Focus and all task rulings. Address its findings through the documented bounded fix wave and re-review.
- [ ] Publish ordered reviewed commits directly to checked-current main without force; verify tree identity and every applicable CI family, including all48 physics jobs triggered by core paths. Preserve superseded/failing attempt evidence and fix failures without weakening assertions.
- [ ] Download the resulting all-port ZIP and verify exact source identity, CRCs, checksum coverage, executable formats, six audio hashes and source HTML/save tools. Preserve the complete review evidence and controller rulings in a separate archive, deliver both, then remove only this plan's temporary SDD workspace.
