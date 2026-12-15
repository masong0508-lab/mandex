"""Play the standalone release through Chromium keyboard and touch input, offline.

Install Python playwright and run "python -m playwright install chromium",
or point CHROMIUM at an installed browser. The default verifies file:// loading.
"""
import argparse
import os
from pathlib import Path

from playwright.sync_api import sync_playwright

HTML = Path(__file__).resolve().parents[1] / "web/build/gastronomical-horrors.html"

# Only replace the browser clock and observe the public GhState prefix.
# Input events, game steps, Wasm memory, and rendered pixels are production paths.
OBSERVE = """
window.canvasUploads = 0;
const originalUpload = CanvasRenderingContext2D.prototype.putImageData;
CanvasRenderingContext2D.prototype.putImageData = function(...args) {
  if(this.canvas.id === "screen") window.canvasUploads++;
  return originalUpload.apply(this,args);
};
const instantiate = WebAssembly.instantiate.bind(WebAssembly);
WebAssembly.instantiate = async (...args) => {
  const result = await instantiate(...args);
  const e = result.instance.exports;
  const fields = ("x y vx vy camera area frame facing mode grounded shutter brick " +
                  "visits won balcony charge punch messageTicks bare kiss bench seen messagePtr walkDistance jumpBuffer ledgeGrace impactTicks impactY impactFace impactBreak impactX gateA gateB tags wharfDone storyDone boardOpen jobSelected jobsCompleted workId workStory workHitA workHitB workTags workFinished").split(" ");
  window.readState = () => {
    const data = new Int32Array(e.memory.buffer, e.gh_state(), fields.length);
    return Object.fromEntries(fields.map((name, i) => [name, data[i]]));
  };
  window.matchesFramebuffer = () => {
    const screen = document.querySelector("canvas");
    const actual = screen.getContext("2d").getImageData(0, 0, screen.width, screen.height).data;
    const pixels = new Uint16Array(e.memory.buffer, e.gh_pixels(), screen.width * screen.height);
    for (let i = 0; i < pixels.length; i++) {
      for (let channel = 0; channel < 3; channel++) {
        const v = (pixels[i] >> (5 * channel)) & 31;
        if (actual[i * 4 + channel] !== ((v << 3) | (v >> 2))) return false;
      }
    }
    return true;
  };
  return result;
};
"""
TEST_CLOCK = """
let nextFrame, instant = 0;
window.requestAnimationFrame = callback => { nextFrame = callback; return 1; };
window.advance = (frames, interval = 1000 / 60) => {
  for (let i = 0; i < frames; i++) {
    if (!nextFrame) throw new Error("No game animation scheduled");
    const callback = nextFrame;
    nextFrame = null;
    instant += interval;
    callback(instant);
  }
  return readState();
};
"""


def tick(page, frames):
    return page.evaluate("n => advance(n)", frames)


def tap(page, key):
    page.keyboard.press(key)
    return tick(page, 3)


def hold(page, key, frames):
    page.keyboard.down(key)
    state = tick(page, frames)
    page.keyboard.up(key)
    tick(page, 2)
    return state


def enter_city_hub(page, mobile=False):
    """Use the actual market sign; the removed toolbar shortcut is not used."""
    if mobile:
        page.locator('[data-bit="16"]').tap(force=True)
        tick(page, 3)
    else:
        page.locator("#screen").focus()
        tap(page, "e")
    assert page.locator("#salvage[data-hub]").is_visible()
    assert page.locator("#hub-board").is_hidden()


def open_city_dispatch(page, mobile=False):
    # The sign is four metres ahead of the hub spawn. Walk into its reach.
    hold(page, "w", 12)
    if mobile:
        page.locator("#hub-use").tap(force=True)
    else:
        page.keyboard.press("t")
    assert page.locator("#hub-board").is_visible()


def enter_practice_jobs(page, mobile=False):
    enter_city_hub(page, mobile)
    open_city_dispatch(page, mobile)
    getattr(page.locator("#hub-practice"), "tap" if mobile else "click")()
    assert page.locator("#job-board").is_visible()


