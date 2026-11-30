'use strict';
// Run the shipped game and its event listeners. The live suite additionally
// exercises real Canvas path occlusion, character pixels and browser capture.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const source=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8').split('<script>')[1].split('</script>')[0];
const noop=()=>{},events={},labels=[],ellipses=[],captures=new Set(),intervals=new Map();
let savedProgress,writes=0,blocked=false,randoms=0,observing,canvasWidth=960;
class ResizeObserver{constructor(cb){this.cb=cb}observe(){observing=this}disconnect(){observing=null}}
const math=Object.create(Math);math.random=()=>{randoms++;return .43};
const listener=target=>(name,fn)=>(events[target+name]||=[]).push(fn);
const identityTransform={a:1,b:0,c:0,d:1,e:0,f:0,inverse(){return this},multiply(other){return other}};
const context=new Proxy({measureText:s=>({width:s.length*9}),getTransform:()=>identityTransform,
  fillText:(s,x,y)=>labels.push({s,x,y}),ellipse:(...e)=>ellipses.push(e),
  isPointInPath:(p,x,y)=>p.contains(x,y),
  createLinearGradient:()=>({addColorStop:noop}),createRadialGradient:()=>({addColorStop:noop})},{get:(o,k)=>k in o?o[k]:noop});
class Path2D{
  constructor(){this.points=[];this.oval=null;return new Proxy(this,{get:(o,k)=>k in o?o[k]:noop})}
  ellipse(...args){this.oval=args}
  moveTo(x,y){this.points=[[x,y]]}
  lineTo(x,y){this.points.push([x,y])}
  bezierCurveTo(ax,ay,bx,by,x,y){
    const [sx,sy]=this.points.at(-1);
    for(let i=1;i<=6;i++){
      const t=i/6,u=1-t;
      this.lineTo(u**3*sx+3*u*u*t*ax+3*u*t*t*bx+t**3*x,u**3*sy+3*u*u*t*ay+3*u*t*t*by+t**3*y);
    }
  }
  quadraticCurveTo(ax,ay,x,y){
    const [sx,sy]=this.points.at(-1);
    this.bezierCurveTo((sx+2*ax)/3,(sy+2*ay)/3,(x+2*ax)/3,(y+2*ay)/3,x,y);
  }
  contains(x,y){
    if(this.oval)return ((x-this.oval[0])/this.oval[2])**2+((y-this.oval[1])/this.oval[3])**2<=1;
    let inside=false;
    for(let i=0,j=this.points.length-1;i<this.points.length;j=i++){
      const [xi,yi]=this.points[i],[xj,yj]=this.points[j];
      if((yi>y)!==(yj>y)&&x<(xj-xi)*(y-yi)/(yj-yi)+xi)inside=!inside;
    }
    return inside;
  }
  addPath(p,m){if(p.oval&&m)this.oval=[m.e+m.a*p.oval[0],m.f+m.d*p.oval[1],m.a*p.oval[2],m.d*p.oval[3]]}
}
const canvas=()=>({width:960,height:540,style:{},getContext:()=>context,addEventListener:listener('canvas'),
  getBoundingClientRect:()=>({left:0,top:0,width:canvasWidth,height:540}),setPointerCapture:id=>captures.add(id),
  hasPointerCapture:id=>captures.has(id),releasePointerCapture:id=>captures.delete(id)});
class DOMMatrix{
  constructor(){Object.assign(this,{a:1,b:0,c:0,d:1,e:0,f:0})}
  translateSelf(x,y){this.e+=x*this.a;this.f+=y*this.d;return this}
  scaleSelf(x,y){this.a*=x;this.d*=y;return this}
}
const cv=canvas(),window={innerWidth:960,innerHeight:540,visualViewport:{width:960,height:540}};
const document={body:cv,hidden:false,createElement:canvas,getElementById:()=>cv,addEventListener:listener('document')};
const game=vm.createContext({document,window,Math:math,Path2D,DOMMatrix,ResizeObserver,console,navigator:{},performance:{now:()=>100},
  addEventListener:listener('window'),localStorage:{getItem:()=>null,setItem(key,value){writes++;if(blocked)throw Error('full');savedProgress=value}},
  setTimeout:noop,setInterval:(fn,ms)=>intervals.set(ms,fn),requestAnimationFrame:noop});
