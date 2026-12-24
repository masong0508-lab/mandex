"""Exercise the packaged game with real DS input under headless DeSmuME.

Run after make -C sequel/ds with py-desmume installed. The ARM9 ELF or its
state symbol supplies a read-only observation point. All actions use buttons
or the DS touch panel.
"""
import argparse
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from shutil import copyfile

from desmume.controls import Keys, keymask
from desmume.emulator import DeSmuME


DS = Path(__file__).resolve().parents[1]
ALIVE = 0x027FF006  # MxIpc.alive
BG3CNT, PAGE = 0x0400000E, 0x0800
DS_HZ = 59.826
# The ARM9 int and pointer fields in the public GhState through its dialogue.
FIELDS = ("x y vx vy camera area frame facing mode grounded shutter_hits brick_hits "
          "visits won bath_complete charge punch_ticks message_ticks bath_bare kiss_ticks "
          "bench_ticks bench_seen message").split()


def play(rom, state):
    emu = DeSmuME()
    emu.open(str(rom))
    a, b, x = [keymask(k) for k in (Keys.KEY_A, Keys.KEY_B, Keys.KEY_X)]
    right, left = keymask(Keys.KEY_RIGHT), keymask(Keys.KEY_LEFT)

    def value(field):
        address = state + FIELDS.index(field) * 4
        return emu.memory.read(address, address, 4, True)

    last_poll = None
    refreshes = bench_refreshes = flips = 0

    def advance(keys, frames):
        nonlocal last_poll, refreshes, bench_refreshes, flips
        emu.input.keypad_update(keys)
        for _ in range(frames):
            bench = value("bench_ticks") > 0
            if bench:
                before = emu.memory.read(BG3CNT, BG3CNT, 2, False)
            emu.cycle(with_joystick=False)
            # A page can flip even when its DMA has starved the input
            # poll. Require a new controller snapshot on every refresh.
            refreshes += 1
            poll = emu.memory.read(ALIVE, ALIVE, 2, False)
            if last_poll is not None and ((poll - last_poll) & 0xffff) != 1:
                raise AssertionError(f"ARM7 poll {last_poll} -> {poll} at refresh {refreshes}, "
                                     f"area {value('area')}, bench {value('bench_ticks')}")
            last_poll = poll
            if bench:
                after = emu.memory.read(BG3CNT, BG3CNT, 2, False)
                bench_refreshes += 1
                flips += int(bool((before ^ after) & PAGE))

    def tap(keys):
        advance(keys, 8)
        advance(0, 8)

    def walk(target):
        for _ in range(350):
            position = value("x")
            if abs(position - target) <= 3:
                advance(0, 3)
                return
            advance(right if target > position else left, 1)
        raise AssertionError(f"Walk stopped at {position} on the way to {target}")

    def punch_wall(field):
        assert value(field) == 0, f"{field} damaged before first input: {value(field)}"
        for hits in range(1, 4):
            tap(b)
            assert value(field) == hits, f"{field} expected {hits}, got {value(field)}"

    try:
        advance(0, 100)
        assert (value("x"), value("y")) == (32, 159)
        start = value("frame")
        advance(0, 120)
        elapsed = value("frame") - start
        # DS display refresh is 59.826 Hz. Sampling the running ARM9 can
        # catch either side of a two-tick render, so allow two ticks of jitter.
        assert 118 <= elapsed <= 122, f"{elapsed} simulation ticks in 120 VBlanks"
        walk(78)
        tap(x)
        assert value("visits") == 1
        advance(a, 6)
        assert value("y") < 159
        advance(0, 70)
        emu.input.touch_set_pos(190, 60)
        advance(0, 20)
        emu.input.touch_release()
        advance(0, 5)
        assert value("x") > 90

        walk(227)
        tap(x)
        assert value("area") == 1
        walk(192)
        punch_wall("brick_hits")
        walk(343)
        tap(x)
        advance(0, 100)
        assert value("bath_complete") and value("y") == 95

        # Native profiles retain the earned eel visit across Restart, as
        # checked by handheld/profile_adapter_test.c. The active scene and
        # actor position must still return to the market entrance.
        assert value("visits") == 1, "Missing earned eel visit before Restart"
        tap(keymask(Keys.KEY_START) | keymask(Keys.KEY_SELECT))
        restarted = (value("area"), value("visits"), value("x"))
        assert restarted == (0, 1, 32), (
            "Restart must reset area/position and preserve the earned eel visit", restarted)
        print(f"DS Restart profile passed: area={restarted[0]}, visits={restarted[1]}, x={restarted[2]}.")
        walk(345)
        punch_wall("shutter_hits")
        walk(397)
        tap(x)
        advance(0, 60)
        assert value("y") == 95 and value("grounded")
        walk(475)
        advance(x, 60)
        assert value("charge") == 36
        advance(0, 80)
        assert value("y") == 95 and value("x") > 580
        walk(661)
        tap(x)
        assert value("won")
        walk(748)
        advance(0, 50)
        tap(x)
        assert value("area") == 2
        walk(238)
        for _ in range(3):
            tap(b)
        walk(432)
        tap(x)
        advance(0, 40)

        def jump_gap(takeoff, landing):
            walk(takeoff)
            direction = right if landing > takeoff else left
            advance(direction | a, 3)
            walk(landing)
            advance(0, 30)
            assert value("grounded") and value("y") == 95, (value("x"), value("y"))

        jump_gap(409, 360)
        jump_gap(352, 308)
        tap(x)
        assert "Brass clapper" in emu.memory.read_string(value("message"))
        jump_gap(316, 360)
        jump_gap(372, 418)
        walk(508)
        tap(x)
        assert "Clapper fitted" in emu.memory.read_string(value("message"))
        tap(x)
        assert "trawler" in emu.memory.read_string(value("message"))
        walk(34)
        tap(x)
        assert value("area") == 0
        walk(227)
        for visit in range(8):
            tap(x)
            assert value("area") == 1
            if visit == 0:
                walk(82)
                tap(x)
                assert value("bath_bare")
            walk(140)
            tap(x)
            if value("bench_ticks"):
                break
            walk(34)
            tap(x)
            assert value("area") == 0
            walk(227)
        assert value("bench_seen") and value("bench_ticks") > 1300

        def wait_for_shot(remaining):
            for _ in range(1700):
                if value("bench_ticks") <= remaining:
                    break
                advance(0, 1)
            assert remaining - 5 <= value("bench_ticks") <= remaining

        def display_crops(bounds, count, interval):
            x1,y1,x2,y2=bounds
            unique=set()
            for _ in range(count):
                advance(0, interval)
                buffer=emu.display_buffer_as_rgbx()
                unique.add(b"".join(buffer[(y*256+x1)*4:(y*256+x2)*4] for y in range(y1,y2)))
            return len(unique)

        # These boxes exclude dialogue and the animated sconce. The bath
        # portrait box captures the offered hand, elbow and rib cage.
        wait_for_shot(1285)
        assert display_crops((78,70,183,143),10,5)>=6, "Missing invitation gesture on the DS display"
        wait_for_shot(505)
        assert display_crops((90,57,180,115),12,8)>=9, "Missing upper-body motion on the DS display"
        for _ in range(900):
            if not value("bench_ticks"):
                break
            advance(0, 1)
        assert value("bench_ticks") == 0 and value("won") and value("bench_seen")
        walk(34)
        tap(x)
        assert value("area") == 0
        tap(keymask(Keys.KEY_START) | keymask(Keys.KEY_SELECT))
        assert (value("area"), value("x"), value("grounded")) == (0, 32, 1), "Arcade entry must begin at a fresh market"
        # Same eight held and eight released VBlanks as tap(). Capture
        # the real controller mailbox and observed state for each frame.
        # Keep the original gameplay assertion and never inject state.
        chord_trace = []
        for key in (a | x, 0):
            for _ in range(8):
                advance(key, 1)
                chord_trace.append((key, emu.memory.read(0x027FF000, 0x027FF000, 2, False),
                                    value("frame"), value("area"), value("x"), value("y")))
        assert value("area") == 4 and value("x") == 138, (
            "Arcade shortcut failed", {f: value(f) for f in
             ("area", "x", "y", "grounded", "mode", "frame", "charge")}, chord_trace)
        advance(x, 65)
        assert value("charge") == 36 and value("mode") == 2
        advance(0, 58)
        assert value("x") > 255 and value("grounded")
        # Cross the first demolition gate using real DS inputs. World
        # coordinates wrap at the arch while the new route keeps moving.
        farthest = value("x")
        for _ in range(80):
            advance(right | b, 6)
            now = value("x")
            if farthest > 590 and now < 160:
                break
            farthest = max(farthest, now)
        else:
            raise AssertionError(f"Wreck Run did not cross the first gate, x={farthest}")
        assert value("area") == 4
        # Aim both ways off the pad. A normal punch or rush would let
        # the actor move. The winch anchors him until the throw.
        tap(keymask(Keys.KEY_START) | keymask(Keys.KEY_SELECT))
        tap(a | x)
        assert value("area") == 4
        advance(right, 11)
        advance(0, 6)
        anchor = value("x")
        assert 158 < anchor < 187
        advance(b, 3)
        advance(b | x, 6)
        advance(x, 28)
        for direction, face in ((left, -1), (right, 1)):
            advance(x | direction, 8)
            assert value("x") == anchor and value("facing") == face, "Lost winch grip"
        advance(0, 4)
        assert value("punch_ticks") > 0, "Missing winch throw"
        advance(right, 32)
        assert value("x") > anchor + 30, "Thrown support did not open a path"
        print("DS Wreck Run passed winch, re-aim and throw.")
        assert bench_refreshes and flips
        print(f"DS checked input over {refreshes} refreshes. After Hours presented "
              f"{flips}/{bench_refreshes} frames ({DS_HZ * flips / bench_refreshes:.2f} FPS).")
        print("DS Wreck Run passed charging, steam flight, demolition and the first gate.")
        print(f"DS passed the market, bathhouse, fog bell and return from the bench, touch walking and restart. "
              f"Measured {elapsed} simulation ticks in 120 VBlanks.")
    finally:
        emu.destroy()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, default=DS / "gastronomical-horrors.nds")
    parser.add_argument("--elf", type=Path, default=DS / "build/arm9.elf")
    parser.add_argument("--state-address", type=lambda v: int(v, 16))
    args = parser.parse_args()
    address = args.state_address
    if address is None:
        symbols = subprocess.check_output(["nm", "-n", str(args.elf)], text=True)
        address = int(next(line.split()[0] for line in symbols.splitlines()
                           if line.endswith(" b state")), 16)
    os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
    os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
    # The clock test punches the market shutter. DeSmuME keys battery
    # saves by cartridge name, including when it uses a shared save folder.
    # Use identical bytes under a fresh name. Keep saves within this run.
    with TemporaryDirectory(prefix="gh-route-") as workspace:
        isolated = Path(workspace) / (Path(workspace).name + ".nds")
        copyfile(args.rom, isolated)
        assert isolated.read_bytes() == args.rom.read_bytes()
        play(isolated, address)
