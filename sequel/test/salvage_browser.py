"""Run the packaged 3D jobs offline with actual keyboard and touch events.
Optionally capture a silent gameplay clip. Only the animation clock is driven.
"""
import argparse
import os
import subprocess
from pathlib import Path

from playwright.sync_api import sync_playwright

from browser_playthrough import HTML, OBSERVE, TEST_CLOCK, open_game, enter_practice_jobs, open_city_dispatch

# Software WebGL and per-frame JPEG readback share the release runner.
# Use the normal fixed-step controller for the 20 fps review recording.
RECORD_TICKS = 3


def play(page, stream):
    to_capture = RECORD_TICKS

    def advance(ticks, *keys):
        nonlocal to_capture
        for key in keys:
            page.keyboard.down(key)
        # Never cross a key transition. Carry partial frames across commands
        # so short taps retain their duration and the recording stays in sync.
        while ticks:
            count = min(to_capture if stream else 6, ticks)
            page.evaluate("n => advance(1, n * 1000/60)", count)
            if stream:
                to_capture -= count
                if not to_capture:
                    stream.write(page.screenshot(type="jpeg", quality=93))
                    to_capture = RECORD_TICKS
            ticks -= count
        for key in reversed(keys):
            page.keyboard.up(key)

    page.evaluate("advance(2)")
    before = page.evaluate("readState()")
    page.locator("#show-performance").evaluate("el => el.checked = true")
    enter_practice_jobs(page)
    assert page.locator("#job-board").is_visible()
    assert page.locator("#night-job").evaluate("el => el === document.activeElement")
    page.keyboard.press("ArrowRight")
    assert page.locator("#day-job").evaluate("el => el === document.activeElement")
    assert page.locator("#brief-job").text_content() == "Dawn Express"
    page.keyboard.press("ArrowLeft")
    assert page.locator("#night-job").evaluate("el => el === document.activeElement")
    page.locator("#view-guide").click()
    assert page.locator("#yard-guide").is_visible()
    page.locator("#view-options").click()
    corner = page.locator("#corner-model")
    assert corner.is_checked()
    relief = page.locator("#yard-bump")
    assert relief.is_checked()
    relief.uncheck()
    assert page.locator("#yard-meter").is_checked()
    page.locator("#yard-meter").uncheck()
    corner.uncheck()
    page.locator("#view-jobs").click()
    page.locator("#night-job").click()
    page.evaluate("advance(1)")
    assert page.locator("#power-name").text_content() == "E · Body sling"
    page.keyboard.press("j")
    assert page.locator("#switch-kit").is_disabled()
    page.locator("#view-options").click()
    assert not corner.is_checked() and not relief.is_checked()
    relief.check()
    corner.check()
    page.locator("#resume-job").click()
    # Follow the ordinary movement path from spawn, with no access keys.
    # Strafe into the west shop, climb to the landing and return outside.
    advance(20, "w")
    advance(115, "a")
    assert "Stairs" in page.locator("#structure").text_content()
    # Render the same landing twice without advancing the simulation.
    # This catches a dead toggle, missing surface IDs and empty normal maps.
    lit_pixels = page.evaluate("""() => {
      const box = document.getElementById("yard-bump");
      const gl = document.querySelector("#yard canvas").getContext("webgl2");
      function sample() {
        box.click();
        advance(1, 0);
        const w = gl.drawingBufferWidth, h = gl.drawingBufferHeight;
        const rgba = new Uint8Array(w*h*4);
        gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, rgba);
        return rgba;
      }
      const off = sample(), on = sample();
      if (!box.checked || off.length !== on.length) return 0;
      let changed = 0;
      for (let i = 0; i < off.length; i += 4)
        if (Math.abs(on[i+1] - off[i+1]) >= 6) changed++;
      return changed;
    }""")
    assert lit_pixels > 100, lit_pixels
    print(f"Bump mapping relit {lit_pixels} pixels at a fixed camera position.")
    advance(34, "a")
    assert "Floor 2" in page.locator("#structure").text_content()
    advance(100, "d")
    assert "Floor " not in page.locator("#structure").text_content()
    assert page.evaluate("document.querySelector('#yard canvas').getContext('webgl2').getError()") == 0
    page.keyboard.press("r")
    advance(1)
    print("Reached the upstairs landing on foot and returned to the street.")
    advance(3, "f")
    assert page.locator("#total").text_content() == "0"  # out of reach
    advance(45, "q")
    advance(160)
    assert not page.locator("#salvage-fps").text_content()
    assert page.locator("#job").text_content() == "Topple Crown Tower"
    advance(16, "ArrowDown")
    advance(45, "q")
    advance(225)
    assert page.locator("#job").text_content() == "Job complete"
    assert page.locator("#tally .won").count() == 2
    assert before == page.evaluate("readState()")
    page.keyboard.press("j")
    assert page.locator("#switch-kit").is_enabled()
    page.locator("#switch-kit").click()
    page.keyboard.press("r")
    advance(2)
    assert page.locator("#power3d").is_hidden()
    print("Mandex passed body launch, tower impact and optional tool unlock.")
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
    # One missing pier should tip the deck and throw off the tram,
    # even if the player never touches the other pier or the train.
    advance(10, "ArrowRight", "ArrowDown")
    advance(5, "ArrowDown")
    assert page.locator("#target").text_content() == "Q · Pier"
    page.keyboard.down("q")
    advance(46)
    assert page.locator("#tally .won").count() == 0
    advance(96)
    page.keyboard.up("q")
    assert page.locator("#job").text_content() == "Topple Crown Tower"
    print("Midnight Salvage passed single-pier bridge failure.")
    page.keyboard.press("j")
    assert page.locator("#job-board").is_visible()
    advance(40)
    page.locator("#day-job").click()
    advance(36)
    assert page.locator("#target").text_content() == "Q · Express 08"
    page.keyboard.down("q")
    advance(40)
    assert page.locator("#job").text_content() == "Break into Bay 08"
    assert page.locator("#dock-marker").is_visible()
    advance(14, "ArrowDown")
    advance(22)
    page.keyboard.up("q")
    advance(30)
    assert page.locator("#tally .won").count() == 1
    advance(64)
    assert page.locator("#job").text_content() == "Delivery made"
    advance(120)
    assert page.locator("#tally .won").count() == 2
    assert page.evaluate("document.querySelector('#yard canvas').getContext('webgl2').getError()") == 0
    assert before == page.evaluate("readState()")
    print("Dawn Express passed moving pickup, aimed throw, depot delivery and campaign isolation.")
    page.keyboard.press("j")
    page.locator("#foundry-job").click()
    advance(12)
    assert page.locator("#target").text_content() == "Q · Weight"
    page.keyboard.down("q")
    advance(42)
    advance(8, "ArrowLeft")
    advance(4, "ArrowDown")
    advance(25)
    page.keyboard.up("q")
    advance(65)
    assert page.locator("#job").text_content() == "Ring the teal bell"
    assert page.locator("#tally .won").count() == 1
    page.keyboard.down("q")
    advance(50)
    advance(14, "ArrowRight")
    advance(25)
    page.keyboard.up("q")
    advance(104)
    assert page.locator("#job").text_content() == "Both bells rung"
    assert page.locator("#tally .won").count() == 2
    assert page.evaluate("document.querySelector('#yard canvas').getContext('webgl2').getError()") == 0
    assert before == page.evaluate("readState()")
    print("Foundry Chimes passed both throws, recall, completion and campaign isolation.")
    page.keyboard.press("j")
    page.locator("#switch-kit").click()
    page.keyboard.press("j")
    page.locator("#docks-job").click()
    page.keyboard.press("e")
    page.keyboard.down("q")
    advance(12)
    page.keyboard.press("f")
    page.keyboard.up("q")
    advance(12)
    assert page.locator("#power-name").text_content() == "E · Beans"
    assert page.locator("#total").text_content() == "0"
    page.keyboard.press("r")
    advance(11, "ArrowLeft")
    advance(45, "q")
    advance(265)
    assert page.locator("#job").text_content() == "Tip the teal row"
    assert page.locator("#tally .won").count() == 1
    advance(29, "ArrowRight")
    advance(45, "q")
    advance(425)
    assert page.locator("#job").text_content() == "Warehouse down"
    assert page.locator("#tally .won").count() == 2
    assert page.evaluate("document.querySelector('#yard canvas').getContext('webgl2').getError()") == 0
    assert before == page.evaluate("readState()")
    page.keyboard.press("j")
    assert "Cleared" in page.locator("#docks-job b").text_content()
    assert "Cleared" in page.locator("#night-job b").text_content()
    page.locator("#resume-job").click()
    page.keyboard.press("j")
    assert page.locator(".job-cards button").count() == 6
    page.locator("#arcade-job").click()
    advance(45, "q")
    advance(235)
    assert page.locator("#tally .won").count() == 1
    advance(49, "ArrowRight")
    advance(45, "q")
    advance(280)
    assert page.locator("#job").text_content() == "Arcade cleared"
    page.keyboard.press("j")
    assert "Cleared" in page.locator("#arcade-job b").text_content()
    page.locator("#rush-job").click()
    advance(45, "q")
    advance(175)
    assert 0 < page.locator("#tally .won").count() < 3
    advance(410)
    assert page.locator("#job").text_content() == "All three down"
    assert page.locator("#tally .won").count() == 3
    page.locator("#next-job").click()
    advance(3)
    assert page.locator("#job").text_content() == "Bring down the tram"
    page.keyboard.press("j")
    page.locator("#rush-job").click()
    page.keyboard.press("r")
    advance(3)
    assert page.locator("#tally .won").count() == 0
    assert before == page.evaluate("readState()")
    print("Glass Arcade and Rush Hour passed both clears and rebuild.")
    print("Domino Docks passed charge cancellation, both cascades and warehouse collapse.")
    page.keyboard.press("Escape")
    assert page.locator("#salvage[data-hub]").is_visible()
    open_city_dispatch(page)
    page.locator("#hub-original").click()
    assert not page.locator("#salvage").is_visible()
    assert page.evaluate("matchesFramebuffer()")
    advance(8, "d")
    assert page.evaluate("readState().x") > before["x"]
    print(f"Midnight Salvage passed tram, collapse, score {score}, rebuild and campaign resume.")


