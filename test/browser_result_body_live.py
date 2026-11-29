#!/usr/bin/env python3
"""Real Chromium touch ownership, visible paint changes, viewports and navigation."""
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = """() => {
  const labels=new Map(),button=btn;
  btn=(x,y,w,h,label,...rest)=>{labels.set(label,{x,y,w,h});return button(x,y,w,h,label,...rest)};
  const b=RESULT_BODY,reg=b.regions;
  const point=(x,y)=>{
    const r=cv.getBoundingClientRect();
    return {x:r.left+x/W*r.width,y:r.top+y/H*r.height};
  };
  const local=(x,y)=>point(b.x+x*b.scale,b.y+y*b.scale);
  let reference=null,sequence=0,expected=null;
  const events=[];
  for(const kind of ['pointerdown','pointermove','pointerup','pointercancel','gotpointercapture','lostpointercapture']){
    cv.addEventListener(kind,e=>{
      events.push({sequence:++sequence,kind,id:e.pointerId,x:e.clientX,y:e.clientY,
        primary:e.isPrimary,captured:cv.hasPointerCapture(e.pointerId)});
      if(events.length>40)events.shift();
    });
  }
  window.probe={
    resetDiagnostics(){reference=null;expected=null;events.length=0},
    start([mode,style,outfit]){
      this.resetDiagnostics();
      load(1);PD.unlockAll=true;for(let i=0;i<CH1;i++)PD.stars[i]=1;
      OPT().artStyle=style;OPT().renderScale=1;refreshArt();
      outfitCur=outfitById(outfit);applyOutfit(outfitCur,time);
      layoutTick();camTick(0);muted=true;
      if(mode==='win'){targets.forEach(t=>t.alive=false);winT=1.6}
      else{men=0;nextMan();loseT=15}
      update(1/60);if(state!==mode)throw Error('failed actual '+mode+' transition');
      resultStart=time-8;toasts.length=0;layoutTick();draw();
    },
    draw(){labels.clear();draw()},
    panel(){ctx.setTransform(cv.width/W,0,0,cv.height/H,0,0);ctx.fillStyle='#28354a';ctx.fillRect(0,0,W,H);labels.clear();drawEnd()},
    tick(n){for(let i=0;i<n;i++)resultBodyTick(1/60);this.panel()},
    remember(){reference=ctx.getImageData(0,0,cv.width,cv.height).data},
    // Pixel rectangles use neutral pose landmarks, independent of hit records.
    changes(rect,garment){
      const [x0,y0,x1,y1]=rect,sx=cv.width/W,sy=cv.height/H;
      const x=Math.floor((b.x+x0*b.scale)*sx),y=Math.floor((b.y+y0*b.scale)*sy),
        w=Math.ceil((x1-x0)*b.scale*sx),h=Math.ceil((y1-y0)*b.scale*sy);
      const cur=ctx.getImageData(x,y,w,h).data;let changed=0;
      const matches=(p,k)=>garment==='strap'
        ? p[k]>210&&p[k+1]>65&&p[k+1]<145&&p[k+2]<35
        : p[k]>=200&&p[k+1]>=220&&p[k+2]<100;
      for(let j=0;j<h;j++)for(let i=0;i<w;i++){
        const a=4*((y+j)*cv.width+x+i),c=4*(j*w+i);
        if(garment&&!matches(reference,a)&&!matches(cur,c))continue;
        if(Math.abs(reference[a]-cur[c])+Math.abs(reference[a+1]-cur[c+1])+Math.abs(reference[a+2]-cur[c+2])>9)changed++;
      }
      return changed;
    },
    local,
    expectMove([region,x,y]){
      const id=reg[region].owner;
      if(id===null)throw Error('no pointer owns '+region);
      return expected={sequence,region,id,x,y};
    },
    sawMove(q){return events.some(e=>e.sequence>q.sequence&&e.kind==='pointermove'&&
      e.id===q.id&&Math.abs(e.x-q.x)<=1&&Math.abs(e.y-q.y)<=1)},
    diagnostics(){
      const regions=Object.fromEntries(Object.entries(reg).map(([key,r])=>[key,{
        owner:r.owner,captured:r.owner!==null&&cv.hasPointerCapture(r.owner),visible:r.visible,
        center:[r.cx,r.cy],grab:[r.grabX,r.grabY],target:[r.tx,r.ty],displacement:[r.dx,r.dy]
      }]));
      return {state,rear:b.rear,frozen:b.frozen,elapsed:b.elapsed,scale:b.scale,
        viewport:[W,H],expected,events,regions,changedCheekPixels:reference&&b.rear?
          [this.changes([5,23,26,39]),this.changes([-22,24,-6,36])]:null};
    },
    button(name){const a=labels.get(name);if(!a)throw Error('missing '+name);return point(a.x+a.w/2,a.y+a.h/2)},
    owners(){return Object.fromEntries(Object.entries(reg).map(([id,r])=>[id,r.owner]))},
    layout(){const boxes=Array.from(labels.values()),r=cv.getBoundingClientRect();
      for(const [i,a] of boxes.entries()){
        if(a.x<0||a.y<0||a.x+a.w>W||a.y+a.h>H||a.h*r.height/H<42)throw Error('clipped or small button '+JSON.stringify(a));
        for(const c of boxes.slice(i+1))if(c.x<a.x+a.w&&c.x+c.w>a.x&&c.y<a.y+a.h&&c.y+c.h>a.y)throw Error('overlapping buttons');
        for(const t of Object.values(reg))if(t.visible&&t.cx+t.rx>a.x&&t.cx-t.rx<a.x+a.w&&t.cy+t.ry>a.y&&t.cy-t.ry<a.y+a.h)throw Error('actor covers button');
      }
      for(const t of Object.values(reg))if(t.visible&&(t.cx-t.rx<0||t.cy-t.ry<0||t.cx+t.rx>W||t.cy+t.ry>H))throw Error('clipped contact');
      if(r.right>innerWidth+1||r.bottom>innerHeight+1)throw Error('clipped canvas');
    }
  };
}"""

