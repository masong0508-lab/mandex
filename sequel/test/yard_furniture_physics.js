// Public punch/trace/step regressions for the finite fixture inventory.
const assert=require('node:assert/strict');
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const web=process.argv[2]||path.join(__dirname,'../web');
const source=fs.readFileSync(path.join(web,'salvage.js'),'utf8');
const yard=vm.runInNewContext(source+'\nsalvageYard');
function scene(){const w=yard(()=>{},0);w.population.configure({pedestrians:0,enemies:0});return w;}
function halfY(m){return .5*(Math.abs(Math.sin(m.roll)*Math.cos(m.pitch))*m.w+
  Math.abs(Math.cos(m.roll)*Math.cos(m.pitch))*m.h+Math.abs(Math.sin(m.pitch))*m.d);}
function aim(w,m){
  w.interior=m.bay.building;
  Object.assign(w.player,{x:m.x,y:m.y+halfY(m)+.35,z:m.z,yaw:0,pitch:-Math.PI/2,vy:0});
  assert(w.trace().member===m,'The physical furniture piece must be targetable');
}
function firstFixture(w){
  for(const g of w.buildings)for(const b of g.rows[0]){
    const f=b.fixtures?.find(f=>f.mount==='floor');
    if(f){const m=f.parts.reduce((a,b)=>a.y+a.h/2>b.y+b.h/2?a:b);return m;}
  }
  // Allows the same test to demonstrate the old damage/targeting failure.
  const b=w.buildings[4].rows[0][1],m=b.members.find(m=>m.role==='shelf');
  const f={id:'legacy-shelf',kind:'shelf',label:'Shelf',parts:[m],mount:'floor'};
  b.fixtures=[f];m.fixture=f;return m;
}
{
  const w=scene(),m=firstFixture(w),b=m.bay,count=b.members.length;
  aim(w,m);w.pulse();
  assert(m.state==='loose'||m.state==='rest','First punch loosens a component');
  assert(m.damage>0&&m.damage<1,'The first punch consumes a finite part of its durability');
  aim(w,m);
  for(let i=0;i<18;i++)w.step(1/60,0,0,false,false);
  if(m.state!=='spent'){aim(w,m);w.pulse();}
  assert.equal(m.state,'spent','A small furniture component must finish breaking within two direct punches');
  assert(!w.activeMembers.includes(m),'Spent components cannot occupy the active physics budget');
  assert.equal(b.state,'fixed','Breaking furniture cannot destroy the sound room containing it');
  assert.equal(b.members.length,count,'Breaking cannot mint additional rigid members');
  assert.notEqual(w.trace().member,m,'Spent components cannot be selected again');
  for(let i=0;i<120;i++)w.step(1/60,0,0,false,false);
  assert.equal(m.state,'spent','A spent component cannot settle back into a live state');
}
console.log('Finite furniture damage, repeated targeting, unchanged rooms and terminal state passed.');
{
  const w=scene(),g=w.tower,b=g.rows[1].find(b=>b.fixtures?.some(f=>f.mount==='floor'));
  const f=b.fixtures.find(f=>f.mount==='floor'),m=f.parts.reduce((a,b)=>a.y+a.h/2>b.y+b.h/2?a:b);
  aim(w,m);w.pulse();
  for(let i=0;i<600;i++)w.step(1/60,0,0,false,false);
  assert.equal(m.state,'rest','Motionless pieces on upper floors must sleep');
  assert(!w.activeMembers.includes(m));
  assert(m.support&&m.support.state==='fixed','Sleeping pieces retain their actual surviving support');
  assert(Math.abs(m.y-halfY(m)-3)<.01,'An upper-floor item cannot teleport to street level');
}
console.log('Furniture settles and leaves the active budget on upper floors.');
{
  const w=scene();Object.assign(w.player,{x:288,z:4});w.step(1/60,0,0,false,false);
  const g=w.buildings.find(g=>g.remote&&g.plan.kind==='office');
  const m=g.rows[1].flatMap(b=>b.fixtureParts).find(m=>m.mountSupport&&m.fixture.mount==='floor');
  const plate=m.mountSupport,oldY=m.y;
  let found=false;
  for(const dx of [-.35,0,.35])for(const dz of [-.38,0,.38]){
    const x=plate.x+plate.w*dx,z=plate.z+plate.d*dz,y=plate.y-plate.h*.5-.25;
    if(Math.hypot(x-m.x,z-m.z)<1.7)continue;
    w.interior=g;Object.assign(w.player,{x,y,z,yaw:0,pitch:Math.PI/2,vy:0});
    if(w.trace().member===plate){found=true;break;}
  }
  assert(found,'The supporting floor must have an exposed point away from the furniture');
  w.pulse();
  assert.notEqual(plate.state,'fixed');
  assert.notEqual(m.state,'fixed','Removing a floor must release its mounted furniture');
  assert.equal(m.damage,0,'Support loss must not consume the item through unrelated blast damage');
  for(let i=0;i<12;i++)w.step(1/60,0,0,false,false);
  assert(m.vy<-.5||m.y<oldY-.1,'Unsupported furniture must fall under gravity');
}
console.log('Removing an actual supporting floor releases its untouched furniture.');
{
  const w=scene(),m=firstFixture(w),b=m.bay;
  const crate=w.bodies.find(b=>b.kind==='crate');
  Object.assign(crate,{x:m.x-(crate.w+m.w)*.5-.08,y:m.y,z:m.z,state:'loose',vx:11,vy:0,vz:0,age:1});
  w.step(1/30,0,0,false,false);
  assert(m.fixture.parts.some(p=>p.damage>0),'A real moving debris body must damage the furniture assembly it strikes');
  assert.notEqual(m.state,'fixed','A struck support must release its dependent furniture parts');
  assert.equal(b.state,'fixed','Furniture contact cannot erase its surrounding room');
}
console.log('Moving debris damages furniture while preserving the room.');
{
  const w=scene(),m=firstFixture(w),b=m.bay;
  w.tools=true;aim(w,m);w.pulse();
  assert(m.damage>0&&m.state!=='fixed','A pulse blast damages the physical fixture');
  assert.equal(b.state,'fixed','A furniture-directed pulse cannot erase its room proxy');
}
console.log('Furniture-directed pulse blasts preserve the surrounding structure.');
{
  const w=scene(),m=firstFixture(w);
  aim(w,m);w.pulse();
  Object.assign(m,{x:0,y:1.2,z:-25,roll:.4,pitch:.3,vx:0,vy:0,vz:0});
  w.step(1/120,0,0,false,false);
  w.interior=null;
  Object.assign(w.player,{x:m.x,y:m.y+halfY(m)+.35,z:m.z,yaw:0,pitch:-Math.PI/2,vy:0});
  assert(w.trace().member===m,'A rotated loose piece remains targetable far from its original room');
  assert(w.fixtureBlocked(m.x,m.z,0,.2),'Furniture in the street participates in collision');
  for(let i=0;i<180;i++)w.step(1/60,0,0,false,false);
  assert.equal(m.state,'rest');
  Object.assign(w.player,{x:m.x,y:m.y+halfY(m)+.35,z:m.z,yaw:0,pitch:-Math.PI/2,vy:0});
  w.interior=null;
  assert(w.trace().member===m,'A sleeping street piece remains targetable through its spatial bucket');
  w.pulse();
  assert.equal(m.state,'spent');
  assert(!w.fixtureBlocked(m.x,m.z,0,.2),'Spent furniture must not leave an invisible collider');
}
console.log('Loose and sleeping street pieces stay targetable and lose collision when spent.');
{
  const w=scene(),m=firstFixture(w),room=m.bay;
  aim(w,m);w.pulse();
  Object.assign(m,{x:0,y:1.2,z:-25,roll:.4,pitch:.3,vx:0,vy:0,vz:0});
  for(let i=0;i<240;i++)w.step(1/60,0,0,false,false);
  assert.equal(m.state,'rest');
  const crate=w.bodies.find(b=>b.kind==='crate');
  const hx=.5*(Math.abs(Math.cos(m.roll))*m.w+Math.abs(Math.sin(m.roll))*m.h);
  Object.assign(crate,{x:m.x-crate.w*.5-hx-.06,y:crate.h*.5,z:m.z,
    vx:11,vy:0,vz:0,roll:0,pitch:0,state:'loose',age:1});
  w.step(1/120,0,0,false,false);
  assert.equal(m.state,'spent','A projectile must still damage furniture after it moves and goes to sleep');
  assert.equal(room.state,'fixed');
  assert(!w.fixtureBlocked(m.x,m.z,0,.2),'Terminal projectile damage must also remove the sleeping collider');
}
console.log('Moving debris still breaks relocated sleeping furniture.');
{
  const w=scene();Object.assign(w.player,{x:288,z:4});w.step(1/60,0,0,false,false);
  const g=w.buildings.find(g=>g.remote&&g.rows[0].some(b=>b.fixtures?.some(f=>f.mount==='floor')));
  const f=g.rows[0].flatMap(b=>b.fixtures).find(f=>f.mount==='floor');
  const m=f.parts.reduce((a,b)=>a.y+a.h/2>b.y+b.h/2?a:b);
  aim(w,m);w.pulse();for(let i=0;i<18;i++)w.step(1/60,0,0,false,false);
  if(m.state!=='spent'){aim(w,m);w.pulse();}
  assert.equal(m.state,'spent');
  Object.assign(w.player,{x:576,y:1.86,z:4});w.step(1/60,0,0,false,false);
  assert(!w.buildings.includes(g),'The damaged settlement must actually unload');
  Object.assign(w.player,{x:288,y:1.86,z:4});w.step(1/60,0,0,false,false);
  assert(w.buildings.includes(g)&&f.parts.includes(m),'A return trip retains the same finite component identity');
  assert.equal(m.state,'spent','Revisiting cannot respawn consumed furniture');
  assert(!w.activeMembers.includes(m));
}
console.log('Spent furniture retains identity and stays absent after a settlement return trip.');
{
  // Drive the real release path directly only for the otherwise lengthy
  // saturation setup. Public punches cover the normal lifecycle above.
  const probe=vm.runInNewContext(source.replace('world,{step,trace','world,{releaseMember,step,trace')+'\nsalvageYard');
  const w=probe(()=>{},0);w.population.configure({pedestrians:0,enemies:0});
  const g=w.tower,b=g.rows[1].find(b=>b.fixtureParts.length),m=b.fixtureParts.find(m=>m.fixture.mount==='floor');
  w.releaseMember(m,0,0,0);
  const pose=[m.x,m.y,m.z,m.roll,m.pitch,m.vx,m.vy,m.vz];
  for(const owner of w.buildings)if(owner!==g)for(const bay of owner.rows[0])for(const piece of bay.fixtureParts){
    if(piece.state==='fixed')w.releaseMember(piece,0,0,0);
  }
  const released=w.buildings.reduce((n,g)=>n+g.rows.flatMap(row=>row.flatMap(b=>b.fixtureParts)).filter(m=>m.state!=='fixed').length,0);
  assert(released>768,'The test must overfill the active budget with real finite components');
  assert(w.activeMembers.length<=768&&new Set(w.activeMembers).size===w.activeMembers.length);
  assert.deepEqual([m.x,m.y,m.z,m.roll,m.pitch,m.vx,m.vy,m.vz],pose,'Saturation cannot force an upper-floor landing');
  assert.equal(m.state,'loose');
  for(let i=0;i<600;i++)w.step(1/60,0,0,false,false);
  assert.equal(m.state,'rest','Scheduled motion must eventually settle on the actual support');
  assert(m.support&&m.support.state==='fixed');
  assert(Math.abs(m.y-halfY(m)-3)<.01,'Budget eviction must preserve the surviving upper floor');
}
console.log('Saturated physics preserves poses and eventually settles pieces onto their surviving floor.');
{
  // Rooftop equipment can brake a falling crate during the same step in
  // which it crosses the roof. The roof sweep must use its starting height.
  const probe=vm.runInNewContext(source.replace('world,{step,trace','world,{kick,step,trace')+'\nsalvageYard');
  for(const hz of [30,60,120]){
    const w=probe(()=>{},0),bay=w.tower.rows.at(-1)[3];
    w.population.configure({pedestrians:0,enemies:0});
    const crate=w.bodies.find(b=>b.kind==='crate');
    Object.assign(crate,{x:bay.x,z:bay.z,y:bay.y+1.5+crate.h/2+.02,vy:-3,state:'loose'});
    for(let i=0;i<hz;i++)w.step(1/hz,0,0,false,false);
    assert(bay.fixtureParts.some(m=>m.damage>0),'The crate must still contact the real rooftop equipment');
    assert.equal(crate.state,'rest','Equipment contact cannot make a gentle crate landing miss the roof');
    assert(crate.support===bay,'The crate must retain the roof it actually landed on');
    assert.equal(crate.y,bay.y+1.5+crate.h/2);
    w.kick(bay,{x:bay.x,y:bay.y,z:bay.z,v:{x:0,z:1}},1);
    w.step(1/hz,0,0,false,false);
    assert(crate.state==='loose'&&crate.vy<0,'Removing the roof must wake the landed crate');
  }
}
console.log('Real equipment contact preserves gentle rooftop landing and wake at 30, 60 and 120 Hz.');
for(const hz of [30,60,120]){
  const w=scene(),m=w.tower.rows[0].flatMap(b=>b.fixtureParts).find(m=>m.role==='monitorScreen');
  const original=m.bay;
  aim(w,m);w.tools=true;w.grab();
  for(let i=0;i<Math.ceil(hz*.5);i++)w.step(1/hz,0,0,false,false);
  assert(w.held===m,'The test must carry the actual tower component');
  const g=w.buildings.find(g=>g.x===-15&&g.z===12),bay=g.rows[0][g.stairs.bay];
  const plate=bay.members.find(m=>m.role==='floor'&&m.x>g.x+2);
  const range=4+Math.max(m.w,m.d)*.5;
  w.interior=g;
  Object.assign(w.player,{x:plate.x,y:4.86,z:plate.z-range,yaw:0,pitch:0,vy:0});
  for(let i=0;i<hz;i++)w.step(1/hz,0,0,false,false);
  assert(Math.hypot(m.x-plate.x,m.z-plate.z)<.01,'The winch must transport the item over the other building');
  w.release(true);
  for(let i=0;i<hz*5;i++)w.step(1/hz,0,0,false,false);
  assert.equal(m.state,'rest');
  assert(m.support===plate,'Carried furniture must land on a surviving floor in its current building');
  assert(Math.abs(m.y-halfY(m)-3)<.01,'A transferred item cannot fall through the receiving floor');
  assert(m.bay===original&&original.state==='fixed','Carrying preserves the authored inventory and original room');
  w.tools=false;
  Object.assign(w.player,{x:plate.x+.3,y:plate.y-plate.h*.5-.25,z:plate.z+.8,yaw:0,pitch:Math.PI/2,vy:0});
  assert(w.trace().member===plate);
  w.pulse();w.step(1/hz,0,0,false,false);
  assert(m.state==='loose'&&m.vy<0,'Removing the receiving floor must wake the transferred item');
}
console.log('Public carry and drop uses the receiving building floor and wakes on support loss at 30, 60 and 120 Hz.');
