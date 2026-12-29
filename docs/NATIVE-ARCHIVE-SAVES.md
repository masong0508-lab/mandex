# Recover PR 58 or PR 59 native progress

Use this on a computer **before the first save in the new game** if you know you played the PR 58 or PR 59 build on DS, 3DS or Dreamcast. Back up the original cartridge save or both journal slots and any current progress. Work on copies. A normal upgrade keeps campaign indices, and a subsequent save can make the original contract records indistinguishable from Trial records.

With Python 3 installed, extract the all-port ZIP and run the converter from that folder. In the source checkout, the script is under `tools/`. Create a separate output directory first. Use the archive build you actually played for `--source`. The script checks the layout and checksums for that choice. The two formats have no build identifier.

| Platform | Example command | Install the converted output |
| --- | --- | --- |
| Nintendo DS | `python3 convert_archive_save.py --source pr58 backup/mandex.sav converted/mandex.sav` | Import the 8,192-byte output as the game’s raw EEPROM save using your emulator or flashcart’s save manager. |
| Nintendo 3DS | `python3 convert_archive_save.py --source pr59 backup/progress-a.sav converted/progress-a.sav` | Place each converted slot under its original name in `sdmc:/3ds/mandex/`. |
| Dreamcast | `python3 convert_archive_save.py --source pr58 backup/MANDEX_A converted/MANDEX_A` | Use a VMU manager to import each converted file under its original name on the VMU in slot A1. Allow 16 blocks per file. |

- **DS** accepts an exact MXS1 payload (496 or 736 bytes) or an 8,192-byte raw cartridge dump. The current 504-contract payload occupies bytes 0–8147 of the output. In a full dump, bytes from offset 8148 onward stay in place. Keep your backup for the original contents of the expanded area. Export raw battery-save data from emulator-specific containers first.
- **3DS and Dreamcast** use alternating A/B slots. Convert each available slot from the same archive and restore its original name. The converter preserves each generation, and the game selects the newest valid record, including across a generation wrap. If one slot fails validation, install the valid converted slot alone into an empty save location on a backed-up SD card or VMU. A 3DS output is an 8,160-byte journal. Dreamcast requires the extracted named `MANDEX_A` or `MANDEX_B` file with its original zero padding. The converted VMU file occupies 8,192 bytes. Extract named files from whole memory-card images before conversion.
- **Progress** includes story records 0–59, achievements, counters, outfit, options and both stars and best scores for the recovered contracts. PR 58 records 60–83 go to 1110–1133. PR 59 records 60–131 go to 1134–1205. The other contracts and the Trials start empty in this standalone save. The converter creates a new file and refuses an existing output. Keep separate backups when switching between recovered and current playthroughs.
- **Browser** uses JSON. Choose **Import PR 58 Save** in the browser’s Contracts directory for a known PR 58 JSON export. Browser PR 59 stars migrate from their dedicated contracts field. These browser paths run inside the game.
