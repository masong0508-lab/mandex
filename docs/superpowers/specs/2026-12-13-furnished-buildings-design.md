# Furnished buildings and finite destruction

## Intent

Continue the browser edition of Gastronomical Horrors from main `1285e879`.
The user asked for buildings that are more furnished, complete and finitely
destructible. Rooms should read as places with a purpose and contain a fixed
inventory of objects that can be dismantled completely. This pass implements
that request in the existing first-person city; it does not add a new mode.

## Approach

Use the existing architectural member system for furniture components. A desk
has a top, supports and equipment; a stocked shelf has a frame, shelves and
stock. Those are actual finite pieces with individual physical state. This
keeps destruction, materials, collision and persistence in one system.

More decorative geometry alone would leave the current unbreakable details
and untargetable wreckage problem. A separate general rigid-body engine would
require replacing the tested mission physics. Component assemblies fit the
current renderer and bounded member solver.

These are implementation choices made for this pass, rather than additional
requirements attributed to the user.

## Rooms

- Shops: stocked displays, checkout and storage.
- Offices: workstations, chairs and document storage.
- Homes: living, cooking and sleeping areas selected by bay and floor.
- Hotels: reception or rooms with beds, storage and bathroom fittings.
- Workshops and warehouses: workbenches, tools and stored goods.
- Roof equipment: physical plant or chimney parts replacing floating ornaments.

Retain the current entrances, floor plates, landings and stair flights.
Reserve both the stair core and its return bypass, including the passage near
`stairs.across = -1.68`, and the connections at both ends of each flight.
Room and fixture names may appear in the existing compact interior prompt.

## Component interface and limits

`yardFurnishRoom(b, g, part, top)` creates `b.fixtures` and `b.roomName`.
`part(role,u,v,l,w,h,d,material,color,detail)` returns the member it creates.
Each fixture has `id`, `kind`, `label`, `parts`, and `mount` (`floor`, `roof`
or `ceiling`). Components reference `m.fixture` and may reference earlier
components in `m.supports`; the graph must be acyclic.

- At most 48 furniture components in a normal noncore bay.
- At most 8 roof equipment components on the top core bay.
- The active member limit remains 768 and existing particle pools stay bounded.
- Do not create new rigid members when a furnishing is hit.
- Static members do not gain a per-frame simulation loop.
- Every rendered component retains its original material coordinates.

## Finite destruction and support

Components progress from fixed to loose/resting to a terminal spent state.
Loose and resting furniture remains targetable. Terminal pieces produce a
bounded transient breakup effect, then leave targeting, drawing and collision.
Repeated hits cannot restore an object or award destruction repeatedly.

The winch carries the targeted fixture component, including a detached piece
in the street. Its original room stays intact, its inventory identity does not
change, and held pieces leave the world contact index until released. Carrying
a component into another building must respect that building's actual floors.

Removing a support releases its dependents. Removing a supporting floor makes
its furniture fall. Resting pieces on surviving upper floors sleep, and wake
when their support is removed. Active-pool eviction must preserve a surviving
floor under the item instead of teleporting it through the building.

Damage persists through the existing changed-building settlement cache for
the current run. A new job resets the world as before; this pass does not
introduce save-file migration or promise cross-session world persistence.

## Platform and verification constraints

The browser has the walkable multi-floor member architecture used here.
Dreamcast currently has a different bounded structural representation; DS,
DSi and 3DS retain their existing side-view campaign. Package all existing
ports after relevant CI without claiming this browser feature has been ported.

Verify distinct layouts, bounded inventory, clear navigation, independent
destruction, terminal removal, support failure, upper-floor sleep, return-trip
persistence, and material coordinates. Run the existing simulation and actual
shader regressions, then the release workflow's browser and native checks.
Use production-rendered before/after views to inspect the visible result.

## User steering: reactive people and the railway clip

During implementation the user also asked for more reactive pedestrians and
enemies and better destruction, attaching `27065.mp4`. The clip shows punches
passing through the purple side viaduct supports to buildings behind them.
Those supports, side spans and parked cars currently exist only in static
scenery. Convert the reachable side viaduct to a finite physical inventory,
with support loss bringing down the associated span and parked car, while
preserving the central bridge objectives and Glass Arcade's open plaza.
Moving trains also lose support over broken side spans, using the span's
original track position after the physical span has fallen away.

Crowds should visibly startle and then evade nearby damage, dodge predicted
projectiles and evacuate threatened buildings. Guards investigate a heard
event, pursue a visible provoking player, and retain a short last-seen memory
without tracking through walls. Immediate physical danger overrides pursuit.
Reactions expire so ordinary movement resumes. Use at most 12 coalesced,
short-lived destruction events and the existing 192-person active cohort.
