"""Check a production DS ROM's EEPROM across two independent DeSmuME boots."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zlib


def change_option():
    from desmume.controls import Keys, keymask
    from desmume.emulator import DeSmuME

    emu = DeSmuME()

    def hold(mask, frames):
        emu.input.keypad_update(mask)
        for _ in range(frames):
            emu.cycle(with_joystick=False)

    try:
        emu.open("probe.nds")
        hold(0, 100)
        # Options, toggle building collapse, back to title (writes progress).
        for key in (Keys.KEY_X, Keys.KEY_A, Keys.KEY_B):
            hold(keymask(key), 12)
            hold(0, 12)
        hold(0, 60)
    finally:
        emu.destroy()


def check(rom):
    with tempfile.TemporaryDirectory() as tmp:
        home = Path(tmp)
        config = home / ".config"
        (config / "desmume").mkdir(parents=True)
        shutil.copyfile(rom, home / "probe.nds")
        env = dict(os.environ, HOME=tmp, XDG_CONFIG_HOME=str(config),
                   SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        # A fresh process on boot two has to load the first toggle from disk
        # to turn it back off. Ignore DeSmuME's footer after the 8 KiB chip.
        for boot, expected in enumerate((1, 0), 1):
            subprocess.run([sys.executable, str(Path(__file__).resolve()), "--boot"],
                           cwd=tmp, env=env, check=True, timeout=60)
            data = (config / "desmume" / "probe.dsv").read_bytes()[:8192]
            if len(data) != 8192 or data[:5] != b"MXS1\x04":
                raise AssertionError(f"Boot {boot} missing v4 record, header {data[:7].hex()}")
            records = int.from_bytes(data[5:7], "little")
            # v4 stores one star byte and one 32-bit score per entry.
            size = 78 + 5 * records
            if not records or size > len(data):
                raise AssertionError(f"Invalid save size {size}")
            record = data[:size]
            if zlib.crc32(record[:-4]) != int.from_bytes(record[-4:], "little"):
                raise AssertionError(f"Boot {boot} EEPROM checksum mismatch")
            if (record[-6] & 1) != expected:
                raise AssertionError(f"Boot {boot} did not retain the previous option")
            if data[size:] != b"\xff" * (8192 - size):
                raise AssertionError(f"Boot {boot} modified bytes after the record")
        print(f"DS_EEPROM_PASS two boots, {records} records, {size} bytes, both checksums valid")


if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] == "--boot":
        change_option()
    elif len(sys.argv) == 2:
        check(Path(sys.argv[1]))
    else:
        raise SystemExit("Usage: python3 test/ds_eeprom.py mandex.nds")
