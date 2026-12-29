"""Drive all six native3D jobs in the packaged DS ROM through public input.

The symbol is a read-only observation point, never a cheat/control channel.
Run after the DS cross-build, with py-desmume installed. The default run also
walks through a real doorway, climbs the actual stairs and breaks finite
furnishing components. Screenshots and measured frame timings are optional.
"""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
from desmume.controls import Keys, keymask
from desmume.emulator import DeSmuME


FIELDS = (
    "active job board menu ticks frames x y z yaw pitch interior floor target "
    "part held done render_ticks faces people furniture polls charge flying spent "
    "door_x door_z stair_x stair_z landing_x landing_z fixture_x fixture_y "
    "fixture_z fixture_bay fixture_slot fixture_state simulation_ticks "
    "stage_prepare stage_near stage_props stage_ground stage_far stage_ui "
    "gpu_vertices gpu_polygons gpu_overflow stage_fragments stage_population stage_objects"
).split()
TIMER_HZ = 523656
DS_HZ = 59.826


def symbol_address(elf):
    data = subprocess.check_output(["arm-none-eabi-nm", "-n", str(elf)], text=True)
    for line in data.splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[2] == "gh_handheld_probe":
            return int(fields[0], 16)
    raise AssertionError("gh_handheld_probe symbol is missing")


