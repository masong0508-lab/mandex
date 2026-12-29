"""Exercise the offline Wreck Run through real keyboard and touchscreen input."""
import argparse
import os
from pathlib import Path

from playwright.sync_api import sync_playwright
from browser_playthrough import HTML, OBSERVE, TEST_CLOCK, hold, on_screen, open_game, tap, tick, enter_city_hub, open_city_dispatch

KEY = "mandex.gh.wreck.v1"


def check_area(page, number):
    assert f"area {number} of 1001." in page.locator("#caption").inner_text()
    assert page.locator("#screen").get_attribute("aria-label").endswith(f"area {number}")
    assert page.evaluate("matchesFramebuffer()")


def arrive(page, number):
    assert "Wreck Run" in page.locator(".series").text_content()
    page.keyboard.down("Space")
    page.keyboard.press("e")
    assert tick(page, 3)["area"] == 4
    page.keyboard.up("Space")
    tick(page, 2)
    check_area(page, number)


def winch_arc(page):
    hold(page, "d", 8)
    page.keyboard.down("x")
    page.keyboard.down("e")
    tick(page, 32)
    page.keyboard.up("x")
    jump = page.locator('[data-bit="4"] .verb')
    assert jump.text_content() == "Lob"
    state = hold(page, "Space", 6)
    assert state["grounded"] and jump.text_content() == "Low"
    assert page.evaluate("matchesFramebuffer()")
    page.keyboard.up("e")
    assert tick(page, 2)["punch"] > 0 and jump.text_content() == "Jump"
    assert page.evaluate("k => localStorage.getItem(k)", KEY) is None


def clear_first(page):
    # The first steam pad sits under the player on entry. Charge with a
    # fresh press, release, dive, and finish any standing piers on foot.
    page.keyboard.down("e")
    assert tick(page, 12)["mode"] == 2
    assert page.locator('[data-bit="16"] .verb').text_content() == "Hold"
    assert tick(page, 30)["charge"] == 36
    assert page.locator('[data-bit="16"][data-full]').count() == 1
    page.keyboard.up("e")
    flight = tick(page, 5)
    assert not flight["grounded"] and flight["vx"] > 0, flight
    assert page.locator('[data-bit="8"] .verb').text_content() == "Dive"
    page.keyboard.down("ArrowRight")
    page.keyboard.down("x")
    for _ in range(60):
        tick(page, 10)
        if page.locator("#screen").get_attribute("aria-label").endswith("area 2"):
            break
    page.keyboard.up("x")
    page.keyboard.up("ArrowRight")
    tick(page, 2)
    check_area(page, 2)
    page.keyboard.press("Escape")
    assert "launch" in page.locator("#use-help").inner_text()
    assert "1 of 1001 cleared" in page.locator("#checkpoint").inner_text()
    page.keyboard.press("Escape")
    page.wait_for_function("document.activeElement === document.querySelector('canvas')", polling=10)


def restart(page):
    page.locator("#restart").focus()
    page.keyboard.press("Enter")
    page.locator('#restart-dialog button[value="restart"]').focus()
    page.keyboard.press("Enter")
    page.wait_for_function("document.activeElement === document.querySelector('canvas')", polling=10)
    assert tick(page, 4)["area"] == 0


def reload_game(page):
    page.reload()
    page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)


def choose_route(page):
    hold(page, "ArrowLeft", 15)
    assert tap(page, "e")["area"] == 4
    check_area(page, 1)
    assert page.get_by_role("button", name="Play", exact=True).is_visible()
    assert page.get_by_role("meter").get_attribute("aria-valuenow") == "0"
    tap(page, "Space")
    check_area(page, 101)
    assert "LANTERN WHARF" in page.locator("#location").text_content()
    assert tap(page, "x")["area"] == 0

    hold(page, "ArrowLeft", 15)
    tap(page, "e")
    tap(page, "ArrowLeft")
    check_area(page, 1001)
    assert page.get_by_role("meter").get_attribute("aria-valuenow") == "100"
    tap(page, "e")
    assert "sling" in page.locator("#caption").inner_text().lower()
    assert hold(page, "e", 40)["charge"] == 36
    assert tick(page, 1)["vx"] > 0
    assert page.evaluate("k => localStorage.getItem(k)", KEY) is None
    restart(page)


