# Built-in contract expansion: 288 new demolition jobs

Base: b4b7e921e7d569fa984782a6e19fcdd6da31801f.

The original game now has 384 contracts across 92 selector groups, preserving all 96 recovered IDs (1110–1205) and all 1,110 numbered campaign levels. Appended playable IDs 1206–1493 use 12 district themes, six architectural plans and four tactical variants. They include multi-floor accessible rooms, normal/throwing/sprinter/bat/shield opponents, rubber banking strips, charged foundations, reinforced walls, walking-enabled jobs and existing gadget bonuses. No soundtrack assets were added.

Local execution of the production browser world builders generated all 384 layouts and verified all 288 new maps for distinct geometry, five-cell target clearance, solid supporting floors and the existing material-span support flood. Added maps contain 2,073,600 uncompressed material-cell bytes, 173,254 occupied cells, 1,608 targets and 1,792 rooms. The packed C header grows from 27,706 to 121,173 source bytes; this is deliberately compressed recipe data, not a claim of 2 MB additional ROM size. Only the active map is expanded into the existing grid.

The shared native v4 save expands to 7,548 bytes, inside the 8,192-byte EEPROM. 3DS/Dreamcast journal is 7,560 bytes; Dreamcast slots occupy 15 VMU blocks. Tests retain the frozen 96 archive snapshots, exercise prior 1,206-record journal migration, check all 92 groups, compare the new map catalog against the original campaign and load every new contract through the native core. Browser UI tests retain all 96 recovered public selections per orientation and sample the new directory boundaries. Full CI and physical-device measurements remain pending.
