# Lantern Wharf: sequel chapter expansion

A new 896-pixel shared district, unlocked after the existing market rooftop objective. It has two three-hit barriers, a reachable elevated catwalk, two independent cargo tags, a foreman and a gated ferry completion. Returning through the market door preserves session progress; restart clears it. No existing market/bath route, invitation timing, controls or observed state offsets were removed.

New harbor art: animated water, four freighters with cranes, cargo crates, two damageable freight gates, dock office, catwalk, stamped tags and a lighthouse with a moving beam on completion. Invisible scenery is clipped using the existing primitive helpers; the shared 256x192 framebuffer is unchanged. Impact debris now remembers the actual world X, so breaking the first gate cannot relocate the effect to the next barrier.

Tests: the host route uses ordinary input to exercise the locked entrance, both gates, catwalk, repeat-tag handling, incomplete signal, completion, return, re-entry and restart; the raster gate checks the completion light. Browser playback is extended through the new district. DS/3DS/Dreamcast share the C runtime and normal build workflow. Exact revision compilation, renderer review, hardware measurements and complete package availability are pending CI.
