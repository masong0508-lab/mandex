# Native walking collision and recovery fast paths — 2026-11-28

Starting point: verified main `d916794345b970ed51e8615d32e72727c1265e6b` (1,110-level campaign, integrated lifts, portrait camera and aftershock work).

## Implementation
- Native walking collision: floor the eight sample coordinates at most once rather than redoing coordinate conversion inside the 15-point Cartesian grid. Clip row/column lookups and skip duplicate columns. Keep the original five-by-three real-valued rubble samples; below-map ground stays solid even beyond horizontal bounds.
- Native radial escape after inflation: calculate each of 16 trigonometric directions once, lazily on the first ring. Worst-case search remains 800 probes but calls at most 32 trig functions instead of 1,600; radius, direction order, rounding and selected landing remain unchanged.
- Clip stationary walking hit rectangles before iterating the grid. Preserve the inclusive hit rectangle, rubber immunity, exposed wallpaper damage, moving rubble, parries and enemy hitboxes.
- No additional persistent world state, changed levels, assets, save schema, physics step count or chunk budgets. The shared core applies to DS, 3DS and Dreamcast.

## Verification
Existing native walking CI now includes 42,483 stationary-grid differential comparisons (empty, sparse and dense scenes, fractional coordinates and world edges), reference radial search comparisons in four scenes, and two boundary punch assertions. Run both fixed and floating configurations, all existing host tests and exhaustive sweeps before merging. Require complete main-branch CI and fresh ROM packaging before delivery. The browser gameplay is unchanged by this pass. Operation-count bounds are not a measured hardware FPS improvement.
