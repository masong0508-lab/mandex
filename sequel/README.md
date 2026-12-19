# Gastronomical Horrors: A Mandex Misadventure

At the starting market sign, press **Use** to enter the walkable city hub. Walk forward to **Dispatch** and interact to start or continue the destruction campaign, revisit the original story, choose a practice job, or visit the original district streets. There is no separate top-level 3D shortcut. The city itself is the place to explore, meet residents and choose work.

In the hub, use **T** or the touch **Use** control in the browser, or **Y** on consoles, to interact with the dispatch sign or a nearby resident you are facing. Residents offer short contextual lines and react to danger. The existing furnished interiors, stairs, layered walls and physical debris remain available. Damage in the hub does not complete campaign missions. The browser preserves the actual hub, including damaged objects and earned score, while you visit jobs or the original story. Returning resumes that hub; **Rebuild** or reloading the page creates a fresh one. Native consoles retain the current city through side-view Original Story, property-campaign and District Streets trips, including damage and the player's position. A separate native 3D job replaces that visit; **Restart Scene** clears it. Hub destruction is not saved across shutdown.

The midnight market's original story is still accessible. Walk right from its starting sign or choose **Original Story** at dispatch. Visit whichever stalls catch your eye. When you're ready to investigate the smell coming from the rooftops, try your fist on the shutter.

The **After Hours bathhouse** has its own entrance on the market street. Look up when you arrive. The balcony you can see from below is reachable. The old dumbwaiter still has its frame, even though someone has filled it with bricks.

At the towel hook, Use lets Mandex undress or cover up. The optional After Hours scenes feature two adult men, Mandex and the silver-haired bather. Press Use when the bather invites you to kiss, or walk past him. Moving away ends the kiss immediately.

## The connected destruction campaign

Dispatch continues the next unfinished encounter. Each numbered property contains its full five- or six-section route, including its supports, guards and permits. Completing the final section and leaving through the right gate advances one property. Earlier sections do not award another level. The next property follows automatically until the next required 3D briefing.

| Required 3D mission | Property block after the mission |
| --- | --- |
| 01 — Midnight Salvage | 1–250 |
| 02 — Dawn Express | 251–500 |
| 03 — Foundry Chimes | 501–750 |
| 04 — Domino Docks | 751–1,000 |
| 05 — Glass Arcade | Final property 1,001 |
| 06 — Rush Hour | Campaign ending, then return to the hub |

A required 3D job uses the same physical objectives as its practice version. The objective completion is credited immediately, before **Continue** or leaving the scene. Continue enters the next property block. Leaving an unfinished job awards nothing; dispatch resumes that encounter. Retry restarts the unfinished encounter and preserves earlier clears. The campaign ends only after all 1,001 properties and all six required jobs.

The new campaign checkpoint is independent of the original story, district permits and arcade records. Existing records remain available but do not award new-campaign clears. Browser storage, DS cartridge storage, 3DS SD storage and Dreamcast VMU storage have separate campaign records. The briefing reports whether the checkpoint is saved, session-only or could not be saved. If saving fails, hub dispatch offers **Retry Save**. It reads the existing records again before writing, retains a higher valid checkpoint, and can save the final completion after the device recovers. Unreadable storage is never treated as an empty save. Native profiles also save the original story checkpoints, all five contact ledgers, optional records, practice marks and Options independently of the required campaign. Damaged or incomplete checkpoint records are rejected, and a failed save leaves the current game playable.

## Browser story and contact records

The browser saves the original story's completed sectors, discoveries and opened barriers; all five 5,000-contact ledgers; watched scenes and briefings; night-watch medals and best times; crises, sparring and heat records; optional district permits and checkpoint cargo; arcade progress; and the six 3D practice marks. These records survive a page reload and the public **Restart** control. Restart returns to the market entrance while retaining earned records; unfinished encounters can be replayed. Current positions and live physics are not a shutdown save.

The browser uses the same validated 3,273-byte profile codec as the native builds. Two separate localStorage keys, `mandex.gh.profile.a.v1` and `mandex.gh.profile.b.v1`, contain versioned 3,289-byte records encoded as base64. GHPB wrapper version 2 uses its previously reserved byte for the six practice marks; version 1 records still load and migrate on the next changed save. The key names and record length stay unchanged. The wrapper checksum covers its version, marks, generation and payload. A corrupt newest slot falls back to the older valid one, and valid records merge earned marks. The original `mandex.gh.campaign.v1`, `mandex.gh.wreck.v1` and `mandex.gh.districts.v1` keys remain separate; old optional checkpoints still import normally. A matching profile restores the cargo omitted by an old permit-only district key, including after failed reads and **Retry Save**. A higher permit checkpoint takes priority, and recovery preserves a genuinely changed session checkpoint over an equal-progress record. Existing browser 3D Options keep their own storage.

The pause guide and dispatch show a failed save if either the campaign or profile cannot be written. **Dispatch → Retry Save** rereads the records before replacing a slot, merges recovered earned progress and preserves locally changed preferences. Failed reads block overwriting unknown data; quota, denied storage and failed readback stop automatic retries while the current game remains playable. Observed writes from another tab also require a merge through Retry. localStorage does not provide an atomic multi-tab transaction, so simultaneous writers are not claimed to be serialized. An unchanged 145-byte browser key (the shared 144-byte profile key plus practice marks) avoids copying or hashing all contact ledgers on idle frames.

## Native progress and Options

The native profile retains completed story sectors, discoveries and opened story barriers; the wharf bell; completion, mastery, wreck, sky and pace ledgers for all 5,000 contacts; watched briefings and chapter scenes; night-watch clears, gold and best times; clean crisis clears, sparring records and best heat; optional district permits, checkpoint cargo and arcade progress. It also retains the six 3D practice marks, all ten 3D Options, the side-view crowd preferences and sound mute. Dreamcast also retains its display size. Completed records survive **Restart Scene**; an unfinished encounter can be replayed. Actor positions, active physics and native hub wreckage are not part of this profile.

