/* Production browser TNT updater against the frozen e306c33 countdown.
 * Count actual iterator visits while preserving cells, effects and FIFO.
 * This is a Node transport test, not a browser GPU or frame-rate claim. */
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const html=fs.readFileSync(process.env.MANDEX_WEB_SOURCE||path.join(__dirname,'../web/index.html'),'utf8');
function section(start,end){const a=html.indexOf(start),b=html.indexOf(end,a+start.length);assert(a>=0&&b>a,start);return html.slice(a,b)}
const production=section('const TNT_FUSE_TICKS=24;','function processExpl(){');
const recompute=section('function recompute(ch){','function newChunk(cells){');
const reference=String.raw`function updateMovingTnt(){
  let live=0;
  for(const ch of chunks){
    if(!ch.hasTnt)continue;
    if(ch.tntHit&&ch.tntImpact>=28*V){
      // A separate TNT voxel can ignite even if another in this rubble chunk
      // already has a fuse. Do not call an already armed charge "safe".
      const a=ch.tntHit;
      if(!a.dead&&a.m===TNT&&!a.fuse){
        const light=ch.tntImpact>=55*V||((level*13+ch.id*7+Math.floor(time*8))&3)===0;
        if(light)armMovingTnt(ch,a,TNT_FUSE_TICKS);
        else if(!ch.tntWarned){popText(a.wx,a.wy-22,'TNT SURVIVED!','#9debc1',18);ch.tntWarned=true}
      }
    }
    let fused=false,anyTnt=false;
    for(const a of ch.cells){
      if(a.dead||a.m!==TNT)continue;
      if(a.fuse){
        if(--a.fuse===0)movedTntBoom(a);
        else{fused=true;live++;}
      }
      if(!a.dead)anyTnt=true;
    }
    // Retire rubble bodies from TNT scans when their last charge dies.
    ch.hasTnt=anyTnt;ch.tntFused=fused;ch.tntDirty=false;ch.tntImpact=0;ch.tntHit=null;
  }
  tntLiveFuses=live;
}`;
const prefix=production.slice(0,production.indexOf('function updateMovingTnt(){'));
const harness=String.raw`
const V=8,COLS=120,ROWS=60,TNT=5;
const MAT=Array.from({length:9},(_,i)=>({d:.4+i*.2}));
let chunks=[],explQ=[],events=[],tntLiveFuses=0,level=1,time=0,visits=0;
const chip=(...a)=>events.push(['chip',...a]),ring=(...a)=>events.push(['ring',...a]),popText=(...a)=>events.push(['text',...a]);
function setup(count,slots){
 chunks=[];explQ=[];events=[];tntLiveFuses=0;time=0;visits=0;
 for(let c=0;c<slots;c++){
  const raw=[],ch={id:c,x:320,y:240,rad:320,tntImpact:0,tntHit:null,tntWarned:false,active:true};
  for(let k=0;k<count;k++)raw.push({m:1,h:20,dead:false,fuse:0,lx:(k%32-16)*V,ly:((k/32|0)-8)*V,wx:320+(k%32-16)*V,wy:240+((k/32|0)-8)*V,ch});
  raw[count/3|0].m=raw[count-1].m=TNT;
  ch.cells=new Proxy(raw,{get(target,key,receiver){
   if(key===Symbol.iterator)return function*(){for(let i=0;i<target.length;i++){visits++;yield target[i]}};
   return Reflect.get(target,key,receiver);
  }});
  recompute(ch);chunks.push(ch);
 }
 visits=0;
}
function action(tick){
 for(let c=0;c<chunks.length;c++){
  const ch=chunks[c],count=ch.cells.length,a=ch.cells[count/3|0],last=ch.cells[count-1];
  if(tick===2){ch.tntHit=a;ch.tntImpact=29*V}
  if(tick===5&&c%2===0)movedTntBoom(a);
  if(tick===9){ch.tntHit=last;ch.tntImpact=56*V}
  if(tick===13)armMovingTnt(ch,last,8);
  if(tick===32){movedTntBoom(a);movedTntBoom(last)}
  if(tick===40){Object.assign(ch.cells[0],{m:TNT,dead:false,fuse:0});recompute(ch)}
  if(tick===45){ch.tntHit=null;ch.tntImpact=80*V}
  if(tick===50)armMovingTnt(ch,ch.cells[0],1);
  if(tick===75){ch.cells[0].dead=false;recompute(ch)}
  if(tick===80)blastMovingTnt(ch.cells[0].wx,ch.cells[0].wy);
 }
}
function step(tick=-1){
 if(tick>=0)action(tick);
 visits=0;updateMovingTnt();
 const work=visits;
 const state=JSON.stringify([tntLiveFuses,explQ,events,chunks.map(ch=>[ch.id,ch.hasTnt,ch.tntFused,ch.tntDirty,ch.tntWarned,ch.tntImpact,ch.tntHit&&ch.cells.indexOf(ch.tntHit),ch.m,ch.I,ch.cells.map(a=>[a.m,a.h,a.dead,a.fuse,a.lx,a.ly,a.wx,a.wy])])]);
 explQ=[];events=[];time+=1/60;
 return {work,state};
}
return {setup,step};
`;
const fast=new Function(prefix+production.slice(production.indexOf('function updateMovingTnt(){'))+recompute+harness)();
const old=new Function(prefix+reference+recompute+harness)();
let comparisons=0,before=0,after=0;
fast.setup(512,16);old.setup(512,16);
for(let k=0;k<120;k++){
 const a=old.step(),b=fast.step();assert.equal(b.state,a.state,'idle frame '+k);before+=a.work;after+=b.work;comparisons++;
}
assert.equal(before,512*16*120);assert.equal(after,0,'idle charges still scan rubble');
const idleBefore=before,idleAfter=after;
for(const count of [1,9,512]){
 fast.setup(count,16);old.setup(count,16);
 for(let tick=0;tick<120;tick++){
  const a=old.step(tick),b=fast.step(tick);assert.equal(b.state,a.state,'charge transitions '+[count,tick]);before+=a.work;after+=b.work;comparisons++;
 }
}
console.log('BROWSER_TNT_IDLE_SCAN_PASS comparisons='+comparisons+' idle_cell_visits='+idleBefore+'->'+idleAfter+' total_cell_visits='+before+'->'+after);
