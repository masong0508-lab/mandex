# Gastronomical Horrors opening implementation plan

**Goal** — Ship a separately launchable midnight food market for browser, Nintendo DS, Nintendo 3DS, and Dreamcast. The After Hours bathhouse is a reachable side area.

**Architecture** — One C simulation and a 256 × 192 RGB555 scene renderer drive every edition. WebAssembly serves the browser. Native adapters map the controls and present the same image. The original Mandex campaign keeps its own entry points and saves.

[Opening brief](../specs/2026-11-30-gastronomical-horrors-opening.md)

- [ ] Exercise the walk, stall, destructible shutter, roof, sling, landing and discovery route through the public tick function. Check free choice of stall order, backtracking, retry and area transitions.
- [ ] Build an optional bathhouse loop. Establish the balcony sightline early, frame the bricked-up dumbwaiter in chipped plaster and pale mortar, show three damage states, and ride the steam back up.
- [ ] Give the bathhouse a towel hook and an adult bather. Show the change of clothes and animate a reciprocal kiss when the player accepts the invitation.
- [ ] Draw both areas and the Mandex character through the shared pixel renderer. Check brick legibility on a 256 × 192 display, camera edges, and readable contextual controls.
- [ ] Build and test keyboard, touch, DS, 3DS and Dreamcast adapters. Package a browser HTML, NDS, 3DSX, and self-boot Dreamcast CDI together.
- [ ] Exercise the browser route through real controls, verify the console builds and bundle hashes, and push directly to main.

The market starts on foot. The bathhouse can be visited from the street. Re-entering either area preserves the current session's discoveries. A fresh launch starts a new visit. Menus or controls must let a player recover from a missed jump and repeat the sling crossing.
