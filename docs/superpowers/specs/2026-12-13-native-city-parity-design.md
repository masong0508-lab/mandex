# Native furnished city and reactive destruction

## Intent and baseline

The user explicitly requested that everything added to the browser city be
ported to the other editions. Start from published main
`ef1d4c1aaaf5ce07e4e2d34244572098411c4390`. The existing sequel targets are
Dreamcast, Nintendo DS/DSi through the DS image, Nintendo 3DS, and browser.
There is no separate sequel Android, Windows, GBA or PlayStation build in
the current repository. The browser continues serving browser devices.

The requested behavior includes the six first-person jobs, walkable furnished
interiors, finite component destruction, support-dependent falling and sleep,
component carrying, reactive civilians and guards, physical side railway,
damage retained during travel, and material relief. Preserve the existing
campaign, its saves and all prior objectives and controls.

## Approach

Use the existing renderer-independent native Yard C simulation across every
native edition. Its historical file location remains `sequel/dreamcast` to
avoid unnecessary source moves and keep existing host harnesses working.
Dreamcast keeps PowerVR; DS uses its native geometry engine, and 3DS uses
a software perspective rasterizer. They share scene construction and
platform input/presentation adapters. Separate copies of simulation would
drift; wrapping the browser would not supply a native handheld mode.

Procedural component recipes reproduce the browser's authored room furniture.
Compact per-component state retains identity separately from the bounded
moving pool. Renderers consume the same real components and actor joints.
Graphics resolution and visible-detail budgets may scale by platform;
interaction, destruction, missions and reaction rules remain shared.

These implementation choices are the assistant's engineering decisions under
the user's instruction to port the features, not additional user requirements.

## Native world and interfaces

- All six jobs and 15 home buildings, plus the existing authored streamed towns.
- Furniture has stable owner/slot identity; fixed, loose, held, resting and spent
  states; parents release dependent parts; spent parts do not regenerate.
- Floor queries operate at current position, including furniture transferred
  to a different building. Preserve upper-floor sleep and wake on support loss.
- Doors, 12-step flights, landings, stair return paths and damaged-floor holes
  are shared player/NPC collision geometry.
- Physical railway: 40 support pieces, 14 spans, six parked cars in Midnight;
  moving trains lose support above missing side spans. Arcade stays an open plaza.
- Crowd: up to 4,608 compact identities and 12 expiring/coalesced events.
  DS selects 48 nearby detailed agents; Dreamcast and 3DS select up to 192.
  Render poses use 13 joints. Retain configurable density and ragdoll budgets.
- Civilians brace then flee; guards investigate, pursue visible provoking
  players, briefly search last seen locations, and prioritize immediate danger.
- No native runtime allocation per contact and no unlimited fragment creation.

Shared navigation uses foot positions:
`yard_walk_height`, `yard_walk_blocked`, `yard_lot_at`, `yard_door`,
`yard_visit_target`, and `yard_stair`. `yard_furnishings` returns the physical
inventory; `yard_furniture_at` resolves a stable part; `yard_room_name` labels
the existing prompt. `yp_*` functions own the native crowd controller.

## Memory and persistence

Keep Yard within approximately 2 MiB on DS and confirm the complete ARM9 link
fits its actual RAM region. Reconstruct static geometry; keep compact poses
and finite state outside the active pool. A 768-member moving limit does not
permit reviving or deleting inventory identities when a slot is recycled.

A compact changed-town journal must survive travel through more than the old
four-cache limit. The native journal is bounded. If it cannot retain another
changed town, preserve existing destruction and prevent the transition with
clear rebuild guidance; never silently erase older damage. Test overflow.
Rebuild/new job still resets world destruction, as in the browser.

## Handheld presentation and controls

Add an explicit WRECK RUN 3D entry to the campaign pause menu, available without
a hidden button sequence. Support all six job selections and a safe return to
the suspended campaign. Story-linked 3D jobs use the existing native completion
handoff exactly once.

DS/DSi: D-pad movement, touch-drag look, SELECT+D-pad look fallback. 3DS:
Circle Pad movement, D-pad or touch look. A jumps, B punches, X charges/releases
the sling or winch, Y/START opens jobs, L focuses, and R changes the power/kit.
Preserve restart and application-exit chords and block held actions on return.

Both rendering paths have near-plane clipping, depth testing, bounded visible
geometry, directional surface lighting and height/normal-driven bump detail.
DS draws at its native 256x192, with a 42 KiB directional-response atlas and
three filtered mip levels. 3DS uses 256x192 and its existing output scaling.
These are rendering choices, not FPS claims.
Keep elapsed simulation/input correct even if a rendered frame is slow.

## Connected structural failure

The user subsequently requested destruction guided by Aftershock's visible
corner-support failure, buckling and finer debris. Implement this in the
existing game and all native editions. The exact Aftershock physics library
is not a dependency or a verified fact. Keep the current WebGL2 and native
renderers; a WebGPU rewrite is not required for shared destruction rules.

Each authored bay provides four column junctions connected by actual beams
and deck strips. A bounded integer solver traces ground reachability, moves
dead weight down surviving columns, distributes missing-corner loads through
surviving beam paths, and damages overloaded members locally. A disconnected
section falls under gravity independently; surviving connected wings remain.
Falling sections transfer impact load into lower slabs and columns. Rebuild
restores both structural members and finite room contents.

Native `sequel/core/structure_load.h` and browser `yardStructureSolve` use the
same integer rules and are compared with generated vectors. This is a bounded
gameplay structural frame, not a continuous engineering solver or a claim of
Aftershock-equivalent voxel resolution. Native motion and renderer budgets
remain hardware-specific. Do not reintroduce preset whole-row failure delays.

## Verification and delivery

Run the existing native six-job and campaign regressions. Add native tests for
room recipes/navigation, finite damage/carry/support, foreign floors, physical
railway, reactions/LOS/dodge, persistence beyond four towns, full journal, and
memory/render budgets. Exercise the real shared simulation through input APIs.

Build all native editions in CI. Extend packaged DS emulator playthroughs to
enter the actual 3D menu, select every job, walk/look, use powers, enter rooms,
break furniture and return to the preserved campaign. Retain existing campaign
ROM checks. Review actual native renderer frames; separate emulator/host
evidence from physical console performance. Publish source on current main,
verify the exact-revision workflows and downloaded artifacts, then provide
updated packages with any remaining platform limits stated accurately.
