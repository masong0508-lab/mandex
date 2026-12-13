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

// Remove a middle storey and verify an independent drop above intact floors.
for(const hz of [30,60,120]){
  const scene=probe(()=>{},0),rows=scene.tower.rows;
  const capacity=scene.bodies.length;
  for(const b of rows[5])scene.kick(b,{x:b.x,y:b.y,z:b.z,v:{x:0,z:1}},1);
  for(let n=0;n<Math.round(hz*.2);n++)scene.step(1/hz,0,0,false,false);
  const lower=rows[6][3],upper=rows[7][3];
  assert(lower.oy-lower.y>upper.oy-upper.y && upper.y<upper.oy);
  assert(Math.abs(lower.oy-lower.y-10*(.2-.048)**2)<1e-6);
  assert.equal(Math.abs(lower.roll),0);
  for(let n=0;n<hz*4;n++)scene.step(1/hz,0,0,false,false);
  assert.equal(scene.tower.fall,null);
  assert.equal(scene.tower.standing,5);
  assert(!scene.towerDown);
  assert(rows[4].every(b=>b.state==='fixed' && b.y===b.oy));
  assert(rows.slice(6).flat().every(b=>b.state!=='falling' && b.state!=='fixed'));
  assert.equal(scene.bodies.length,capacity);
  const resting=scene.tower.rows.flat().filter(b=>b.state==="rest" && b.support);
  const onTower=resting.filter(b=>b.support.building===scene.tower);
  const onNeighbors=resting.filter(b=>b.support.building!==scene.tower);
  assert(onTower.length>0);
  for(const b of rows[0])scene.kick(b,{x:b.x,y:b.y,z:b.z,v:{x:0,z:1}},1);
  scene.step(1/hz,0,0,false,false);
  assert(onTower.every(b=>b.state==="loose" && !b.support));
  assert(onNeighbors.every(b=>b.state==="rest" && b.support.state==="fixed"));
}
const materials=probe(()=>{},0);
const samples=['concrete','brick','glazed frame','steel','stone'].map(name=>{
  const b=materials.bodies.find(o=>o.material?.name===name);
  materials.kick(b,{x:b.x+b.w/2+3.5,y:b.y,z:b.z,v:{x:1,z:0}},4);
  return b;
});
assert(samples[0].strain<samples[1].strain && samples[1].strain<samples[2].strain);
console.log('Material resistance and independent upper floors passed at 30, 60 and 120 Hz.');
assert(samples[3].strain<samples[4].strain && samples[4].strain<samples[0].strain);

// Travel east through the rail crossing, collapse an outlying building,
// unload it and return. The central mission must remain independent.
const trip=probe(()=>{},4);
const original=trip.bodies.length;
Object.assign(trip.player,{x:24,z:4,yaw:0});
function travel(n,s){
  for(let i=0;i<n;i++)trip.step(1/60,0,s,false,false);
  assert.equal(trip.country.tiles.size,25);
  assert(trip.bodies.length<=original+384);
}
travel(1760,1);
assert(Math.abs(trip.player.x-288)<.01);
assert(trip.country.label.endsWith("Town"));
const remote=trip.bodies.find(b=>b.building?.remote).building;
assert(remote.rows[0][0].beam && remote.rows[0][0].material.name==="steel");
// Remove the actual ground-floor support columns, not imaginary solid bays.
assert(trip.country.active.lots.some(l=>l.type==="office"));
assert(trip.country.active.lots.some(l=>l.type==="supermarket"));
const office=trip.buildings.find(g=>g.remote&&g.plan.kind==="office");
const windowBay=office.rows[1][1],pane=windowBay.members.find(m=>m.role==="glass");
trip.kick(windowBay,{x:pane.x,y:pane.y,z:pane.z,v:{x:0,z:1}},1);
assert(pane.state!=="fixed");
assert.equal(windowBay.state,"fixed");
for(const b of remote.rows[0])for(const m of b.members.filter(m=>m.role==="column"))
  for(let hit=0;hit<3&&m.state==="fixed";hit++)
    trip.kick(b,{x:m.x,y:m.y,z:m.z,v:{x:0,z:1}},1);
travel(240,0);
assert.equal(remote.standing,0);
assert.equal(trip.progress,0);
assert(remote.rows.flat().every(b=>b.x>200));
travel(1760,-1);
assert.equal(trip.bodies.length,original);
travel(1760,1);
assert(trip.bodies.includes(remote.rows[0][0]));
assert.equal(remote.standing,0);
const places=new Set();
for(const i of [1,2,5]){
  trip.player.x=288*i;travel(1,0);
  places.add(trip.country.label.split(' ').pop());
}
assert.deepEqual(places,new Set(["City","Village","Town"]));
console.log("Outer settlements, bounded active physics and return-trip damage passed.");

