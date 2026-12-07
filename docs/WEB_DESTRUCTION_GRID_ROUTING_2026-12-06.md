# Browser destruction and district-routing hot paths

Starting revision: `3b015707`.

- Interior wallpaper hits write the same 3×3 footprint directly; edge and out-of-map clipping is unchanged.
- Broken joint removal uses linear offsets and boundary checks, retaining reciprocal bits and the original neighbor order.
- Spring topology scanning now uses the linear cell index for word alignment and checks that all four cells fit the current row. This enables zero-copy empty-group skips on odd-width maps; unaligned backing views still use scalar scanning.
- District rewards and automatic sling routing share a living-target bit mask for up to 32 districts. The original scalar path remains for larger district counts and invalid queried IDs. Payout order, rewards, wraparound and feedback are unchanged.

Standalone Node v22.16.0 comparisons of the previous and revised algorithm snippets passed 60,060 joint operations, 66,112 wallpaper operations, 2,560 district scenarios (three calls each), and 576 topology fixtures. For aligned odd-width synthetic maps only, the scan loop visited 911,631 positions instead of 1,475,472 (38.21% fewer iterations). This is an operation count, not a measured frame-rate gain or a complete production browser test.

The new production-function regression executes the actual code from the standalone game HTML against frozen references. The full spring-state suite has additional odd-width replacements. Both are wired into the existing browser frame-work gate. No levels, assets, physics frequencies, rendering resolutions or save formats were changed. Integrated browser and hardware performance checks remain pending.
