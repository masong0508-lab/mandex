#!/usr/bin/env python3
"""Exercise the actual fixed-tick result transitions and Canvas painters in Chromium."""
import argparse
import os
from pathlib import Path
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
LIFECYCLE = """() => {
  const check=(ok,msg)=>{if(!ok)throw Error(msg)};
  muted=true; PD.unlockAll=true; load(1); equipShotTool('valve');
  man.seated=man.vlv=true;man.x=VX;man.y=VY;
  const stock=JSON.stringify(pw.left);update(1/120);
  check(valveUsedThisLevel,'using the air station marks just this level');
  check(man.inf>0&&man.inf<.01&&JSON.stringify(pw.left)===stock,'existing fill and stock');
  let scoped=false;
  const normalDraw=drawSeatSide;
  drawSeatSide=(...args)=>{scoped=OUTFIT_RUMPLED;normalDraw(...args)};
  renderMan();check(scoped&&!OUTFIT_RUMPLED,'seated canvas uses and releases wardrobe');
  drawSeatSide=normalDraw;
  man.seated=man.vlv=false;update(1/120);
  check(man.expressionReady>0,'returning to sling after use');
  nextMan();check(valveUsedThisLevel&&!man.expressionReady,'replacement scope');
  retry();check(!valveUsedThisLevel,'retry clears wardrobe');
  load(2);check(!valveUsedThisLevel,'new level clean');
  const winRecord=onWin;let writes=0;onWin=()=>{writes++;winRecord()};
  targets.forEach(t=>t.alive=false);let start=score;
  for(let i=0;i<192;i++)update(1/120);
  check(state==='play'&&writes===0,'victory threshold');
  update(1/120);check(state==='win'&&writes===1&&resultStart===time,'single win transition');
  check(score===start+men*3000,'unchanged score bonus');
  const saved=JSON.stringify([PD.stars,PD.best]),atWin=score,clock=resultStart;
  const variants=[],actor=drawResultActor;
  drawResultActor=(win,t,v,body)=>{variants.push(v);actor(win,t,v,body)};
  try{
    drawEnd();
    const chunk=newChunk([{x:10,y:8,m:WOOD,h:1}]);chunk.cells[0].dead=true;
    update(1/120);check(score===atWin+5,'late rubble scores through result update');
    drawEnd();check(variants.length===2&&variants[0]===variants[1],'win clip restarts after late rubble');
    check(writes===1&&resultStart===clock&&saved===JSON.stringify([PD.stars,PD.best]),'save/clock changed after win');
  }finally{drawResultActor=actor}
  load(1);men=0;nextMan();loseT=1.79;update(.02);
  check(state==='lose'&&resultStart===time&&writes===1,'loss clock and no win record');drawEnd();
  onWin=winRecord;
}"""
SCENE = """([style,tier])=>{
  PD.unlockAll=true;for(let i=0;i<CH1;i++)PD.stars[i]=1;
  OPT().artStyle=style;OPT().performance=tier;OPT().renderScale=0;refreshArt();
  load(1);layoutTick();webDetailedLighting=webLightingDetail(OPT());
  equipShotTool('valve');man.seated=man.vlv=true;man.x=VX;man.y=VY;
  for(let i=0;i<60;i++)update(1/60);
  camTick(1/60);draw();
  return [CEL_ACTIVE,W,H,cv.width,cv.height];
}"""

def main():
    p = argparse.ArgumentParser()
    p.add_argument('--chromium', default=os.getenv('CHROMIUM_PATH'))
    p.add_argument('--output',type=Path)
    args = p.parse_args()
    if args.output:
        args.output.mkdir(parents=True,exist_ok=True)
    with sync_playwright() as driver:
        for width,height in [(360,740),(960,540)]:
            browser = driver.chromium.launch(executable_path=args.chromium)
            page = browser.new_page(viewport={'width':width,'height':height})
            page.add_init_script('requestAnimationFrame=()=>0')
            page.goto((ROOT/'web/index.html').as_uri())
            page.evaluate((ROOT/"test/browser_recovery_text.js").read_text())
            page.evaluate(LIFECYCLE)
            if width==960:
                page.evaluate((ROOT/'test/browser_recovery_continuity.js').read_text())
                page.evaluate((ROOT/'test/browser_recovery_layout.js').read_text())
            for style in ['classic','golden-cels']:
                for tier in ['low','balanced','quality']:
                    page.reload()
                    cel,*dims=page.evaluate(SCENE,[style,tier])
                    assert cel == (style=='golden-cels')
                    if args.output:
                        page.screenshot(path=args.output/f'{width}-{style}-{tier}.png')
                    page.evaluate("""() => {
                      targets.forEach(t=>t.alive=false);winT=1.6;update(1/120);
                      if(state!=='win')throw Error('result capture missed win transition');
                      resultStart=time-.8;draw();
                    }""")
                    if args.output:
                        page.screenshot(path=args.output/f'{width}-{style}-{tier}-result.png')
            browser.close()
        browser=driver.chromium.launch(executable_path=args.chromium)
        page=browser.new_page(viewport={'width':360,'height':1000})
        page.add_init_script('requestAnimationFrame=()=>0')
        page.goto((ROOT/'web/index.html').as_uri())
        page.evaluate((ROOT/'test/browser_recovery_layout.js').read_text())
        browser.close()
        lighting=(ROOT/'test/browser_recovery_lighting.js').read_text()
        for style in ['classic','golden-cels']:
            browser=driver.chromium.launch(executable_path=args.chromium)
            page=browser.new_page()
            page.add_init_script('requestAnimationFrame=()=>0')
            for w,h,k in [(960,540,1),(540,1169,.6),(960,540,.75),(540,1000,1)]:
                page.goto((ROOT/'web/index.html').as_uri())
                measurements=page.evaluate(lighting,[style,w,h,k])
                if measurements:
                    print('Vignette median ms per 100 paints (logical / backing)',measurements,flush=True)
            browser.close()
    print('PRESENTATION_LIVE_PASS orientations=2 styles=2 tiers=3 continuity=1 lighting=1')
if __name__=='__main__':
    main()
