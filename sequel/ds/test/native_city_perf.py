"""Short, reproducible hardware-clock performance measurement of the native ROM.

Normal input opens the explicit menu and job. The exported observation point
is read-only. This diagnostic intentionally finishes before the long route.
"""
import argparse
import json
import statistics
from pathlib import Path
from native_city_rom import DeSmuME, Keys, keymask, FIELDS, TIMER_HZ, DS_HZ, symbol_address


def benchmark(rom, address, seconds, output, job=0):
    emulator = DeSmuME()
    emulator.open(str(rom))
    refresh = 0

    def value(name):
        at = address + 4 * FIELDS.index(name)
        return emulator.memory.read(at, at, 4, True)

    def cycle(keys=0):
        nonlocal refresh
        emulator.input.keypad_update(keys)
        emulator.cycle(with_joystick=False)
        refresh += 1

    def poll(keys=0, count=2):
        begin, start = value("polls"), refresh
        while value("polls") < begin + count:
            cycle(keys)
            if refresh-start > 3600:
                raise AssertionError("The native input loop stopped")
        return refresh-start

    def tap(name):
        hold = poll(keymask(getattr(Keys, "KEY_" + name)))
        release = poll()
        print("HH_DS_INPUT", name, "hold/release VBlanks", hold, release, flush=True)

    try:
        while value("polls") < 4:
            cycle()
            if refresh > 1800:
                raise AssertionError("The ROM did not start")
        tap("START")
        tap("DOWN")
        tap("A")
        for _ in range(job):
            tap("DOWN")
        tap("A")
        assert value("active") and not value("board") and value("job") == job
        begin_frames, begin_ticks = value("frames"), value("ticks")
        frames = max(1, round(seconds*DS_HZ))
        samples = []
        last_frame = value("frames")
        for _ in range(frames):
            cycle()
            if value("frames") != last_frame:
                samples.append({name: value(name)*1000/TIMER_HZ for name in
                                ("render_ticks", "simulation_ticks", "stage_prepare", "stage_near",
                                 "stage_props", "stage_ground", "stage_far", "stage_ui",
                                 "stage_fragments", "stage_population", "stage_objects")})
                last_frame = value("frames")
        duration = frames/DS_HZ
        result = {"job": job, "seconds": round(duration, 3), "frames": value("frames")-begin_frames,
                  "fps": round((value("frames")-begin_frames)/duration, 3),
                  "simulation_hz": round((value("ticks")-begin_ticks)/duration, 3),
                  "faces": value("faces"), "people": value("people"),
                  "gpu_vertices": value("gpu_vertices"), "gpu_polygons": value("gpu_polygons"),
                  "gpu_overflow": value("gpu_overflow"),
                  "mean_ms": {name: round(statistics.mean(row[name] for row in samples), 3)
                              for name in samples[0]} if samples else {}}
        print("HH_DS_NATIVE_PERF", json.dumps(result), flush=True)
        if output:
            output.mkdir(parents=True, exist_ok=True)
            (output/"performance.json").write_text(json.dumps(result, indent=2)+"\n")
            emulator.screenshot().save(output/"native-ds.png")
        return result
    finally:
        emulator.destroy()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--rom", type=Path, required=True)
    parser.add_argument("--elf", type=Path, default=Path(__file__).parents[1]/"build/arm9.elf")
    parser.add_argument("--probe-address", type=lambda value: int(value, 16))
    parser.add_argument("--seconds", type=float, default=3)
    parser.add_argument("--job", type=int, default=0, choices=range(6))
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    benchmark(args.rom, args.probe_address or symbol_address(args.elf), args.seconds, args.output, args.job)
