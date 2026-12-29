# Layered construction and interactive wreckage

## Goal and reference

Bring Gastronomical Horrors closer to the construction and destruction shown in the supplied Lincoln Margison screenshots and 97-second video. The reference shows thin painted surfaces peeling away from studs, rafters and remaining interior layers; a building can be partly opened without every wall disappearing. Detached pieces remain physical objects.

The supplied technical replies explicitly describe procedural non-voxel construction, Rapier (previously Chaos), custom individual sleeping and wake on contact, intact compounds splitting when disturbed, different connection strengths for nails/screws/bolts, visible/near/recent/interactive priority, interpolation, and reduced distant work. The creator's reported 200 FPS is not a benchmark for this project. Threaded joint work is a reference technique, not a claim about this implementation. Active ragdolls and multiplayer are future ideas in the tweets, not demonstrated features to claim here. One small-particle continuation is obscured in the screenshots and must not be invented.

## Required behavior

- Exterior skin, interior lining and framing have separate finite identities. Removing a skin reveals construction behind it and preserves the furnished room and surviving supports.
- Appropriate residential/shop roofs expose sloped roof skins, rafters and a ridge. Existing primary load paths, mission footprints, doors, floor elevations and stair openings remain valid.
- Thin sheet pieces have shaped silhouettes where the renderer supports them. Physics and targeting use the same conservative shape envelope, with a prism narrow phase for selection.
- Connections distinguish nailed cladding, screwed lining and stronger structural attachments. These are tuned gameplay capacities, not an engineering simulation.
- Architectural debris can be selected, grabbed, thrown and struck after detachment. Sleeping pieces wake locally. Repeated hits never create unlimited copies of the same material.
- Visible/recent/held debris keeps priority. Collapse release work is bounded. Distant pieces must not damage objects repeatedly from a frozen stale position. Settling must not visibly teleport newly released nearby objects to the ground.
- The existing shared engine remains the implementation foundation so browser, Dreamcast, DS/DSi and 3DS receive the functional improvement. Console pools may retain fewer minor fragments; report those limits honestly.
- Preserve all six 3D missions, the campaign adapter, furniture identities, material lighting, input bindings and finite-town journal behavior.

## Bounds and representation

Keep the current four-column/two-beam/two-deck main load representation. Secondary layers attach to that construction. Native static layers are procedural: each existing member assembly has at most 16 secondary identities and two 16-bit masks for broken/hurt layers. No per-nail rigid bodies. Native fragment and furniture active pool caps stay unchanged. Browser intact surfaces may be batched while the damaged pieces use the same finite inventory.

Native wall infill is split into two outer sheets, two inner sheets, three studs and a plate, within the existing wall envelope. Gabled roof construction is restricted to suitable house/shop plans. Native dynamic fragments keep stable generation metadata, and held fragments cannot be recycled. Layer masks are included in the existing changed-bay journal.

## Evidence required

Use production-path tests for layer reveal, independent connection failure, finite inventory, detached pickup/throw/local wake, actual-support loss, pool saturation and all-six-mission behavior. Capture real rendered views of intact, exposed and settled construction. Separate controlled-time visual evidence from real-time performance evidence. Build all affected targets and state any unverified hardware behavior explicitly.
