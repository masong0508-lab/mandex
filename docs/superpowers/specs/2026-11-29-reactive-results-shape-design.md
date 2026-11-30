# Reactive results shape and automatic facing

## Goal and authority

Continue the completed results interaction pass from main `38092d2c41fe3b51844e1c6006d1960db68fc8b2`. Make the stationary actor feel more responsive, with two independently shaped cheeks rather than a shifting joined blob. Remove manual turning: the selected result animation alone determines facing. Preserve all recovered game content and ship a verified browser/DS/3DS/Dreamcast package.

The user has authorized continued improvements, integration and pushing directly to main. No new approval or feature branch is required. There are no open pull requests at the start of this pass. The supplied sketch is not a required asset: the permitted finish is a simple vertical cartoon crease and warm, rounded shading. Do not add an anatomical opening, ring, starburst center mark, or change garment coverage.

## Global Constraints

- Preserve campaign levels, contracts, finales, music, save formats and IDs, outfits, art styles, authored gameplay/cutscene animations, controls outside results, and deterministic gameplay physics.
- Keep the result actor's root, upper attachments, feet and shadow stationary under local contact. Each captured region retains its own owner until release or scene cancellation.
- Browser supports independent real pointer IDs, including simultaneous left/right cheek holds, crossings, partial release and a fresh navigation press during a hold. Native retains one stylus plus independent controller owners; do not claim native capacitive multitouch.
- Remove the results TURN button and manual facing shortcuts on every port. Preserve the existing browser selector `((level + (score | 0)) % 4 + 4) % 4`; native uses the equivalent settled nonnegative level/score selector without any new gameplay RNG draw.
- Freeze the last painted eligible pose on successful capture, keep it frozen through every owner and recovery tail, then resume the same clip. Rejected presses do not freeze or become delayed captures.
- Keep all clothing opaque and retain existing garment coverage, including flesh-colored Birthday Suit briefs and Wolfman fur/tail. Cosmetic changes are results-only: a simple vertical cartoon crease, rounded local highlights and warm shading. No anatomical opening, ring or starburst center mark.
- No new dependencies, heap allocation in native rendering, dynamic native texture uploads or whole-frame deformation buffers. Preserve idle fast paths and source/forward mapping consistency.
- Do not weaken verification gates or infer hardware performance from host tests. Verify the exact delivered source/artifact SHA and relevant workflows before claiming a release.

## Browser geometry and interaction

Use the existing projected lower rig and results-only paint branch. Preserve the canonical no-body renderer. Give each near-rear cheek its own rounded lobe, clipped shading and curved lower/inner contour, attached to a stable upper pelvis. A pull changes width and modest height/tilt instead of translating all colored bands together. Restrict inward compression and taper deformation at the attachment. Both cheeks remain separate, bounded shapes and cannot exchange ownership when fingers cross. The vertical center crease remains subtle and follows the stationary central attachment; no exposed detail is added.

Painted contours are the authority for contacts. Publish an exact filled path plus cheap bounds for each eligible visible lobe, belly and underarm, followed by real foreground blockers in painter order. Reject transparent space, the center seam, waistband and clothing/limb/tail/towel occluders where appropriate. Preserve capture offset and all cancellation paths, including backing-buffer resizing before repaint. Contact hints describe actual painted eligibility, not just the upper body's yaw.

Use bounded, time-based response with increasing drag resistance, local poke compression and a restrained release rebound. Keep 30/60/120 Hz responses comparable and return every channel to exact zero. A regrab starts from the currently drawn shape, and one side's release must not reset the other. No new starburst effect is required.

Keep the browser's authored result timing: variants 0–2 stay frontward; win variant 3 turns toward the back through .95 seconds, holds rear until 2.75, returns through 3.70, shows DANCE_A then DANCE_B at 3.70/3.85, and rests front at 4.00. Loss remains frontward. Credits retain their separate looping sampler. Remove manual-turn state and reclaim its layout row while retaining save-warning/retry and navigation touch sizes in portrait and landscape.

## Native deformation

