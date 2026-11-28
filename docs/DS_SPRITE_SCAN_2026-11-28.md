# DS sprite scan optimization — 2026-11-28

Starting point: main 2fe5e21800ad2bd41a7f7c5a5178cc2bcfff5a6e (walking and rubble improvements integrated), with PR #88's independently green raster patch retained. This is an extension of that integration branch, not a new release.

- Non-native 2/3px sprite scaling uses exact integer quotient/remainder stepping across rows; no per-pixel source-coordinate division or repeated vertical division. The native 4px path uses the original source pixels.
- Deformed sprites clip the destination rectangle once and hoist the vertical distance squared for both deformation fields. Keep complete inverse-source maps and exact displacement, squash, tint and transparency; no change to sprite data or animation timing.
- No new persistent buffers, RAM pools or save/layout changes. Existing rotated sprite path is unchanged.
- Host gate builds the production renderer twice with MX_DS_SPRITE_SCAN_CLIP=0/1 and compares complete framebuffer hashes and guard bytes across both selectable atlases, every original/Wolfman frame, both facings, three zooms, cropped and deformed sprites, and clipped positions. Existing raster tests independently passed 14,400 axis strokes and 8,112 clipped tile comparisons at the old PR #88 head.
- Require all applicable combined checks and fresh main packaging; no hardware FPS assertion.
