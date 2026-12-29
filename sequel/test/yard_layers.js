// Layered construction must expose real framing and retain every detached
// component through local sleep, pickup and a later impact.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const path=require('node:path'),web=process.argv[2]||path.join(__dirname,'../web');
const source=fs.readFileSync(path.join(web,'salvage.js'),'utf8');
const yard=vm.runInNewContext(source.replace('world,{step,trace','world,{releaseMember,step,trace')+'\nsalvageYard');
const objects=vm.runInNewContext(fs.readFileSync(path.join(web,'market_art.js'),'utf8')+'\nmarketObjects');
function scene(){const w=yard(()=>{},0);w.population.configure({pedestrians:0,enemies:0});return w;}
function tick(w,n,hz=60){while(n--)w.step(1/hz,0,0,false,false);}
function aim(w,m){
  const edge=m.w<m.d,n=edge?{x:Math.sign(m.dx)||1,z:0}:{x:0,z:Math.sign(m.dz)||1};
  Object.assign(w.player,{x:m.x+n.x*1.3,y:m.y,z:m.z+n.z*1.3,yaw:Math.atan2(-n.x,-n.z),pitch:0,vy:0});
  return w.trace();
}
function endWall(w){return w.buildings.find(g=>g.plan.kind==='retail').rows[0][0].members.find(m=>m.role==='wall'&&m.h>2);}
{
  const w=scene(),m=endWall(w),bay=m.bay,count=bay.members.length;
  assert.equal(m.layerParts?.length,8,'An exterior wall must own finite skins, plaster and framing before damage');
  assert.equal(new Set(m.layerParts.map(p=>p.id)).size,8);
  assert(m.layerParts.filter(p=>p.role==='cladding').every(p=>Math.min(p.w,p.h,p.d)<.03));
  const parts=m.layerParts.slice();
  assert(aim(w,m).member===m,'The intact wall must remain a solid compound target');
  const intact=[];objects(w,(...args)=>{if(args[11]===m||parts.includes(args[11]))intact.push(args);});
  assert.equal(intact.length,2,'An undamaged wall draws only its two thin merged skins, without hidden studs');
  assert(intact.every(a=>Math.min(a[3],a[4],a[5])<.03),'Intact skin geometry must retain its actual thin profile');
  w.pulse();
  assert(m.expanded,'A wall-directed punch must open its layered assembly');
  assert(parts.some(p=>p.role==='cladding'&&p.state==='loose'),'The visible skin must detach as a real part');
  assert(parts.some(p=>p.role==='stud'&&p.state==='fixed'),'A local skin impact must expose surviving studs');
  assert(parts.some(p=>p.role==='plaster'&&p.state==='fixed'),'The inner lining must survive a light exterior impact');
  assert.equal(bay.state,'fixed','Peeling a skin cannot erase its containing room');
  assert.equal(bay.members.length,count,'Fracturing cannot create new inventory');
  assert(parts.every((p,i)=>p===m.layerParts[i]));
  let visible=0;objects(w,(...args)=>{if(parts.includes(args[11]))visible++;});
  assert(visible>2,'The exposed assembly must draw its actual remaining layers');
}
console.log('Finite layered wall reveals framing and keeps its sound room.');

{
  const w=scene(),wall=endWall(w),parts=wall.layerParts;
  w.releaseMember(parts[4],0,0,0);
  assert(parts[0].state!=='fixed'&&parts[2].state!=='fixed','Removing a left stud must release its attached skins');
  assert(parts[1].state==='fixed'&&parts[3].state==='fixed','The opposite wall half retains its separate attachments');
}
console.log('Wall half attachments preserve the opposite skin after a local stud failure.');

{
  const w=scene(),wall=endWall(w),m=wall.layerParts[0];
  w.releaseMember(m,0,0,0);
  Object.assign(m,{x:0,y:2,z:-25,roll:0,pitch:0,vx:0,vy:0,vz:0});
  tick(w,1);
  let visible=0;objects(w,(...a)=>{if(a[11]===m)visible++;});
  assert.equal(visible,1,'Releasing a predescribed component must expose it through its owner assembly');
  Object.assign(w.player,{x:m.x+m.w*.45,y:m.y-m.h*.45,z:m.z-1.5,yaw:0,pitch:0});
  assert(w.trace().member!==m,'The empty corner outside a torn panel cannot be an invisible collider');
  w.player.x=m.x-m.w*.35;
  assert(w.trace().member===m,'The filled portion of the same prism must remain selectable');
}
console.log('Released panel identity is visible and its torn corner matches ray collision.');

// This catches the former fixture-only street index: the same wall piece
// must stay selectable after leaving its bay and after going to sleep.
for(const hz of [30,60,120]){
  const w=scene(),bay=w.tower.rows[0][0],m=bay.members.find(m=>m.role==='column');
  w.releaseMember(m,0,0,0);
  Object.assign(m,{x:0,y:.8,z:-25,roll:Math.PI/2,pitch:0,vx:0,vy:0,vz:0});
  tick(w,hz*3,hz);
  assert.equal(m.state,'rest');
  Object.assign(w.player,{x:m.x,y:m.y+2,z:m.z,yaw:0,pitch:-Math.PI/2,vy:0});
  assert(w.trace().member===m,'Sleeping structural debris must be found at its current street position');
  const pose=[m.x,m.y,m.z,m.roll,m.pitch];tick(w,hz,hz);
  assert.deepEqual([m.x,m.y,m.z,m.roll,m.pitch],pose,'A sleeper must do no integration work');
  Object.assign(w.player,{x:m.x,y:m.y+2,z:m.z,yaw:0,pitch:-Math.PI/2,vy:0});
  w.tools=true;w.grab();assert(w.winching===m,'The winch must select the actual structural part');
  tick(w,Math.ceil(hz*.45),hz);
  assert(w.held===m&&!w.activeMembers.includes(m));
  assert(!m.fixtureCells,'Held debris must leave the world contact index');
  w.player.pitch=.2;w.release();
  assert(m.state==='loose'&&w.activeMembers.includes(m));
  assert(Math.hypot(m.vx,m.vy,m.vz)>20);
  assert.equal(bay.state,'fixed');
}
console.log('Structural street sleepers are selectable, carried and thrown at 30/60/120 Hz.');

