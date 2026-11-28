# DS raster workload reductions — 2026-11-28

Base: main containing the pre-merge-verified walking integration (post-merge CI pending) `5bbeb2bdcfee3f57bafc2d90f440802079fae8e1`. Independent of the pending rubble solver integration PR #87.

- Horizontal/vertical lines and square-stamped thick lines use one exact clipped rectangle instead of repeated Bresenham point writes. Preserve original 600-point limit, traversal direction, even-width stroke asymmetry, and all non-axis raster code.
- Partially visible material and wallpaper tiles clip the source rectangle once, then copy only visible rows. Interior tile fast paths and palette data are untouched.
- Existing framebuffer tests gain 14,400 explicit axis stroke comparisons, plus edge/corner tiles at 2/3/4 px per cell across all materials and wallpaper palette variants, including framebuffer canaries.
- Both improvements retain reference switches (MX_DS_AXIS_LINES=0, MX_DS_CLIPPED_TILE_ROWS=0). No additional persistent memory, asset, campaign, or save changes.
- Require all applicable builds, host pixel parity, ROM packaging and new main CI before delivering. No measured FPS claim.
