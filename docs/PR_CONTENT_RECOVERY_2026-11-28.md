# Mandex recovered content and continuity

## Baseline and integration status

The recovery starts from main `249f979cedba29977ead4b9d7e32580f362eeb0d`, after PRs 76–93 were integrated. That exact main passed all 24 workflows, including the 48 physics shards and the all-port ROM package. Those results are baseline evidence, not acceptance of the changes described below.

The user authorized recovering outstanding work, preserving newer content, and integrating verified changes into main. All six implementation tasks have passed their scoped specification and quality reviews and are combined. Final whole-branch review, exact-source CI and package verification remain required before main integration; the recovery PR and its linked workflow runs record those final results.

## Content that must survive

- The existing 1,110 campaign levels retain IDs 0–1109, scores, stars, Secret City gating and all 18 finale phases.
- Existing Trial JSON, generated native data and the embedded browser payload remain byte-for-byte unchanged. The same applies to the canonical checked-in character artwork. Golden Cels remains available alongside Classic.
- Recovered contracts add 96 distinct layouts at native IDs 1110–1205. Browser contracts use a separate catalog; they do not replace `LEVELS` or relabel existing Trial progress.
- Native runtime-only Metro sources use IDs 1206–1212 and explicitly map to the unchanged packed Trial indices 1050–1056. They are not additional public levels or save slots.
- The authored PR 58 JSON has SHA-256 `490519ca78b095227d799bae53ed61bba98803ff210edce6539f8cb2e7a74961`. Native and browser fixtures independently capture the archived production builders.
- PR 58 supplies 16 Demolition and eight Overtime jobs, with 179 targets, 181 rooms, eight pads, four tubes and four walking jobs. PR 59 supplies 18 districts with four variants each, 300 targets and 324 rooms. Original per-port appearance, hints, briefs, stock and quarter-cell tube geometry are retained.
- Existing creator data, powered trajectory calculations, stock checks, touch ownership, adaptive detail profiles and current optimized physics remain the foundation of the recovered behavior.

## Outstanding PR inventory

