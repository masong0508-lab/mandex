# Mandex PR Content Recovery Implementation Plan

> **For agentic workers:** Use superpowers:subagent-driven-development for scoped implementation/review, with isolated worktrees and serial integration. Root coordinates publication and final validation.

**Goal:** Recover the distinct content and compatible improvements in PRs 56–59 while preserving the current game and saves.
**Architecture:** Extend current engines and UI; import authoritative archived authored data through separate catalog/build interfaces. Integrate task commits serially onto the current main baseline.
**Tech Stack:** Shared C float/fixed engine, DS/3DS/Dreamcast front ends, standalone JavaScript/canvas browser game, Node asset tools, GitHub Actions.
**Spec:** `docs/superpowers/specs/2026-11-28-pr-content-recovery-design.md`.

## Execution status

Tasks 1–6 are implemented and have passed scoped specification and quality review. Their checked items record completed implementation and focused evidence; final exact-source CI and official packaged builds remain Task 7 gates.

| Task | Reviewed implementation | Result |
| --- | --- | --- |
| 1: rubble poses and retries | `e7ecabd` | Passed; integrated with current physics |
| 2: Breaker and shot tools | `aaf9ac9` | Passed after real relay carry fix |
| 3: portrait and inspection | `e40d59f` | Passed; combined input fixtures updated |
| 4: contracts, saves and soundtrack | `52651f7` plus integration metadata link fix | Passed after Dreamcast preflight reload and bounded browser navigation fixes |
| 5: presentation and FX | `8bb1b96` | Passed after RNG lifetime, stable victory and drinking reaction fixes |
| 6: DS shock-ring sampling | `d2aa0ca` | Passed; 2,052 identical angles and 8,568 pixel cases |
| 7: final integration and delivery | Combined source | Whole-branch review, exact-source CI, main integration and verified ZIP pending |

These are local implementation commits. The recovery PR publishes an identical source tree through GitHub's object API; its remote commit and final main commit identify release builds. Feature provenance, retained successors, preservation boundaries and reviewed evidence are recorded in `docs/PR_CONTENT_RECOVERY_2026-11-28.md`.

## Global Constraints

- Baseline is main `249f979cedba29977ead4b9d7e32580f362eeb0d`; preserve existing IDs 0–1109, old scores/stars, Secret City, 18 finale phases, creator data, canonical art/Golden Cels, settings and platform behavior.
- Preserve the existing Trial source, generated header and embedded payload byte-for-byte.
- Preserve #91 powered aiming and #93 Trial kind translation; never replace modern whole-engine or whole-UI files with archive versions.
- Retain current optimized physics and adaptive profiles. No extra per-cell runtime buffers or unmeasured large caches.
- Bugs/features need real failing behavior tests before implementation; behavior-preserving optimizations need independent parity and cost evidence, not source-text tests.
- Run focused gates while editing; the integrated full suite and all-port CI are the final gate. Do not run redundant full suites simultaneously in every worktree.
- Do not push, merge, post remote reviews, or close PRs from worker agents. Root does authorized publishing after reviews and checks. No worker subagents.
- Each worker supplies a dedicated focused test runner; root wires all runners into the integrated host/CI gates. Avoid concurrent edits of `test/run_tests.sh` or shared workflows, except Task4's audio packaging/deployment changes.

## Review Focus

- Old saves and ambiguous archive progress must never be silently relabeled or overwritten.
- Private finale sources, creator routes and contracts must remain distinct despite formerly overlapping numbers.
- Input ownership must survive shot/scene/viewport changes, modal/camera modes, chugging and valve seating.
- New cosmetics and audio must not perturb simulation RNG, source artwork, stock, life budgets or result saving.
- Fixed-point, saturated rubble pools, profile caps, long labels and standalone/offline playback need executable coverage.

## Task 1: Correct final rubble poses and support retries

**Files:** `core/mx.c`, `web/index.html` physics sections, focused native/browser tests, focused test gate wiring.
**Interfaces:** Keep public engine APIs and solver ordering. Native final-pose sync belongs after the final substep and before moving TNT; browser already defines `syncChunkPoses()` but does not call it in production. Do not edit gadget math, catalogs, camera/HUD or presentation.

