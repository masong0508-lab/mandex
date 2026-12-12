"""Cross-check the DS demo's ARM7 clock against independent DeSmuME refreshes.

Use a Landlord HQ ROM built with MX_FPS_DEMO_LEVEL=39 and its ARM9 nm file.
One emulator cycle is one display refresh. Read the game's render counter
at the end of each refresh without changing the simulation or its inputs.
"""
import argparse
import os
from pathlib import Path

from desmume.emulator import DeSmuME

ALIVE = 0x027FF006  # MX_IPC_ADDR + offsetof(MxIpc, alive) in ds/bare/nds.h
HZ = 59.826


def measure(rom, symbols):
    frame = int(next(line.split()[0] for line in symbols.read_text().splitlines()
                     if line.endswith(" b frame")), 16)
    emu = DeSmuME()
    try:
        emu.open(str(rom))
        previous = None
        milestones = {}
        for refresh in range(1, 3601):
            emu.cycle(with_joystick=False)
            # The main loop increments frame at entry, after the last present.
            done = emu.memory.read(frame, frame, 4, False) - 1
            if done < 1:
                continue
            now = emu.memory.read(ALIVE, ALIVE, 2, False)
            if previous is not None and ((now - previous) & 0xffff) != 1:
                raise AssertionError(f"ARM7 clock {previous} -> {now} at refresh {refresh}, "
                                     f"after {done} renders")
            previous = now
            if done in (1, 180, 600):
                milestones.setdefault(done, refresh)
            if done == 600:
                break
        if len(milestones) != 3:
            raise AssertionError(f"Landlord HQ demo failed to progress: {milestones}")
        # The demo launches on frame 180. No wall time, host CPU or HUD samples.
        elapsed = milestones[600] - milestones[180]
        fps = 420 * HZ / elapsed
        print(f"DS_HQ_CLOCK_PASS checked_refreshes={milestones[600] - milestones[1]} "
              f"post_launch_renders=420 refreshes={elapsed} fps={fps:.2f} "
              f"ms_per_render={1000 / fps:.2f}")
    finally:
        emu.destroy()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("symbols", type=Path)
    args = parser.parse_args()
    os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
    os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
    measure(args.rom, args.symbols)
