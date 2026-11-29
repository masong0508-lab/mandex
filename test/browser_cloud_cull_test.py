#!/usr/bin/env python3
"""Compare full production Canvas frames with and without cloud culling."""

import argparse
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
INIT = """
(() => {
  let seed = 0x34d9a, calls = 0;
  window.__cloudCullRng = {
    reset(value) { seed = value >>> 0; calls = 0; },
    calls() { return calls; }
  };
  Math.random = () => {
    calls++;
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed / 4294967296;
  };
  window.requestAnimationFrame = () => 0;
  window.setInterval = () => 0;
  window.setTimeout = () => 0;
  try { localStorage.clear(); } catch (_) {}
})();
"""

HARNESS = """
(() => {
  const rng = window.__cloudCullRng;
  if(!rng)throw Error('Cloud RNG init script did not export its page API');
  const source = draw.toString();
  const call = 'drawSceneClouds(camOn);';
  if(source.split(call).length!==2)throw Error('Expected one production cloud dispatch');
  const baseline = new Function('return (' + source.replace(call,
    'for(const c of clouds)drawCloud(c);') + ')')();
  // Only the cloud dispatch differs. Both frames invoke the real painter
  // and exactly the same remaining world, actors, grading and HUD.
  const paintCloud = drawCloud;
  const initialClouds = clouds.map(c=>({...c}));
  let submissions = [];
  drawCloud = c => { submissions.push(c.id); paintCloud(c); };

  for(let i=0;i<CH1;i++)PD.stars[i]=1;
  function clothCopy(tw){
    return {...tw,c:tw.c
      ?Object.assign(Object.create(Cloth.prototype),structuredClone(tw.c))
      :null};
  }
  function setup(s,cel){
    rng.reset(0x34d9a);
    PD.opt={collapse:true,shake:1,tool:'none',artStyle:cel?'golden-cels':'classic'};
    PD.st=ST0();PD.ach={};PD.best={};
    time=0;shake=0;freeze=0;slow=0;flash=0;
    setWorld(120);
    clouds.splice(0,clouds.length,...initialClouds.map(c=>({...c})));
    refreshArt();load(s.level);
    if(CEL_ACTIVE!==cel||COLS!==s.cols)throw Error('Broken art style or world fixture');
    W=s.w;H=s.h;WEB_UI.portrait=W<H;
    Object.assign(CAM,{on:s.on,x:s.x,y:s.y,z:s.z,reset:false,snap:false,hold:0});
    clouds.forEach((c,i)=>{c.id=i});
    const left=s.x,right=left+W/s.z,top=s.y,bottom=top+H/s.z;
    const cx=(left+right)*.5,cy=(top+bottom)*.5;
    const add=(x,y,s=1)=>clouds.push({id:clouds.length,x,y,s,v:8});
    if(s.fixture==='edges'){
      for(const q of [.125,.5,2.75,38.125,52.5,56.5,79.125]){
        add(left-q,cy);add(right+q,cy);
        add(cx,top-q);add(cx,bottom+q);
      }
      add(cx,cy,.85);add(cx+12,cy-11,1.12);add(cx-16,cy+14,.69);
      add(left-510,cy);add(right+480,cy);add(cx,top-525);add(cx,bottom+525);
    }
    if(s.fixture==='all-out'){
      clouds.length=0;
      add(left-400,cy);add(right+400,cy);add(cx,top-400);add(cx,bottom+400);
    }
    const before=clouds.map(c=>c.x);
    for(let i=0;i<s.drift;i++)update(WEB_SIM_DT);
    if(s.drift&&clouds.every((c,i)=>c.x===before[i]))throw Error('Cloud drift fixture did not move');
    shake=s.shake;hint=0;banner=0;frameDt=0;
    toasts.length=0;
  }

  window.compareCloudFrames=(s,cel)=>{
    setup(s,cel);
    const saved=[clothCopy(TW_SPIN),clothCopy(TW_BACK)];
    function frame(painter){
      Object.assign(TW_SPIN,clothCopy(saved[0]));Object.assign(TW_BACK,clothCopy(saved[1]));
      toasts.length=0;
      cv.width=Math.round(W*s.scale);cv.height=Math.round(H*s.scale);
      ctx.globalAlpha=s.alpha;
      rng.reset(0x6715c2);
      submissions=[];
      painter();
      return {bytes:ctx.getImageData(0,0,cv.width,cv.height).data,
              submissions,rngCalls:rng.calls()};
    }
    let reference,actual;
    if(cel){actual=frame(draw);reference=frame(baseline)}
    else{reference=frame(baseline);actual=frame(draw)}
    const a=reference.bytes,b=actual.bytes;
    for(let i=0;i<a.length;i++)if(a[i]!==b[i]){
      const pixel=i>>2;
      throw Error(s.name+' RGBA mismatch at '+(pixel%cv.width)+','+
        Math.floor(pixel/cv.width)+' channel '+(i%4)+' expected '+a[i]+' got '+b[i]);
    }
    let previous=-1;
    for(const id of actual.submissions){
      const next=reference.submissions.indexOf(id);
      if(next<=previous)throw Error(s.name+' changed paint order');
      previous=next;
    }
    if(reference.rngCalls!==actual.rngCalls)throw Error(s.name+' changed RNG calls');
    if(!s.on&&actual.submissions.length!==reference.submissions.length){
      throw Error(s.name+' culled with camera off');
    }
    if(s.on&&actual.submissions.length>=reference.submissions.length){
      throw Error(s.name+' did not reject any cloud painter calls');
    }
    if(s.fixture==='all-out'&&actual.submissions.length!==0){
      throw Error(s.name+' submitted wholly invisible clouds');
    }
    if(s.fixture==='natural'&&(reference.submissions.length!==22||actual.submissions.length!==2)){
      throw Error(s.name+' expected 22 to 2 natural cloud submissions');
    }
    return {name:s.name,art:cel?'Golden Cels':'Classic',rgbaBytes:a.length,
      before:reference.submissions.length,after:actual.submissions.length,
      rngCalls:actual.rngCalls};
  };
})();
"""