const run=s=>vm.runInContext(s,game);
run(source);
function paint(){labels.length=ellipses.length=0;run('hits=[];drawEnd()')}
function start(mode='win'){outcome(mode,0);pose(8)}
function emit(target,type,data){for(const f of events[target+type]||[])f({preventDefault:noop,...data})}
function pointer(type,id,x,y){emit('canvas',type,{pointerId:id,isPrimary:id===1,button:0,pointerType:'touch',clientX:x,clientY:y})}
function hit(label){const b=labels.find(t=>t.s===label);assert(b,'visible button '+label);return b}
const rearTime=8*Math.PI/15;
function outcome(mode='win',score=2){
  run('load(1);layoutTick();score='+score+(mode==='win'?';targets.forEach(t=>t.alive=false);winT=1.6':';men=0;nextMan();loseT=15')+';update(1/60)');
  assert.equal(run('state'),mode);
}
function pose(t){run('resultStart=time-'+t);paint()}
function rear(){outcome();assert.equal(run('resultVariant'),3);pose(rearTime)}
function region(key){return run('RESULT_BODY.regions.'+key)}
function surface(key){const r=region(key);assert(r.visible,key+' is exposed');return {x:r.cx,y:r.cy}}
function hold(key,id){const p=surface(key);pointer('pointerdown',id,p.x,p.y);assert.equal(region(key).owner,id);return p}
function tick(n){for(let i=0;i<n;i++)run('resultBodyTick(1/60)')}
let failures=0;
function check(name,fn){try{fn();console.log('PASS',name)}catch(e){failures++;console.error('FAIL',name,e.message)}}
check('an empty result tap preserves both win and loss',()=>{
  for(const mode of ['win','lose']){start(mode);pointer('pointerdown',1,2,2);assert.equal(run('state'),mode)}
});
check('independent opposite cheek drags, crossing, partial release and exact settling',()=>{
  rear();
  const b=run('RESULT_BODY');pointer('pointerdown',4,b.x+3*b.scale,b.y+29.5*b.scale);assert(!captures.has(4),'stationary skin next to the cleft');
  const l=hold('cheekL',1),r=hold('cheekR',2);
  pointer('pointerdown',3,r.x,r.y);assert.equal(region('cheekR').owner,2);assert(!captures.has(3));
  const saved=run('JSON.stringify([PD,score,men,man])'),rng=randoms,count=writes;
  pointer('pointermove',1,r.x-70,r.y-80);pointer('pointermove',2,l.x+70,l.y+80);tick(25);
  assert(region('cheekL').dx<0&&region('cheekL').dy<0&&region('cheekR').dx>0&&region('cheekR').dy>0);
  assert(Math.abs(region('cheekL').dx)<=10&&Math.abs(region('cheekL').dy)<=8);
  pointer('pointerup',2,4,4);tick(180);assert.equal(region('cheekR').dx,0);assert.equal(region('cheekL').owner,1);
  const next=hit('NEXT >');pointer('pointerup',1,next.x,next.y);assert.equal(run('state'),'win');tick(180);
  assert.equal(region('cheekL').dx,0);assert.equal(region('cheekL').dy,0);
  assert.equal(randoms,rng);assert.equal(writes,count);assert.equal(run('JSON.stringify([PD,score,men,man])'),saved);
});
check('offset at initial grab, fresh button and keyboard while held',()=>{
  for(const key of ['n','r','Escape','button']){
    start();const b=surface('belly');pointer('pointerdown',6,b.x+4,b.y);pointer('pointermove',6,b.x+4,b.y);
    assert.equal(region('belly').tx,0);assert.equal(region('belly').owner,6);
    if(key==='button'){const p=hit('NEXT >');pointer('pointerdown',7,p.x,p.y)}
    else emit('window','keydown',{key,code:key==='Escape'?key:'Key'+key.toUpperCase()});
    assert.notEqual(run('state'),'win');assert.equal(region('belly').owner,null);assert(!captures.has(6));
  }
});
check('view and input lifetime invalidate stale owners and geometry',()=>{
  for(const action of ['buffer','blur','hidden','orientation','css','canvasCss','logical','load','lost','cancel']){
    window.visualViewport={width:960,height:540};window.innerHeight=540;start();hold('underarmL',5);
    if(action==='buffer'){cv.width--;run('layoutTick()');assert(!region('belly').visible,'stale contact before repaint')}
    if(action==='blur'||action==='orientation')emit('window',action==='blur'?'blur':'orientationchange',{});
    if(action==='hidden'){document.hidden=true;emit('document','visibilitychange',{});document.hidden=false}
    if(action==='css'){window.visualViewport.height=510;run('layoutTick()')}
    if(action==='canvasCss'){canvasWidth=935;if(observing)observing.cb();canvasWidth=960}
    if(action==='logical'){window.innerHeight=1000;window.innerWidth=390;run('layoutTick()');window.innerWidth=960}
    if(action==='load')run('load(3)');
    if(action==='lost'||action==='cancel')pointer(action==='lost'?'lostpointercapture':'pointercancel',5,0,0);
    assert.equal(region('underarmL').owner,null,action);assert(!captures.has(5),action);
  }
});
check('storage error remains visible through a turn and failed retry, without another award',()=>{
  outcome();blocked=true;run('onWin()');paint();assert(labels.some(t=>t.s==='PROGRESS NOT SAVED'));
  const snapshot=run('JSON.stringify([PD,score])');pose(rearTime);
  const button=hit('SAVE AGAIN');pointer('pointerdown',11,button.x,button.y);paint();hit('SAVE AGAIN');
  blocked=false;pointer('pointerdown',12,button.x,button.y);paint();assert(!labels.some(t=>t.s==='PROGRESS NOT SAVED'));
  assert.equal(run('JSON.stringify([PD,score])'),snapshot);
  blocked=true;run('onWin()');paint();hit('SAVE AGAIN');blocked=false;run('pdSave()');paint();
  assert(!labels.some(t=>t.s==='PROGRESS NOT SAVED'),'background save success clears warning');
});
check('first failed loss autosave and later failed win autosave can retry without another award',()=>{
  for(const mode of ['lose','win']){
    blocked=false;
    if(mode==='lose')run('load(1);layoutTick();onShot();men=0;nextMan();loseT=15;update(1/60)');
    else{start('win');run('onWin();pdTouch()')}
    assert.equal(run('state'),mode);paint();assert(!labels.some(t=>t.s==='PROGRESS NOT SAVED'));
    const progress=run('JSON.stringify(PD)'),before=writes;
    blocked=true;intervals.get(4000)();paint();
    assert.equal(writes,before+1);assert(run('pdDirty'));hit('PROGRESS NOT SAVED');
    const retry=hit('SAVE AGAIN');pointer('pointerdown',20,retry.x,retry.y);paint();
    assert.equal(writes,before+2);assert(run('pdDirty'));hit('PROGRESS NOT SAVED');hit('SAVE AGAIN');
    blocked=false;pointer('pointerdown',21,retry.x,retry.y);paint();
    assert.equal(writes,before+3);assert.equal(savedProgress,progress);assert.equal(run('JSON.stringify(PD)'),progress);
    assert(!run('pdDirty'));assert(!labels.some(t=>t.s==='PROGRESS NOT SAVED'||t.s==='SAVE AGAIN'));
  }
});
check('root, head, planted shoes and shadow stay fixed during a belly pull',()=>{
  start('lose');
  const anchors=()=>JSON.stringify([run('[RESULT_BODY.x,RESULT_BODY.y,RESULT_BODY.scale]'),
    ellipses.filter(e=>e[1]===65||e[1]===60||e[1]<-38)]);
  const before=anchors(),p=hold('belly',18);pointer('pointermove',18,p.x+90,p.y+50);tick(30);paint();
  assert(region('belly').dx>2);assert.equal(anchors(),before);
  assert(ellipses.some(e=>e[1]===60)&&ellipses.some(e=>e[1]===65));
  assert(ellipses.some(e=>e[1]<-38));
});
check('the settled score selects facing and no manual turn interrupts any outcome',()=>{
  for(const [mode,score,id] of [['win',3,0],['win',0,1],['win',1,2],['win',2,3],['lose',2,null]]){
    outcome(mode,score);if(id!==null)assert.equal(run('resultVariant'),id);
    const rng=randoms;
    for(const t of [.65,1.5,3.77,3.96,5]){
      pose(t);assert(!labels.some(l=>l.s==='TURN'),'manual TURN action is still painted');
      assert.equal(region('cheekL').visible,id===3&&t===1.5);
      assert.equal(labels.some(l=>/cheek/i.test(l.s)),region('cheekL').visible);
      emit('window','keydown',{key:'t',code:'KeyT'});paint();
      assert.equal(region('cheekL').visible,id===3&&t===1.5);
    }
    assert.equal(randoms,rng);
  }
});
check('a stationary press compresses, then rebounds after release at matched refresh rates',()=>{
  for(const key of ['belly','underarmL','cheekL']){
    const peaks=[];
    for(const hz of [30,60,120]){
      if(key==='cheekL')rear();else start();
      const p=hold(key,23),r=region(key);
      for(let i=0;i<hz/2;i++)run('resultBodyTick(1/'+hz+')');
      assert(r.squash>.5,'a stationary '+key+' press visibly compresses');peaks.push(r.squash);
      pointer('pointerup',23,p.x,p.y);
      let min=0;for(let i=0;i<hz;i++){run('resultBodyTick(1/'+hz+')');min=Math.min(min,r.squash)}
      assert(min<-.1,'release passes neutral');tick(150);assert.equal(r.squash,0);
    }
    assert(Math.max(...peaks)-Math.min(...peaks)<.03);
    if(key==='cheekL')rear();else start();
    const quick=hold(key,24);pointer('pointerup',24,quick.x,quick.y);tick(3);
    assert(region(key).squash>.38,'a tap wholly between frames still produces compression');
    tick(150);assert.equal(region(key).squash,0);
  }
});
check('larger diagonal pulls retain compliant travel on both axes and the pose resumes after recovery',()=>{
  rear();const p=hold('cheekL',17),r=region('cheekL'),s=run('RESULT_BODY.scale');
  const move=n=>pointer('pointermove',17,p.x+n*s,p.y+n*s);
  move(6);const t1=r.tx;move(12);const t2=r.tx;move(30);
  assert(r.tx>t2&&t2>t1&&r.ty>4,'increasing drag still has bounded travel');
  move(1e6);tick(60);paint();assert(r.dx<=10&&r.dy<=8);
  const frozen=run('RESULT_BODY.elapsed');pointer('pointerup',17,p.x,p.y);tick(3);paint();
  const old=r.dx;hold('cheekR',19);assert.equal(r.dx,old);hold('cheekL',21);
  const q=surface('cheekL');pointer('pointermove',21,q.x,q.y);assert.equal(r.tx,old);
  run('time+=4');paint();assert.equal(run('RESULT_BODY.elapsed'),frozen);
  pointer('pointerup',21,0,0);tick(150);assert.equal(region('cheekR').owner,19);
  pointer('pointerup',19,0,0);tick(150);paint();assert(Math.abs(run('RESULT_BODY.elapsed')-frozen)<1e-8);
  run('time+=.2');paint();assert(Math.abs(run('RESULT_BODY.elapsed')-frozen-.2)<1e-8);
});
check('results preserve the Wolfman head and the work helmet across turns',()=>{
  const calls=run("globalThis.worn=[];for(const [key,fn] of [['wolfHeadF',wolfHeadF],['wolfHeadB',wolfHeadB],['workHatF',workHatF]])globalThis[key]=(...args)=>{worn.push(key);return fn(...args)};worn");
  for(const [outfit,front,back] of [['wolf','wolfHeadF','wolfHeadB'],['workman','workHatF','workHatF']]){
    outcome();pose(8);run("applyOutfit(outfitById('"+outfit+"'),time)");calls.length=0;paint();assert(calls.includes(front),outfit+' front');calls.length=0;pose(rearTime);assert(calls.includes(back),outfit+' back');
  }
});
check('fourth victory retains the waving towel, then finishes its dance',()=>{
  outcome();run("globalThis.waves=0;globalThis.dance=[];const clothPainter=towelJobs,framePainter=drawManFrame;towelJobs=(...a)=>{waves++;return clothPainter(...a)};drawManFrame=(n,...args)=>{dance.push(n);return framePainter(n,...args)};resultStart=time-.6");
  paint();assert(run('waves')>0,'hand-held towel');
  run('resultStart=time-3.77');paint();run('resultStart=time-3.96');paint();assert.equal(run("dance.join(',')"),'DANCE_A,DANCE_B');
});
check('credits keep looping without publishing interactive regions',()=>{
  start();run("resultBodyReset(true);state='ending';drawResultActor(true,1,2)");
  assert(!run("resultRegions.some(r=>r.visible)"));
  assert.equal(run("resultBodyDown({pointerId:7,button:0},100,100)"),false);
});
check('the two painted closing dance bellies capture and freeze at their authored offsets',()=>{
  for(const elapsed of [3.77,3.96]){
    outcome();pose(elapsed);
    const body=run('RESULT_BODY'),p=hold('belly',73),x=elapsed<3.85?4:-4;
    assert(Math.abs(p.x-(body.x+x*body.scale))<.001);assert(Math.abs(p.y-(body.y-body.scale))<.001);
    pointer('pointermove',73,p.x+40,p.y+15);run('time+=1');tick(60);paint();
    assert(Math.abs(body.elapsed-elapsed)<.001);assert(region('belly').cx>p.x+4*body.scale);
    assert(region('underarmL').visible&&region('underarmR').visible);
    pointer('pointerup',73,p.x,p.y);
  }
});
check('the rainbow wardrobe stays at its painted hue while the result pose is frozen',()=>{
  start();run("outfitCur=OUTFITS.find(o=>o.rainbow);update(1/60)");paint();
  const hue=()=>parseFloat(run('BR').slice(4)),initial=hue();hold('belly',52);for(let i=0;i<12;i++)run('update(1/60)');paint();
  assert(Math.abs(hue()-initial)<1e-8);pointer('pointerup',52,0,0);tick(150);
  run('update(1/60)');paint();assert(Math.abs(hue()-initial)>.5);
  run("outfitCur=outfitById('classic');applyOutfit(outfitCur,time)");
});
check('canvas-only resize also resets a released, recovering spring',()=>{
  start();const p=hold('belly',45);pointer('pointermove',45,p.x+80,p.y+32);tick(45);
  pointer('pointerup',45,p.x,p.y);assert(region('belly').dx>3);
  canvasWidth=920;if(observing)observing.cb();canvasWidth=960;
  assert.equal(region('belly').dx,0);assert.equal(region('belly').dy,0);
  assert.equal(run('RESULT_BODY.frozen'),null);assert.equal(observing,null);
});
if(failures)process.exitCode=1;
