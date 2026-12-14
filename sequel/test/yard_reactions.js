// Exercise the production crowd controller in a small, deterministic street.
// Its real movement, visibility, event memory and joint poses remain intact;
// only the surrounding lots and the player input are controlled by this test.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const path=require('node:path');
const source=fs.readFileSync(path.join(process.argv[2]||path.join(__dirname,'../web'),'salvage.js'),'utf8');
const population=vm.runInNewContext(source.slice(source.indexOf('function yardPopulation('))+'\nyardPopulation');
function scene(){
  const seed={x:15,z:40,side:1,standing:3,halfX:2,halfZ:2};
  const world={country:{active:null},buildings:[seed],bodies:[],activeMembers:[],rubble:[],
    player:{x:0,y:1.86,z:-12},finished:0,stamina:100,
    walkBlocked:(g,x,z)=>!!g.wall&&Math.abs(x-g.x)<g.halfX&&Math.abs(z-g.z)<g.halfZ};
  const inside=(g,x,z,margin=0)=>Math.abs(x-g.x)<g.halfX+margin&&Math.abs(z-g.z)<g.halfZ+margin;
  const pop=population(world,g=>({x:g.x-4,z:g.z}),inside,()=>0);
  pop.configure({pedestrians:1,enemies:1,ragdoll:0});pop.stats();
  for(const a of pop.people)Object.assign(a,{x:1000,z:1000,visit:null,building:null});
  function actor(a,x,z){
    Object.assign(a,{x,z,y:0,ax:x,bx:x,az:z,bz:z,visit:null,building:null,phase:0});
    return a;
  }
  return {world,pop,actor,person:actor(pop.people[0],3,0),far:actor(pop.people[1],28,0),
    guard:actor(pop.people.find(a=>a.enemy),10,0)};
}
function advance(pop,hz,seconds){for(let i=0;i<Math.round(hz*seconds);i++)pop.step(1/hz);}
const outcomes=[];
for(const hz of [30,60,120]){
  const {world,pop,person,far}=scene();
  assert.equal(typeof pop.react,'function','Destruction must have a bounded crowd event API');
  const before=pop.joints(person);
  pop.react({x:0,y:1,z:0},'furnishing',1);
  advance(pop,hz,.1);
  const braced=pop.joints(person);
  assert.equal(person.reaction,'brace','A nearby break must have a visible startle before flight');
  assert(braced[5].y>before[5].y+.35&&braced[8].y>before[8].y+.35,'Both hands shield the head');
  assert(Math.abs(person.x-3)<.15,'The startle should be brief and stationary');
  advance(pop,hz,1.9);
  assert(person.x>5.5,'A bystander must put distance between them and the break');
  const escape=person.x-3;
  assert.equal(person.state,'walk');
  assert.equal(far.alarm,0,'Distant people must retain ordinary patrol behavior');
  assert.equal(far.x,28);
  advance(pop,hz,7);
  assert.equal(person.alarm,0,'Fear must expire when the danger has passed');
  assert.equal(person.reaction,'walk');
  assert.equal(pop.stats().events,0);
  assert(world.stamina===100);
  outcomes.push({hz,escape});
}

// A home patrol stays neutral until a nearby event provokes it. It first
// inspects the sound, then pursues a visible nearby player. A later wall
// hides the new player position while the last visible point remains known.
for(const hz of [30,60,120]){
  const {world,pop,guard}=scene();
  Object.assign(world.player,{x:guard.x+.6,z:guard.z});
  advance(pop,hz,.2);
  assert.equal(world.stamina,100,'Home patrols must not attack an unprovoked player');
  Object.assign(world.player,{x:-5,z:0});
  pop.react({x:0,y:1,z:0},'impact',2);
  advance(pop,hz,1);
  assert(guard.x<9,'An enemy must investigate a heard destructive event');
  assert.equal(guard.reaction,'alert');
  const start=guard.x;
  Object.assign(world.player,{x:start+4,z:0});
  advance(pop,hz,.2);
  assert(guard.x>start,'Seeing the player must turn investigation into pursuit');
  assert.equal(guard.reaction,'guard');
  const lastX=guard.lastSeenX;
  const wallX=guard.x+1;
  world.buildings.push({x:wallX,z:0,side:0,standing:1,halfX:.3,halfZ:20,wall:true});
  Object.assign(world.player,{x:wallX+5,z:0});
  advance(pop,hz,.3);
  assert.equal(guard.lastSeenX,lastX,'Occlusion must prevent perfect knowledge of the player');
  assert(guard.memory>0,'The last visible position must remain temporarily useful');
  assert.equal(world.stamina,100,'An occluded guard must not attack through the wall');
  Object.assign(world.player,{x:60,z:0});
  advance(pop,hz,12);
  assert.equal(guard.memory,0);
  assert.equal(guard.investigate,0);
  assert.equal(guard.provoked,0);
}

