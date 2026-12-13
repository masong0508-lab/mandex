"""Count completed DS market page flips independently of simulation steps.

Build with make -C sequel/ds and run arm-none-eabi-nm -n on build/arm9.elf.
Pass the matching .nds image and nm output to this script with py-desmume.
"""
import argparse
import os
from pathlib import Path

from desmume.emulator import DeSmuME

HZ = 59.826
BG3CNT = 0x0400000E
PAGE = 0x0800
ALIVE = 0x027FF006  # MxIpc.alive, written by the ARM7 input poll
RIGHT, LEFT, JUMP, PUNCH = 16, 32, 1, 2


def measure(rom, symbols):
    addresses = {}
    for line in symbols.read_text().splitlines():
        fields = line.split()
        if len(fields) == 3:
            addresses[fields[2]] = int(fields[0], 16)
    emu = DeSmuME()
    steps = 0

    def count_step(address, size):
        nonlocal steps
        steps += 1

    try:
        emu.open(str(rom))
        mem = emu.memory
        mem.register_exec(addresses["gh_step"], count_step)
        last_page = None
        last_poll = None
        state = addresses["state"]  # First two fields of GhState are x and y.
        for label, duration in [("warmup", 60), ("stationary", 360), ("moving", 600)]:
            start = steps
            flips = 0
            xs, ys = set(), set()
            for tick in range(duration):
                keys = 0
                if label == "moving":
                    refresh = 421 + tick
                    keys = RIGHT if refresh % 240 < 160 else LEFT
                    if refresh % 60 < 12:
                        keys |= JUMP
                    if refresh % 45 < 6:
                        keys |= PUNCH
                emu.input.keypad_update(keys)
                emu.cycle(with_joystick=False)
                poll = mem.read(ALIVE, ALIVE, 2, False)
                if last_poll is not None and ((poll - last_poll) & 0xffff) != 1:
                    raise AssertionError(f"Input poll {last_poll} -> {poll} in {label} at refresh {tick}")
                last_poll = poll
                if label == "moving":
                    xs.add(mem.read(state, state, 4, True))
                    ys.add(mem.read(state+4, state+4, 4, True))
                page = mem.read(BG3CNT, BG3CNT, 2, False) & PAGE
                if last_page is not None and page != last_page:
                    flips += 1
                last_page = page
            if label == "warmup":
                continue
            if label == "moving" and (len(xs) < 20 or len(ys) < 5):
                raise AssertionError(f"Walk and jump inputs reached only {len(xs)} x and {len(ys)} y positions")
            if not flips or steps == start:
                raise AssertionError(f"No display or simulation progress in {label}")
            print(f"GH_MARKET_CLOCK {label} refreshes={duration} flips={flips} "
                  f"fps={flips * HZ / duration:.2f} steps={steps-start} "
                  f"steps_per_second={(steps-start) * HZ / duration:.2f}")
    finally:
        emu.destroy()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("symbols", type=Path)
    options = parser.parse_args()
    os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
    os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
    measure(options.rom, options.symbols)
