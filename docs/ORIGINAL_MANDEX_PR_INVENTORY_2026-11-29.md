# Original Mandex build inventory, November 29, 2026

This audit compares pull requests #1–91 with the original Mandex campaign at `fbd1d3f3`. The browser runs its own simulation. DS, 3DS and Dreamcast share the C simulation. The four builds offer 1,110 numbered levels, comprising the first 60 story stages and 1,050 trials. Secret City spans levels 1011–1110. Finishing level 1010 makes the level 1099 qualifier available. Clearing the qualifier reveals the chapter. The level 1110 finale crosses seven city and eleven mountain sectors. [Campaign definitions](../core/mx.h) · [Secret City](SECRET_CITY_CHAPTER_4.md) · [Summit guidance, PR #90](https://github.com/masong0508-lab/mandex/pull/90)

## November 30 follow-up

The follow-up covered all 94 pull requests through #94. The original game at `ed8651f` includes the 24 Demolition and Overtime contracts, the 72 district contracts and all six browser music tracks identified in the archive audit below. The 96 contracts have their own directory alongside the 1,110 numbered campaign levels. A browser playthrough opened every contract in landscape and portrait, for 192 selections through the public controls. [Recovery PR #94](https://github.com/masong0508-lab/mandex/pull/94) · [Original game package and checks](https://github.com/masong0508-lab/mandex/actions/runs/46470693622)

PR #93 brought native Trial enemy kinds and starting health into line with the authored pack. Existing players looking to recover progress from a PR #58 or #59 build can use the archive save guide. The sections below record the earlier November 29 comparison. [Enemy parity PR #93](https://github.com/masong0508-lab/mandex/pull/93) · [Archive save guide](NATIVE-ARCHIVE-SAVES.md)

## What reached the build

Of the 91 PRs, 81 were marked merged at the audited revision. Git history contains each one's head or merge commit. Every path those merge commits introduced still exists at that revision. The five PRs closed without a direct merge also have identifiable successors.

