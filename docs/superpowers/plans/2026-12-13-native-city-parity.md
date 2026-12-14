# Native City Parity Implementation Plan

> **For agentic workers:** Use the Superpowers development workflow. Track
> independently owned implementation tasks here and in the pass ledger.

**Goal:** Bring the browser's furnished first-person city, finite destruction
and reactive population to every existing native sequel edition.

**Architecture:** One portable Yard C simulation, compact stable component
state, shared navigation/crowds, PowerVR rendering on Dreamcast, native DS
geometry-engine drawing and a 3DS software perspective renderer. The handheld
ports share scene construction; adapters own controls and presentation.

**Tech Stack:** C11, KallistiOS/PowerVR, bare ARM9 DS, libctru, host C tests,
DeSmuME ROM tests and the existing GitHub release pipeline.

**Spec:** `docs/superpowers/specs/2026-12-13-native-city-parity-design.md`

## Global constraints

- Preserve current campaign/save/mission behavior and all six 3D objectives.
- Share gameplay code across native ports; no browser wrapper or fake 3D entry.
- Fifteen home buildings, all 14 authored plan families, finite component IDs.
- At most 768 moving furnishing members and 12 active reaction events.
- DS uses a smaller motion tier: 48 furniture motions plus 32 structural
  fragments, with finite identities preserved and nearby motion prioritized.
- DS active crowd48; Dreamcast/3DS192; up to4,608 resident identities.
- DS Low/default home district: four civilians plus two guards, retaining
  full update cadence and the existing Normal/High/multiplier choices.
- Confirm ARM9 RAM fit, bounded geometry and explicit journal exhaustion.
- Report actual build/emulator evidence without asserting device FPS.

## Review focus

- Furniture carried far from its owner or dropped on another building's floor.
- Interior stairs and walls under rotated/reversed building layouts and damage.
- Sixth changed-town visit and a full native persistence journal.
- Held buttons/touch during menu entry, campaign return and slow rendering.
- Native images that draw scenery but omit the interactive component or crowd.

## Task 1: Shared world, rooms and finite physics

**Owner/files:** native simulation agent; `sequel/dreamcast/yard.c`, `yard.h`,
`yard_fragments.h`, new `yard_furniture.c/.h` and native behavior tests.
**Interfaces:** `yard_furnishings`, `yard_furniture_at`, `yard_room_name`,
`yard_walk_height`, `yard_walk_blocked`, `yard_lot_at`, `yard_door`,
`yard_visit_target`, `yard_stair`; tagged `struct Yard` includes `YardCrowd`.

- [x] Reproduce missing inventory, walkable floors, support and railway behavior.
- [x] Port room recipes, navigation and finite identity/damage/carry lifecycle.
- [x] Add compact persistent changed-town storage and explicit overflow behavior.
- [x] Pass real-action support, foreign-floor, far-carry, railway and cache tests.
- [x] Preserve and extend the native job/renderer suite (18,004 frames).

## Task 2: Shared native population

**Owner/files:** crowd agent; `yard_people.h/.c` and reaction tests.
**Interfaces:** `YPeopleSettings`, `YardCrowd`, `YPerson`, `yp_*`,
`yp_parent[13]`; consume shared foot-based navigation and world hazards.

- [x] Reproduce missing native reactions using a public-action harness.
- [x] Implement roster/settings, expiring hearing, brace/flee and guard behavior.
- [x] Add sight memory, hazard avoidance, floor support and finite ragdolls.
- [x] Verify event/actor budgets, neutral guards, walls, recovery and scheduling.

## Task 3: Dreamcast presentation

**Owner/files:** root; `yard_pvr.c`, native Makefile and renderer tests.
**Interfaces:** consume stable furnishing views, shared stair geometry and
`yp_joints`; use actual side-rail bodies and native settings/state.

- [x] Draw real furnished components and stairs, including moved and spent parts.
- [x] Draw joint-based crowd reactions and physical side-rail geometry.
- [x] Extend material relief and room/target/settings feedback within PVR budgets.
- [x] Review production native renderer output and preserve bounded submissions.

## Task 4: DS/DSi and 3DS native mode

**Owner/files:** handheld agent; `sequel/handheld/*`, handheld mains/Makefiles,
host adapter/renderer tests and packaged-ROM 3D playthrough.
**Interfaces:** shared Yard input/update and component/crowd APIs; renderer
`yard_handheld_draw(const Yard*,uint16_t*,int lowres)` produces RGB555.

- [x] Add native perspective/depth renderer and material relief tests.
- [x] Add visible 3D menu, platform controls, story and campaign return handling.
- [x] Preserve input timing through slow frames, transitions and resume.
- [x] Replace the impractically slow DS software drawing path with native GPU
      submission and measure the packaged ROM before release.
- [ ] Meet the release gate in default DS scenes: at least one displayed frame per four
      hardware refreshes (nominal 15 FPS), 50 simulation ticks/second, and bounded input latency. A diagnostic run
      cannot approve a release. Measure large destruction separately.
- [ ] Verify every job, stairs, furniture damage and return through actual ROM input.

## Task 5: Integration, review and release

**Owner/files:** root; native build wiring, tests/workflow, README and artifacts.

- [x] Check latest main/open PRs; isolate work and restore exact baseline files.
- [x] Run native baseline tests before feature implementation.
- [ ] Integrate independently owned modules and run focused plus legacy checks.
- [ ] Obtain a fresh independent review and fix meaningful defects with regressions.
- [ ] Build and verify all native packages and native-rendered evidence.
- [ ] Publish exact intended files using a current-main lease and inspect CI.
- [ ] Recheck new PRs/main, verify archive revision/checksums and save deliverables.

## Task 6: Connected support and collapse (user follow-up)

**Owner/files:** root, independent core reviewer; `core/structure_load.h`,
`dreamcast/yard.c`, `web/salvage.js`, structural and mission regressions.

- [x] Replace aggregate row thresholds with four-junction beam/deck load paths.
- [x] Give disconnected sections their own gravity and impact-driven damage.
- [x] Port the integer rules to browser and every native simulation target.
- [x] Preserve all six existing native mission controller routes.
- [x] Verify mirrored load transfer, C/JS vectors and independent kernel bounds.
- [x] Inspect current rendered collapse footage and rebuild behavior.

### Verified checkpoint

Revision `8bd99706b198b808fa45c3d661ae56935c9b7c85` passed the host workflow,
native DS/3DS and Dreamcast builds, and the complete offline browser keyboard
and touch playthrough. The recorded six-job browser route and Glass Arcade
collapse frames were inspected. The recording uses a driven simulation clock
and is visual/functional evidence, not a frame-rate benchmark.

The same revision failed its actual DS release gate at 11.3 displayed FPS and
43.872 simulation ticks/second. Its all-platform release remains blocked while
the later measured rendering, navigation and collision changes are integrated.
