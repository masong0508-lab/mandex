// Run the unmodified simulation outside the DOM. The Playwright suite
// covers the packaged renderer and actual input path separately.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const source=fs.readFileSync(__dirname+'/../web/salvage.js','utf8');
const yard=vm.runInNewContext(source+'\nsalvageYard');
const w=yard(()=>{},4);
function ticks(n){while(n--)w.step(1/60,0,0,false,false);}
w.grab();ticks(45);w.release();ticks(70);
assert(w.cutaway>0 && w.tower.fall);
assert(w.dust.some(p=>p.life>0) && w.chips.some(p=>p.life>0));
w.step(1/60,1,0,false,false);
assert.equal(w.cutaway,0);
ticks(420);
assert(w.lamps.some(angle=>angle>1.4));
assert(w.bodies.filter(b=>b.building && b.state==='rest' && Math.abs(b.pitch)>.01).length>5);
assert.equal(w.progress,1);
assert(w.dust.length<=144 && w.chips.length<=384);
const next=yard(()=>{},4);
assert.equal(next.cutaway,0);
assert(!next.lamps.some(Boolean));
console.log('Glass Arcade passed impact view, settling, lamp damage and fresh street.');

const rush=yard(()=>{},5);
const taxi=rush.bodies.find(b=>b.kind==='van' && b.vz>1);
assert(taxi);
const start=taxi.z;
for(let i=0;i<120;i++)rush.step(1/60,0,0,false,false);
assert(taxi.z>start+4);

const lane=yard(()=>{},0);
function walk(n,f,s){while(n--)lane.step(1/60,f,s,false,false);}
walk(53,1,0);walk(33,0,1);walk(180,0,0);
assert(Math.abs(lane.player.x-5)<.1);
walk(30,0,-1);
assert(lane.player.x<1);
walk(90,0,0);
assert(lane.bodies.at(-1).z>-6.2);
lane.player.yaw=4*Math.PI-.196;
walk(1,0,0);
assert(Math.abs(lane.player.yaw+.196)<1e-6);
console.log('Traffic yields to Mandex and a full turn preserves the camera heading.');

// Drive the production contact functions at exact distances without camera rounding.
const probe=vm.runInNewContext(source.replace('world,{step,trace','world,{kick,movingContacts,step,trace')+'\nsalvageYard');
const city=probe(()=>{},0);
const room=city.tower.rows[0][3];
const graze={x:room.x,y:room.y,z:room.z-room.d/2-3.5,v:{x:0,z:1}};
for(let n=1;n<=3;n++){
  city.kick(room,graze,4);
  assert.equal(room.state,'fixed');
  assert.equal(room.hits,Math.floor(4096*n*.125/.46));
}
city.kick(room,graze,4);
assert.equal(room.state,'loose');
for(const z of [-38,49]){
  const [a,b]=city.bodies.filter(o=>o.kind==='crate');
  for(const o of [a,b])Object.assign(o,{x:0,y:1,z,vx:4,state:'loose',age:1});
  b.x=.9;b.vx=-4;
  city.movingContacts();
  assert(a.vx<0 && b.vx>0);
}
for(let job=0;job<6;job++){
  const street=yard(()=>{},job),p=street.player;
  p.yaw=0;
  function move(f,s,n){while(n--)street.step(1/60,f,s,false,false)}
  move(-1,0,160);assert.equal(p.z,-36);
  move(0,1,200);assert.equal(p.x,28);
  move(1,0,580);assert.equal(p.z,47);
  move(0,-1,400);assert.equal(p.x,-28);
  move(-1,0,560);assert.equal(p.z,-36);
  p.x=0;p.z=12;
  move(0,1,100);assert(p.x>11 && p.x<11.5);
}
console.log('Cumulative damage, outer debris, side walls and perimeter routes passed.');