// A projectile crossing a pursuit path overrides it with a sideways dodge.
// A continuing collapse keeps the guard away; after both end it can recover.
for(const hz of [30,60,120]){
  const {world,pop,guard,actor}=scene();
  actor(guard,0,0);world.finished=1;
  Object.assign(world.player,{x:6,z:0});
  advance(pop,hz,.2);
  const before={x:guard.x,z:guard.z};
  world.activeMembers.push({x:guard.x+2,y:.85,z:0,w:.4,h:.4,d:.4,vx:-8,vy:0,vz:0,state:'loose'});
  advance(pop,hz,.2);
  assert(Math.abs(guard.z-before.z)>.25,'A guard must dodge the predicted projectile path');
  assert.equal(guard.reaction,'dodge');
  world.activeMembers.length=0;
  const collapse={x:guard.x+2,z:guard.z,side:0,standing:2,halfX:2,halfZ:2,fall:{}};
  world.buildings.push(collapse);
  const distance=()=>Math.hypot(guard.x-collapse.x,guard.z-collapse.z);
  const initial=distance();
  advance(pop,hz,2);
  assert(distance()>initial+1,'Ongoing collapse danger must override pursuit');
  assert(guard.alarm>0);
  collapse.fall=null;
  Object.assign(world.player,{x:60,z:0});
  advance(pop,hz,10);
  assert.equal(guard.alarm,0);
  assert.equal(guard.evading,0);
  assert.equal(guard.reaction,'walk');
  assert(pop.joints(guard).length===13&&pop.joints(guard).every(p=>Number.isFinite(p.x+p.y+p.z)));
}

// The global fixture query must cover pieces outside their original lot
// without trapping somebody who was already underneath a newly fallen part.
for(const hz of [30,60,120]){
  const {world,pop,person,actor}=scene();
  let queries=0;
  world.fixtureBlocked=(x,z,foot,radius,origin)=>{
    queries++;
    const dx=Math.abs(x),dz=Math.abs(z-2),r=.5+radius;
    if(dx>=r||dz>=r)return false;
    const ox=Math.abs(origin.x),oz=Math.abs(origin.z-2);
    return !(ox<r&&oz<r&&(dx>ox||dz>oz));
  };
  actor(person,0,0);Object.assign(person,{az:0,bz:4,dir:1});
  let side=0;
  for(let i=0;i<hz*5;i++){pop.step(1/hz);side=Math.max(side,Math.abs(person.x));}
  assert(queries>0&&side>.69&&person.z>2.5,'Street furniture must participate in pedestrian path choice');
  actor(person,0,2);Object.assign(person,{ax:2,bx:2,az:2,bz:2,dir:1});
  advance(pop,hz,1);
  assert(person.x>.8,'A person already under a new piece must be allowed to escape it');
}

// Duplicate dust/fragment notifications share one slot; unrelated events
// cannot exceed the fixed queue budget and all slots expire without input.
{
  const {pop}=scene();
  for(let i=0;i<1000;i++)pop.react({x:0,y:1,z:0},'structure',1);
  assert.equal(pop.stats().events,1);
  for(let i=0;i<100;i++)pop.react({x:i*4,y:1,z:i*4},i%2?'impact':'structure',3);
  assert(pop.stats().events<=12);
  assert.equal(pop.stats().eventMax,12);
  advance(pop,60,8);
  assert.equal(pop.stats().events,0);
}
console.log(JSON.stringify({check:'bounded destruction reactions',outcomes,eventMax:12,rigJoints:13}));
