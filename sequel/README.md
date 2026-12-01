# Gastronomical Horrors: A Mandex Misadventure

The midnight market is still serving, but somebody has shuttered the kitchen. Visit whichever stalls catch your eye. When you're ready to investigate the smell coming from the rooftops, try your fist on the shutter.

The **After Hours bathhouse** has its own entrance on the market street. Look up when you arrive. The balcony you can see from below is reachable. The old dumbwaiter still has its frame, even though someone has filled it with bricks.

At the towel hook, Use lets Mandex undress or cover up. Farther along, an adult bather invites him to kiss. You can accept the invitation or keep exploring.

## Play

Open a successful build and download `gastronomical-horrors.zip` from its **Artifacts** section. Extract the ZIP and open the file for your platform. The browser edition runs offline as a single HTML file. The same build also offers `after-hours-gameplay.mp4`, a 60 fps recording of the bench encounter and the walk back to the butcher. [Builds and footage](https://github.com/masong0508-lab/mandex/actions/workflows/gastronomical-horrors.yml)

| Edition | Open | Move | Jump | Punch | Use |
| --- | --- | --- | --- | --- | --- |
| Browser | `gastronomical-horrors.html` | Left/Right or A/D | Space | X | E |
| Nintendo DS | `gastronomical-horrors.nds` | D-pad | A | B | X |
| Nintendo 3DS | `gastronomical-horrors.3dsx` | D-pad or Circle Pad | A | B | X |
| Dreamcast | `gastronomical-horrors.cdi` | D-pad or analog stick | A | B | X |

Use talks to vendors, enters doorways and climbs the kitchen ladder. Browser, DS and 3DS also have touch controls. A fresh Jump press just before landing is buffered for the next grounded tick; briefly stepping off a roof still permits a late jump. Holding Jump never repeats it.

## Finding your way

**Midnight Market.** The eel seller, dumpling stall and butcher each have a clue. Visit them in any order; the HUD counts the three discoveries without gating the rooftop route. Three separate punches open the kitchen shutter. Climb the ladder, hold Use at the rooftop sling, then release to cross the gap. While charging, dotted marks show the unsteered path: a teal diamond indicates a roof landing and a peach cross marks a short shot. Steering after release changes that path. If you come up short, the kitchen stays open for another try. Lift the lid on the far roof to finish the opening.

**Lantern Wharf.** After discovering the rooftop stew, walk off the far right roof and enter the PIER door at street level. Explore the 896-pixel waterfront, speak to the foreman, break the two freight gates, collect the manifest on the elevated catwalk and the cargo seal at ground level, then light the signal lantern. Return through the pier exit whenever you wish; cleared gates, tags and the ferry completion remain for the current session.

**Campaign continuation.** Once the ferry signal is lit, the NEXT door near the far right of Lantern Wharf opens chapter 3. The initial ten-chapter campaign runs through Midnight Market, Lantern Wharf, Cold Storage, Glassworks, Rail Kitchen, Floodworks, Furnace District, Roof Gardens, Tower Quarter and Grand Banquet. Chapters 3–10 each have four playable sectors: the original street assignment, a themed control-room interior, a freight depot and a dispatch relay. Jump through all three elevated hoops in a relay and then use its terminal; walking underneath a hoop does not register it. Restore the main power, rooftop relay and output in that order in control rooms; the first two switches release their respective gates. In freight depots, secure the roof permit, collect the supply crate and carry it back to the contact at reduced speed. Finish each sector and Use the completion point again to move on. The entrance of a worksite returns to the wharf, preserving completed campaign sectors. The ten chapters now comprise 34 playable story routes (two original chapters plus 32 district sectors).

**Contact directory.** After completing the wharf, Use at the CONTACTS board near the foreman to browse 5,000 generated named contacts and their replayable assignments, 500 per district. Left/Right selects an entry (hold to accelerate), Jump changes district, Use accepts, Punch closes the directory. Five job modes vary recovery order, inspections and return delivery; positions, gate strength and routes vary deterministically. Every assignment also offers an optional airborne bonus seal near its far end. Collect the seal and finish the assignment to earn mastery; ordinary completion remains valid, and replaying never awards a second completion or mastery. Both are tracked separately from the campaign for the current session. Exiting a worksite abandons that unfinished assignment; restarting clears the session record. No additional soundtrack is required.

**After Hours.** Enter the baths from the market street. Beyond the towel hook and the bather, look for pale mortar and staggered bricks inside the old dumbwaiter frame. The first two punches deepen the cracks; real hits kick out material-specific debris. The third opens a passage to the steam vent. Press Use at the vent to ride up to the balcony you saw from the entrance.

<details>
<summary>After the rooftop ending · bathhouse Easter egg</summary>

Return to the baths after lifting the lid. The bather offers a dance on one of every eight eligible visits until you accept. The invitation is picked when you enter the baths. Walk over and press Use to join. The 18.2-second scene opens with a one-second room pan, two 1.5-second reaction portraits, and two new two-second covered conversational beats. The original 8.2-second central sequence follows at its existing pace. A one-second farewell portrait and one-second standing recovery shot provide a clear ending.

When the scene ends, you have control beside the bench. To stand up early, tap a direction or press Use again. Jump and Punch can also dismiss the scene without triggering an unintended action; press them again to act normally. You can walk back out to the vendors with your discoveries intact. Accepting the invitation uses it for that play session.

The ordinary covered side-profile walk now uses tapered, connected thigh and calf silhouettes, with the shoes anchored to the ground. Approach movement follows actual distance and faces the direction of travel. The new covered standing shots use continuous outlined leg and arm chains with shared hip, knee, shoulder and elbow anchors, planted feet, eased weight transfer and connected neck shading. Reaction portraits now use the original hand-drawn body cel, scaled and shaded with each character's own palette, a narrower guest silhouette, a bounded waist hem and a connected shoulder-elbow-hand gesture. The full-body covered shots reuse the same body art; their torso shear follows the connected chest and hip anchors. The existing central close-up compositions and their internal timing are unchanged. The added conversation portraits now use the original Mandex torso and a separate narrower guest model, interpolating the authored contours at portrait scale rather than drawing triangular bodies. The towel edge follows the rounded waist; the rear arm and neck are layered behind the torso, the front arm uses a shared shoulder anchor, and the planted-leg pose keeps the pelvis and knees connected.

</details>

### Destruction simulation

Every contact assignment now includes a two-level salvage tower on the far canopy. Jump onto its first deck and again onto the upper deck; Use at the golden cache to secure it, then complete the ordinary assignment to record a **Sky Cache**. Walking under it does not count. This optional reward has its own directory count and per-contact record, independent of mastery and Wreck Stamps. Replay cannot duplicate it. The upper floor can be broken by punching its uprights from the lower deck; its falling beam overloads the lower supports. Breaking the ground supports instead drops both decks. Elevated cargo and fragments land on intact decks and fall when their support is gone. The original story layouts are unchanged. The shared pool now permits eight cargo props on contact worksites (six on story worksites), with no heap allocation.

Strong worksite impacts now activate a 13-joint full-body recovery rig. Head, torso, both shoulders, elbows, hands, knees and feet are linked by three fixed-point constraint passes; they respond to inertia, gravity and floor contact. Fast incoming cargo rebounds off the player, and a falling beam crossing the player's head triggers a separate reaction. Final gate hits and hard falls also activate the rig. This is an **anchored active ragdoll**, not a free-falling body: movement, jump, gate collision, mission checks and the original authored attack poses remain authoritative. The rig sleeps completely between impacts, and the carried freight pose remains intact.

Each of the 5,000 contact assignments has a separate optional **Wreck Stamp**: collapse both canopies and break the required three to five cargo props before finishing the ordinary assignment. The HUD tracks both counts. The directory lists total stamps and the selected contact's stamp status. Stamps are earned once per contact, separately from airborne mastery and ordinary completion, and reset only on restarting the session. There are now two independent collapse sites and six ground cargo props in each worksite, with positions and materials varying by assignment. This is generated replay content, not 5,000 new authored story routes.

Each supported canopy is optional: punch an upright twice to break it, watch the span tip under its own load, and the other upright buckle. The falling span can strike loose cargo and shatters into the same bounded debris pool. The ruined frame stays visible while you remain at the worksite; exits and mission objects are never blocked. Joint recovery now snaps subpixel offsets to rest, and airborne cargo cannot go to sleep prematurely.

Every real punch on an ordinary barrier now launches a bounded pool of physical fragments: wood, metal, brick and glass have different restitution and friction. Wreckage bounces, settles, rotates and remains visible for several seconds instead of disappearing with the impact flash. Each worksite has six optional ground cargo props: punch one to knock it into motion, hit it again to break it, or let a moving crate strike another. A sufficiently fast landing onto cargo also breaks it; normal jumps and walking do not. The existing gate and objective rules remain unchanged. Ordinary barrier impacts also retain damped head, arm and leg recovery on the covered player. Controls stay live. Physics is fixed-point, bounded to 24 fragments, eight props and three frames. A live-slot bitmask preserves circular fragment allocation and skips empty slots during simulation and rendering. It skips integration while idle; transient objects reset on area changes. No new save fields, audio, or required tasks.

Broken walls, discoveries and the rooftop ending carry between areas for the current session. To start fresh, choose **Restart** in the browser, press **Start + Select** on either Nintendo handheld, or press **Start + Y** on Dreamcast.
