"""Record the postgame invitation and return to the market from the playable browser build."""
import argparse
import base64
import os
import subprocess
from pathlib import Path

from playwright.sync_api import sync_playwright

import browser_playthrough as play


def reach_invitation(page):
    play.break_wall(page, 362, "shutter")
    play.walk(page, 397)
    play.tap(page, "e")
    play.tick(page, 30)
    play.walk(page, 475)
    play.hold(page, "e", 40)
    play.tick(page, 60)
    play.walk(page, 661)
    assert play.tap(page, "e")["won"]
    play.walk(page, 227)

    for visit in range(8):
        assert play.tap(page, "e")["area"] == 1
        if visit == 0:
            play.walk(page, 82)
            assert play.tap(page, "e")["bare"]
        play.walk(page, 140)
        if "use to join" in page.locator("#caption").inner_text().lower():
            return
        play.walk(page, 34)
        assert play.tap(page, "e")["area"] == 0
    raise AssertionError("No invitation in eight postgame bathhouse visits")


def record(page, stream):
    def capture(count):
        # Drive the release clock one tick per encoded frame, independent of
        # the capture machine's redraw speed. Preserve each actual Canvas frame.
        while count:
            batch = min(12, count)
            images = page.evaluate("""n => {
              const canvas = document.getElementById('screen'), frames = [];
              for (let i = 0; i < n; i++) {
                advance(1);
                frames.push(canvas.toDataURL('image/png').split(',')[1]);
              }
              return frames;
            }""", batch)
            for image in images:
                stream.write(base64.b64decode(image))
            count -= batch

    def walk(key, count):
        page.keyboard.down(key)
        capture(count)
        page.keyboard.up(key)

    play.walk(page, 106)
    capture(15)
    walk("ArrowRight", 16)
    assert "use to join" in page.locator("#caption").inner_text().lower()
    capture(50)
    page.keyboard.press("e")
    capture(1)
    scene = page.evaluate("readState()")
    assert scene["bench"] > 0 and scene["seen"] and scene["won"] and scene["bare"]
    capture(scene["bench"] + 1)
    after = page.evaluate("readState()")
    assert after["bench"] == 0 and after["seen"]
    capture(28)
    walk("ArrowLeft", round((after["x"] - 34) / 2))
    capture(18)
    page.keyboard.press("e")
    capture(18)
    assert page.evaluate("readState().area") == 0
    walk("ArrowRight", 29)
    page.keyboard.press("e")
    capture(65)
    end = page.evaluate("readState()")
    assert end["won"] and end["seen"] and end["visits"] & 4


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--html", type=Path, default=play.HTML)
    parser.add_argument("--inline", action="store_true", help="use when Chromium blocks file URLs")
    args = parser.parse_args()
    temp = args.output.with_suffix(".tmp.mp4")
    encoder = ["ffmpeg", "-y", "-loglevel", "error", "-f", "image2pipe",
               "-framerate", "60", "-vcodec", "png", "-i", "-", "-an",
               "-vf", "scale=768:576:flags=neighbor", "-c:v", "libx264",
               "-crf", "14", "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(temp)]
    try:
        with sync_playwright() as driver:
            browser = driver.chromium.launch(executable_path=os.environ.get("CHROMIUM") or None)
            context = browser.new_context(viewport={"width": 1000, "height": 800}, offline=True)
            context.add_init_script(play.OBSERVE + play.TEST_CLOCK)
            errors = []
            page = play.open_game(context, args.html.resolve(strict=True), args.inline, errors)
            reach_invitation(page)
            with subprocess.Popen(encoder, stdin=subprocess.PIPE) as ffmpeg:
                try:
                    record(page, ffmpeg.stdin)
                finally:
                    ffmpeg.stdin.close()
                if ffmpeg.wait():
                    raise RuntimeError("Could not encode gameplay clip")
            assert not errors, errors
            browser.close()
        temp.replace(args.output)
    finally:
        temp.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
