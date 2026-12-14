// Long actual roof members must collide at either end regardless of cell origin.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const source=fs.readFileSync(__dirname+'/../web/salvage.js','utf8');
const yard=vm.runInNewContext(source.replace('world,{step,trace','world,{releaseMember,stepMembers,step,trace')+'\nsalvageYard');
function collision(offset){
  const w=yard(()=>{},0);w.population.configure({pedestrians:0,enemies:0});
  const [a,b]=w.buildings.flatMap(g=>g.rows.flat().flatMap(b=>b.roofParts||[]))
    .filter(m=>m.role==='roofTie'&&m.w===7);
  for(const m of [a,b])w.releaseMember(m,0,0,0);
  Object.assign(a,{x:54.9+offset,y:10,z:-30,roll:0,pitch:0,vx:1,vy:0,vz:0,wr:0,wp:0});
  Object.assign(b,{x:61.85+offset,y:10,z:-30,roll:0,pitch:0,vx:0,vy:0,vz:0,wr:0,wp:0});
  Object.assign(w.player,{x:58+offset,y:10,z:-32});
  w.stepMembers(1/60);
  assert.equal(w.debrisStats.pairs,1,'Overlapping roof-tie ends require one deduplicated pair');
  assert(a.vx<1&&b.vx>0,'The second roof tie must receive the real endpoint impulse');
  return [a.vx,b.vx,a.x-b.x];
}
const origin=collision(0),shifted=collision(.2);
origin.forEach((value,i)=>assert(Math.abs(value-shifted[i])<1e-10,'Cell placement cannot change the same physical contact'));
console.log('Wide roof-tie endpoint contact is conserved across cell boundaries without duplicate impulses.');
