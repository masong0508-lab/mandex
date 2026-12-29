'use strict';
// Production manPlow performs both hit tests, HP deductions and velocity changes.
const assert=require('assert'),fs=require('fs'),path=require('path');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function cut(from,to){
  const start=html.indexOf(from),end=html.indexOf(to,start+from.length);
  assert(start>=0&&end>start,from);
  return html.slice(start,end);
}
const hit=new Function('power','moving','speed',`
  const V=8,K=1100,RC=4,RUBBER=7,TNT=5,COLS=3,ROWS=3;
  const man={mode:'fly',x:12,y:12,R:2,pwr:power,inf:0,vx:speed,vy:0,hitCd:1};
  const grid=new Uint8Array(9),hp=new Float32Array(9);
  const idx=(x,y)=>y*3+x,inb=(x,y)=>x>=0&&x<3&&y>=0&&y<3;
  const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
  const a={m:TNT,wx:12,wy:12,h:32},targets=[];
  const chunks=moving?[{x:12,y:12,rad:1,cells:[a],hitCd:1}]:[];
  if(!moving){grid[4]=TNT;hp[4]=32}
  let freeze=0,score=0,paperDirty=false,needSupport=false,sandOn=false;
  const explQ=[],anch=new Uint8Array(9),MAT=Array.from({length:6},()=>({c:'#fff'}));
  const paperHit=()=>{},markDmg=()=>{},onCell=()=>{},wobZero=()=>{},clearLinks=()=>{};
  const chip=()=>{},rnd=()=>1,shade=c=>c;
  ${cut('function kill(x,y,bvx,bvy){','// ---------- OPTION:')}
  ${cut('function movedTntBoom(a){','function armMovingTnt(')}
  const DX=[1,-1,0,0],DY=[0,0,1,-1];
  const bounceRubber=()=>{},damageCell=()=>{},wobKick=()=>{},wobStrike=wobKick,spark=()=>{},stick=()=>{};
  ${cut('function manPlow(){','//  WALK MODE')}
  manPlow();
  return {remaining:moving?a.h:hp[4],vx:man.vx,dead:moving?!!a.dead:!grid[4],booms:explQ.length};
`);
for(const moving of [false,true])for(const power of [null,'breaker']){
  const cost=1100*(power==='breaker'?.65:1);
  let result=hit(power,moving,160);
  assert(!result.dead&&!result.booms);
  assert(Math.abs(result.remaining-(32-160**2/(2*cost)))<1e-4,'partial hit uses per-HP cost');
  result=hit(power,moving,320);
  assert(result.dead&&result.booms===1,'complete TNT hit uses explosion path once');
  assert(Math.abs(result.vx-Math.sqrt(320**2-2*32*cost))<1e-6,'remaining flight energy');
}
const legacy={stars:{17:3,1001:1},best:{1001:870},st:{pw_beans:3,pw_quake:2},opt:{tool:'turbo'}};
let saved=JSON.stringify(legacy);
const storage={getItem(){return saved},setItem(k,s){saved=s}};
const {PD,pdSave}=new Function('localStorage',cut("const SAVE_KEY=",'const OPT=')+'return {PD,pdSave}')(storage);
assert.deepStrictEqual(PD.stars,legacy.stars);
assert.deepStrictEqual(PD.best,legacy.best);
assert.strictEqual(PD.st.pw_beans,3);
assert.strictEqual(PD.st.pw_quake,2);
assert.strictEqual(PD.st.pw_breaker,0,'older browser save starts with a valid Breaker counter');
assert(pdSave());
assert.strictEqual(JSON.parse(saved).opt.tool,'turbo');
console.log('WEB_BREAKER_PASS standing=partial,complete moving=partial,complete');