| Native build | Profile storage | Existing campaign storage |
| --- | --- | --- |
| DS / DSi compatibility ROM | Two 3,584-byte records at backup offsets 64 and 4,096; two-byte EEPROM addressing and at least 8 KiB are required | Existing two 32-byte records at offsets 0 and 32, unchanged |
| 3DS | `sdmc:/3ds/gastronomical-horrors/profile-a.sav` and `profile-b.sav` | Existing `campaign-a.sav` and `campaign-b.sav`, unchanged |
| Dreamcast | `GHPROF_A` and `GHPROF_B`, seven VMU blocks each, on controller port A's first VMU | Existing one-block `GHCAMP_A` and `GHCAMP_B`, unchanged |

Both profile slots include their format version, generation and checksums. A corrupt or interrupted newest record falls back to the older valid slot. Failed or unread storage stops automatic retries; **Dispatch → Retry Save** reads both journals again before attempting replacement, merges earned records and preserves Options changed while storage was unavailable. Campaign and profile failures are tracked independently, and either failure exposes Retry Save. Best times keep the faster valid result. New saves never award required campaign credit from optional records.

DS writes and compares one 32-byte profile page per input poll. **Saving — keep power on** remains visible until all queued changes are committed. Address-width and capacity probes use padding outside the existing campaign records and restore their temporary markers. Fixed 512-byte, 1 KiB, 2 KiB and 4 KiB backing devices report **Profile needs 8 KiB save** while the old campaign remains usable. DeSmuME's automatic backing grows to 32 KiB during probing; an older 512-byte battery keeps all original bytes and its earned checkpoint while the emulator expands the file. No forced save-chip selection is required in the tested DeSmuME route. This emulator behavior does not replace testing a physical loader's backup support.

The profile codec is 3,273 bytes. The native journal reserves one 3,584-byte working buffer and a 156-byte change key rather than another world snapshot. The key covers all persistent scalar values and the counts of the monotonic contact ledgers, so idle frames do not copy or hash the contact bitsets. The new `Yard.profileSave` status is appended after existing fields; preceding observer offsets are retained. Native side-view trips now retain hub destruction in the existing world allocation. Retaining it through a separate 3D job still requires a bounded snapshot design; see [native hub continuity](../docs/native-hub-side-view-continuity.md).

## Wreck Run 3D practice

Choose **Practice Jobs** at the hub's dispatch sign to pick one of six jobs. Each ticket shows the target. The six marks track practice clears; browser and native profiles preserve them across shutdown when storage is available. You can pause, resume, rebuild the street or return to the hub. Rebuilding keeps the marks and restores every power. Practice clears do not advance the ordered campaign.

**Dreamcast** — Press **Start** in the side-view game and choose **Hub**, or use the market sign. At dispatch, press **Y** and choose **Practice Jobs**. Use **Up / Down** to preview each job and **A** to start. **Y** or **Start** reopens a job's board. Press **Left / Right** to switch between Jobs, Options and Controls. On Jobs, press **A** to resume or switch, **X** to rebuild or **B** to return to the hub. After a practice clear, use the **left trigger** on Jobs to play the next one. Required campaign jobs keep their assigned mission. All six jobs run locally at 640×480 using PowerVR. Use **L** on the side-view pause screen to toggle game audio.

**DS / DSi and 3DS** — Press **Start** in the side-view game and choose **Hub**, or use the market sign. At dispatch, press **Y** and choose **Practice Jobs** to select any of the six jobs. No unlock or hidden button combination is required. DS uses the D-pad to walk and a touch drag to look; hold **Select** with the D-pad for button-only looking. On 3DS, use the Circle Pad to walk and the D-pad or touch drag to look. **A** jumps, **B** punches, **X** charges/releases the sling, **R** changes power and **L** slows time. **Y** or **Start** opens a job's board. The board also provides Options, Controls, rebuild and return to the hub. DSi uses the same `.nds` compatibility build. The 3DS edition uses the `.3dsx` build.

![Dreamcast job selection and illustrated briefing](docs/dc-board.png)

**Browser** — Use the market sign to enter the hub, approach dispatch and press **T** or touch **Use**. Choose **Practice Jobs**, then a card to play it. You can also browse the practice board with the arrow keys and press **Enter** to start. During a job, press **J** or tap **Menu** to pause. After a practice clear, **Next job** goes straight to the next street. The offline HTML needs WebGL 2 for the hub and six first-person jobs. If that renderer cannot start, the required campaign mission remains pending. The original side-view story and arcade can still run without WebGL 2.

![Six job tickets in the browser](docs/web-board.png)

**Options** — Switch **Corner model** off to keep first-person hands during a launch. Turn off **Impact camera** to stay behind the sight when a tower falls. **Control hints** toggles the button strip. **Bump mapping** adds surface lighting to masonry, steel, wood and tiles. It starts on. Turn it off for a flatter look or to reduce rendering work. Native consoles also expose pedestrian and guard density, crowd detail, ragdoll quality, population multiplier and ragdoll capacity. Scroll down through the ten options. The browser also has a **Frame rate** readout. Native profiles remember all ten choices when cartridge, SD or VMU storage is available. The Options footer shows whether the latest changes are saved, still saving or need a retry. The browser remembers its choices when local storage is available.

[See the first-person hands](docs/web-hands.png)

To compare lighting, stand beside a shop in Midnight Salvage and open **Menu → Options → Bump mapping**. Look along the brick wall, turn toward the stairs and look down at the tiled landing. In Glass Arcade, look toward the sun reflected in the road.