def touch_launch(page):
    use = page.locator('[data-bit="16"]')
    enter_city_hub(page, True)
    open_city_dispatch(page, True)
    page.locator("#hub-districts").tap()
    assert tick(page, 4)["area"]==5
    page.keyboard.down("ArrowRight")
    tick(page,64)
    page.keyboard.up("ArrowRight")
    use.tap(force=True)
    assert tick(page,4)["area"]==4
    assert "Lantern Row" in page.locator("#location").text_content()
    # A tap may also emit a compatibility click. It must not fire the pad.
    assert tick(page, 4)["grounded"]
    for w, h in [(320, 568), (568, 320), (360, 640), (640, 360)]:
        page.set_viewport_size({"width": w, "height": h})
        on_screen(page)
    box = use.bounding_box()
    session = page.context.new_cdp_session(page)
    point = {"id": 1, "x": box["x"] + box["width"] / 2, "y": box["y"] + box["height"] / 2}
    session.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": [point]})
    assert tick(page, 40)["charge"] == 36
    on_screen(page)
    session.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
    assert not tick(page, 3)["grounded"]
    on_screen(page)
    session.detach()


def town_roundtrip(page):
    enter_city_hub(page)
    open_city_dispatch(page)
    page.locator("#hub-districts").click()
    assert tick(page, 3)["area"] == 5
    hold(page,"ArrowRight",171)
    assert tap(page,"e")["area"] == 4
    assert page.locator("#screen").get_attribute("aria-label").endswith("property 41")
    page.keyboard.down("ArrowRight")
    page.keyboard.down("x")
    for _ in range(1200):
        if tick(page,10)["area"]==5:
            break
    page.keyboard.up("x")
    page.keyboard.up("ArrowRight")
    assert tick(page,2)["area"]==5
    key="mandex.gh.districts.v1"
    data=page.evaluate("k=>JSON.parse(localStorage.getItem(k))",key)
    assert data[2]==1 and sum(data)==1,data
    reload_game(page)
    enter_city_hub(page)
    open_city_dispatch(page)
    page.locator("#hub-districts").click()
    assert tick(page,3)["area"]==5
    hold(page,"ArrowRight",171)
    assert tap(page,"e")["area"]==4
    assert page.locator("#screen").get_attribute("aria-label").endswith("property 42")
    hold(page,"ArrowLeft",22)
    assert tap(page,"e")["area"]==5
    assert page.evaluate("k=>JSON.parse(localStorage.getItem(k))",key)==data

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--html", type=Path, default=HTML)
    html = parser.parse_args().html.resolve(strict=True)
    errors = []
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM") or None)
        desk = browser.new_context(offline=True)
        desk.add_init_script(OBSERVE + TEST_CLOCK)
        page = open_game(desk, html, False, errors)
        choose_route(page)
        arrive(page, 1)
        winch_arc(page)
        restart(page)
        arrive(page, 1)
        clear_first(page)
        assert page.evaluate("k => localStorage.getItem(k)", KEY) == "1"
        restart(page)
        arrive(page, 2)
        reload_game(page)
        arrive(page, 2)
        # A malformed legacy key must not erase the valid earned profile.
        page.evaluate("k => localStorage.setItem(k, '1002')", KEY)
        reload_game(page)
        arrive(page, 2)
        desk.close()
        # With no profile fallback, the same malformed key starts at area 1.
        invalid = browser.new_context(offline=True)
        invalid.add_init_script(OBSERVE + TEST_CLOCK + "localStorage.setItem('mandex.gh.wreck.v1','1002');")
        arrive(open_game(invalid, html, False, errors), 1)
        invalid.close()
        town=browser.new_context(offline=True)
        town.add_init_script(OBSERVE + TEST_CLOCK)
        town_roundtrip(open_game(town,html,False,errors))
        town.close()

        mobile = browser.new_context(viewport={"width": 360, "height": 640}, is_mobile=True,
                                     has_touch=True, device_scale_factor=2, offline=True)
        mobile.add_init_script(OBSERVE + TEST_CLOCK)
        touch_launch(open_game(mobile, html, False, errors))
        mobile.close()

        restricted = browser.new_context(offline=True)
        restricted.add_init_script(OBSERVE + TEST_CLOCK + """
          Object.defineProperty(window, "localStorage", {get() {throw new Error("Storage disabled");}});
        """)
        page = open_game(restricted, html, False, errors)
        arrive(page, 1)
        clear_first(page)
        restart(page)
        arrive(page, 2)
        restricted.close()
        browser.close()
    assert not errors, errors
    print("Wreck Run passed area selection, sling, launch, dive, gate crossing, restart, reload, storage fallback and mobile touch.")


if __name__ == "__main__":
    main()
