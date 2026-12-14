# Layered Construction Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Add visibly layered finite buildings and interactable architectural wreckage across the current sequel ports.

**Architecture:** Preserve the primary bay load solver and add procedural secondary construction with finite damage masks. Generalize independent debris interaction and bound collapse admissions, while batching intact construction and interpolating browser presentation where possible.

**Tech Stack:** Existing C shared simulation, Dreamcast PowerVR, DS GPU, 3DS renderer, JavaScript/WebGL2 and the existing standalone HTML packer.

**Spec:** `docs/superpowers/specs/2026-12-14-layered-construction.md`

## Global Constraints

- Preserve all six 3D missions, campaign adapter, furniture identities, doors, floor elevations and stair openings.
- Native member assemblies have at most 16 finite secondary identities; active fragment and furniture pool caps stay unchanged.
- Use the existing engine for browser, Dreamcast, DS/DSi and 3DS; do not claim the reference creator's frame rate or threading architecture.
- Keep authored fixed construction cheap; do not turn every nail into a body.
- Separate controlled-time visual evidence from real-time performance evidence.

## Review Focus

- A player removes an end-wall skin and expects the framing, room and remaining lining to survive.
- A tilted rafter is grabbed far from its original bay; its shape, identity and damage must survive throwing and sleeping.
- A whole tower releases hundreds of fittings; input and near debris must retain service without airborne pieces snapping to the ground.
- A modified settlement is left and revisited; finite construction must not regenerate or duplicate.
- Browser and handheld doors/stairs must remain traversable after new layers and roof geometry are introduced.

### Task 1: Native finite construction and rendering

**Files:** create `sequel/dreamcast/yard_construction.h`, `sequel/dreamcast/yard_construction_test.c`; modify `yard.h`, `yard.c`, `yard_pvr.c`, `sequel/handheld/yard_render.c`.

**Interfaces:** `yard_construction_count(g,b,index,slot)` returns the finite recipe count; `yard_construction_part(g,b,index,slot,part,out)` returns an attached part; `yard_construction_bounds(part)` returns conservative transformed half extents. `Piece.layersBroken[24]` and `layersHurt[24]` are the persistent finite masks. `YardMember` carries shape, layer, fastener, roll and tilt.

- [x] Add geometry assertions for layer separation, remaining framing, finite masks, correct roof bounds and unchanged openings; observe baseline failure.
- [x] Implement bounded wall/roof recipes, actual renderer pieces, layered trace/navigation and targeted damage.
- [x] Run the new construction test and existing city/navigation/trace/structure checks; inspect rendered views.
- [x] Commit the reviewed native construction change.

### Task 2: Native bounded activation and interactive wreckage

**Files:** modify `yard_fragments.h`, `yard_furniture.c`, furniture fields in `yard.h`, native interaction/tick code in `yard.c`; add focused native tests.

**Interfaces:** `yf_spawn` returns a slot or -1. Fragments carry owner/member/part and serial; state 3 is held. `yf_active` defines common integration/contact eligibility. Furniture uses deferred finite identities for bounded collapse admissions; the exact queue API is recorded in the implementation ledger before integration.

- [x] Reproduce structural pickup failure, distant stale impacts and collapse admission overload through production functions.
- [x] Add fragment targeting/grab/throw/local wake, seven material profiles, held-safe recycling and near/recent/visible priority.
- [x] Bound furniture releases and avoid floor queries for unsupported rising/far fragments; scope the existing floor index before structural release.
- [x] Verify finite identities, held-pool saturation, actual support loss, journal return and operation counts; build DS memory map.
- [x] Commit the reviewed native lifecycle change.

### Task 3: Browser construction and debris presentation

**Files:** modify `sequel/web/salvage.js`, `market_gl.js`, `market_art.js`, `midnight.js`; focused tests under `sequel/test`.

**Interfaces:** Existing primary structure inputs and fixed-step mission behavior stay unchanged. Secondary pieces carry finite authored IDs, shape/rest pose and attachment metadata. A common physical-member path handles furniture and detached architecture. Render interpolation reads previous/current poses and never mutates simulation state.

