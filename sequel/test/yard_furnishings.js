// Exercise real building plans and collision paths without a graphics context.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const path=require('node:path');
const web=process.argv[2]||path.join(__dirname,'../web');
const source=fs.readFileSync(path.join(web,'salvage.js'),'utf8');
// The existing constructor is exposed only to this test. Production callers
// still enter the same buildings through their normal job and town layouts.
const yard=vm.runInNewContext(source.replace('world,{step,trace','world,{block,step,trace')+'\nsalvageYard');
const scene=yard(()=>{},0);
let buildings=0,rooms=0,components=0,maxPieces=0;
const kinds=new Map();
for(const [name,plan] of Object.entries(scene.plans))for(const side of [-1,0,1])for(const front of [-1,1]){
  const g=scene.block(-120,120,plan.width,plan.floors,side,plan.wall,plan.skin,plan,front);
  buildings++;
  const ids=new Set();
  for(const row of g.rows)for(const b of row){
    assert(Array.isArray(b.fixtures),`${name}: missing finite fixture inventory`);
    const parts=b.fixtures.flatMap(f=>f.parts);
    const core=b.i===g.stairs.bay;
    assert(parts.length<=(core?8:48),`${name}: ${parts.length} pieces exceed the room budget`);
    maxPieces=Math.max(maxPieces,parts.length);components+=parts.length;
    if(!core){
      rooms++;
      assert(typeof b.roomName==='string'&&b.roomName.length>2,`${name}: room has no purpose`);
      assert(b.fixtures.length>=3,`${name}: room is still sparsely furnished`);
      const set=kinds.get(plan.kind)||new Set();
      kinds.set(plan.kind,set);
      for(const f of b.fixtures)set.add(f.kind);
    }
    const seen=new Set();
    for(const f of b.fixtures){
      assert(!ids.has(f.id),`${name}: duplicate fixture identity ${f.id}`);ids.add(f.id);
      assert(f.label&&f.kind&&f.parts.length,`${name}: fixture is unnamed or empty`);
      assert(['floor','roof','ceiling'].includes(f.mount));
      for(const m of f.parts){
        assert.equal(m.fixture,f);
        assert(b.members.includes(m),'Every visible physical part belongs to the finite member inventory');
        assert(!seen.has(m),'A physical component cannot belong to two fixtures');
        for(const support of m.supports||[]){
          // External floor plates are linked after construction. Within an
          // assembly, support edges must point back to existing components.
          if(support.fixture===f)assert(seen.has(support),'Furniture support graph contains a forward edge or cycle');
        }
        seen.add(m);
        assert(m.mass>0&&m.w>0&&m.h>0&&m.d>0);
        assert([m.x,m.y,m.z,m.mapX,m.mapY,m.mapZ].every(Number.isFinite));
        assert.equal(m.state,'fixed');
        assert.equal(m.detail,2);
      }
    }
  }
  // Use the actual player collision query, at 10 cm spacing around both
  // landings and the return bypass used to climb the next storey.
  const s=g.stairs;
  function clear(t,lateral,foot,label){
    const p=s.point(t,lateral);
    assert(!scene.walkBlocked(g,p.x,p.z,foot,.29),`${name} side=${side} front=${front}: blocked ${label} at t=${t.toFixed(3)}, lateral=${lateral.toFixed(2)}, floor=${foot/3}`);
  }
  const frontT=-.51/s.run;
  const backT=1+.51/s.run;
  for(let floor=0;floor<g.rows.length;floor++){
    const foot=floor*3;
    for(let lateral=0;lateral>=-1.681;lateral-=.1){
      clear(frontT,lateral,foot,'front landing');
      clear(backT,lateral,foot,'back landing');
    }
    for(let t=frontT;t<=backT+.0001;t+=.1/s.run)clear(t,-1.68,foot,'stair bypass');
  }
}
for(const kind of ['retail','office','house','hotel','industrial'])
  assert((kinds.get(kind)?.size||0)>=3,`${kind}: missing room-specific furnishings`);
assert.notDeepEqual([...kinds.get('hotel')].sort(),[...kinds.get('office')].sort(),'Hotel rooms must not reuse office-only contents');
console.log(JSON.stringify({check:'furnished plans and circulation',buildings,rooms,components,maxPieces,kinds:Object.fromEntries([...kinds].map(([k,v])=>[k,[...v].sort()]))}));
