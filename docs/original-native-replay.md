# Original Mandex native replay

The original DS, 3DS, and Dreamcast games automatically retain a short clip of
the current attempt. On a win or loss, choose **X Replay**. On DS and 3DS, the
replay label also accepts a tap.
Release any result-body grabs first. Continue/Menu and held body controls
retain priority when pressed together with Replay.

During playback, **X** cycles normal, half, and quarter speed; **B** returns to
level selection. The handhelds also have **Speed** and **Exit** touch buttons.
After the clip finishes, **X Again** watches the same clip from the beginning.
Gameplay, restart, pause, music, and tool controls are inactive while watching.
The original result-body controls remain available outside replay.

## Limits and progress

There is one temporary clip, kept only in memory. Selecting or restarting a
stage replaces it; shutting the game down loses it. A clip contains at most
3,600 fixed simulation ticks (nominally one minute) and 8,192 ordered entries.
The entry limit can be reached earlier during unusually frequent input.

A full tape stops recording while the actual game continues. The results
screen explicitly offers **Replay First 60s** or **Replay Clip (Full)**, and
playback ends with **Clip Limit Reached**. Commands after the last complete
recorded tick are discarded, so a clip cannot end halfway through an input
transaction. An empty tape has no Replay action.

Watching a clip awards no stars, scores, counters, achievements, or outfits.
Entry first flushes any pending counters already earned by the real run's
result-scene rubble. Once playback starts, it does not reset the earned
run's statistics or write a save. Those gates
also apply to playback completion, unexpected retry calls, and exit. The
native save format and its 1,614 progress records are unchanged. The DS payload
uses 8,148 of 8,192 EEPROM bytes; the transient replay consumes none of the
remaining 44 bytes.

## Implementation

`core/mx_replay.h` owns a fixed 96 KiB entry array plus small metadata. Each
12-byte entry is either a public gameplay command, a settings change, or an
original simulation step. There are no heap allocations or serialized tapes.

Recording begins after a fresh level load and frontend configuration. The
initial level/contract, physics settings, valve state, and core RNG state are
retained. Pull, drag, valve, power, launch, dive, walking, and quit commands
retain their original order relative to every fixed step. Core-internal
calls are not intercepted twice. DS adaptive quality changes, including
wobble resets, occupy their original positions in the stream.

Playback rebuilds the initial world and applies those commands and steps.
Half and quarter speed schedule fewer original ticks; they never enlarge or
shrink the recorded timestep. Live input and DS quality adaptation cannot
replace recorded inputs or settings. A finished clip stays frozen until the
player repeats it or exits.
The final replay tick is the outcome that earned the saved score. Existing
result-scene rubble can continue adding to the live display afterward; those
later visual-scene points are not a second awarded score or part of the clip.

The shared frontend binding also blocks `mx_meta_level_start`, event credit,
win credit, and the achievement eligibility poll. Each platform's save writer
has its own playback gate. Cosmetic particles and audio remain frontend
effects: this is a gameplay replay, not a stored video or cross-engine file.
The original browser has its own replay implementation. Player-facing sequel
replay remains a separate objective.

## Verification

Run `sh test/run_replay_tests.sh` for float and fixed builds. The regression
compares every recorded world snapshot against playback at all three speeds,
including command order, the initial RNG, direct valve changes, adaptive
settings, complete ticks at capacity, duration limits, and frozen endings.

`sh test/run_native_polish_tests.sh` also runs the real DS, 3DS, and Dreamcast
frontend entry/exit and save guards. Its fixture starts with earned records
and an eligible but unclaimed achievement; completion, retry, and early exit
must preserve the complete statistics structure and packed save bytes.

For an actual DS ROM, build with `MX_DS_SYMBOLS=/absolute/path/arm9.sym`,
then run the public-input emulator check:

```sh
python test/ds_original_progress.py --mode replay \
  --rom /absolute/path/mandex.nds \
  --symbols /absolute/path/arm9.sym \
  --output /absolute/path/new-replay-evidence
```

It plays a fresh starting-level attempt, requires a genuine win, watches its
recording at all three speeds, tests ignored gameplay controls, repeats and
exits early, and verifies that the earned EEPROM is unchanged during playback.
Entry's flush must match the counters present before replay, and the complete
statistics structure must remain unchanged. It drives only
keypad and touch APIs; matching symbols are used for read-only observations.
This checks the emulator execution of the built ROM. Physical-console testing
is a separate validation step.

Add `--replay-touch` and use a new output directory to exercise the actual
Replay, Speed, Again, and Exit stylus buttons. The default route uses X/B;
both routes retain the same earned-score, complete-statistics, and EEPROM
assertions.
