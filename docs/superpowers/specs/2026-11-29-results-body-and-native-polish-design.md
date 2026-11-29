# Anchored results interaction and native polish

## Intent and authority

Continue from verified main `05ba012bde58dcca836c91eb026564abd590831b`. The user explicitly requests a substantial graphical, code, optimization and playability pass, adding a results/game-over Mandex that can be tapped, poked and dragged at his belly, armpits and butt. Their corrections are binding: the actor remains stationary in one place and the two buttcheeks support simultaneous independent touch contacts. Standing instructions authorize implementation and verified direct-main publication, with an updated all-port package and preserved recovered content. Design and implementation details below are controller choices under that authorization, not a claim that the user reviewed this document.

## Existing behavior and approaches

Browser results already use the original connected `drawSpin` rig, four victory variants and a settling loss. Any unmatched tap currently advances or retries. The actor is small in portrait, and the fourth victory's planted hip compensation plus cape prevents reliable rear contact. Native results use existing atlases and retain separate score/star panels. The handheld actor currently appears on the upper screen while any lower-screen touch advances.

Use bounded pose-relative springs and the existing painters/atlases. A complete soft-body or ragdoll replacement would change the character and make fixed anchors harder to guarantee. Invisible rectangular hotspots with only a whole-sprite shake would miss the user's request for accurate local deformation. The chosen approach moves the contacted surface, clothing and details together while pinning the actor origin, feet, head and shadow.

## Required results behavior

### Scope, presentation and access

- Interaction exists only on win/loss results screens. Credits, cutscenes, wardrobe, gameplay physics and save encoding keep their existing behavior.
- Keep the original result celebrations and loss recovery available. Browser entry choreography may finish once and settle into the interactive front stance; a body grab freezes the displayed base pose until release/settling, and an explicit `TURN` control reaches a stable front or rear stance from either win or loss. Native upper-screen celebration/status remains; the lower handheld screen shows one large anchored interactive actor. Dreamcast reserves one actor area beside the results information.
- The actor root, feet and shadow do not follow pointer movement. Local deformation is bounded and springs back to exactly neutral. Native uses fixed `MSF_FLEX_A` (front) and `MSF_BACK_C` (rear) poses; do not classify arbitrary animated atlas frames with the same static contact locations.
- Browser front/rear stances use the existing rig, planted feet and result-only hip/cape staging so the rear actually exposes both clothed cheek surfaces. Preserve existing costumes/fur and both art styles. New deformation must be absent from canonical atlas baking.
- Give the actor usable space on narrow portrait and short landscape layouts. Keep headings, stars, score, notices and every navigation button inside the visible frame, with nonoverlapping actionable areas. A touch outside the actor/buttons is a no-op.
- Retain immediate Continue/Next, Retry, Levels/Menu, keyboard R/N/Escape and native A/START/B behavior. A captured body drag crossing a button cannot activate it; a fresh independent pointer can use a visible button while another pointer holds the actor.

### Contacts and multi-touch

Five anatomical regions: belly, left underarm, right underarm, left cheek and right cheek. Use stable anatomical IDs, independent displacement/velocity/target state and one owner per region. Browser accepts non-primary touch pointers; left and right cheeks can be pulled in different directions simultaneously, and releasing either finger leaves the other grab intact. A second pointer on an already-held region cannot steal it. Crossing fingers never changes ownership.

Browser hit geometry comes from the same `drawSpin` projections and pose transforms used to paint the current displayed character, including upper/lower yaw, sway, crouch, arm crease location, actor placement and scale. Use visible surface/depth information to reject hidden or cape-covered regions and the rear centerline. No runtime pixel readback, second painter pass, or new canvas. Share the armpit projection with its visible crease/tuft and deform the upper-arm contour and detail together. Belly and each cheek get their own bounded shape/position changes, preserving connections and the waistband/cleft. Capture the pointer-to-surface offset so a grab does not snap the part's center under the finger.

Native contacts use selected active atlas/frame anchors and the same inverse deformation/source sampling as rendering, including opacity rejection. Audited indexed source anchors are belly `(0,1)`, front underarms `(-10,-6)/(10,-6)`, rear cheeks `(-5,10)/(5,10)`; verify them in human/Wolfman Classic and generated Golden Cels art. Indexed-to-HD conversion must use actual frame scale/anchors, not an unrelated screen rectangle. A compact smooth influence field must be zero at the head, feet, hands and rear midline. Each cheek stays on its own side of the midline. Native displacement uses integer/Q8 arithmetic and no new framebuffer, texture or heap allocation.

