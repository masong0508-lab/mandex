"""Exercise the saved campaign through the packaged offline browser game.

Only the animation clock is controlled. Fixtures enter through the production
checkpoint decoder; gameplay uses keyboard and touch events, never state writes.
"""
import argparse
import json
import math
import os
import subprocess
import traceback
from pathlib import Path

from playwright.sync_api import sync_playwright

from browser_playthrough import (HTML, OBSERVE, TEST_CLOCK, break_wall, hold,
                                 jump_wharf_gap, open_game, on_screen, tap, tick, walk)

KEY = "mandex.gh.campaign.v1"
OUTPUT = Path(__file__).resolve().parent / "output/campaign"
EVIDENCE = []
CAMPAIGN_OBSERVE = """
const campaignAssign = Object.assign;
const observedIds = new WeakMap();
let nextObservedId = 1, observedYard, observedHub;
const observedId = value => {
  if (!value) return null;
  if (!observedIds.has(value)) observedIds.set(value,nextObservedId++);
  return observedIds.get(value);
};
Object.assign = function(target,...sources) {
  const result = campaignAssign(target,...sources);
  if (result?.player && Array.isArray(result.bodies) && typeof result.step === "function") {
    observedYard = result;
    if (document.getElementById("salvage").hasAttribute("data-hub")) observedHub = result;
    window.readYard = () => {
      const result = document.getElementById("salvage").hasAttribute("data-hub") ? observedHub : observedYard;
      return {identity:observedId(result),
      job:result.job, finished:result.finished, tools:result.tools, time:result.time, score:result.score,
      held:observedId(result.held),winching:observedId(result.winching),
      street:result.bodies.filter(b=>!b.building).map(b=>({id:observedId(b),kind:b.kind,state:b.state,
        mapX:b.mapX,mapY:b.mapY,mapZ:b.mapZ})),
      player:{...result.player},
      people:result.population.people.map(a => ({id:a.id,enemy:a.enemy,
        x:a.x,y:a.y,z:a.z,state:a.state,indoors:!!a.building,
        canSee:result.population.canSee(a,result.player,Math.hypot(a.x-result.player.x,a.z-result.player.z))}))
    };};
  }
  return result;
};
const campaignInstantiate = WebAssembly.instantiate.bind(WebAssembly);
WebAssembly.instantiate = async (...args) => {
  const result = await campaignInstantiate(...args);
  const e = result.instance.exports;
  const read = ptr => {
    const bytes = new Uint8Array(e.memory.buffer);
    return ptr ? new TextDecoder().decode(bytes.subarray(ptr, bytes.indexOf(0, ptr))) : "";
  };
  window.readCampaign = () => typeof e.gh_campaign_cursor !== "function" ? null : ({
    cursor:e.gh_campaign_cursor(), levels:e.gh_campaign_cleared(),
    missions:e.gh_campaign_missions(), level:e.gh_campaign_level(),
    job:e.gh_campaign_job(), active:e.gh_campaign_active(),
    complete:e.gh_campaign_complete(), save:e.gh_campaign_save_status(),
    area:e.gh_area(), number:e.gh_wreck_number(),
    arcade:e.gh_wreck_progress(), town:e.gh_town_total(),
    prompt:read(e.gh_prompt()), percent:e.gh_route_percent()
  });
  window.encodedCampaign = () => {
    const ptr = e.gh_campaign_save_buffer();
    e.gh_campaign_encode(ptr);
    return Array.from(new Uint8Array(e.memory.buffer,ptr,16));
  };
  return result;
};
"""


def evidence(page, name):
    OUTPUT.mkdir(parents=True, exist_ok=True)
    page.screenshot(path=str(OUTPUT / f"{name}.png"), full_page=True)
    state = page.evaluate("readCampaign()")
    EVIDENCE.append({"name": name, "screenshot": f"{name}.png", "campaign": state})


def checkpoint(cursor, cart=0):
    """Independent fixture for the documented 16-byte GHC1 save format."""
    data = [71, 72, 67, 49, 1, 0, cursor & 255, cursor >> 8,
            cart & 255, cart >> 8, 0, 0]
    checksum = 2166136261
    for value in data:
        checksum = ((checksum ^ value) * 16777619) & 0xFFFFFFFF
    return data + [(checksum >> (8 * i)) & 255 for i in range(4)]


def context_for(browser, *, storage=None, script="", mobile=False):
    context = browser.new_context(offline=True,
                                  viewport={"width": 360 if mobile else 960,
                                            "height": 640 if mobile else 720},
                                  is_mobile=mobile, has_touch=mobile)
    context.add_init_script(OBSERVE + TEST_CLOCK + CAMPAIGN_OBSERVE)
    if storage is not None:
        context.add_init_script("""
          const fixtureMarker=sessionStorage.getItem("campaign-test-fixture");
          const navigation=performance.getEntriesByType("navigation")[0]?.type;
          window.campaignFixtureSetup={marker:fixtureMarker,navigation,applied:false};
          // A test marker is not durable campaign state. Never reseed on a
          // reload even if a file:// document loses its session marker.
          if (navigation!=="reload" && !fixtureMarker) {
            for (const [key,value] of Object.entries(%s)) localStorage.setItem(key,value);
            sessionStorage.setItem("campaign-test-fixture","1");
            window.campaignFixtureSetup.applied=true;
          }
        """ % json.dumps(storage))
    if script:
        context.add_init_script(script)
    return context