def walk(page, destination):
    state = tick(page, 1)
    for _ in range(6):
        distance = destination - state["x"]
        if abs(distance) <= 2:
            return
        key = "ArrowRight" if distance > 0 else "ArrowLeft"
        hold(page, key, max(1, abs(distance) // 2))
        state = tick(page, 1)
    raise AssertionError(f"Could not walk to {destination}: {state}")


def break_wall(page, x, field):
    walk(page, x - 20)
    hold(page, "d", 16)
    for hits in range(1, 4):
        state = tap(page, "x")
        assert state[field] == hits and state["punch"] > 0, state


def jump_wharf_gap(page, direction):
    page.keyboard.down(direction)
    hold(page, "Space", 25)
    page.keyboard.up(direction)
    state = tick(page, 15)
    assert state["grounded"] and state["y"] == 95, state


def on_screen(page):
    assert page.locator("main").is_visible()
    assert page.locator("#screen").is_visible()
    assert page.locator("#salvage").is_hidden(), "The layout probe expects the returned 2D scene"
    assert not page.locator("main").evaluate("node => node.inert")
    layout = page.evaluate("""() => {
      // The city renderer keeps its hidden canvas after returning to a
      // property. This probe measures the current 2D scene and its controls.
      const controls = [...document.querySelectorAll("main button, main canvas")].map(node => {
        const {x, y, width, height} = node.getBoundingClientRect();
        return { x, y, width, height, name: node.getAttribute("aria-label") || node.textContent };
      });
      return {controls, width: innerWidth, height: innerHeight};
    }""")
    for rect in layout["controls"]:
        assert rect["width"] >= 44 and rect["height"] >= 44, rect
        assert 0 <= rect["x"] and rect["x"] + rect["width"] <= layout["width"] + 1, layout
        assert 0 <= rect["y"] and rect["y"] + rect["height"] <= layout["height"] + 1, layout
    for i, a in enumerate(layout["controls"]):
        for b in layout["controls"][i + 1:]:
            assert (a["x"] + a["width"] <= b["x"] or b["x"] + b["width"] <= a["x"] or
                    a["y"] + a["height"] <= b["y"] or b["y"] + b["height"] <= a["y"]), (a, b)


def open_game(context, html, inline, errors):
    page = context.new_page()
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.on("request", lambda req: errors.append(req.url) if req.url.startswith(("http:", "https:")) else None)
    if inline:
        page.goto("about:blank")
        page.set_content(html.read_text(encoding="utf-8"))
    else:
        page.goto(html.as_uri())
    page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)
    assert page.title() == "Gastronomical Horrors · A Mandex Misadventure"
    assert page.locator("#caption").inner_text()
    assert page.locator("#screen").evaluate("""c => {
      const rgba = c.getContext("2d").getImageData(0, 0, c.width, c.height).data;
      return new Set(new Uint32Array(rgba.buffer)).size > 32;
    }""")
    return page


def bench_checkpoint(page, remaining):
    # At 120 Hz each display callback covers at most one 60 Hz engine step.
    # This lands on the exact frame even with fractional millisecond timestamps.
    state = page.evaluate("""target => {
      let state = readState();
      for (let i = 0; i < 1000 && state.bench > target; i++) state = advance(1, 1000 / 120);
      return state;
    }""", remaining)
    assert state["bench"] == remaining and state["seen"], state
    assert page.evaluate("matchesFramebuffer()"), f"Stale or incorrect canvas at {remaining} ticks"
    return state


def accept_invitation(page):
    walk(page, 140)
    invitation = page.locator("#caption").inner_text().lower()
    start = page.evaluate("readState().frame")
    state = tap(page, "e")
    if "use to join" in invitation:
        elapsed = state["frame"] - start - 1  # Countdown begins one tick after Use.
        assert state["bench"] + elapsed == 1356 and state["seen"], state
        views = []
        # Sample every cut, including the towel pickup, seated duet and return to the room.
        for remaining in (1344, 1296, 1264, 1206, 1174, 1116, 1056, 996, 936, 876, 864, 820, 712, 688, 636, 610, 584, 560, 540, 462, 362, 260, 220, 200, 168, 140, 120, 90, 60, 20, 0):
            state = bench_checkpoint(page, remaining)
            if remaining in (688, 636, 610):
                # The mirror and tiled wall change position with each camera.
                # Sampling above the actors excludes both movement and captions.
                view = page.locator("canvas").evaluate("""screen => {
                  const crop = screen.getContext("2d").getImageData(8, 20, 240, 24);
                  const pixels = new Uint32Array(crop.data.buffer);
                  const sample = [];
                  for (let y = 0; y < crop.height; y += 4)
                    for (let x = 0; x < crop.width; x += 4) sample.push(pixels[y * crop.width + x]);
                  return sample;
                }""")
                for other in views:
                    changed = sum(a != b for a, b in zip(view, other))
                    assert changed > len(view) // 12, f"Missing camera cut at {remaining} ticks"
                views.append(view)
        walking = hold(page, "d", 4)
        assert walking["x"] > state["x"] and walking["grounded"] and walking["bench"] == 0, walking
        return True
    assert "use to kiss" in invitation and state["kiss"] > 0, (invitation, state)
    return False


def desktop_route(page):
    on_screen(page)
    # The field guide pauses the simulation and drops any pending movement.
    start = tick(page, 3)
    page.keyboard.down("d")
    page.keyboard.press("Escape")
    assert page.get_by_role("dialog").is_visible(), "Escape should open the pause guide"
    assert tick(page, 40)["frame"] == start["frame"]
    page.keyboard.up("d")
    page.keyboard.press("Escape")
    page.wait_for_function("document.activeElement === document.querySelector('canvas')", polling=10)
    assert tick(page, 8)["x"] == start["x"]
    frame = tick(page, 1)["frame"]
    elapsed = page.evaluate("advance(120, 1000 / 120).frame") - frame
    assert 59 <= elapsed <= 61, elapsed
    frame = page.evaluate("readState().frame")
    assert page.evaluate("advance(1, 500).frame") - frame <= 4
    frame = page.evaluate("readState().frame")
    assert page.evaluate("advance(60, 1000 / 60).frame") - frame == 60
    page.keyboard.press("Escape")
    page.locator("#show-performance").check()
    page.get_by_role("button", name="Resume", exact=True).click()
    page.evaluate("advance(240, 1000 / 120)")
    assert "60 FPS" in page.locator("#performance-meter").inner_text()
    assert "60 SPS" in page.locator("#performance-meter").inner_text()

    for x, visits in [(288, 4), (78, 5), (164, 7)]:
        walk(page, x)
        # The ruler tracks the street, independent of the camera and viewport.
        percent = int(page.get_by_role("meter").get_attribute("aria-valuenow"))
        assert abs(percent - x * 100 / 767) < 2, (x, percent)
        assert tap(page, "e")["visits"] == visits
    break_wall(page, 362, "shutter")
    walk(page, 397)
    tap(page, "e")
    assert tick(page, 30)["y"] == 95
    walk(page, 475)
    hold(page, "e", 3)
    state = tick(page, 70)
    assert state["grounded"] and state["y"] == 159 and state["x"] < 580, state

    walk(page, 397)
    tap(page, "e")
    tick(page, 30)
    walk(page, 475)
    state = hold(page, "e", 40)
    assert state["charge"] == 36 and state["mode"] == 2, state
    state = tick(page, 60)
    assert state["x"] >= 580 and state["y"] == 95 and state["grounded"], state
    walk(page, 661)
    assert tap(page, "e")["won"]

    walk(page, 227)
    assert tap(page, "e")["area"] == 1
    assert "bathhouse" in page.locator("canvas").get_attribute("aria-label")
    walk(page, 82)
    assert tap(page, "e")["bare"]
    saw_bench = accept_invitation(page)
    break_wall(page, 207, "brick")
    walk(page, 343)
    assert tap(page, "e")["mode"] == 3
    state = tick(page, 60)
    assert state["balcony"] and state["y"] == 95, state
    walk(page, 34)
    tick(page, 40)
    state = tap(page, "e")
    assert state["area"] == 0 and state["won"] and state["visits"] == 7, state

    for _ in range(7):
        if saw_bench:
            break
        assert tap(page, "e")["area"] == 1
        saw_bench = accept_invitation(page)
        walk(page, 34)
        state = tap(page, "e")
        assert state["area"] == 0
    assert saw_bench, "The optional bench invitation never appeared in eight eligible visits."

    # Enter the new district through real controls, and return with the
    # original ending and market discoveries still intact.
    walk(page, 748)
    assert tap(page, "e")["area"] == 2
    assert "Lantern Wharf" in page.locator("canvas").get_attribute("aria-label")
    walk(page, 95)
    tap(page, "e")
    assert "cargo tags" in page.locator("#caption").inner_text().lower()
    for gate in (254,574):
        walk(page,gate-20)
        hold(page,"d",20)
        for _ in range(3):
            tap(page,"x")
        if gate==254:
            walk(page,432)
            tap(page,"e")
            assert tick(page,40)["y"]==95
            walk(page,408)
            jump_wharf_gap(page,"ArrowLeft")
            jump_wharf_gap(page,"ArrowLeft")
            tap(page,"e")
            assert "Empty parts rack" in page.locator("#caption").inner_text()
            jump_wharf_gap(page,"ArrowRight")
            jump_wharf_gap(page,"ArrowRight")
            walk(page,508)
            state=tap(page,"e")
            assert "Ring fog bell" in page.locator("#caption").inner_text()
            assert state["storyDone"]==1 and state["tags"]==0 and not state["wharfDone"]
            walk(page,474)
            tap(page,"e")
            walk(page,432)
            tap(page,"e")
            assert tick(page,40)["y"]==159
    walk(page,690);tap(page,"e")
    walk(page,816);tap(page,"e")
    assert page.evaluate("readState().wharfDone")==1
    assert page.evaluate("readState().storyDone")==2
    walk(page,146);assert tap(page,"e")["boardOpen"]
    assert "Contact directory" in page.locator("canvas").get_attribute("aria-label")
    # A static directory must retain real 60 Hz simulation ticks without
    # submitting the same unchanged framebuffer. Navigation repaints.
    uploads = page.evaluate("canvasUploads")
    frame = page.evaluate("readState().frame")
    idle = tick(page,120)
    assert idle["frame"] - frame == 120 and idle["boardOpen"]
    assert page.evaluate("canvasUploads") == uploads
    assert page.evaluate("matchesFramebuffer()")
    page.get_by_role("button", name="Next district", exact=True).focus()
    page.keyboard.press("Enter")
    assert tick(page,3)["jobSelected"]==500
    assert page.evaluate("canvasUploads") > uploads
    assert page.evaluate("matchesFramebuffer()")
    page.get_by_role("button", name="Back", exact=True).focus()
    page.keyboard.press("Enter")
    assert not tick(page,3)["boardOpen"]
    assert page.get_by_role("button", name="Punch", exact=True).is_visible()
    page.locator("canvas").focus()
    assert tap(page,"e")["boardOpen"]
    assert page.evaluate("readState().jobSelected")==500
    for _ in range(9): tap(page,"Space")
    assert tap(page,"ArrowLeft")["jobSelected"]==4999
    assert page.get_by_role("meter").get_attribute("aria-valuenow") == "100"
    assert tap(page,"ArrowRight")["jobSelected"]==0
    assert tap(page,"Space")["jobSelected"]==500
    assert not tap(page,"x")["boardOpen"]
    assert tap(page,"e")["boardOpen"]
    for _ in range(9):tap(page,"Space")
    assert page.evaluate("readState().jobSelected")==0
    assert tap(page,"e")["area"]==3
    assert page.evaluate("readState().workId")==0
    # Job 1: actual neutral catalog layout, two gates and both cargo tags.
    walk(page,172);hold(page,"d",20)
    for _ in range(2):tap(page,"x")
    walk(page,350);tap(page,"e");assert tick(page,40)["y"]==95
    walk(page,404);tap(page,"e")
    walk(page,350);tap(page,"e");assert tick(page,40)["y"]==159
    walk(page,580);hold(page,"d",20)
    for _ in range(2):tap(page,"x")
    walk(page,758);tap(page,"e")
    walk(page,890);state=tap(page,"e")
    assert state["workFinished"] and state["jobsCompleted"]==1 and state["storyDone"]==2
    assert tap(page,"e")["area"]==2
    walk(page,869)
    checkpoint=tick(page,1)
    tap(page,"e")
    assert page.locator("#salvage").is_visible()
    assert page.locator("#salvage-error").is_hidden()
    assert "Chapter 3" in page.locator("#job-ticket").text_content()
    assert page.evaluate("readState()")==checkpoint
    # Leaving before the objective is complete cannot skip the story gate.
    page.keyboard.press("Escape")
    assert page.locator("#salvage").is_hidden()
    assert page.evaluate("readState()")==checkpoint
    tap(page,"e")
    assert page.locator("#salvage").is_visible()
    def yard_advance(frames, key=None):
        if key: page.keyboard.down(key)
        while frames:
            steps=min(frames,6)
            page.evaluate("n => advance(1,n*1000/60)",steps)
            frames-=steps
        if key: page.keyboard.up(key)
    yard_advance(3,"f")
    yard_advance(45,"q")
    yard_advance(160)
    assert page.locator("#job").text_content()=="Topple Crown Tower"
    yard_advance(16,"ArrowDown")
    yard_advance(45,"q")
    yard_advance(225)
    assert page.locator("#job").text_content()=="Job complete"
    assert page.evaluate("readState()")==checkpoint
    page.locator("#next-job").click()
    assert page.locator("#salvage").is_hidden()
    state=tick(page,2)
    assert state["area"]==3 and state["workStory"]==3 and state["storyDone"]==2
    walk(page,34);assert tap(page,"e")["area"]==2
    walk(page,34)
    state=tap(page,"e")
    assert state["area"]==0 and state["won"] and state["visits"]==7

    # Escape restores canvas focus synchronously, but the queued close
    # event must not steal the next deliberate keyboard selection.
    page.keyboard.press("Escape")
    assert page.evaluate("""() => new Promise(resolve => {
      const pause = document.querySelector("#pause-dialog");
      const restart = document.querySelector("#restart");
      pause.addEventListener("close", () => resolve(document.activeElement === restart), {once:true});
      pause.close();
      restart.focus();
    })""")

    # A keyboard-accessible confirmation freezes the game until a choice is made.
    restart = page.get_by_role("button", name="Restart", exact=True).first
    restart.focus()
    page.keyboard.press("Enter")
    assert page.get_by_role("dialog").is_visible()
    assert tick(page, 30)["frame"] == state["frame"]
    page.keyboard.press("Escape")
    page.wait_for_function("document.activeElement === document.querySelector('canvas')", polling=10)
    assert tick(page, 3)["won"]
    retained = page.evaluate("readState()")
    page.keyboard.press("x")
    page.keyboard.press("x")
    restart.focus()
    page.keyboard.press("Enter")
    page.get_by_role("dialog").get_by_role("button", name="Restart", exact=True).focus()
    page.keyboard.press("Enter")
    page.wait_for_function("!document.querySelector('dialog').open", polling=10)
    # The native dialog's close event is queued as a browser task.
    page.wait_for_function("document.activeElement === document.querySelector('canvas')", polling=10)
    state = tick(page, 4)
    assert state["area"] == state["punch"] == state["bench"] == state["mode"] == 0 and state["x"] == 32, state
    for field in ("visits", "won", "brick", "shutter", "seen", "gateA", "gateB", "tags", "wharfDone", "storyDone"):
        assert state[field] == retained[field], (field, retained, state)
    page.locator("#pause").click()
    assert page.locator("#checkpoint").inner_text() == "Campaign and discoveries saved."
    page.get_by_role("button", name="Resume", exact=True).click()
    # The full public opening exercises profile fields that the first stall
    # alone cannot cover. Reload only when running the actual offline file;
    # the optional about:blank inline harness has no reloadable document.
    if page.url.startswith("file:"):
        page.reload()
        page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)
        cold = tick(page, 4)
        assert cold["area"] == 0 and cold["x"] == 32, cold
        for field in ("visits", "won", "brick", "shutter", "seen", "gateA", "gateB", "tags", "wharfDone", "storyDone"):
            assert cold[field] == retained[field], (field, retained, cold)