def move_held(page, cdp, region, point):
    expected = page.evaluate('q=>probe.expectMove(q)', [region, point['x'], point['y']])
    cdp.send('Input.dispatchTouchEvent', {'type':'touchMove', 'touchPoints':[point]})
    # A nonblocking move can be acknowledged before Chromium dispatches its PointerEvent.
    # Use interval polling because this fixture freezes requestAnimationFrame.
    page.wait_for_function('q=>probe.sawMove(q)', arg=expected, polling=10, timeout=2500)


@contextmanager
def capture_failure(page, case):
    try:
        yield
    except Exception as error:
        details = {'case':case.name, 'error':repr(error)}
        try:
            details['probe'] = page.evaluate('probe.diagnostics()')
        except Exception as diagnostic_error:
            details['probeError'] = str(diagnostic_error)
        try:
            page.screenshot(path=case.with_name(case.name+'-failure.png'))
        except Exception as screenshot_error:
            details['screenshotError'] = str(screenshot_error)
        print('RESULT_BODY_FAILURE', json.dumps(details), flush=True)
        case.with_name(case.name+'-failure.json').write_text(json.dumps(details, indent=2)+'\n')
        raise


def play(page, cdp, mode, style, outfit, capture, short=False):
    run = page.evaluate
    run('args=>probe.start(args)', [mode, style, outfit])
    run('resultSaveFailed=true;probe.panel();probe.layout()')
    def point(i, x, y):
        return dict(id=i, **run('p=>probe.local(...p)', [x,y]))
    def button(i, name):
        return dict(id=i, **run('s=>probe.button(s)', name))
    def touch(kind, *points):
        cdp.send('Input.dispatchTouchEvent', {'type':kind, 'touchPoints':list(points)})
    def tap(p):
        touch('touchStart',p)
        touch('touchEnd')
    def tick(n=60):
        run('n=>probe.tick(n)',n)
    def snap(suffix):
        run('probe.draw()')
        page.screenshot(path=capture.parent / (capture.name+'-'+suffix+'.png'))
        run('probe.panel()')
    def count(rect):
        return run('rect=>probe.changes(rect)',rect)
    def owners():
        return run('probe.owners()')
    def pinned():
        for region in [[-14,-55,14,-32],[-25,56,25,65],[-27,66,27,69]]:
            assert count(region)==0, ('head, shoes or shadow moved',region)
    def miss(p):
        touch('touchStart',p)
        assert run('state')==mode and all(v is None for v in owners().values())
        touch('touchEnd')
        assert run('state')==mode

    snap('front')
    for key,x,y in [('belly',0,2),('underarmL',-30.5,-17.4),('underarmR',30.5,-17.4)]:
        run('probe.remember()')
        touch('touchStart',point(1,x,y))
        assert owners()[key] is not None, ('missed painted contact',key,style)
        move_held(page,cdp,key,point(1,x+9,y+8));tick()
        assert count([x-9,y-7,x+9,y+7])>12,(key,'unchanged pixels')
        pinned()
        touch('touchEnd');tick(150)
        assert count([x-9,y-7,x+9,y+7])==0,(key,'failed to settle')
    miss(point(1,0,29.5))  # front of the shorts
    run('probe.resetDiagnostics()')
    tap(button(1,'TURN'));run('probe.panel();probe.layout()')
    snap('rear')
    miss(point(1,0,29.5))  # visible cleft
    miss(point(1,3,29.5))  # nearly stationary inner edge
    miss(point(1,0,-44))   # head
    miss(point(1,15,60))   # planted shoe
    miss(point(1,0,2))     # back
    miss(point(1,47,42))   # side-swept cape
    miss(point(1,59,57))   # empty
    run('probe.remember()')
    # On a rear view his anatomical left is screen-right.
    a=point(1,11,29.5);b=point(2,-11,29.5)
    touch('touchStart',a);touch('touchStart',b)
    held=owners()
    assert held['cheekL'] is not None and held['cheekR'] is not None and held['cheekL']!=held['cheekR']
    a=point(1,20,39);move_held(page,cdp,'cheekL',a);tick(110)
    assert count([5,23,26,39])>20 and count([-22,24,-6,36])==0,'first drag changed both cheeks'
    pinned()
    b=point(2,-21,18);move_held(page,cdp,'cheekR',b);tick(100)
    assert owners()==held,'two-cheek ownership changed during drag'
    assert count([-22,24,-6,36])>20,'second cheek has no independent visible response'
    pinned();snap('two-cheeks')
    # CDP sends the changing contact ID. Other fingers remain on the surface.
    touch('touchEnd',a);tick(150)
    held=owners()
    assert held['cheekL'] is None and held['cheekR'] is not None
    assert count([6,24,22,36])==0 and count([-22,24,-6,36])>20,'partial release changed the held side'
    next_name='NEXT >' if mode=='win' else 'RETRY'
    # Releasing the captured body finger on the button must not activate it.
    b=button(2,next_name);move_held(page,cdp,'cheekR',b);touch('touchEnd')
    assert run('state')==mode
    tick(150);assert count([-22,24,-6,36])==0
    # A *fresh*, independent touch can still navigate with a body finger down.
    touch('touchStart',point(1,11,29.5));touch('touchStart',button(2,next_name))
    assert run('state')=='play' and all(v is None for v in owners().values())
    touch('touchEnd')
    if short:
        run('args=>probe.start(args)',[mode,style,outfit])
        touch('touchStart',point(1,0,2))
        assert owners()['belly'] is not None
        old=page.viewport_size
        page.set_viewport_size({'width':old['width']-5,'height':old['height']})
        run('layoutTick();probe.panel()')
        assert all(v is None for v in owners().values())
        touch('touchEnd')
        page.set_viewport_size(old)


