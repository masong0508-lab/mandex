# Reactive Results Shape Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make stationary results actors more responsive and distinctly shaped, with accurate contacts and animation-controlled facing across all ports.

**Architecture:** Keep browser geometry and native indexed/HD geometry behind results-only branches. Preserve shared native map signatures and introduce a single native presentation clock consumed by all three frontends. Independent owner state drives bounded local shapes; the last painted eligible pose remains frozen until recovery completes.

**Tech Stack:** Canvas/JavaScript, C99 fixed-point helpers, DS/3DS indexed rendering, Dreamcast PVR, Node and host C probes, Chromium/CDP, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-11-29-reactive-results-shape-design.md`

## Global Constraints

- Preserve campaign levels, contracts, finales, music, save formats and IDs, outfits, art styles, authored gameplay/cutscene animations, controls outside results, and deterministic gameplay physics.
- Keep the result actor's root, upper attachments, feet and shadow stationary under local contact. Each captured region retains its own owner until release or scene cancellation.
- Browser supports independent real pointer IDs, including simultaneous left/right cheek holds, crossings, partial release and a fresh navigation press during a hold. Native retains one stylus plus independent controller owners; do not claim native capacitive multitouch.
- Remove the results TURN button and manual facing shortcuts on every port. Preserve the existing browser selector `((level + (score | 0)) % 4 + 4) % 4`; native uses the equivalent settled nonnegative level/score selector without any new gameplay RNG draw.
- Freeze the last painted eligible pose on successful capture, keep it frozen through every owner and recovery tail, then resume the same clip. Rejected presses do not freeze or become delayed captures.
- Keep all clothing opaque and retain existing garment coverage, including flesh-colored Birthday Suit briefs and Wolfman fur/tail. Cosmetic changes are results-only: a simple vertical cartoon crease, rounded local highlights and warm shading. No anatomical opening, ring or starburst center mark.
- No new dependencies, heap allocation in native rendering, dynamic native texture uploads or whole-frame deformation buffers. Preserve idle fast paths and source/forward mapping consistency.
- Do not weaken verification gates or infer hardware performance from host tests. Verify the exact delivered source/artifact SHA and relevant workflows before claiming a release.

## Review Focus

- Fresh input at a turn/plateau boundary must use the painted pose, never a future sample; cover in browser and native lifecycle probes.
- A second pointer or shoulder during recovery must preserve the first owner's pose, target and release semantics; cover in each task's ownership probes.
- Diagonal and crossed pulls must remain local, bounded and visibly shaped without folded triangles, pinholes or widened garment coverage; cover numeric, indexed and live pixel probes.
- Resize, lost capture, navigation and controller disconnect must clear only the relevant owners and avoid click-through; preserve real event and native loop tests.
- Palette-only outfits and alternate atlases must retain coverage, source pixels and UVs; test true generated art separately from fallback art.

### Task 1: Native local width and recoil solver

**Files:** Modify `core/mx_result_body.h`, `test/result_body_test.c`, `test/result_body_render_test.c`; runner only if required for focused cases. Do not edit controls/frontends or their harnesses.

**Interfaces:** Preserve `mx_result_body_begin/drag/release/tick/active/source/destination/region` signatures. Add `mx_result_body_set_rear(MxResultBody*,int)` with idempotent same-facing behavior. Keep the legacy toggle as a temporary compatibility wrapper until Task3 removes its consumers. Publish rear Q8 bounds `MX_RB_CHEEK_INNER=256`, `MX_RB_CHEEK_OUTER=4096`, `MX_RB_CHEEK_TOP=1792`, `MX_RB_CHEEK_BOTTOM=3584`. Rear spring shape fields may be `shape,vshape,tshape`; front behavior remains compatible.

- [ ] Write failing public-behavior tests for independent-axis diagonal width, at least five-pixel outward Classic DS contour travel, inward compression, visible outer-crest picks, local tap/rebound/regrab and exact recovery. Preserve error/overflow/front owner cases. Record RED output.
- [ ] Implement the spec's Q12 X/Y field and two-stage inverse. Use bounded monotone forward solves and per-axis spring clipping. Implement the rear shape axis and sharper held tracking plus damped release. Use the native solver audit for candidate formulas, with no changes to clothing or source art.
- [ ] Add independent geometry properties: fixed center/attachments, both-side monotonicity, both round-trip directions with at most 8 Q8 Manhattan error on the coefficient/grid fixtures, no mesh fold on either diagonal, and no overflow at integer extremes. Add actual indexed no-hole, unilateral/opposite-side and settled-byte fixtures. No hardcoded internal coefficient assertions that merely mirror code.
- [ ] Run `sh test/run_result_body_tests.sh`; run the native harness to identify compatibility fallout and report it explicitly for Task3. Save commands, return codes and key output. Full integrated host suite is owned by Task4 after all task consumers are updated.
- [ ] Self-review, write task report with RED/GREEN evidence and changed paths. Root stages and commits the reviewed task; do not commit or push from the worker.

### Task 2: Browser separate lobes and reactive contact

**Files:** Modify `web/index.html`, `test/browser_result_body_test.js`, `test/browser_result_body_live.py`; runner only for necessary actual assertions. Do not change embedded game content, native files or generated art.

**Interfaces:** Preserve result pointer capture/navigation entry points. Remove `resultBodyTurn` and manual `turned/rear` overrides. Keep `resultVariant` selection and existing result timing. Contacts publish actual painted deformed paths and frontmost blockers. Additional bounded spring/shape fields are internal to `RESULT_BODY` and always reset through existing lifecycle paths.

- [ ] Add failing checks for no TURN action and all four real win selections plus loss, pose freeze/resume, compliant diagonal drag and stationary tap/rebound, regrab, second-pointer arrival during recovery, and backing-buffer invalidation. Record RED output.
- [ ] Implement independent results-only near-rear lobe contours with fixed top attachment, separate highlights and warm material-correct shading. Keep a simple vertical non-explicit center crease. Restore the thong's actual rear cloth strap above skin as an opaque blocker. Birthday Suit retains briefs; no ring, opening, starburst or exposed new material.
- [ ] Implement bounded time-based local poke/drag/release response, exact eventual rest and layer-accurate belly/underarm/cheek picking. Preserve root/feet/shadow, independent pointer owners, capture offsets, cancellation and existing save/nav semantics. Remove manual turning and reclaim layout space; use painted eligibility for hints.
- [ ] Rewrite live fixtures to choose lawful win3 rear intervals and front-only loss. Use real CDP pointer IDs and independent visible landmarks, keep exact pointer-move delivery waits, and measure distinct rounded lobe contours/inner separation plus fixed zones. Cover 320x568,390x844,568x320,960x540, Classic/Golden, human/workman/Wolfman, thong and covered Birthday Suit. Verify no TURN affordance, no RNG calls, clothing occlusion and frozen same-time neutral/hold/release/settled pixels.
- [ ] Run `sh test/run_browser_result_body_tests.sh` and the related existing browser animation/frame/input regression scripts that use changed helpers. Use available Skia only as supplemental shape evidence; actual Chromium CI remains a required gate. Do not download a browser through a previously denied route.
- [ ] Self-review and save a task report with RED/GREEN evidence, commands and artifact paths. Root commits; do not stage, commit, push or spawn subagents.

### Task 3: Native automatic presentation and frontend integration

**Files:** Create `art/mx_result_frames.h` as the shared existing-frame adapter. Modify `core/mx_result_controls.h`, `ds/source/main.c`, `ds/source/gfx.c`, `3ds/main.c`, `dreamcast/main.c`, `test/native_result_body_handheld_probe.h`, `test/ds_render.c`, `test/n3ds_render.c`, `test/dc_render.c`, `test/result_body_test.c` only for controls consumers, `README.md`, `docs/RESULT_BODY_CONTROLS.md`, and the generated package README text in `.github/workflows/roms.yml`. Remove temporary `mx_result_body_turn` after migrating all callers.

**Interfaces:** Consume Task1 source/destination/region and idempotent facing setter. Add `mx_result_controls_begin(MxResultControls*,int won,int level,int score)`, `mx_result_controls_tick(MxResultControls*)` and `mx_result_controls_pose(const MxResultControls*)` returning a small shared presentation pose (frame phase plus contact mask). Keep sprite IDs out of core headers; map a shared pose enum in each frontend or shared existing-art adapter. `mx_result_pad` respects the pose's eligibility and releases by owner before acquisition. Renderer, picker and input consume the same last-painted pose.

- [ ] Write failing tests using production outcome selection and existing frame samples: win3 ticks57/165/222/231/240, other wins/loss never rear, former X inert, early held inputs require fresh edges, successful capture freezes the displayed sample through recovery. Record RED output. Preserve save, navigation, stereo, owner and scene isolation cases.
- [ ] Implement the shared presentation lifecycle and per-port frame mapping, sampling once per visible frame after actual post-bonus outcome entry. Keep unsupported turns/montage contact-ineligible, BACK_C stable through rear plateau and FLEX_A eligible at front rest. Preserve independent score actors and authored non-result animation clocks.
- [ ] Remove TURN action, button and result shortcut; implement two wider handheld action rectangles with a gutter and identical draw/pick geometry. Keep B/Menu and Start/Continue priorities and existing game-control meanings outside results. Update result hints and player documentation.
- [ ] Integrate the new Dreamcast rear patch using the spec's shared support and knots; verify both diagonals, UV bounds, stable perimeter/light interpolation and one-side locality. Keep legacy neutral topology unless a one-quad alternative is proven visually identical. Allow unsupported DS frames to use the neutral blitter while eligibility rejects hits.
- [ ] Update real frontend harnesses with actual outcome/final-bonus fixtures, all win variants/loss, independent owners, no TURN, controller loss, frozen/settled same-pose bytes, unchanged fixed zones and generated-art cases. Run `sh test/run_native_result_body_tests.sh` and `sh test/run_result_body_tests.sh`. Capture existing/native selected-art differences and any limitations accurately.
- [ ] Self-review and write the task report; root stages/commits after review. No worker remote or Git mutation.

### Task 4: Combined verification, preservation and release

**Files:** Update the committed result controls documentation and a new pass report; adjust verification scripts only for concrete discovered gaps. Source fixes route through the owning implementer and review. Temporary logs, manifests, review packages and controller rulings live under this plan's ignored workspace.

- [ ] Run the focused integrated suites against shipped and actual generated Golden art. Compare protected content and canonical non-result frames to baseline. Record missing local tools honestly; use exact-head CI for actual browser/native SDK gates.
- [ ] Run one complete integrated host suite and relevant browser/native/render gates. Resolve concrete failures with regression evidence; do not weaken fixtures to force success. Obtain a fresh broad review of the complete baseline-to-head diff and a bounded fix wave.
- [ ] Refresh remote main and open PR status; use the already authorized non-forced main update with exact expected head. Verify every uploaded Git tree/blob and read back main before beginning release accounting. No unsolicited messages/reviews to people.
- [ ] Wait for required exact-head workflows and all relevant jobs, including physical platform builds, actual Chromium touch/pixel checks and generated-art validation. Use unchanged-input workflow attestation only when the workflow's relevant inputs are provably unchanged; do not use prior passes as evidence for changed inputs.
- [ ] Download the final workflow artifact, verify its upstream digest/CRC, inner 22-file layout and all 21 SHA256SUMS entries, exact HTML/source/music/README commit, native binary formats and safe archive names. Preserve full ROM content and deterministic soundtrack packaging.
- [ ] Save new all-port ZIP and review evidence archive, including controller rulings and exact CI/source/package provenance. Inspect final screenshots as internal QA. Deliver verified links, source SHA, key improvements and real limitations; do not claim unperformed hardware testing.
