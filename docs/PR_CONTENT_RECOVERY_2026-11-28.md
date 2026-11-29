# Mandex recovered content and continuity

## Baseline and integration status

The recovery starts from main `249f979cedba29977ead4b9d7e32580f362eeb0d`, after PRs 76–93 were integrated. That exact main passed all 24 workflows, including the 48 physics shards and the all-port ROM package. Those results are baseline evidence, not acceptance of the changes described below.

The user authorized recovering outstanding work, preserving newer content, and integrating verified changes into main. Recovery work is being completed in the existing isolated checkouts. Final combined review, exact-source CI and package verification remain required before publication.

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

PR 59 browser progress has an unambiguous `PD.contracts` namespace and migrates to the recovered records. PR 58 reused indices 60–83, which now belong to Trials. Its progress therefore requires an explicitly identified archive import; current Trial scores are never automatically interpreted as old contract scores.

## Performance decisions

The current border-mask traversal, fixed-step simulation, optimized collision paths, inverse-mass handling, bounded rubble pools and adaptive profiles remain. Recovery adds no per-cell interpolation cache or large unmeasured native buffer.

The archived blanket rectangle fill was measured at 4.35 times the cost of the current packed-map workload in the original recovery audit, so the current fill stays. Existing single-body hash bypass, visible-tile culling, sparse blast selection and improved canonical art also stay. Cosmetic changes must not consume gameplay randomness or change stock, life budgets, collision positions or result-saving order.

## Acceptance record

Completed before this continuation: scoped reviews and focused native/browser tests for corrected rubble poses/support retries, Breaker/shot selection, portrait controls and DS shock-ring sampling. DS sampling retains all 2,052 angle values and 8,568 pixel cases.

Continuation audit: older PR successors checked, original contract JSON verified, unchanged Trial sources/payload confirmed, and current orientation, multitouch, tool-feedback, landscape selection and walking regressions passed. The final combined branch must additionally run the contract and presentation runners, real Chromium navigation and visual checks, host/native/save/art gates, exact-source physics matrix and all-port builds. Physical hardware FPS or complete hardware playthrough is not established by these checks.