def settled_workman(page, cdp, style):
    page.evaluate('args=>probe.start(args)', ['win',style,'workman'])
    page.evaluate('probe.panel();probe.remember()')
    for dx,dy in [(15,12),(-15,-12)]:
        start=dict(id=1,**page.evaluate('p=>probe.local(...p)', [0,2]))
        cdp.send('Input.dispatchTouchEvent', {'type':'touchStart','touchPoints':[start]})
        owner=page.evaluate('probe.owners().belly')
        assert owner is not None
        target=dict(id=1,**page.evaluate('p=>probe.local(...p)', [dx,2+dy]))
        move_held(page,cdp,'belly',target)
        assert page.evaluate('probe.owners().belly')==owner
        page.evaluate('probe.tick(90)')
        assert page.evaluate("probe.changes([-26,-6,26,12],'stripe')")>20, ('lower vest',style,dx,dy)
        for rect in [[-22,-33,-8,-25],[8,-33,22,-25]]:
            changed=page.evaluate("r=>probe.changes(r,'strap')",rect)
            assert changed==0, ('settled strap',style,dx,dy,rect,changed)
        for rect in [[-14,-55,14,-32],[-25,56,25,65],[-27,66,27,69]]:
            assert page.evaluate('r=>probe.changes(r)',rect)==0, ('settled anchor',style,dx,dy,rect)
        cdp.send('Input.dispatchTouchEvent', {'type':'touchEnd','touchPoints':[]})
        page.evaluate('probe.tick(150)')
        for color in ['strap','stripe']:
            assert page.evaluate("c=>probe.changes([-26,-33,26,14],c)",color)==0, ('settled vest recovery',style,color)