def checkpoint_restore(browser, html, errors):
    # A missing browser restore, an overwritten legacy key, or a decoder that
    # accepts damaged saves must change these observable results.
    legacy = {"mandex.gh.wreck.v1": "77",
              "mandex.gh.districts.v1": json.dumps([1] + [0] * 49)}
    storage = {**legacy, KEY: json.dumps(checkpoint(251, 12))}
    context = context_for(browser, storage=storage)
    page = open_game(context, html, False, errors)
    state = page.evaluate("readCampaign()")
    assert state is not None, "The packaged browser does not restore campaign checkpoints"
    assert (state["cursor"], state["levels"], state["missions"]) == (251, 250, 1), state
    assert not state["active"] and state["save"] == 1, state
    assert page.evaluate("encodedCampaign()") == checkpoint(251, 12)
    assert page.evaluate("keys => Object.fromEntries(keys.map(k => [k,localStorage.getItem(k)]))",
                         list(legacy)) == legacy
    context.close()
    invalid = checkpoint(251)
    invalid[6] ^= 1
    for value in ("not JSON", json.dumps([1, 2]), json.dumps(invalid),
                  json.dumps(checkpoint(1008))):
        context = context_for(browser, storage={KEY: value})
        page = open_game(context, html, False, errors)
        assert page.evaluate("readCampaign().cursor") == 0
        context.close()
    print("Campaign checkpoint restore rejected damaged data and preserved legacy slots.")


def wasm_checkpoint_bridge(html):
    # Exercise the actual packaged Wasm and its bounded scratch buffer before
    # a browser is available. This catches a missing export or wrong pointer.
    code = r"""
const fs=require('node:fs'),assert=require('node:assert/strict');
(async()=>{
  const html=fs.readFileSync(process.argv[1],'utf8');
  const bytes=Buffer.from(html.match(/<script id="engine"[^>]*>([\s\S]*?)<\/script>/)[1],'base64');
  const {instance}=await WebAssembly.instantiate(bytes),e=instance.exports;
  assert.equal(typeof e.gh_campaign_save_buffer,'function','The browser cannot restore its campaign save');
  e.gh_init();
  const data=JSON.parse(process.argv[2]),ptr=e.gh_campaign_save_buffer();
  new Uint8Array(e.memory.buffer,ptr,16).set(data);
  assert.equal(e.gh_campaign_restore(ptr,16),1);
  assert.equal(e.gh_campaign_cursor(),251);
  e.gh_campaign_encode(ptr);
  assert.deepEqual(Array.from(new Uint8Array(e.memory.buffer,ptr,16)),data);
  e.gh_campaign_resume();
  assert.equal(e.gh_campaign_job(),1);
  assert.equal(e.gh_campaign_restore(ptr,16),0,'An active encounter accepted a replacement checkpoint');
  console.log('Packaged Wasm checkpoint buffer round-trip and active restore guard passed.');
})().catch(e=>{console.error(e);process.exitCode=1});
"""
    subprocess.run(["node", "-e", code, str(html), json.dumps(checkpoint(251, 12))], check=True)


def storage_contract(html):
    code = r"""
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
(async()=>{
  const html=fs.readFileSync(process.argv[1],'utf8');
  const bytes=Buffer.from(html.match(/<script id="engine"[^>]*>([\s\S]*?)<\/script>/)[1],'base64');
  const {instance}=await WebAssembly.instantiate(bytes),e=instance.exports;
  const source=fs.readFileSync(process.argv[2],'utf8'),scope={Uint8Array};
  vm.runInNewContext(source.slice(0,source.indexOf('(async function play()')),scope);
  assert.equal(typeof scope.campaignCheckpoint,'function','Campaign progress has no independent browser persistence');
  const fixtures=JSON.parse(process.argv[3]),key='mandex.gh.campaign.v1';
  const records=new Map([[key,JSON.stringify(fixtures.before)],['mandex.gh.wreck.v1','77']]);
  const storage={getItem:k=>records.get(k)??null,setItem:(k,v)=>records.set(k,v)};
  e.gh_init();
  const save=scope.campaignCheckpoint(e,()=>storage);
  assert.equal(e.gh_campaign_cursor(),251);assert.equal(e.gh_campaign_save_status(),1);
  e.gh_campaign_resume();assert.equal(e.gh_campaign_begin_job(1),1);
  assert.equal(e.gh_campaign_complete_job(1),1);save.save();
  assert.deepEqual(JSON.parse(records.get(key)),fixtures.after);
  assert.equal(records.get('mandex.gh.wreck.v1'),'77');
  e.gh_init();save.restore();assert.equal(e.gh_campaign_cursor(),252);
  e.gh_init();
  const blocked=scope.campaignCheckpoint(e,()=>{throw new Error('Storage disabled')});
  assert.equal(e.gh_campaign_save_status(),2);
  e.gh_campaign_resume();assert.equal(e.gh_campaign_begin_job(0),1);
  assert.equal(e.gh_campaign_complete_job(0),1);blocked.save();
  e.gh_init();blocked.restore();assert.equal(e.gh_campaign_cursor(),1);
  assert.equal(e.gh_campaign_save_status(),2);
  e.gh_init();
  const silent=scope.campaignCheckpoint(e,()=>({getItem:()=>null,setItem:()=>{}}));
  e.gh_campaign_resume();e.gh_campaign_begin_job(0);e.gh_campaign_complete_job(0);silent.save();
  assert.equal(e.gh_campaign_save_status(),2,'Unwritten data was reported as saved');
  e.gh_init();
  let failRead=true,writes=0,old=JSON.stringify(fixtures.before);
  const transient=scope.campaignCheckpoint(e,()=>({
    getItem:()=>{if(failRead)throw new Error('Temporary read failure');return old},
    setItem:(k,v)=>{writes++;old=v}
  }));
  e.gh_campaign_resume();e.gh_campaign_begin_job(0);e.gh_campaign_complete_job(0);transient.save();
  assert.equal(writes,0,'A failed initial read permitted an overwrite');
  e.gh_campaign_suspend();failRead=false;
  assert.equal(typeof transient.retry,'function','Failed saves have no safe retry');
  assert.equal(transient.retry(),true);
  assert.equal(e.gh_campaign_cursor(),251,'Retry discarded an older higher checkpoint');
  assert.deepEqual(JSON.parse(old),fixtures.before);
  e.gh_init();let failWrite=true,final=JSON.stringify(fixtures.finalBefore);
  const ending=scope.campaignCheckpoint(e,()=>({getItem:()=>final,
    setItem:(k,v)=>{if(failWrite)throw new Error('Quota');final=v}}));
  e.gh_campaign_resume();e.gh_campaign_begin_job(5);e.gh_campaign_complete_job(5);ending.save();
  assert.equal(e.gh_campaign_save_status(),2);
  e.gh_campaign_suspend();failWrite=false;
  assert.equal(ending.retry(),true);
  assert.deepEqual(JSON.parse(final),fixtures.finalAfter);
  assert.equal(e.gh_campaign_save_status(),1);
  const {instance:second}=await WebAssembly.instantiate(bytes),a=second.exports;
  e.gh_init();a.gh_init();
  const shared=new Map([[key,JSON.stringify(fixtures.start)]]);
  const sharedStorage={getItem:k=>shared.get(k)??null,setItem:(k,v)=>shared.set(k,v)};
  const firstReader=scope.campaignCheckpoint(a,()=>sharedStorage);
  const secondReader=scope.campaignCheckpoint(e,()=>sharedStorage);
  const ptr=a.gh_campaign_save_buffer();
  new Uint8Array(a.memory.buffer,ptr,16).set(fixtures.before);
  assert.equal(a.gh_campaign_restore(ptr,16),1);
  assert.equal(firstReader.save(),true);
  e.gh_campaign_resume();assert.equal(e.gh_campaign_begin_job(0),1);
  assert.equal(e.gh_campaign_complete_job(0),1);
  assert.equal(secondReader.save(),false,'A stale reader overwrote another tab\'s newer checkpoint');
  assert.equal(e.gh_campaign_cursor(),1,'Detecting a competing save discarded the session checkpoint');
  assert.equal(e.gh_campaign_save_status(),2);
  assert.deepEqual(JSON.parse(shared.get(key)),fixtures.before);
  e.gh_campaign_suspend();assert.equal(secondReader.retry(),true);
  assert.equal(e.gh_campaign_cursor(),251);
  assert.equal(e.gh_campaign_save_status(),1);
  assert.deepEqual(JSON.parse(shared.get(key)),fixtures.before);
  console.log('Browser storage passed immediate completion save, legacy isolation, restart, blocked API, readback failure, safe retry merge, final-save recovery and competing-tab protection.');
})().catch(e=>{console.error(e);process.exitCode=1});
"""
    source = Path(__file__).resolve().parents[1] / "web/play.js"
    fixtures = {"start": checkpoint(0), "before": checkpoint(251, 12), "after": checkpoint(252, 12),
                "finalBefore": checkpoint(1006), "finalAfter": checkpoint(1007)}
    subprocess.run(["node", "-e", code, str(html), str(source), json.dumps(fixtures)], check=True)


