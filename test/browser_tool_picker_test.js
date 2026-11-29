/* Actual browser tool chooser, stock, modal pointer ownership and layouts. */
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
const cut=(a,b)=>{const i=html.indexOf(a),j=html.indexOf(b,i+a.length);assert(i>=0&&j>i,a);return html.slice(i,j)};
const create=new Function(`
  let W=540,H=720,state='play',dragging=false,SX=128,SY=362,hits=[];
  const pw={tool:'none',sel:null,left:{beans:1,towel:1,splat:1,turbo:1,quake:1,burp:1,breaker:1}};
  let man={mode:'aim',x:SX,y:SY},men=3,bankLeft=0;const gagNew=()=>({}),jigNew=()=>({});
  const PD={unlockAll:false,opt:{tool:'towel'}},OPT=()=>PD.opt;
  let cleared=0,saves=0,pops=0,resets=0;
  const storyDone=()=>cleared,pdTouch=()=>{},pdSave=()=>{saves++},SFX={pop(){pops++}};
  const CAM={inspect:null},WEB_UI={toolPicker:false,toolPointer:null};
  const PLAY_INPUT={aim:null,soda:null,pan:new Map()};
  const cv={setPointerCapture(){}};
  const resetPlayInput=()=>{resets++;WEB_UI.toolPicker=false;WEB_UI.toolPointer=null;};
  const ev=id=>({pointerId:id,button:0,preventDefault(){}});
  ${cut('function nextMan(', 'const aliveTargets=')}
  ${cut('const TOOLS=','function drawValve(')}
  ${cut('const TOOL_PICKER_DETAILS=','function star(')}
  return {PD,get man(){return man},pw,nextMan,WEB_UI,PLAY_INPUT,ev,openToolPicker,closeToolPicker,toolPickerSelect,toolPickerStatus,
    toolPickerLayout,toolPickerHit,toolPickerDown,toolPickerUp,toolPickerCancel,toolPickerKey,toolPickerAllowed,
    size:(w,h)=>{W=w;H=h},clears:v=>cleared=v,drag:v=>dragging=v,
    stats:()=>({saves,pops,resets}),ids:()=>['none'].concat(toolList().map(t=>t.id))};
`);
const a=create();let count=0;
for(const [w,h] of [[540,720],[540,960],[540,1240],[960,540]]){
  a.size(w,h);const p=a.toolPickerLayout(w,h);
  assert(p.x>=0&&p.y>=0&&p.x+p.w<=w&&p.y+p.h<=h,'panel fits');
  assert.deepStrictEqual(p.cards.map(c=>c.id),a.ids(),'all tools');
  const rects=[...p.cards,p.close];
  for(let i=0;i<rects.length;i++){
    const c=rects[i];
    assert(c.x>=p.x&&c.y>=p.y&&c.x+c.w<=p.x+p.w&&c.y+c.h<=p.y+p.h,'card fits');
    for(let j=i+1;j<rects.length;j++){
      const d=rects[j];
      assert(c.x+c.w<=d.x||d.x+d.w<=c.x||c.y+c.h<=d.y||d.y+d.h<=c.y,'no overlapping hit boxes');
    }
    count++;
  }
}
a.size(540,720);assert(a.openToolPicker());
const p=a.toolPickerLayout(540,720),q=p.cards.find(c=>c.id==='quake'),x=q.x+q.w/2,y=q.y+q.h/2;
a.toolPickerDown(a.ev(1),x,y);a.toolPickerDown(a.ev(2),x,y);a.toolPickerUp(a.ev(2),x,y);
assert(a.WEB_UI.toolPicker&&a.pw.sel===null,'foreign touch cannot choose');
a.toolPickerUp(a.ev(1),x,y);
assert(!a.WEB_UI.toolPicker&&a.pw.sel==='quake'&&a.pw.left.quake===1,'choose once without spending');
assert.strictEqual(a.stats().saves,0,'shot override does not save');
assert.strictEqual(a.PD.opt.tool,'towel','remembered preference survives selection');
assert(a.openToolPicker());a.pw.left.beans=0;
assert.strictEqual(a.toolPickerStatus('beans'),'USED');
assert(!a.toolPickerSelect('beans'),'spent disabled');
assert(!a.toolPickerSelect('valve'),'locked disabled');
assert(!a.toolPickerSelect('__proto__'),'unknown ID rejected');
assert.strictEqual(a.pw.sel,'quake','invalid choices preserve power');
a.clears(3);assert(a.toolPickerSelect('valve'));assert.strictEqual(a.pw.sel,null);
a.man.seated=true;a.man.vlv=true;a.man.x=10;
assert(a.openToolPicker());assert(a.toolPickerSelect('turbo'));
assert(!a.man.seated&&!a.man.vlv&&a.man.x===128,'changing valve restores sling');
assert(a.openToolPicker());a.toolPickerDown(a.ev(3),x,y);a.toolPickerCancel(3);a.toolPickerUp(a.ev(3),x,y);
assert(a.WEB_UI.toolPicker&&a.pw.sel==='turbo','cancelled touch cannot choose');
a.toolPickerDown(a.ev(4),x,y);a.toolPickerUp(a.ev(4),x+35,y);
assert(a.WEB_UI.toolPicker&&a.pw.sel==='turbo','slide cannot choose');
assert(a.toolPickerKey({code:'Escape',preventDefault(){}}));assert(!a.WEB_UI.toolPicker);
a.drag(true);assert(!a.openToolPicker(),'held pull blocks picker');a.drag(false);
a.pw.sel='burp';assert(!a.openToolPicker(),'charged soda protected');a.pw.sel=null;
a.pw.sel='burp';a.pw.left.burp=0;assert(a.openToolPicker());assert(a.toolPickerSelect('turbo'));assert.strictEqual(a.pw.sel,'turbo','stale spent soda cannot prevent arming');
a.man.mode='walk';assert(!a.openToolPicker(),'no tools during walk');a.man.mode='aim';
assert(a.openToolPicker());a.toolPickerKey({code:'Digit4',preventDefault(){}});assert(a.WEB_UI.toolPicker,'spent shortcut rejected');
a.toolPickerKey({code:'Digit5',preventDefault(){}});assert(!a.WEB_UI.toolPicker&&a.pw.sel==='towel','keyboard selects');
const key=code=>a.toolPickerKey({code,preventDefault(){}});
assert(a.openToolPicker());key('Home');assert.strictEqual(a.WEB_UI.toolFocus,'none');
key('ArrowRight');assert.strictEqual(a.WEB_UI.toolFocus,'valve');
key('ArrowRight');assert.notStrictEqual(a.WEB_UI.toolFocus,'beans','skip used gadget');
key('End');assert.strictEqual(a.WEB_UI.toolFocus,'breaker');
key('Enter');assert(!a.WEB_UI.toolPicker&&a.pw.sel==='breaker');
assert(a.openToolPicker());key('Numpad5');assert(!a.WEB_UI.toolPicker&&a.pw.sel==='towel');
assert(a.openToolPicker());key('Digit9');assert(!a.WEB_UI.toolPicker&&a.pw.sel==='breaker');
assert(a.openToolPicker());assert(a.toolPickerSelect('none'));assert.strictEqual(a.pw.sel,null);
assert.strictEqual(a.PD.opt.tool,'towel');
a.nextMan();assert.strictEqual(a.pw.sel,'towel','replacement gets the available preferred power');
a.pw.left.towel=0;a.nextMan();assert.strictEqual(a.pw.sel,null,'depleted preference cannot re-arm');
assert.strictEqual(a.pw.tool,'none');
assert.strictEqual(a.stats().saves,0);
assert(html.includes('if(!WEB_UI.toolPicker)update(WEB_SIM_DT);'),'simulation pauses');
assert(html.includes('if(WEB_UI.toolPicker){const p=pt(e);toolPickerUp('),'real pointer-up routed');
assert(html.includes("if(state==='play'&&WEB_UI.toolPicker){toolPickerDown"),'real pointer-down routed');
assert(html.includes('WEB_UI.toolPicker=false;WEB_UI.toolPointer=null;\n  cancelAim()'),'gameplay reset closes picker');
const fire=new Function('stock','selected','pull','mode','status',`
  const SX=128,SY=362,PULL=92,time=0,state=status;
  let men=3,hint=1,shots=0;
  const man={mode,x:SX-pull,y:SY,inf:0,bel:0,pwr:null,face:1};
  const pw={sel:selected,left:{beans:1,towel:1,splat:1,turbo:stock,breaker:stock,quake:1,burp:1}};
  ${cut('const PWTOOLS=', ';')};
  const stats={pw_turbo:0,pw_burp:0,pw_breaker:0,inflated:0};
  const ST=()=>stats,burpMult=()=>1.2,ring=()=>{},popText=()=>{},pdTouch=()=>{},onShot=()=>shots++;
  const SFX={launch(){},wooo(){}},flightFaceFor=()=>1,flightPitch=()=>0;
  ${cut('function pullVec(','// ---- BURPBURSTER')}
  launch(); if(mode==='aim'&&pull>=14&&status==='play')launch();
  return {man,pw,men,shots,stats};
`);
let f=fire(1,'turbo',70,'aim','play');
assert.strictEqual(f.man.pwr,'turbo');assert.strictEqual(f.pw.left.turbo,0);
assert.strictEqual(f.stats.pw_turbo,1);assert.strictEqual(f.men,2);assert.strictEqual(f.shots,1,'duplicate launch rejected');
assert(Math.abs(f.man.vx-70*9.2*1.35)<1e-8,'real turbo boost');
f=fire(1,'breaker',70,'aim','play');assert.strictEqual(f.man.pwr,'breaker');assert.strictEqual(f.pw.left.breaker,0);assert.strictEqual(f.stats.pw_breaker,1);assert.strictEqual(f.shots,1);
f=fire(0,'breaker',70,'aim','play');assert.strictEqual(f.man.pwr,null);assert.strictEqual(f.pw.left.breaker,0);
for(const stock of [0,-1,.5,NaN]){f=fire(stock,'turbo',70,'aim','play');assert.strictEqual(f.man.pwr,null);assert(Object.is(f.pw.left.turbo,stock));assert.strictEqual(f.stats.pw_turbo,0);assert.strictEqual(f.shots,1)}
f=fire(1,'__proto__',70,'aim','play');assert.strictEqual(f.man.pwr,null);assert.strictEqual(f.pw.left.turbo,1);
f=fire(1,'turbo',7,'aim','play');assert.strictEqual(f.shots,0);assert.strictEqual(f.pw.left.turbo,1);assert.strictEqual(f.pw.sel,'turbo');
for(const [mode,status] of [['fly','play'],['aim','win']]){f=fire(1,'turbo',70,mode,status);assert.strictEqual(f.shots,0);assert.strictEqual(f.pw.left.turbo,1)}
// Exercise the aim renderer before firing the same shot. Capture canvas dot
// positions so a disconnected helper cannot satisfy this regression.
const drawGuide=cut("  if(man.mode==='aim'&&dragging)",'  const hero=man.mode');
const sample=new Function('selected','stock','pull','inf','bel','guide',`
  const SX=128,SY=362,PULL=92,time=0,state='play',G=900,dragging=true;
  let men=3,hint=1;
  const man={mode:'aim',x:SX-pull,y:SY+4,inf,bel,face:1};
  const pw={sel:selected,left:{turbo:stock,towel:stock}};
  ${cut('const PWTOOLS=', ';')};
  const dots=[],ctx={beginPath(){},arc(x,y){dots.push([x,y])},fill(){}};
  const OPT=()=>({guide}),ST=()=>({}),ring=()=>{},popText=()=>{},pdTouch=()=>{},onShot=()=>{};
  const SFX={launch(){},wooo(){}},flightFaceFor=()=>1,flightPitch=()=>0;
  ${cut('function pullVec(','// ---- BURPBURSTER')}
  ${drawGuide}
  const stockAfterDraw=pw.left[selected];
  launch();
  return {dots,man,stockAfterDraw};
`);
for(const [power,stock,pull,inf,bel] of [
  [null,0,60,0,0],['turbo',1,60,.6,.2],['towel',1,60,0,0],
  ['turbo',.5,-130,.3,0],['towel',0,130,0,.2]
]){
  const {dots,man,stockAfterDraw}=sample(power,stock,pull,inf,bel,2);
  if(power)assert.strictEqual(stockAfterDraw,stock);
  assert.strictEqual(dots.length,22);
  for(let i=0;i<dots.length;i++){
    const t=.06+.075*i;
    assert(Math.abs(dots[i][0]-(man.x+man.vx*t))<1e-7,'dot uses actual launch origin and speed');
    assert(Math.abs(dots[i][1]-(man.y+man.vy*t+(man.pwr==='towel'?135:450)*t*t))<1e-7,
      'dot uses actual launch and glide');
  }
}
assert.strictEqual(sample('turbo',1,2,0,0,2).dots.length,0);
assert.strictEqual(sample('turbo',1,60,0,0,0).dots.length,0);
assert.strictEqual(sample('turbo',1,60,0,0,1).dots.length,7);
new Function(cut('<script>','</script>').slice(8));
console.log('WEB_TOOL_PICKER_PASS layout_rects='+count+' touch_owner=1 drag_cancel=1 stock=1 valve=1 pause=1 keyboard=1 launch_stock=1 duplicate_launch=1');