// Actual step path, including the broad phase and contact dispatch.
for(const hz of [30,60,120]){
  function impact(vx,vz,kind="crate",index=3){
    const scene=yard(()=>{},0),wall=scene.tower.rows[0][index];
    const b=scene.bodies.find(o=>o.kind===kind);
    Object.assign(b,{x:wall.x,y:1.5,z:wall.z-(wall.d+b.d)/2-vz*(vz<0?1.1:.5)/hz,
      state:"loose",vx,vy:0,vz,age:1});
    scene.step(1/hz,0,0,false,false);
    return {wall,b};
  }
  const glance=impact(20,4),square=impact(0,20),steel=impact(0,20,"crate",0);
  assert.equal(glance.b.vx,20);
  assert(glance.b.vz<0 && square.b.vz<0);
  assert(glance.wall.strain<square.wall.strain && steel.wall.strain<square.wall.strain);
  assert.equal(impact(0,-20).wall.strain,0);
  const heavy=impact(0,20,"van");
  assert.equal(heavy.wall.state,"loose");
  assert(Math.abs(heavy.b.vz*5+heavy.wall.vz*4-100)<1e-6);

  const scene=probe(()=>{},0),bay=scene.tower.rows.at(-1)[3];
  const crate=scene.bodies.find(b=>b.kind==="crate");
  Object.assign(crate,{x:bay.x,z:bay.z,y:bay.y+1.5+crate.h/2+.02,vy:-3,state:"loose"});
  for(let i=0;i<hz;i++)scene.step(1/hz,0,0,false,false);
  assert.equal(crate.state,"rest");
  assert.equal(crate.support,bay);
  scene.kick(bay,{x:bay.x,y:bay.y,z:bay.z,v:{x:0,z:1}},1);
  scene.step(1/hz,0,0,false,false);
  assert(crate.state==="loose" && crate.vy<0);
}
console.log("Wall deflection, momentum transfer and roof supports passed at 30, 60 and 120 Hz.");


// A real doorway and a central lift connect intact structural floor plates.
const occupied=yard(()=>{},0);
occupied.population.configure({pedestrians:3,enemies:3,ragdoll:2});
occupied.step(1/60,0,0,false,false);
assert.equal(occupied.population.people.length,36);
assert.equal(occupied.population.people.filter(a=>a.enemy).length,8);
const shop=occupied.buildings.find(g=>g.side&&Math.abs(g.x)<17&&g.standing>1&&g.rows.length>1);
assert(shop);
const mid=(Math.floor(shop.width/2)-(shop.width-1)*.5)*3;
const door=offset=>({x:shop.x-shop.side*shop.front*(shop.depth*.5+offset),z:shop.z+mid});
Object.assign(occupied.player,door(.6),{y:1.86,vy:0});
assert(occupied.propertyPrompt().enter&&occupied.useProperty());
Object.assign(occupied.player,door(-shop.depth*.5));
assert(occupied.useProperty());
const floorY=occupied.player.y;
assert(Math.abs(floorY-4.86)<.01);
for(let i=0;i<120;i++)occupied.step(1/60,0,0,false,false);
assert(Math.abs(occupied.player.y-floorY)<.01);
assert(occupied.useProperty(-1));
Object.assign(occupied.player,door(-.65));
assert(occupied.useProperty(-1)&&!occupied.interior);
const resident=occupied.population.people[0];
assert(occupied.population.hit({x:resident.x,y:resident.y+.9,z:resident.z},.5,6,1,0)>0);
assert.equal(resident.state,"down");
assert.equal(occupied.population.joints(resident).length,13);
for(let i=0;i<120;i++)occupied.step(1/60,0,0,false,false);
assert(occupied.population.people.every(a=>Number.isFinite(a.x+a.y+a.z)&&
    occupied.population.joints(a).every(j=>Number.isFinite(j.x+j.y+j.z))));
occupied.population.configure({pedestrians:0,enemies:0});
occupied.step(1/60,0,0,false,false);
assert.equal(occupied.population.people.length,0);
console.log("Building entry, lift seams, population settings and articulated impacts passed.");

const metro=yard(()=>{},0),pop=metro.population;
pop.configure({pedestrians:3,enemies:3,multiplier:4,ragdoll:2,ragdollCapacity:3});
Object.assign(metro.player,{x:576,z:4,y:1.86,vy:0});
metro.step(1/60,0,0,false,false);
assert.equal(pop.stats().total,4608);
assert.equal(pop.stats().enemies,1024);
assert.equal(pop.stats().active,192);
assert.equal(new Set(pop.people.map(a=>a.id)).size,4608);
const positions=pop.people.map(a=>[a.x,a.z]);
for(let i=0;i<72;i++)metro.step(1/60,0,0,false,false);
assert(pop.people.filter((a,i)=>a.x!==positions[i][0]||a.z!==positions[i][1]).length>1000);
pop.hit({x:576,y:1,z:4},150,12);
assert.equal(pop.stats().ragdolls,192);
for(let i=0;i<60;i++)metro.step(1/60,0,0,false,false);
assert(pop.people.every(a=>Number.isFinite(a.x+a.y+a.z)));
pop.configure({ragdollCapacity:0});
assert(pop.stats().ragdolls<=24);
pop.configure({ragdoll:0});
assert.equal(pop.stats().ragdolls,0);
const savedResident=pop.people[0];
Object.assign(metro.player,{x:288,z:4});
metro.step(1/60,0,0,false,false);
assert.equal(pop.people.length,576);
Object.assign(metro.player,{x:576,z:4});
metro.step(1/60,0,0,false,false);
assert.equal(pop.people[0],savedResident);
pop.configure({pedestrians:0,enemies:0});
metro.step(1/60,0,0,false,false);
assert.equal(pop.people.length,0);
console.log("Metropolitan roster, 192 articulated bodies, live budget changes, and resident identity passed.");