The browser uses height-derived tangent-space normals for brick joints, concrete formwork, folded steel, ceramic tiles and water ripples. The same ripples steer reflected light and distort the street reflection. High and Balanced add close-up parallax. Economy keeps nearby surface lighting and skips parallax and the extra reflection pass.

Material patterns stay attached to walls, floors and rubble as they break loose, fall and turn. Tiled slabs retain their finish after release. Reflected highlights use the viewpoint below the road, while the nearby fill light stays above it.

Dreamcast uses a 128 KiB PowerVR bump texture with ten material profiles and a limit of 32 faces per frame. Each face uses its orientation relative to sunlight, street lamps and impacts; horizontal slabs and moved furniture retain their relief. DS uses its native 3D graphics engine at 256×192, with depth testing, filtered material textures and 32 height-normal lighting responses per material. A face selects its response from the light direction in its own surface coordinates, so relief follows moved and rotated pieces. The 3DS software renderer computes height-normal lighting at 256×192 before fitting its top screen. Native detail and draw budgets are bounded. The browser's additional parallax and reflection pass remain browser effects. The side-view arcade mode in all four editions retains its prelit RGB555 tiles.

### Walk upstairs

In Midnight Salvage, walk a few steps forward from the starting point and turn toward the shop on either side. Walk through its doorway and along the clear stairwell. The browser also marks the entrance with an illuminated **STAIRS** sign. At the back landing, turn around and walk beside the railing to reach the next flight. To descend, face the front of the building from the rear landing and follow the steps down. The floor indicator updates as you move. Stairs, landings and surviving floors are traversable in all four editions.

A close punch can knock out a pane, shelf, desk or stair section without bringing down the entire room. A gap in a staircase can drop you onto the floor below. Watch for residents heading for the exit and vehicles braking or backing away from fallen debris. On lower-end phones, keep Performance profile on Auto or select Economy in the job menu. Both modes use the same stairs, structural damage and pedestrian logic.

### Furnished rooms and finite destruction — all editions

The starting district now includes shops, offices, apartments, a hotel and a workshop within its existing street layout. Enter the apartments on the west side just beyond the railway, or the hotel farther along the east side. The west outer street has the workshop. The existing **STAIRS** entrances and return paths remain open.

Rooms contain physical furniture assemblies: stocked shelves and checkouts; desks, monitors, chairs and files; beds, sofas, kitchen units and washroom fittings; workbenches, tools and cargo pallets. Roof plant and chimneys are physical pieces too. The sight names a furnishing and tells you when its remaining piece is loose. A room whose furnishing inventory has been consumed shows **Cleared**.

Aim at a component and punch it to loosen it. A second direct punch finishes breaking a small component, including one that has settled on the floor. The winch kit can lift and throw the component you aim at, including a loose piece in the street. The starting body kit can also grab detached architectural debris within four metres: aim at the fragment, hold **X** on a console or **Q / right mouse** in the browser, then release to throw. On a phone, hold the existing sling control when the sight says **Grab fragment**. Aiming elsewhere keeps the usual body launch. Removing a leg, shelf or supporting floor releases dependent pieces. Thrown debris can also break furnishings. Each room has a fixed component inventory: impacts do not create additional rigid objects, and spent parts do not return when you leave a settlement and come back during the same job. **Rebuild**, a new job or reloading resets that job's scene. The browser's hub is retained separately during travel. Native hub damage survives side-view trips until Restart or a different 3D job replaces the visit. Destruction is not saved across sessions.

### Layered walls, rafters and physical wreckage

Wall infill now has two painted exterior sheets, two inner lining sheets, three studs and a top plate. A local hit can peel away the thin skin while the framing, lining and furnished room remain. House and shop roofs have pitched skins over rafters, a ridge and a tie. Strip the roof covering to expose the surviving timber. Sheet fragments have diagonal cut edges and remain selectable physical objects after they land.

With the winch kit, aim at an attached skin, lining, stud or pitched roof part and hold **X** on a console or **Q / right mouse** in the browser. The pull follows that component even if you turn your view or another impact breaks it loose. Release to throw it. Removing a supporting stud can also release the skins attached to it; the containing room and its other supports remain intact. The Express and Foundry recall actions retain priority when their marked object needs recovery.

Nailed skin, screwed lining and stronger frame connections have different break strengths. Removing a bearing can release its dependent pieces. These attachments add local damage to the existing connected column-and-beam collapse model; they use finite authored components rather than voxel material or unlimited spawned rubble.

Try the shops beside the starting street in **Midnight Salvage**. Punch an exterior wall at close range, inspect the framing behind it, then aim at a fallen sheet and grab it with the starting kit. **Glass Arcade** remains the larger tower-collapse test.

Settled debris sleeps individually and wakes from nearby impacts, pickup or loss of its actual support. Held and hooked fragments retain drawing and pool priority under pressure. Native furniture releases enter a bounded queue (12 background admissions per tick on DS, 64 on the other consoles), while direct interaction takes priority. Pending and demoted pieces retain their poses and velocities. The browser rotates deferred work through the existing 768 active slots and interpolates previous and current debris poses between simulation steps. Admission pressure alone never moves a fresh airborne piece to a floor. Offscreen work is reduced; the different ports retain their existing fragment and drawing limits.

The purple side viaduct supports, their spans and the parked trams now respond to impacts. Break a column and the span and car it supported can fall. Moving trains also lose support over a broken side span. The central bridge and marked-car objectives retain their existing rules, and Glass Arcade keeps its open plaza.

People now brace and flee from nearby damage. Guards investigate destructive noise, pursue a visible provoking player and briefly search the last place they saw them. Walls block sight, and an approaching projectile or collapsing building takes priority over pursuit. People recover their ordinary movement after the danger passes.

The DS starts with the Low street setting: four civilians and two guards in the home district. Every active person retains the same movement and reaction frequency. The Normal and High population settings, population multipliers and 48-person detailed limit remain available. Dreamcast and 3DS start with eight civilians and two guards.