- [x] Add tests for local layer reveal, finite secondary attachments, detached pickup and local wake; observe failures on the baseline.
- [x] Replace selected wall/roof recipes, add bounded prism batches, retain intact compound batching and material normal anchoring.
- [x] Generalize architectural interaction, correct rotated bounds and priority; add presentation interpolation if it passes state invariance checks.
- [x] Run construction/furniture/structure parity/render bounds and real WebGL input checks across all six missions.
- [x] Commit the reviewed browser change.

### Task 4: Integrated evidence and delivery

**Files:** build outputs and verification report; update relevant build/test manifests only as necessary.

- [ ] Review the integrated diff independently against the spec and fix important findings with focused regression cases.
- [ ] Build browser, DS/DSi, 3DS and Dreamcast from the same revision, inspect exact-revision workflow results, and check open PR state without merging drafts.
- [ ] Record actual rendered intact/exposed/debris views and a playable input sequence; run real-clock performance separately if available.
- [ ] Package the new HTML/console set with exact revision, checksums and honest limits; publish authorized repository changes and provide the files.

## Execution notes

The user has repeatedly authorized implementation and all-port propagation. Proceed with the native and browser tasks in coordinated parallel ownership, without asking for a redundant design approval. Root owns shared interfaces, native interaction and integration; browser, native scheduling and native construction/rendering have disjoint agent ownership. Any interface adjustment or unverified platform is recorded in the verification report.

## Verification checkpoint

The layered browser/native implementation is committed in c6e4ea0f and a29e1e2. Native geometry, lifecycle, navigation, support, targeting, renderer and all-six-mission tests pass. Exact-revision SDK builds pass for DS, 3DS and Dreamcast; the complete keyboard and touch mission route passes on a29e1e2. The controlled construction capture exposed an inconsistent partial touch-release sequence in the test; the corrected capture retains its original throw-state assertion. Desktop views show actual exposed framing and roof rafters.

Matched DeSmuME tests found a sustained DS slowdown in the first two candidates, so publication remains gated on another measured build. The next candidate preserves collision results while caching immutable member geometry, rotated draw packets and pending-admission scores and removing renderer-only work from physics. Controlled-time pictures and host profiles must not be presented as hardware FPS. Final measured results and artifact checksums belong in the release verification report.

The third candidate, fec83d5, passed the rendered construction capture and the complete keyboard/touch mission route. All 16 captures were inspected, including the cottage, exposed wall framing, carried/thrown sheets and roof rafters. Its matched DS heavy window still completed only 37 frames and 148 simulation updates versus baseline 48 and 188, so the slowdown remains an open release gate.

Independent review found and reproduced a native wood/tile rebound lookup error, browser admission-induced floor snapping, missed browser long-member end contacts, a native attached-part prompt/action mismatch, and hooked-fragment recycling during the catch delay. The corrective pass adds production regressions and fixes those behaviors. Native direct pulls retain the selected finite layer, and both browser and native admission protect active interactions. The browser preserves deferred poses and uses conservative covered-cell contact bins.

Actual ARM9 PC/LR samples identified repeated empty pending-bay scans, a variable-modulo dependency loop and coarse floating-point bay tests as material costs. The corrective candidate replaces the repeated scan with an eviction-aware temporary bitset, advances the cursor by wrapping, and adds a cached conservative integer rejection ahead of the unchanged floating-point contact test. Local evidence includes 80 admission/physics comparisons, 49 cursor comparisons, 42,000 bay-bound cases and 2,520 byte-identical whole-world route snapshots for the new rejection. These are correctness and operation-cost checks; the next packaged ROM must still run the unchanged hardware-refresh benchmark.

