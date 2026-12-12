# Fixed-point contact geometry and repeated impact falloff

Static rubble contacts now reuse the exact fractional cell coordinates already computed for candidate selection. The vertical nearest-point distance and its square are invariant during the inner row traversal. The original floating-point path, contact ordering, occupancy reads, normal/penetration calculation and damage rules remain unchanged. MX_REFERENCE_CONTACT_GEOMETRY retains the old path.

The native spring kick function now lazily caches the exact falloff for radii 2, 4, 5 and 6 (85 real values, 340 bytes of static storage with the native real types). After warm-up, each affected cell at these radii avoids the repeated square root and division. Uncommon radii and the distinct radial blast path retain their existing calculations. MX_REFERENCE_WOB_FALLOFF retains the prior path. No persistent save state or physics quality adjustment.

The standalone production nearest-point helper passed 2,371,584 axis checks and 1,800,000 contact comparisons with ASan and UBSan. The standalone falloff header passed 85,000 exact bit comparisons in each of fixed and float modes (170,000 total), using the same host math formulas, with ASan and UBSan. Integrated dense-contact and 1,566-level state comparisons now include the reference switches. These are correctness and algorithmic work-reduction results, not a measured native FPS improvement.

Also avoid advancing the sequel 3DS image source pointer beyond its valid one-past bound at the final tile row. This does not change pixel mapping; full framebuffer parity is covered by the existing handheld test. Native integration and performance measurements remain pending.