- [x] Use archive `f120a96`, `216b57c`, `6d96d24` and current code to reproduce final cached-cell offset after body contact and a freed-slot support retry delay. Audit measured approximately 0.225 cells stale position and a 20-tick unsupported-island delay in both math modes.
- [x] Add real update-path regressions for moving TNT fuse/explosion position, empty/dead-leading-cell chunks, sleepers, idempotent sync, a saturated 16-slot pool, slot freeing, and oversized islands.
- [x] Run the new tests against baseline and record the expected failures.
- [x] Add the minimal sync/retry changes while preserving border-mask BFS, normal support interval, 512-cell split, inverse-mass caches, hard/soft wake and stack bounds.
- [x] Pass new tests in float/fixed, existing moving-TNT, collision/collapse and browser counterparts; self-review, commit and report exact evidence. Root handles full matrix.

## Task 2: Restore Breaker, transient shot selection and truthful flight actions

**Files:** `core/mx.h`, `core/mx.c`, `core/mx_meta.h`, `core/mx_meta.c`, tool/HUD sections in `ds/source`, `3ds/main.c`, `dreamcast`, `web/index.html`, focused power/launch/save tests.
**Interfaces:** Append `PW_BREAKER=6` / `MX_TOOL_BREAKER=7`, preserving old IDs and `st_pw[4]`. Catalog owner will grant `pw_left[PW_BREAKER]` and corresponding browser stock. Keep existing `mx_release`/guide shared launch calculation and existing picker API; portrait owner changes geometry, not picker card data. Do not edit catalog/level limits or camera layout.

- [x] Extract the original Breaker behavior and tool references from PR58 and native flight-label reference `317fb2b`.
- [x] Add failing float/fixed/browser tests for 0.65 energy cost per HP on partial/complete standing and moving hits; preserve collision/armor/TNT behavior. Test actual release consumption, unavailable stock, legacy counters/options and legacy saves.
- [x] Implement Breaker in the current optimized collision paths, all native tool cycling and DS touch selection, browser picker/options, and descriptions.
- [x] Make in-level browser picker selection transient for the shot without changing `OPT().tool` or saving preferences; preserve entry unequipped, explicit disarm, cancel, soda/valve protections, keyboard and the captured launch power. Clear temporary state on shot replacement.
- [x] Correct DS/3DS/Dreamcast Beans prompts before/after jet use, preserving Burp and ordinary dive priority and behavior. Add production-path action coverage.
- [x] Pass stock/launch/aim, tool feedback, save/options and platform host compile gates; self-review, commit and report. Do not change persistent counter layout.

## Task 3: Recover portrait controls and inspection

**Files:** `web/index.html` input/camera/HUD and browser regression tests. No native/code-data/catalog/picker-stock edits.
**Interfaces:** Extend current `CAM.manual`, `PLAY_INPUT.pan`, `resetPlayInput`, `nextMan`, `backFromPlay`, `pullVec`, `openToolPicker`, `dive`, and objective HUD. Catalog work may add a route to load/back; preserve those hooks when integrating.

- [x] Add behavior regressions for 60px portrait tool/sling buttons, a full-width `W-24` by 60px flight action, and portrait walking exit requiring a second tap within 2.5 seconds for the same walking man. Keep landscape behavior and labels NEXT MAN/END RUN.
- [x] Add portrait aim-inspection with active-district live target fit, zoom limits 0.55–1.8, Find Targets and Back to Aim through the existing manual-camera owner. Use existing pinch/wheel and retain generic C/right-drag camera when inspection is unavailable.
- [x] Guard gameplay actions/keys while inspecting, including Space/T/brackets; allow camera/back actions. Eligibility requires play/aim, no active pull/chug/stun/valve/soda/pan/tool modal. Pan/pinch starts only in the usable world area.
- [x] Invalidate inspection on actual viewport change, blur/hidden, scene, mode, man or sling change. Clear stale owned input on nextMan/backFromPlay without breaking captured shot ownership.
- [x] Add the 0–100% meter using clamped `pullVec`/PULL, zero when unlaunchable. Preserve powered trajectory semantics and action order Burp, unused Beans jet, plain dive, disabled DIVING.
- [x] Restore walk look-ahead in both directions, portrait fast-flight/stuck bounds and objective-safe insets (bottom aim160/inspect-or-fly112/walk174; top152 with TNT+streak else138). Preserve wide sling entry and summit priority; adapt safely on small viewports.
- [x] Pass existing manual camera, walk camera/finish, multitouch, objective, tool, jump/punch tests plus new production event tests. Render and inspect portrait/landscape and both art styles. Commit/report with screenshots kept as QA only.