The native editions reproduce the authored room layouts with stable component identities. They share one C simulation for furniture, stairs, railways, crowds and the six job rules. Furniture can rest on another building's surviving floor or sloped roof skin and wake if that specific support breaks. Structural fragments also use the surviving surfaces. DS keeps up to 48 furniture motions and 32 structural fragments active, prioritizing motion near the player. Farther pieces may receive less detailed motion during a large collapse; their finite identities, remaining parts and damage persist. Dreamcast and 3DS retain a combined limit of 768 moving furniture components and structural fragments, including at most 384 structural fragments. DS keeps at most 48 people in the detailed simulation; Dreamcast and 3DS keep up to 192, selected from a compact roster of up to 4,608 identities. These limits bound memory and work; they are not measured frame-rate claims.

Native town damage uses a 256 KiB journal with room for at most 64 changed settlements. Visiting an untouched settlement does not consume a damage record. If that journal fills, the game preserves the damage already made and stops crossing into another settlement, with a message to rebuild the job before exploring farther. It does not silently restore damaged buildings to free space. All editions reset a job on rebuild or when starting a new job. The browser retains its separate hub during those visits; native destruction is not saved across power-off.

The browser retains its 768-active-member simulation and fixed 12,000-instance box buffers, with four additional bounded prism batches for the cut sheets in each main/reflection pass. Both browser and native renderers prioritize nearby visible detail during large collapses. Native renderer resolutions, lighting effects and detailed crowd budgets differ by platform while the furnishing identities and destruction rules are shared.

**DS performance:** Normal streets use a nominal quarter-refresh presentation tier, with the simulation running more frequently than drawing. Large collapses still produce visible pauses during the initial release of many building parts and subsequent dense rubble contacts. The default street and room checks do not establish worst-case demolition speed. This port has not reached 60 displayed frames per second.

### Connected supports and progressive collapse

Buildings now carry weight through four column junctions in each room bay,
joined by the actual beams and floor strips. Destroying a support redirects
its load through surviving connections. Overloaded members weaken and break;
a disconnected section falls independently while a supported neighboring wing
can remain standing. Broken beams and floor strips can cut those alternative
paths. Falling sections can crush lower slabs and overload the frame beneath.

The former whole-row damage threshold and preset row delays have been removed.
Gravity moves the released sections, and their impact speed drives subsequent
damage. All editions use equivalent integer load-transfer rules. This is a
bounded gameplay frame model using the game's physical architectural members;
it does not claim a full engineering simulation or fine voxel resolution.
The browser continues using WebGL 2, and each console retains its native
rendering path. Press **R** in the browser or choose **Rebuild** on the native
job board to restore the street and its original finite inventory.

### Launch Mandex

Hold the sling for up to 0.6 seconds, aim and release to send Mandex flying. Tap the sling again in flight to belly slam. A jump followed by a sling tap also works. A punch reaches 3.4 metres, so get close and aim at the piece you want to knock loose. Hold Punch to keep swinging.

| Action | Dreamcast | Browser | Touch |
| --- | --- | --- | --- |
| Walk and look | D-pad and stick | WASD and drag or arrows | Left stick and drag |
| Sling | X | Q or right mouse button | Sling |
| Punch | B | F or left click | Punch |
| Cancel while charging | B | F or left click | Cancel |
| Jump or trigger an air move | A | Space | Jump |
| Cycle powers | Right trigger | E | Tap the power name |
| Slow motion | Hold left trigger | Hold Shift | — |
| Hub interaction | Y | T | Use |
| Job board / pause | Y or Start | J | Menu |
| Rebuild | X on the board | R | ↻ |

**Body Sling** has unlimited launches. Each extra power lasts for one launch per job. Rebuilding or changing jobs refills the set. Press Punch while charging or open the board to cancel and keep your power. With Beans or Burp, use the first air tap for the special move and tap again to dive.

The sling camera shows Mandex winding up, flying and recovering after impact. His belly and hips move on separate springs, the pink towel trails his shoulders, and Air Valve inflates his belly. Look down on foot to see him settle after a jump. The pose is cosmetic and leaves your aim and hit range unchanged. The browser respects the reduced-motion setting.

Steer in midair with the D-pad, WASD or the touch stick. Forward follows the camera. Towel gives you the most room to turn, while Air Valve makes smaller corrections. Release the direction controls to stay on your launch arc.

| Power | What to try |
| --- | --- |
| Beans | Trigger the fart jet in midair for a second burst of height and speed. |
| Towel | Glide under reduced gravity for up to 1.8 seconds. |
| Splat | Spread a seven-metre goo blast on contact. |
| Turbo | Launch 35% faster. |
| Quake | Dive to make the landing shockwave wider and stronger. |
| Breaker | Punch through the first wall in flight and carry speed into the next room. |
| Burp | Trigger a blast in flight or save it for impact. |
| Air Valve | Inflate for a slower launch with a wider reach and heavier impact. |

### Midnight Salvage

Launch straight into the gold car to drop the tram. Once the track clears, lower the sight toward the base of Crown Tower and launch again. Removing a row of rooms or breaking supports on one side can bring the upper floors down. Watch for the kickback after a wall hit.

### Dawn Express

Start charging as soon as the job opens. Keep the initial aim and release at full charge as the teal car crosses. Express 08 must travel into the marked bay. If it lands short, get behind it and hit it again. A delivery earns a 1,500-point bonus before the chain multiplier and brings the loading hall down.

### Foundry Chimes

Aim slightly left and launch into the red weight to drive it toward the gold bell. Turn toward teal, lower the sight a little and launch yourself into the second bell. Both bells also accept hits from debris you set in motion. Each rings once and drops a gallery. You can hit them in either order.

### Domino Docks