| Source | Distinct content to recover | Integration policy |
| --- | --- | --- |
| [PR 56](https://github.com/masong0508-lab/mandex/pull/56), `38457b9` | Portrait flight actions, larger sling/tool controls, two-tap walking finish, camera tracking and touch ownership | Extend the current responsive UI and input owners. |
| [PR 57](https://github.com/masong0508-lab/mandex/pull/57), `ace66d1` | Active-district inspection, target fit, Back to Aim and live pull meter | Preserve modern camera controls and prevent inspection from consuming tools or launching a shot. |
| [PR 58](https://github.com/masong0508-lab/mandex/pull/58), `a74786f` | 24 contracts and soundtrack, Breaker, transient shot choice, corrected flight prompts, rubble pose/support fixes and DS ring stepping | Recover authored sources and behavior through current builders and interfaces; keep the current campaign and optimized engine. |
| [PR 59](https://github.com/masong0508-lab/mandex/pull/59), `3bb22e6` | 72 district variants, independent progress, result clips, wardrobe/station acting, measured text and animation continuity | Keep presentation cosmetic, bounded and independent of simulation, save timing and random state. |

The old branches overlap newer campaign, save, UI and rendering work. Whole-file replacement would discard newer changes. Each distinct feature is recovered or mapped to its retained successor before the old PR is closed as superseded.

## Older closed PR inventory

| PR | Preserved successor |
| --- | --- |
| [18](https://github.com/masong0508-lab/mandex/pull/18) | Alternative portrait implementation superseded by PR 17 (`99a1c6b`) and PR 30 (`076c800`); current actual-viewport fitting, safe areas, mobile creator, menus and captured walking input remain. |
| [19](https://github.com/masong0508-lab/mandex/pull/19) | Large walking controls, duplicate-key touch ownership, sliding, interruption cleanup and nonnegative camera bounds remain in the current responsive implementation. |
| [23](https://github.com/masong0508-lab/mandex/pull/23) | PR 24 (`6b7a01f`) incorporated grounded foot-plane shadows; current 3DS rendering projects each eye independently and Dreamcast retains its ground contact quad. |
| [29](https://github.com/masong0508-lab/mandex/pull/29) | PR 31 (`32807f3`) integrated shared inventory/readiness and native sling meters; PR 32 (`329513a`) added release-time depletion and ID protection. |
| [61](https://github.com/masong0508-lab/mandex/pull/61) | Exact head `4041363` is an ancestor of PR 62 head `9d4d627`; district totals, briefings, next-unfinished navigation and walking-time guidance remain. |

## Save compatibility

Campaign progress retains its original indices. Native v4 saves grow to 1,206 progress records: payload 6,108 bytes, journal record 6,120 bytes, and padded Dreamcast VMU slots 6,144 bytes. The DS EEPROM allocation remains 8,192 bytes. Known older saves migrate with new contract slots empty. This is a forward save upgrade; an older binary may not read the enlarged record.

For known PR 58 or PR 59 native saves, back up the original before playing the new build and run the packaged converter with the explicit archive origin. It checks both journal and payload integrity where applicable, preserves story/settings, and writes a separate save with the archived contracts’ stars and best scores at their recovered IDs. [Native archive save instructions](NATIVE-ARCHIVE-SAVES.md)

PR 59 browser progress has an unambiguous `PD.contracts` namespace and migrates to the recovered records. PR 58 reused indices 60–83, which now belong to Trials. Its progress therefore requires an explicitly identified archive import; current Trial scores are never automatically interpreted as old contract scores.

## Performance decisions

The current border-mask traversal, fixed-step simulation, optimized collision paths, inverse-mass handling, bounded rubble pools and adaptive profiles remain. Recovery adds no per-cell interpolation cache or large unmeasured native buffer.

The archived blanket rectangle fill was measured at 4.35 times the cost of the current packed-map workload in the original recovery audit, so the current fill stays. Existing single-body hash bypass, visible-tile culling, sparse blast selection and improved canonical art also stay. Cosmetic changes must not consume gameplay randomness or change stock, life budgets, collision positions or result-saving order.

## Recovered play and presentation

The browser has a dedicated Contracts tab. DS and 3DS use SELECT to switch the campaign/contract catalog; Dreamcast uses B+Right. Contract progress remains separate from campaign progression. Returning to a damaged Dreamcast contract reloads its intact schematic while preserving earned scores and stars.

Breaker is appended to the existing gadget identifiers and retains the original 65% structural energy cost. Browser shot selection is temporary and does not rewrite the preferred tool. Portrait play restores larger flight controls, a two-tap walking finish, target inspection, Back to Aim and a live pull meter through the current input and camera owners.

All six original deterministic browser soundtrack recordings are generated and packaged next to the HTML, with a hash manifest. Audio settings offer Original or Synth contract music; volume, music and sound effects remain independent. The standalone HTML remains playable with synth fallback. Original recordings are a browser feature, not a new native audio claim.

The current character rig now supplies the three recovered victory clips, the retained fourth rear-shuffle result, defeat recovery, credits cycling, tool reactions and level-local air-station wardrobe acting. The selected result clip is captured once at the real win transition, so later rubble points do not restart or change it. Both art styles retain the current hand-mounted two-bottle choreography and display the soda cheek reaction.

Drawing interpolates body poses between fixed simulation ticks without per-cell buffers. It suppresses interpolation at teleports, mode changes and punch discontinuities. Ragdoll projection follows the actual Canvas transform; visual inflation eases to a bounded silhouette independently of gameplay pressure. Text measurement is bounded to 384 entries, long captions wrap, and narrow menus paginate.

Low/Balanced/Quality visible particle budgets remain 220/360/1,400. Important impact rings can displace decorative effects. Bounded lifetime accounting preserves the original admission decisions, gameplay random stream and audible projectile landing order when visible effects are capped or replaced. That bookkeeping is limited to 1,400 numeric lifetimes; it introduces no native or per-cell allocation. Backing-resolution vignette drawing and distant-sleeper rejection retain pixel parity. No physical-device frame-rate claim follows from local browser timing.

## Acceptance record

Completed before this continuation: scoped reviews and focused native/browser tests for corrected rubble poses/support retries, Breaker/shot selection, portrait controls and DS shock-ring sampling. DS sampling retains all 2,052 angle values and 8,568 pixel cases.

The contract review verified all 96 layouts against independent archived native and browser builders, all 192 actual pointer/touch selections across both orientations, save migration, all 18 finale phases, and byte-identical generation of all six recordings (7,376,808 bytes). Native v2/v3/older-v4 saves, new-slot zero fill, last-contract round trips and interrupted VMU writes passed their focused checks.

The presentation review verified 182 canonical full PNGs against the integrated-main baseline, eight neutral drinking frames, 177 complete Canvas comparisons covering 385,171,200 RGBA bytes, and real result/stock/reset behavior at 120 Hz. A separate differential review matched 1,600 updates, 48,000 mixed particle admissions, 72,976 random draws and 59 audible landings against the original behavior. The reviewed fixes preserve random order after capped particles expire, hold victory selection stable after late rubble scoring, and paint the drinking reaction through the current rig.

Combined host and browser runners include the recovered behavior. CI additionally runs actual Chromium presentation checks in both orientations, both art styles and all three detail profiles, the existing native/save/art suites, the 48-shard physics matrix, and DS/3DS/Dreamcast builds with ROM packaging and boot smoke. Verify the recovery PR and final main commit's run results; baseline success alone is not acceptance. Physical hardware FPS, a complete hardware playthrough, and saves on physical devices remain unverified.