def rapid_punches(page):
    walk(page, 342)
    hold(page, "d", 16)

    # Discard unsampled taps when the window loses focus.
    page.keyboard.press("x")
    page.keyboard.press("x")
    page.evaluate("window.dispatchEvent(new Event('blur'))")
    assert tick(page, 6)["shutter"] == 0

    page.keyboard.down("x")
    assert tick(page, 3)["shutter"] == 1
    page.keyboard.down("x")  # OS key repeat.
    button = page.get_by_role("button", name="Punch", exact=True)
    box = button.bounding_box()
    session = page.context.new_cdp_session(page)
    finger = {"id": 1, "x": box["x"] + 8, "y": box["y"] + 8}
    other = dict(finger, id=2, x=box["x"] + 24)
    session.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": [finger]})
    session.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": [finger, other]})
    session.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": [finger]})
    page.keyboard.up("x")
    assert tick(page, 4)["shutter"] == 1, "Overlapping input sources punched twice"

    # The release and both fresh presses occur between two game steps.
    session.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
    session.detach()
    page.keyboard.press("x")
    page.keyboard.press("x")
    state = tick(page, 6)
    assert state["shutter"] == 3, f"Rapid presses failed to open the shutter: {state}"

    walk(page, 397)
    tap(page, "e")
    tick(page, 30)
    walk(page, 475)
    start = page.evaluate("readState().frame")
    page.keyboard.down("e")
    charging = tick(page, 18)
    assert charging["charge"] == charging["frame"] - start and charging["mode"] == 2, charging
    page.keyboard.up("e")
    released = tick(page, 2)
    assert released["mode"] == 1 and released["charge"] == 0, released


