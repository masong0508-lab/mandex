#!/usr/bin/env python3
"""Canvas replay controls on desktop/phone; physical clear and unchanged saves."""
import argparse
import hashlib
import json
import os
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
INIT = """window.requestAnimationFrame=()=>0;
try{localStorage.clear()}catch(_){}
window.__replayWrites=0;
const originalSetItem=Storage.prototype.setItem;
Storage.prototype.setItem=function(...args){window.__replayWrites++;return originalSetItem.apply(this,args)};
"""
HARNESS = r"""() => {
  muted=true;Object.assign(OPT(),{muted:true,fight:false,collapse:true,performance:'quality',renderScale:1});
  load(-1,{name:'Replay control fixture',custom:true,men:2,walk:true,build(){
    rect(0,59,120,1,STEEL);tgt(24,59,'thrower',2);rect(48,52,4,7,WOOD);
  }});
  layoutTick();camTick(0);frameDt=0;draw();
  function point(x,y){const r=cv.getBoundingClientRect();return {x:r.left+x*r.width/W,y:r.top+y*r.height/H}}
  function worldPoint(x,y){const p=toScreen(x,y);return point(p[0],p[1])}
  function bufferHash(array){let hash=2166136261;for(const n of new Uint8Array(array.buffer))hash=Math.imul(hash^n,16777619)>>>0;return hash}
  function core(){return JSON.stringify({state,level,men,score,time,winT,loseT,freeze,slow,seed:simulationSeed,
    man:[man.mode,man.x,man.y,man.vx,man.vy,man.inf,man.bel,man.wt,man.pwr],
    targets:targets.map(t=>[t.x,t.y,t.alive,t.hp,t.cd,t.wind,t.face,t.blink]),
    cells:[grid,hp,brk,ox,oy,ovx,ovy].map(bufferHash),lv:{...lv}})}
  function snapshot(){return {state,mode:man.mode,men,score,level,customWins:ST().customWins,
    active:REPLAY.active,ended:REPLAY.ended,played:REPLAY.played,ticks:REPLAY.ticks,
    speed:REPLAY.speed,partial:REPLAY.partial,label:replayLabel(),writes:window.__replayWrites,
    progress:JSON.stringify(PD),disk:localStorage.getItem(SAVE_KEY),core:core(),
    size:[W,H],canvas:[cv.width,cv.height],buttons:hits.map(h=>[h.x,h.y,h.w,h.h])}}
  window.__replayLive={snapshot,worldPoint,
    tick(n){for(let i=0;i<n;i++){webNextDraw=-Infinity;loop(last+1000/60)}return snapshot()},
    paint(){frameDt=0;draw();return snapshot()},
    button(kind){draw();const fn=kind==='start'?replayStart:kind==='speed'?replaySpeed:kind==='again'?replayRestart:replayStop;
      const b=hits.find(h=>h.fn===fn);if(!b)throw Error('missing replay button '+kind);return point(b.x+b.w/2,b.y+b.h/2)},
  };
  return snapshot();
}"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out-dir", type=Path, required=True)
    parser.add_argument("--browser", default=os.environ.get("CHROMIUM"))
    args = parser.parse_args()
    out = args.out_dir
    out.mkdir(parents=True, exist_ok=True)
    reports = []
    with sync_playwright() as p:
        launch = {"headless": True}
        if args.browser:
            launch["executable_path"] = args.browser
        browser = p.chromium.launch(**launch)
        for width, height in [(960, 540), (390, 844)]:
            page = browser.new_page(viewport={"width": width, "height": height},
                                    device_scale_factor=1, has_touch=height > width)
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.add_init_script(INIT)
            page.goto((ROOT / "web/index.html").as_uri(), wait_until="load")
            initial = page.evaluate(HARNESS)
            page.evaluate("__replayLive.tick(2)")
            start = page.evaluate("__replayLive.worldPoint(man.x,man.y)")
            end = page.evaluate("__replayLive.worldPoint(108,362)")
            page.mouse.move(start["x"], start["y"])
            page.mouse.down()
            page.mouse.move(end["x"], end["y"], steps=5)
            page.mouse.up()
            assert page.evaluate("man.mode") == "fly"
            for _ in range(20):
                result = page.evaluate("__replayLive.tick(12)")
                if result["state"] == "win":
                    break
            assert result["state"] == "win" and result["customWins"] == 1, result
            result = page.evaluate("__replayLive.paint()")
            assert not result["partial"] and result["ticks"] > 100, result
            source = {key: result[key] for key in ["progress", "disk", "writes", "core"]}
            for x, y, w, h in result["buttons"]:
                assert 0 <= x < x+w <= result["size"][0] and 0 <= y < y+h <= result["size"][1]
            for i, first in enumerate(result["buttons"]):
                for second in result["buttons"][i+1:]:
                    x, y, w, h = first
                    a, b, c, d = second
                    assert x+w <= a or a+c <= x or y+h <= b or b+d <= y, (first, second)
            page.screenshot(path=str(out / f"results-{width}x{height}.png"))

            def click(kind):
                position = page.evaluate("kind=>__replayLive.button(kind)", kind)
                if height > width:
                    page.touchscreen.tap(position["x"], position["y"])
                else:
                    page.mouse.click(position["x"], position["y"])

            click("start")
            assert page.evaluate("REPLAY.active")
            click("speed")
            click("speed")
            before = page.evaluate("REPLAY.played")
            quarter = page.evaluate("__replayLive.tick(8)")
            assert quarter["speed"] == 2 and quarter["played"]-before == 2, quarter
            page.keyboard.press("r")
            page.keyboard.press("n")
            page.keyboard.press("Space")
            page.screenshot(path=str(out / f"quarter-speed-{width}x{height}.png"))
            for _ in range(100):
                playback = page.evaluate("__replayLive.tick(16)")
                if playback["ended"]:
                    break
            assert playback["ended"] and playback["played"] == result["ticks"], playback
            for key in ["progress", "disk", "writes"]:
                assert playback[key] == source[key], (key, playback, source)
            page.screenshot(path=str(out / f"clip-ended-{width}x{height}.png"))
            click("again")
            restarted = page.evaluate("__replayLive.tick(4)")
            assert restarted["active"] and restarted["played"] == 1 and not restarted["ended"]
            click("return")
            restored = page.evaluate("__replayLive.paint()")
            assert not restored["active"]
            for key, value in source.items():
                assert restored[key] == value, (key, restored, source)
            assert not errors, errors
            reports.append({"viewport": [width, height], "status": "passed", "recorded_ticks": result["ticks"],
                            "recorded_events": page.evaluate("REPLAY.count"), "quarter_speed_ticks_in_eight_polls": 2,
                            "exact_result_world_restored": True, "progress_and_save_unchanged": True,
                            "pointer_and_touch_buttons": True, "page_errors": errors,
                            "screenshots": [f"{name}-{width}x{height}.png" for name in ["results", "quarter-speed", "clip-ended"]]})
            page.close()
        browser.close()
    record = {"status": "passed", "html_sha256": hashlib.sha256((ROOT / "web/index.html").read_bytes()).hexdigest(),
              "cases": reports, "fixture": "Custom authored floor/landlord; earned clear comes only from public pointer launch and real physics"}
    (out / "results.json").write_text(json.dumps(record, indent=2)+"\n")
    print(json.dumps(record, indent=2))


if __name__ == "__main__":
    main()
