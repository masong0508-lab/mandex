# Original DS earned progress and migration — 2026-12-15

This pass used the original production DS ROM from revision
`14ba3fdeb0a9e17f5e06e03ceee665e3339bd5c9`, SHA-256
`25f705e9684384b68ea372674bae7fc753e64944ac0e58bbb82d09c8976081db`.
The ROM is 1,372,224 bytes. All driving used DeSmuME keypad and touch controls;
RAM was read to observe results and timing and was never written.

## Final contract earned from a fresh save

The player opened Contracts, wrapped to the final district, selected
**Summit Residences / Security** (zero-based level 1,613), and enabled
collapsible buildings through Options. No restored progress was required to
select or clear this job.

The public-input route used the sling, available tools, walking, jumping, and
punching to evict all nine landlords. The genuine result was three stars,
71,745 points, three shots, and seven men remaining. Every earlier progress
record still had zero stars. The game wrote its own 8,148-byte native payload
into the 8,192-byte EEPROM area.

An independent emulator process loaded the unchanged battery and displayed
three stars and the 71,745 best score on the final contract card. The entire
8,314-byte DeSmuME battery, including its footer, retained SHA-256
`a605765ff10daf3f01683f607da66841fdd7dc4815bc342640601d4c3e6a7cec`.
The result image captured immediately after victory still had the animated
score counter in motion; the saved record and reloaded card establish the
final score.

## Older 480-contract migration

This separate check deliberately used a **synthetic restored starting
fixture**, not earned play. It represented 1,110 campaign records plus the
older 480 contracts: 1,590 records and an 8,028-byte version-4 payload. Its
valid CRC, varied stars/scores, counters, options, achievement bits, and outfit
were generated independently of the game writer. Fixture battery SHA-256:
`1b0600631293c9fb626f4ede32143981318d90ef66c1670ee78f5bd320829c8d`.

The actual production ROM loaded every old star and score. Two ordinary
option edits, returning the option to its original value, triggered the
current save writer. All old records, counters, settings, achievement bits,
and outfit survived; the 24 appended civic records began empty. The rewritten
payload was 8,148 bytes with 1,614 records. Battery SHA-256:
`821ef95e7196619bc78745118fc87a346ea78cd22899413dd3e126ae489190d1`.

## Rendered gameplay timing

These measurements use the completed ARM9 render counter and independent
DeSmuME refreshes at 59.826 Hz. They are emulator measurements of a real
gameplay route, not title-screen timing or physical-console benchmarks.

| Scope | Completed renders | Refreshes | Rendered rate | Largest render gap |
|---|---:|---:|---:|---:|
| Entire final-contract route | 7,854 | 19,425 | 24.189 FPS | 83.576 ms |
| Busiest solver window | 252 | 721 | 20.910 FPS | 66.861 ms |

The heavy window was selected from windows of at least 720 refreshes by the
largest increase in the cumulative solver-cell counter. It spanned refreshes
3,726–4,447 and processed 224,278 chunk cells. Three landlords remained at both
ends. The whole route processed 4,069,665 chunk cells. These are processed-cell
totals, not peak simultaneous scene occupancy. This evidence does not establish
a 60 FPS heavy-gameplay target.

## Native replay candidate

The replay candidate was also driven through the complete final Security job
from a fresh save. It again earned three stars and 71,745 points in three
shots, and wrote the exact same entire battery hash as the production route.
That candidate ROM had SHA-256
`31eed05482fa6c4828830380e530296b1c965e0dd96bb30db4bb664d5a8fb244`.
It preceded only the replay-entry save flush described below; the recorded
route did not enter replay.

The route completed 7,853 renders over 19,421 refreshes, or 24.191 FPS. The
busiest 721-refresh window again processed 224,278 cells in 252 renders,
20.910 FPS. Its maximum render gap was 66.861 ms, and the whole route's maximum
was 83.576 ms. These differences do not establish a performance improvement;
the heavy window and achieved final progress were unchanged.

The final locally built replay ROM has SHA-256
`343cee0c9d3e4a9f1026a1188241fa1ddd8c8e28e8c791a4a5f3bef6ccba0548`.
Its matching symbol map has SHA-256
`b7c57ce338dab547cf773aa869f3cdc9591899f01b61d537e193bf8da8becf77`.
This exact ROM independently reloaded the final Security battery without
changing it, and repeated the older 480-contract migration with the same
preserved records and rewritten battery hash.

On that final ROM, a fresh public-input starting-level win earned two stars
and 19,010 points. Its 1,107-tick tape reproduced the winning score after
cycling through normal, half, and quarter speed. Gameplay inputs were ignored;
completion, watch-again, and early exit preserved the entire statistics
structure and EEPROM. Float and fixed host tests separately compared every
recorded world snapshot during complete playback at each of the three speeds.
The optional `--replay-touch` route repeated the fresh win using the actual
Replay, Speed, Again, and Exit stylus buttons. It passed the same assertions
and produced the same replay battery as the keypad route.

One real save-boundary issue was found during this check: result-scene rubble
had already added three legitimate counter increments after the win's save.
The replay entry now flushes those pre-existing earned counters before setting
the playback flag. The check compares that flush to the full statistics present
before entry, then requires byte-identical statistics and EEPROM throughout
playback. The earned score remains 19,010; the live post-result scene's later
19,040 display value is not another awarded result.

These are local DS emulator and host results. They do not replace fresh SDK
builds of the integrated revision or physical DS, 3DS, and Dreamcast testing.

## Reproducible baseline and local SDK asset

The matching symbol map was established by rebuilding the entire production
ROM byte for byte with devkitARM GCC 16.1.0 and ndstool 2.3.1, using the exact
CI cel headers. A local SDK install lacked the standard icon. The icon's
4-bpp tiles and RGB15 palette were decoded losslessly from the production
banner into a valid BMP; no replacement artwork was invented or committed.
Repackaging that icon and the existing title reproduced the same complete ROM.

The old build script used locale-dependent `ls` ordering for object files.
The C locale placed `mx.o` before `mx_meta.o`; CI used the reverse order. The
fixed script names the established CI order explicitly: startup, cloth, gfx,
hardware, intro, main, metadata, physics, and sound. Rebuilding the unchanged
production sources with that script also yielded the exact production hash
above. The symbol map is therefore tied to the executable, not estimated from
a merely similar build.

## Repeating the checks

`test/ds_original_progress.py` has `earn`, `reload`, `migrate`, and `replay` modes.
`earn` requires fresh progress; `reload` requires an unchanged earned battery;
`migrate` labels the imported 480-contract fixture explicitly. Each mode writes
its input history, read-only observations, screenshots, result JSON, and
battery into a new output directory. Never overwrite a prior evidence folder.

The reusable C layout probe derives offsets from the actual headers. Supply
the ROM's matching `nm` symbol map and independently establish executable
identity before using those offsets. The fixture and earned batteries are
validation inputs; neither is part of the game's distributed save defaults.
The `replay` mode earns its own fresh result, checks playback controls and the
frozen ending, and compares complete earned statistics and EEPROM bytes.
