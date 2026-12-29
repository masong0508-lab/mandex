# Native sequel furnishing target queries — 2026-12-19

## Change and platform scope

The Dreamcast and 3DS editions now reject definite fixed-furnishing ray misses
against their immutable Q9 recipe boxes before reconstructing full world-space
colliders. This keeps every finite component, original narrow-phase float
operation, distance comparison and ordered tie. Turned bays, nonfinite inputs,
large coordinates and unusual ray inputs retain the original path. Moving,
held, resting and deferred furnishing queries are unchanged.

A camera-wide segment is prepared lazily once per trace. Each eligible bay
translates and rotates that integer segment into its authored recipe space.
An expanded segment/box separating-axis test only rejects definite misses.
The 16-Q9-unit margin covers endpoint and origin truncation, cancellation near
positive and negative 32,768, and the original near-parallel slab threshold.
All survivors still use the original world-space float slabs. There is no new
persistent cache, Yard field, saved state, draw budget or simulation limit.

**DS/DSi keeps its previous query implementation.** Two actual-ROM experiments
failed to improve the public-input heavy route, so neither is shipped on ARM9.
The final DS ROM from this change alone is byte-identical to the e306c33 ROM,
SHA-256 `218b5b8b67d491c1b4e9fcbe4910b296fd08ff97edb806bcb48566cf50db311a`.
Its nominal heap reserve remains 69,240 bytes. This is a linker allowance,
not a measurement of live heap consumption. Browser code is unchanged.

## Correctness and measured work

The focused regression freezes the complete prefilter-free e306c33 trace as
an independent ordered traversal. It compares 65,536 queries, including
60,537 hits, across all six native jobs, axis and face-edge rays, live parent
pose changes, distant coordinates, turned bays, resting/changed identities,
non-unit rays and range fallback. Every selected owner/slot and every float
hit-distance bit matches. The native configuration decodes 3,129,467
furnishings instead of 7,457,883 in this corpus: **58.04% fewer decodes**.
The DS configuration asserts the retained original decode count instead.

A separate 16,560-case geometry check covers all 23 authored layouts, three
orientations and both front signs. It includes explicit
`nextafterf(32768, 0)` extrema, near-parallel and zero directions, and face
boundaries. All 16,238 exact intersections survive conservative rejection.

The counterfactual run without the new rejection retains the exact query
results but fails the required decode-reduction assertion. This distinguishes
reduced real work from a test that merely confirms an added branch exists.
The shared native host suite also checks the six jobs, finite construction,
contacts, furniture, population, controller adapters, profile storage and
cross-language support rules.

An uninstrumented x86 host microbenchmark runs 81,920 rays per scene with the
Dreamcast/3DS population configuration. Alternating baseline and candidate
order gives the following CPU measurements for the hoisted implementation:

| Scene | Baseline seconds | Candidate seconds | Query CPU reduction |
| --- | ---: | ---: | ---: |
| Midnight Salvage | 0.418988 | 0.269678 | 35.64% |
| Dawn Express | 0.477752 | 0.297331 | 37.76% |
| Foundry Chimes | 0.424031 | 0.276524 | 34.79% |
| Domino Docks | 0.426015 | 0.294373 | 30.90% |
| Glass Arcade | 0.386021 | 0.260161 | 32.60% |
| Rush Hour | 0.436043 | 0.292191 | 32.99% |

These are target-query measurements on a host CPU. They do not establish
Dreamcast or 3DS hardware frame rate, or a whole-game speedup.

## Rejected ARM9 experiments

Both experiments rebuilt with devkitARM 16.1. A fresh-save DeSmuME run uses
only ordinary keypad inputs to enter the hub, reach Dispatch, select practice
Midnight Salvage, launch into the tram, then aim and launch into Crown Tower.
ROM symbols are read only to observe progress and timing. Every run genuinely
clears both mission objectives with the same final position, 400 simulated
ticks and 100 presentations. These are route measurements, not identical
world snapshots at every presentation.

| Build | Route refreshes | Worst input interval | Intervals over 250 ms |
| --- | ---: | ---: | ---: |
| e306c33 baseline | 1,974 | 635.175 ms | 73 / 100 |
| First recipe prefilter | 1,989 | 651.890 ms | 73 / 100 |
| Hoisted query setup | 1,983 | 651.890 ms | 73 / 100 |

The 250 ms responsiveness requirement remains unchanged and fails in all
three runs. The small ARM9 regressions are the reason the DS path is retained
byte for byte. This work does not close the heavy-collapse performance gap or
establish 60 displayed frames per second on any console.
