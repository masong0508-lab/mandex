# Native rubble contact arithmetic — 2026-11-28

Base: main `d916794345b970ed51e8615d32e72727c1265e6b`, verified 1,110-level milestone. Independent of the pending native walker PR #86.

## Changes
- Lazy per-substep reciprocal-mass cache, using the identical rounded division result only in contact denominators. Impulse numerators still use the original division, not a reciprocal approximation.
- Skip fixed-point zero-numerator divisions in the contact solver; the float path preserves its original arithmetic and signed zeros.
- Skip two unused mass-fraction divisions when a body collides with sleeping rubble. Moving-pair correction, wake threshold, damage, impact order, and full sleeping-body correction are unchanged.
- Temporary scratch only: 80 bytes at the DS default of 16 bodies (5 bytes per configured body); no save/world layout, entity budget, assets or campaign changes.

## Gates
Host test suite now runs the real solver with the new path and a compile-time reference path that retains prior arithmetic, in fixed and float modes. A deterministic three-scene, 480-substep mixed-material trace hashes the world every substep and requires equal results plus fewer executed contact-division operations. Existing shattered-voxel, hash and lifetime tests remain intact. All current-head builds and exhaustive sweeps must pass before merging; new main CI and full ROM packaging are required before delivery. No hardware FPS claims or web behavior changes.
