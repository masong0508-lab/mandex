# Content expansion: blueprint districts and contract soundtrack

Base: 195e5d5e980b65cbd46126fe8647b139cb7bf929.

Browser: 48 additional playable/editable blueprint levels (12 authored district recipes with four material/structural variants), 66 total. Only the selected 120x60 grid is instantiated; no extra live world, textures, save fields or physics pools. The existing 1,110 numbered campaign levels and 96 contracts remain unchanged on all platforms. Local production-source checks verified 48 distinct maps, 26356 occupied cells, valid codec/tenant supports and five-cell clearance. Expanded raw maps represent 345,600 cell bytes; packed JSON is 59560 bytes.

Original soundtrack: three new 16-bar compositions, Harbor Heel, Gantry Groove and Last Train Lanterns, route to the 72 district contracts. Existing six masters and their routes are unchanged. Generated locally from the production renderer: 4420348 bytes of 16-bit PCM WAV (100.23 seconds), with manifest digests. The ROM packaging workflow generates the files in its existing audio step. Browser only; console music is unchanged. The same lazy one-track loading and standalone synth fallback remain. Local production-source routing assertions and complete HTML syntax check passed.

This is actual optional audio and playable content, not padded ROMs. Compressed ZIP growth and complete gameplay/build verification are pending CI. Per-layout solvability and physical hardware speed are not claimed.
