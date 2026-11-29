# Rendering and deliberate Metro lifts

## Intent and authority

Continue the user's Mandex improvement and optimization work from verified main `5aba6a724017aef0d48367bf705222944dbcacb4`. The standing instructions authorize implementation, verified publication directly to main, preservation of recovered content, and an updated all-port package. This is a bounded continuation, with implementation choices made by the controller under that authorization.

## Findings

- In all seven city sectors of level 1110, walking right from the sling-side pavement triggers the street lift before the first ground-floor doorway. Native float/fixed and the production browser walking functions reproduce the transfer on tick 44. Jump is needed to enter some authored doorways, so it must remain independent of lift activation.
- 3DS fills a column-major BGR framebuffer with many short horizontal gradient runs. A stereo frame's initial sky/soil fill traverses about 122,400 short column spans. A 720-byte column template can preserve every byte and improve write locality.
- DS copies background rows that the immediately following opaque ground fill overwrites. The normal overview overwrites 32 such rows (8 KiB).
- Browser `wobStep` rebuilds and dispatches four neighbor indices for every occupied cell. An isolated unroll preserves right/left/down/up arithmetic and shows lower warmed host time. Cloud paths are also submitted before visible bounds are considered.

## Approach choices

Keep authored geometry and make city lift boarding intentional through existing controls. Moving or narrowing mouths would alter routes and would still leave accidental boarding sensitive to walking speed. A separate input/button would add interface complexity without improving the existing control scheme.

Optimize the existing render and simulation algorithms with exact reference comparisons. Preserve draw order, detail and simulation rates. Large caches, increased entity caps and changed graphics quality are outside this pass because they need different memory/hardware evidence.

These are controller choices, not a claim that the user reviewed a new design document.

## Required behavior

### Native background painting

3DS paints the initial sky/soil base using one temporary 720-byte BGR column per view, copied sequentially into each framebuffer column. Preserve float expression/cast order, the original horizon denominator, odd-horizon soil overwrite, clipping, stereo projection and all later layers. No persistent cache or heap allocation.

DS copies only sky rows above the ground horizon when `draw_world` immediately calls the opaque ground renderer. Other callers of `gfx_bg` retain full background behavior. Preserve parallax and the final combined framebuffer bytes at every horizon.

### Browser frame work

Unroll only the spring-force neighbor accumulation, preserving right/left/down/up evaluation order, numeric conversions, active-cell order, fracture decisions, event order, quiet-state transitions and gameplay randomness. No larger scratch arrays or new persistent simulation state.

Reject a foreground cloud only if its entire painted extent, including its shadow/highlight/antialiasing allowance, is outside the current pre-shake viewport. Keep camera-off drawing and cloud paint order unchanged. The optimization is acceptable only with complete Canvas RGBA comparisons.

### Deliberate city lifts

Apply manual boarding only to on-foot use in public level ID `1109`, sectors `0–6`. A fresh grounded Slam/Stomp press near a mouth boards the existing route after walking only if still grounded and in range. A concurrent Jump takes precedence. Plain movement and jumps remain free to enter ground-floor doors.

One small transient input latch per walker distinguishes released, ordinary held, and a consumed held press. A successful ride consumes that held press until release, preventing repeated transfers and an immediate accidental stomp during ascent. When the existing jump buffer actually launches a simultaneous press at a ready Metro mouth, Jump also consumes the held Slam/Stomp action until release so a later tick cannot cancel the jump. An already-held Jump whose buffer is spent must not block a later fresh LIFT press after landing. An unsuccessful ride without that Jump does not consume the press. A new airborne press after release retains the ordinary attack. Reset the latch for each life/load/reset. Preserve blocked-exit search, cooldown advancement, time/stock, safe-return position and transfer effects.

Keep all flight tubes and all non-Metro on-foot tubes automatic, including the mountain and Summit route. Existing bindings remain: DS/3DS X or Down/touch Slam, Dreamcast X or Down, browser S/Down/touch Stomp. Provide a readable contextual `LIFT` action label or short `SLAM TO RIDE` / `STOMP TO RIDE` prompt through existing HUD text. A pure read-only readiness query may be shared by native HUDs and the transfer condition; rendering must never change input state.

## Global constraints

- Preserve campaign IDs `0–1109`, contract IDs `1110–1205`, all 18 finale sectors, Secret City gating, scores, stars, creator content, and existing save compatibility.
- Keep authored level data, generated native/browser packs, canonical art, soundtrack bytes, and save encoding unchanged.
- Preserve fixed 60 Hz simulation, collision/math order outside the stated browser spring unroll, current entity/effect budgets, and gameplay RNG/event ordering.
- Do not add persistent per-cell buffers, heap allocation to native frame rendering, or a new user-facing setting.
- Publish verified work directly to main using a checked current parent; do not create a feature branch or PR, force-push, or overwrite newer remote work.
- Report host measurements as host measurements. Physical hardware FPS and real save-media writes require separate evidence.

## Acceptance

Independent task reviews; native guarded pixel comparisons and representative production render checks; browser bitwise state/event comparisons and Canvas RGBA comparisons; native float/fixed and real browser Metro input regressions; existing host/browser suites; all current-source applicable CI including 48 physics shards; actual DS/3DS/Dreamcast builds and a downloaded, checksum-verified all-port package. No open Important or Critical findings at publication.
