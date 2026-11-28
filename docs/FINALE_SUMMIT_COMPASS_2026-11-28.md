# Finale summit navigation — November 28, 2026

The 1,110th level's final mountain sector already requires reaching its summit on foot after evicting the landlords. Previously the last-target compass disappeared after the last eviction even if the summit was still required. This presentation-only feature adds an amber PEAK edge cue for the existing flag at (105,9) cells on DS, 3DS, Dreamcast and web. It keeps the final landlord's pink cue and projection unchanged. On 3DS, the fixed landmark uses the correct wall depth plane rather than the moving actor plane.

The cue uses the existing HUD-safe bounds, disappears when the landmark is visible, and is removed on arrival, game end or no remaining lives. It does not reveal locked content, change movement, grant progress, alter a stage, or modify saves. Existing native objective regression gains summit/last-target priority and stale-cue cases; browser regression executes actual compass painting, camera projection and color for visible/hidden goals.

Base: main fb1db50f8b91cfa6f5ef1c859d9160af32bc2f85. This is independent of the pending browser hotpath PR #89; integrate only after verifying current head and the combined result.
