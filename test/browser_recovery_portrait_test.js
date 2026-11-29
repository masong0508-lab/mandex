/* Exercise the production HUD hit regions and captured event handlers. */
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert/strict');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function cut(from,to){
  const i=html.indexOf(from),j=html.indexOf(to,i+from.length);
  assert(i>=0&&j>i,from+' / '+to);return html.slice(i,j);
}
const create=new Function('portrait',`
  const events={},globalEvents={},docEvents={},KEYS={},TID={};
  const window={innerWidth:portrait?390:960,innerHeight:portrait?844:540,visualViewport:{width:portrait?390:960,height:portrait?844:540}};
  const document={hidden:false,addEventListener(name,f){(docEvents[name]||=[]).push(f)},
    body:{getBoundingClientRect(){return {width:window.innerWidth,height:window.innerHeight}}}};
  const cv={style:{},width:960,height:540,addEventListener(name,f){(events[name]||=[]).push(f)},
    setPointerCapture(){},getBoundingClientRect(){return {left:0,top:0,width:W,height:H}}};
  const addEventListener=(name,f)=>{(globalEvents[name]||=[]).push(f)};
  let W=960,H=540,WW=2880,WH=540,GY=480,SX=1050,SY=362,VX=958,VY=420,PULL=92,VKEEP=44,VGRAB=40,VPULL=76;
  let level=10,CL={name:'Test blocks',cols:360,slings:[[128,362],[1050,362],[2010,362]]},slingK=1,COLS=360;
  const targets=[{x:900,y:360,r:14,alive:true,zone:1},{x:1270,y:160,r:12,alive:true,zone:1},
    {x:2400,y:420,r:14,alive:true,zone:2},{x:10,y:25,r:14,alive:false,zone:1}];
  let state='play',man={mode:'aim',x:SX,y:SY,vx:0,vy:0,face:1,seated:false,vlv:false};
  let dragging=false,sodaHold=false,sliderDrag=false,mouseX=0,mouseY=0,hits=[],_vig,men=3;
  let clock=1000,shots=0,dives=0,bankLeft=0,testing=false;
  let time=0,banner=0,hint=0,combo=0,tntLiveFuses=0,shownScore=0;
  const V=8,WALK_T=45,SK='#fff',HAIR='#222',PWTOOLS=['beans','turbo'];
  const pw={tool:'none',sel:null,left:{beans:1,burp:1,turbo:1}},opt={tool:'none'},OPT=()=>opt,toolK=()=>pw.tool;
  const buttons=[],labels=[],fills=[];
  const ctx={beginPath(){},arc(){},fill(){},save(){},restore(){},stroke(){},moveTo(){},lineTo(){},closePath(){},
    measureText(t){return {width:t.length*6}},fillRect(x,y,w,h){fills.push([x,y,w,h])}};
  const txt=(s,x,y)=>labels.push({s,x,y}),rrect=()=>{},ell=()=>{},drawEnd=()=>{},drawToasts=()=>{};
  const uiText=(s,x,y)=>labels.push({s,x,y});
  function btn(x,y,w,h,s,fn,o={}){const b={x,y,w,h,s,fn,disabled:!!o.disabled};hits.push(b);buttons.push(b)}
  ${cut('function hitTest(x,y){','function drawToasts(dt){')}
  const clamp=(v,a,b)=>Math.max(a,Math.min(b,v)),performance={now:()=>clock};
  const gagNew=()=>null,jigNew=()=>null,gagReset=()=>{},audioInit=()=>{},goo=()=>{};
  const toolName=()=>toolK().toUpperCase(),toolOn=id=>toolK()===id,valveOpen=()=>true;
  const targetOffset=t=>[t.ox||0,t.oy||0],summitNeeded=()=>false,pdSave=()=>{};
  const SFX={boing(){},pop(){},plop(){},valveCrack(){}};
  const STX=88,startChug=()=>{man.chug={}},goSelect=()=>{state='select'};
  function launch(){if(man.mode==='aim'&&Math.hypot(man.x-SX,man.y-SY)>=14){shots++;man.mode='fly'}}
  function dive(){if(man.mode!=='fly')return;dives++;
    if(man.pwr==='burp'&&!man.burped)man.burped=true;
    else if(man.pwr==='beans'&&!man.beaned)man.beaned=true;
    else man.dive=true;
  }
  ${cut('function setSling(k){','let zonePaid=')}
  ${cut('function goSling(k){','function zoneAdvance(')}
  const ring=()=>{},popText=()=>{};
  ${cut('function nextMan(','const aliveTargets=')}
  ${cut('const OBJECTIVE_UI=','//  DESTRUCTION CORE')}
  ${cut('function walkQuit(){','// hit everything in a box')}
  ${cut('function releaseWalkTouch(id){','function manStep(')}
  ${cut('function pullVec(){','function launch(){')}
  ${cut('const CAM=','// the last pass over the picture')}
  ${cut('function drawObjectiveEdge(){','function toolPickerStatus(')}
  ${cut('function openToolPicker(){','function toolPickerSelect(')}
  const toolPickerKey=()=>false,toolPickerDown=()=>{},toolPickerUp=()=>{},toolPickerCancel=()=>{};
  ${cut('function pt(e){','function retry(')}
  ${cut('function backFromPlay(){','// =====================================================================\n//  META:')}
  function paint(){buttons.length=labels.length=fills.length=hits.length=0;drawHUD();drawObjectiveEdge()}
  function send(name,id,x,y,extra={}){for(const f of events[name]||[])f({pointerId:id,clientX:x,clientY:y,button:0,pointerType:'touch',preventDefault(){},...extra})}
  function globalSend(name,data={}){let stopped=false;for(const f of globalEvents[name]||[])f({preventDefault(){stopped=true},...data});return stopped}
  function tap(b,id=70){const x=b.x+b.w/2,y=b.y+b.h/2;send('pointerdown',id,x,y);send('pointerup',id,x,y)}
  layoutTick();camTick(0);
  return {CAM,WEB_UI,PLAY_INPUT,KEYS,TID,targets,buttons,labels,fills,send,globalSend,tap,paint,camTick,toScreen,
    openToolPicker,nextMan,backFromPlay,goSling,opt,pw,
    walk(){Object.assign(man,{mode:'walk',wt:25,x:1500,y:440})},
    pose:data=>Object.assign(man,data),man:()=>man,men:n=>{men=n},state:s=>{state=s},
    viewport(h){window.visualViewport.height=h;layoutTick()},hide(){document.hidden=true;for(const f of docEvents.visibilitychange)f({})},
    advance:ms=>{clock+=ms},hud:(comboOn,tnt)=>{combo=comboOn;tntLiveFuses=tnt},
    status:()=>({state,dragging,shots,dives,slingK,W,H,WW,SX,SY})};
`);
function button(h,text){
  const b=h.buttons.find(b=>b.s===text||b.s.startsWith(text+':'));
  assert(b,'Missing visible '+text+' button');return b;
}
function enter(h){
  h.paint();h.tap(button(h,'INSPECT'));h.paint();
  assert(h.CAM.manual&&h.CAM.inspect,'inspection shares the manual camera');
  assert(button(h,'BACK TO AIM'));
}
function key(h,code,key=code){return h.globalSend('keydown',{code,key})}
function pull(h,percent){assert(h.labels.some(l=>l.s==='PULL '+percent+'%'),'expected live pull '+percent+'%')}