# Each camera neighborhood includes painted edge fixtures and far controls.
# The lower edge of landscape zoom is deliberately in the sky to expose
# vertical clips that the opaque ground layer would otherwise hide.
CASES = [
    dict(name="camera-off", level=5, cols=120, w=960, h=540,
         on=False, z=1, x=0, y=0, scale=1, drift=0, shake=8, alpha=1, fixture="edges"),
    dict(name="portrait-pan", level=5, cols=120, w=540, h=960,
         on=True, z=.9, x=280.375, y=-110.625, scale=.75, drift=53, shake=30, alpha=1, fixture="edges"),
    dict(name="landscape-fractional-edges", level=5, cols=120, w=960, h=540,
         on=True, z=1.8, x=269.625, y=-226.375, scale=1, drift=0, shake=32, alpha=1, fixture="edges"),
    dict(name="wide-portrait-zoom", level=39, cols=360, w=540, h=1240,
         on=True, z=1.8, x=1970.125, y=19.625, scale=.6, drift=67, shake=0, alpha=1, fixture="edges"),
    dict(name="wide-portrait-natural", level=39, cols=360, w=540, h=960,
         on=True, z=1.8, x=1970.125, y=19.625, scale=1, drift=0, shake=8, alpha=1, fixture="natural"),
    dict(name="wide-landscape-at-minimum-zoom", level=39, cols=360, w=960, h=540,
         on=True, z=.55, x=1002.125, y=-110.375, scale=1, drift=107, shake=24, alpha=1, fixture="edges"),
    dict(name="all-out", level=39, cols=360, w=960, h=540,
         on=True, z=1.8, x=1800.375, y=90.125, scale=.6, drift=0, shake=16, alpha=.41, fixture="all-out"),
]

