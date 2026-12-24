"""Exercise durable legacy progress through the packaged browser controls.

Only the animation clock and read-only observations are instrumented. The
earned-record route never writes game memory or imports a progress fixture.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path

from playwright.sync_api import sync_playwright

from browser_playthrough import (HTML, OBSERVE, TEST_CLOCK, enter_city_hub,
                                 enter_practice_jobs, hold, open_city_dispatch,
                                 open_game, tap, tick, walk)
from campaign_browser import CAMPAIGN_OBSERVE, finish_midnight, yard_ticks

SAVE_OBSERVE = """
const profileInstantiate = WebAssembly.instantiate.bind(WebAssembly);
WebAssembly.instantiate = async (...args) => {
  const result = await profileInstantiate(...args), e = result.instance.exports;
  window.readCampaignSave = () => ({status:e.gh_campaign_save_status(),cursor:e.gh_campaign_cursor()});
  window.readDistrictProfile = () => {
    const ptr=e.gh_profile_save_buffer();e.gh_profile_encode(ptr);
    const bytes=new Uint8Array(e.memory.buffer,ptr,e.gh_profile_save_size());
    return {cart:bytes[40],permits:Array.from(bytes.slice(74,124)),total:e.gh_town_total()};
  };
  return result;
};
"""


def context_for(browser, script=""):
    context = browser.new_context(offline=True, viewport={"width": 960, "height": 720})
    context.add_init_script(OBSERVE + TEST_CLOCK + CAMPAIGN_OBSERVE + SAVE_OBSERVE + script)
    return context


def earned_reload(browser, html, errors, output):
    context = context_for(browser)
    page = open_game(context, html, False, errors)
    page.locator("#screen").focus()
    walk(page, 78)
    assert tap(page, "e")["visits"] == 1
    earned = tick(page, 130)
    page.screenshot(path=str(output / "earned-eel.png"), full_page=True)
    storage = page.evaluate("Object.fromEntries(Object.entries(localStorage))")
    page.reload()
    page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)
    restored = tick(page, 3)
    page.screenshot(path=str(output / "cold-reload.png"), full_page=True)
    assert restored["visits"] == 1, f"Cold browser reload lost the earned eel discovery: {restored}"
    assert restored["area"] == 0 and restored["x"] == 32
    assert page.evaluate("Object.fromEntries(Object.entries(localStorage))") == storage
    page.locator("#restart").click()
    detail = page.locator("#restart-detail").inner_text()
    assert "cleared" not in detail and "keep" in detail.lower(), detail
    page.locator("#restart-dialog").get_by_role("button", name="Restart", exact=True).click()
    page.wait_for_function("document.activeElement === document.querySelector('canvas')", polling=10)
    restarted = tick(page, 4)
    assert restarted["visits"] == 1 and restarted["area"] == 0 and restarted["x"] == 32, restarted
    context.close()
    return {"name": "earned-eel-reload-and-restart", "earned": earned,
            "restored": restored, "restarted": restarted, "storage_unchanged_on_reload": True}


def failed_save_recovery(browser, html, errors, output, kind):
    prefix = "mandex.gh.profile." if kind == "profile" else "mandex.gh.campaign."
    script = """