| Closed PR | Where the work landed |
| --- | --- |
| [#18](https://github.com/masong0508-lab/mandex/pull/18), [#19](https://github.com/masong0508-lab/mandex/pull/19) | #17 added responsive menus, cutscenes and the portrait editor. #30 integrated touch ownership, larger walking buttons and camera bounds. |
| [#23](https://github.com/masong0508-lab/mandex/pull/23) | #24 integrated grounded walking presentation and foot shadows on 3DS and Dreamcast. |
| [#29](https://github.com/masong0508-lab/mandex/pull/29) | #31 integrated power stock and shot-state feedback. #32 hardened release-time stock validation. |
| [#61](https://github.com/masong0508-lab/mandex/pull/61) | Its head is in main through #62. The trial picker shows district progress and resumes the next unfinished level. |

PR #80 is easy to miss from its branch name. It added the 1,110-level catalog, Secret City, six-stage circuits and the metropolitan finale alongside keyboard gadget navigation. #85 combined the later lift, wide-district camera and aftershock changes. #86–89 then optimized walking, rubble contacts and rendering. [PR #80](https://github.com/masong0508-lab/mandex/pull/80) · [PR #85](https://github.com/masong0508-lab/mandex/pull/85)

## Content unique to the two contract builds

| Build | Authored content absent from the audited campaign | Playable archive |
| --- | --- | --- |
| [#58](https://github.com/masong0508-lab/mandex/pull/58) at `a74786fa` | 16 demolition contracts and eight Overtime missions. Four are walking missions. Six recommend Breaker. Missions include site plans, briefings and tool stock. The browser package contains six original music loops. | [24-contract build](https://github.com/masong0508-lab/mandex/actions/runs/45663687404/artifacts/15044754734) |
| [#59](https://github.com/masong0508-lab/mandex/pull/59) at `3bb22e64` | 18 districts with four sling variants apiece. Open, Bank, Chain and Guard grant 8, 5, 6 and 9 men. Bank adds rubber, Chain adds foundation TNT and Guard reinforces buildings and changes the enemies. | [72-contract build](https://github.com/masong0508-lab/mandex/actions/runs/45834959593/artifacts/15125630822) |

All **96 material layouts** are distinct from one another and from the 1,117 layouts examined in main, including the seven internal city maps. The comparison used material grids before settling. Both archive HTML files match their PR sources byte for byte. The #58 archive contains *Permit Panic*, *Concrete Shuffle*, *Final Notice Funk*, *Overtime Drive*, *Night Shift Shuffle* and *Crown Finale*. Its repository has three WAVs and a generator for all six. [Authored #58 layouts](https://github.com/masong0508-lab/mandex/blob/a74786fa3a62a60b56f45118a3a0e3bea7b087c7/content/demolition_contracts.json) · [#59 district rules](https://github.com/masong0508-lab/mandex/blob/3bb22e64cc7d7711ef0fb21bcb31339fa1efdbec/docs/demolition-contracts.md)

Both old catalogs start at internal level ID 60 and use the selector slot now occupied by Trials. Main assigns IDs 60–131 to existing trials and 1110–1116 to internal city geometry. An integration needs distinct contract IDs, save records, menu entries, win returns and music routing. Preserve old trial stars. #59's browser stars have a separate `PD.contracts` key. #58's stars share numeric slots with main. Also translate enemy kinds explicitly when packing #58. It encodes boss as 6 and healer as 7, while the main browser trial decoder reads those two values in the opposite order.

### Existing enemy differences across ports

The audit at `34293a1` found this mismatch in the existing trial pack. On level 181, Delivery Court 1, the second landlord was a healer in the browser and a three-HP boss in the native game. On level 204, Night Court 4, the first landlord was a browser boss and a native healer. The authored generator assigns code 7 to the Night Court boss. Across the 1,050 public trial maps, 765 entries use code 6 and 74 use code 7, spanning 499 maps. Another 20 code-6 entries occur in the seven internal city maps. The native trial decoder now translates these packed kinds before constructing the target, preserving the native enum used by story encounters and renderers. Native pack tests check kind, starting HP, armor, placement and patrol range for all 6,661 targets across 1,057 layouts in both math modes; the browser pack test checks the complete decoded target records. Material-grid comparisons alone cannot detect these differences. Any later contract import still needs its own format translation and decoded-kind checks. [Authored trial generator](../tools/trial_pack.js) · [Native decoder](../core/mx.c) · [Browser decoder](../web/index.html)

## Other branch work to retain

- **Portrait play.** Main has touch ownership, wide-district sling visibility, manual pan and zoom, a gadget picker and walking controls. #56 also has a full-width airborne action button, larger sling/tool buttons, two-tap walking exit confirmation and additional flight and walking camera tracking. #57 builds on #56 with an aim-time inspection view, a button to fit the current district's targets, a return-to-aim action and a live pull meter. [#56](https://github.com/masong0508-lab/mandex/pull/56) · [#57](https://github.com/masong0508-lab/mandex/pull/57)
- **Gadgets and effects.** #58's Breaker reduces the energy needed to damage standing walls and loose rubble by 35%. Its picker separates a one-shot choice from the saved starting tool. Its HUD shows the Beans jet prompt before the first use, and its effects budget keeps impact rings visible when the particle pool is full. #91 carries forward powered aim prediction for the original game, including inflation, stocked Turbo, Towel glide and clamped pulls. [#58](https://github.com/masong0508-lab/mandex/pull/58) · [#91](https://github.com/masong0508-lab/mandex/pull/91)
- **Performance.** Main already includes the four phone performance profiles, single-body rubble hashing bypass, visible tile culling and sparse aftershock selection. Remaining #58 work includes updating cached rubble positions after collision correction and before TNT checks, retrying structural support when a rubble slot opens, DS shock-ring arithmetic, browser rectangle filling and distant-sleeper rejection, tighter lighting bounds and backing-resolution vignette caching. [#58 implementation and regressions](https://github.com/masong0508-lab/mandex/pull/58)

Geometry comparison and archive inspection establish which content exists. Full mission playthroughs, gameplay balance and physical-console performance require separate verification.
