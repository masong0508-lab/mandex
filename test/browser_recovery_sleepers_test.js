// Exercise both production wake paths against the original circular distance
// predicate, including exactly tangent, diagonally distant and inside points.
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert/strict');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function section(a,b){const i=html.indexOf(a);return html.slice(i,html.indexOf(b,i))}
const code=section('function wake(ch)','function markDmg(')+
  section('function cleanChunks(dt)','//  THE MAN: plowing physics');
function paintWake(method){
  let calls=0;const math=Object.create(Math);
  math.hypot=(x,y)=>{calls++;return Math.hypot(x,y)};
  const near=[[8.9999,0],[9,0],[-9,0],[0,9],[0,-9],[6,6],[7,7],[0,0]];
  const points=[...near,...Array.from({length:96},(_,i)=>[44+i,19])];
  const make=(x,y,rest)=>({x:200+x,y:200+y,id:1,age:1,vx:rest?0:50,vy:0,w:0,rad:3,rest,restT:0,sleep:0,cells:[{}]});
  const chunks=points.map(([x,y])=>make(x,y,true));
  if(method==='clean')chunks.push(make(0,0,false));
  const run=new Function('chunks','Math','const V=1.5,WW=960,WH=540,live=()=>true;'+code+
    (method==='clean'?';cleanChunks(0);':';wakeAt(200,200,6);'));
  run(chunks,math);
  assert.deepEqual(chunks.slice(0,points.length).map(c=>!c.rest),points.map(([x,y])=>Math.hypot(x,y)<9));
  // cleanChunks computes one speed per body in addition to the near pairs.
  assert(calls<=4+(method==='clean'?chunks.length:0),'far/tangent candidates unnecessarily call hypot');
}
for(const kind of ['source','clean'])paintWake(kind);
console.log('SLEEPER_AXIS_PASS both wake paths, 208 distance/tangent cases');

/* Run the shipping cleanup function twice. The reference always scans
   the wake pool, while the production fast path skips known-empty scans.
   Real wake() is included above; isolate terrain writes and mass updates
   so the full surviving chunk arrays and event order can be compared. */
function cleanupVariant(reference){
  let body=code;
  const guard='if(sp>40&&live()&&sleepersPossible)';
  assert(body.includes(guard),'missing sleeper fast path');
  if(reference)body=body.replace(guard,'if(sp>40&&live())')
    .replace('(ch.vx===0&&ch.vy===0?0:Math.hypot(ch.vx,ch.vy))','Math.hypot(ch.vx,ch.vy)');
  body=body.replace('for(const o of chunks)if(o.rest){','for(const o of chunks)if((visits++,o.rest)){');
  return new Function('initial',`
    const chunks=JSON.parse(JSON.stringify(initial.chunks));
    const V=8,WW=960,WH=480;let score=0,visits=0;const events=[];
    const live=()=>initial.collapse;
    function recompute(ch){events.push(['recompute',ch.id]);ch.m=ch.cells.length}
    function settleRaw(ch,keep){events.push(['settle',ch.id,keep])}
    `+body+`
    cleanChunks(initial.dt);
    return {chunks,score,events,visits};
  `);
}
const original=cleanupVariant(true),optimized=cleanupVariant(false);
let seed=0x62eaae11;
function random(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed>>>8}
let beforeVisits=0,afterVisits=0;
for(let t=0;t<1024;t++){
  const chunks=[],n=t%31===0?160:random()%66;
  for(let i=0;i<n;i++){
    const rest=t%4!==0&&random()%5===0,still=rest||random()%5===0;
    chunks.push({id:i+1,x:random()%1200-120,y:random()%700-50,rad:8+random()%90,
      vx:still?0:random()%201-100,vy:still?0:random()%201-100,w:still?0:(random()%41-20)/10,
      rest,restT:random()%40/10,sleep:random()%9/10,age:random()%40/10,
      hitCd:random()%6/10,tntFused:random()%37===0,
      cells:Array.from({length:1+random()%12},()=>({dead:random()%17===0}))});
  }
  const initial={chunks,collapse:t%5!==0,dt:[1/60,1/30,.008,.04][t%4]};
  const a=original(initial),b=optimized(initial);
  beforeVisits+=a.visits;afterVisits+=b.visits;
  delete a.visits;delete b.visits;
  assert.deepEqual(b,a,'cleanup state parity '+t);
}
/* Negative hint must be invalidated by a body that settles LATER in
   reverse cleanup order. The next fast body must wake it. */
const fresh=(id,vx,sleep)=>({id,x:120,y:90,rad:8,vx,vy:0,w:0,age:2,
  rest:false,restT:0,sleep,hitCd:0,cells:[{}]});
const transition={chunks:[fresh(1,80,0),fresh(2,0,.51),fresh(3,90,0)],collapse:true,dt:1/60};
const a=original(transition),b=optimized(transition);
assert.deepEqual(b.chunks,a.chunks);
assert.equal(b.chunks[1].rest,false,'new sleeper was not awakened');
assert(afterVisits<beforeVisits,'wake scan reduction not exercised');
console.log('SLEEPER_CLEANUP_PASS 1024 states, negative-hint invalidation, pool visits '+beforeVisits+' -> '+afterVisits);
