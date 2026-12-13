"""Run the packaged 3D job offline with actual keyboard and touch events.
Optionally capture a silent gameplay clip. Only the animation clock is driven.
"""
import argparse
import os
import subprocess
from pathlib import Path

from playwright.sync_api import sync_playwright

from browser_playthrough import HTML, OBSERVE, TEST_CLOCK, open_game


def play(page, stream):
    def advance(ticks, *keys):
        for key in keys:
            page.keyboard.down(key)
        # Each recorded frame spans two simulation ticks. With no encoder
        # attached, use the production catch-up controller for six at once.
        while ticks:
            count = min(2 if stream else 6, ticks)
            if stream:
                page.evaluate("n => advance(n)", count)
            else:
                page.evaluate("n => advance(1, n * 1000/60)", count)
            if stream:
                stream.write(page.screenshot(type="jpeg", quality=93))
            ticks -= count
        for key in reversed(keys):
            page.keyboard.up(key)

    page.evaluate("advance(2)")
    before = page.evaluate("readState()")
    page.locator("#enter-yard").click()
    page.evaluate("advance(1)")
    assert page.locator("#target").text_content() == "Q · Night tram"
    advance(42)
    advance(60, "q")
    assert page.locator("#target").text_content() == "Release to throw"
    advance(114)
    assert page.locator("#job").text_content() == "Topple Crown Tower"
    advance(16, "w", "ArrowDown")
    advance(70, "w")
    advance(80, "f")
    advance(22, "ArrowUp", "Shift")
    advance(74, "Shift")
    advance(56)
    advance(16, "ArrowDown")
    advance(102)
    assert page.locator("#job").text_content() == "Street cleared"
    assert page.locator("#tally .won").count() == 2
    score = page.locator("#total").text_content()
    assert int(score.replace(",", "")) > 1000
    assert not page.locator("#salvage-error").is_visible()
    assert page.evaluate("document.querySelector('#yard canvas').getContext('webgl2').getError()") == 0
    assert before == page.evaluate("readState()")
    page.keyboard.press("r")
    advance(6)
    assert page.locator("#total").text_content() == "0"
    assert page.locator("#target").text_content() == "Q · Night tram"
    page.keyboard.press("Escape")
    assert not page.locator("#salvage").is_visible()
    assert page.evaluate("matchesFramebuffer()")
    advance(8, "d")
    assert page.evaluate("readState().x") > before["x"]
    print(f"Midnight Salvage passed tram, collapse, score {score}, rebuild and campaign resume.")


def touch(page):
    page.locator("#enter-yard").tap(force=True)
    page.evaluate("advance(2)")
    assert page.locator("#target").text_content() == "Pull · Night tram"
    rect = page.locator("#pull3d").bounding_box()
    session = page.context.new_cdp_session(page)
    point = {"id": 1, "x": rect["x"] + rect["width"]/2, "y": rect["y"] + rect["height"]/2}
    session.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": [point]})
    page.evaluate("advance(10, 100)")
    assert page.locator("#target").text_content() == "Release to throw"
    session.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
    page.evaluate("advance(21, 100)")
    assert page.locator("#job").text_content() == "Topple Crown Tower"
    page.set_viewport_size({"width": 640, "height": 360})
    page.locator("#rebuild").tap(force=True)
    page.evaluate("advance(2)")
    page.locator("#pulse3d").tap(force=True)
    page.evaluate("advance(2)")
    assert page.locator("#total").text_content() != "0"
    page.locator("#leave").tap(force=True)
    assert page.evaluate("matchesFramebuffer()")
    session.detach()
    print("Midnight Salvage passed touch pull, throw, rotate, rebuild, pulse and exit.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--html", type=Path, default=HTML)
    parser.add_argument("--inline", action="store_true")
    parser.add_argument("--record", type=Path)
    args = parser.parse_args()
    html = args.html.resolve(strict=True)
    errors = []
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM") or None,
                                     args=["--enable-unsafe-swiftshader"])
        for mobile in (False, True):
            size = (360, 640) if mobile else (960, 540)
            context = browser.new_context(offline=True, viewport=dict(zip(("width", "height"), size)),
                                          is_mobile=mobile, has_touch=mobile)
            context.add_init_script(OBSERVE + TEST_CLOCK)
            page = open_game(context, html, args.inline, errors)
            if mobile:
                touch(page)
            elif args.record:
                command = ["ffmpeg", "-y", "-loglevel", "error", "-f", "image2pipe",
                           "-framerate", "30", "-vcodec", "mjpeg", "-i", "-", "-an",
                           "-c:v", "libx264", "-crf", "17", "-pix_fmt", "yuv420p",
                           "-movflags", "+faststart", str(args.record)]
                with subprocess.Popen(command, stdin=subprocess.PIPE) as encoder:
                    play(page, encoder.stdin)
                assert encoder.returncode == 0
            else:
                play(page, None)
            context.close()
        browser.close()
    assert not errors, errors


if __name__ == "__main__":
    main()
