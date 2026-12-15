// Real yard physics and the browser's actual travel/input adapter. The DOM
// fixture supplies controls only; it does not implement gameplay or rendering.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const web=process.argv[2]||path.join(__dirname,'../web');
const physics=fs.readFileSync(path.join(web,'salvage.js'),'utf8');
const adapter=fs.readFileSync(path.join(web,'midnight.js'),'utf8');
const yard=vm.runInNewContext(physics+'\nsalvageYard');

function controls(){
  const nodes=new Map(),listeners=new Map();
  function node(id=''){
    const attrs=new Map(),classes=new Set(),parts=new Map();
    return {id,style:{},children:[],hidden:false,open:false,checked:false,value:'0',
      textContent:id,options:[{value:'0'},{value:'1'},{value:'2'},{value:'3'}],
      width:960,height:540,clientHeight:540,lastChild:{nodeValue:''},
      firstElementChild:{style:{}},classList:{
        toggle(c,on){if(on)classes.add(c);else classes.delete(c);},
        remove(c){classes.delete(c);},contains:c=>classes.has(c)},
      setAttribute(k,v){attrs.set(k,v);},getAttribute:k=>attrs.get(k),
      toggleAttribute(k,on){if(on)attrs.set(k,'');else attrs.delete(k);},
      querySelector(k){if(!parts.has(k))parts.set(k,node(k));return parts.get(k);},
      append(n){this.children.push(n);},appendChild(n){this.children.push(n);},
      addEventListener(){},focus(){},scrollIntoView(){},setPointerCapture(){},
      showModal(){this.open=true;},close(){if(this.open){this.open=false;this.onclose?.();}},
      getBoundingClientRect:()=>({x:0,y:0,width:100,height:100})};
  }
  function get(id){if(!nodes.has(id))nodes.set(id,node(id));return nodes.get(id);}
  get('salvage').hidden=true;
  get('tally').children=[node(),node(),node()];
  get('yard-population-scale').value='1';
  const window={addEventListener(type,fn){
    if(!listeners.has(type))listeners.set(type,[]);listeners.get(type).push(fn);
  }};
  let rendered,completed=0,original=0,ui;
  const context={window,document:{getElementById:get,querySelector:()=>get('main'),
    createElement:node,addEventListener(){}},localStorage:{getItem:()=>null,setItem(){}},
    matchMedia:()=>({matches:false}),performance:{now:()=>0},
    game:{gh_sling_reset(){},gh_sling_step(){}},
    marketRenderer:()=>world=>{rendered=world;}};
  vm.createContext(context);vm.runInContext(physics+'\n'+adapter,context);
  const campaign={info:()=>({cursor:251,missions:1,levels:250,level:0,title:'Dawn Express',brief:'Next mission',save:'Saved'}),
    complete(){completed++;return true;},hub:()=>ui.enterHub(),leave:()=>ui.enterHub(),
    original(){original++;},start(){},continue(){},retry(){},districts(){},unavailable(){}};
  ui=vm.runInContext('midnightSalvage',context)(()=>{},()=>{},campaign);
  function key(type,code){for(const fn of listeners.get(type)||[])fn({code,target:get('canvas'),preventDefault(){}});}
  return {ui,get,world:()=>rendered,completed:()=>completed,original:()=>original,
    down:code=>key('keydown',code),up:code=>key('keyup',code),
    press(code){key('keydown',code);key('keyup',code);},
    ticks(n){for(let i=0;i<n;i++)ui.frame(1000/60);}};
}