Capture accepted browser pointers and track each ID until its own release. Clear contacts and stale capture on turning, leaving results, retry/load, blur, visibility loss, orientation or CSS/logical resize. Native controls reset on turn/load/leave and controller loss. Spring stepping runs once per presentation frame/tick, never once per stereo eye or painter invocation; idle state has an early exit. Body interaction cannot change score, stars, RNG, campaign progress or simulation state.

### Native controls

DS/3DS stylus owns one physical contact. `X` or the explicit touch `TURN` button changes view. `L` and `R` independently hold the two visible side regions; `SELECT` holds the front belly. D-pad/Circle Pad applies bounded pulls, with symmetric outward pulls when both rear sides are held. Native two-side holds provide the equivalent play action within single-contact hardware limits. Dreamcast uses `X` to turn, left/right triggers for sides, `A` for belly and D-pad/stick to pull; `START` continues/retries and `B` opens the menu. Scope gameplay power selection, debug shortcuts and performance-overlay chords so they cannot fire from these results controls. Preserve existing cutscene handoffs and navigation precedence.

### Save feedback

Browser currently ignores a failed result `pdSave()`. Add a persistent results warning `PROGRESS NOT SAVED` when saving fails, with a separate `SAVE AGAIN` control that retries the existing in-memory record without awarding anything again. A successful save clears the warning; body resets or a repeated failed save do not. Keep result navigation available and preserve native warning priority. No new save schema or progress reset.

## Native rendering and playability improvements

1. Pack 3DS 3×3 and 4×4 tile texels and cache exact BGR colors for brightness values 256, 204, 115 and 92. Preserve original alpha composition, clipping, palettes, invalidation and arbitrary-brightness fallback. Target texel payload at most 35,100 bytes versus the current 69,120. Verify complete reference bytes, including nonstandard brightness, rather than comparing rounded screenshots.
2. DS and 3DS visible standing-cell scans must include the core's three-cell wobble displacement. Derive a shared named bound from the existing value without changing physics. Keep ordinary windows when wobble is inactive, preserve traversal order, and compare active edge fixtures with a full-grid reference.
3. Avoid painting native lower-screen scenery that an opaque Options or 3DS Contracts panel immediately replaces. Preserve view coordinates and input mapping. New opaque result panels likewise avoid drawing a covered lower world.
4. DS `NEW BEST!` uses a strict snapshot of previous best at the win transition, matching 3DS behavior; ties and lower replays do not show a record. Reset the transient flag on load and do not infer it from already-updated saves or late score changes.
5. Dreamcast level load/retry clears the old particle pool, high-water mark and free-slot hint, using the same reset on district transitions. Preserve achievement toasts and unrelated state.

## Global constraints

- Preserve campaign IDs 0–1109, contract IDs 1110–1205, all 18 finale sectors, Secret City, authored level grids, enemies, art assets, soundtrack bytes and existing save encoding.
- Preserve both Classic and Golden Cels, human/Wolfman and outfits; conditional results rendering must not change generated canonical atlases.
- Preserve 60 Hz gameplay, simulation/collision arithmetic and event ordering. The wobble bound is named, not changed.
- No new native framebuffer, texture, per-cell runtime buffer or hot-path heap allocation. Results state has five bounded regions; hidden/idle work must be bounded.
- Main remains the development target. No feature branch/PR, force push or overwrite of a newer remote head. Controller owns staging and serial commits; workers edit only assigned paths.
- Every Critical/Important review finding must be addressed before publication. Actual browser input/pixel gates, native builds and final package checks are required before delivery. Host timings are not physical hardware FPS evidence.

## Acceptance

Independent task and final reviews. Focused regressions must first demonstrate the missing behavior/bug, then pass on implementation. Native exact-reference rendering and full-grid edge comparisons; contact ownership/settling/anchoring and actual frontend input/pixel probes for both styles; browser Node plus real Chromium multi-touch tests in both orientations and art styles, with human screenshot review. Full combined host suite and all applicable exact-source CI, including 48 physics shards when core paths change. Download the all-port artifact, verify its source SHA, CRCs, checksums, executables, HTML, audio and save tools, then provide the package and preserved review evidence.