// Ragdoll impulses and damping must not depend on adapter tick rates.
function crowdPose(hz){
  const scene=yard(()=>{},0);
  const pop=scene.population;
  pop.configure({pedestrians:1,enemies:0,ragdoll:2,ragdollCapacity:3});
  scene.step(1/60,0,0,false,false);
  const person=pop.people[0];
  Object.assign(scene.player,{x:person.x,z:person.z+2,y:1.86});
  pop.hit({x:person.x,y:person.y+.9,z:person.z},.1,25,1,0);
  assert(person.rig);
  for(let t=0;t<hz/2;t++)pop.step(1/hz);
  return person.rig.map(p=>[p.x,p.y,p.z]);
}
const pose60=crowdPose(60);
assert.deepEqual(crowdPose(30),pose60);
assert.deepEqual(crowdPose(120),pose60);
console.log("Articulated impact poses match at 30, 60 and 120 Hz.");


// A later impact must move an already downed body; immediate duplicates
// are suppressed and repeated impulses cannot grow without bound.
for(const quality of [0,2]){
  const scene=yard(()=>{},0),pop=scene.population;
  pop.configure({pedestrians:1,enemies:0,ragdoll:quality});
  scene.step(1/60,0,0,false,false);
  const person=pop.people[0];
  Object.assign(scene.player,{x:person.x,z:person.z+2,y:1.86});
  const strike=(dir)=>pop.hit({x:person.x,y:person.y+.9,z:person.z},.1,20,dir,0);
  assert(strike(1)>0);
  assert.equal(strike(-1),0);
  for(let i=0;i<15;i++)pop.step(1/60);
  const before=quality?person.rig[0].x-person.rig[0].px:person.vx;
  assert(strike(-1)>0);
  const after=quality?person.rig[0].x-person.rig[0].px:person.vx;
  assert(after<before);
  assert.equal(strike(-1),0);
  for(let i=0;i<60;i++)pop.step(1/60);
  assert(Number.isFinite(person.x+person.y+person.z));
}
console.log("Repeated impacts, duplicate suppression and bounded impulses passed.");


// Quality presets must trade presentation cost, not population or physics.
const quality=vm.runInNewContext(fs.readFileSync(__dirname+"/../web/midnight.js","utf8")+"\nyardPerformance");
const streetArt=vm.runInNewContext(fs.readFileSync(__dirname+"/../web/market_art.js","utf8")+"\ndrawStreetPeople");
const performanceProfile=quality(0,true);
assert.equal(performanceProfile.tier,1);
for(let i=0;i<8;i++)performanceProfile.sample(30,25);
assert.equal(performanceProfile.tier,0);
assert(performanceProfile.scale>=.55);
for(let i=0;i<40;i++)performanceProfile.sample(60,5);
assert.equal(performanceProfile.tier,2);
performanceProfile.configure(1);
for(let i=0;i<40;i++)performanceProfile.sample(60,5);
assert.equal(performanceProfile.tier,0);
const budgetScene=yard(()=>{},0);
budgetScene.population.configure({pedestrians:3,enemies:3,multiplier:4,detail:2});
Object.assign(budgetScene.player,{x:576,z:4,y:1.86});
budgetScene.step(1/60,0,0,false,false);
const rosterBefore=budgetScene.population.people.map(a=>[a.id,a.x,a.y,a.z]);
const geometry=[0,1,2].map(tier=>{
  budgetScene.renderTier=tier;let n=0;
  streetArt(budgetScene,(...args)=>{assert(args.slice(0,7).every(Number.isFinite));n++;});
  return n;
});
assert(geometry[0]<=600&&geometry[0]<geometry[1]&&geometry[1]<geometry[2]);
assert.equal(budgetScene.population.stats().total,4608);
assert.equal(budgetScene.population.stats().active,192);
assert.deepEqual(budgetScene.population.people.map(a=>[a.id,a.x,a.y,a.z]),rosterBefore);
console.log("Adaptive mobile profiles preserve simulation; crowd geometry "+geometry.join("/")+".");