function hubTravel(){
  const c=controls();c.ui.enterHub();
  const hub=c.world(),sign=hub.bodies.find(b=>b.kind==='crate'&&b.mapX===0&&b.mapZ===-10);
  assert(sign,'The dispatch sign must be a real finite street body');
  const inventory=hub.bodies.slice();
  c.down('KeyW');c.ticks(12);c.up('KeyW');
  c.press('KeyF');
  assert.notEqual(sign.state,'fixed','The public punch must damage the actual sign');
  const score=hub.score;
  assert(score>0);
  c.press('KeyT');assert(c.get('hub-board').open);
  c.get('hub-practice').onclick();
  assert.notEqual(c.world(),hub,'Practice needs its own fresh mission');
  assert.equal(c.world().score,0);
  assert(c.get('job-board').open);
  c.get('switch-kit').onclick();
  assert(c.world().tools,'The saved campaign unlocks the normal kit button');
  c.press('Escape');
  assert.equal(c.world(),hub,'Travel recreated the hub and replenished its finite stock');
  assert.equal(hub.score,score,'Returning to the hub changed its reward ledger');
  assert.deepEqual(hub.bodies,inventory,'Travel changed the hub body identities');
  assert.notEqual(sign.state,'fixed');
  assert(hub.tools);

  // Isolate one authored fixture for the carry/exit test, as the other yard
  // physics fixtures do. Acquisition, cancellation and travel are production.
  const m=hub.tower.rows[0].flatMap(b=>b.fixtureParts).find(m=>m.role==='monitorCase');
  const parts=m.bay.members.slice(),damage=m.damage;
  hub.interior=m.bay.building;
  Object.assign(hub.player,{x:m.x,y:m.y+m.h*.5+.35,z:m.z,yaw:0,pitch:-Math.PI/2,vy:0});
  assert.equal(hub.trace().member,m);
  c.down('KeyQ');c.ticks(26);
  assert.equal(hub.held,m);assert.equal(m.state,'held');
  assert(!hub.activeMembers.includes(m));
  const earned=hub.score;
  c.press('Escape');c.up('KeyQ');
  assert(c.get('salvage').hidden);assert.equal(c.original(),1);
  assert.equal(hub.held,null);assert.equal(hub.winching,null);
  assert.equal(m.state,'loose');assert(hub.activeMembers.includes(m));
  assert.equal(m.vx,0);assert.equal(m.vy,0);assert.equal(m.vz,0);
  c.ui.enterHub();
  assert.equal(c.world(),hub);
  assert.equal(hub.score,earned,'Returning awarded the already-detached fixture twice');
  assert.equal(m.damage,damage,'Travel is not another damage event');
  assert.deepEqual(m.bay.members,parts,'Travel replenished a finite fixture');
  assert.equal(hub.held,null);assert.equal(hub.winching,null);
  assert.equal(c.completed(),0,'Hub destruction advanced campaign mission credit');

  // A mission visit is independent from the retained hub, including its kit.
  c.press('Escape');c.ui.enterCampaign(1);
  assert.notEqual(c.world(),hub);assert.equal(c.world().job,1);
  c.press('Escape');assert.equal(c.world(),hub);
  assert.equal(hub.score,earned);assert.deepEqual(m.bay.members,parts);
  c.press('KeyR');c.ticks(1);
  const rebuilt=c.world();assert.notEqual(rebuilt,hub);
  assert.equal(rebuilt.score,0);
  assert(rebuilt.bodies.filter(b=>b.kind==='crate'&&b.mapZ===-10).every(b=>b.state==='fixed'));
  assert.equal(rebuilt.bodies.length,inventory.length);
  // The browser regression reaches this carry using only the public street
  // controls. Verify its timing and reward expectation with the actual adapter.
  const freshSign=rebuilt.bodies.find(b=>b.kind==='crate'&&b.mapX===0&&b.mapZ===-10);
  c.down('KeyW');c.ticks(12);c.up('KeyW');c.down('KeyQ');c.ticks(26);
  assert.equal(rebuilt.held,freshSign);
  const carriedScore=rebuilt.score;
  c.press('Escape');c.up('KeyQ');c.ui.enterHub();c.ticks(3);
  assert.equal(c.world(),rebuilt);assert.equal(rebuilt.score,carriedScore);
  assert.equal(rebuilt.held,null);assert.equal(rebuilt.winching,null);
  assert.notEqual(freshSign.state,'fixed');assert(rebuilt.bodies.includes(freshSign));
  c.get('hub-use').onclick();assert(c.get('hub-board').open);
  console.log('Hub travel retains finite identities, damage and rewards; held fixtures drop safely and explicit Rebuild resets the hub.');
}

function streamedSign(){
  const w=yard(()=>{},0,true),sign=w.bodies.find(b=>b.kind==='crate'&&b.mapX===0&&b.mapZ===-10);
  w.population.configure({pedestrians:0,enemies:0});
  const inventory=w.bodies.slice();
  Object.assign(w.player,{x:0,z:-12.2,pitch:0});w.tools=true;
  assert.equal(w.trace().target,sign);w.grab();
  for(let i=0;i<26;i++)w.step(1/60,0,0,false,false);
  assert.equal(w.held,sign);
  const score=w.score;
  for(const x of [288,0,576,0]){
    Object.assign(w.player,{x,y:1.86,z:4});w.step(1/60,0,0,false,false);
    assert.equal(w.held,sign,'Streaming unexpectedly replaced the carried home body');
    assert(w.bodies.includes(sign),'Streaming orphaned a held dispatch sign outside the finite inventory');
    for(const b of inventory)assert(w.bodies.includes(b),'Streaming removed a home body');
    assert.equal(new Set(w.bodies).size,w.bodies.length,'Returning duplicated a body identity');
    assert.equal(w.country.tiles.size,25);
  }
  assert.equal(w.score,score,'Streaming awarded the same carried body again');
  w.release(true);assert.equal(w.held,null);assert.equal(sign.state,'loose');
  assert(w.bodies.includes(sign));
  console.log('Streamed towns preserve every home body, including held dispatch signs, without reward duplication.');
}

for(const test of [hubTravel,streamedSign]){
  try{test();}catch(error){console.error(test.name+': '+error.stack);process.exitCode=1;}
}