The fourth candidate, 316a4d2, passes host tests, the complete keyboard/touch browser routes, rendered construction capture and all three SDK builds. The matched DS heavy window improves to 39 frames and 156 simulation updates but remains below main's 48 and 188. The separate packaged-ROM opening-mission cadence gate also fails at 41 presentations over 180 hardware refreshes, below the unchanged 45-presentation requirement. Neither result is treated as a completed console release.

The fifth candidate targets the measured ARM9 costs without changing populations, update rates or debris limits: a support-scope conservative bay-bounds snapshot, exact integer decoding of signed Q9 recipe coordinates and Q6 resident positions, and direct unrotated box packet generation. Fixed room bays are excluded from projectile scans before loading velocity, while moving fixed vehicles and newly falling rooms remain eligible. Local native and handheld suites pass, including 18,840 cache-lifetime comparisons, all 65,536 recipe coordinates, 2,766,332 position-quantization comparisons, 8,192 complete resident records and 1,260 additional packet boundary cases. A six-job, 2,520-step whole-world trace matches 316a4d2 exactly. Exact-ROM timing, the unchanged packaged playthrough and independent delta review remain release gates.

The fifth exact ROM, 8ac928d, reaches 43 presentations over the strict opening test's 180 refreshes, still below its unchanged requirement of 45. Its matched heavy-collapse window reaches 41 frames and 160 simulation ticks against main's 48 and 188. The idle window still presents 60 frames over 180 refreshes while maintaining 180 simulation updates. Host tests and the controlled construction capture pass; these results do not close the DS performance gate.

The sixth pass follows the remaining ARM9 samples. It reuses exact keyed building-footprint bounds, reuses the player's floor result when the foot did not move, and rejects distant fragment/member pairs using already-cached conservative bounds before the unchanged narrow phase. Every pitched-roof child bypasses the flat-base rejection. Boundary tests retain 692,012 child contacts across 806,652 cases, including 30,660 roof contacts beyond the flat base. The unrotated renderer helper is kept out of line because compiler inlining enlarged box() and slowed the measured cached-object stage. Exact fragment-grid floor conversion and an authored furniture-anchor cache remove repeated calculations without changing pair order, update rates, populations or finite capacities. Grid and anchor regressions cover 1,056,857 and 56,448 cases. The complete revision still requires its own ROM measurements and unchanged CI playthrough.

The sixth exact ROM, 4b0af97, passes Midnight's strict opening cadence at 45 presentations over 180 refreshes, but Dawn Express remains below the unchanged gate at 44. The matched heavy window reaches 42 frames and 164 simulation ticks versus main's 48 and 188. A separate diagnostic full route passes all six stages, public movement/aim, doorway and staircase traversal, finite furniture exhaustion, same-camera bump restoration and campaign return; that diagnostic mode does not clear the strict cadence failure. The browser's GLES, standalone build/play and all 16 construction captures pass, but a 16-minute package download consumes its job allowance before full recording finishes. The seventh candidate extends only that job's wall-clock allowance from 30 to 45 minutes; all tests, inputs and gameplay thresholds remain unchanged.

The seventh pass uses a bounded, read-only DS hardware-timer observer, validated against byte-identical raw timing/state/capture files. It targets measured repeated work: complete furniture recipe lookup, shared-angle furniture bounds, building candidates for furniture impacts, exact DS Q12 rendering bases, and non-contact structural fragment pairs. The impact mask retains 130,056 original candidates across 169,344 boundary queries. The recipe and angle regressions cover 64,802 and 44,928 exact cases. Fragment stepping matches the original solver over 3,361 complete pool snapshots, including the unchanged 20-candidate cap, corrections to both bodies and late wakes; 731,070 of 1,267,755 original candidates can be conservatively rejected. Renderer packets remain identical across five production scenarios and 9,216 original-arithmetic cases. These are correctness and operation-work results, not new hardware frame-rate claims. The complete seventh revision requires its own SDK build, strict ROM route and matched heavy-window measurement before release.