def touch_pair(page):
    session = page.context.new_cdp_session(page)
    def point(name, ident):
        box = page.get_by_role("button", name=name, exact=True).bounding_box()
        return {"id": ident, "x": box["x"] + box["width"] / 2, "y": box["y"] + box["height"] / 2}
    def send(kind, points):
        session.send("Input.dispatchTouchEvent", {"type": kind, "touchPoints": points})

    right, jump = point("Walk right", 1), point("Jump", 2)
    start = tick(page, 1)
    send("touchStart", [right])
    tick(page, 5)
    send("touchStart", [right, jump])
    airborne = tick(page, 4)
    assert airborne["x"] > start["x"] and airborne["y"] < start["y"], airborne
    send("touchEnd", [jump])
    moving = tick(page, 5)
    assert moving["x"] > airborne["x"], moving
    send("touchCancel", [])
    stopped = tick(page, 10)
    assert stopped["x"] == moving["x"], stopped
    assert tick(page, 50)["grounded"]
    session.detach()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--html", type=Path, default=HTML)
    parser.add_argument("--inline", action="store_true", help="for managed browsers that disable file URLs")
    args = parser.parse_args()
    html = args.html.resolve(strict=True)
    errors = []
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM") or None)
        desktop = browser.new_context(viewport={"width": 1200, "height": 820}, offline=True)
        desktop.add_init_script(OBSERVE + TEST_CLOCK)
        desktop_route(open_game(desktop, html, args.inline, errors))
        desktop.close()
        mobile = browser.new_context(viewport={"width": 360, "height": 640}, has_touch=True,
                                     is_mobile=True, device_scale_factor=2, offline=True)
        mobile.add_init_script(OBSERVE + TEST_CLOCK)
        page = open_game(mobile, html, args.inline, errors)
        for width, height in [(360, 640), (640, 360), (320, 568), (568, 320)]:
            page.set_viewport_size({"width": width, "height": height})
            on_screen(page)
            if width > height:
                assert page.locator("canvas").bounding_box()["height"] >= height * .9
            touch_pair(page)
        page.get_by_role("button", name="Pause", exact=True).tap(force=True)
        assert page.get_by_role("dialog").is_visible()
        page.get_by_role("button", name="Resume", exact=True).tap(force=True)
        page.wait_for_function("document.activeElement === document.querySelector('canvas')", polling=10)
        page.keyboard.down("ArrowRight")
        tick(page, 3)
        page.evaluate("window.dispatchEvent(new Event('blur'))")
        position = tick(page, 4)["x"]
        assert tick(page, 20)["x"] == position
        page.keyboard.up("ArrowRight")
        rapid_punches(page)
        mobile.close()

        realtime = browser.new_context(offline=True)
        realtime.add_init_script(OBSERVE)
        page = open_game(realtime, html, args.inline, errors)
        start = page.evaluate("readState().x")
        page.keyboard.down("d")
        page.wait_for_function("x => readState().x >= x + 10", arg=start, timeout=3000)
        page.keyboard.up("d")
        realtime.close()
        browser.close()
    assert not errors, errors
    print("Passed offline browser playthrough: stalls, sling retry and landing, kitchen, bath, bench, steam, "
          "wharf fog bell, backtracking, restart, 60 Hz, keyboard and portrait/landscape multitouch.")


if __name__ == "__main__":
    main()
