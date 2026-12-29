# A continuous destruction campaign

## Intent and authorization

The user asks to continue making the sequel a complete game with a repeating
3D mission / 250 levels / 3D mission structure on every existing sequel port.
The supplied construction reference remains the gameplay target: layered
buildings, finite physical wreckage, furnished interiors and reactive people.
This is implementation of that explicit request; routine design choices below
do not require another permission round.

## Route

Keep all six named 3D missions and all 1,001 existing numbered properties:

1. Midnight Salvage, then properties 1–250.
2. Dawn Express, then properties 251–500.
3. Foundry Chimes, then properties 501–750.
4. Domino Docks, then properties 751–1,000.
5. Glass Arcade, then the final property 1,001.
6. Rush Hour, then a campaign ending and access back to free play.

Each property counts once, after its complete five/six-section route and its
actual support/permit objectives. Moving between properties is automatic at
the right gate. A mission briefing replaces the next property at a boundary.
Every 3D campaign launch uses the existing production yard builder and physical
objectives. Freeplay clears cannot advance the campaign.

## Approach

Add an appended shared-C campaign controller, used by browser WebAssembly and
all native adapters. Reusing the old chapter counters would entangle the
original ten chapters with generated properties. Independent JavaScript and
native schedules would risk divergent gates. A single ordered cursor covers
1,007 encounters: mission cursors 0,251,502,753,1004,1006 and completion1007.

The old story, optional contacts, town permits and arcade checkpoint stay
independent and accessible. Old arcade/town saves do not prove completion of
the new property campaign, and are retained unchanged. Existing observed state
offsets and all content IDs stay fixed. A new campaign entry and clear current
objective/range, retry, leave and resume actions make the route discoverable.

## Persistence and transitions

A versioned16-byte core checkpoint stores validated cursor and earned cart
load with a checksum. Browser storage uses a new key and supports unavailable
storage without preventing play. Native ports use compact A/B save slots with
readback validation where platform storage is available; failure is visible
and leaves the session playable. Native saves must not overwrite the original
game's saves. Unknown existing records after a read failure must not be replaced.
An explicit Retry Save action at hub dispatch re-reads and reconciles records
while the encounter is suspended; failed final completion can still be saved.
There are no automatic retry writes on idle frames. Save progress on the first verified objective completion before
the player presses Continue or exits. Aborting an unfinished job awards nothing.
Reload resumes the next uncompleted encounter. Retry rebuilds the current
encounter without erasing completed progress. Held inputs cannot cross a mode
transition. A missing WebGL renderer leaves the mission pending.

## Hub steering (user follow-up)

Remove the redundant top3D-level shortcut. The hub is the social/open-world
destination and selection space. Use at the market's starting sign enters a
distinct free-roaming3D hub built with the existing Nightcity construction.
The physical dispatcher at(0,-10), reach3.5metres, opens campaign continuation,
original story, practice jobs and district streets. The explicit district API
preserves independent progress and respects the old district locks. The existing six-job chooser is reached from
Practice, not a parallel top-level button. Nearby visible residents can be
approached for short contextual dialogue; the houses/interiors remain walkable
and physical. Browser T/touchUse and native Y provide context interaction.
Campaign exit/abort and completed ending return to the hub; successful3D
Continue enters the next property block. Hub destruction never credits a job.
Native memory must not double the large Yard; rebuilding the hub between
missions is an explicit first-pass limit, not persistent-world save support.

## Limits and verification

This pass changes campaign flow, saves and presentation, not the physics
budgets. Preserve the layered candidate and its existing heavy-DS performance
limitation; do not claim a60FPS or200FPS result or silently weaken tests.
Verify boundary ordering, final-section credit, idempotence, replay isolation,
save corruption/truncation/failure, resume, input blocking, real opening
completion and ending. Build browser, DS/DSi,3DS and Dreamcast and review the
current head. Main cannot receive unresolved failing/incomplete changes.
