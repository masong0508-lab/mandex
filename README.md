# MANDEX

An Angry Birds-style game: a sticky dad-bod man in red underwear and a pink towel-cape gets flung into voxel buildings and
wrecks them with sandbox-style destruction physics, to evict the landlords inside.  Tasteful, silly, and a tad explicit.

The sequel, *Gastronomical Horrors: A Mandex Misadventure*, runs on browser, DS/DSi, 3DS and Dreamcast. Its walkable city hub connects six first-person demolition missions with a saved 1,001-property campaign: four blocks of 250 properties, followed by the final property and mission. Furnished buildings, layered walls and physical debris remain part of the city. The original market story and optional After Hours bathhouse remain independently accessible. [Sequel campaign, controls and downloads](sequel/README.md)

![poses](docs/man_sprites.png)

One game, four builds: a browser version with its own JS physics, and three consoles sharing one C core:

| Port | Where | State |
| --- | --- | --- |
| Browser | `web/index.html` (single file, open it in any browser) | playable, has its own JS physics |
| Nintendo DS | `ds/` (bare-metal ARM9/ARM7, fixed point) | CI builds NDS ROMs and runs DeSmuME smoke/FPS probes; physical-device performance and cartridge save support remain unverified |
| Nintendo 3DS | `3ds/` (devkitARM + libctru, float, software rendering) | CI builds 3DSX with sprite art and NDSP synthesis; new SD journaling needs console/emulator validation |
| Sega Dreamcast | `dreamcast/` (KallistiOS, float) | CI builds experimental CDI and ELF with audio; VMU saves and fallback tested in Flycast, physical hardware unverified |

The four builds share **1,110 numbered levels** and **504 separate contracts in 122 groups**. The first 60 campaign levels cover the three original story chapters. The Trials include Secret City and the 18-sector finale. The browser creator includes 106 playable starter blueprints. [Original Mandex build inventory](docs/ORIGINAL_MANDEX_PR_INVENTORY_2026-11-29.md)

**Civic districts** append 24 walking jobs in groups **117–122**: **Westgate Offices**, **Crown Shopping Court**, **Northbank Hotel**, **Municipal Works**, **Riverside Clinic** and **Summit Residences**. Each district has Survey, Rebound, Foundation and Security jobs. Survey asks you to clear the occupied floors; Rebound adds rubber approaches and roof pads with Turbo; Foundation uses charged support feet with Quake; Security adds guarded upper floors with Breaker. The earlier 480 contracts keep their IDs and progress.

**Dispatch districts** contain 24 walking jobs in groups 111–116. Look for **Air Mail Row**, **Parcel Arcade**, **Customs Steps**, **Sorting Hall**, **Night Depot** and **Last Collection**. Each job has three pneumatic routes. Match the inlet and outlet colors or read the destinations in the brief from the highest inlet down. Check the route again when changing jobs.

| Job | What to try | Bonus power |
| --- | --- | --- |
| Express | Take an open lane past the glass supports. | Turbo |
| Return | Use the pink end stops for a second pass. | Towel |
| Fuse | Hit a red parcel stack to bring down a pier. | Quake |
| Escort | Break the middle shield before tackling the bat carriers. | Breaker |

On consoles, enter Contracts and use Up and Down to change group. Moving up one group from the first card now reaches **Summit Residences**, group 122. The browser shows the three routes on a site plan before you start a dispatch job. All campaign IDs remain unchanged.

| Port | Open Contracts |
| --- | --- |
| Browser | From **Play**, choose **Contracts**. |
| Nintendo DS and 3DS | Press **Select** on the title screen. Up and Down change group. |
| Sega Dreamcast | Hold **B** and press **D-pad Right** on the title screen. Up and Down change group. |

Demolition starts with three open jobs. Overtime opens at its first job, and district jobs are available from the start. All selectors now display group completion and earned versus possible group stars. Returning to the browser district directory opens the page containing the district you just left. The DS renderer uses a 2,432-byte exact ellipse extent table for common small character and effect shapes; larger radii keep the original arithmetic. Shared native collapse traversal compares linear row bounds and paired fixed-point trig reuses one angle index. These fast paths retain the original visual and physics calculations. Native rubble contacts clip their bucket search to the populated rectangle and skip same-owner cell IDs before decoding them, preserving the original contact order; isolated fixed/float A-B state and timing gates cover this path. NEXT OPEN JOB (B on consoles) searches the current group first and then wraps across the 122 groups, skipping locked and already-cleared jobs. NEXT STAR JOB on the browser (B+Left on consoles) finds a cleared one- or two-star job, preferring the selected group, so you can pursue three-star replays separately. The browser's existing nine authored tracks play during the 96 recovered Demolition, Overtime and district contracts when the optional `audio/` folder is beside the HTML. The 408 added jobs use the built-in theme; no music assets were added. A standalone HTML copy plays the built-in theme. Choose **Options → Audio → Contract Music** to switch between Original and Synth.

Six new contract achievements reward unique cleared jobs, three-star results, and completed or perfected groups. The awards are shared by the browser and native ports, count saved progress from older builds, and cannot be farmed by replaying a previously cleared mission without improving its stars. The native award scan is cached until stars change or a save is loaded; no save-format change is required.

**Perfect District** (B + D-pad Up on consoles) finds a fully cleared district with the fewest one- or two-star jobs remaining, skipping untouched, incomplete and already perfected groups. Ties follow directory order; repeated selection uses the cached browser route projection. The DS directory shows three-digit group numbers.

**Finish District** in the browser, or **B + D-pad Down** on the console contract screen, picks the district you can finish in the fewest jobs. It considers groups where you have already cleared at least one job, skips completed groups, and picks the first unlocked unfinished job. Ties follow directory order starting with the selected group.

Existing native saves keep their campaign records and settings. The next progress write upgrades the v4 payload to **8,148 bytes**, with 24 empty records added when loading a 480-contract save. The 3DS and Dreamcast journals are **8,160 bytes**. Dreamcast still uses 16 VMU blocks per slot (8,192 bytes). The Nintendo DS still uses an 8,192-byte EEPROM. Use the upgraded saves with this release or later.