def yard_ticks(page, frames, *keys):
    for key in keys:
        page.keyboard.down(key)
    while frames:
        count = min(frames, 6)
        page.evaluate("n => advance(1,n*1000/60)", count)
        frames -= count
    for key in reversed(keys):
        page.keyboard.up(key)


def enter_hub(page):
    assert page.locator("#enter-yard").count() == 0, "The removed top 3D shortcut returned"
    tap(page, "e")
    assert page.locator("#salvage[data-hub]").is_visible(), "Use at the market sign must enter the walkable hub"
    assert page.locator("#hub-board").is_hidden(), "The hub must open onto its street, not a menu"


def open_dispatch(page):
    yard_ticks(page, 12, "w")
    page.keyboard.press("t")
    assert page.locator("#hub-board").is_visible()


def start_campaign(page):
    enter_hub(page)
    open_dispatch(page)
    page.locator("#campaign-entry").click()
    if page.evaluate("readCampaign().job") >= 0:
        assert page.locator("#salvage").is_hidden()
        tap(page, "e")


def finish_midnight(page):
    yard_ticks(page, 3, "f")
    yard_ticks(page, 45, "q")
    yard_ticks(page, 160)
    assert page.locator("#job").text_content() == "Topple Crown Tower"
    yard_ticks(page, 16, "ArrowDown")
    yard_ticks(page, 45, "q")
    yard_ticks(page, 225)
    assert page.locator("#job").text_content() == "Job complete"


def reload_game(page):
    observe = """() => {
      const read = (storage,key) => {try{return storage().getItem(key)}catch(error){return {error:error.name}}};
      return {campaign:readCampaign(),encoded:encodedCampaign(),
        stored:read(()=>localStorage,'mandex.gh.campaign.v1'),
        fixture:read(()=>sessionStorage,'campaign-test-fixture'),
        fixtureSetup:window.campaignFixtureSetup||null};
    }"""
    before = page.evaluate(observe)
    page.reload()
    page.wait_for_function("document.querySelector('main')?.dataset.ready === 'true'", polling=25)
    EVIDENCE.append({"name": "reload-checkpoint", "before": before,
                     "after": page.evaluate(observe)})


def leave_campaign(page):
    page.keyboard.press("Escape")
    page.locator("#return-hub").click()
    assert page.locator("#salvage[data-hub]").is_visible()


