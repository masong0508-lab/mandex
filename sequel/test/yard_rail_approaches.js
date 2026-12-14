// The reachable purple viaduct in the street must be physical, not scenery.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const web=process.argv[2]||path.join(__dirname,'../web');
const yard=vm.runInNewContext(fs.readFileSync(path.join(web,'salvage.js'),'utf8')+'\nsalvageYard');
for(const hz of [30,60,120]){
  const w=yard(()=>{},0),p=w.player;
  w.population.configure({pedestrians:0,enemies:0});
  const rail=w.railApproaches;
  assert(rail&&rail.spans.length===14,'All 14 visible side spans need finite physical bodies');
  assert.equal(rail.parked.length,6);
  const count=w.bodies.length;
  const column=rail.supports.find(b=>b.x===9&&b.y>1&&b.y<3);
  assert(column,'Missing reachable viaduct column');
  Object.assign(p,{x:column.x,y:1.86,z:column.z-3.3,yaw:0,pitch:Math.atan2(column.y-1.86,3.3)});
  w.step(1/hz,0,0,false,false);
  assert.equal(w.trace().target,column,'Punch sight must hit the visible support, not the building behind it');
  w.pulse();
  for(let n=0;n<hz*4;n++)w.step(1/hz,0,0,false,false);
  assert.notEqual(column.state,'fixed');
  assert(rail.spans.some(b=>b.x===9&&b.state!=='fixed'),'Unsupported span must fall');
  assert(rail.parked.some(b=>b.x>0&&b.x<17&&b.state!=='fixed'),'Parked tram must lose support with the span');
  assert(rail.spans.some(b=>b.x<0&&b.state==='fixed'),'Opposite approach stays independent');
  assert.equal(w.bodies.length,count,'Collapse must reuse the finite inventory');
  assert(!w.towerDown,'Side viaduct damage must not complete the tower objective');
  console.log(`Physical side supports, span and parked-car collapse at ${hz} Hz passed (${count} bodies).`);
}
for(const job of [1,5])for(const hz of [30,60,120]){
  const w=yard(()=>{},job),p=w.player;
  w.population.configure({pedestrians:0,enemies:0});
  const column=w.railApproaches.supports.find(b=>b.x===9&&b.y>1&&b.y<3);
  const car=w.cars.find(b=>b.x>6&&b.x<12),opposite=w.cars.find(b=>b.x<-18);
  assert(car&&opposite,'The running consist must straddle both approaches');
  Object.assign(p,{x:column.x,y:1.86,z:column.z-3.3,yaw:0,pitch:Math.atan2(column.y-1.86,3.3)});
  w.pulse();
  for(let n=0;n<Math.ceil(hz*.2);n++)w.step(1/hz,0,0,false,false);
  assert.notEqual(car.state,'fixed','A moving car must fall when its side span loses support');
  assert(car.y<7.65,'A moving car cannot keep floating over the broken track');
  assert.equal(opposite.state,'fixed','Intact track retains the opposite moving cars');
  console.log(`Job ${job} moving train follows broken approach support at ${hz} Hz.`);
}
const plaza=yard(()=>{},4);
assert.equal(plaza.railApproaches.spans.length,0,'Glass Arcade retains its open plaza');