Aim at the first gold slab on the left and release at full charge. Watch the hinged slabs knock each other down. The last one smashes through the warehouse supports. Turn toward the first teal slab and repeat to bring the warehouse down. Either row can go first. For a one-launch clear, try Splat on the first gold slab.

### Glass Arcade

The two towers carry their weight separately. Start with a full charge aimed at the base of the west tower. Once it tips, turn right toward the east tower and repeat. You can also start on the east side. Look or move to interrupt the impact camera.

### Rush Hour

Hit either red pier to open a gap in the track. Watch the moving train cross the gap. Each of the three gold cars has to touch the street, and a bounce only counts once. You can also pull individual cars down with the unlocked winch.

Rebuilding a job keeps its earned mark. Browser and native profiles retain practice marks across shutdown when saving succeeds.

### Unlock the winch and pulse

Clear **any one practice job** or complete the first required campaign job to unlock the optional kit. After landing, press the **right trigger on the Dreamcast job board** and resume with **A**, or choose **Menu → Jobs → Equip winch** in the browser. Use the same menu to switch back to Mandex. Switching kits preserves the street and the powers you have left.

The sling control now pulls a piece and releases it to throw. Punch becomes a pulse. After a miss, hold the pull control from anywhere to recall Express 08 or the foundry weight. Aim for the bay or the bells and release. A pulse alone cannot ring a bell. A saved campaign or practice-earned unlock survives reloading on every edition. Re-equip the kit after a fresh launch. Practice jobs leave the campaign checkpoint untouched.

## Connected district jobs

Choose **District Streets** at hub dispatch to visit the original district junctions outside the ordered campaign. **Jump+Use** at the Wharf exit also visits the Wharf junction. Walk to one of five named streets and use its entrance to visit the next property on that street. Each street has 20 addresses, with an extra final property in Banquet Estate. Residential streets contain breakable townhouses and terraces; other streets specialize in shops, civic buildings, freight and estates. Chase off the fictional street guards, collect their permits, break every support and deliver at the far gate to return to the same street entrance. One permit from every street opens the next district transport (story progress can also unlock it). The final property requires the other 1,000 permits. Replays cannot award duplicate credits. Salvage left in your cart carries to the next credited property. The main story and contact jobs retain independent progress. Campaign travel cannot bypass these optional district locks.

Browser and native profiles retain each street's permits, including out-of-order district progress. **Jump+Use** at the market sign instead resumes the legacy arcade marathon. The leftmost area picker and original story still work.

## Wreck Run (arcade)

The runaway feast engine is hungry for the city's scrap. Bring the market cart to the Grand Banquet by tearing a road through ten districts. At the **starting sign** in Midnight Market, press **Jump+Use** once. Release it, then hold Use on the first pad and let go to blast through the viaduct. Walk right from the market sign to play the original story.

- **Travel by impact.** The boiler fires low and fast. The giant spoon tosses you over roofs. Hold Use to ride a moving crane, then release to drop through the roof. Look for the gold **Fabled Sling** in 34 areas, starting at 30 and ending at 1,001. The marks show the first contact of a shot without steering. Steer in flight or tap Punch to dive early.
- **Take down the supports.** The gold circles at street level mark the piers. Hit one and the sections above it can come down on the next bay. You can also jump onto surviving floors and punch down through them. Hold Punch on foot to batter a stubborn pier. Follow the arrow back if you missed one. All the piers must fall to open the right arch.
- **Winch a pier on every edition.** Step off the pad and face a nearby gold support at street level. Hold Punch and press Use, then keep holding Use until the cable turns green. While holding Use, tap Jump to switch between a direct throw and a high lob. The dotted guide shows the path up to the first impact. A green ring marks a structural hit and a peach ring marks the ground. Aim left or right and release Use to throw the pier into the next bay. Release early to cancel. Use **B + X** on DS, 3DS or Dreamcast, or **X + E** in the browser. If no intact pier is in reach, the same gesture reels in a settled fragment ahead of you. Throw it again to damage surviving parts of the same structure. The winch costs no fuel and each piece earns credit only once.
- **Fill the cart.** Every piece that breaks loose adds a part, up to 24. Each bright segment of eight fuels a rush. Press Use away from a station or exit to spend one segment and plow through the next building. Quick breaks keep your chain alive. Beat the par clock for a gold delivery. There is no time limit on finishing.
- **Catch the next ride.** Run right through the open arch, or hold Use past the last building to rush through and automatically catch the next launcher. Release to fire. Your cart load carries over. At the final arch, deliver the cart.
- **Take the scenic route in the story.** Try Punch at Lantern Wharf's unlocked NEXT gate or at a completed district hand-in before the final chapter ends. Clear one wrecking area and the right arch takes you into the next story sector. Use at the left arch goes back to the wharf. Ordinary Use at hand-in still continues directly.
- **Return and replay.** Use at the left arch of a regular run goes back to the market. Go all the way left in the market and press Use to pick any area. Left and Right browse, Jump skips a district, Punch backs out, Use plays. From 0001, tap Left once to try the final slingshot. Choosing a later area for practice never grants credit for skipped areas.

There are 1,001 deterministic layouts with 2,936 structures made of 65,770 moving or breakable pieces. Six families of buildings vary in height, span, orientation, pier width, materials and strength. Each area contains two to four structures. Every tenth area and the final delivery have four. Only one stretch is simulated at a time.

The browser remembers consecutive clears in local storage when available. Keep using the same file and browser. When storage is disabled the checkpoint lasts for the tab. Native profiles retain consecutive arcade clears across Restart Scene and shutdown. Area select remains available for revisits. An arcade run's transient cart load, chain and gold count still reset with that run; optional district checkpoint cargo is saved separately.

## Play