## Task 4: Restore all 96 contracts, progress, briefs and soundtrack

**Files:** new authored contract sources/generator/runtime header, `core/mx.h`, `core/mx.c`, `core/mx_meta.*`, journal/front-end save buffers as needed, all native selectors, browser catalog/load/win/selector/audio, asset/deployment/ROM workflows, content/save/navigation tests.
**Dependencies:** Integrate reviewed Task2 first so Breaker IDs/stock are available. Start from the combined branch containing other reviewed work. Do not remove current camera/input hooks from load/exit.
**Interfaces:** `MX_NUM_LEVELS=1110` stays campaign end; add `MX_TOTAL_LEVELS=1206` for native playable/save bounds. Contracts are1110–1133 (#58) and1134–1205 (#59). Native Metro source IDs1206–1212 map explicitly to unchanged Trial indices1050–1056. Browser LEVELS remains1110, using a separate contract catalog and explicit private-source resolution.

- [x] Recover #58 authored JSON verbatim and #59 exact family/mode descriptors with commit provenance. Generate isolated builder operations through existing house/target/pad/tube helpers, not a replacement Trial pack.
- [x] Create independent archive fixtures by executing old production builders. Assert all96 raw layouts/targets including actual HP/ranges, rooms/native palettes/browser colors, pads, quarter-cell tubes, men, walk flags, stock, names/hints/briefs. Expected totals: #58 179targets/181rooms/8pads/4tubes/4walking; #59 300targets/324rooms. Assert all96 grids unique and absent current campaign raw layouts.
- [x] Preserve exact quarter-cell tube endpoints (u16 quarter units, including37.5/42.5/66.75/57), original22 browser room colors and native palette0–3. Explicitly translate archived target kinds6boss/7healer.
- [x] Add discoverable Contracts navigation across four ports. Preserve #58 three initial unlocked jobs and Overtime entry, #59 independently open18districts and Open/Bank/Chain/Guard men8/5/6/9. Preserve schematic review, authored briefs, recommended two charges for #58 and normal stock for #59.
- [x] Keep Trial/Secret City progression bounded at1110; use explicit completion routes/sentinels, bound all mountain/backdrop checks, preserve all18finale transitions and creator routing.
- [x] Extend native v4 progress arrays/write lengths to1206 without moving old slots. Require payload6108, journal6120, padded VMU6144, DSEEPROM8192. Test old1110 v4 fixture, v2/v3, options, interrupted VMU journal writes, new-slot zero fill and last contract round trip. Document forward upgrade. Do not infer ambiguous84/132 archive saves solely from overlapping modern data; use proven signatures/provenance or explicit archive import.
- [x] Migrate uniquely namespaced #59 browser contract stars to the correct new records; preserve all current data. Provide explicitly identified #58 archive import if recovered progress is offered; never relabel current Trial stars60–83 automatically.
- [x] Restore deterministic six-track browser generator/manifest, lazy playback plus standalone synth fallback; route #58 local bands0–5/6–11/12–15/16–18/19–21/22–23. Test switches/volume, denied playback, stale async completion, hidden/back/Trials cleanup and no unrelated fetches.
- [x] Generate all six WAVs (total7376808bytes; verify first three against archive hashes) in build/deploy, package beside HTML with checksums, retain offline playable HTML. Keep current Golden Cels/boot-smoke ROM workflow.
- [x] Pass native float/fixed contract load/idle, true browser constructor/load and portrait/landscape navigation, save/journal, archived fixtures, unchanged Trial generation, all finale phases and relevant builds. Update sweep/host playable bounds to exercise new contracts. Commit/report.

## Task 5: Restore result/wardrobe presentation, measured text and bounded browser FX

**Files:** `web/index.html` visual/event/result/text/FX/lighting sections and browser/render tests; supporting generator only if necessary. Integrate after navigation/portrait interfaces settle.
**Interfaces:** Retain current rig, animation transitions and both art styles; default/canonical bake actors must remain visually identical. Gameplay/result saving, stock and physics RNG must be independent of cosmetics.

- [x] Inspect archive clips `96f5272`, expressions `a040aec`, wardrobe/station `15700c4`, measured text `3bb22e6`, and archived tests. Recover the three distinct victory clips, defeat recovery, occasional completed-tool expression, level-local wardrobe effects and enclosed station through current rig/overlays; do not import old poses wholesale.
- [x] Account for the independent audit's earlier #59 animation features: `ad1640b`/`e4dc97c`/`1d65fd9` draw-only interpolation of rubble body poses, walking/flying actors, living targets and rotating cases between fixed ticks, with mode/teleport/punch discontinuities suppressed; ragdoll paint-transform parity for jiggle/burp/mirror and safe face/dive transitions; `f981d89`/`0e827c0` bounded eased visual inflation, stable pre-fill seating/support and readable fill/release feedback. Recover compatible behavior without per-cell caches or simulation changes. Preserve newer Golden Cels hand-mounted two-bottle choreography, cross-port dive spin and canonical bake poses; give evidence for any intentionally retained modern successor.
- [x] Add failing lifecycle/result tests with real draw/update code, including120Hz, degenerate joints, retry/new-level resets and drawing-scope isolation. Verify gameplay progression and save timing are unchanged.
- [x] Recover bounded measured text/caption wrapping for long recovered names, narrow options and cutscene captions, after current navigation is in place. Verify no overflow/overlap at phone/desktop sizes.
- [x] Preserve important rings within fixed FX caps and route direct decorative emitters through current profile budget without extra simulation RNG calls; test pools of decorative, mixed and all-important effects in Low/Balanced/Quality.
- [x] Adopt only verified parity-preserving bounded mask clearing/backing-resolution vignette and distant-sleeper axis rejection. Test large-small-large masks, both styles, edge/tangent cases, viewport/scaling changes; use warmed comparable cost evidence where optimizing.
- [x] Keep current rectangle fill and existing modern fast paths. Review but do not add unproven memory-heavy actor/terrain/per-cell caches; record exact dispositions.
- [x] Run browser visual/animation/FX/camera/creator tests, inspect actual Chromium captures across art styles/detail levels, and verify unchanged canonical bake assets. Commit/report.

## Task 6: Recover exact DS shock-ring stepping

**Files:** `ds/source/main.c`, focused angle parity test and focused gate.
**Interfaces:** Replace only the dot-loop angle calculation, retaining every sampled angle and draw path. No persistent table or new world memory.

- [x] Inspect `d2317a6` and `97d4551`; execute an independent reference comparison for all2052angles at ring sizes8–64.
- [x] Apply quotient/remainder/carry stepping, with parity and concrete reduction of repeated division work. Preserve fixed-point overflow bounds.
- [x] Pass angle parity, DS host render and ARM build. Commit/report for fresh review.

## Task 7: Integrate, account for all PR content, publish and build

- [x] Generate scoped reviews for every task and resolve material findings before serial integration. Keep a durable ledger of commits, checks and decisions.
- [x] Produce a feature-level disposition matrix for PRs56–59: recovered source/proof, already integrated successor, or measured reason for retaining modern behavior. No silent content omission.
- [ ] Run integrated host/browser/native/art/save suites and fresh whole-branch review. Run exact-head CI including physics matrix and all-port ROM build.
- [ ] Push/create recovery PR(s), merge only green compatible work into latest main, then verify final main head and builds. Post authorized review/disposition references on old PRs and close superseded ones only after their distinct work is accounted for and integrated.
- [ ] Verify final package source commit, file checksums and playable artifacts; provide DS/3DS/Dreamcast/web builds and report actual hardware-testing limits.
