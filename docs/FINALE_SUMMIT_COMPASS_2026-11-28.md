# Finale summit navigation — November 28, 2026

The 1,110th level's final mountain sector already requires reaching its summit on foot after evicting the landlords. Previously the last-target compass disappeared after the last eviction even if the summit was still required. This presentation-only feature adds an amber PEAK edge cue for the existing flag at (105,9) cells on DS, 3DS, Dreamcast and web. It keeps the final landlord's pink cue and projection unchanged. On 3DS, the fixed landmark uses the correct wall depth plane rather than the moving actor plane.

The cue uses the existing HUD-safe bounds, disappears when the landmark is visible, and is removed on arrival, game end or no remaining lives. It does not reveal locked content, change movement, grant progress, alter a stage, or modify saves. Existing native objective regression gains summit/last-target priority and stale-cue cases; browser regression executes actual compass painting, camera projection and color for visible/hidden goals.

Base: main fb1db50f8b91cfa6f5ef1c859d9160af32bc2f85. This is independent of the pending browser hotpath PR #89; integrate only after verifying current head and the combined result.

## Integrated continuation
Merged the previously green browser hotpaths from main 2fb037d4c447fbeb2e97503db0754e33676ed93e with the original summit PR using exact nonoverlapping source sections; all browser collision/blast test files retained. The failure panel on every port now says SUMMIT NOT REACHED and REACH FLAG ON FOOT if the landlords are gone but the required summit was missed. Other loss and win text, physics, stage and save rules remain unchanged. Native and browser objective tests cover the additional failure cases.

## Verification reliability
The earlier main A/B job was cancelled during its landlord debris-danger benchmark after roughly the 12-minute limit (run 46198855278). Split the existing independent whole-campaign, joint, rubble and landlord benchmark steps into four jobs with 25-minute budgets, and enable their PR gate when this workflow is edited. Retain all numeric modes, simulation frames, iterations, comparisons and DS-render tests. The whole-world digest and benchmark use MX_NUM_LEVELS (currently 1,110), not the obsolete 660-level description. No bypass or lower coverage. Require every current-head result and main package before delivery.
