/* Run the standalone browser game, including its real update order. Only the
   canvas, clock and event loop are idle in this headless simulation. */
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const html = fs.readFileSync(path.join(__dirname, '../web/index.html'), 'utf8');
const noop = () => {};
const gradient = () => ({addColorStop: noop});
const context2d = new Proxy({createLinearGradient: gradient, createRadialGradient: gradient}, {
  get(target, key){ return target[key] ?? noop; }
});
function canvas(){return {width:960, height:540, style:{}, getContext:()=>context2d, addEventListener:noop};}
const platform = {
  console, assert, performance:{now:()=>0}, setInterval:noop, requestAnimationFrame:noop,
  addEventListener:noop, document:{addEventListener:noop, getElementById:canvas, createElement:canvas}
};
platform.window = platform;
const game = vm.createContext(platform);
vm.runInContext(html.match(/<script>([\s\S]*?)<\/script>/)[1], game, {filename:'index.html'});
vm.runInContext(`
function scene(){load(-1, {men:1, name:'rubble fixture', build(){}}); OPT().collapse=true; chunkId=2; time=0}
function body(x,y,m){return newChunk([{px:x*V,py:y*V,vx:0,vy:0,m,h:MAT[m].hp}])}
function contact(fuse,vx){
  scene();
  const a=body(20.44,20.5,TNT), b=body(20.94,20.5,STEEL);
  const cap=a.cells[0]; b.rest=true; b.restT=0;
  cap.fuse=fuse; a.tntFused=!!fuse; a.vx=vx*V;
  update(1/60);
  const blast=parts.find(p=>p.k===5 && p.s===90);
  const start=parts.find(p=>p.k===5 && p.s===25);
  return {x:a.x,y:a.y,wx:cap.wx,wy:cap.wy,fuse:cap.fuse,blast,start,rest:b.rest};
}
function sleeper(){
  scene();
  const ch=body(50,20,WOOD), lead=ch.cells[0];
  ch.rest=true; ch.restT=0; ch.ang=Math.PI/2; ch.cs=0; ch.sn=1;
  const a={...lead,lx:2*V,ly:V,wx:48.75*V,wy:22.5*V};
  const b={...lead,lx:-V,ly:-2*V,wx:51.75*V,wy:19.5*V};
  lead.dead=true; ch.cells.push(a,b);
  body(10,10,STEEL).cells.length=0;
  const gone=body(80,10,STEEL); gone.cells[0].dead=true;
  for(let tick=0;tick<2;tick++){
    update(1/60);
    assert.ok(ch.rest && ch.cells.length===2 && !chunks.includes(gone));
    assert.deepEqual([a.wx/V,a.wy/V,b.wx/V,b.wy/V],[49,22,52,19]);
  }
}
`, game);
const step = (fuse,vx) => vm.runInContext(`contact(${fuse},${vx})`,game);
const failures = [];
function check(name,run){
  try {run();} catch(e){failures.push(name+': '+e.message);}
}
check('soft contact',()=>{
  const a=step(2,0);
  console.log('browser final contact offset', (a.wx-a.x)/8, 'cells');
  assert.ok(a.rest && a.fuse===1);
  assert.ok(Math.abs(a.wx-a.x)<1e-9 && Math.abs(a.wy-a.y)<1e-9);
});
check('expiry',()=>{
  const a=step(1,0);
  console.log('browser expiry final and blast x',a.x/8,a.blast?.x/8);
  assert.equal(Math.floor(a.x/8),19);
  assert.ok(a.blast && a.blast.x===19.5*8 && a.blast.y===20.5*8);
});
check('ignition',()=>{
  const a=step(0,34);
  assert.equal(a.fuse,23);
  assert.ok(a.start && Math.abs(a.start.x-a.x)<1e-9 && Math.abs(a.start.y-a.y)<1e-9);
});
check('sleeping rotated cells',()=>vm.runInContext('sleeper()',game));
assert.equal(failures.length,0,failures.join('\n'));
console.log('BROWSER_RECOVERY_PHYSICS_PASS');
