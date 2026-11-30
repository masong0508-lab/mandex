# Extended invitation framing

Base: `f0d88cdf094fa845bd66175ccd67a7c6b7bc6408`.

The full optional invitation now runs 852 ticks at the existing 60 Hz simulation clock (14.2 seconds instead of 8.2). The 240-tick lead-in contains a room pan and two conversational portraits; the 120-tick outro contains a farewell portrait and a return to the live standing room.

Portraits reuse the authored heads, with rounded covered shoulders, independent nods/blinks, and a small conversational gesture. The original central 492-tick sequence and close-up artwork are unchanged; existing countdown thresholds shift by exactly 120 ticks. No new framebuffer, platform-specific assets, input bindings, saved fields, or invitation probability changes.

The host checks now cover all caption beats, stationary lead-in, and dismissals during both new framing sections; the renderer checks animated reaction pixels. The browser gate samples the new shots and retains its original close-camera checks at translated timestamps. Existing recording uses the actual countdown.

Verification: source review only in this environment; full compilation, screenshots, browser/emulator playback and artifact availability are pending the exact revision's CI. No hardware FPS claim.
