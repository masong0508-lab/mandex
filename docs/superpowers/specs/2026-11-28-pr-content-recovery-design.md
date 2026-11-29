# Recover outstanding Mandex PR content

## Intent and sources

The user asked to continue the new commits/build, then explicitly asked to push the pull-request work and update the game without losing forgotten content. This pass accounts for every distinct feature in open PRs 56–59 and integrates compatible work onto current main, rather than replacing the current game with an old branch.

Baseline: main `249f979cedba29977ead4b9d7e32580f362eeb0d`, which includes the fully tested PR93 native Trial enemy correction. Its tree is `2cee21959112de12bd2486bddd9fff9764a1d04d`.

| Archive | Local ref | Exact head |
| --- | --- | --- |
| Portrait play #56 | `origin/pr-56` | `38457b99ee44d8ef6e6778eb336dd0ba3e4a6fad` |
| Inspection #57 | `origin/pr-57` | `ace66d1abe9073d1db91c30afd3e697ea7e0084e` |
| Performance and 24 contracts #58 | `origin/pr-58` | `a74786fa3a62a60b56f45118a3a0e3bea7b087c7` |
| 72 contracts and presentation #59 | `origin/pr-59` | `3bb22e64cc7d7711ef0fb21bcb31339fa1efdbec` |

## Preservation constraints

- Preserve all 1,110 existing public levels, IDs 0–1109, old stars/best scores, Secret City gating, all 18 finale phases, creator files, current canonical art, Golden Cels, settings, and platform features.
- Keep existing Trial source/header/browser payload unchanged. Different archived formats get explicit decoding; Trial kinds are 6 healer/7 boss, whereas #58 uses 6 boss/7 healer.
- Recover all 96 distinct contract layouts, not just titles. An independent audit executed both archived native/browser builders: all 96 agree across ports and none matches the existing campaign or another recovered contract.
- Keep current optimized physics, powered launch/guide calculations, stock checks, touch ownership, manual camera, adaptive profiles, and newest rendering paths.
- No extra per-cell runtime cache or large native allocation without measured need. Do not use an older complete engine, menu, save writer, or ROM workflow as a replacement.
- Exact-head host tests, browser regressions, physics sweeps, DS/3DS/Dreamcast builds, emulator smoke, and packaging must pass before final integration/release. No physical-console FPS claim from host or emulator evidence.

## Approaches and decisions

Whole-branch merges would overwrite newer campaign IDs, UI, saves and engine work. Re-authoring old content would risk losing exact maps and mechanics. Recover the authoritative authored data and individual behavior changes through current builders and interfaces. Independent tasks use isolated worktrees, then their commits are integrated serially and reviewed together.

### Catalog and persistence

Keep `MX_NUM_LEVELS=1110` as the existing campaign boundary. Add `MX_TOTAL_LEVELS=1206` for native playable bounds and progress arrays. Contracts use 1110–1133 for #58 and 1134–1205 for #59. Move runtime-only native Metro source IDs to 1206–1212 and map them to unchanged Trial indices 1050–1056. The browser keeps `LEVELS.length===1110`, adds a separate contract catalog, and resolves private finale layouts explicitly.

The enlarged v4 native payload is 6,108 bytes; its journal record is 6,120 bytes and still fits each 6,144-byte/12-block VMU slot. Old 1,110 slots retain indices and new slots start empty. Preserve known older save migrations. #59 browser `PD.contracts[0..71]` has an unambiguous namespace to migrate. #58 reused main's stars 60–83: import those only through an explicitly identified archive save, never automatically reinterpret current Trial stars. Clearly identify the forward save upgrade; older binaries may not read an enlarged new record.

Recover #58's authored JSON and #59's family/mode descriptors, with source commit provenance. Generate an isolated operation stream through unchanged `house_ex`/`house`, target, pad and tube builders. Preserve original colors and fractional tube endpoints using quarter-cell precision, including `[37.5,42.5,66.75,57]`. Do not round them into the whole-cell Trial format.

#58 contains 16 Demolition and 8 Overtime jobs, 179 landlords, 181 rooms, 8 pads, 4 tubes, 4 walking missions, authored hints/briefs and schematic review. Keep its initial three unlocked jobs and Overtime entry. Grant two charges of the recommended gadget and one of others. #59 has 18 independently open districts with Open/Bank/Chain/Guard variants, men 8/5/6/9, 300 landlords and 324 rooms; preserve variant terrain and normal stock.

Restore all six original browser music loops from the archived deterministic generator (7,376,808 PCM bytes total), with six-track manifest, lazy playback and existing synth fallback. #58 local routing bands are 0–5, 6–11, 12–15, 16–18, 19–21 and 22–23. Preserve independent music/SFX switches and volume. Generate/package/deploy the audio alongside the HTML and keep the HTML playable alone with fallback. Do not fetch these tracks for unrelated levels.

### Gameplay and controls

Append `PW_BREAKER=6` and `MX_TOOL_BREAKER=7`; old IDs and the four legacy power achievement counters stay intact. Breaker spends 65% of normal structural energy per HP for both standing and moving material. Restore transient browser shot selection without overwriting settings. Keep new-level entry unequipped. Correct native Beans flight prompts to reflect the real next action.

Correct cached rubble poses after final physics corrections and before moving TNT. Re-arm the existing support budget when chunk capacity becomes available and stop futile scans when capacity is exhausted. Keep the current solver, support-border traversal, 512-cell splitting and sleeper policy.

Recover portrait 60px tool/sling actions, full-width airborne action, 2.5-second two-tap walking exit, active-district inspection/zoom/Back to Aim, a clamped live pull meter, walking look-ahead and safe camera/objective placement. Extend the current manual camera and input ownership. Inspection must not launch, chug, inflate, change a tool or consume stock. Reset stale input on shot replacement and exit as well as existing load/retry resets.

### Presentation and bounded performance

Recover #59's three articulated victory clips, defeat recovery, occasional completion expressions, level-local rumpled wardrobe and enclosed air-station presentation through the current rig. Preserve both art styles and canonical offline baking. Recover measured text and caption wrapping after navigation is integrated.

The feature audit also identified distinct earlier #59 continuity work: draw-only interpolation of body/actor/case poses between fixed simulation ticks, paint-transform alignment for ragdoll jiggle/burp/mirroring and transitions, bounded eased visual inflation and stable valve seating with readable fill/release feedback. Account for these explicitly and recover compatible behavior without changing simulation positions, cadence or RNG. Retain the newer hand-mounted Golden Cels bottle choreography and current dive spin. Body-pose interpolation is separate from the rejected large per-cell caches.

Recover priority for important impact rings within existing FX caps, enforce profile caps on direct particle emitters, bounded lighting-mask clearing/backing-resolution overlays, distant-sleeper axis rejection, and exact DS shock-ring angle stepping. Verify behavior/pixel parity and relevant performance before adopting. The archived blanket rectangle fill was 4.35x slower on the actual packed-map command stream in the audit; retain the current implementation. Existing equivalent/superior features and unproven memory-heavy caches must receive an explicit disposition rather than a blind transplant.

## Completion

Document a feature-by-feature disposition for PRs 56–59, link the recovery commits and verification, then close superseded PRs only after their distinct content is integrated. Keep current-source review and all-port downloadable builds tied to the final main commit.
