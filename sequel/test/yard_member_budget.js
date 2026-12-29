// Saturation cannot teleport finite architecture or strand it after slots free.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const source=fs.readFileSync(__dirname+'/../web/salvage.js','utf8');
const yard=vm.runInNewContext(source.replace('world,{step,trace','world,{stepDeferred,memberHalfY,releaseMember,step,trace')+'\nsalvageYard');
function scene(){const w=yard(()=>{},0);w.population.configure({pedestrians:0,enemies:0});return w;}
const pose=m=>[m.x,m.y,m.z,m.roll,m.pitch,m.vx,m.vy,m.vz,m.wr,m.wp];
const parts=w=>w.tower.rows.flat().flatMap(b=>b.members.flatMap(m=>m.layerParts||[m]));
{
  const w=scene();Object.assign(w.player,{x:w.tower.x,y:17,z:w.tower.z-6,yaw:0,pitch:0});
  const offered=parts(w).filter(m=>m.bay.j>=1&&m.role!=='foundation'&&m.role!=='floor'&&!m.fixture).slice(0,950);
  const before=[];
  for(const m of offered){w.releaseMember(m,0,0,0);before.push(pose(m));}
  assert.equal(w.time,0);
  assert.equal(offered.length,950);
  for(let i=0;i<offered.length;i++){
    assert(pose(offered[i]).every((value,k)=>value===before[i][k]),
      'Budget admission must not move or stop airborne member '+offered[i].id+': '+JSON.stringify({before:before[i],after:pose(offered[i])}));
    assert.equal(offered[i].state,'loose','Over-budget members must retain their physical state');
  }
  assert(w.activeMembers.length<=768&&new Set(w.activeMembers).size===w.activeMembers.length);
  assert(w.deferredMembers.size>0,'Excess finite members must remain pending for physical work');
  const m=w.deferredMembers.values().next().value;
  Object.assign(m,{x:0,y:12,z:-67,vx:2,vy:-3,vz:4,wr:0,wp:0});
  function wait(ticks){for(let i=0;i<ticks;i++){w.time+=1/60;w.stepDeferred();}}
  wait(12);
  assert(w.deferredMembers.has(m)&&Math.abs(m.y-11)<.01&&Math.abs(m.x-.4)<.01&&Math.abs(m.z+66.2)<.01);
  const plate=w.tower.floorPlates[0][0],half=w.memberHalfY(m),top=plate.y+plate.h*.5;
  Object.assign(m,{x:plate.x,y:top+half+1.5,z:plate.z,vx:0,vy:0,vz:0});
  wait(48);
  assert(w.deferredMembers.has(m)&&Math.abs(m.y-half-top)<.02);
  w.tower.standing=0;wait(12);
  assert(m.y-half>top-.6&&m.y-half<top-.2);
}
console.log('950 fresh nearby releases preserve their exact admission poses and velocities.');

{
  const w=scene();Object.assign(w.player,{x:0,y:17,z:25,yaw:0,pitch:0});
  const offered=parts(w).filter(m=>m.bay.j>=1&&!m.fixture&&
    !['column','beam','floor','foundation','stud','wallPlate'].includes(m.role)).slice(0,900);
  for(const m of offered)w.releaseMember(m,1,0,0);
  const pending=[...w.deferredMembers],before=pending.map(pose);
  assert(pending.length>0);
  const resumed=new Set();
  for(let tick=0;tick<120;tick++){
    w.step(1/60,0,0,false,false);
    assert(w.activeMembers.length<=768,'Promotion must retain the integration ceiling');
    for(let i=0;i<pending.length;i++)if(pose(pending[i]).some((value,k)=>Math.abs(value-before[i][k])>1e-5))resumed.add(pending[i]);
  }
  assert.equal(resumed.size,pending.length,'Every nearby deferred member must resume actual gravity and momentum without another hit');
  assert(pending.some(m=>!w.deferredMembers.has(m)),'Released capacity must admit deferred parts');
  assert(offered.every(m=>m.bay.members.includes(m)||m.parent?.layerParts.includes(m)),'Scheduling cannot replace finite identities');
}
console.log('Deferred nearby architecture resumes real motion within the unchanged active ceiling.');
