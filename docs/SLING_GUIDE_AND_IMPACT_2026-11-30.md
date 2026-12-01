# Sling guide, impact art and HUD-safe navigation
Base: ee6ef53358a5fbf3f6c42bbd7c46505e0766a7b0

The original game now keeps the larger Dreamcast and 3DS objective markers inside their usable playfield using size-aware native insets. The original browser skips its full-size locator on too-small viewports. DS retains its established marker geometry.

The sequel's neutral-input sling preview shares launch speed, platform bounds and gravity ticks with actual movement. A teal diamond marks a predicted roof landing; a peach cross marks a miss. Steering can change the predicted result. The preview is bounded to 64 simulation ticks and 17 points, with no persistent allocation. Host tests compare all 36 charge values against actual releases. The impact effect is latched to real damage and world coordinates, with bounded deterministic masonry or metal debris. Missed punches cannot start an impact effect. The 14.2-second cinematic timeline and existing campaign remain untouched.

Local browser production-source edge helper: 960 viewport/target combinations passed. New host and raster tests are registered in the existing gates. Full compilation, visual review, console emulator playback, physical-device performance and new packages remain pending CI.