def clear_property(page, cursor):
    # Follow the actual street, punch supports, and return for a missed permit.
    # No position/physics writes or direct completion calls are used.
    direction = "ArrowRight"
    previous_x = None
    greatest_percent = 0
    page.keyboard.down("x")
    page.keyboard.down(direction)
    try:
        for _ in range(240):
            page.evaluate("advance(15,1000/15)")
            state = page.evaluate("readCampaign()")
            if state["cursor"] != cursor:
                assert state["cursor"] == cursor + 1, state
                assert greatest_percent > 80, "A partial property section received campaign credit"
                return state
            greatest_percent = max(greatest_percent, state["percent"])
            x = page.evaluate("readState().x")
            wanted = direction
            if "Find the guard" in state["prompt"] and (x == previous_x or direction == "ArrowLeft"):
                wanted = "ArrowLeft" if x > 45 else "ArrowRight"
            elif direction == "ArrowLeft":
                wanted = "ArrowRight"
            if wanted != direction:
                page.keyboard.up(direction)
                direction = wanted
                page.keyboard.down(direction)
            previous_x = x
    finally:
        page.keyboard.up(direction)
        page.keyboard.up("x")
    raise AssertionError(f"Property did not complete through normal controls: {page.evaluate('readCampaign()')}")


def opening_gameplay(browser, html, errors):
    # Catches lost win-before-Continue saves, rebuild credit loss, ticket leaks,
    # partial property credit, and input leaking from the 3D handoff.
    context = context_for(browser)
    page = open_game(context, html, False, errors)
    on_screen(page)
    start_campaign(page)
    assert page.locator("#salvage[data-campaign]").is_visible()
    assert page.evaluate("readCampaign().cursor") == 0
    page.keyboard.press("j")
    assert page.locator("#day-job").is_disabled()
    page.locator("#menu-resume").click()
    page.keyboard.press("Escape")
    assert page.locator("#salvage[data-hub]").is_visible()
    assert page.evaluate("readCampaign().cursor") == 0
    open_dispatch(page)
    page.locator("#campaign-entry").click()
    tap(page, "e")
    finish_midnight(page)
    state = page.evaluate("readCampaign()")
    assert (state["cursor"], state["missions"]) == (1, 1), state
    assert page.evaluate("key => JSON.parse(localStorage.getItem(key))", KEY) == page.evaluate("encodedCampaign()")
    evidence(page, "mission-01-cleared-and-saved")
    page.keyboard.press("j")
    assert page.locator("#punches .won").count() == 0, "A campaign clear stamped an optional practice job"
    page.locator("#menu-resume").click()
    page.keyboard.press("r")
    yard_ticks(page, 2)
    assert page.evaluate("readYard().finished") == 0
    assert page.locator("#next-job").is_visible(), "Rebuild discarded an already-earned campaign clear"
    page.keyboard.down("e")
    page.locator("#next-job").click()
    tick(page, 4)
    assert page.evaluate("readCampaign().number") == 1
    assert page.evaluate("readState().mode") == 0, "Held 3D input launched the next property"
    page.keyboard.up("e")
    evidence(page, "property-0001")
    state = clear_property(page, 1)
    assert state["number"] == 2 and state["levels"] == 1, state
    assert state["town"] == state["arcade"] == 0, state
    reload_game(page)
    assert page.evaluate("readCampaign().cursor") == 2
    start_campaign(page)
    assert page.evaluate("readCampaign().number") == 2
    leave_campaign(page)
    assert page.evaluate("readCampaign().cursor") == 2
    context.close()
    print("Campaign opening passed real 3D win, immediate save, rebuild, real property clear and reload.")


def boundary_routes(browser, html, errors):
    # Literal expectations exercise every block end, including property 251's
    # location in the middle of a street and the one-property final block.
    cases = [(250, 250, 251, 1, "Dawn Express"),
             (501, 500, 502, 2, "Foundry Chimes"),
             (752, 750, 753, 3, "Domino Docks"),
             (1003, 1000, 1004, 4, "Glass Arcade"),
             (1005, 1001, 1006, 5, "Rush Hour")]
    for cursor, number, after, job, title in cases:
        context = context_for(browser, storage={KEY: json.dumps(checkpoint(cursor))})
        page = open_game(context, html, False, errors)
        start_campaign(page)
        assert page.evaluate("readCampaign().number") == number
        state = clear_property(page, cursor)
        assert (state["cursor"], state["job"], state["area"]) == (after, job, 6), state
        assert page.locator("#salvage").is_hidden(), "A boundary skipped its physical mission briefing"
        evidence(page, f"property-{number:04d}-mission-briefing")
        tap(page, "e")
        assert page.locator("#salvage[data-campaign]").is_visible()
        assert title in page.locator("#job-ticket").text_content()
        page.keyboard.press("Escape")
        assert page.locator("#salvage[data-hub]").is_visible()
        assert page.evaluate("readCampaign().cursor") == after
        context.close()
    print("Campaign passed all five final-section boundaries and their required 3D jobs.")