NODE_SCOPE_CHECK = r"""
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const {init, harness, cases} = JSON.parse(fs.readFileSync(0, 'utf8'));
const noop = () => {};
const gradient = () => ({addColorStop: noop});
function canvas() {
  const ctx = new Proxy({
    createLinearGradient: gradient,
    createRadialGradient: gradient,
    getTransform: () => ({a:1, b:0, c:0, d:1, e:0, f:0}),
    measureText: text => ({width:String(text).length * 8}),
    getImageData: () => ({data:[]})
  }, {get: (target, key) => target[key] ?? noop});
  return {width:960, height:540, style:{}, getContext:() => ctx, addEventListener:noop};
}
const page = vm.createContext({
  addEventListener:noop, performance, structuredClone,
  document:{addEventListener:noop, getElementById:canvas, createElement:canvas},
  Path2D:function() { return new Proxy({}, {get:() => noop}); }
});
page.window = page;
const game = fs.readFileSync(process.argv[1], 'utf8').match(/<script>([\s\S]*?)<\/script>/)[1];
// Model an init script with private bindings, the game's classic script
// globals, and later Playwright evaluations in the same page realm.
vm.runInContext('new Function(' + JSON.stringify(init) + ')()', page);
vm.runInContext(game, page);
const evaluate = source => vm.runInContext('(0,eval)(' + JSON.stringify(source) + ')', page);
evaluate(harness);
let checked = 0;
for (const cel of [false, true]) for (const fixture of cases) {
  const sample = evaluate('window.compareCloudFrames(' + JSON.stringify(fixture) + ',' + cel + ')');
  assert(sample.rngCalls > 0, 'page evaluation must see the active RNG counter');
  checked++;
}
console.log('BROWSER_CLOUD_SCOPE_PASS fixtures=' + checked + ' (Canvas scope check only)');
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--chromium", default=os.environ.get("CHROMIUM_EXECUTABLE"))
    parser.add_argument("--check-scope", action="store_true",
                        help="check page init and evaluation scope with Node")
    args = parser.parse_args()
    if args.check_scope:
        raise SystemExit(subprocess.run(
            ["node", "-e", NODE_SCOPE_CHECK, str(ROOT / "web/index.html")],
            input=json.dumps({"init": INIT, "harness": HARNESS, "cases": CASES}),
            text=True,
        ).returncode)
    try:
        from playwright.sync_api import Error, sync_playwright
    except ImportError as exc:
        parser.exit(1, f"BROWSER_CLOUD_CANVAS_UNAVAILABLE {exc}\n")

    errors = []
    samples = []
    with sync_playwright() as playwright:
        options = dict(headless=True, args=["--disable-gpu", "--disable-accelerated-2d-canvas"])
        if args.chromium:
            options["executable_path"] = args.chromium
        try:
            browser = playwright.chromium.launch(**options)
        except Error as exc:
            parser.exit(1, f"BROWSER_CLOUD_CANVAS_UNAVAILABLE {exc}\n")
        page = browser.new_page(viewport={"width": 960, "height": 1240}, device_scale_factor=1)
        page.on("pageerror", lambda error: errors.append(str(error)))
        page.add_init_script(INIT)
        page.goto((ROOT / "web/index.html").as_uri(), wait_until="load")
        page.evaluate(HARNESS)
        for cel in (False, True):
            for case in CASES:
                samples.append(page.evaluate(
                    "([s,cel]) => window.compareCloudFrames(s,cel)", [case, cel]
                ))
        browser.close()
    assert not errors, errors
    print("BROWSER_CLOUD_CANVAS_PASS " + json.dumps({
        "samples": samples, "rgbaBytes": sum(row["rgbaBytes"] for row in samples)
    }))


if __name__ == "__main__":
    main()