Open a successful build and download `gastronomical-horrors.zip` from its **Artifacts** section. Extract the ZIP and open the file for your platform. The browser edition runs offline as a single HTML file. The same build also offers `after-hours-gameplay.mp4`, a 60 fps recording of the bench encounter and the walk back to the butcher. [Builds and footage](https://github.com/masong0508-lab/mandex/actions/workflows/gastronomical-horrors.yml)

| Edition | Open | Move | Jump | Punch | Use |
| --- | --- | --- | --- | --- | --- |
| Browser | `gastronomical-horrors.html` | Left/Right or A/D | Space | X | E |
| Nintendo DS | `gastronomical-horrors.nds` | D-pad | A | B | X |
| Nintendo 3DS | `gastronomical-horrors.3dsx` | D-pad or Circle Pad | A | B | X |
| Dreamcast | `gastronomical-horrors.cdi` | D-pad or analog stick | A | B | X |

In the Dreamcast side-view game, the D-pad takes priority over the stick. A slight change in stick position near the movement threshold keeps you walking. Center the stick to stop, or tilt the other way to reverse immediately.

In the browser, press **Escape** or select **Pause** to stop the game and check the controls. The ruler beside the controls shows your position along the current area. In the contact directory, it shows your place in the list and the action buttons change to **District**, **Back** and **Accept**. On short landscape screens, the controls move beside the playfield.

Use talks to vendors, enters doorways and climbs the kitchen ladder. Browser, DS and 3DS also have touch controls. A fresh Jump press just before landing is buffered for the next grounded tick; briefly stepping off a roof still permits a late jump. Holding Jump never repeats it. In a worksite, hold Jump while airborne and press Punch for a deliberate ground slam. The shockwave smashes nearby loose cargo on the landing level and cracks the supports of optional salvage decks, leading to collapse after repeated hits. It does not open required gates, collect tags or damage cargo on other floors; the freight-carrying pose cannot use the slam. When standing near a loose cargo object, hold Use and press Punch to launch it without spending its health. A fast projectile can crack optional structural uprights, rebound, or shatter a brittle glass case on impact. The ordinary punch remains available, and mission gates and required freight are unchanged.

## Nightlife and demolition style

**Dockside sparring.** Rafe is a confident adult dockworker near the contact board at Lantern Wharf. Once the wharf is accessible, Use to start eight optional timing rounds: press Punch or Jump once when the marker enters the green band. A wrong or early action uses that round's attempt; holding a button does not repeat it. Six successful rounds unlock elite sparring (hold Jump and press Use at Rafe). Elite timing is faster and tighter. Both difficulties keep independent session bests; Use exits without overwriting records. Nothing is required for story progression.

**Market regular.** Silas, a sharply dressed adult man between the eel and dumpling stalls, offers optional conversation. His responses change after the rooftop discovery and after good sparring performances. Rafe and Silas have distinct pixel-art silhouettes, warm but restrained flirtation and no mandatory romance. Speak to either on your own terms.

**Demolition Heat.** Newly shattered loose cargo earns 100 points and each fully collapsed span earns 250, multiplied by the current chain (up to x5). Break another object within 2.5 seconds to keep the chain alive. The HUD shows score, multiplier, time remaining and session best. Score is based on real destruction, not repeated impacts, and resets per worksite visit; the session best survives travel. Existing mission gates, contact rewards and timers are unchanged. No new allocations, save fields or assets are required. Native profiles retain the completed optional records; an active attempt remains transient.

## Expanded linear campaign: the district crises

The original ten chapters, 34 story routes, 5,000 contacts and the original eight postgame patrols remain, with eight ordered postgame circuits appended. In chapters 3–10, finishing the original signal relay now leads directly to a district-specific machine finale before that chapter is credited. Eight named encounters each have four authored phases and three physical objectives per phase (96 objectives in total).

- **Runaway Chiller:** thaw fuses, ice pistons and coolant valves.
- **Prism Sentinel:** break dangerous lens mounts and restore cooling.
- **Midnight Express:** stop the runaway oven train with brake signals and locks.
- **Pressure Leviathan:** relieve the canal's pressure and repair the main pump.
- **Molten Regulator:** break the governor's pins and quench the channels.
- **Thorn Engine:** free irrigation controls and tangled drive clamps.
- **Clockwork Sentinel:** synchronize timing keys and exposed gear catches.
- **The Feast Engine:** restore the final safety circuits and break the core clamps.

Follow the highlighted target and the directional indicator. Use at a ground valve; jump to reach a suspended fuse; punch an exposed green clamp from within reach. A bright floor surge sweeps across the arena; jumping avoids it, while a hit briefly staggers you. There is no game-over or lost inventory. The left-hand EXIT returns to Lantern Wharf and the NEXT door resumes the same finale from its first phase without repeating the completed signal route. A clean clear is tracked separately from completion. Optional contacts, sparring, exploration and patrols are still independent of the mandatory story.

The chapter resolutions now retain all 32 original dialogue beats and add 30 new ones (62 beats, 124 seconds total). The new scenes explain the connected machine failures, give the district crews a stake in the ending, and let Rafe return in the main story. The structure stays linear with optional hub breaks; there are no new contact-count requirements or branching locks.

## Cinematic presentation

All 62 chapter-resolution beats now have animated, fully dressed speaking-character close-ups over the actual district scenery. Twelve speaking roles have distinct hairstyles, work clothes, expressions and gestures; Mandex retains his familiar head sprite, and the stew has its own animated pot shot. The first and last shots of each of the 32 route briefings show its local contact, while the middle shot retains the real objective map. No story content, input timing or live camera state changes.

In After Hours, the bather draws Mandex closer by the chin. Watch the lanterns catch in his glasses as the two lean in. Their dialogue appears below the shot, with the exit controls above. The browser also sends those lines to its accessible caption.

All editions use the same RGB555 artwork. The DS paints directly into the hidden display page and shows it during vertical blanking. The rendering tests compare both pages against a fresh software render, including the two towel choices and all 1,356 ticks of the bench encounter.

## Finding your way

**Midnight Market.** The eel seller, dumpling stall and butcher each have a clue. Visit them in any order; the HUD counts the three discoveries without gating the rooftop route. Three separate punches open the kitchen shutter. Climb the ladder, hold Use at the rooftop sling, then release to cross the gap. While charging, dotted marks show the unsteered path: a teal diamond indicates a roof landing and a peach cross marks a short shot. Steering after release changes that path. If you come up short, the kitchen stays open for another try. Lift the lid on the far roof to finish the opening.

**Lantern Wharf.** After discovering the rooftop stew, walk off the far right roof and enter the PIER door at street level. Explore the 896-pixel waterfront, speak to the foreman, break the two freight gates, collect the manifest on the elevated catwalk and the cargo seal at ground level, then light the signal lantern. Return through the pier exit whenever you wish; cleared gates, tags and the ferry completion remain available and are included in native profiles.

**The wharf fog bell.** At the top of the catwalk ladder, turn left and jump across the two hanging decks. Use the parts rack on the far deck to take the brass clapper. Jump back and carry it past the manifest to the bell at the east end of the catwalk. Use fits the clapper, and a second pull gets an answer from a trawler. This optional repair is available before or after lighting the ferry signal. You can leave the wharf with the clapper and come back later; native profiles retain the repair checkpoint.

**Campaign continuation.** Once the ferry signal is lit, the NEXT door near the far right of Lantern Wharf opens chapter 3. The initial ten-chapter campaign runs through Midnight Market, Lantern Wharf, Cold Storage, Glassworks, Rail Kitchen, Floodworks, Furnace District, Roof Gardens, Tower Quarter and Grand Banquet. Chapters 3–10 each have four playable sectors: the original street assignment, a themed control-room interior, a freight depot and a dispatch relay. Jump through all three elevated hoops in a relay and then use its terminal; walking underneath a hoop does not register it. Restore the main power, rooftop relay and output in that order in control rooms; the first two switches release their respective gates. In freight depots, secure the roof permit, collect the supply crate and carry it back to the contact at reduced speed. Finish each sector and Use the completion point again to move on. The entrance of a worksite returns to the wharf, preserving completed campaign sectors. The ten chapters now comprise 34 playable story routes (two original chapters plus 32 district sectors). Completing each chapter opens a short narrative resolution in the actual district. The winking stew sends Mandex through the city's supply network to repair Crown's runaway feast engine; each completed district provides a clue to the next. The first nine chapters have six two-second dialogue beats each, and the Grand Banquet has eight, including an ending and epilogue. Move or press Use to continue immediately. After completing chapter ten, the NEXT door at Lantern Wharf replays the finale; contacts and optional objectives stay available. The full narrative contains 62 dialogue beats (124 seconds), preserving all 32 original beats. Eight new interactive finales follow the existing relay routes before their chapters resolve. **Postgame night watch:** after the Grand Banquet, a WATCH board opens near the east end of Lantern Wharf. Use it to play eight distinct district patrols with newly placed, higher signal hoops. Complete each three-hoop dispatch, then return to the board. After the original eight patrols, eight additional circuits become available through the same board. The new routes have numbered signal hoops that must be activated in order, with varied backtracking across each district. Only the active hoop glows; the navigation arrow follows it. The sixteen board lights mark separate patrol progress; cleared patrols can be replayed after all sixteen are finished. Each patrol now has an optional route-specific time trial: complete its three signals and dispatch within par for gold, or finish at any pace to clear it normally. The HUD shows elapsed time, par and personal best; the board shows gold lights and a medal count. Jump+Use at WATCH replays the next already-cleared patrol missing gold, without blocking normal progression. Ordinary Use resumes the current unfinished patrol after an exit; otherwise it advances normally. Jump+Use at a patrol's entrance, contact or terminal immediately retries the same route with a fresh clock and intact objects. Existing completion, best times and medals are retained; only the active attempt resets. Records and medals survive travel; native profiles also keep them across Restart Scene and shutdown. The original 34 routes and 5,000 contact IDs are unchanged. Talk to the contact in any district sector to watch an optional 3.6-second story briefing: a district-specific explanation, a live world pan with an objective-route preview, and the return to the office. All 32 sector briefings have distinct opening dialogue. Move or press Use, Jump or Punch to skip; holding an action cannot accidentally trigger it when the scene ends. Fully watched briefings are tracked and included in native profiles. Returning to the contact for a required delivery still completes that delivery immediately.

**Contact directory.** After completing the wharf, Use at the CONTACTS board near the foreman to browse 5,000 generated named contacts and their replayable assignments, 500 per district. The directory previews the hand-in point and pace target before you accept. On site, the direction arrow updates as you clear objectives. Left/Right selects an entry (hold to accelerate), Jump changes district, Use accepts, Punch closes the directory. Jump+Right finds the next unfinished contact, and Jump+Left finds a completed contact with at least one optional reward left. Both shortcuts prefer the current district before wrapping through all 5,000 contacts; they never start a job automatically. Searches scan packed completion and reward bytes, masking partial district boundaries to preserve the original selection order. Each contact also has an optional Pace Stamp: finish within the displayed time allowance to earn it. The allowance accounts for mission length and return/ground-first routes. Missing the time target never fails a job; completion stops the timer and replay cannot duplicate stamps. The directory includes Pace Stamps in its remaining-rewards search and shows the earned total. Five job modes vary recovery order, inspections and return delivery; positions, gate strength and routes vary deterministically. Every assignment also offers an optional airborne bonus seal near its far end. Collect the seal and finish the assignment to earn mastery; ordinary completion remains valid, and replaying never awards a second completion or mastery. Both are tracked separately from the required destruction campaign. Exiting a worksite abandons that unfinished assignment; native profiles keep earned contact records across Restart Scene and shutdown. No additional soundtrack is required.

**After Hours.** Enter the baths from the market street. Beyond the towel hook and the bather, look for pale mortar and staggered bricks inside the old dumbwaiter frame. The first two punches deepen the cracks; real hits kick out material-specific debris. The third opens a passage to the steam vent. Press Use at the vent to ride up to the balcony you saw from the entrance.

<details>
<summary>After the rooftop ending · bathhouse Easter egg</summary>

Return to the baths after lifting the lid. The bather offers a dance on one of every eight eligible visits until you accept. The invitation is picked when you enter the baths. Walk over and press Use to join.

The 22.6-second encounter opens with a room pan and a conversation under the lanterns. The bather turns his palm toward Mandex, who replies with a hand at his glasses. After Mandex says yes, the two kiss, draw breath and lean in again. The camera follows Mandex to the bench. From behind, Mandex braces one palm on the seat and rests his other arm over a raised knee. His planted hand and foot stay put as his weight shifts. You can follow the bather’s near arm from shoulder to wrist. His far hand comes back into view at the corner of the shared towel as he lifts it.

The conversation and bench close-ups use the same painted character designs on browser, DS, 3DS and Dreamcast. Warm lantern light falls across Mandex’s swept hair and teal glasses and catches the bather’s silver hair. The over-the-shoulder view carries those details through the turn.

The reverse shot follows your choice at the hook. If Mandex kept his teal wrap, its folds widen against the seat as he settles. If he hung it up, his back and hips stay bare until the bather lifts the shared towel.

In the reverse angle, Mandex braces one hand on the bench while the bather bends his elbow to reach across. The towel dance lasts six seconds. After the pickup, the front view shows both seated figures down to their feet. Each shifts his weight on the cushion while his feet stay planted. Mandex leans into a slow sway, answers two quicker accents and settles back as the bather follows. Steam curls past the ends of the bench. The camera returns to the room before the farewell.

As the bather asks about tomorrow, Mandex reaches for his open palm. His fingers curl around the offered hand and his thumb brushes the knuckles. The camera pulls back for his answer.

When the scene ends, you have control beside the bench. Tap a direction or press Use, Jump or Punch to stand up early. Press Jump or Punch again to use that action. You can walk back to the vendors with your discoveries intact. Accepting the invitation uses it for that play session.

</details>

### Destruction simulation

Every contact assignment now includes a two-level salvage tower on the far canopy. Jump onto its first deck and again onto the upper deck; Use at the golden cache to secure it, then complete the ordinary assignment to record a **Sky Cache**. Walking under it does not count. This optional reward has its own directory count and per-contact record, independent of mastery and Wreck Stamps. Replay cannot duplicate it. The upper floor can be broken by punching its uprights from the lower deck; its falling beam overloads the lower supports. Breaking the ground supports instead drops both decks. Elevated cargo and fragments land on intact decks and fall when their support is gone. The original story layouts are unchanged. The shared pool now permits ten cargo props on contact worksites (six on story worksites), with no heap allocation. A three-body stack at the loading yard uses the existing ground crate as its base: strike or remove that crate and both upper bodies lose support and fall. Metal barrels, wooden crates, brick bundles and glass cases have distinct material art within their original collision bounds.

Strong worksite impacts now activate a 13-joint full-body recovery rig. Head, torso, both shoulders, elbows, hands, knees and feet are linked by three fixed-point constraint passes; they respond to inertia, gravity and floor contact. Fast incoming cargo rebounds off the player, and a falling beam crossing the player's head triggers a separate reaction. Final gate hits and hard falls also activate the rig. This is an **anchored active ragdoll**, not a free-falling body: movement, jump, gate collision, mission checks and the original authored attack poses remain authoritative. The rig sleeps completely between impacts, and the carried freight pose remains intact.

Each of the 5,000 contact assignments has a separate optional **Wreck Stamp**: collapse both canopies and break the required three to five cargo props before finishing the ordinary assignment. The HUD tracks both counts. The directory lists total stamps and the selected contact's stamp status. Stamps are earned once per contact, separately from airborne mastery and ordinary completion, and are included in native profiles. There are now two independent collapse sites and six ground cargo props in each worksite, with positions and materials varying by assignment. This is generated replay content, not 5,000 new authored story routes.

Each supported canopy is optional: punch an upright twice to break it, watch the span tip under its own load, and the other upright buckle. The falling span can strike loose cargo and shatters into the same bounded debris pool. The ruined frame stays visible while you remain at the worksite; exits and mission objects are never blocked. Joint recovery now snaps subpixel offsets to rest, and airborne cargo cannot go to sleep prematurely.

Every real punch on an ordinary barrier now launches a bounded pool of physical fragments: wood, metal, brick and glass have different restitution and friction. Wreckage bounces, settles, rotates and remains visible for several seconds instead of disappearing with the impact flash. Each worksite has six optional ground cargo props: punch one to knock it into motion, hit it again to break it, or let a moving crate strike another. A sufficiently fast landing onto cargo also breaks it; normal jumps and walking do not. The existing gate and objective rules remain unchanged. Ordinary barrier impacts also retain damped head, arm and leg recovery on the covered player. Controls stay live. Physics is fixed-point, bounded to 24 fragments, ten props and three frames. A live-slot bitmask preserves circular fragment allocation and skips empty slots during simulation and rendering. When all live cargo has zero horizontal velocity, the engine skips the complete cargo-pair pass, retaining the original contact order as soon as any cargo can transfer momentum. It skips integration while idle; transient objects reset on area changes. No new save fields, audio, or required tasks.

Broken story barriers, discoveries and the rooftop ending carry between areas. Native profiles preserve those earned records. **Start + Select** on either Nintendo handheld or **Start + Y** on Dreamcast restarts the active scene while retaining them. The browser has its separate **Restart** control.