def finish_middle_mission(page, job):
    """Use the proven practice controls at the same observable mission phase."""
    assert page.evaluate("readYard().job") == job
    assert not page.evaluate("readYard().finished")
    if job in (1, 2):
        page.keyboard.press("j")
        assert page.locator("#job-board").is_visible()
        assert page.locator("#switch-kit").is_enabled()
        page.locator("#switch-kit").click()
        assert page.evaluate("readYard().tools")
        # Campaign entry has already advanced a few normal ticks. Express
        # 08 moves, so align its phase before using the practice input route.
        phase = 36 if job == 1 else 12
        current = page.evaluate("readYard().time * 60")
        assert 0 <= current <= phase, current
        yard_ticks(page, round(phase - current))
        assert abs(page.evaluate("readYard().time * 60") - phase) < 1e-5
        assert page.locator("#target").text_content() == ("Q · Express 08" if job == 1 else "Q · Weight")
    else:
        assert not page.evaluate("readYard().tools")
    if job == 1:
        page.keyboard.down("q")
        yard_ticks(page, 40)
        assert page.locator("#job").text_content() == "Break into Bay 08"
        assert page.locator("#dock-marker").is_visible()
        yard_ticks(page, 14, "ArrowDown")
        yard_ticks(page, 22)
        page.keyboard.up("q")
        yard_ticks(page, 30)
        assert page.locator("#tally .won").count() == 1
        yard_ticks(page, 184)
        assert page.locator("#job").text_content() == "Delivery made"
    elif job == 2:
        page.keyboard.down("q")
        yard_ticks(page, 42)
        yard_ticks(page, 8, "ArrowLeft")
        yard_ticks(page, 4, "ArrowDown")
        yard_ticks(page, 25)
        page.keyboard.up("q")
        yard_ticks(page, 65)
        assert page.locator("#job").text_content() == "Ring the teal bell"
        assert page.locator("#tally .won").count() == 1
        page.keyboard.down("q")
        yard_ticks(page, 50)
        yard_ticks(page, 14, "ArrowRight")
        yard_ticks(page, 25)
        page.keyboard.up("q")
        yard_ticks(page, 104)
        assert page.locator("#job").text_content() == "Both bells rung"
    elif job == 3:
        yard_ticks(page, 11, "ArrowLeft")
        yard_ticks(page, 45, "q")
        yard_ticks(page, 265)
        assert page.locator("#job").text_content() == "Tip the teal row"
        assert page.locator("#tally .won").count() == 1
        yard_ticks(page, 29, "ArrowRight")
        yard_ticks(page, 45, "q")
        yard_ticks(page, 425)
        assert page.locator("#job").text_content() == "Warehouse down"
    else:
        yard_ticks(page, 45, "q")
        yard_ticks(page, 235)
        assert page.locator("#tally .won").count() == 1
        yard_ticks(page, 49, "ArrowRight")
        yard_ticks(page, 45, "q")
        yard_ticks(page, 280)
        assert page.locator("#job").text_content() == "Arcade cleared"
    assert page.evaluate("readYard().finished") > 0
    assert page.locator("#tally .won").count() == 2


def middle_handoffs(browser, html, errors):
    # Restored boundaries independently cover all four middle missions. No
    # fixture claims to have played the intervening 1,000 properties.
    cases = [(1, 251, 252, 250, 251, "Dawn Express"),
             (2, 502, 503, 500, 501, "Foundry Chimes"),
             (3, 753, 754, 750, 751, "Domino Docks"),
             (4, 1004, 1005, 1000, 1001, "Glass Arcade")]

    def earned(page, job, cursor, properties):
        state = page.evaluate("readCampaign()")
        assert (state["cursor"], state["missions"], state["levels"]) == (cursor, job + 1, properties), state
        assert state["arcade"] == state["town"] == 0, state
        assert page.evaluate("encodedCampaign()") == checkpoint(cursor, 12)
        assert page.evaluate("key => JSON.parse(localStorage.getItem(key))", KEY) == checkpoint(cursor, 12)

    for job, before, after, properties, number, title in cases:
        context = context_for(browser, storage={KEY: json.dumps(checkpoint(before, 12))})
        page = open_game(context, html, False, errors)
        start_campaign(page)
        assert page.locator("#salvage[data-campaign]").is_visible()
        assert title in page.locator("#job-ticket").text_content()
        finish_middle_mission(page, job)
        earned(page, job, after, properties)
        evidence(page, f"mission-0{job + 1}-immediate-save")
        page.keyboard.press("j")
        assert page.locator("#punches .won").count() == 0, "Campaign credit leaked into practice stamps"
        page.locator("#menu-resume").click()
        page.keyboard.press("r")
        yard_ticks(page, 2)
        assert not page.evaluate("readYard().finished")
        assert page.locator("#next-job").is_visible(), "Rebuild lost the already-earned Continue"
        earned(page, job, after, properties)
        page.keyboard.down("e")
        page.locator("#next-job").click()
        tick(page, 4)
        assert page.evaluate("readCampaign().number") == number
        assert page.evaluate("readState().mode") == 0, "Held mission input launched the next property"
        page.keyboard.up("e")
        earned(page, job, after, properties)
        evidence(page, f"mission-0{job + 1}-continue-property-{number:04}")
        leave_campaign(page)
        earned(page, job, after, properties)
        if job == 1:
            # Lose only the harness marker, never the earned game save. This
            # catches a fixture that silently overwrites progress on reload.
            page.evaluate("sessionStorage.removeItem('campaign-test-fixture')")
        reload_game(page)
        earned(page, job, after, properties)
        start_campaign(page)
        assert page.evaluate("readCampaign().number") == number
        earned(page, job, after, properties)
        evidence(page, f"mission-0{job + 1}-reload-property-{number:04}")
        context.close()

    # Leaving a rebuilt earned mission is a distinct exit from Continue.
    # Its immediate save must survive both the hub and a full reload.
    context = context_for(browser, storage={KEY: json.dumps(checkpoint(251, 12))})
    page = open_game(context, html, False, errors)
    start_campaign(page)
    finish_middle_mission(page, 1)
    earned(page, 1, 252, 250)
    page.keyboard.press("r")
    yard_ticks(page, 2)
    assert not page.evaluate("readYard().finished")
    assert page.locator("#next-job").is_visible()
    page.keyboard.press("Escape")
    assert page.locator("#salvage[data-hub]").is_visible()
    earned(page, 1, 252, 250)
    reload_game(page)
    earned(page, 1, 252, 250)
    start_campaign(page)
    assert page.evaluate("readCampaign().number") == 251
    earned(page, 1, 252, 250)
    evidence(page, "mission-02-rebuilt-leave-reload-property-0251")
    context.close()
    print("Four middle missions passed physical clears, immediate saves, rebuilt Continue, property handoffs and reload; Dawn also passed rebuilt Leave.")