Keep the public source/destination and begin/drag/release interfaces. Rear cheek deformation is a bounded two-stage monotone inverse transform in Q8 indexed-texel coordinates; existing front supports remain valid. Share rear support bounds: inner `256`, outer `4096`, top `1792`, bottom `3584`. Thus `abs(x)<=1`, `abs(x)>=16`, `y<=7` and `y>=14` texels are exact identity. Each cheek reads only its own spring.

Use Q12 smoothstep X rising from q=1 to 8, plateau 8..10, falling to zero at 16; Y rises 7..10 and falls to zero at 14. For W in [-640,800] Q8, inverse lateral q is `qs=q-W*(X(q)*Y(y)>>12)/4096`. For T in [-256,256] and K in [-64,64], inverse vertical is `ys=y-(T*256-K*(y-2560))*(X(qs)*Y(y)>>12)/1048576`. Mirror the final lateral coordinate only. Forward mapping solves the exact inverse in two bounded monotone bisections; no variable division enters the software inverse. Test quantization and overflow explicitly.

Retain spring fields and add one small rear shape/recoil channel per region. Rear x/y drives clamp independently to +/-576 Q8 so diagonal pulls retain width. Let `u=side*x`; W is `u*25/18` for u>=0 and `u*10/9` otherwise; T is y*4/9, and the shape target is clamped side*tx/9. Pokes, held tracking, regrabs and release rebound must remain bounded and settle exactly. The audit supplies candidate tuning, but measured stability/visual evidence governs tuning refinements.

Expand rear source contact to the visible crest: ellipse center `(abs(x),y)=(7,10)`, radii `(5,4)`, restricted to `7<y<13`, followed by the actual renderer's opacity test. Do not accept transparent samples. Dreamcast consumes the shared forward map using a bounded mesh with X knots [1,3,5,7,8,10,12,14,16] and Y knots [7,8,10,12,14], mirrored consistently. Preserve UV limits, positive triangles and shared seams. Preserve the legacy neutral partition if a one-quad path changes lighting/pixels.

## Native presentation and controls

Add one result presentation clock owned by `MxResultControls`, started at the actual outcome transition after the final score bonus. Advance once per visible frame, never per catch-up physics tick or stereo eye. An explicit facing setter replaces toggle semantics and resets only on a real presentation-facing change. Front eligibility is limited to validated FLEX_A geometry; rear eligibility uses BACK_C during the full rear plateau. Other authored turn/montage samples draw normally and reject capture until a valid pose is painted. Held invalid inputs require a new edge.

Win 3 milestones at 60 Hz are 57,165,222,231,240 ticks. Use existing SPIN entry/return and DANCE_A/B artwork, with stable BACK_C at ticks57..164. Use existing appropriate ready/pose/cheer artwork for the other three wins and SAD for loss, ending at the matching front rest. Keep existing upper/side score dancers and their independent clocks. Use the same sampled frame and contact mask for painting, picking and input. Update input releases by owner ID before fresh acquisitions.

Remove only result X/turn actions. Retain Retry/Continue and Menu; expand handheld buttons to use the reclaimed width with a gutter and identical paint/pick rectangles. Keep result save feedback, input isolation, chapter-closer transition and controller disconnect semantics. Neutral Dreamcast draw optimization is optional only if exact appearance is verified.

## Verification and delivery

Add test-first behavioral and numeric checks: lawful automatic facing, no manual turn, real selector/outcome transition, frozen pose versus moving springs, reactive poke/rebound, two-owner independence, exact settling and geometry locality. Test native monotonicity/round trips/overflow, both mesh diagonals and real indexed contours. Require at least five DS-scale pixels of independent outward contour travel at y10 in the Classic human fixture, inward compression, and exact fixed attachments. Browser pixel checks must measure two distinct rounded lobes and center separation, not just a changed bounding box.

Run focused host suites and generated Golden Cels cases, then the complete integrated host gate and actual Chromium touch/pixel checks at the candidate SHA. Cover 320x568,390x844,568x320,960x540; both styles; human, workman and Wolfman; covered Birthday Suit and human thong material fixtures. Preserve canonical gameplay frame pixels and source content. Finish with independent whole-change review, exact-head CI/build accounting, all-port package checksums and a review archive containing evidence and controller rulings.