window.saveBlocked = true;
const profileSetItem = Storage.prototype.setItem;
Storage.prototype.setItem = function(key,value) {
  if (window.saveBlocked && key.startsWith(%s)) throw new DOMException("Quota exceeded","QuotaExceededError");
  return profileSetItem.call(this,key,value);
};
""" % json.dumps(prefix)
    context = context_for(browser, script)
    page = open_game(context, html, False, errors)
    page.locator("#screen").focus()
    walk(page, 78)
    assert tap(page, "e")["visits"] == 1
    tick(page, 130)
    page.locator("#pause").click()
    assert "not saved" in page.locator("#checkpoint").inner_text()
    status = page.evaluate("readCampaignSave()")
    assert status["status"] == (1 if kind == "profile" else 2), status
    page.get_by_role("button", name="Resume", exact=True).click()
    page.wait_for_function("document.activeElement === document.querySelector('canvas')", polling=10)
    walk(page, 32)
    enter_city_hub(page)
    open_city_dispatch(page)
    assert page.locator("#hub-retry-save").is_visible()
    assert "not saved" in page.locator("#hub-campaign-save").inner_text()
    page.screenshot(path=str(output / f"{kind}-failure-visible.png"), full_page=True)
    page.evaluate("window.saveBlocked = false")
    page.locator("#hub-retry-save").click()
    assert page.locator("#hub-retry-save").is_hidden()
    assert page.locator("#hub-campaign-save").inner_text() == "Campaign and discoveries saved."
    assert page.evaluate("readCampaignSave().status") == 1
    page.reload()
    page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)
    restored = tick(page, 3)
    assert restored["visits"] == 1 and restored["area"] == 0, restored
    page.screenshot(path=str(output / f"{kind}-recovered-reload.png"), full_page=True)
    context.close()
    return {"name": f"{kind}-failure-status-and-public-retry", "campaign_status_while_failed": status,
            "restored": restored, "recovered_from_dispatch": True}


def district_cargo_reload(browser, html, errors, output):
    context = context_for(browser)
    page = open_game(context, html, False, errors)
    enter_city_hub(page)
    open_city_dispatch(page)
    page.locator("#hub-districts").click()
    assert tick(page, 3)["area"] == 5
    hold(page, "ArrowRight", 171)
    assert tap(page, "e")["area"] == 4
    assert page.locator("#screen").get_attribute("aria-label").endswith("property 41")
    page.keyboard.down("ArrowRight")
    page.keyboard.down("x")
    for _ in range(1200):
        if tick(page, 10)["area"] == 5:
            break
    page.keyboard.up("x")
    page.keyboard.up("ArrowRight")
    assert tick(page, 2)["area"] == 5
    earned = page.evaluate("readDistrictProfile()")
    assert earned["total"] == earned["permits"][2] == 1 and 0 < earned["cart"] <= 24, earned
    assert page.evaluate("readCampaignSave().cursor") == 0
    storage = page.evaluate("Object.fromEntries(Object.entries(localStorage))")
    page.screenshot(path=str(output / "district-cargo-earned.png"), full_page=True)
    page.reload()
    page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)
    tick(page, 3)
    restored = page.evaluate("readDistrictProfile()")
    receipt = {"earned": earned, "restored": restored,
               "campaign_cursor": page.evaluate("readCampaignSave().cursor")}
    (output / "district-cargo-observed.json").write_text(json.dumps(receipt, indent=2) + "\n")
    page.screenshot(path=str(output / "district-cargo-reloaded.png"), full_page=True)
    assert restored == earned, f"Cold reload lost earned district checkpoint cargo: {receipt}"
    assert receipt["campaign_cursor"] == 0
    assert page.evaluate("Object.fromEntries(Object.entries(localStorage))") == storage
    # Reuse the genuinely earned record; do not seed a cargo fixture. The
    # old permit-only key still loads while both full profile reads fail.
    page.add_init_script("""
      window.profileReadBlocked=true;
      const districtRead=Storage.prototype.getItem;
      Storage.prototype.getItem=function(key){
        if(window.profileReadBlocked&&key.startsWith('mandex.gh.profile.'))throw new Error('Profile unavailable');
        return districtRead.call(this,key);
      };
    """)
    page.reload()
    page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)
    tick(page, 3)
    unread = page.evaluate("readDistrictProfile()")
    assert unread == {**earned, "cart": 0}, unread
    enter_city_hub(page)
    open_city_dispatch(page)
    assert page.locator("#hub-retry-save").is_visible()
    page.locator("#hub-retry-save").click()
    assert page.locator("#hub-retry-save").is_visible()
    assert page.evaluate("readDistrictProfile()") == unread
    page.evaluate("window.profileReadBlocked=false")
    page.locator("#hub-retry-save").click()
    assert page.locator("#hub-retry-save").is_hidden()
    recovered = page.evaluate("readDistrictProfile()")
    assert recovered == earned, recovered
    assert page.evaluate("readCampaignSave().cursor") == 0
    assert page.evaluate("Object.fromEntries(Object.entries(localStorage))") == storage
    receipt.update({"unread_profile_legacy_only": unread, "public_retry_recovered": recovered})
    (output / "district-cargo-observed.json").write_text(json.dumps(receipt, indent=2) + "\n")
    page.screenshot(path=str(output / "district-cargo-retry-recovered.png"), full_page=True)
    context.close()
    return {"name": "public-district-delivery-cargo-cold-reload", **receipt,
            "storage_unchanged_on_reload": True}


def practice_reload(browser, html, errors, output):
    context = context_for(browser)
    page = open_game(context, html, False, errors)
    enter_practice_jobs(page)
    assert page.locator("#switch-kit").is_disabled()
    page.locator("#night-job").click()
    finish_midnight(page)
    assert page.evaluate("readCampaignSave().cursor") == 0
    page.keyboard.press("j")
    assert page.locator("#job-board").is_visible()
    assert page.locator("#job-count").text_content() == "1 / 6 cleared"
    assert page.locator("#switch-kit").is_enabled()
    page.screenshot(path=str(output / "practice-earned.png"), full_page=True)
    storage = page.evaluate("Object.fromEntries(Object.entries(localStorage))")
    page.reload()
    page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)
    tick(page, 3)
    enter_practice_jobs(page)
    restored = {"marks": page.locator("#job-count").text_content(),
                "kit_enabled": page.locator("#switch-kit").is_enabled(),
                "campaign_cursor": page.evaluate("readCampaignSave().cursor")}
    (output / "practice-observed.json").write_text(json.dumps(restored, indent=2) + "\n")
    page.screenshot(path=str(output / "practice-reloaded.png"), full_page=True)
    assert restored == {"marks": "1 / 6 cleared", "kit_enabled": True, "campaign_cursor": 0}, restored
    assert page.evaluate("Object.fromEntries(Object.entries(localStorage))") == storage
    assert page.locator("#switch-kit").inner_text() == "Equip winch"
    page.locator("#switch-kit").click()
    yard_ticks(page, 3)
    assert page.evaluate("readYard().tools") is True
    assert page.evaluate("readCampaignSave().cursor") == 0
    page.screenshot(path=str(output / "practice-re-equipped.png"), full_page=True)
    context.close()
    return {"name": "public-practice-win-cold-reload-and-re-equip", **restored,
            "re_equipped": True, "storage_unchanged_on_reload": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--html", type=Path, default=HTML)
    parser.add_argument("--output", type=Path, default=Path(__file__).parent / "output/profile")
    parser.add_argument("--case", action="append", choices=("earned", "profile", "campaign", "cargo", "practice"))
    args = parser.parse_args()
    html = args.html.resolve(strict=True)
    args.output.mkdir(parents=True, exist_ok=True)
    errors = []
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM") or None)
        results = []
        for case in args.case or ("earned", "profile", "campaign", "cargo", "practice"):
            if case in ("profile", "campaign"):
                results.append(failed_save_recovery(browser, html, errors, args.output, case))
            else:
                run = {"earned": earned_reload, "cargo": district_cargo_reload, "practice": practice_reload}[case]
                results.append(run(browser, html, errors, args.output))
        browser.close()
    assert not errors, errors
    receipt = {"html_sha256": hashlib.sha256(html.read_bytes()).hexdigest(),
               "public_controls_only": True, "game_memory_writes": False,
               "results": results, "browser_errors": errors, "pass": True}
    (args.output / "result.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print("GH_BROWSER_PROFILE_PASS " + ", ".join(result["name"] for result in results))


if __name__ == "__main__":
    main()
