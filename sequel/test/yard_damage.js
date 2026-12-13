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