def occluded_underarm(page, cdp, style):
    page.evaluate('args=>probe.start(args)', ['win',style,'classic'])
    page.evaluate('resultVariant=1;resultStart=time-2.47;probe.panel()')
    x,y=-27,-13
    assert page.evaluate('''([x,y])=>{
      const b=RESULT_BODY,r=b.regions.underarmL;
      return r.visible&&((b.x+x*b.scale-r.cx)/r.rx)**2+((b.y+y*b.scale-r.cy)/r.ry)**2<1;
    }''',[x,y]), ('outside underarm ellipse',style)
    p=dict(id=1,**page.evaluate('p=>probe.local(...p)', [x,y]))
    cdp.send('Input.dispatchTouchEvent', {'type':'touchStart','touchPoints':[p]})
    assert all(v is None for v in page.evaluate('probe.owners()').values()), ('torso exposes hidden underarm',style)
    cdp.send('Input.dispatchTouchEvent', {'type':'touchEnd','touchPoints':[]})


def closing_dance(page, cdp, style, outfit):
    for t, x in [(3.77,4),(3.96,-4)]:
        page.evaluate('args=>probe.start(args)', ['win',style,outfit])
        page.evaluate('t=>{resultVariant=3;resultStart=time-t;probe.panel();probe.remember()}',t)
        # Compare the neutral interactive image to the original one-argument
        # frame painter, including both straps in their authored positions.
        page.evaluate('''() => {
          const painter=drawManFrame;
          try{drawManFrame=name=>painter(name);probe.panel()}finally{drawManFrame=painter}
        }''')
        assert page.evaluate('probe.changes([-60,-80,60,65])')==0, ('neutral dance pose',style,outfit,t)
        page.evaluate('probe.panel()')
        def point(dx=0, dy=0):
            return dict(id=1,**page.evaluate('p=>probe.local(...p)', [x+dx,-1+dy]))
        for dx, dy in [(12,6),(-8,-13)]:
            cdp.send('Input.dispatchTouchEvent', {'type':'touchStart','touchPoints':[point()]})
            assert page.evaluate('probe.owners().belly') is not None, ('dance grab',style,outfit,t)
            move_held(page,cdp,'belly',point(dx,dy))
            page.evaluate('time+=1;probe.tick(90)')
            assert abs(page.evaluate('RESULT_BODY.elapsed')-t)<.001
            assert page.evaluate('probe.changes([-15,-11,19,13])')>20
            anchors=[[-13,-54,13,-32],[-25,55,25,65],[-26,66,26,69]]
            if outfit=='workman':
                anchors.extend([[-22,-33,-8,-25],[8,-33,22,-25]])
                assert page.evaluate("probe.changes([-26,-6,26,12],'stripe')")>20, 'lower vest remains pinned'
            for rect in anchors:
                changed=page.evaluate('r=>probe.changes(r)',rect)
                assert changed==0, ('dance anchor',style,outfit,t,dx,dy,rect,changed)
            cdp.send('Input.dispatchTouchEvent', {'type':'touchEnd','touchPoints':[]})
            page.evaluate('probe.tick(150)')
            assert page.evaluate('probe.changes([-15,-11,19,13])')==0, ('dance did not settle',style,outfit,t)

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--chromium',default=os.getenv('CHROMIUM_PATH'))
    parser.add_argument('--out-dir',type=Path,required=True)
    args=parser.parse_args()
    args.out_dir.mkdir(parents=True,exist_ok=True)
    with sync_playwright() as pw:
        browser=pw.chromium.launch(executable_path=args.chromium,
                                   args=['--disable-features=SyntheticPointerActions'])
        for width,height in [(390,844),(960,540),(320,568),(568,320)]:
            page=browser.new_page(viewport={'width':width,'height':height},has_touch=True)
            page.add_init_script('requestAnimationFrame=()=>0')
            page.goto((ROOT/'web/index.html').as_uri())
            page.evaluate(FIXTURE)
            cdp=page.context.new_cdp_session(page)
            for style in (['classic','golden-cels'] if width>=390 and width!=568 else ['classic']):
                for mode in ['win','lose']:
                    outfit='wolf' if mode=='lose' else 'classic'
                    case=args.out_dir/f'{width}x{height}-{style}-{mode}'
                    with capture_failure(page,case):
                        play(page,cdp,mode,style,outfit,case,width in (320,568))
                if width==960:
                    case=args.out_dir/f'{width}x{height}-{style}'
                    with capture_failure(page,case.with_name(case.name+'-settled-workman')):
                        settled_workman(page,cdp,style)
                    with capture_failure(page,case.with_name(case.name+'-occluded-underarm')):
                        occluded_underarm(page,cdp,style)
                    for outfit in ['classic','workman']:
                        with capture_failure(page,case.with_name(case.name+'-closing-dance-'+outfit)):
                            closing_dance(page,cdp,style,outfit)
            page.close()
        browser.close()
    print('RESULT_BODY_LIVE_PASS viewports=4 styles=2 outcomes=2 independent_cheeks=1 anchors=3')
if __name__=='__main__':
    main()
