// Carry the visible fixture component, including after it leaves its room.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const web=process.argv[2]||path.join(__dirname,'../web');
const yard=vm.runInNewContext(fs.readFileSync(path.join(web,'salvage.js'),'utf8')+'\nsalvageYard');
function scene(){const w=yard(()=>{},0);w.population.configure({pedestrians:0,enemies:0});return w;}
function halfY(m){return .5*(Math.abs(Math.sin(m.roll)*Math.cos(m.pitch))*m.w+
  Math.abs(Math.cos(m.roll)*Math.cos(m.pitch))*m.h+Math.abs(Math.sin(m.pitch))*m.d);}
function aim(w,m){
  w.interior=m.bay.building;
  Object.assign(w.player,{x:m.x,y:m.y+halfY(m)+.35,z:m.z,yaw:0,pitch:-Math.PI/2,vy:0});
  assert(w.trace().member===m,'The actual component must be under the sight');
}
function acquire(w,m,hz){
  aim(w,m);w.tools=true;w.grab();
  assert(w.winching===m,'The winch must select the component, not its original room');
  for(let i=0;i<Math.ceil(hz*.42);i++)w.step(1/hz,0,0,false,false);
  assert(w.held===m);
  assert.equal(m.state,'held');
  assert(!w.activeMembers.includes(m),'A held component must leave the moving contact solver');
  assert(!m.fixtureCells,'A held component must leave the world collider index');
  assert(w.trace().member!==m,'The carried component must not obscure subsequent aiming');
}
for(const hz of [30,60,120]){
  const w=scene(),m=w.tower.rows[0].flatMap(b=>b.fixtureParts).find(m=>m.role==='monitorScreen');
  const bay=m.bay,count=bay.members.length;
  aim(w,m);w.pulse();
  assert.equal(m.state,'loose');
  // Isolate the street query from the old room's broad-phase bounds.
  Object.assign(m,{x:0,y:1.2,z:-25,roll:.4,pitch:.3,vx:0,vy:0,vz:0});
  w.step(1/hz,0,0,false,false);
  const damage=m.damage;
  acquire(w,m,hz);
  assert.equal(bay.state,'fixed','Picking up detached furniture must leave its original room intact');
  assert.equal(m.damage,damage,'Carrying is not a new damage event');
  w.release();
  assert.equal(m.state,'loose');
  assert(w.activeMembers.includes(m));
  assert(Math.hypot(m.vx,m.vy,m.vz)>20,'A released component receives the throw impulse');
  assert.equal(w.held,null);
  assert.equal(bay.state,'fixed');
  assert.equal(bay.members.length,count,'Carrying and throwing cannot allocate another component');
  console.log(`Detached furniture winch, throw and intact original room at ${hz} Hz passed.`);
}
{
  const w=scene(),m=w.tower.rows[0].flatMap(b=>b.fixtureParts).find(m=>m.role==='monitorCase');
  const children=m.supportedParts.filter(p=>p.state==='fixed'),bay=m.bay;
  assert(children.length,'The fixture must carry a dependent physical component');
  acquire(w,m,60);
  assert(children.every(p=>p.state!=='fixed'),'Lifting a fitted support releases its dependents');
  assert.equal(bay.state,'fixed');
  w.release(true);
  assert.equal(m.state,'loose');
  assert.equal(m.vx,0);assert.equal(m.vy,0);assert.equal(m.vz,0);
}
console.log('Winching a fitted support releases only its components and cancellation drops it safely.');
{
  const w=scene();Object.assign(w.player,{x:288,z:4});w.step(1/60,0,0,false,false);
  const g=w.buildings.find(g=>g.remote&&g.plan.kind==='office');
  const m=g.rows[0].flatMap(b=>b.fixtureParts).find(m=>m.role==='monitorScreen');
  acquire(w,m,60);
  Object.assign(w.player,{x:576,y:1.86,z:4});w.step(1/60,0,0,false,false);
  assert.equal(w.held,null,'Unloading a settlement drops its held furniture');
  assert(!w.buildings.includes(g));
  assert(!w.activeMembers.includes(m));
  Object.assign(w.player,{x:288,y:1.86,z:4});w.step(1/60,0,0,false,false);
  assert(w.buildings.includes(g));
  assert(m.state==='loose'||m.state==='rest','Returning cannot restore an orphaned held state');
  assert.equal(m.bay.state,'fixed');
}
console.log('Settlement streaming safely releases and preserves carried furniture.');
