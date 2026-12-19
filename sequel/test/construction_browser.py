"""Capture layered construction through the packaged production renderer.

Camera positions are staged through two test-only closure handles. Fracture,
pickup and throw use the ordinary keyboard / touch handlers and fixed-step
controller. No production source, inventory, damage or part pose is replaced.
These are reproducible integration views, not an unaided gameplay recording.
The existing salvage_browser.py independently walks and clears all six jobs.
"""
import argparse
import json
import os
import tempfile
from pathlib import Path

from playwright.sync_api import sync_playwright

from browser_playthrough import HTML, OBSERVE, TEST_CLOCK, open_game, enter_practice_jobs


def play(page, output, mobile):
    prefix = "touch" if mobile else "desktop"
    click = "tap" if mobile else "click"
    events = []

    def checkpoint(phase):
        state = page.evaluate("""() => {
          const w=window.constructionWorld,m=window.carried;
          return {time:w?.time,tools:w?.tools,charging:w?.charging,
            held:w?.held?.id??null,winching:w?.winching?.id??null,
            carried:m?{id:m.id,state:m.state,vx:m.vx,vy:m.vy,vz:m.vz,
              speed:Math.hypot(m.vx,m.vy,m.vz)}:null,
            player:w?{x:w.player.x,y:w.player.y,z:w.player.z,
              yaw:w.player.yaw,pitch:w.player.pitch}:null};
        }""")
        events.append({"phase":phase,**state})
        (output/f"{prefix}-progress.json").write_text(json.dumps(events,indent=2)+"\n")

    enter_practice_jobs(page, mobile)
    getattr(page.locator("#day-job"), click)()
    page.evaluate("advance(1)")
    assert page.locator("#power-name").text_content() in ("Body sling", "E · Body sling")
    page.evaluate("""() => {
      const w = constructionWorld;
      w.population.configure({pedestrians:0,enemies:0});
      w.showModel=false; w.impactView=false; w.bump=true;
      const g=w.buildings.find(g=>g.plan.kind==='retail');
      window.wall=g.rows[0][0].members.find(m=>m.role==='wall'&&m.h>2);
      window.initialIds=wall.layerParts.map(m=>m.id);
      window.cameraAt=(x,y,z,tx,ty,tz)=>Object.assign(w.player,{
        x,y,z,yaw:Math.atan2(tx-x,tz-z),
        pitch:Math.atan2(ty-y,Math.hypot(tx-x,tz-z)),vy:0
      });
      window.wallView=()=>{cameraAt(wall.x-1.6,2.6,wall.z-5.1,wall.x,wall.y,wall.z);drawConstruction();};
      window.aimPanel=index=>{
        const m=index<0?wall:wall.layerParts[index],end=m.w<m.d;
        const nx=end?(Math.sign(m.dx)||1):0,nz=end?0:(Math.sign(m.dz)||1);
        cameraAt(m.x+nx*1.8,Math.max(1.86,m.y),m.z+nz*1.8,m.x,m.y,m.z);
        drawConstruction();return constructionWorld.trace().member?.role;
      };
      wallView();
    }""")

    def capture(name):
        path = output / f"{prefix}-{name}.png"
        page.screenshot(path=str(path))
        checkpoint(name)

    def advance(frames):
        # Avoid one oversized browser callback; the real adapter caps backlog.
        page.evaluate("n=>advance(n)", frames)

    def punch():
        if mobile:
            page.locator("#pulse3d").tap(force=True)
            advance(1)
        else:
            page.keyboard.down("f")
            advance(1)
            page.keyboard.up("f")
        advance(20)

    capture("01-intact-wall")
    page.evaluate("aimPanel(-1)")
    punch()
    assert page.evaluate("wall.expanded && wall.layerParts.some(m=>m.role==='cladding'&&m.state!=='fixed')")
    assert page.evaluate("wall.layerParts.filter(m=>m.role==='stud').every(m=>m.state==='fixed')")
    assert page.evaluate("wall.layerParts.filter(m=>m.role==='plaster').every(m=>m.state==='fixed')")
    assert page.evaluate("wall.bay.state==='fixed'")
    page.evaluate("wallView()")
    capture("02-exposed-studs-plaster")
    # Remove the two layers locally. Each punch goes through normal targeting;
    # the framing and the original room must survive the sequence.
    for index in (1, 2, 3):
        for _ in range(4):
            if page.evaluate("i=>wall.layerParts[i].state!=='fixed'", index):
                break
            page.evaluate("i=>aimPanel(i)", index)
            punch()
    advance(180)
    assert page.evaluate("wall.bay.state==='fixed'")
    assert page.evaluate("wall.layerParts.some(m=>m.state==='rest')")
    assert page.evaluate("wall.layerParts.every((m,i)=>m.id===initialIds[i])")
    page.evaluate("wallView()")
    capture("03-settled-physical-debris")

    # Pick a real sleeping fragment with an unobstructed short sight line.
    # Only the camera is staged; the actual Q/touch input must acquire it.
    selected = page.evaluate("""() => {
      const w=constructionWorld;
      for(const m of wall.layerParts)if(m.state==='rest'){
        for(const [dx,dz] of [[0,-2],[0,2],[-2,0],[2,0],[-1.5,-1.5],[1.5,-1.5]]){
          cameraAt(m.x+dx,1.86,m.z+dz,m.x,m.y,m.z);
          const hit=w.trace();
          if(hit.member===m && w.fragmentTarget(hit)===m){window.carried=m;drawConstruction();return m.id;}
        }
      }
      return null;
    }""")
    assert selected, "No surviving physical fragment was reachable for pickup"
    assert "Grab fragment" in page.locator("#target").text_content()
    touch = None
    if mobile:
        touch = page.context.new_cdp_session(page)
        rect = page.locator("#pull3d").bounding_box()
        finger = {"id": 1, "x": rect["x"]+rect["width"]/2, "y": rect["y"]+rect["height"]/2}
        touch.send("Input.dispatchTouchEvent", {"type":"touchStart","touchPoints":[finger]})
    else:
        page.keyboard.down("q")
    advance(30)
    assert page.evaluate("constructionWorld.held===carried && !constructionWorld.tools && !constructionWorld.charging")
    assert "Release to throw" in page.locator("#target").text_content()
    capture("04-body-kit-grab")
    checkpoint("before-two-finger-look" if mobile else "before-keyboard-look")
    if mobile:
        second = {"id":2,"x":page.viewport_size["width"]*.72,"y":240}
        touch.send("Input.dispatchTouchEvent", {"type":"touchStart","touchPoints":[finger,second]})
        second["y"] = 155
        touch.send("Input.dispatchTouchEvent", {"type":"touchMove","touchPoints":[finger,second]})
        advance(2)
        checkpoint("before-fragment-release")
        # CDP touchEnd requires an empty point list. Finish the two-finger
        # gesture together, as the production touch mission route does.
        touch.send("Input.dispatchTouchEvent", {"type":"touchEnd","touchPoints":[]})
        touch.detach()
    else:
        page.keyboard.down("ArrowUp")
        advance(20)
        page.keyboard.up("ArrowUp")
        checkpoint("before-fragment-release")
        page.keyboard.up("q")
    checkpoint("after-fragment-release")
    assert page.evaluate("carried.state==='loose' && constructionWorld.held===null && Math.hypot(carried.vx,carried.vy,carried.vz)>20")
    advance(35)
    page.evaluate("wallView()")
    capture("05-thrown-fragment")

    # Inspect a pitched roof on the same unchanged building. Punch both skins
    # from above; rafters remain attached to their real deck bearings.
    page.evaluate("""() => {
      const w=constructionWorld,g=wall.bay.building;
      window.roof=g.rows.at(-1)[0].roofParts;
      window.roofView=()=>{const m=roof[6];cameraAt(m.x-8,m.y+3.8,m.z-9,m.x,m.y-.3,m.z);drawConstruction();};
      window.aimRoof=i=>{const m=roof[i];cameraAt(m.x,m.y+2.2,m.z,m.x,m.y,m.z);drawConstruction();};
      roofView();
    }""")
    capture("06-intact-pitched-roof")
    for index in (0, 1):
        page.evaluate("i=>aimRoof(i)", index)
        punch()
    assert page.evaluate("roof.slice(0,2).every(m=>m.state!=='fixed')")
    assert page.evaluate("roof.filter(m=>m.role==='rafter').every(m=>m.state==='fixed')")
    page.evaluate("roofView()")
    capture("07-exposed-rafters")
    showcase = None
    if not mobile:
        # The existing deterministic streaming map has a two-storey cottage
        # in Juniper Village. Stage only the camera, then let the ordinary
        # world step stream the lot before punching its actual outer skin.
        page.evaluate("cameraAt(288,1.86,580,288,1.86,581)")
        advance(21)
        showcase = page.evaluate("""() => {
          const w=constructionWorld;
          window.house=w.buildings.find(g=>g.remote&&g.plan===w.plans.cottage);
          window.houseWall=house.rows[0][0].members.find(m=>m.role==='wall'&&m.h>2);
          window.houseView=()=>{cameraAt(house.x-9,4.8,house.z+10.5,house.x,3,house.z);drawConstruction();};
          houseView();
          return {town:w.country.label,plan:house.plan.name,x:house.x,z:house.z};
        }""")
        capture("08-village-cottage-intact")
        page.evaluate("""() => {
          const m=houseWall;
          cameraAt(m.x-1.8,1.86,m.z,m.x,m.y,m.z);drawConstruction();
        }""")
        punch()
        assert page.evaluate("houseWall.expanded&&houseWall.layerParts.some(m=>m.role==='cladding'&&m.state!=='fixed')")
        assert page.evaluate("houseWall.bay.state==='fixed'&&houseWall.layerParts.filter(m=>m.role==='stud').every(m=>m.state==='fixed')")
        page.evaluate("houseView()")
        capture("09-village-cottage-exposed")
    assert page.evaluate("document.querySelector('#yard canvas').getContext('webgl2').getError()") == 0
    return {"input":prefix,"picked_member":selected,"finite_ids":page.evaluate("wall.layerParts.map(m=>m.id)"),
            "town_showcase":showcase,
            "capture_method":"Production renderer, test-only camera staging, real fracture/grab/throw input",
            "clock":"Deterministic requestAnimationFrame with production 60 Hz simulation; no FPS measurement",
            "injected_damage":False,"injected_part_poses":False}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--html",type=Path,default=HTML)
    parser.add_argument("--output",type=Path,default=Path(__file__).resolve().parent/"output"/"construction")
    args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    source=args.html.resolve(strict=True).read_text(encoding="utf-8")
    marker="return {active,frame,enter,enterHub:"
    assert source.count(marker)==1, "Could not expose the production draw handle"
    # Resolve the live controller world when observed. Travel can either
    # restore its retained hub or construct a new job; the harness must not
    # depend on the spelling of that production selection expression.
    source=source.replace(marker,
        'Object.defineProperty(window,"constructionWorld",{get:()=>world});'
        "window.drawConstruction=()=>{render(world,1,true);hud();};"+marker)
    errors=[];reports=[]
    method={"status":"running","capture_method":"Packaged production renderer with test-only camera staging",
            "input":"Real keyboard and touch handlers for fracture, grab and throw",
            "clock":"Deterministic requestAnimationFrame with production 60 Hz simulation; no FPS measurement",
            "injected_damage":False,"injected_part_poses":False,"reports":reports}
    manifest=args.output/"capture-method.json"
    manifest.write_text(json.dumps(method,indent=2)+"\n")
    try:
        with tempfile.TemporaryDirectory(prefix="yard-construction-") as temporary:
            html=Path(temporary)/"construction-harness.html";html.write_text(source,encoding="utf-8")
            with sync_playwright() as pw:
                browser=pw.chromium.launch(executable_path=os.environ.get("CHROMIUM") or None,args=["--enable-unsafe-swiftshader"])
                for mobile in (False,True):
                    context=browser.new_context(offline=True,viewport={"width":540 if mobile else 1280,"height":960 if mobile else 800},
                                                is_mobile=mobile,has_touch=mobile)
                    context.add_init_script(OBSERVE+TEST_CLOCK)
                    page=open_game(context,html,False,errors)
                    try:
                        reports.append(play(page,args.output,mobile))
                    except Exception as error:
                        method["failed_input"]="touch" if mobile else "desktop"
                        method["error"]=repr(error)
                        try:
                            page.screenshot(path=str(args.output/(method["failed_input"]+"-failure.png")))
                        except Exception as capture_error:
                            method["failure_capture_error"]=repr(capture_error)
                        raise
                    finally:
                        context.close()
                browser.close()
        assert not errors,errors
        method["status"]="passed"
    finally:
        if method["status"]!="passed":method["status"]="failed"
        method["page_errors"]=errors
        manifest.write_text(json.dumps(method,indent=2)+"\n")
    print(json.dumps({"check":"layered construction keyboard/touch","captures":16,"reports":reports}))


if __name__=="__main__":
    main()
