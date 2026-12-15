// The production frame controller must present an in-between debris pose
// without inventing a second physics tick on a 120 Hz animation callback.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const path=require('node:path'),web=process.argv[2]||path.join(__dirname,'../web');
const source=fs.readFileSync(path.join(web,'salvage.js'),'utf8').replace('world,{step,trace','world,{releaseMember,step,trace');
const yard=vm.runInNewContext(source+'\nsalvageYard');
const objects=vm.runInNewContext(fs.readFileSync(path.join(web,'market_art.js'),'utf8')+'\nmarketObjects');
const world=yard(()=>{},0);world.population.configure({pedestrians:0,enemies:0});
const member=world.tower.rows[0][0].members.find(m=>m.role==='column');
world.releaseMember(member,6,0,0);Object.assign(member,{x:0,y:5,z:-25});
const seen=[],render=w=>objects(w,(...a)=>{if(a[11]===member)seen.push(a[0]);});
const adapter=fs.readFileSync(path.join(web,'midnight.js'),'utf8'),start=adapter.lastIndexOf('  function frame(ms) {');
const end=adapter.indexOf('\n  return {active,frame,enter',start);
assert(start>=0&&end>start,'Production frame controller is missing');
let completionChecks=0;
const context=vm.createContext({world,render,performance:{now:()=>0},board:{open:false},hubBoard:{open:false},
  keys:new Set(),pendingKeys:new Set(),holds:new Map(),elapsed:0,frames:0,interval:0,workMs:0,dirty:false,
  walkStick:0,strafeStick:0,jumpQueue:0,jumpSample:false,look:()=>{},hud:()=>{},fail:e=>{throw e;},
  hubTalk:0,recordCompletion:()=>completionChecks++,
  game:{gh_sling_step:()=>{}},perf:{tier:2,scale:1,sample:()=>{}},reduced:{matches:false}});
vm.runInContext(adapter.slice(start,end),context);
const frame=vm.runInContext('frame',context);
frame(1000/60);
const time=world.time,x=member.x,count=world.activeMembers.length;
assert.equal(seen.length,1);
frame(1000/120);
assert.equal(seen.length,2,'A half-tick callback must render the moving debris again');
assert.equal(world.time,time,'Interpolation cannot advance physics');
assert.equal(member.x,x,'Interpolation cannot write back into a physical pose');
assert.equal(world.activeMembers.length,count);
assert(seen[1]>seen[0]&&seen[1]<x,'The rendered pose must lie between the previous and current real poses');
assert.equal(completionChecks,1,'Only a real simulation tick checks encounter completion');
const remainder=context.elapsed;
for(const board of [context.board,context.hubBoard]){
  board.open=true;
  frame(1000/60);
  assert.equal(world.time,time,'An open menu cannot advance physics');
  assert.equal(member.x,x,'An open menu cannot move a physical pose');
  assert.equal(context.elapsed,remainder,'Menu time cannot become catch-up simulation on return');
  assert.equal(seen.length,2,'An open menu must keep the current scene presentation');
  assert.equal(completionChecks,1,'An open menu cannot check or credit encounter completion');
  board.open=false;
}
frame(1000/120);
assert(world.time>time,'Closing the hub dispatch must resume ordinary simulation');
assert.equal(completionChecks,2);
console.log('120 Hz debris presentation interpolates real poses without another physics tick or allocation.');
console.log('Jobs and hub dispatch pause simulation and resume without hidden catch-up or completion checks.');
