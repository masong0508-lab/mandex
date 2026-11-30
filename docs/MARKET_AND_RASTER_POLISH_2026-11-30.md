# November 30 — market animation and original raster polish

Base: `18d6e688465905b81607862701273e552c122d6d` (original and sequel integrated on main).

## Original MANDEX
- Native walking punch artwork now reflects the real wider running-punch hitbox. Both fixed- and floating-point tests cover stationary and running attacks, face and turn phases. The attack itself is unchanged.
- DS thin Bresenham lines with two visible endpoints avoid per-pixel bounds checks. Offscreen and axis paths retain their existing behavior. The existing pixel parity test adds 1,024 in-frame cases with both corner directions.

## Gastronomical Horrors
- Grounded market walking uses a bounded distance-driven stride, resets on stop or jump and does not animate against a blocked shutter. Existing simulation timings and field offsets are preserved.
- Each vendor blinks on a staggered cycle; the stall's order tag displays a check after the existing conversation bit is set.
- Full-width RGB555 fills use one contiguous loop; offscreen rooftop ladder, sling and pot skip their primitive drawing calls.
- Existing host gates cover walking, idle, reversal, jumping, wall blockage, restart, order tag and blink pixels. No new platform-specific art data, save format or campaign ID.

## Verification
- Focused local extracted-primitive probe: 10,000 Bresenham comparisons and 3,000 RGB555 rectangle comparisons matched the reference output. The complete repository could not be cloned in this environment; full source builds, visual review and hardware measurements require CI/emulator verification.
- No FPS improvement or new playable package is claimed before the exact commit's workflows finish.