For new DS saves in DeSmuME, leave the backup type on **Auto**. Check **Options → Data** for confirmation after saving. The packaging test changes Building Collapse, restarts the emulator and changes it back, checking both saves. The DS cartridge write has also been tested with three stars on Last Collection / Escort. These checks use an emulator. Back up any existing save before switching versions.

If you know your **native DS, 3DS or Dreamcast save came from PR 58 or PR 59**, back it up and convert it **before the first save in the new build**. The all-port ZIP includes a Python 3 converter that creates a separate save with the original story, settings and contract progress. [Native archive save instructions](docs/NATIVE-ARCHIVE-SAVES.md)

Browser PR 59 contract stars migrate from their dedicated save field. If you have a JSON progress export you know came from PR 58, choose **Import PR 58 Save** in the Contracts directory to merge its 24 contract records. PR 58 reused early Trial IDs, so the browser keeps existing Trial records under their current IDs.

`core/mx.c` implements the console simulation with a 120×60 voxel grid, rigid chunks, a wobble lattice and eight block materials. `core/mx_meta.c` holds the star, achievement and outfit rules. Generated pixel art lives in `art/`, the sprite generator in `tools/` and host regressions in `test/`. [Porting notes](PORTING.md)

See [November 20 cross-port development waves](docs/IMPROVEMENT_WAVES_2026-11-20.md)
for the historical performance work and feature inventory. Passing CI/host tests
does not establish the requested 60 FPS on original hardware.

## Replay a completed attempt

Original Mandex now records the current attempt in memory on the browser, DS/DSi, 3DS and Dreamcast. After a win or loss, choose **Replay** or press **X**. During playback, **X** cycles normal, half and quarter speed; at the end it plays the clip again. The DS also provides touch controls for Replay, Speed, Again and Exit. Browser replay has mouse and touch buttons in portrait and landscape layouts.

Watching a clip cannot earn another score, star or achievement or write gameplay progress. The browser returns to the earned results with **Esc**, **B** or **Return to Results**. Native **B** or the DS Exit button returns to the title. Existing results interactions and ordinary retry/next-level controls remain available outside playback.

Recordings hold up to 60 seconds of simulation and 8,192 ordered input events. If either limit is reached, the game identifies the recording as a partial clip. Starting a new attempt or closing the game replaces or discards it; these are temporary input replays, not video exports or saved cross-platform recordings. [Browser replay controls and verification](docs/original-browser-replay.md) · [Native replay controls and verification](docs/original-native-replay.md)

## November 30 · Console aiming and the wreckage meter