const portrait=create(true);
portrait.paint();
for(const label of ['TOOL','< SLING','SLING >'])assert.equal(button(portrait,label).h,60,label+' is 60px tall');
pull(portrait,0);
const [ax,ay]=portrait.toScreen(portrait.man().x,portrait.man().y);
portrait.send('pointerdown',1,ax,ay);
portrait.send('pointermove',1,ax-46*portrait.CAM.z,ay);
portrait.paint();pull(portrait,50);
assert(button(portrait,'INSPECT').disabled,'inspection unavailable during active pull');
portrait.pose({x:portrait.status().SX-8});
portrait.paint();pull(portrait,0);
portrait.pose({x:portrait.status().SX-2*92});
portrait.paint();pull(portrait,100);
for(const gate of [{stun:1},{seated:true},{vlv:true},{chug:{}}]){
  portrait.pose(gate);portrait.paint();pull(portrait,0);
  portrait.pose({stun:0,seated:false,vlv:false,chug:null});
}
portrait.send('pointercancel',1,ax,ay);
portrait.send('pointerup',1,ax,ay);
assert.equal(portrait.status().shots,0);

enter(portrait);
portrait.viewport(844);
assert(portrait.CAM.inspect,'unchanged visual viewport does not cancel inspection');
for(const point of portrait.targets.slice(0,2)){
  const [x,y]=portrait.toScreen(point.x,point.y);
  assert(x>=12&&x<=528&&y>=138&&y<=portrait.status().H-112,'fit features the live district');
}
assert(portrait.toScreen(portrait.targets[2].x,portrait.targets[2].y)[0]>540,'foreign district is excluded');
const fit={x:portrait.CAM.x,y:portrait.CAM.y,z:portrait.CAM.z};
const stock={...portrait.pw.left};
for(const [code,value] of [['BracketRight',']'],['BracketLeft','['],['Space',' '],['KeyT','t'],['KeyR','r']]){
  assert(key(portrait,code,value),'inspection consumes gameplay key '+code);
}
assert.equal(portrait.status().slingK,1);
assert(!portrait.openToolPicker(),'inspection blocks direct tool picker entry');
assert(!portrait.WEB_UI.toolPicker&&!portrait.man().chug&&!portrait.man().vlv&&!portrait.KEYS.Space);
assert.deepEqual(portrait.pw.left,stock);
portrait.pw.tool='valve';
const [vx,vy]=portrait.toScreen(portrait.status().SX-92,420);
portrait.send('pointerdown',9,vx,vy);portrait.send('pointerup',9,vx,vy);
assert(!portrait.man().seated&&!portrait.man().vlv,'a visible valve cannot be activated while inspecting');
portrait.send('pointerdown',10,200,110);
portrait.send('pointermove',10,120,260);
portrait.send('pointerdown',11,200,portrait.status().H-3,{button:2});
assert.equal(portrait.PLAY_INPUT.pan.size,0,'HUD ink and bottom inset do not start a pan');
portrait.send('pointerdown',12,220,300);
portrait.send('pointerdown',13,330,portrait.status().H-4);
assert.equal(portrait.PLAY_INPUT.pan.size,1,'HUD finger does not start a pinch');
portrait.send('pointermove',12,100,300);
assert(portrait.CAM.x>fit.x,'captured world pan responds immediately');
portrait.send('pointerdown',14,350,300);
portrait.send('pointermove',14,500,300);
assert(portrait.CAM.z>fit.z&&portrait.CAM.z<=1.8,'pinch uses existing camera zoom');
portrait.send('pointerup',14,500,300);
portrait.send('pointercancel',12,100,300);
assert.equal(portrait.status().shots,0);
for(let n=0;n<10;n++)portrait.send('wheel',0,300,300,{deltaY:900,deltaMode:0});
assert.equal(portrait.CAM.z,.55);
for(let n=0;n<10;n++)portrait.send('wheel',0,300,300,{deltaY:-900,deltaMode:0});
assert.equal(portrait.CAM.z,1.8);
portrait.paint();portrait.tap(button(portrait,'FIND TARGETS'));
assert.deepEqual({x:portrait.CAM.x,y:portrait.CAM.y,z:portrait.CAM.z},fit,'Find Targets restores live fit');
portrait.paint();portrait.tap(button(portrait,'BACK TO AIM'));
assert(!portrait.CAM.inspect&&!portrait.CAM.manual,'Back to Aim releases the camera');
assert(portrait.toScreen(portrait.status().SX,portrait.status().SY)[0]<540,'Back to Aim shows the wide sling instantly');

