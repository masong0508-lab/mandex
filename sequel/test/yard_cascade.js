// Match yard_structure_test.c. Isolate the two Glass Arcade frames so the
// only way the east tower can take damage is through a falling section.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const source=fs.readFileSync(__dirname+'/../web/salvage.js','utf8');
const yard=vm.runInNewContext(source.replace('world,{step,trace',
  'world,{detach,checkLoads,collapse,step,trace')+'\nsalvageYard');

function arcadeCascade(hz,speed){
  const w=yard(()=>{},4);
  w.population.configure({pedestrians:0,enemies:0});
  const [west,east]=w.buildings,neighbours=east.rows.flat();
  assert.equal(west.width,3);
  assert.equal(east.standing,11);
  assert.equal(neighbours.length,33);
  const [left,,right]=west.rows.at(-1),span=right.x-left.x;
  for(const bay of west.rows[0])w.detach(bay,speed,0,0);
  let contact=0,failure=0;
  for(let tick=1;tick<=3*hz;tick++){
    for(const g of [west,east]){
      if(g.loadPending){g.loadDelay-=1/hz;if(g.loadDelay<=1e-6)g.dirty=true;}
      if(g.dirty)w.checkLoads(g);
      if(g.fall)w.collapse(g,1/hz);
    }
    if(!speed&&tick===hz/2){
      assert.equal(left.state,'falling');
      assert.equal(right.state,'falling');
      assert(left.roll<-.03&&right.roll>.03&&right.x-left.x<span-.4);
    }
    if(!contact&&neighbours.some(b=>b.strain>0))contact=tick;
    if(!failure&&east.standing<11)failure=tick;
  }
  assert(!west.standing&&!west.fall&&!east.fall);
  assert.equal(w.progress,speed===16?3:1);
  if(speed>0)assert(contact>hz/4);
  else assert.equal(contact,0);
  if(speed===16)assert(failure>contact&&east.standing===0);
  else assert(!failure&&east.standing===11);
  for(const b of neighbours){
    assert.equal(b.state==='fixed',speed!==16);
    if(speed<=0)assert(b.members.every(m=>m.state==='fixed'&&!m.damage));
  }
}

for(const hz of [30,60,120])for(const speed of [0,-16,16])arcadeCascade(hz,speed);
arcadeCascade(60,8); // A grazing blow at the normal game timestep.
console.log('Glass Arcade passed inward fold, miss, graze and delayed neighbour collapse.');

// Tip the west tower out into the open. A real counter-swing reverses
// direction while the two upper storeys keep their separation.
function rockingFrame(hz,sign){
  const w=yard(()=>{},4),g=w.buildings[0],roof=g.rows.at(-1)[1],next=g.rows.at(-2)[1];
  for(const bay of g.rows[0])w.detach(bay,0,0,sign*16);
  let counter=false,recovered=false,sideways=false,staged=false;
  for(let tick=1;tick<=3*hz;tick++){
    if(g.dirty)w.checkLoads(g);
    if(g.fall)w.collapse(g,1/hz);
    if(roof.state!=="falling"){if(g.rows[1][1].state==="falling")staged=true;continue;}
    assert.equal(next.state,"falling");
    const dy=roof.y-next.y,travel=sign*(roof.z-roof.oz);
    assert(Math.abs(Math.hypot(roof.x-next.x,dy,roof.z-next.z)-3)<1e-6);
    if(travel<-.5)counter=true;
    if(counter&&travel>1)recovered=true;
    if(recovered&&travel>20&&dy<1)sideways=true;
  }
  assert(sideways&&staged&&!g.fall&&!g.swing);
}
for(const hz of [30,60,120])for(const sign of [-1,1])rockingFrame(hz,sign);
console.log('Glass Arcade passed counter-swing, rigid storeys, overturn and progressive breakup.');

