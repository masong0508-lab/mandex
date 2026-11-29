# Native drawing and replay polish

## 3DS tile colors

The 3DS builds 3×3 and 4×4 tiles once per zoom and art style. Each texel holds one alpha byte and four three-byte BGR colors for brightness 256, 204, 115 and 92. These are the intact and cracked tones for the front and stereo back faces. Other brightness values use the original integer scaling from the cached full-brightness channels. Glass uses the original destination blend, including the distinction between opaque saturation and partial-alpha composition.

| Tile cache measurement | Before | After |
| --- | ---: | ---: |
| Static texel payload | 69,120 bytes | 35,100 bytes |
| Runtime channel multiplications for 64 texels at production tones | 192 | 0 |
| Runtime channel multiplications for 80 texels at other tones | 240 | 240 |
| Runtime channel multiplications across both stereo eyes and the lower screen in the fixture | 60,876 | 0 |

The payload saves 34,020 bytes. Options still rebuilds both zooms when switching art styles. The host fixture uses all four cached tones across 20,292 nontransparent texels per scene.

## Standing tiles and menus

DS and 3DS standing-cell scans account for the core’s three-cell displacement along either axis while wobble is active. The 3DS scan includes an extra column and row at its right and bottom edges to account for floating-point rounding at the exclusive bounds. Both use their original scan bounds while wobble is inactive and retain row-major paint order when it is active. Framebuffer comparisons against full-grid scans matched all 16 DS cases and 30 3DS cases. The reference edge tiles contributed 104 DS pixels and 162 3DS pixels across two zooms per platform.

DS pause Options, 3DS Options and the 3DS Contracts card with its footer each now draw zero lower worlds per covered frame. Each used to draw one. The host probes compare the full lower-screen pixel bytes in each state and also exercise returning from Options.

## Results and retry

DS sets its transient record flag at the win transition, before recording the score. A first qualifying record or an improvement shows `NEW BEST!`. A tie or a lower replay leaves it hidden. The test also changes the score after the transition and checks that the label stays tied to the recorded result.

Dreamcast level loads and district transitions share one particle reset. Retry clears all 256 particle entries and resets the allocation cursors. The first new particle immediately takes slot zero after either transition. Achievement notices keep their current timer and queue.

## Verification

Run `sh test/run_native_polish_tests.sh` from the repository. The 3DS tile probe compares all bytes of 584,064 guarded cases spanning eight materials, four variants, three damage levels, two art styles, two zooms, nine brightness values and clipping on all four edges. It also compares both stereo eyes and the lower framebuffer in the same scene against the original per-texel scaling rasterizer. The host measurements are deterministic work and storage counts.