def final_mission(browser, html, errors):
    context = context_for(browser, storage={KEY: json.dumps(checkpoint(1006))})
    page = open_game(context, html, False, errors)
    start_campaign(page)
    page.keyboard.press("j")
    assert page.locator("#switch-kit").is_enabled()
    assert page.locator("#punches .won").count() == 0
    page.locator("#menu-resume").click()
    assert not page.evaluate("readYard().tools")
    yard_ticks(page, 45, "q")
    yard_ticks(page, 585)
    assert page.locator("#job").text_content() == "All three down"
    assert page.evaluate("readCampaign().cursor") == 1007
    assert page.evaluate("key => JSON.parse(localStorage.getItem(key))[6]", KEY) == 239
    evidence(page, "mission-06-cleared-and-saved")
    page.locator("#next-job").click()
    state = page.evaluate("readCampaign()")
    assert state["complete"] and state["area"] == 6, state
    evidence(page, "campaign-ending")
    tap(page, "e")
    assert page.locator("#salvage[data-hub]").is_visible()
    assert page.evaluate("readCampaign().complete")
    reload_game(page)
    assert page.evaluate("readCampaign().complete")
    start_campaign(page)
    assert page.evaluate("readCampaign().area") == 6
    assert page.evaluate("readCampaign().complete")
    context.close()
    print("Campaign finale passed real Rush Hour clear, saved ending and return to the hub.")


def hub_and_practice(browser, html, errors):
    context = context_for(browser)
    page = open_game(context, html, False, errors)
    enter_hub(page)
    evidence(page, "hub-street-and-dispatch-sign")
    assert page.locator("#dock-marker").is_visible()
    # Approach an outdoor resident using the real movement and look controls.
    # A passing neighbour can become the closer target; the dialogue must
    # match the resident indicated by the actual interaction prompt.
    talk_name = None
    for _ in range(35):
        yard = page.evaluate("readYard()")
        player = yard["player"]
        person = next(a for a in yard["people"] if a["id"] == 0)
        dx, dz = person["x"] - player["x"], person["z"] - player["z"]
        distance = math.hypot(dx, dz)
        delta = (math.atan2(dx, dz) - player["yaw"] + math.pi) % (2 * math.pi) - math.pi
        if abs(delta) > .08:
            yard_ticks(page, max(1, round(abs(delta) / .026)), "ArrowRight" if delta > 0 else "ArrowLeft")
        elif distance <= 2.8 and person["canSee"]:
            prompt = page.locator("#hub-use").text_content()
            assert prompt.startswith("Talk · "), prompt
            talk_name = prompt.removeprefix("Talk · ")
            page.keyboard.press("t")
            break
        else:
            yard_ticks(page, max(1, min(24, round((distance - 2.1) / 9 * 60))), "w")
    assert page.locator("#hub-dialogue").is_visible(), page.evaluate("readYard()")
    dialogue = page.locator("#hub-dialogue").text_content()
    assert talk_name and dialogue.startswith(talk_name + ":"), (talk_name, dialogue)
    assert page.evaluate("readCampaign().cursor") == 0
    evidence(page, "hub-resident-conversation")
    page.keyboard.press("r")
    open_dispatch(page)
    assert page.locator("#campaign-label").text_content() == "Start campaign"
    evidence(page, "hub-dispatch")
    page.locator("#hub-practice").click()
    assert page.locator("#job-board").is_visible()
    assert page.locator(".job-cards button").count() == 6
    page.locator("#night-job").click()
    finish_midnight(page)
    assert page.evaluate("readCampaign().cursor") == 0, "Practice completion advanced the campaign"
    page.keyboard.press("Escape")
    assert page.locator("#salvage[data-hub]").is_visible()
    assert page.evaluate("readCampaign().active") == 0
    context.close()
    print("Physical hub, resident conversation, dispatch and practice-credit isolation passed.")


def hub_wreckage(browser, html, errors):
    saved = checkpoint(251, 12)
    context = context_for(browser, storage={KEY: json.dumps(saved)})
    page = open_game(context, html, False, errors)
    enter_hub(page)
    original = page.evaluate("readYard()")
    inventory = [body["id"] for body in original["street"]]
    sign = next(body for body in original["street"]
                if body["kind"] == "crate" and body["mapX"] == 0 and body["mapZ"] == -10)
    assert sign["state"] == "fixed"

    # Equip the earned kit through its ordinary practice menu, then return
    # to the existing hub. The hub itself must never acquire practice stamps.
    open_dispatch(page)
    page.locator("#hub-practice").click()
    assert page.locator("#job-board").is_visible()
    assert page.locator("#switch-kit").is_enabled()
    page.locator("#switch-kit").click()
    page.keyboard.press("Escape")
    assert page.evaluate("readYard().identity") == original["identity"]
    assert page.evaluate("readYard().tools")
    page.keyboard.down("q")
    # Returning from the menu resets the frontend animation clock. Its first
    # callback seeds that clock; allow the full physical .34-second pull after
    # it, instead of counting the discarded callback as simulation time.
    yard_ticks(page, 38)
    carried = page.evaluate("readYard()")
    assert carried["held"] == sign["id"], "The normal winch must lift the actual dispatch sign"
    assert carried["score"] > 0
    evidence(page, "hub-finite-sign-carried")
    page.keyboard.press("Escape")
    page.keyboard.up("q")
    assert page.locator("#salvage").is_hidden()
    enter_hub(page)

    def retained():
        current = page.evaluate("readYard()")
        assert current["identity"] == original["identity"], "Travel recreated the hub"
        assert [body["id"] for body in current["street"]] == inventory, "Travel replenished or orphaned finite street bodies"
        assert current["held"] is None and current["winching"] is None, "An exited scene retained a held prop"
        assert next(body for body in current["street"] if body["id"] == sign["id"])["state"] != "fixed"
        assert current["score"] == carried["score"], "Travel reset or duplicated already-earned salvage rewards"
        assert page.evaluate("readCampaign().cursor") == 251
        assert page.evaluate("encodedCampaign()") == saved
        assert page.evaluate("key => JSON.parse(localStorage.getItem(key))", KEY) == saved
        return current

    paused = retained()
    evidence(page, "hub-wreckage-after-original-story-return")
    page.locator("#hub-use").click()
    assert page.locator("#hub-board").is_visible()
    page.locator("#hub-practice").click()
    assert page.locator("#job-board").is_visible()
    assert page.locator("#punches .won").count() == 0
    page.locator("#menu-resume").click()
    yard_ticks(page, 30)
    page.keyboard.press("Escape")
    assert retained()["time"] == paused["time"], "A paused hub kept simulating during a mission"
    page.locator("#hub-use").click()
    page.locator("#campaign-entry").click()
    tap(page, "e")
    assert page.locator("#salvage[data-campaign]").is_visible()
    assert page.evaluate("readYard().job") == 1
    page.keyboard.press("Escape")
    assert retained()["time"] == paused["time"]
    evidence(page, "hub-wreckage-after-campaign-return")
    page.keyboard.press("r")
    yard_ticks(page, 2)
    rebuilt = page.evaluate("readYard()")
    assert rebuilt["identity"] != original["identity"]
    assert rebuilt["score"] == 0
    assert len(rebuilt["street"]) == len(inventory)
    assert all(body["state"] == "fixed" for body in rebuilt["street"] if body["mapZ"] == -10)
    assert page.evaluate("encodedCampaign()") == saved
    reload_game(page)
    enter_hub(page)
    assert page.evaluate("readYard().score") == 0
    assert page.evaluate("encodedCampaign()") == saved
    context.close()
    print("Hub wreckage retained real identities and rewards across story, practice and campaign travel; held props dropped safely, while explicit Rebuild and reload reset the scene.")


