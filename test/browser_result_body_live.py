#!/usr/bin/env python3
"""Real Chromium touch ownership, visible paint changes, viewports and navigation."""
import argparse
from contextlib import contextmanager
import json
import math
import os
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = """() => {
  const labels=new Map(),button=btn;
  btn=(x,y,w,h,label,...rest)=>{labels.set(label,{x,y,w,h});return button(x,y,w,h,label,...rest)};
  const framePainter=drawManFrame;
  let resultFrame=null;
  drawManFrame=(name,body)=>{if(body)resultFrame=name;return framePainter(name,body)};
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
    start([mode,style,outfit,variant=3]){
      this.resetDiagnostics();
      load(1);PD.unlockAll=true;for(let i=0;i<CH1;i++)PD.stars[i]=1;
      OPT().artStyle=style;OPT().renderScale=1;refreshArt();
      outfitCur=outfitById(outfit);applyOutfit(outfitCur,time);
      layoutTick();camTick(0);muted=true;
      if(mode==='win'){score=[3,0,1,2][variant];targets.forEach(t=>t.alive=false);winT=1.6}
      else{men=0;nextMan();loseT=15}
      update(1/60);if(state!==mode)throw Error('failed actual '+mode+' transition');
      if(mode==='win'&&resultVariant!==variant)throw Error('wrong actual win selection');
      resultStart=time-8;toasts.length=0;layoutTick();draw();
    },
    draw(){labels.clear();draw()},
    panel(){ctx.setTransform(cv.width/W,0,0,cv.height/H,0,0);ctx.fillStyle='#28354a';ctx.fillRect(0,0,W,H);labels.clear();resultFrame=null;drawEnd()},
    tick(n){for(let i=0;i<n;i++)resultBodyTick(1/60);this.panel()},
    remember(){reference=ctx.getImageData(0,0,cv.width,cv.height).data},
    // Pixel rectangles use neutral pose landmarks, independent of hit records.
    changes(rect,garment,tolerance=9){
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
        if(Math.abs(reference[a]-cur[c])+Math.abs(reference[a+1]-cur[c+1])+Math.abs(reference[a+2]-cur[c+2])>tolerance)changed++;
      }
      return changed;
    },
    pixel(x,y){
      const px=Math.round((b.x+x*b.scale)*cv.width/W),py=Math.round((b.y+y*b.scale)*cv.height/H);
      return [...ctx.getImageData(px,py,1,1).data].slice(0,3);
    },
    hem(outfit){
      // The blue uniform and red briefs are distinguishable from the legs
      // across the whole lower contour. Sample the actual backing pixels.
      const image=ctx.getImageData(0,0,cv.width,cv.height).data;
      const cloth=(x,y)=>{
        const px=Math.round((b.x+x*b.scale)*cv.width/W),py=Math.round((b.y+y*b.scale)*cv.height/H);
        const i=4*(py*cv.width+px),r=image[i],g=image[i+1],blue=image[i+2];
        return outfit==='workman'?blue>126&&blue>r+18&&blue>g+14:r>183&&r-g>83&&blue<154;
      };
      return [-1,1].map(sign=>{
        const rows=[29,31,33].map(y=>{
          const span=[];
          for(let x=1;x<=35;x++)if(cloth(sign*x,y))span.push(x);
          return [span[0]??40,span.at(-1)??0];
        });
        const depths=[2,12,24].map(x=>{
          let last=23;for(let y=24;y<=44;y++)if(cloth(sign*x,y))last=y;
          return last;
        });
        return {rows,depths};
      });
    },
    local,
    clip(){return [resultVariant,resultFrame,b.elapsed]},
    eventSequence(){return sequence},
    downAfter([mark,x,y]){return events.find(e=>e.sequence>mark&&e.kind==='pointerdown'&&
      Math.abs(e.x-x)<=1&&Math.abs(e.y-y)<=1)},
    targets(){return Object.fromEntries(Object.entries(reg).map(([key,r])=>[key,[r.tx,r.ty]]))},
    expectMove([region,x,y,pointerId]){
      const id=pointerId??reg[region].owner;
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
      return {state,rear:reg.cheekL.visible,frozen:b.frozen,elapsed:b.elapsed,scale:b.scale,
        viewport:[W,H],expected,events,regions,changedCheekPixels:reference&&reg.cheekL.visible?
          [this.changes([5,23,26,39]),this.changes([-22,24,-6,36])]:null};
    },
    button(name){const a=labels.get(name);if(!a)throw Error('missing '+name);return point(a.x+a.w/2,a.y+a.h/2)},
    owners(){return Object.fromEntries(Object.entries(reg).map(([id,r])=>[id,r.owner]))},
    layout(){if(labels.has('TURN'))throw Error('manual turn button');const boxes=Array.from(labels.values()),r=cv.getBoundingClientRect();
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
    move_and_wait(page,cdp,point,expected)


def move_and_wait(page, cdp, point, expected):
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
        assert run('''() => {
          for(const name of ['RETRY','SAVE AGAIN']){
            const a=probe.button(name),canvas=cv.getBoundingClientRect(),b=RESULT_BODY;
            const x=((a.x-canvas.left)*W/canvas.width-b.x)/b.scale;
            const y=((a.y-canvas.top)*H/canvas.height-b.y)/b.scale;
            if(probe.changes([x-8,y-2,x+8,y+2],null,0))return false;
          }
          return true;
        }'''), 'navigation or save button changed under a hold'
        for region in [[-14,-55,14,-32],[-25,56,25,65],[-27,66,27,69]]:
            assert count(region)==0, ('head, shoes or shadow moved',region)
    def poke(key,x,y):
        run('probe.remember()')
        rect=[x-8,y-7,x+8,y+7];p=point(1,x,y)
        touch('touchStart',p)
        assert owners()[key] is not None
        tick(30);assert count(rect)>3, ('stationary press produced no deformation',key)
        touch('touchEnd');tick(8)
        assert run('k=>RESULT_BODY.regions[k].squash',key)<-.1
        assert count(rect)>0, ('no local rebound pixels',key)
        tick(142);assert count(rect)==0, ('stationary poke failed to recover',key)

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
    if not short:
        poke('belly',0,2);poke('underarmL',-30.5,-17.4)
    for key,x,y in [('belly',21,2),('underarmL',-34,-20)]:
        touch('touchStart',point(1,x,y));assert owners()[key] is not None, ('missed outer landmark',key)
        touch('touchEnd');tick(150)
    miss(point(1,0,29.5))  # front of the shorts
    run('probe.resetDiagnostics()')
    if mode=='lose':
        for elapsed in [.65, 1.5, 3.77, 5]:
            run('t=>{resultStart=time-t;probe.panel()}',elapsed)
            assert not run('RESULT_BODY.regions.cheekL.visible')
        tap(button(1,'RETRY'));assert run('state')=='play'
        return
    run('resultStart=time-8*Math.PI/15;probe.panel();probe.layout()')
    snap('rear')
    neutral=run('o=>probe.hem(o)',outfit) if outfit in ('classic','workman') else None
    if neutral:
        for side in neutral:
            inner,low,outer=side['depths']
            assert low>=inner+4 and low>=outer+3, ('hem has no rounded low point',neutral)
    if outfit in ('bare','thong'):
        r,g,b=run('probe.pixel(0,29)')
        assert (r>225 and g<85 and b>90)==(outfit=='thong'), ('rear strap material',outfit,r,g,b)
        r,g,b=run('probe.pixel(12,29)')
        assert r>200 and 115<g<220 and 90<b<190, ('covered outfit palette',outfit,r,g,b)
    if not short:poke('cheekL',16,28)
    touch('touchStart',point(1,-22,29))
    assert owners()['cheekR'] is not None, 'outer cloth edge missed'
    touch('touchEnd');tick(150)
    miss(point(1,0,29.5))  # visible cleft
    miss(point(1,3,29.5))  # nearly stationary inner edge
    miss(point(1,-10,21))  # fixed waistband
    miss(point(1,0,-44))   # head
    miss(point(1,15,60))   # planted shoe
    miss(point(1,0,2))     # back
    miss(point(1,47,42))   # side-swept cape
    miss(point(1,59,57))   # empty
    run('probe.remember()')
    # On a rear view his anatomical left is screen-right.
    a=point(1,16,28);b=point(2,-16,28)
    touch('touchStart',a)
    owner=owners()['cheekL'];assert owner is not None
    duplicate=point(3,16,28)
    initial_owners=owners();initial_targets=run('probe.targets()')
    assert initial_owners['cheekR'] is None and sum(v is not None for v in initial_owners.values())==1
    down=[run('probe.eventSequence()'),duplicate['x'],duplicate['y']]
    touch('touchStart',duplicate)
    page.wait_for_function('q=>probe.downAfter(q)',arg=down,polling=10,timeout=2500)
    duplicate_id=run('q=>probe.downAfter(q).id',down)
    assert duplicate_id!=owner and duplicate_id not in owners().values()
    assert owners()==initial_owners and run('probe.targets()')==initial_targets
    # A rejected touch may have implicit canvas capture. Its delivered DOM ID
    # must remain unowned even when it moves over the exposed opposite cheek.
    duplicate=point(3,-16,28)
    expected=run('q=>probe.expectMove(q)',[None,duplicate['x'],duplicate['y'],duplicate_id])
    move_and_wait(page,cdp,duplicate,expected)
    assert owners()==initial_owners and run('probe.targets()')==initial_targets
    touch('touchEnd',duplicate)
    assert owners()==initial_owners
    a=point(1,36,28);move_held(page,cdp,'cheekL',a);tick(110)
    assert count([5,23,26,39])>20 and count([-22,24,-6,36])==0,'first drag changed both cheeks'
    run('time+=1;probe.panel()');assert abs(run('RESULT_BODY.elapsed')-8*math.pi/15)<1e-8
    pinned();snap('one-cheek')
    assert count([-21,19,20,21])==0,'waistband attachment moved'
    assert count([8,26,17,33])>8,'local fold and highlight did not follow the held cheek'
    if neutral:
        left,right=run('o=>probe.hem(o)',outfit)
        assert left==neutral[0], ('opposite hem moved',neutral[0],left)
    touch('touchStart',b);held=owners()
    assert held['cheekR'] is not None and held['cheekL']!=held['cheekR']
    b=point(2,-36,28);move_held(page,cdp,'cheekR',b);tick(100)
    assert owners()==held,'two-cheek ownership changed during drag'
    assert count([-22,24,-6,36])>20,'second cheek has no independent visible response'
    pinned();snap('two-cheeks')
    if neutral:
        spread=run('o=>probe.hem(o)',outfit)
        for old,new in zip(neutral,spread):
            for (old_in,old_out),(new_in,new_out) in zip(old['rows'],new['rows']):
                assert new_in>=old_in+2 and new_out>=old_out+3, ('inner/outer contour',old,new)
    if outfit=='thong':
        r,g,blue=run('probe.pixel(0,29)');assert r>225 and g<85 and blue>90, 'strap disappeared under pull'
    # Cross the actual captured fingers. Each remains with its original contour.
    move_held(page,cdp,'cheekL',point(1,-21,32))
    move_held(page,cdp,'cheekR',point(2,21,32));tick(30)
    assert owners()==held,'crossed pointers changed anatomical owner'
    if neutral:
        crossed=run('o=>probe.hem(o)',outfit)
        for wide,narrow in zip(spread,crossed):
            assert all(b[1]<=a[1]-3 for a,b in zip(wide['rows'],narrow['rows'])), ('no inward compression',wide,narrow)
    move_held(page,cdp,'cheekL',a);move_held(page,cdp,'cheekR',b);tick(100)
    # CDP sends the changing contact ID. Other fingers remain on the surface.
    touch('touchEnd',a);snap('release');tick(5);snap('recovering');tick(145)
    held=owners()
    assert held['cheekL'] is None and held['cheekR'] is not None
    assert count([6,24,22,36])==0 and count([-22,24,-6,36])>20,'partial release changed the held side'
    next_name='NEXT >' if mode=='win' else 'RETRY'
    # Releasing the captured body finger on the button must not activate it.
    b=button(2,next_name);move_held(page,cdp,'cheekR',b);touch('touchEnd')
    assert run('state')==mode
    tick(150);assert count([-22,24,-6,36])==0;snap('settled')
    assert run("probe.changes([-60,-78,62,70],null,0)")==0,'same-time settled actor differs'
    if neutral:assert run('o=>probe.hem(o)',outfit)==neutral
    # A *fresh*, independent touch can still navigate with a body finger down.
    touch('touchStart',point(1,16,28));touch('touchStart',button(2,next_name))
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
    page.evaluate('args=>probe.start(args)', ['win',style,'classic',1])
    page.evaluate('resultStart=time-2.47;probe.panel()')
    x,y=-27,-13
    assert page.evaluate("""([x,y])=>{
      const b=RESULT_BODY,r=b.regions.underarmL;
      ctx.save();ctx.resetTransform();
      try{return r.visible&&ctx.isPointInPath(r.shape,x-b.sway,y-b.bob)&&
        r.skin.some(p=>resultBlocks(p,x-b.sway,y-b.bob))}
      finally{ctx.restore()}
    }""",[x,y]), ('landmark missed the tuft behind the torso',style)
    p=dict(id=1,**page.evaluate('p=>probe.local(...p)', [x,y]))
    cdp.send('Input.dispatchTouchEvent', {'type':'touchStart','touchPoints':[p]})
    assert all(v is None for v in page.evaluate('probe.owners()').values()), ('torso exposes hidden underarm',style)
    cdp.send('Input.dispatchTouchEvent', {'type':'touchEnd','touchPoints':[]})


def layered_contacts(page, cdp, style):
    def contact(x, y, expected):
        point=dict(id=1,**page.evaluate('p=>probe.local(...p)',[x,y]))
        cdp.send('Input.dispatchTouchEvent',{'type':'touchStart','touchPoints':[point]})
        actual=[k for k,v in page.evaluate('probe.owners()').items() if v is not None]
        assert actual==([expected] if expected else []), (x,y,expected,actual)
        cdp.send('Input.dispatchTouchEvent',{'type':'touchEnd','touchPoints':[]})
        page.evaluate('probe.tick(150)')

    # Fixed screen landmarks through the real turn. Its moving belly is visible
    # on the right at .24s, then no longer faces the viewer at .38s.
    page.evaluate('args=>probe.start(args)', ['win',style,'classic'])
    page.evaluate('resultStart=time-.24;probe.panel()')
    contact(21,2,'belly')
    page.evaluate('resultStart=time-.38;probe.panel()')
    contact(21,2,None)

    page.evaluate('args=>probe.start(args)', ['win',style,'wolf'])
    page.evaluate('resultStart=time-1.1;probe.panel()')
    # The tail covers this upper-left-lobe point. Omitting the tail painter
    # exposes the garment underneath at the same pixel and authored instant.
    contact(2,17.5,None)
    page.evaluate("""() => {
      const tail=wolfTail;
      try{wolfTail=()=>{};probe.panel()}finally{wolfTail=tail}
    }""")
    contact(2,17.5,'cheekL')

    # The front tail crosses the belly on the authored return. Check its
    # gray interior, dark outline and adjacent visible belly independently.
    page.evaluate('resultStart=time-3.48;probe.panel()')
    fill=page.evaluate('probe.pixel(20,7)')
    outline=page.evaluate('probe.pixel(18,7)')
    exposed=page.evaluate('probe.pixel(17,7)')
    assert fill==[123,127,140] and max(outline)<75, ('front tail paint',style,fill,outline)
    contact(20,7,None)
    contact(18,7,None)
    contact(17,7,'belly')
    page.evaluate("""() => {
      const tail=wolfTail;
      try{wolfTail=()=>{};probe.panel()}finally{wolfTail=tail}
    }""")
    revealed=page.evaluate('probe.pixel(20,7)')
    assert sum(abs(v-w) for v,w in zip(fill,revealed))>30, ('tail did not cover belly',style,fill,revealed)
    assert page.evaluate('probe.pixel(17,7)')==exposed
    contact(20,7,'belly')

    page.evaluate('args=>probe.start(args)', ['win',style,'classic'])
    page.evaluate('resultStart=time-8*Math.PI/15;probe.panel()')
    contact(16,28,'cheekL')
    before=page.evaluate('probe.pixel(16,28)')
    # A deterministic wind fixture places one real foreground towel quad over
    # a known visible lobe. The selected pose and the production painter stay live.
    page.evaluate("""() => {
      const b=RESULT_BODY,xyz=b.towel.c.x;
      const indices=[[2,2],[3,2],[3,3],[2,3]].map(([i,j])=>3*(i*CL_NY+j));
      const center=k=>indices.reduce((v,n)=>v+xyz[n+k],0)/4;
      const dx=16-b.sway-center(0),dy=28-b.bob-center(1),dz=100-center(2);
      for(let n=0;n<xyz.length;n+=3){xyz[n]+=dx;xyz[n+1]+=dy;xyz[n+2]+=dz}
      probe.panel();
    }""")
    after=page.evaluate('probe.pixel(16,28)')
    assert sum(abs(a-b) for a,b in zip(before,after))>50, ('cloth failed to cover landmark',before,after)
    contact(16,28,None)


def wardrobe_return(page, style, outfit):
    page.evaluate('a=>probe.start(a)',['win',style,outfit])
    page.evaluate('probe.panel();probe.remember()')
    page.evaluate('resultStart=time-8*Math.PI/15;probe.panel()')
    assert page.evaluate('RESULT_BODY.regions.cheekL.visible')
    page.evaluate('time+=4;probe.panel()')
    assert page.evaluate('RESULT_BODY.regions.belly.visible&&!RESULT_BODY.regions.cheekL.visible')
    assert page.evaluate("probe.changes([-42,-77,44,65],null,0)")==0, ('outfit front return',outfit,style)


def closing_dance(page, cdp, style, outfit):
    for t, x in [(3.77,4),(3.96,-4)]:
        page.evaluate('args=>probe.start(args)', ['win',style,outfit])
        # Warm the lighting canvas at this pose, then compare both painters
        # at the same wardrobe clock.
        page.evaluate('t=>{time=t;resultStart=0;probe.panel()}',t)
        page.evaluate('probe.panel();probe.remember()')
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

        if outfit=='wolf':
            def same_clip(elapsed):
                variant,frame,sample=page.evaluate('probe.clip()')
                assert variant==3 and frame==('DANCE_A' if t<3.85 else 'DANCE_B')
                assert abs(sample-elapsed)<1e-8, (style,frame,sample,elapsed)

            cdp.send('Input.dispatchTouchEvent', {'type':'touchStart','touchPoints':[point()]})
            owner=page.evaluate('probe.owners().belly')
            assert owner is not None
            page.evaluate('probe.tick(90);probe.remember();time+=.5;probe.tick(1)')
            assert page.evaluate('probe.owners().belly')==owner
            same_clip(t)
            changed=page.evaluate('probe.changes([25,-14,65,28],null,0)')
            assert changed==0, ('held tail moved',style,t,changed)

            cdp.send('Input.dispatchTouchEvent', {'type':'touchEnd','touchPoints':[]})
            page.evaluate('time+=.25;probe.tick(5)')
            assert page.evaluate('probe.owners().belly') is None
            assert page.evaluate('RESULT_BODY.active && RESULT_BODY.regions.belly.squash!==0')
            same_clip(t)
            # The tip is beyond the moving belly throughout release.
            tip='probe.changes([35,-14,65,28],null,0)'
            assert page.evaluate(tip)==0, ('recovering tail moved',style,t)
            page.evaluate('probe.tick(150)')
            assert page.evaluate('RESULT_BODY.frozen===null && !RESULT_BODY.active')
            same_clip(t)
            assert page.evaluate(tip)==0, ('settled tail moved before resume',style,t)
            page.evaluate('time+=.03;probe.panel()')
            same_clip(t+.03)
            assert page.evaluate(tip)>0, ('tail did not resume in the same dance frame',style,t)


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
            for style in ['classic','golden-cels']:
                for mode in ['win','lose']:
                    outfit='wolf' if mode=='lose' else 'classic'
                    case=args.out_dir/f'{width}x{height}-{style}-{mode}'
                    with capture_failure(page,case):
                        play(page,cdp,mode,style,outfit,case,width in (320,568))
                if width==960:
                    for outfit in ['bare','thong','wolf','workman']:
                        case=args.out_dir/f'{width}x{height}-{style}-{outfit}'
                        with capture_failure(page,case):
                            play(page,cdp,'win',style,outfit,case)
                            wardrobe_return(page,style,outfit)
                    case=args.out_dir/f'{width}x{height}-{style}'
                    with capture_failure(page,case.with_name(case.name+'-settled-workman')):
                        settled_workman(page,cdp,style)
                    with capture_failure(page,case.with_name(case.name+'-occluded-underarm')):
                        occluded_underarm(page,cdp,style)
                    with capture_failure(page,case.with_name(case.name+'-layered-contacts')):
                        layered_contacts(page,cdp,style)
                    for outfit in ['classic','workman','wolf']:
                        with capture_failure(page,case.with_name(case.name+'-closing-dance-'+outfit)):
                            closing_dance(page,cdp,style,outfit)
            page.close()
        browser.close()
    print('RESULT_BODY_LIVE_PASS viewports=4 styles=2 outcomes=2 independent_cheeks=1 anchors=3')
if __name__=='__main__':
    main()
