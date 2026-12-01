#!/usr/bin/env python3
"""Live Chromium test of the real 20 three-part circuits, wide HQ
reward accounting, walk tubes, save boundaries and responsive directory."""
import argparse, json, os
from pathlib import Path
from playwright.sync_api import sync_playwright

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--out-dir",default="out/browser-relay")
    parser.add_argument("--chromium",default=os.environ.get("CHROMIUM_EXECUTABLE"))
    a=parser.parse_args()
    out=Path(a.out_dir);out.mkdir(parents=True,exist_ok=True)
    html=(Path(__file__).resolve().parents[1]/"web/index.html")
    script=r"""() => {
      let checks=0,transitions=0,finaleTransitions=0,walks=0;
      function ok(v,s){checks++;if(!v)throw Error(s)}
      OPT().fight=false;OPT().collapse=false;
      for(let k=0;k<20;k++){
        const l=640+k;load(l);ok(level===l&&CL.relayPhase===0&&CL.walk,'first phase');
        const old=PD.stars[l]||0;
        men=0;score=12345;lv.shots=5;lv.booms=2;combo=2;comboPeak=3;comboLeft=2;
        let last=score;
        for(let d=0;d<3;d++){
          ok(level===l&&CL.relayPhase===d&&state==='play','phase id');
          ok(targets.length===TRIAL_META[l-40+20*d-60][7],'actual phase target layout');
          if(CL.walk)walks++;
          for(const t of targets)t.alive=false;
          winT=1.61;update(1/60);
          if(d<2){
            transitions++;
            last+=3000;ok(state==='play'&&CL.relayPhase===d+1&&men===(d+1)*6&&score===last,'phase bonus exactly once');
            ok(lv.shots===5&&lv.booms===2&&(PD.stars[l]||0)===old,'retain run stats but no early save');
            ok(man.mode==='aim'&&!dragging&&chunks.length===0&&cases.length===0,'fresh stage input and debris');
          }else ok(state==='win'&&score===last+men*3000&&(PD.stars[l]||0)>=1,'final award only once');
        }
        retry();ok(level===l&&CL.relayPhase===0&&score===0,'retry returns to first phase');
      }
      load(39);const base=men;
      goSling(2);for(const t of targets)if(t.zone<2)t.alive=false;
      const before=score;zoneAdvance(false);ok(men===base+8&&score===before+6000,'HQ skipped-sling rewards');
      zoneAdvance(false);ok(men===base+8&&score===before+6000,'HQ rewards never duplicate');
      load(620);enterWalk();man.x=120;man.y=200;
      tubes=[{ax:120,ay:200,bx:180,by:120,r:26,ang:0,sp:480,col:'#fff'}];
      const clock=man.wt;walkTubeStep(man,1/60);
      ok(man.mode==='walk'&&man.x===180&&man.y===120&&man.wt===clock&&man.vx===176&&man.tubeCd>.8,'walk tube transfers safely');
      const x=man.x;walkTubeStep(man,1/60);ok(man.x===x,'transfer cooldown');
      delete PD.stars[1009];delete PD.stars[1098];
      PD.unlockAll=true;ok(!chapter4Open()&&!trialVisible(1010)&&!trialVisible(1098),'chapter stays hidden even with cheat');
      ok(startStory(1109)===false,'hidden finale cannot start through selector');
      PD.unlockAll=false;
      const savedBtn=btn;let controls=[];
      btn=function(x,y,w,h,label,fn,o){controls.push({x,y,w,h,label,fn});return savedBtn(x,y,w,h,label,fn,o)};
      try {
        const visit=(tab,expected)=>{
          state='select';selTab=tab;trialDistrict=0;layoutTick();
          let visited=new Set(),pages=0;
          for(let page=0;page<expected;page++){
            WEB_UI.districtPicker=true;trialDirectoryPage=page;controls=[];draw();
            ok(controls.some(c=>c.label==='CHAPTER 4')===chapter4Open(),'chapter tab visibility');
            const districtButtons=controls.filter(c=>c.label==='');
            ok(districtButtons.length>0,'directory page has district cards');pages++;
            for(const card of districtButtons){
              card.fn();ok(trialDistrict>=0&&trialDistrict<expected&&!visited.has(trialDistrict),'distinct district');
              visited.add(trialDistrict);WEB_UI.districtPicker=true;
            }
            if(visited.size===expected)break;
            const next=controls.find(c=>c.label==='PAGE >');ok(!!next,'next-page control');next.fn();
            ok(trialDirectoryPage===page+1,'directory next page advances');
          }
          ok(visited.size===expected,'all visible groups reached');
        };
        visit(4,48);
        PD.stars[1009]=1;ok(trialVisible(1098)&&!chapter4Open()&&!trialVisible(1010),'qualifier alone appears');
        visit(4,49);
        ok(startStory(1098)===true,'qualifier starts');const phases=CL.relayCount;
        ok(phases===6,'qualifier has six stages');
        for(let d=0;d<phases;d++){
          ok(level===1098&&CL.relayPhase===d,'qualifier correct phase');
          nextAfterWin();ok(level===1098&&CL.relayPhase===d&&state==='play','next action cannot skip qualifier phase');
          for(const t of targets)t.alive=false;
          winT=1.61;update(1/60);
          if(d<phases-1)ok(!chapter4Open()&&state==='play','intermediate qualifier does not reveal chapter');
        }
        ok(state==='win'&&chapter4Open(),'finishing qualifier reveals chapter');
        ok(PD.stars[1098]>0,'earned completion persisted');
        nextAfterWin();ok(level===1010&&selTab===5,'secret city begins at level 1011');
        visit(4,48);visit(5,5);
        ok(startStory(1109)===true&&CL.relayCount===18,'finale available after unlock');
        nextAfterWin();ok(level===1109&&CL.relayPhase===0&&state==='play','next action cannot bypass summit');
        const firstScore=score;
        for(let d=0;d<18;d++){
          const meta=TRIAL_META[d<7?1050+d:1039+d-7];
          ok(level===1109&&CL.relayPhase===d&&CL.name===meta[0]&&targets.length===meta[7],'finale loads original sector '+d);
          const privateStart=CONTRACT_START+CONTRACTS.length;
          ok(finaleSource(d)===(d<7?privateStart+d:1099+d-7),'private Metro source space '+d);
          if(d<7)ok(finaleSource(d)>=privateStart&&!CONTRACTS[finaleSource(d)-CONTRACT_START],'no public job aliases private sector');
          if(d===17){
            ok(summitNeeded(),'last phase requires the summit');
            man.x=105*V;man.y=6*V;man.mode='fly';summitVisit();
            ok(summitNeeded(),'flying over the summit does not count');
            man.mode='walk';summitVisit();
            ok(!summitNeeded(),'walking reaches the summit');
          }
          for(const t of targets)t.alive=false;
          winT=1.61;update(1/60);
          if(d<17){
            finaleTransitions++;
            ok(state==='play'&&CL.relayPhase===d+1&&score===firstScore+3000*(d+1)&&!PD.stars[1109],
               'finale advances without awarding a public win '+d);
          }
        }
        ok(state==='win'&&PD.stars[1109]>0,'finale writes its public record');
        for(let i=CONTRACT_START+CONTRACTS.length;i<CONTRACT_START+CONTRACTS.length+7;i++)
          ok(!PD.stars[i]&&!PD.best[i],'private Metro never receives progress');
        nextAfterWin();ok(state==='ending','finale opens the ending');
      } finally {btn=savedBtn;}
      return {checks,transitions,finaleTransitions,walkPhases:walks,levels:LEVELS.length}
    }"""
    results=[]
    with sync_playwright() as p:
        browser=p.chromium.launch(headless=True, executable_path=a.chromium or None,args=["--no-sandbox"])
        for width,height in [(960,540),(390,844)]:
            page=browser.new_page(viewport={"width":width,"height":height})
            errors=[]
            page.on("pageerror",lambda e:errors.append(str(e)))
            page.add_init_script("window.requestAnimationFrame=()=>0;window.setInterval=()=>0;try{localStorage.clear()}catch(e){}")
            page.goto(html.as_uri(),wait_until="load")
            result=page.evaluate(script)
            assert not errors,errors
            result["viewport"]=[width,height];results.append(result)
            page.screenshot(path=str(out/("directory-%sx%s.png"%(width,height))))
            page.close()
        browser.close()
    (out/"report.json").write_text(json.dumps(results,indent=2))
    print("BROWSER_RELAY_LIVE_PASS",json.dumps(results))
if __name__=="__main__":
    main()
