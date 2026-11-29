# Rendering and Metro Lifts Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Reduce redundant frame work and make both ground-floor and roof routes usable in the seven Metro finale sectors, preserving the recovered game.

**Architecture:** Keep the existing C and JavaScript engines. Native rendering uses bounded temporary work; browser spring accumulation retains exact arithmetic order; lift intent reuses existing controls with one transient latch. Workers own disjoint files where possible; the controller commits serially on main and integrates shared-file tasks after their dependencies are reviewed.

**Tech Stack:** C99 fixed/float core, DS/3DS software rasterizers, Dreamcast renderer, standalone Canvas JavaScript, GCC, Node, Python/Playwright, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-11-29-rendering-and-metro-lifts-design.md`

## Global Constraints

- Preserve campaign IDs `0–1109`, contract IDs `1110–1205`, all 18 finale sectors, Secret City gating, scores, stars, creator content, and existing save compatibility.
- Keep authored level data, generated native/browser packs, canonical art, soundtrack bytes, and save encoding unchanged.
- Preserve fixed 60 Hz simulation, collision/math order outside the stated browser spring unroll, current entity/effect budgets, and gameplay RNG/event ordering.
- Do not add persistent per-cell buffers, heap allocation to native frame rendering, or a new user-facing setting.
- Publish verified work directly to main using a checked current parent; do not create a feature branch or PR, force-push, or overwrite newer remote work.
- Report host measurements as host measurements. Physical hardware FPS and real save-media writes require separate evidence.

## Review Focus

- Odd, negative and beyond-screen horizons must keep identical BGR/palette pixels and leave guard bytes intact (Task 1).
- Mixed materials, broken joints, world edges, width changes and quiet transitions must preserve browser state/event order (Task 2).
- Camera-off scenes and clouds at fractional viewport edges must retain complete pixels and painter order (Task 2).
- A held lift press must not chain, immediately slam, override Jump, survive a reset, or alter blocked-exit fallback (Task 3).
- Mountain/Summit automatic boarding, flight tubes and finale progression must remain accessible; touch labels must match actions (Task 3).

---

### Task 1: Native background painting

**Files:** Modify `3ds/main.c`, `ds/source/gfx.c`, `ds/source/gfx.h`, `ds/source/main.c`. Create focused native tests and `test/run_background_tests.sh`. Add `docs/NATIVE_BACKGROUND_PASS_2026-11-29.md`.

**Interfaces:** Keep `draw_sky(const View *)` and `gfx_bg(...)` call semantics. Add a narrowly named clipped background entry point to `gfx.h` if needed; only `draw_world` may use it before the opaque ground fill. No dependency on the browser/lift task.

- [x] Write guarded reference comparisons for complete sky bases at 320/400 widths, day/night/cel/altitude, odd/even/offscreen horizons; test combined DS background+ground for all parallax phases and representative zoom/shake bounds. Capture the baseline work counts before implementation; use a deterministic work-reduction assertion or test-only instrumentation, not a flaky speed threshold.
- [x] Implement one temporary 720-byte 3DS column with original color expressions and soil overwrite, preserving clipping and later layers. Limit DS copying to sky rows only at the paired background/ground call; retain full-copy API behavior elsewhere.
- [x] Run the focused runner, representative actual DS two-screen and 3DS stereo/bottom render parity, and repeated paired host measurements. Record command/output and any limitations. The controller runs the full combined suite once.
- [x] Self-review and write `task-1-report.md` in this plan's SDD workspace. Do not stage or commit shared checkout files; notify the controller, who will commit this task's owned paths serially for independent review.

### Task 2: Browser structural and cloud frame work

**Files:** Modify only the spring-force portion of `wobStep` and cloud drawing in `web/index.html`. Create `test/browser_frame_work_test.js`, `test/browser_cloud_cull_test.py`, `test/run_browser_frame_work_tests.sh`; add `docs/BROWSER_FRAME_WORK_2026-11-29.md`.

**Interfaces:** Preserve `wobStep(dt)` and `draw()`. A pure cloud visibility helper may be added; it must consume actual painted bounds and the existing pre-shake viewport. Do not change walking/tube code or HUD labels.

- [x] Build an independent baseline oracle from the current function before edits. Compare complete Float32 offset/velocity arrays, fracture masks, support/quiet flags and event/RNG sequence over authored and adversarial 120/360-column scenes. Capture baseline neighbor-dispatch work and paired complete-function time; assert reduced work independently of timing.
- [x] Unroll right/left/down/up force accumulation without regrouping arithmetic, changing clamps, or increasing scratch state. Remove only obsolete neighbor scratch storage.
- [x] Add complete Canvas RGBA reference comparisons for clouds at fractional viewport boundaries, 120/360 worlds, portrait/landscape zoom/pan, camera off, time drift, and both art styles. Apply conservative culling before calling the unmodified cloud painter, in the pre-shake coordinate space and original order.
- [x] Run focused tests, affected existing wobble/collapse/browser tests and paired host measurements; report exact parity and any launch/environment issues. The controller runs the full combined suite once.
- [x] Self-review and write `task-2-report.md`; leave files unstaged for the controller's serial commit and independent review.

### Task 3: Deliberate Metro lifts and contextual controls

**Dependencies:** Tasks 1 and 2 source changes committed and reviewed before editing their shared frontends.

**Files:** Modify `core/mx.c`, `core/mx.h`, `web/index.html`, and existing walking HUDs in `ds/source/main.c`, `3ds/main.c`, `dreamcast/main.c`. Create `test/metro_lift_input_test.c`, `test/browser_metro_lift_test.js`, `test/browser_metro_lift_live.py`, `test/run_metro_lift_tests.sh`; update existing lift tests whose Metro expectation was automatic. Add `docs/METRO_LIFT_CONTROLS_2026-11-29.md`.

**Interfaces:** Keep `mx_walk_input` and frontend input bindings unchanged. Add `int mx_walk_lift_ready(const MxWorld *w)` and browser `walkLiftReady(m)` if needed for a pure read-only contextual HUD query; readiness means eligible active grounded walker, Metro sector, no jam/cooldown, within an existing mouth. The transfer still checks actual exit clearance. The implementer chooses the internal fresh-press parameter/helper while preserving external APIs.

- [x] Reproduce the seven authored Metro street-lift interceptions with production input/update in native float/fixed and browser. Add failing Right/Jump doorway access, fresh grounded press, simultaneous Jump priority, and held-press/no-immediate-stomp cases before implementation.
- [x] Add a transient released/held/consumed latch reset per walking life/load/reset. Capture a fresh grounded press before movement, board after walking only if still grounded and in range, and consume that press upon a successful ride or when Jump wins the simultaneous press at a ready Metro mouth. Keep the chosen action through release; failed boarding alone does not consume the press. Continue cooldown advancement without input. An unrelated fresh airborne press still stomps. No changes to flight or non-Metro tube behavior.
- [x] Use existing Slam/Stomp bindings and HUD/button geometry for a contextual `LIFT` label or short `SLAM TO RIDE` / `STOMP TO RIDE` prompt on all four ports. Do not let rendering mutate the latch. Preserve stock, clock, safe-return position, blocked exit search, transfer effects and mountain/Summit routes.
- [x] Verify held input past cooldown, release/repress, blocked exits and first-clear fallback, cooldown release, expired life, reset, independent air attacks, all seven city sectors, both mountain controls, and ordinary flight tubes. Add real Chromium keyboard/touch checks in portrait and landscape with both art styles, including the ground doorway and ride prompt.
- [x] Run focused native/browser suites and applicable existing lift/relay/campaign/objective tests. Self-review, report red/green evidence in `task-3-report.md`, and leave owned changes unstaged for controller commit and independent review.

### Task 4: Combined verification, main publication and package

**Files:** Wire new focused runners into `test/run_tests.sh` and applicable `.github/workflows/browser-creator-gates.yml` / native render gates. Update README and the pass documentation with measured findings. No authored-content rewrites.

- [ ] Verify plan coverage and preserved content against baseline. Run the full host suite once with exhaustive sweeps delegated to the CI matrix, the production browser integration gates, and the focused runners on the combined source. Review the actual screenshots; retain canonical source/data/audio hashes.
- [ ] Obtain an independent whole-change review on the complete baseline-to-candidate diff; fix all findings in one correction wave and perform one scoped re-review. Record every ruling and remaining material limit.
- [ ] Verify remote main still equals the checked parent. Publish directly with fast-forward/expected-parent protection; if main moved, incorporate it and rerun affected gates instead of overwriting it.
- [ ] Wait for the exact published head's applicable host, browser, render, all 48 physics shards, DS/3DS/Dreamcast and ROM workflows. Investigate any failures; do not deliver a stale package.
- [ ] Download the resulting all-port package, verify its source commit and all checksums/audio files, save the deliverable, and give the user the fresh ROM/HTML ZIP plus concrete improvements, measurements and limits.