def run(rom, address, output, walk_rooms=True, diagnostic=False):
    emu = DeSmuME()
    emu.open(str(rom))
    masks = {name: keymask(getattr(Keys, "KEY_" + name)) for name in
             ("A", "B", "X", "Y", "L", "R", "UP", "DOWN", "LEFT", "RIGHT", "START", "SELECT")}
    refreshes = 0
    samples = []
    gameplay_polls = []
    if output:
        output.mkdir(parents=True, exist_ok=True)

    def value(name):
        at = address + 4 * FIELDS.index(name)
        return emu.memory.read(at, at, 4, True)

    def state():
        return {name: value(name) for name in FIELDS}

    def advance(keys, frames=1):
        nonlocal refreshes
        emu.input.keypad_update(keys)
        for _ in range(frames):
            emu.cycle(with_joystick=False)
            refreshes += 1

    def until(predicate, keys=0, limit=1200, label="condition"):
        for _ in range(limit):
            if predicate():
                return
            advance(keys)
        raise AssertionError(f"Timed out waiting for {label}: {state()}")

    def poll(keys=0, count=1):
        start = previous = value("polls")
        start_refresh = previous_refresh = refreshes
        gameplay = value("active") and not value("board")
        while value("polls") < start + count:
            advance(keys)
            observed = value("polls")
            if observed != previous:
                next_gameplay = value("active") and not value("board")
                if gameplay and next_gameplay:
                    milliseconds = (refreshes-previous_refresh)*1000/DS_HZ
                    gameplay_polls.append(milliseconds)
                    if not diagnostic:
                        assert milliseconds <= 250, f"Gameplay input poll exceeded 250 ms: {milliseconds:.1f}"
                previous, previous_refresh, gameplay = observed, refreshes, next_gameplay
            if refreshes-start_refresh >= 1200:
                raise AssertionError(f"Timed out waiting for input poll: {state()}")

    def tap(name):
        poll(masks[name], 2)
        poll(0, 2)

    def capture(name):
        if output:
            (output / (name + ".json")).write_text(json.dumps(state(), indent=2)+"\n")
            try:
                image = emu.screenshot()
                image.save(output / (name + ".png"))
            except (AttributeError, TypeError):
                pass  # Timing and gameplay assertions do not depend on capture support.

    def angle_error(wanted, current):
        return (wanted - current + math.pi) % (2 * math.pi) - math.pi

    def turn(yaw, pitch=None, tolerance=.045):
        for _ in range(100):
            ey = angle_error(yaw, value("yaw") / 1000)
            ep = 0 if pitch is None else pitch - value("pitch") / 1000
            if abs(ey) <= tolerance and abs(ep) <= tolerance:
                poll(0)
                return
            keys = masks["SELECT"] | masks["L"]
            if abs(ey) > tolerance:
                keys |= masks["RIGHT" if ey > 0 else "LEFT"]
            if abs(ep) > tolerance:
                keys |= masks["UP" if ep > 0 else "DOWN"]
            poll(keys)
        raise AssertionError(f"Look did not settle near {yaw,pitch}: {state()}")

    def walk(x, z, tolerance=.48):
        stalled = 0
        for _ in range(100):
            dx, dz = x - value("x") / 1000, z - value("z") / 1000
            if math.hypot(dx, dz) < tolerance:
                poll(0)
                return
            target = math.atan2(dx, dz)
            error = angle_error(target, value("yaw") / 1000)
            if abs(error) > .11:
                turn(target, tolerance=.06)
            before = value("x"), value("z")
            poll(masks["UP"] | (masks["L"] if math.hypot(dx, dz) < 1.25 else 0))
            after = value("x"), value("z")
            stalled = stalled + 1 if before == after else 0
            if stalled > 8:
                raise AssertionError(f"Blocked walking to {x,z}: {state()}")
        raise AssertionError(f"Walk did not reach {x,z}: {state()}")

    def measure(job):
        start_frames, start_ticks, start_refresh = value("frames"), value("ticks"), refreshes
        maximum = 0
        for _ in range(180):
            advance(0)
            maximum = max(maximum, value("render_ticks"))
        seconds = (refreshes - start_refresh) / DS_HZ
        measured = {"job": job, "frames": value("frames") - start_frames,
                    "simulation_ticks": value("ticks") - start_ticks,
                    "refreshes": refreshes - start_refresh,
                    "seconds": round(seconds, 3),
                    "fps": round((value("frames") - start_frames) / seconds, 3),
                    "simulation_hz": round((value("ticks") - start_ticks) / seconds, 3),
                    "worst_render_ms": round(maximum * 1000 / TIMER_HZ, 3),
                    "faces": value("faces"), "people": value("people")}
        measured.update({name: value(name) for name in ("gpu_vertices", "gpu_polygons", "gpu_overflow")})
        samples.append(measured)
        print("HH_DS_NATIVE_PERFORMANCE", json.dumps(measured), flush=True)
        assert measured["frames"] >= 3, f"Native renderer stalled: {measured}"
        assert value("faces") > 20, f"No native geometry reached the display: {state()}"
        assert 0 < value("gpu_vertices") < 6144 and 0 < value("gpu_polygons") < 2048
        assert not value("gpu_overflow"), f"The DS geometry engine exceeded a hardware budget: {state()}"
        if not diagnostic:
            # One presentation per four hardware refreshes is the DS's
            # nominal 15 FPS tier. Its 59.826 Hz clock makes the raw value
            # 14.9565 FPS; require 45 frames/180 refreshes without rounding the
            # reported frame rate upward or weakening the simulation gate.
            assert measured["frames"]*4 >= measured["refreshes"], f"Native scene missed quarter-refresh presentation cadence: {measured}"
            assert measured["simulation_hz"] >= 50, f"Native simulation did not reach50Hz: {measured}"

    try:
        until(lambda: value("polls") > 3, limit=1800, label="startup")
        tap("START")
        assert value("menu") == 1
        tap("DOWN")
        tap("A")
        assert value("active") == 1 and value("board") == 0
        capture("native-city-hub")
        walk(0, -12.8, .35)
        tap("Y")
        assert value("board") == 4
        capture("native-city-dispatch")
        tap("DOWN")
        tap("DOWN")
        tap("A")
        assert value("active") == 1 and value("board") == 1
        capture("native-job-board")
        for job in range(6):
            if job:
                tap("Y")
                assert value("board") == 1
                tap("DOWN")
            tap("A")
            assert value("active") == 1 and value("job") == job and value("board") == 0
            before = value("x"), value("z")
            poll(masks["UP"], 3)
            poll(0)
            assert (value("x"), value("z")) != before
            before_yaw = value("yaw")
            poll(masks["SELECT"] | masks["RIGHT"], 2)
            poll(0)
            assert value("yaw") != before_yaw
            measure(job)
            capture(f"native-job-{job+1}")

        if walk_rooms:
            tap("Y")
            tap("DOWN")  # Wrap Rush Hour back to Midnight Salvage.
            tap("X")     # Rebuild with an intact authored room inventory.
            assert value("job") == 0 and value("board") == 0
            dx, dz = value("door_x") / 1000, value("door_z") / 1000
            sx, sz = value("stair_x") / 1000, value("stair_z") / 1000
            lx, lz = value("landing_x") / 1000, value("landing_z") / 1000
            # Approach at the doorway's Z first; otherwise a diagonal cuts
            # into a neighbouring front window before reaching the opening.
            walk(0, dz)
            walk(dx, dz)
            walk(sx, sz, .25)
            assert value("interior") >= 0
            capture("native-stair-foot")
            walk(lx, lz, .3)
            assert value("y") > 4300, f"The first flight was not climbed: {state()}"
            capture("native-first-floor")
            walk(sx, sz, .3)
            assert value("y") < 2400
            fx, fy, fz = (value("fixture_" + axis) / 1000 for axis in "xyz")
            # The western shop is approached from the east. Staying inside
            # the doorway edge avoids its intact outside glazing.
            walk(sx, fz, .3)
            walk(min(fx + 2.1, sx + 1), fz, .3)
            horizontal = math.hypot(fx-value("x")/1000, fz-value("z")/1000)
            turn(math.atan2(fx-value("x")/1000, fz-value("z")/1000),
                 math.atan2(fy-value("y")/1000, horizontal), .022)
            before = value("spent")
            capture("native-room-furniture")
            # The real GPU material toggle must alter the authored normal
            # lighting at the same camera, not merely change an option label.
            def bump_toggle(first=False):
                tap("Y")
                tap("RIGHT")
                if first:
                    for _ in range(3):
                        tap("DOWN")
                tap("A")
                tap("B")
                tap("A")
                poll(0, 2)

            camera = tuple(value(name) for name in ("x", "y", "z", "yaw", "pitch"))
            lit = emu.screenshot().convert("RGB").crop((8, 48, 248, 144))
            bump_toggle(True)
            capture("native-room-bump-off")
            flat = emu.screenshot().convert("RGB").crop((8, 48, 248, 144))
            assert camera == tuple(value(name) for name in ("x", "y", "z", "yaw", "pitch"))
            bump_toggle()
            capture("native-room-bump-on")
            restored = emu.screenshot().convert("RGB").crop((8, 48, 248, 144))
            assert camera == tuple(value(name) for name in ("x", "y", "z", "yaw", "pitch"))
            # Count only pixels that return exactly when bump is restored;
            # moving crowds or idle hands cannot establish this assertion.
            changed = sum(a == c and a != b for a, b, c in
                          zip(lit.getdata(), flat.getdata(), restored.getdata()))
            assert changed > 200, f"Native height-normal lighting did not change static room surfaces: {changed} pixels"
            print("HH_DS_BUMP_PASS", changed, "restored static world pixels at the same camera", flush=True)
            start_ticks = value("ticks")
            for _ in range(10):
                fx, fy, fz = (value("fixture_" + axis) / 1000 for axis in "xyz")
                horizontal = math.hypot(fx-value("x")/1000, fz-value("z")/1000)
                turn(math.atan2(fx-value("x")/1000, fz-value("z")/1000),
                     math.atan2(fy-value("y")/1000, horizontal), .022)
                poll(masks["B"])
                poll(0, 8)
                if value("spent") > before:
                    break
            assert value("spent") > before, f"The component was not exhausted: {state()}"
            assert value("ticks") > start_ticks
            capture("native-furniture-broken")
            poll(0, 2)
            print("HH_DS_NATIVE_ROOMS_PASS doorway,stairs,floor support,finite furnishing", flush=True)

        tap("Y")
        tap("B")
        assert value("active") == 1 and value("board") == 0
        walk(0, -12.8, .35)
        tap("Y")
        assert value("board") == 4
        tap("DOWN")
        tap("A")
        assert not value("active") and not value("menu")
        capture("native-return-to-campaign")
        if gameplay_polls:
            print("HH_DS_INPUT_LATENCY", json.dumps({"polls": len(gameplay_polls),
                  "worst_ms": round(max(gameplay_polls), 3),
                  "mean_ms": round(sum(gameplay_polls)/len(gameplay_polls), 3)}), flush=True)
        print("HH_DS_NATIVE_PASS all6jobs,public controls,walk/aim,visible geometry,campaign return", flush=True)
        print("HH_DS_PERFORMANCE_DIAGNOSTIC" if diagnostic else "HH_DS_PERFORMANCE_PASS quarter-refresh (nominal 15 FPS),50Hz,input250ms", flush=True)
        if output:
            (output / "native-performance.json").write_text(json.dumps(samples, indent=2)+"\n")
    finally:
        emu.destroy()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--rom", type=Path, required=True)
    parser.add_argument("--elf", type=Path, default=Path(__file__).parents[1]/"build/arm9.elf")
    parser.add_argument("--probe-address", type=lambda value: int(value, 16))
    parser.add_argument("--output", type=Path)
    parser.add_argument("--skip-rooms", action="store_true", help="Only for a quick performance investigation")
    parser.add_argument("--diagnostic", action="store_true", help="Report performance without applying release thresholds")
    args = parser.parse_args()
    run(args.rom, args.probe_address or symbol_address(args.elf), args.output, not args.skip_rooms, args.diagnostic)