In the original Mandex, the three console editions now draw trajectory dots when the current pull can launch. On 3DS, aiming with the pad shows the same guide as a stylus pull. The **Wrecked** meter refreshes as soon as you restart or enter the next district. The 3DS also makes one fewer scan of the 7,200-cell grid when loading a populated level or district. [Four-platform original Mandex build](https://github.com/masong0508-lab/mandex/actions/runs/46470693622)

## November 29: anchored results interaction and clearer replay feedback

Mandex’s result animation determines which parts you can grab. One victory dance turns his back to the player, exposing both cheeks during its pause. Every result ends facing front, with the belly and underarms available. A successful grab pauses the animation until the last part settles. In the browser, two fingers can pull the cheeks independently, and a drag across a navigation button keeps its original grab.

The results layout gives the actor more room and keeps explicit progression, retry and menu controls available. Browser save failures remain visible as **PROGRESS NOT SAVED**, with **SAVE AGAIN** to retry the current progress. Native results show their existing save-failure or unavailable status beside the result information. DS and 3DS combine the stylus with independent shoulder holds; Dreamcast uses its triggers. [Results body controls](docs/RESULT_BODY_CONTROLS.md).

Native rendering uses a smaller 3DS tile cache, includes standing tiles displaced across the camera edge, and skips world drawing under fully opaque menus. DS record labels distinguish a new best from a tied or lower replay; Dreamcast retries clear particles from the previous attempt. [Native rendering and replay checks](docs/NATIVE_POLISH_2026-11-29.md).

## November 29: less rendering work and deliberate Metro lifts

In the seven city sectors of **level 1110**, walking past a lift now leaves the ground-floor route accessible. Stand near a lift mouth and press the existing Slam/Stomp action to ride: **X or Down** on DS, 3DS and Dreamcast; **S or Down** in the browser. The existing touch action shows **LIFT** when boarding is available. Release the action before another ride. Jump takes priority when both actions are pressed together. Mountain routes and airborne tubes retain their automatic boarding. [Metro lift controls and checks](docs/METRO_LIFT_CONTROLS_2026-11-29.md).

The 3DS paints the same sky and soil through one temporary 720-byte column, then copies it in framebuffer order. The DS skips backdrop rows immediately covered by opaque ground. The browser preserves its spring arithmetic order while removing neighbor scratch work, and skips clouds fully outside a conservative camera bound. Authored levels, art, soundtrack and save encoding are unchanged.

Guarded native comparisons and browser state comparisons check parity independently of timing. Host measurements showed lower costs for these workloads; they do not establish console or browser FPS on real devices. [Native pixel and timing evidence](docs/NATIVE_BACKGROUND_PASS_2026-11-29.md) · [Browser state and frame-work evidence](docs/BROWSER_FRAME_WORK_2026-11-29.md).

## November 23: corrected walking animation and frame allocations

The browser now advances its foot cycle from actual grounded travel, matching the four-cell console stride instead of absolute world coordinates. Turns and jumps no longer create false steps, and the 3D walking pose reuses a single scratch object. Left-facing flights, dives and tube exits now use the same mirrored pitch and orientation rules as the console ports. [Animation parity and tests](docs/WALK_GAIT_ANIMATION_CORRECTIONS_2026-11-23.md).

## November 22 browser combat budget: no projectile storms

- The browser now caps simultaneously flying briefcases at **four**, matching
  the shared DS/3DS/Dreamcast core. Crowded bosses cannot flood the screen
  with extra enemy projectiles or excess case-collision work.
- Real throws retain their windups and sounds; full-pool attempts never
  erase existing cases, and parrying frees a slot for later attacks.
- [Projectile budget parity and regression evidence](docs/BROWSER_BRIEFCASE_BUDGET_2026-11-22.md).

## November 22: all-chapter level tactics and clearer first-time play

- Every one of the **40 original and chapter-two levels** now has a
  concise stage-specific objective hint. They tell players whether to
  attack supports, trigger buried TNT, bank off rubber, release sand, use
  pneumatic tubes, jump through walk stages, or parry briefcases.
- The Nintendo DS and Dreamcast already have opening-tip slots; those now
  show useful instructions instead of repeating "evict every landlord."
  The Nintendo 3DS shows the same message during the original brief stage
  introduction. Browser levels without their own authored tutorial receive
  the same guidance; existing more detailed browser tutorials are preserved.
- Hints are **static ROM text**, not per-frame allocations or new levels.
  Objective rules and physics remain identical; no save schema, extra
  sprite, framebuffer or gameplay timer was added.
- [Cross-port tactic parity and checks](docs/EARLY_LEVEL_TACTICS_2026-11-22.md).

## November 22: cross-port presentation, persistent TNT danger and pressure artwork

- The shared C physics engine now exposes **live armed moving TNT count** and
  the most urgent remaining fuse, updated inside the existing physics scan.
  DS, 3DS and Dreamcast keep a readable warning visible while any loose charge
  burns, instead of relying on a short popup that can disappear mid-collapse.
  No second rubble scan is performed by the HUD, and no new heap buffers or
  game-save fields were added.
- Nintendo 3DS and Dreamcast now use a compact, lower-torso pressure shape
  with graduated highlight, creases and an attached waistband rather than
  a giant flat circular overpaint. The 3DS uses a clipped integer ellipse
  rasterizer and the already cached costume tones. Dreamcast reuses its
  existing puff atlas, scaled into an oval, and copies the skin/fur palette
  only when an outfit is changed.
- The previous Nintendo DS bounded inflation sprite remains unchanged.
  No gameplay physics, pressure timing, collision radii or difficulty
  settings were adjusted on any port.
- New tests check multi-charge urgency, fuse expiry, silhouette bounds,
  screen-edge clipping and Wolfman fur recolours. Passing host tests does
  not establish sustained FPS on original hardware.
- [Detailed implementation and verification](docs/PRESSURE_AND_TNT_FEEDBACK_2026-11-22.md).

## November 22: late-Wolfman alley expansion and console tactics

- The final **12 Wolfman levels** now include a second small destructible
  encounter between houses two and three: a glass signal, a cushioned
  rubber spring gate, a collapsible sandbag post, or a reinforced steel gate.
  The original first alley encounter is retained.
- The hazards use the game's existing TNT, rubble, collisions and materials.
  The DS, 3DS and Dreamcast now give short **level-specific tactics**;
  the browser has matching stage tips. No new framebuffer, atlas, physics
  pool, NPC, save schema or stage ID is introduced.
- Real map constructors are checked across fixed/float C and JavaScript.
  See [level design and validation](docs/WOLFMAN_NIGHT_ALLEYS_2026-11-22.md).

## November 22: falling TNT, impact hitboxes and fuse guidance

- **Detached TNT can fall safely.** Gentle contacts and rubber/sand cushions
  do not automatically detonate it. Moderate collisions may arm a short fuse;
  violent collisions or direct destruction still explode, as do nearby blasts.
- An armed loose TNT voxel continues falling, rotating and colliding until the
  fuse expires. The explosion occurs at its **current position**, including
  after a building collapses or rubble moves across the map. Nearby TNT inside
  moving debris can ignite too, but only if its actual voxel is within range.
- Walking punches now use rounded-corner hitboxes for individual falling
  blocks; browser walking collision uses the contacted voxel rather than the
  debris chunk's average position. This removes false corner hits and ghost
  gaps around unusually shaped debris.
- Browser and console UI report **TNT FUSE** or a charge that **SURVIVED**
  a risky fall. The browser also shows an active-fuse warning and explains
  the rules in Options. No new art, framebuffers or save changes.
- [Explosion behavior, performance boundaries and focused regressions](docs/MOBILE_TNT_IMPACTS_2026-11-22.md).

## November 22: Wolfman street encounters across chapter 3

- All 20 Wolfman levels now feature one of **four** new tactical street
  landmarks between the main buildings: a glass tollhouse with a thrower,
  a rubber rebound kiosk with a fast patrol, a TNT-triggered sand hopper,
  or a fortified tax bunker with an upper-floor defender.
- The structures use existing materials, TNT, landlords, rooms and
  destruction physics; there are no extra textures, framebuffers, heap
  pools or per-frame drawing passes. Landlord counts remain bounded.
- The browser gives short tactical tips for each design; DS, 3DS and
  Dreamcast use the identical shared C level geometry and enemy placements.
  Level indices, saves, achievements and the 60-stage progression remain
  unchanged. New host checks guard fixed/float geometry and stability;
  optional browser-vs-core parity now also covers the Wolfman chapter.
- [World layouts, validation and known hardware limits](docs/WOLFMAN_STREETS_2026-11-22.md).

## November 22 combat counterplay: briefcase parries

- While walking, punch an incoming thrown briefcase to smash it before it
  hits you, earning **150 points**. A well-timed belly slam also works.
- **Rent Strike** now introduces a single nearby briefcase thrower with a
  visible warning and existing attack cooldown. His short-range throws let
  players discover this defensive move naturally without long-distance sniping.
- Parrying uses the original close-range attack hitbox; ordinary projectiles
  remain dangerous and missed punches have no defensive effect.
- Browser, DS, 3DS and Dreamcast use their existing impact particles,
  sounds, score displays and combat animation slots.
- [Parry behavior, memory constraints and test gates](docs/BRIEFCASE_PARRY_2026-11-22.md).

## November 22 walking controls: short hops and ledge grace

- Tap JUMP for a short hop, or hold it to keep the original full-height jump.
- A 0.10-second grace period after running off an edge lets the player recover
  with a last-second jump; it is consumed immediately and never allows a
  double jump. Bounce pads and stomps retain their normal physics.
- Native float/fixed and browser tests exercise actual walking functions.
  All three console ports share the same C change, with no new textures,
  framebuffers, heap allocations or per-frame drawing work.
- [Jump-control implementation and verification](docs/WALK_JUMP_FORGIVENESS_2026-11-22.md).

## November 21 gameplay pass: counterpunches and stomp boosts

- Multi-hit landlords keep their recovery window on the final HP. A punch
  plus body overlap or repeated flight substeps now consumes one hit point.
  Hard destruction still defeats them, and ordinary single-HP enemies keep
  their established collision behavior.
- Stun interrupts queued punches, briefcase throws and a boss's second
  throw. Stunned healers pause their healing; recovery starts a fresh attack
  windup instead of releasing an old attack unexpectedly.
- Stomping onto rubber pads now gives the intended stronger bounce.
  Holding STOMP through the landing preserves its upward launch; a ceiling
  or the existing cooldown restores stomp control. Existing effects identify
  the boosted bounce without adding pools or persistent state.
- The DS release gate waits for two ready screens before its three required
  animated captures. It rejects failed captures and frozen/blank running
  output, while tolerating the observed initial black startup frame.

See [the gameplay and release verification notes](docs/GAMEPLAY_RECOVERY_PADS_2026-11-21.md)
for reproduced defects, compatibility checks and test commands.

## November 21 continuation: rubble contact lifetime and portrait walking

- A fragment that shatters during a collision stops contacting immediately
  in the shared console core and browser. Its final valid impulse and
  position correction still apply, and normal cleanup retains its existing
  timing. Shattered fragments also stay out of the next contact hash.
- Portrait walking moves to a closer view, follows the character through
  jumps and falls, and keeps the head and feet clear of the mission strip,
  timer and touch controls. Aiming retains its target overview and a fixed
  drag scale; ordinary landscape framing stays unchanged.
- Focused regressions reproduce the former collision failures, compare live
  debris against the original solver, and exercise the production camera.
  The real Chromium input gate captures the resulting portrait view.
  These changes add no production buffers, pools or persistent state.

See [the contact and camera verification notes](docs/RUBBLE_CAMERA_2026-11-21.md)
for the fixtures, reproduction commands and remaining hardware checks.

## November 21: continuous turns, debris draw work and boot verification

- Rapid left/right changes now reverse the current walking turn smoothly in
  the shared console core and browser. Punch and movement facing respond
  immediately; the artwork no longer jumps across the rear-turn sequence.
- Portrait walking instructions and the time bar sit above the touch
  buttons, where the objective and streak HUD cannot cover them.
- Browser wallpaper and debris culling remain active during screen shake,
  with bounds expanded by the maximum camera displacement. A crowded
  regression scene draws 250 of 1,472 live debris sprites during shake,
  preserving every potentially visible sprite and its paint order.
- 3DS clips each voxel tile once before traversing its column-major
  framebuffer. An independent pixel oracle checks 194,688 material, damage,
  brightness and viewport-edge combinations; both stereo views also match
  the reference renderer exactly. No additional production buffers or
  persistent state are needed.
- Console builds now run on pull requests. DS packaging requires a live
  emulator, valid images of both screens and changing game pixels. Missing,
  blank and frozen captures fail the job; diagnostic screenshots and logs
  are retained. This verifies boot/title liveness.

See [the implementation and test evidence](docs/RENDER_TURN_SMOKE_2026-11-21.md)
for reproduction commands and the limits of the host measurements.

## Browser/Android airborne rubble collision load

- The flying player can be tested against scores of moving rubble cells **eight
  times per simulation frame**. Bounding-box rejections now avoid expensive
  `Math.hypot` calls on obviously distant chunks and individual cells.
  Nearby collisions still use the exact old circle test; impact speed,
  HP changes, energy loss and one-frame timing remain unchanged.
- Regression compiles the *actual production manPlow code* in its reference
  and optimized forms, compares resulting world/character state and counts
  square-root distance calls on a crowded synthetic demolition scene.
  This is a physics-CPU optimization, not a measured whole-game FPS claim.

## Browser/Android camera-zoom rubble rendering

- Browser zoom now drops entirely offscreen debris chunks and individual
  offscreen debris sprites before issuing Canvas transforms/drawImage calls.
  The original raster path remains for every potentially visible rotated
  fragment; screen shake expands its conservative bounds, while normal
  full-world camera mode bypasses the filter.
- Shattered cells are no longer drawn during the frame before debris cleanup.
  A dedicated headless Canvas transform test compares every visible sprite
  and draw order with the original across 1,600 randomly positioned rubble
  cells plus rotating edge fixtures, with 1,215 layout/zoom/shake cases.
- This changes only drawing, not destruction physics, controls, music clock
  or collision. No new images, heap pools or framebuffers.

## November 20: offscreen destruction draw budget

- On 3DS, both stereoscopic eyes skip entire rigid rubble chunks that cannot
  overlap their screen, avoiding up to hundreds of per-voxel transforms per
  body. Dreamcast skips the equivalent offscreen body before expensive
  trigonometry and PVR polygon submission.
- Large conservative bounds preserve partially visible or rotated fragments.
  A/B host framebuffer tests draw visible, edge-crossing and distant chunks;
  identical hashes are required for correctness. No extra image assets,
  framebuffers, heap allocations or physics changes were introduced.
- These are draw-work savings, not a confirmed real-device FPS improvement.

## Further gameplay and frame-cost pass

- **Collapse aftermath:** rare HP- and structure-dependent survivors now
  require actual supporting floor, lose armor, recover from stun and flee
  briefly. Each survivor has a persistent gold indicator in the browser,
  DS, 3DS and Dreamcast scenes. Destructible rubble that is already dead
  never deals invisible damage.
- **Fixed-point collision integrity:** an early conservative ±256-cell
  distance guard prevents enormous debris separations from overflowing
  the 20.12 squared-distance contact test. This deliberately corrects a
  pathological ghost-hit case; the safety guard is enabled with *both*
  reference and optimized builds, so speed parity does not depend on
  preserving incorrect hits.
- **Per-fragment contact optimization:** moving-rubble collisions use a
  cheap axis-aligned gate before the exact circular distance test. The
  browser checks the same geometry. Two focused regressions include
  **200,000 contact positions per C numeric mode** plus **8,281 actual
  browser collision cases**; tests cover contact edges, destroyed rubble,
  stun/kill thresholds and remote overflow ghosts.
- **Measured isolated host cost:** the
  [rubble A/B gate](https://github.com/masong0508-lab/mandex/actions/runs/44863019245)
  verified complete-world state parity on all 60 levels (360 scripted
  frames each). For the rubble rectangle alone, fixed-point host CPU
  changed **429.90 → 429.00 ms** (0.21% faster) and floating-point
  changed **322.70 → 320.20 ms** (0.77% faster) in that run.
  This is *not* console FPS. Tiny gains can vary with host load.
- **3DS stereo rendering:** culls fully offscreen flying voxel tiles
  before per-pixel drawing; the host stereo-framebuffer A/B probe now
  includes real moving rubble at viewport edges and multiple brightness
  values. Standing voxels, visible rubble, and damage tints remain on
  their original drawing paths.
- **Dreamcast:** rotated rubble polygons whose conservative 4px
  envelope misses the 640×480 display are not submitted to the PVR.
  A host software-PVR comparison renders the actual textured,
  rotated tile primitive with edge-crossing and offscreen positions.
  No new textures, large buffers, or gameplay-speed changes are required.

## November 21 continuation — verified AI distance optimization

- The native core now avoids fixed-point square roots for landlords farther
  than the **36-cell interaction envelope**, while using the original
  distance result for every nearby attack, chase, and panic threshold.
  Browser/Android AI already uses squared-distance comparisons and now also
  fixes a stale variable in the bat-flight reaction that could crash play.
- [Simulation/render A/B workflow](https://github.com/masong0508-lab/mandex/actions/runs/44861837277)
  checked **all 60 levels × 360 scripted frames** for exact complete-world
  parity in both floating and fixed physics. Its *combined* optimization
  measurements were **1.65% lower host fixed-point simulation CPU time**
  and **0.61% lower host floating-point simulation CPU time**. These are
  combined fast-path results, not isolated AI savings, and do not
  establish DS/3DS/Dreamcast hardware FPS.
- Wounded survivors now require a grounded escape pocket, briefly flee
  using existing physics, and remain visibly marked in every port.
  Destroyed rubble cannot collide with landlords.

## Rare collapse survivors — all ports

Landlords can now *occasionally* emerge alive from a near-total building
collapse. This is evaluated only on an otherwise lethal fall, burial or
moving-rubble impact, never by doing extra room scans every frame.

- A landlord must belong to a room whose original roof, floor and structural
  posts have lost **at least 60%** of their support, and a nearby empty body
  pocket with **real supporting floor beneath it** must exist. No floating,
  outdoor or intact-building miracles.
- The probability is deliberately small: about **1–3.5% for a one-HP enemy**
  and up to approximately **7% for a three-HP boss**, depending on how much of
  the room survives. More current HP and a few more standing supports
  increase the chance; being utterly crushed with no escape space prevents it.
- A survivor loses one HP if it has more than one, drops armor, and becomes
  briefly stunned and impact-protected. It gets **one attempt per landlord**,
  success or failure, and normal hazards resume after the short recovery.
  Once recovered, even normally stationary enemies attempt a short retreat
  away from the fallen room using the real wall/floor collision rules. Direct
  shots and subsequent hits can still evict them. A small persistent gold
  marker identifies survivors after the *SOMEHOW ALIVE!* / *STILL ALIVE!*
  message and reused dust effects fade.
- The destruction solver remains shared by Nintendo DS, Nintendo 3DS and
  Dreamcast; browser uses corresponding JS rules. Survivor identity uses a
  few small world-state fields, with **no new textures, framebuffers, heap
  allocations or per-frame room-support scans**.
- `test/collapse_survivor_test.c` and
  `test/collapse_survivor_web_test.js` cover surviving room geometry,
  supported rescue pockets, stunned recovery, reduced HP, one-time rolls,
  and continued killability. `test/landlord_ai_web_test.js` executes the
  actual bat AI (fixing a formerly undefined-distance crash) and checks
  post-collapse retreat.

## Bank Shot trick scoring + another measured speed pass

- **New gameplay challenge (all four ports):** rebound off a rubber block,
  then directly evict a landlord with the flying man within **2 seconds**.
  The first qualifying hit awards **+1,500 BANK SHOT** in addition to existing
  combo points. TNT, falling rubble, remote explosions and walking collisions
  cannot earn it. One rubber rebound can award the bonus only once. The browser
  teaches it in *Rubber Room* and shows a score callout; the DS, 3DS and
  Dreamcast display their own feedback, reusing existing text effects.
- **DS rendering:** empty four-cell masonry runs are skipped and damage-color
  thresholds are precalculated per material. The shared DS/3DS/Dreamcast
  ellipse rasterizer reuses symmetrical integer-square-root work. All
  optimizations preserve the sprite assets, pixel dimensions and simulation
  steps; no extra framebuffer or heap allocation was added.
- **Browser performance:** the frequently executed airborne man-to-landlord
  collision uses squared distances rather than a square root. It retains the
  same gameplay radius. These CPU savings are not a whole-game FPS claim.
- **Validated earlier speed pass:** the dedicated
  [simulation/render A-B workflow](https://github.com/masong0508-lab/mandex/actions/runs/44857948640)
  reported **+1.14% fixed simulation, +0.28% floating simulation** on the
  test host, and **3.67–7.66% lower DS host CPU frame time** on four sampled
  levels. The comparisons had matching complete world digests and matching
  frame hashes. These are NOT original console FPS figures.
- **Regression gates:** `test/bank_shot_test.c` exercises armored targets,
  expiring bonuses, repeat awards and real rubber bounce in float and fixed
  modes. `test/run_tests.sh` and the focused feature workflow run it along
  with the existing gameplay/cutscene/graphics tests. Build and hardware
  validation for subsequent gameplay changes are separate from the earlier
  measured speed pass.

## November 20 continuation: cross-port gameplay + speed

This pass is integrated on **main** (no parallel feature branches):

- **Smarter, event-driven landlord reactions:** structural cracks, heavy
  rubble and explosions can make nearby enemies panic and attempt to escape.
  The shared C core and JavaScript gameplay both react only when a hazard
  occurs; the C path has a compile-time reference switch.
- **Safe progress on additional hardware:** 3DS stores two CRC-checked
  alternating files at `sdmc:/3ds/mandex/`; Dreamcast uses two VMU A1
  sectors. Both preserve existing star, outfit, achievement and score
  formats. A simulated interrupted-VMU-write regression test covers
  recovery after a partial replacement. Cartridge/VMU/SD hardware
  verification is still required.
- **3DS renderer:** integer circle rasterization replaces repeated
  per-column square roots, including both stereoscopic eyes. Host
  framebuffer hashes are compared to the exact old primitive.
- **Pixel-identical particle-pool acceleration:** DS, 3DS and Dreamcast
  remember the lowest free particle slot, reducing repeated searches
  during large demolition effects. Cracking and settling buildings also
  receive small, bounded dust bursts.
- **Browser Eco FX:** **F4** switches between full decorative particles
  and a tighter 360-particle visual budget; F3 displays FPS, simulation
  rate and the chosen effects setting. The switch affects effects only,
  not AI or destruction simulation.
- **Sound and memory:** a formerly silent heavy-rubble event is fixed
  across console ports; 3DS and Dreamcast audio startup avoids
  duplicate PCM storage.
- **CI throughput:** superseded long-running builds and performance
  audits are canceled so current `main` receives the resources. Focused
  smoke tests cover crashed saves and four DS levels, while the longer
  pixel/physics suites cover wider regressions.

**Measurement caution:** host CPU timings and parity checks do not prove
30 FPS on hardware. Test with the on-device frame meters and confirm
sound, SD/VMU saving and controller behavior on the target systems.

## What is in it

- **Destruction physics**: voxel buildings sit on springs (they sway, crack, snap and topple); wood, brick, stone, glass,
  TNT, steel, rubber and sand all behave differently.  Rubber boings the man back.
- **The man**: 54 pixel-art poses.  Idle gags (belly slap, butt wiggle, belly scratch, burp, fart, nose pick, yawn, and
  a cape taunt where he steps round on his feet, whips off his cape and flags a real cloth towel while he wags his butt), gross-out effects (stink clouds, flies,
  boogers, sweat), a sleep with snot bubble after 20 s, a victory butt-wiggle dance and a sad slump on defeat.
- **The towel** is a small cloth simulation (`core/cloth.c`, recipe in `docs/CLOTH.md`): it flutters, folds and turns edge-on
  with his body, the same in the browser, on the DS and on the Dreamcast.
- **Progress**: 1-3 stars per level, 25 achievements, outfits.  The browser uses local storage; the DS has cartridge-save code (hardware unverified), the 3DS has dual-slot SD saves and Dreamcast has experimental dual-slot VMU saves.  The DS has an
  achievements list with progress bars and an outfits screen (swatches, padlocks, how to unlock).  Level locks (first 3 open, then in
  order) are built but switched off (`-DMX_LEVEL_LOCKS`) until saving exists; on the DS title L+R+SELECT is the unlock-all cheat.
- **Options** (browser): a simple OPTIONS screen from the main menu.  *Collapsible buildings* keeps fallen rubble physical (it keeps slumping and
  toppling) until the level ends; off, rubble settles and locks solid.  Either way, damaged walls crumble after each run.
- **Body jiggle**: his belly and rear are damped springs, kicked while he flies, hits something or drops, plus an
  impact squash.  It is cosmetic and never touches the physics.
- **Eviction combos**: chain landlord defeats within 2.5 real-time seconds for a capped +1,000/+2,000/+3,000/+4,000 score bonus and increasingly outrageous adult-comedy stingers. The browser and three consoles share the same score rules; it never affects saved-file structure or adds an allocation.
- **Comparable runtime diagnostic overlays across all four ports**: DS **L**: ARM7 VBlank-observed render FPS, simulation steps per second and top/bottom/DMA timing; 3DS **L+R**: observed FPS/SPS from libctru time; Dreamcast **both analog triggers**: observed FPS/SPS from KOS time; browser **F3**: requestAnimationFrame FPS, actual gameplay update calls/s, and percentage of real time advanced by the clamped game timestep. The overlays operate only while enabled/held and do not claim that host microbenchmarks equal hardware FPS.
- **DS real-time simulation recovery**: on the bare-metal ROM, the ARM7 VBlank counter reveals when drawing consumed two or three video periods. Rather than silently slowing the game to 30 simulation steps/s, the ARM9 can now execute 2-3 **actual 1/60-second physics steps** in a frame if its measured previous physics cost is low enough. Each step's collision/explosion/meta events are processed immediately (never overwritten by a later step), and stalls of more than four VBlanks or expensive physics updates do not trigger a catch-up storm. The L debug meter reports observed simulation SPS and rendered FPS independently. Host regression validates the bounded decision policy.
- **Wobble candidate-propagation experiment (disabled)**: the complete 60-level game world was byte-identical in fixed+float runs, but benchmark outcomes were mixed (roughly -3% to +2% vs the original scan). Default `MX_WOB_HOT_PROPAGATE=0` keeps the measured-stable algorithm. The optional flag remains for further profiling and reuses existing scratch arrays without allocating memory.
- **Wobble lean coefficient reuse**: the spring solver’s vertical lean coefficient depends only on fixed row height and constant stiffness, not on time, level or movement. It now initializes the existing `wob_lean[MX_ROWS]` array once and reuses the exact same values instead of recalculating 59 fixed/float multiplications on every active frame. Gameplay CI compares the old and new implementations over all 60 levels and 360 frames/level, including byte-for-byte world-state digests in both numeric modes; disabling flag `MX_WOB_PRECOMPUTE_LEAN=0` restores prior behavior.
- **Wobble subphase profiling**: the host DS audit separates scanning, spring substeps and joint checks. Experimental per-tick damping caching matched gameplay checksums but produced mixed/slower host results (especially float), so it defaults off (`MX_WOB_CACHE_DAMP=0`).
- **Repeatable wobble CPU comparisons**: CI now runs four pairs of old-versus-new spring solver tests per numeric mode, alternating the execution order to expose shared-runner timing noise. The median over 60 levels × 360 frames is reported alongside every raw timing and verified outcome checksum; host microbenchmarks remain separate from DeSmuME and real hardware readings.
- **Physics wobble four-neighbor A/B**: `MX_WOB_UNROLL_NB` (default 1) explicitly calculates four alive-neighbor spring forces in the same order as the former inner loop, avoiding per-voxel loop control without changing the maths. The gameplay profiler compiles old and new versions for both fixed and floating point, verifies their 60-level state outcomes match at both 120 and 360 frames/level, and records host timing gains or regressions.
- **DS simulation inner-loop profiling**: the DS audit compiles a host-only build of the real `mx_update()` with seven separate timing spans—player/explosions, structural support, chunk physics, wobble, sand, enemy AI, and poses/outcomes. Results are per-stage host CPU microseconds, never claimed as ARM9 FPS. Production ROMs compile these probes out entirely.
- **DS landlord visibility culling experiment**: screen-bounds culling rendered pixel-identical artwork, but was slightly slower or neutral in most host scenarios, so it defaults **off** (`MX_DS_CULL_TARGETS=0`). Retains an optional A/B flag for hardware profiling; simulation and AI remain untouched in both paths.
- **Wallpaper batching trial**: contiguous wallpaper runs were pixel-identical, but 1–8% slower in eight host scenarios; `MX_DS_WALL_RUNS` therefore defaults to **off**. Do not mistake this tested experiment for an optimization.
- **Tiny opaque tile performance path**: frequent 2×2 and 4×4 pixel tiles on both DS screens now bypass the generic inner loop. A separate audit compares 51,200 random damage/wall draw calls between old and new builds and checks pixel hashes and buffer guards; `-DMX_DS_FAST_TILES=0` disables it for A/B measurement. The appearance and memory budget are unchanged.
- **DS emulator FPS comparison**: the [test-only DeSmuME probe workflow](.github/workflows/ds-emulator-fps.yml) now builds otherwise identical `reference` (`MX_WOB_UNROLL_NB=0`) and `optimized` (`=1`) ROMs for levels 1, 40, and 60; both run the default 30 Hz lower-screen policy and capture the ARM7-clock FPS/SPS overlay after identical scripted shots. These are emulator observations, never proof of actual physical hardware speed.
- **Experimental 15 Hz bottom-screen overload mode (disabled by default)**: controlled DeSmuME snapshots were mixed—Suburban Eviction 53→56 rendered FPS, Landlord HQ 27→25 (regressed), Alpha Landlord 28→38, with different physics states between samples. Keep reliable 30 Hz idle lower-screen redraw as the default; developers may opt into `-DMX_DS_OVERLOAD_BOTTOM15=1` for further A/B experiments. Both versions preserve full-rate lower-screen refresh while touch or D-pad aiming is active. The [emulator FPS workflow](.github/workflows/ds-emulator-fps.yml) explicitly builds both variants. Emulator frame rates do not demonstrate hardware performance.
- **DS second-screen rate reduction with A/B timing**: both DS software-rendered screens previously refreshed every game frame. The top stays full-rate, but the lower overview/aim display now refreshes at 30 Hz when untouched; stylus dragging and D-pad aiming immediately restore full-rate bottom drawing. Skipped lower-screen frames also skip their VRAM DMA transfer. CI compiles the old 60 Hz bottom path and the new 30 Hz path in the same run, publishing paired *host CPU cost* measurements by level. This does not promise 60 rendered DS FPS on physical hardware.
- **Measure real DS FPS rather than assume 60**: on a bare-metal ROM, press **L** to see actual rendered FPS and simulation steps/s (ARM7 VBlank clock), missed VBlanks and phase timing (ARM9 timer). The new [DS bottleneck audit](.github/workflows/ds-fps-audit.yml) profiles real game-loop CPU cost in eight representative levels split by input, physics, event processing, top draw, bottom draw and VBlank/DMA; host microseconds are **not** hardware FPS. Adaptive quality no longer copies the bottom bitmap into VRAM when its redraw is skipped.
- **3DS gameplay night/parity + deterministic level profiling**: Chapter 3 now uses a proper moonlit blue-purple sky, nighttime clouds, city lights, and darker layered hills/trees instead of reusing the daytime palette. Forty-one snowy ridgeline samples are computed just once for both stereo eyes instead of recalculating trigonometry every frame. A dedicated [gameplay profiling workflow](.github/workflows/gameplay-perf.yml) measures every level for 120 deterministic physics frames in fixed and float modes; these are host measurements, not console FPS.
- **Measured cutscene performance**: the shared 8-bit renderer fast-fills full-width bands and entire frames as single memory operations, with 480 reference-rectangle checks added to the pixel-equivalence suite (1,920 shapes total). Every fast cutscene CI run reports measured host-only mean/p50/p95/max rendering times by story mode plus an artwork checksum in an attached text artifact. These results are not hardware FPS measurements.
- **Cinematic acting and sound parity**: DS/3DS/Dreamcast now share rooted gestures, one-eyed winks, recoil and nod animation, lightweight parallax city lights, detailed indoor garage artwork and corrected first-frame sound cues, with an audio regression assertion. The web build gets equivalent lamplit skyline art and single-eye winks. Browser romantic lighting is bounded to its actual glow area.
- **Visual cutscene contact sheets**: the [Cutscene gates](.github/workflows/cutscene-gates.yml) Actions workflow runs fast browser and console checks, renders a representative three-frame storyboard from six major story beats, converts the sheets to PNG with only Python's standard library, and uploads the PNGs as a `mandex-cutscene-storyboards` artifact for visual review. These previews are not new in-game textures and consume no runtime memory.
- **Cartoon rear-view slapstick**: Enlarged rear-view comedy panels, elastic fabric/fur wobble, tail and costume acting, harmless rubber suction-cup misfires, laugh captions, and timed boing cues in origin, wolfman, and chapter-complete cutscenes across the browser and DS/3DS/Dreamcast. No sexual penetration, additional console assets, framebuffers, or heap allocations.
- **Adult-comedy romance cutscenes**: Gerald and Brenda share exaggerated winks, glamorous fully clothed designs, over-the-top flirtation, a briefly silhouetted kiss, and a moonlit fade-to-black. Browser effects are rendered directly on the existing canvas; console cutscenes use the shared low-memory 8-bit renderer. The content is suggestive, not graphic sexual depiction. The intended adult tone is not an official age rating.
- **Illustrated cutscene artwork pass**: 15 compact hand-designed pixel-art emblems, shingled homes and detailed props, layered starry skylines and moon craters, story-specific rain, paper scraps, sparks, confetti and slow atmospheric motion. The DS/3DS/Dreamcast share an 8-bit storyboard renderer; the browser displays matching emblems, sliding illustrated scene cards, beat-specific ink swishes and impact captions. No extra handheld framebuffers, atlases or heap allocations.
- **Cinematic cutscene pass**: eased camera pushes, comic impact accents and dialogue progress on the browser; lightweight atmosphere, shot-decay camera shake, and narration progress cues in the DS/3DS shared intro.
- **Handheld visual-parity pass**: DS and 3DS dress destructible room backdrops with multi-pane windows, curtains, furniture, surviving-roof highlights and street signage. The 3DS gains a title poster and demolition meter. Its 3px and 4px tile atlases stay cached separately, so changing screens no longer rebuilds materials each frame (about 35 KB extra static RAM, no heap).
- **Handheld performance pass**: bare-metal DS uses DMA3 instead of thousands of CPU writes when copying both 8-bit framebuffers to VRAM. The audio sequencer catches up to ARM7's independent VBlank count if the ARM9 game frame is delayed, keeping tempo close to real time. Under rendering pressure the DS reduces decorative bottom-screen updates while preserving full-rate stylus dragging. 3DS culls offscreen world voxels/wallpaper and uses a one-time 6 KB hill-height lookup instead of per-frame trigonometry; stereo camera smoothing updates just once per frame.

## Build and test

```sh
sh test/run_tests.sh            # host tests: needs only gcc (a few minutes: includes a 560-run robustness sweep)

cd ds && make                   # -> mandex.nds   (needs devkitPro: devkitARM + libnds)
cd dreamcast && make            # -> mandex.elf   (needs KallistiOS: source its environ.sh first)

pip install numpy pillow playwright && python -m playwright install chromium
python tools/gen_manspr.py      # re-render art/manspr.h from web/index.html's own drawing code
```

### Dreamcast controls

Pull back with the stick and press **A** or **B** to launch. Press again in flight to use the active power or belly flop.

- **Stick** or **D-pad** browses jobs horizontally and districts vertically. Hold to repeat. Center the stick after opening a menu or pressing a button. In Pause and Settings, the stick moves vertically. Use the D-pad for shortcuts and changing settings.
- **Hold R** to lock your current pull. Relax the stick and tap the D-pad to adjust by 1/64 of full pull per axis. Hold a direction to repeat. Press **A** or **B** while holding R to launch, or let go of R to return to the stick.
- **Start → Aim Response → A** cycles **Linear**, **Fine** and **Quick** for this session. At halfway through the usable stick range, they give 50%, 37.5% and 62.5% pull. All three reach full power. Start resumes play.
- **X** cycles powers. With R released, **Down** equips the air valve once unlocked and **Up** seats the character.

### Other controls

In any port, trigger **Beans** on the way up from a nearly vertical launch to boost diagonally in the direction Mandex faces. Small sideways drift won't steer the boost away from the ledge. On a wider arc, Beans follows your flight path.

On DS and 3DS, drag and release the stylus to fling and tap in flight to belly-flop. Chapter 2 walk levels (Walk-Up Wreckage, Collection Day, Batter Up): once he lands on his feet, DS/3DS d-pad
walks, A / up jumps, B / Y punches, X / down belly-slams, L gives up (3DS also has touch buttons); Dreamcast d-pad or stick walks, A jumps, B punches, X slams,
L trigger gives up.  Landlords fighting back can be switched off: DS options screen, 3DS Y on the title, Dreamcast Y on the title (X on the pause screen).
Full list in [PORTING.md](PORTING.md).

## Workflows (`.github/workflows`)

| Workflow | When | What |
| --- | --- | --- |
| `tests.yml` | push, PR | runs `test/run_tests.sh` |
| `build-ds.yml` | push / PR touching `ds`, `core`, `art` | builds `mandex.nds` in the `devkitpro/devkitarm` image, uploads it |
| `build-dreamcast.yml` | push touching `dreamcast`, `core`, `art`, or manual | **experimental**: builds `mandex.elf` in a community KallistiOS image, allowed to fail |
| `sprites.yml` | manual | re-renders the sprites from the browser version and uploads `art/manspr.h` |
| `pages.yml` | manual | publishes `web/` to GitHub Pages |
| `release.yml` | tag `v*` | tests, builds the DS ROM, attaches the ROM and `mandex.html` to a release |

GitHub Actions has produced DS, 3DS homebrew, and experimental Dreamcast
images. The combined ROM workflow packages the standalone browser HTML
alongside the three console platforms. Build success is not the same as
on-device verification.

## Honest status

Console builds run in GitHub Actions; host rendering, save corruption,
fixed/float physics and DeSmuME FPS smoke tests provide additional checks.
The DS and 3DS synthesize audio, and Dreamcast routes music/effects to
AICA. Actual device-level performance, save reliability and audio quality
remain unverified. A build or host test succeeding does not establish
console hardware FPS.

DS character sprite clipping A/B instrumentation (`MX_DS_FAST_MAN`).
