# Native hub continuity through side-view trips

DS/DSi, 3DS and Dreamcast now resume the existing city when the player returns
from the original story, property campaign or district streets. These side-view
activities use a separate core and leave the native Yard allocation intact.
Previously, returning to the hub rebuilt that allocation despite it still
containing the player's physical city.

The return preserves room and construction damage, furniture identities and
poses, debris, residents, streamed-town state, camera position, world time and
simulation RNG. Dispatch pauses the native world while the side-view game runs.
The return does not advance the city to compensate for time spent elsewhere.

Only an inactive Yard still marked as the hub is eligible. Returning clears the
old dispatch request and menu selection, cancels a pending charge, releases any
remaining grip, and blocks held buttons from becoming another action. Campaign
status is refreshed through the existing adapters. No second world, cache,
allocation, persistent field or save-format change is introduced.

## Reset boundaries

An explicit Restart clears the suspended visit on both handheld controls and
the Dreamcast adapter. Earned campaign and profile records retain their existing
Restart behavior. Entering a different native 3D mission replaces the shared
Yard and a subsequent city visit is freshly built. A program restart also starts
a fresh physical city; this change does not save live damage to cartridge,
SD card or VMU.

Retaining native hub wreckage through a separate 3D mission remains unfinished.
The browser already retains a separate hub scene during same-page travel and
is not changed by this native return-path improvement.

## Verification

`yard_hub_resume_test.c` exercises the shared controller's campaign, original
story and district dispatch actions. It supplies damaged physical-state
fixtures, uses the production furniture damage/update functions, and compares
the entire Yard after return, allowing only the required menu/input reset.
It also checks held buttons, explicit visit invalidation and replacement by a
different 3D job. The unchanged e306c33 return path fails the full-world equality
assertion. Both the DS and the larger native configurations pass the new path.

The handheld suite drives real menu and dispatch actions through the DS/3DS
adapter and real side-view core for all three routes. It verifies damage,
furnishing state, position and world time on return, both Restart paths, and
the unchanged encoded campaign checkpoint. Existing campaign handoff,
rebuild/Continue, profile, touch, HUD and renderer checks remain enabled.

The Dreamcast host suite runs the shipping main loop with controller and device
stubs, including existing campaign and profile routes. Those host models are
not a physical-console validation. Native input response and frame-rate goals
are separate gates; world retention alone makes no performance claim.