def touch(page):
    enter_practice_jobs(page, True)
    assert page.locator(".job-cards button").evaluate_all(
        "cards => cards.length===6 && cards.every(c=>c.scrollWidth<=c.clientWidth+1)")
    page.locator("#view-options").tap()
    page.locator("#corner-model").tap()
    page.locator("#view-jobs").tap()
    page.locator("#night-job").tap()
    page.evaluate("advance(2)")
    assert page.locator("#pull3d").text_content() == "Sling"
    page.locator("#power3d").tap(force=True)
    page.evaluate("advance(1)")
    assert page.locator("#power-name").text_content() == "Beans"
    page.locator("#jobs").tap(force=True)
    for card in ("arcade-job", "rush-job"):
        page.locator("#" + card).tap()
        page.evaluate("advance(2)")
        assert not page.locator("#job-board").is_visible()
        page.locator("#jobs").tap(force=True)
    page.locator("#day-job").tap()
    page.evaluate("advance(2)")
    assert page.locator("#power-name").text_content() == "Body sling"
    rect = page.locator("#pull3d").bounding_box()
    session = page.context.new_cdp_session(page)
    point = {"id": 1, "x": rect["x"] + rect["width"]/2, "y": rect["y"] + rect["height"]/2}
    session.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": [point]})
    page.evaluate("advance(8, 100)")
    session.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
    page.evaluate("advance(26, 100)")
    assert page.locator("#job").text_content() == "Job complete"
    page.locator("#jobs").tap(force=True)
    page.locator("#switch-kit").tap(force=True)
    page.locator("#jobs").tap(force=True)
    page.locator("#night-job").tap(force=True)
    page.evaluate("advance(2)")
    assert page.locator("#target").text_content() == "Pull · Night tram"
    print("Touch passed power selection, physical delivery and kit change.")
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
    page.locator("#jobs").tap(force=True)
    for card in ("arcade-job", "rush-job"):
        page.locator("#" + card).tap()
        page.evaluate("advance(2)")
        assert not page.locator("#job-board").is_visible()
        page.locator("#jobs").tap(force=True)
    page.locator("#day-job").tap()
    page.evaluate("advance(5, 100)")
    assert page.locator("#target").text_content() == "Pull · Express 08"

    def touch_event(kind, *points):
        session.send("Input.dispatchTouchEvent", {"type": kind, "touchPoints": list(points)})

    rect = page.locator("#pull3d").bounding_box()
    point = {"id": 1, "x": rect["x"] + rect["width"]/2, "y": rect["y"] + rect["height"]/2}
    touch_event("touchStart", point)
    page.evaluate("advance(13, 100)")
    assert page.locator("#dock-marker").is_visible()
    # Deliberately overshoot the bay. A collapsed building alone cannot deliver the wagon.
    touch_event("touchEnd")
    page.evaluate("advance(27, 100)")
    assert page.locator("#tally .won").count() == 1
    assert "recall" in page.locator("#order").text_content()
    touch_event("touchStart", point)
    page.evaluate("advance(10, 100)")
    # Aim with a second finger, then let go of the first.
    touch_event("touchStart", point, {"id": 2, "x": 248, "y": 134})
    touch_event("touchMove", point, {"id": 2, "x": 248, "y": 182})
    page.evaluate("advance(8, 100)")
    touch_event("touchEnd")
    page.evaluate("advance(24, 100)")
    assert page.locator("#job").text_content() == "Delivery made"
    page.locator("#jobs").tap(force=True)
    page.locator("#day-job").tap()
    page.evaluate("advance(2)")
    assert page.locator("#tally .won").count() == 2
    print("Dawn Express passed missed delivery, recall, two-finger aim and resume.")
    page.locator("#jobs").tap(force=True)
    page.locator("#foundry-job").tap(force=True)
    page.evaluate("advance(2)")
    assert page.locator("#target").text_content() == "Pull · Weight"
    touch_event("touchStart", point)
    page.evaluate("advance(10, 100)")
    touch_event("touchEnd")
    page.evaluate("advance(14, 100)")
    assert "recall" in page.locator("#order").text_content()
    page.locator("#rebuild").tap(force=True)
    page.evaluate("advance(2)")
    assert page.locator("#job").text_content() == "Ring both bells"
    page.locator("#leave").tap(force=True)
    assert page.locator("#salvage[data-hub]").is_visible()
    open_city_dispatch(page, True)
    page.locator("#hub-original").tap()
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
                           "-framerate", str(60 // RECORD_TICKS), "-vcodec", "mjpeg", "-i", "-", "-an",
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
