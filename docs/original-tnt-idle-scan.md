# Original Mandex: idle moving-TNT scan reduction

## Change

Detached rubble with unarmed TNT no longer traverses every voxel merely to
confirm that no fuse is burning. The impact decision still runs first, so an
actual collision can start its fuse during the same tick. Armed charges keep
the existing per-voxel countdown, explosion order and warning feedback.

A charge destroyed by a punch, flight collision, falling rubble or forced
settling marks its owning body dirty. The next TNT update performs the complete
scan and retires the final destroyed charge immediately. Recomputing a compacted
or newly allocated body establishes fresh flags. This prevents an idle shortcut
from leaving stale TNT state behind.

The browser mirrors these rules. DS/DSi, 3DS and Dreamcast use the shared C core.
The native dirty byte occupies existing MxChunk padding: the cell array remains
at byte 124, each MxCell remains 24 bytes, and a 512-cell chunk remains 12,412 bytes.
There is no new pool, heap allocation or save-format change.

## Verification

`sh test/run_tnt_idle_scan_tests.sh` runs exact-state differential cases against
the e306c33 countdown loop using the actual production functions. It covers
unarmed bodies, moderate/hard impacts, independent fuses, blast ignition,
charge destruction, repeated destruction, expired fuses, invalid impact
indices, compaction/recomputation, inactive native slots and reused bodies.

Each configuration exercises 480 transitions. The 16-body fixture contains 512
voxels per body and runs 120 idle ticks. The old updater makes 983,040 cell
visits; the new updater makes 0. In the mixed 16-body workload, total visits fall
from 1,394,188 to 206,672 while full native state, or browser cells/effects/queue,
remain equal. The 48-body native configuration is exercised as well.

Negative controls verify that the gate detects both continued idle scanning
and omission of destruction invalidation. Existing mobile-TNT, recovery-physics
and original replay regressions also pass in both native numeric modes and in
the browser. Replay still restores the same earned progress and save state.

These are bounded physics-work measurements. They do not establish a console
FPS improvement or satisfy the outstanding 60 FPS performance goal. Real moving
rubble retains all collision checks and lit TNT retains every countdown tick.