for(const distance of [2,6]){
  const w=scene(),m=w.tower.rows[0][0].members.find(m=>m.role==='column');
  w.releaseMember(m,0,0,0);Object.assign(m,{x:0,y:.5,z:-25,roll:Math.PI/2,pitch:0,vx:0,vy:0,vz:0});
  tick(w,180);
  Object.assign(w.player,{x:m.x,y:1.86,z:m.z-distance,yaw:0,pitch:Math.atan2(m.y-1.86,distance),vy:0});
  assert(w.trace().member===m);
  w.grab();
  if(distance<4){
    assert(w.winching===m&&!w.charging,'The body kit must grab nearby detached material without an unlock');
    tick(w,30);assert(w.held===m);w.release();
    assert(m.state==='loose'&&Math.hypot(m.vx,m.vy,m.vz)>20);
  }else assert(w.charging&&!w.winching,'A distant fragment must not steal the ordinary body launch');
}
console.log('The body kit grabs nearby fragments and preserves distant body launch.');

// Match the landscape touch recall route: each 100 ms callback contains six
// fixed steps, followed by a 48 px downward look drag on a 360 px canvas.
// Architectural sleepers must not add a second brake to the mission proxies.
{
  const w=yard(()=>{},1);w.tools=true;
  tick(w,30);w.grab();tick(w,78);w.release();tick(w,162);
  assert(w.trainDown&&!w.delivered,'The first high throw must miss the depot');
  w.grab();tick(w,60);assert(w.held===w.tram,'The missed wagon must remain recallable');
  w.player.pitch-=48*2/360;tick(w,48);w.release();tick(w,144);
  assert(w.delivered&&w.finished,'The recalled low throw must reach the depot: '+JSON.stringify({z:w.tram.z,vz:w.tram.vz}));
}
console.log('Touch-timed Express recall delivers through locally woken architectural debris.');

{
  const w=scene(),parts=[1,2].map(i=>w.buildings[i].rows[0][0].members.find(m=>m.role==='column'));
  for(let i=0;i<parts.length;i++){
    const m=parts[i];w.releaseMember(m,0,0,0);
    Object.assign(m,{x:i*12,y:.6,z:-25,roll:Math.PI/2,pitch:0,vx:0,vy:0,vz:0});
  }
  tick(w,240);assert(parts.every(m=>m.state==='rest'));
  const [near,far]=parts,pose=[far.x,far.y,far.z,far.roll,far.pitch];
  const crate=w.bodies.find(b=>b.kind==='crate');
  Object.assign(crate,{x:near.x-near.bounds[5]-crate.w*.5-.04,y:crate.h*.5,z:near.z,
    state:'loose',vx:12,vy:0,vz:0,age:1});
  tick(w,1);
  assert(near.state==='loose'&&near.vx>0,'A closing local collision must wake resting structural debris');
  assert.equal(far.state,'rest','A local impact must not wake a different sleeping pile');
  assert.deepEqual([far.x,far.y,far.z,far.roll,far.pitch],pose);
}
console.log('A real cargo impact wakes only the local structural sleeper.');

{
  const w=scene(),m=w.tower.rows[0][0].members.find(m=>m.role==='column');
  w.releaseMember(m,0,0,0);Object.assign(m,{x:200,y:100,z:-25,vx:0,vy:0,vz:0});
  tick(w,85);let updates=0;
  for(let i=0;i<12;i++){tick(w,1);updates+=w.debrisStats.integrated;}
  assert(updates>0&&updates<=4,'Old far/offscreen motion must use fewer solver updates');
  assert(m.state==='loose'&&Number.isFinite(m.y)&&m.y>0,'Reduced work cannot delete or prematurely sleep airborne material');
}
console.log('Far offscreen debris keeps its physical trajectory with reduced update work.');

{
  const w=scene(),g=w.buildings.find(g=>g.plan.kind==='house'||g.plan.kind==='retail');
  const bay=g.rows.at(-1)[0],roof=bay.roofParts;
  assert.equal(roof?.length,8,'A pitched roof must contain finite skins, rafters, ridge and tie');
  assert(roof.some(m=>m.role==='rafter')&&roof.some(m=>m.role==='ridge'));
  const skin=roof.find(m=>m.role==='roofSkin'),old=[skin.x,skin.y,skin.z];
  assert(Math.abs(skin.restPitch||skin.restRoll)>.1,'Roof skin must retain a genuine sloped rest pose');
  w.releaseMember(skin,0,0,0);
  assert.deepEqual([skin.x,skin.y,skin.z],old,'Detaching a sloped roof cannot change its centre');
  tick(w,1);
  assert(skin.state==='loose'&&skin.y<old[1]);
}
console.log('Pitched roof exposes finite supported rafters and releases its actual skin.');
