#!/usr/bin/env python3
"""Exercise Metro routes through browser keyboard and captured touch events."""
import argparse
import os
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
(style) => {
  muted=true; OPT().muted=true; OPT().fight=false; OPT().collapse=false;
  OPT().performance='quality'; OPT().renderScale=1;
  if(style==='golden-cels')for(let i=0;i<CH1;i++)PD.stars[i]=1;
  OPT().artStyle=style; refreshArt();
  const labels=[],paintText=txt;
  txt=(label,...args)=>{labels.push(String(label));paintText(label,...args)};
  function paint(){
    layoutTick(); camTick(0); frameDt=0; labels.length=0; draw();
    return {x:man.x/8,y:man.y/8,vy:man.vy,mode:man.mode,stomp:!!man.stomp,
      cooldown:man.tubeCd||0,men,wt:man.wt,phase:CL.relayPhase,
      portrait:isPortrait(),style:CEL_ACTIVE?'golden-cels':'classic',
      labels:labels.slice()};
  }
  window.metroLift={
    start(x){
      load(1109,null,0); banner=0;
      man.x=x*8; man.y=460; enterWalk(); man.gr=true; CAM.snap=true;
      return paint();
    },
    step(frames){for(let i=0;i<frames;i++){update(WEB_SIM_DT);camTick(WEB_SIM_DT)}return paint()},
    button(key){
      const {x,y,w,h}=walkBtns().find(button=>button.k===key),r=cv.getBoundingClientRect();
      return {x:r.x+(x+w/2)*r.width/W,y:r.y+(y+h/2)*r.height/H};
    }
  };
  return metroLift.start(16);
}
"""


def has_lift_prompt(snapshot):
    return any(label == 'LIFT' or 'TO RIDE' in label for label in snapshot['labels'])


def exercise(browser, out_dir, width, height, style):
    page = browser.new_page(viewport={'width': width, 'height': height},
                            device_scale_factor=1, has_touch=True)
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    page.add_init_script('window.requestAnimationFrame=()=>0; localStorage.clear()')
    page.goto((ROOT / 'web' / 'index.html').as_uri(), wait_until='load')
    initial = page.evaluate(HARNESS, style)
    assert initial['style'] == style and initial['portrait'] == (height > width), initial
    assert initial['phase'] == 0 and not has_lift_prompt(initial), initial
    prefix = f'{style}-{width}x{height}'
    cdp = page.context.new_cdp_session(page)

    def touch(kind, *keys):
        points = [page.evaluate('key => metroLift.button(key)', key) for key in keys]
        cdp.send('Input.dispatchTouchEvent', {'type': kind, 'touchPoints': [
            {'id': i, **point} for i, point in enumerate(points)]})

    def step(frames):
        return page.evaluate('frames => metroLift.step(frames)', frames)

    def check_door(pavement, inside):
        assert 29 < pavement['x'] < 34 and pavement['y'] > 54 and not pavement['cooldown'], pavement
        assert inside['x'] >= 35 and inside['y'] > 54 and not inside['cooldown'], inside

    def check_ride(initial_walk, ride, held):
        assert ride['mode'] == 'walk' and (ride['x'], ride['y']) == (47, 38), ride
        assert ride['men'] == initial_walk['men'] and 0 < initial_walk['wt'] - ride['wt'] < .04, ride
        assert held['mode'] == 'walk' and held['vy'] < 0 and not held['stomp'] and held['y'] < 38, held
        assert not has_lift_prompt(held), held

    def check_jump(jump):
        assert jump['mode'] == 'walk' and jump['x'] == 29 and jump['y'] < 56, jump
        assert jump['vy'] < 0 and not jump['stomp'] and not jump['cooldown'], jump

    def check_air_stomp(stomp):
        assert stomp['mode'] == 'walk' and stomp['stomp'] and stomp['vy'] >= 720, stomp

    page.keyboard.down('ArrowRight')
    pavement = step(60)
    page.keyboard.down('Space')
    inside = step(20)
    page.keyboard.up('Space')
    page.keyboard.up('ArrowRight')
    check_door(pavement, inside)
    page.screenshot(path=out_dir / f'{prefix}-ground-floor.png')

    prompt = page.evaluate('metroLift.start(29)')
    assert has_lift_prompt(prompt), prompt
    page.screenshot(path=out_dir / f'{prefix}-lift-prompt.png')
    page.keyboard.down('ArrowDown')
    ride, held = step(1), step(2)
    page.keyboard.up('ArrowDown')
    check_ride(prompt, ride, held)

    page.evaluate('metroLift.start(29)')
    page.keyboard.down('Space')
    check_jump(step(5))
    landed = step(55)
    assert has_lift_prompt(landed), landed
    page.keyboard.down('ArrowDown')
    check_ride(landed, step(1), step(2))
    page.keyboard.up('ArrowDown')
    page.keyboard.up('Space')

    page.evaluate('metroLift.start(29)')
    page.keyboard.down('Space')
    page.keyboard.down('ArrowDown')
    check_jump(step(5))
    page.keyboard.up('Space')
    check_jump(step(1))
    page.keyboard.up('ArrowDown')
    step(1)
    page.keyboard.down('ArrowDown')
    check_air_stomp(step(1))
    page.keyboard.up('ArrowDown')

    page.evaluate('metroLift.start(16)')
    touch('touchStart', 'TR')
    pavement = step(60)
    touch('touchStart', 'TR', 'TJ')
    inside = step(20)
    touch('touchEnd')
    check_door(pavement, inside)

    prompt = page.evaluate('metroLift.start(29)')
    assert has_lift_prompt(prompt), prompt
    touch('touchStart', 'TS')
    ride, held = step(1), step(2)
    touch('touchEnd')
    check_ride(prompt, ride, held)

    page.evaluate('metroLift.start(29)')
    touch('touchStart', 'TJ')
    check_jump(step(5))
    landed = step(55)
    assert has_lift_prompt(landed), landed
    touch('touchStart', 'TJ', 'TS')
    check_ride(landed, step(1), step(2))
    touch('touchEnd')

    page.evaluate('metroLift.start(29)')
    touch('touchStart', 'TJ', 'TS')
    check_jump(step(5))
    touch('touchEnd')
    step(1)
    touch('touchStart', 'TS')
    check_air_stomp(step(1))
    touch('touchEnd')
    assert not errors, errors
    page.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--out-dir', default='out/browser-metro-lift')
    parser.add_argument('--chromium', default=os.environ.get('CHROMIUM_EXECUTABLE'))
    args = parser.parse_args()
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(headless=True, executable_path=args.chromium,
                                              args=['--no-sandbox'])
        try:
            for style in ('classic', 'golden-cels'):
                for width, height in ((960, 540), (390, 844)):
                    exercise(browser, out_dir, width, height, style)
        finally:
            browser.close()
    print('BROWSER_METRO_LIFT_LIVE_PASS orientations=2 styles=2 keyboard=4 touch=4')


if __name__ == '__main__':
    main()
