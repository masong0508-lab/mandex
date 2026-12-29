// Exercise real renderer culling, packing and overflow selection without
// rasterization. GLES shader correctness is covered by yard_surface_motion.
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const source=path.resolve(process.argv[2]||path.join(__dirname,'../web'));
let program,vao,arrayBuffer,frame={};
const names=['city','main','smoke','fork','windows','wetCity','wetMain','chips','figure'];
const capacity={city:2400,main:12000,smoke:168,fork:72,windows:1200,wetCity:2400,wetMain:12000,chips:384};
for(const prefix of ['construction','wetConstruction'])for(let i=0;i<5;i++){
  names.push(prefix+i);capacity[prefix+i]=i?512:1024;
}
names.push('contacts');capacity.contacts=192;
const vaos=[],programs=[],uniforms='eye right up look lens mirror tiles flashPoint flash dawn normals relief wet reflectRoad clouds foundry docks placement'.split(' ');
const gl=new Proxy({
  createShader(type){return {type};},shaderSource(s,text){s.source=text;},
  createProgram(){const p={shaders:[],uniforms:{}};programs.push(p);return p;},
  attachShader(p,s){p.shaders.push(s);},getShaderParameter(){return true;},
  getProgramParameter(p,key){return key==='ACTIVE_UNIFORMS'?uniforms.length:true;},
  getActiveUniform(p,i){return {name:uniforms[i]};},getUniformLocation(p,name){return {p,name};},
  useProgram(p){program=p;},createBuffer(){return {};},
  createVertexArray(){const v={name:names[vaos.length],attributes:{}};vaos.push(v);return v;},
  bindVertexArray(v){vao=v;},bindBuffer(target,b){if(target==='ARRAY_BUFFER')arrayBuffer=b;},
  vertexAttribPointer(i,size,type,normalized,stride,offset){
    vao.attributes[i]={size,stride,offset};if(i===2)vao.buffer=arrayBuffer;
  },
  bufferData(target,data,usage,offset=0,length=data.length){
    if(target==='ARRAY_BUFFER'&&typeof data!=='number')arrayBuffer.data=data.slice(offset,offset+length);
  },
  drawElementsInstanced(mode,vertices,type,offset,count){
    if(!vao?.name||!(vao.name in capacity))return;
    assert(count<=capacity[vao.name],`${vao.name}: submitted ${count} instances`);
    if(vao.name==='main'||vao.name==='wetMain'||vao.name.includes('onstruction')){
      assert.equal(vao.buffer.data.length,count*(vao.name.includes('onstruction')?17:15),'The full instance stride must be uploaded');
      frame[vao.name]={count,data:vao.buffer.data.slice()};
    }else frame[vao.name]={count};
  }
},{get(o,key){if(key in o)return o[key];if(key.toUpperCase()===key)return key;
  if(key.startsWith('uniform'))return (l,...values)=>{l.p.uniforms[l.name]=values;};
  if(key.startsWith('create'))return ()=>({});return ()=>{};}});
const canvas={clientWidth:1280,clientHeight:720,getContext:()=>gl};
const game={memory:{buffer:new ArrayBuffer(384*6*16)},gh_sling_vertices:()=>0,gh_sling_pose:()=>0,gh_hands_draw:()=>0,gh_sling_draw:()=>0};
const context=vm.createContext({canvas,game,window:{devicePixelRatio:1},document:{},navigator:{}});
const simulation=fs.readFileSync(path.join(source,'salvage.js'),'utf8').replace('world,{step,trace','world,{detach,step,trace');
vm.runInContext(simulation+'\n'+['market_art','market_gl'].map(n=>fs.readFileSync(path.join(source,n+'.js'),'utf8')).join('\n'),context);
vm.runInContext('marketTiles=uploadNormals=()=>{};',context);
const yard=vm.runInContext('salvageYard',context),render=vm.runInContext('marketRenderer(canvas)',context);
let frames=0;const peaks={};
function draw(scene){
  frame={};render(scene,scene.renderTier===0?.65:1,true);frames++;
  for(const [name,batch] of Object.entries(frame))peaks[name]=Math.max(peaks[name]||0,batch.count);
  return frame;
}

