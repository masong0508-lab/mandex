# Browser walking and explosion hot paths — 2026-11-28

Based on main fb1db50f8b91cfa6f5ef1c859d9160af32bc2f85, including the independently green native sprite and rubble passes. This pass extends native-style optimization to the standalone mobile/browser game.

- Stationary walking hitboxes floor the eight sample coordinates once, skip duplicate columns, and directly test row-major cells. Keep exact real-valued rubble samples, absent-grid behavior, and solid ground beyond horizontal bounds. No per-call scratch arrays.
- Radial walk recovery computes each direction only on the first ring, keeping the exact first-clear candidate and original movement state.
- Walking punches/stomps clip stationary hit rectangles and reject distant rubble chunks by a conservative axis check before the original exact distance. Material damage, parries, target order, rubble contacts and lift behavior are unchanged.
- Explosion tile scans clip the world bounds; every in-world distance, power calculation, damage order and wallpaper effect stays identical. No extra persistent buffers or changed level/save data.
- Production-source differential test compares 14,175 stationary queries over three world widths and three patterns, radial recovery including sealed scenes, edge/interior strikes with actual rubble/parry/target effects, and 48 explosions with full grid/HP/paper/event parity. It also checks fewer coordinate floors, trig calls and hypot calls. Existing trial and memory harnesses now expose their actual grid; their original assertions remain.
- Require current-head host/browser regressions, applicable console builds and complete main ROM packaging. Hardware and mobile frame-rate gains remain unmeasured.
