# Dispatch relay and contact mastery expansion

Base: a1d4fec92451cf53a013071c684454511bc1a6b8.

Eight added fourth sectors expand the ten-chapter story to 34 routes, while retaining all original 26 routes and 5,000 contact IDs. Each dispatch relay uses three elevated signal hoops with deterministic heights and positions. The player must actually jump into their activation zones; walking past or finishing prematurely does not count. The terminal checks all three. Gate-free relay routes bypass the old structural gate drawing and share the existing 60 Hz jumping physics and framebuffer. New chapter names, signal art and completion dialogue are included.

Every contact assignment has an optional bonus hoop, tracked separately with a 625-byte mastery bitmap. Mastery is earned only after ordinary mission completion; cleared jobs remain replayable and cannot pay twice. The original 625-byte completion bitmap, job IDs, mandatory objective layouts and story independence are preserved. Progress is still session-only. No music changes or extra active map buffer.

The new host campaign test plays all 34 routes, and mastery test checks ordinary completion, replay upgrade, duplicate protection and reset. A framebuffer test checks real signal activation. Exact-revision CI remains pending.