def touch_dispatch(browser, html, errors):
    context = context_for(browser, mobile=True)
    page = open_game(context, html, False, errors)
    assert page.locator("#enter-yard").count() == 0
    page.locator('[data-bit="16"]').tap(force=True)
    tick(page, 3)
    assert page.locator("#salvage[data-hub]").is_visible()
    pad = page.locator("#stick").bounding_box()
    client = context.new_cdp_session(page)
    point = {"x": pad["x"] + pad["width"] / 2,
             "y": pad["y"] + pad["height"] / 2 - 32}
    client.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": [point]})
    yard_ticks(page, 12)
    client.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
    page.locator("#hub-use").tap(force=True)
    assert page.locator("#hub-board").is_visible()
    for selector in ("#campaign-entry", "#hub-original", "#hub-practice", "#hub-districts", "#hub-explore"):
        rect = page.locator(selector).bounding_box()
        assert rect and rect["width"] >= 44 and rect["height"] >= 44, (selector, rect)
        assert 0 <= rect["x"] and rect["x"] + rect["width"] <= 361, (selector, rect)
    evidence(page, "touch-hub-dispatch")
    page.locator("#campaign-entry").tap()
    assert page.evaluate("readCampaign().job") == 0
    page.locator('[data-bit="16"]').tap(force=True)
    tick(page, 3)
    assert page.locator("#salvage[data-campaign]").is_visible()
    page.locator("#leave").tap(force=True)
    assert page.locator("#salvage[data-hub]").is_visible()
    assert page.evaluate("readCampaign().cursor") == 0
    context.close()
    print("Portrait touch passed market entry, walking, dispatch, campaign entry and safe return.")


def cold_story_restored_kit(browser, html, errors):
    # Walk the original opening from a fresh browser session. Entering the Hub
    # first would initialize the kit and hide a cold direct-story regression.
    saved = checkpoint(251, 12)
    context = context_for(browser, storage={KEY: json.dumps(saved)})
    page = open_game(context, html, False, errors)
    assert page.evaluate("typeof readYard") == "undefined"
    break_wall(page, 362, "shutter")
    walk(page, 397); tap(page, "e"); tick(page, 30)
    walk(page, 475); hold(page, "e", 40); tick(page, 60)
    walk(page, 661)
    assert tap(page, "e")["won"]
    walk(page, 748)
    landed = tick(page, 30)
    assert landed["grounded"] and landed["y"] == 159, landed
    assert tap(page, "e")["area"] == 2
    for gate in (254, 574):
        walk(page, gate - 20); hold(page, "d", 20)
        for _ in range(3):
            tap(page, "x")
        if gate == 254:
            walk(page, 432); tap(page, "e"); tick(page, 40)
            walk(page, 408)
            jump_wharf_gap(page, "ArrowLeft")
            jump_wharf_gap(page, "ArrowLeft")
            tap(page, "e")
            jump_wharf_gap(page, "ArrowRight")
            jump_wharf_gap(page, "ArrowRight")
            walk(page, 508); tap(page, "e")
            walk(page, 474); tap(page, "e")
            walk(page, 432); tap(page, "e"); tick(page, 40)
    walk(page, 690); tap(page, "e")
    walk(page, 816); tap(page, "e")
    assert page.evaluate("readState().wharfDone") == 1
    assert page.evaluate("readState().storyDone") == 2
    walk(page, 869)
    before = page.evaluate("readState()")
    assert page.evaluate("typeof readYard") == "undefined", "The cold route visited a 3D scene early"
    tap(page, "e")
    assert page.locator("#salvage").is_visible()
    assert "Chapter 3" in page.locator("#job-ticket").text_content()
    page.keyboard.press("j")
    assert page.locator("#job-board").is_visible()
    assert page.locator("#switch-kit").is_enabled(), "Cold original-story entry lost the saved campaign kit"
    assert page.locator("#punches .won").count() == 0
    page.locator("#switch-kit").click()
    assert page.evaluate("readYard().tools")
    assert page.evaluate("encodedCampaign()") == saved
    assert not page.evaluate("readCampaign().active")
    evidence(page, "cold-original-story-restored-kit")
    page.keyboard.press("Escape")
    assert page.locator("#salvage").is_hidden()
    assert page.evaluate("readState()") == before
    assert page.evaluate("encodedCampaign()") == saved
    context.close()
    print("Cold original-story entry restored earned equipment without visiting the Hub or awarding practice/campaign credit.")


