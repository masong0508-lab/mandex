'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const html = fs.readFileSync(path.join(__dirname, '../web/index.html'), 'utf8');
function section(start, end) {
  const a = html.indexOf(start), b = html.indexOf(end, a + start.length);
  assert(a >= 0 && b > a, start);
  return html.slice(a, b);
}
const failures = [];
function check(name, run) {
  try { run(); console.log('PASS', name); }
  catch (e) { failures.push(name + ' — ' + e.message); }
}
check('two-bone length under coincident and collinear joints', () => {
  const ik = new Function(section('function legIK(', '// the baked hand anchor') + ';return legIK')();
  for (const a of [0, .001, 5, 25, 65]) for (const pole of [[0,0,0],[0,1,0],[1,0,0]]) {
    for (const [l,m] of [[15.3,16],[3,24],[30,4]]) {
      const h = [3,-2,7], r = ik(h,[3+a,-2,7],pole,l,m);
      const dist = (a,b) => Math.hypot(...a.map((v,i)=>v-b[i]));
      assert(Math.abs(dist(h,r.K)-l)<1e-6 && Math.abs(dist(r.K,r.A)-m)<1e-6);
    }
  }
});
check('three closed victories and a settling defeat at 120 Hz', () => {
  const [sample,clips] = new Function('const clamp=(x,a,b)=>Math.max(a,Math.min(b,x));'+
    section('const RESULT_READY=', 'function drawResultActor(')+';return [resultMotionSample,RESULT_CLIPS]')();
  const values = q => [q.th, q.hr, q.hip, q.walkBob, ...q.arms.L, ...q.arms.R];
  const peaks = new Set();
  for (const [i,clip] of clips.entries()) {
    const win = i<3, duration = clip.at(-1)[0];
    let before = values(sample(win,0,i));
    for (let j=1;j<=Math.ceil(duration*120);j++) {
      const cur=values(sample(win,j/120,i));
      assert(cur.every((v,k)=>Math.abs(v-before[k])<6));
      before=cur;
    }
    if(win) peaks.add(values(sample(true,.75,i)).join(','));
    assert.deepEqual(values(sample(win,duration,i)), values(sample(win,win?0:10,i)));
  }
  assert.equal(peaks.size,3);
});
check('impact budget with decorative, mixed and all-important pools', () => {
  const add = new Function('parts','cap', 'const fxLimit=()=>cap;'+section('function P(o)', 'function sweat(')+';return P');
  for(const cap of [220,360,1400]){
    for(const kind of [0,1,2,3,6]){
      const parts=Array.from({length:cap},()=>({k:kind})), p=add(parts,cap);
      p({k:7});assert(!parts.some(v=>v.k===7));
      p({k:5});assert.equal(parts.length,cap);assert.equal(parts.filter(v=>v.k===5).length,1);
      parts.fill({k:5});const kept=parts[0];p({k:5});assert(parts.every(v=>v===kept));
      parts[cap-1]={k:kind};p({k:5});assert.equal(parts[cap-1].k,5);
    }
  }
});
check('soda emitter preserves the legacy random draws at every profile cap', () => {
  const run=new Function('cap','count',`
    let draws=0,time=0,STX=88,CHUG_Y=450,SX=120,SY=320,sodaHold=false;
    const rnd=()=>{draws++;return .5},fxLimit=()=>cap,parts=Array.from({length:count},()=>({k:1}));
    const clamp=(x,a,b)=>Math.max(a,Math.min(b,x)),stom=m=>m.inf+m.bel,OPT=()=>({}),stomCap=()=>2.2;
    const BEL_MAX=.3,BEL_SET=.27,SODA_BURST=1.15,SFX={gulp(){}};
    const man={inf:0,bel:0,chug:{t:.60,ph:2,b0:0,extra:0,gt:0}};
    ${section('const CT_A=', 'function startChug(')}
    ${section('function updChug(', '// ---- POWER-UP TOOL SPRITES')}
    ${section('function P(o)', 'function sweat(')}
    updChug(1/60);return [draws,parts.length];
  `);
  // The original direct emitter drew two random values below 1,200 live
  // effects. Enforcing a lower allocation budget must preserve that sequence.
  for(const cap of [220,360,1400])for(const count of [0,cap-1,cap])
    assert.deepEqual(run(cap,count),[count<1200?2:0,count+(count<Math.min(cap,1200)?1:0)]);
});
check('seeded downstream FX admission matches the original pool across lifetimes', () => {
  const common=`
    const V=8,G=900,GY=480,fxLimit=()=>cap,solidAt=()=>false;
    let seed=413,draws=0,boogers=0;
    const rnd=()=>{draws++;return (seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296};
    const SFX={booger(){boogers++;rnd()}},parts=Array.from({length:initial},(_,i)=>({
      k:1,l:i===0?firstLife:2,x:0,y:0,vx:0,vy:0
    }));
    const trace=[],sample=()=>trace.push([draws,seed,boogers]);
    const m={x:40,y:40,vx:75,vy:0,gooT:.1};
  `;
  const flight=section('m.gooT+=dt;if(m.gooT>.04)', '      m.stT+=');
  const live=section('function chip(', 'function ring(')+
    html.match(/function ring\(x,y,r,col\)\{[^\n]+/)[0]+
    section('function P(', 'function sweat(')+section('function updParts(', 'function updTexts(')+
    'function trail(dt){'+flight+'}';
  // Frozen 506f11f admission rules. The reference keeps each original
  // lifetime and the flight trail can exceed a Low/Balanced profile cap.
  const old=`
    function P(p){if(parts.length<cap)parts.push(p)}
    function trail(){if(parts.length<1200)parts.push({k:3,l:.7,x:40,y:40,vx:(rnd()-.5)*40,vy:(rnd()-.5)*40,s:2+rnd()*2})}
    function chip(){if(parts.length>cap)return;P({k:0,l:1+rnd()*1.2,s:2+rnd()*2})}
    function dust(){if(parts.length<cap){rnd();rnd();rnd();rnd();P({k:1,l:.7+rnd()*.8,s:rnd()})}}
    function ring(){P({k:5,l:.45})}
    function updParts(dt){for(let i=parts.length-1;i>=0;i--){const p=parts[i];p.l-=dt;
      if(p.l<=0){parts.splice(i,1);continue}if(p.k===8&&!p.sp){p.sp=1;SFX.booger()}}}
  `;
  const script=`
    trail(.05);chip(0,0,'#fff',0,0);sample();ring(0,0,20);sample();
    for(const dt of [.1,.15,.27,.21,.48,.82]){
      updParts(dt);sample();dust(0,0,1,2);chip(0,0,'#fff',0,0);sample();
      P({k:8,l:.35,sp:0,x:10,y:490,vx:0,vy:0});ring(0,0,20);sample();
    }
    return {trace,draws,next:rnd(),particles:parts.length};
  `;
  const run=(code,cap,initial,l,sequence=script)=>
    new Function('cap','initial','firstLife',common+code+sequence)(cap,initial,l);
  for(const cap of [220,360,1400])for(const count of [cap-1,cap])for(const life of [.05,1.2]){
    const a=run(old,cap,count,life),b=run(live,cap,count,life);
    assert.deepEqual(b.trace,a.trace,'random draws/state/booger calls at cap '+cap+' count '+count+' lifetime '+life);
    assert.equal(b.next,a.next);assert(b.particles<=cap);
    if(count===cap){
      assert.equal(b.trace[0][0],cap<1200?3:2);
      if(cap<1200){
        const next=(Math.imul(b.trace[0][1],1664525)+1013904223)>>>0;
        assert.equal(next/4294967296,.9556260185781866);
      }
    }
  }
  // When the displaced effect dies first, a gag must be admitted even
  // while the longer replacement ring still occupies its visual slot.
  const afterRing=`
    ring(0,0,20);updParts(.11);P({k:8,l:.35,x:10,y:490,vx:0,vy:0});
    updParts(.01);sample();updParts(.40);dust(0,0,1,2);sample();
    updParts(.75);dust(0,0,1,2);sample();
    return {trace,boogers,next:rnd()};
  `;
  for(const cap of [220,360,1400])for(const life of [.05,1.2]){
    const a=run(old,cap,cap,life,afterRing),b=run(live,cap,cap,life,afterRing);
    assert.deepEqual(b,a,'post-ring admission and sound at cap '+cap+' lifetime '+life);
    assert.equal(b.boogers,life<.11?1:0);
  }
});
if(failures.length) throw Error(failures.join('\n'));