for(const change of [
  h=>h.globalSend('blur'),h=>h.hide(),h=>h.viewport(843.95),
  h=>{h.state('win');h.camTick(0)},h=>{h.pose({mode:'fly'});h.camTick(0)},
  h=>h.nextMan(),h=>h.goSling(2),h=>h.backFromPlay(),
  h=>key(h,'Escape','Escape')
]){
  const h=create(true);enter(h);h.send('pointerdown',21,220,300);change(h);
  assert(!h.CAM.inspect&&!h.CAM.manual&&h.PLAY_INPUT.pan.size===0,'lifecycle change releases inspection');
  h.send('pointerup',21,120,300);
  assert.equal(h.status().shots,0,'stale pan release cannot launch');
}
for(const gate of [{vlv:true},{seated:true},{chug:{}},{stun:1}]){
  const h=create(true);h.pose(gate);h.paint();
  assert(button(h,'INSPECT').disabled,'locked aim cannot inspect');h.tap(button(h,'INSPECT'));
  assert(!h.CAM.inspect);
  key(h,'KeyC','c');assert(h.CAM.manual&&!h.CAM.inspect,'generic camera remains available');
}
for(const change of [h=>h.nextMan(),h=>h.backFromPlay()]){
  const h=create(true),[x,y]=h.toScreen(h.man().x,h.man().y);
  h.send('pointerdown',30,x,y);h.send('pointermove',30,x-55,y);assert(h.status().dragging);
  change(h);h.send('pointerup',30,x-55,y);
  assert(!h.status().dragging&&!h.PLAY_INPUT.aim&&h.status().shots===0,'shot replacement and exit clear captured aim');
}
for(const [power,label,spent] of [['burp','BURP BLAST','burped'],['beans','FART JET','beaned'],[null,'BELLY FLOP','dive']]){
  const h=create(true);h.pose({mode:'fly',pwr:power});h.paint();const b=button(h,label);
  assert.deepEqual([b.x,b.w,b.h],[12,h.status().W-24,60],'portrait flight action spans the toolbar');
  h.tap(b);assert(h.man()[spent],'flight button dispatches the corresponding action');h.paint();
  if(power){h.tap(button(h,'BELLY FLOP'));h.paint()}
  const diving=button(h,'DIVING...');
  assert(diving.disabled);
  const calls=h.status().dives;h.tap(diving);
  assert.equal(h.status().dives,calls,'disabled flight button consumes tap without action');
}
const walk=create(true);
walk.walk();walk.paint();walk.tap(button(walk,'NEXT MAN'));walk.paint();
assert.equal(walk.man().mode,'walk','first tap arms the walking exit');
assert(button(walk,'CONFIRM'));
walk.advance(2500);walk.paint();walk.tap(button(walk,'NEXT MAN'));
assert.equal(walk.man().mode,'walk','expired confirmation cannot quit');
walk.advance(2499);walk.paint();walk.tap(button(walk,'CONFIRM'));
assert.equal(walk.man().mode,'done','second tap before 2.5 seconds quits the same man');
const last=create(true);last.men(0);last.walk();last.paint();last.tap(button(last,'END RUN'));
last.nextMan();last.walk();last.paint();last.tap(button(last,'END RUN'));
assert.equal(last.man().mode,'walk','replacement cannot inherit confirmation');
last.globalSend('blur');last.paint();last.tap(button(last,'END RUN'));
assert.equal(last.man().mode,'walk','blur clears an armed walking exit');

const fallback=create(true);fallback.pose({chug:{}});
fallback.send('pointerdown',44,220,300,{button:2});
assert(fallback.CAM.manual&&!fallback.CAM.inspect&&fallback.PLAY_INPUT.pan.size===1,'right drag still enters generic camera');
const landscape=create(false);landscape.paint();
assert.equal(button(landscape,'TOOL').h,32);
assert.equal(button(landscape,'< SLING').h,32);
assert(button(landscape,'CAMERA'));
landscape.walk();landscape.paint();landscape.tap(button(landscape,'NEXT MAN'));
assert.equal(landscape.man().mode,'done','landscape continues to exit on a single tap');
console.log('WEB_RECOVERY_PORTRAIT_PASS controls=1 pull=1 inspection=1 gestures=1 keys=1 lifecycle=9 flight=3 walk_exit=1 landscape=1');