// Fill each opaque list with small distant candidates, then submit the
// closest substantial piece. It must survive regardless of input order.
const originalObjects=vm.runInContext('marketObjects',context);
{
const fixtureScene=yard(()=>{},0);fixtureScene.renderTier=2;
Object.assign(fixtureScene.player,{x:0,y:1.86,z:0,yaw:0,pitch:-.08});
context.capacityBoxes=Array.from({length:12250},(_,i)=>[(i%70-35)*.02,1,100+(Math.floor(i/70)%30)*.2,.04,.04,.04,0x454b51]);
context.capacityBoxes.push([0,1,6,1.2,1.2,1.2,0xfedc89]);
vm.runInContext('marketObjects=(_world,box)=>{for(const b of capacityBoxes)box(...b);};',context);
function hasNear(batch){
  let found=0;
  for(let i=0;i<batch.data.length;i+=15)if(batch.data[i]===0&&batch.data[i+1]===1&&batch.data[i+2]===6)found++;
  return found;
}
for(const reverse of [false,true]){
  if(reverse)context.capacityBoxes.reverse();
  const first=draw(fixtureScene),second=draw(fixtureScene);
  for(const name of ['main','wetMain']){
    assert.equal(first[name]?.count,12000,`${name}: overflow must retain its finite allocation`);
    assert.equal(hasNear(first[name]),1,`${name}: overflow discarded the nearby piece`);
    assert.deepEqual(second[name].data,first[name].data,'A stationary camera must produce stable instance selection');
  }
}
context.marketObjects=originalObjects;

// A cloud of small fragments cannot evict a close physical panel from its
// own bounded prism batch, including the reflected view.
context.capacityBoxes=Array.from({length:600},(_,i)=>[(i%30-15)*.02,1,100+Math.floor(i/30)*.02,
  .04,.04,.022,0x454b51,0,0,0,1,{shape:1}]);
context.capacityBoxes.push([0,1,6,1.2,1.2,.022,0xfedc89,0,0,0,1,{shape:1,state:'held'}]);
vm.runInContext('marketObjects=(_world,box)=>{for(const b of capacityBoxes)box(...b);};',context);
const panels=draw(fixtureScene);
for(const name of ['construction1','wetConstruction1']){
  assert.equal(panels[name]?.count,512);
  let near=0;for(let i=0;i<panels[name].data.length;i+=17)if(panels[name].data[i]===0&&panels[name].data[i+1]===1&&panels[name].data[i+2]===6)near++;
  assert.equal(near,1,'A carried panel must survive its prism draw-budget selection');
}
context.marketObjects=originalObjects;

}
// Use actual bay destruction and the real finite furniture inventory. This
// reproduces the previously overflowing end-of-demolition view in every job.
const views=[
  {name:'mobile-street',tier:0,w:360,h:800,x:0,y:1.86,z:-30,yaw:0,pitch:.08},
  {name:'mobile-overhead',tier:1,w:720,h:1280,x:0,y:45,z:16,yaw:Math.PI,pitch:-1.2},
  {name:'desktop-overhead',tier:2,w:1280,h:720,x:-30,y:40,z:-30,yaw:0,pitch:-.7},
  {name:'wide-street',tier:2,w:1920,h:720,x:0,y:1.86,z:45,yaw:Math.PI,pitch:.08}
];
const jobs=[];
for(let job=0;job<6;job++){
  const scene=yard(()=>{},job);scene.population.configure({pedestrians:0,enemies:0});
  const bays=scene.bodies.filter(b=>b.building);
  const count=bays.reduce((n,b)=>n+b.members.length,0);
  for(const b of bays)scene.detach(b,0,0,0);
  assert(scene.activeMembers.length<=768,'Destruction exceeded its moving-member allocation');
  for(const view of views){
    Object.assign(canvas,{clientWidth:view.w,clientHeight:view.h});
    Object.assign(scene.player,view);scene.renderTier=view.tier;
    const result=draw(scene);
    assert((result.contacts?.count||0)<=[42,88,192][view.tier],"Contact shadow tier overflow");
    assert(result.main?.count>0,`${job}/${view.name}: the destroyed site disappeared`);
    assert.equal(bays.reduce((n,b)=>n+b.members.length,0),count,'Render selection must preserve the physical inventory');
  }
  jobs.push({job,members:count,active:scene.activeMembers.length});
}
assert(peaks.contacts>0,"No street contacts were rendered");
console.log(JSON.stringify({check:'bounded destruction rendering',frames,peaks,jobs}));