The seventh exact ROM, 0e5e358, reaches 44 frames and 172 simulation ticks in the unchanged heavy window, versus baseline 48 and 188. Midnight passes the strict opening cadence at 45 presentations per 180 refreshes; Dawn remains at 44 and fails. The separate diagnostic route again passes all six stages, stairs, finite furniture, bump restoration and campaign return. Host tests, all three SDK builds and the complete keyboard/touch browser route pass. All 16 construction captures remain identical to the reviewed fourth/sixth evidence. The packaged all-platform release remains gated on strict DS cadence and the measured heavy regression.

The eighth pass preserves binary32 rounding while replacing selected integer floor and power-of-two conversion calls on DS. It keeps every preceding arithmetic expression unchanged. Numeric regressions cover 3,093,319 cases per configuration, including signed zero, subnormals, adjacent boundaries and the valid negative integer endpoint. Walking now rejects distant damaged wall assemblies before decoding their children; pitched roofs still bypass the aggregate envelope. The boundary regression retains 2,131,812 walking contacts, including 13,230 roof contacts outside the flat base. A pass-local active-furniture score memo invalidates each evicted or reused slot while preserving the global minimum cache, ordering and tie rule. Across 48 whole-world comparisons per port it reduces DS score calls from 23,539 to 3,720 and native calls from 2,030,425 to 40,320; disabling invalidation is caught by the regression. These are exactness and operation-count results. The eighth revision still requires SDK builds and the unchanged real-clock ROM tests.

The eighth exact ROM, 7fce8a4, passes host tests, the complete browser routes and all SDK builds. The matched heavy window still completes 44 frames and 172 simulation ticks. Its worst completed input-poll interval improves to 501.454 ms and mean renderer time to 62.662 ms; the build still misses the release cadence target, and these are not retail-hardware measurements. Idle presentation improves to 82 frames over 180 refreshes. The strict route passes Midnight at 45 frames but fails Dawn at 44, below the unchanged 45-frame gate. A separate full diagnostic route passes all six jobs, door/stair traversal, furniture exhaustion, bump restoration and campaign return; diagnostic success does not clear the cadence gate.

The ninth pass follows that exact-ROM evidence. Scoped building queries enumerate existing candidate bits in the same ascending order, and civilians/unavailable guards skip a pursuit-distance calculation whose value is unused. Reference comparisons cover 16,550 lot lookups, 16,550 obstacle checks and 6,408 complete actor transitions, including 104 pursuit cases. The DS renderer protects cache entries already used in the current frame, falls back to the original drawing path when a bucket is occupied, and uses more of the same existing packet storage. Its three live geometry/parameter submission hashes and vertex counts match the original renderer; packet tests retain the unchanged face budget, geometry and lighting. A bounded 420-update whole-world cache probe finds 3,650 fewer rotated-bounds cache misses with 1,024 entries instead of 512, at an additional 16 KiB of DS memory. This cache change preserves the finite-identity-derived cache slot and exact angle/extent key and exact arithmetic. These are measured operation counts and correctness comparisons; the combined ninth revision still requires full suites, independent review, SDK memory verification and the unchanged strict/heavy ROM tests.

The ninth exact ROM, dddccc4, passes all SDK builds and its separate diagnostic route, but Dawn still presents 44 frames against the unchanged 45-frame strict gate. Its matched heavy window remains at 44 frames and 172 simulation ticks, while idle presentation falls from eighth's 82 frames to 74. The DS map confirms the additional 16 KiB cache leaves 88,464 bytes in the nominal heap region. The operation-count improvement did not translate into higher combined-ROM throughput; these measurements do not isolate which ninth change caused the idle regression.

The bounded tenth correction restores the previous 512-entry bounds cache to recover that memory, retaining the cache correctness regression. It also keeps fragment_structure_contact out of line on DS so its large contact body does not remain in the hot tick function. This changes no formula, collision order, capacity, population, fixed-step rate, rendering detail or validation threshold. Focused DS correctness tests, the unchanged six-job state trace, independent delta review and actual SDK/ROM measurements determine whether the compiled layout helps; no speed improvement is claimed before those measurements.
