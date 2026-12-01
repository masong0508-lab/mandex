# Gastronomical Horrors: ten-chapter campaign and contact directory

Base: 240e628fb4b34892e0928b6b6e2d9a230587ad0c.

The campaign now has ten numbered playable route milestones. The bespoke market and wharf are chapters 1 and 2. Cold Storage, Glassworks, Rail Kitchen, Floodworks, Furnace District, Roof Gardens, Tower Quarter and Grand Banquet are initial chapter routes with ten district art families, distinct authored layout choices, story contacts, objectives and dialogue. Completing a campaign route unlocks the next. These new routes are the first playable campaign framework, not eight fully elaborated handcrafted stories. After Hours remains optional and unchanged.

There are 5000 additional independently selectable generated contacts (50 first names × 100 distinct surnames), each offering one replayable job. Ten districts × 500 layouts use mixed-radix indexing; every ID has a distinct theme/geometry tuple, with five modes, two variable-strength gates, two or three tags, and a reachable catwalk. The directory supports single selection, accelerated movement, district jump, cancel and accept. One active layout, 625 bytes of completion bits, no extra framebuffer, no new music. Existing state prefixes and campaign routes are preserved. Sequel progress remains session-only as before.

Regression coverage includes exhaustive catalog geometry/name uniqueness, actual sequential completion of all ten campaign milestones, actual input routes for all ten districts/five job modes, duplicate reward protection, selector wrap, browser job playthrough and framebuffer differences. The shared C core supplies DS, 3DS, Dreamcast and browser. Actual full builds and rendered playthroughs are pending exact-revision CI; do not infer hardware FPS or hand-authored 5000 stories.