def restored_kit_and_renderer_failure(browser, html, errors):
    context = context_for(browser, storage={KEY: json.dumps(checkpoint(251))})
    page = open_game(context, html, False, errors)
    start_campaign(page)
    assert "Dawn Express" in page.locator("#job-ticket").text_content()
    page.keyboard.press("j")
    assert page.locator("#switch-kit").is_enabled(), "Restored campaign progress lost its earned kit"
    assert page.locator("#punches .won").count() == 0, "Restoring campaign progress fabricated practice stamps"
    page.locator("#switch-kit").click()
    assert page.evaluate("readYard().tools")
    context.close()
    context = context_for(browser)
    page = open_game(context, html, False, errors)
    enter_hub(page)
    open_dispatch(page)
    page.locator("#campaign-entry").click()
    page.evaluate("""() => {
      document.querySelector('#yard canvas').dispatchEvent(new Event('webglcontextlost',{cancelable:true}));
      const original=HTMLCanvasElement.prototype.getContext;
      HTMLCanvasElement.prototype.getContext=function(type,...args){
        return type==='webgl2'?null:original.call(this,type,...args);
      };
    }""")
    tap(page, "e")
    assert page.locator("#salvage-error").is_visible()
    assert page.evaluate("readCampaign().cursor") == 0
    assert page.evaluate("readCampaign().job") == 0
    page.locator("#go-back").click()
    assert page.locator("#salvage").is_hidden()
    assert page.evaluate("readCampaign().cursor") == 0
    assert not page.evaluate("readCampaign().active")
    context.close()
    print("Reload preserved the campaign kit; mandatory renderer failure kept the pending mission.")


def retry_save_ui(browser, html, errors):
    script = """
      window.allowCampaignReads=false;
      const campaignGet=Storage.prototype.getItem;
      Storage.prototype.getItem=function(key){
        if(key==='mandex.gh.campaign.v1'&&!window.allowCampaignReads)throw new Error('Temporary read failure');
        return campaignGet.call(this,key);
      };
    """
    context = context_for(browser, storage={KEY: json.dumps(checkpoint(251, 12))}, script=script)
    page = open_game(context, html, False, errors)
    enter_hub(page)
    open_dispatch(page)
    assert page.locator("#hub-retry-save").is_visible()
    assert page.evaluate("readCampaign().save") == 2
    before = page.evaluate("readYard().player")
    page.evaluate("window.allowCampaignReads=true")
    page.locator("#hub-retry-save").click()
    assert page.evaluate("readCampaign().cursor") == 251
    assert page.evaluate("readCampaign().save") == 1
    assert page.evaluate("encodedCampaign()") == checkpoint(251, 12)
    assert page.evaluate("readYard().player") == before, "Retry moved the player out of the hub"
    assert page.locator("#hub-board").is_visible()
    assert page.locator("#hub-retry-save").is_hidden()
    assert page.locator("#campaign-label").text_content() == "Continue campaign"
    evidence(page, "hub-save-recovered")
    context.close()
    print("Hub Retry Save safely reconciled a higher checkpoint without leaving the city.")


def main():
    global OUTPUT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--html", type=Path, default=HTML)
    cases = {"checkpoint": checkpoint_restore, "hub": hub_and_practice,
             "hub-wreckage": hub_wreckage,
             "touch": touch_dispatch, "opening": opening_gameplay,
             "boundaries": boundary_routes, "middle-handoffs": middle_handoffs,
             "finale": final_mission,
             "recovery": retry_save_ui, "kit-renderer": restored_kit_and_renderer_failure,
             "cold-story-kit": cold_story_restored_kit}
    parser.add_argument("--case", choices=["all", "codec", "storage", *cases], default="all")
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args()
    OUTPUT = args.output
    html = args.html.resolve(strict=True)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    report = {"html": str(html), "requested": args.case, "status": "running", "passed": [],
              "failures": {}, "evidence": EVIDENCE}
    try:
        if args.case in ("all", "codec"):
            wasm_checkpoint_bridge(html)
            report["passed"].append("codec")
        if args.case in ("all", "storage"):
            storage_contract(html)
            report["passed"].append("storage")
        if args.case not in ("codec", "storage"):
            errors = []
            with sync_playwright() as pw:
                browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM") or None,
                                             args=["--enable-unsafe-swiftshader"])
                try:
                    for name, run in cases.items():
                        if args.case in ("all", name):
                            first_error = len(errors)
                            try:
                                run(browser, html, errors)
                                assert len(errors) == first_error, errors[first_error:]
                            except Exception:
                                report["failures"][name] = traceback.format_exc()
                                print(f"Campaign case {name} failed:\n{report['failures'][name]}", flush=True)
                                for context in browser.contexts:
                                    if context.pages:
                                        try:
                                            evidence(context.pages[-1], "failed-" + name)
                                        except Exception:
                                            pass
                            else:
                                report["passed"].append(name)
                            finally:
                                # Every case owns independent contexts. Close
                                # failed cases before exercising the next route.
                                for context in browser.contexts:
                                    context.close()
                finally:
                    browser.close()
            assert not report["failures"], report["failures"]
            assert not errors, errors
        report["status"] = "passed"
    except Exception as error:
        report.update(status="failed", error=str(error))
        raise
    finally:
        (OUTPUT / "results.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
