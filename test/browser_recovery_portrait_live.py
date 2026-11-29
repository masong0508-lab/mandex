#!/usr/bin/env python3
"""Check real Chromium portrait gestures and render both art styles."""
import argparse
import math
import os
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
(style) => {
  muted=true; OPT().muted=true; OPT().fight=false;
  OPT().performance='quality'; OPT().renderScale=1;
  if(style==='golden-cels')for(let i=0;i<CH1;i++)PD.stars[i]=1;
  OPT().artStyle=style; refreshArt();
  load(LEVELS.findIndex(l=>l.name==='Landlord HQ'));
  banner=0;
  const drawn=new Map(),labels=[];
  const paintButton=btn,paintText=txt;
  btn=(x,y,w,h,label,action,options)=>{drawn.set(label,{x,y,w,h});paintButton(x,y,w,h,label,action,options)};
  txt=(label,...args)=>{labels.push(label);paintText(label,...args)};
  function point(x,y){
    const r=cv.getBoundingClientRect();
    return {x:r.x+x*r.width/W,y:r.y+y*r.height/H};
  }
  function snapshot(){
    return {portrait:isPortrait(),w:W,h:H,style:CEL_ACTIVE?'golden-cels':'classic',
      inspect:!!CAM.inspect,manual:CAM.manual,cam:[CAM.x,CAM.y,CAM.z],pan:PLAY_INPUT.pan.size,
      dragging,mode:man.mode,pwr:man.pwr,beaned:!!man.beaned,dive:!!man.dive,
      burped:!!man.burped,vx:man.vx,chug:!!man.chug,shots:lv.shots,men,sling:slingK,selected:pw.sel,stock:{...pw.left},picker:WEB_UI.toolPicker,
      labels:[...labels]};
  }
  window.recoveryPortrait={
    snapshot,
    paint(){layoutTick();camTick(0);drawn.clear();labels.length=0;frameDt=0;draw();return snapshot()},
    action(label){
      const item=drawn.get(label)||[...drawn.entries()].find(([key])=>typeof key==='string'&&key.startsWith(label+':'))?.[1];
      if(!item)throw Error('Missing visible control '+label);
      return {...item,...point(item.x+item.w/2,item.y+item.h/2)};
    },
    tool(id){
      const item=toolPickerLayout(W,H).cards.find(card=>card.id===id);
      return point(item.x+item.w/2,item.y+item.h/2);
    },
    soda(){return point(...toScreen(STX,CHUG_Y))},
    sling(dx=0,dy=0){return point(...toScreen(man.x+dx,man.y+dy))},
    world(px,py){return point(W*px,H*py)},
    step(count){
      for(let i=0;i<count;i++){update(WEB_SIM_DT);camTick(WEB_SIM_DT)}
      return this.paint();
    },
    walk(){man.x=SX+175;man.y=GY-16;enterWalk();CAM.snap=true;return this.paint()}
  };
  return recoveryPortrait.paint();
}
"""


def exercise(browser, out_dir, width, height, style):
    portrait = height > width
    page = browser.new_page(viewport={'width': width, 'height': height},
                            device_scale_factor=1, has_touch=portrait)
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    page.on('console', lambda msg: errors.append(msg.text) if msg.type == 'error' else None)
    page.add_init_script('window.requestAnimationFrame=()=>0; localStorage.clear()')
    page.goto((ROOT / 'web' / 'index.html').as_uri(), wait_until='load')
    initial = page.evaluate(HARNESS, style)
    assert initial['style'] == style and initial['portrait'] == portrait
    prefix = f'{style}-{width}x{height}'
    page.screenshot(path=out_dir / f'{prefix}-aim.png')

    def paint():
        return page.evaluate('recoveryPortrait.paint()')

    def tap(point):
        if portrait:
            page.touchscreen.tap(point['x'], point['y'])
        else:
            page.mouse.click(point['x'], point['y'])

    def control(label):
        item = page.evaluate('recoveryPortrait.action', label)
        tap(item)
        return item

    if portrait:
        assert control('INSPECT')['h'] == 60
        fitted = paint()
        assert fitted['inspect'] and fitted['manual']
        page.screenshot(path=out_dir / f'{prefix}-inspection.png')
        for key in ('Space', 't', ']', '['):
            page.keyboard.press(key)
        blocked = paint()
        assert blocked['sling'] == initial['sling'] and not blocked['picker']
        assert blocked['stock'] == initial['stock'] and blocked['shots'] == initial['shots']

        touch = page.context.new_cdp_session(page)

        def send(kind, *points):
            touch.send('Input.dispatchTouchEvent', {'type': kind, 'touchPoints': [
                {'x': point['x'], 'y': point['y'], 'id': i} for i, point in enumerate(points)
            ]})

        a = page.evaluate('recoveryPortrait.world(.34, .46)')
        b = page.evaluate('recoveryPortrait.world(.60, .46)')
        send('touchStart', a)
        send('touchStart', a, b)
        send('touchMove', {**a, 'x': a['x'] - 45}, {**b, 'x': b['x'] + 45})
        pinched = paint()
        assert pinched['pan'] == 2 and fitted['cam'][2] < pinched['cam'][2] <= 1.8
        send('touchEnd')
        assert paint()['pan'] == 0
        control('FIND TARGETS')
        assert paint()['cam'] == fitted['cam']
        control('BACK TO AIM')
        assert not paint()['manual']
        control('INSPECT')
        assert paint()['inspect']
        page.set_viewport_size({'width': width, 'height': height - 1})
        resized = paint()
        assert not resized['inspect'] and not resized['manual']
        page.set_viewport_size({'width': width, 'height': height})
        paint()

        assert control('TOOL')['h'] == 60
        assert paint()['picker']
        tap(page.evaluate("recoveryPortrait.tool('beans')"))
        assert paint()['selected'] == 'beans'
        a = page.evaluate('recoveryPortrait.sling()')
        b = page.evaluate('recoveryPortrait.sling(-75, 6)')
        send('touchStart', a)
        send('touchMove', b)
        pulled = paint()
        assert pulled['dragging'] and any(
            isinstance(label, str) and label.startswith('PULL 8') for label in pulled['labels']
        ), pulled
        send('touchEnd')
        flight = paint()
        assert flight['mode'] == 'fly' and flight['pwr'] == 'beans'
        assert flight['stock']['beans'] == initial['stock']['beans'] - 1
        assert page.evaluate('recoveryPortrait.step(8)')['mode'] == 'fly'
        page.screenshot(path=out_dir / f'{prefix}-flight.png')
        action = control('FART JET')
        assert action['w'] == flight['w'] - 24 and action['h'] == 60
        assert paint()['beaned']
        control('BELLY FLOP')
        assert paint()['dive']
        control('DIVING...')
        assert paint()['shots'] == initial['shots'] + 1

        page.evaluate('recoveryPortrait.walk()')
        control('NEXT MAN')
        assert paint()['mode'] == 'walk'
        page.screenshot(path=out_dir / f'{prefix}-walk-confirm.png')
        control('CONFIRM')
        assert paint()['mode'] == 'done'

        fresh = page.evaluate('recoveryPortrait.step(Math.ceil(4/WEB_SIM_DT))')
        assert fresh['mode'] == 'aim'
        control('TOOL')
        paint()
        tap(page.evaluate("recoveryPortrait.tool('burp')"))
        paint()
        tap(page.evaluate('recoveryPortrait.soda()'))
        assert paint()['chug']
        assert page.evaluate('recoveryPortrait.step(Math.ceil(CT_END/WEB_SIM_DT)+1)')['selected'] == 'burp'
        send('touchStart', page.evaluate('recoveryPortrait.sling()'))
        send('touchMove', page.evaluate('recoveryPortrait.sling(-75, 6)'))
        send('touchEnd')
        loaded = paint()
        assert loaded['mode'] == 'fly' and loaded['pwr'] == 'burp' and not loaded['burped']
        assert loaded['stock']['burp'] == fresh['stock']['burp'] - 1
        blast = control('BURP BLAST')
        assert blast['w'] == loaded['w'] - 24 and blast['h'] == 60
        spent = paint()
        assert spent['burped'] and not spent['dive']
        assert math.isclose(spent['vx'], loaded['vx'] * .55)  # exactly one blast recoil
        control('BELLY FLOP')
        diving = paint()
        assert diving['burped'] and diving['dive'] and diving['stock'] == loaded['stock']
        assert math.isclose(diving['vx'], spent['vx'] * .4)  # ordinary dive after the blast
        control('DIVING...')
        assert paint()['vx'] == diving['vx'] and paint()['shots'] == fresh['shots'] + 1
    else:
        assert control('CAMERA')['h'] == 30
        assert paint()['manual'] and not paint()['inspect']
        control('FOLLOW')
        assert not paint()['manual']
        page.evaluate('recoveryPortrait.walk()')
        page.screenshot(path=out_dir / f'{prefix}-walk.png')
        control('NEXT MAN')
        assert paint()['mode'] == 'done'

    assert not errors, errors
    page.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out-dir', type=Path, default=ROOT / 'out' / 'browser-recovery-portrait')
    parser.add_argument('--chromium', default=os.environ.get('CHROMIUM_EXECUTABLE') or None)
    args = parser.parse_args()
    args.out_dir.mkdir(parents=True, exist_ok=True)
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(executable_path=args.chromium)
        for style in ('classic', 'golden-cels'):
            for width, height in ((390, 844), (960, 540)):
                exercise(browser, args.out_dir, width, height, style)
        print(f'WEB_RECOVERY_PORTRAIT_CHROMIUM_PASS chromium={browser.version} layouts=2 styles=2')
        browser.close()


if __name__ == '__main__':
    main()
