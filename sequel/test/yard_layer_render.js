// Observe production GL geometry and instance packing. A trapezoid must be
// actual closed mesh geometry; roof slopes must survive a rigid bay turn.
const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const web=process.argv[2]||path.join(__dirname,'../web');
let vao,buffer,program;const draws=[],uniforms='eye right up look lens mirror tiles flashPoint flash dawn normals relief wet reflectRoad clouds foundry docks placement'.split(' ');
const gl=new Proxy({
  createShader(type){return {type};},shaderSource(s,text){s.text=text;},createProgram(){return {uniforms:{}};},
  getShaderParameter(){return true;},getProgramParameter(p,k){return k==='ACTIVE_UNIFORMS'?uniforms.length:true;},
  getActiveUniform(p,i){return {name:uniforms[i]};},getUniformLocation(p,n){return {p,n};},useProgram(p){program=p;},
  createBuffer(){return {};},createVertexArray(){return {attributes:{}};},bindVertexArray(v){vao=v;},
  bindBuffer(t,b){if(t==='ARRAY_BUFFER')buffer=b;},
  bufferData(t,data,usage,first=0,count=data.length){if(t==='ARRAY_BUFFER'&&typeof data!=='number')buffer.data=data.slice(first,first+count);},
  vertexAttribPointer(i,size,type,norm,stride,offset){vao.attributes[i]={buffer,size,stride:stride/4,offset:offset/4};},
  vertexAttribDivisor(i,n){vao.attributes[i].divisor=n;},
  drawElementsInstanced(mode,count,type,offset,n){
    if(program.uniforms.mirror?.[0]!==1)return;
    for(let i=0;i<n;i++){
      const a={};for(const [key,value] of Object.entries(vao.attributes))if(value.divisor){
        const at=value.offset+i*value.stride;a[key]=Array.from(value.buffer.data.slice(at,at+value.size));
      }
      draws.push({a,geometry:vao.attributes[0].buffer.data,vertices:count});
    }
  }
},{get(o,k){if(k in o)return o[k];if(k.toUpperCase()===k)return k;
  if(k.startsWith('uniform'))return (l,...v)=>{l.p.uniforms[l.n]=v;};if(k.startsWith('create'))return ()=>({});return ()=>{};}});
const canvas={clientWidth:960,clientHeight:540,getContext:()=>gl};
const game={memory:{buffer:new ArrayBuffer(384*6*16)},gh_sling_vertices:()=>0,gh_sling_pose:()=>0,gh_hands_draw:()=>0,gh_sling_draw:()=>0};
const ctx=vm.createContext({canvas,game,window:{devicePixelRatio:1},document:{},navigator:{}});
vm.runInContext(['salvage','market_art','market_gl'].map(n=>fs.readFileSync(path.join(web,n+'.js'),'utf8')).join('\n'),ctx);
vm.runInContext('marketTiles=uploadNormals=marketStreet=marketTrack=nightSiding=mandexTorso=()=>{};',ctx);
const yard=vm.runInContext('salvageYard',ctx),render=vm.runInContext('marketRenderer(canvas)',ctx);
const w=yard(()=>{},0);w.population.configure({pedestrians:0,enemies:0});w.renderTier=2;
const g=w.buildings.find(g=>g.plan.kind==='retail'),bay=g.rows[0][0];
const parent=bay.members.find(m=>m.layerParts),part=parent.layerParts[0];
part.state='loose';Object.assign(part,{x:0,y:2,z:4,roll:0,pitch:0});
bay.viewMembers=[part];w.bodies=[bay];Object.assign(w.player,{x:0,y:2,z:-4,yaw:0,pitch:0});
render(w,1,true);
const panel=draws.find(d=>d.a[2]?.every((v,i)=>Math.abs(v-[0,2,4][i])<1e-6));
assert(panel,'The actual wall fragment must reach a shaded draw');
assert(Array.from(panel.geometry).some((v,i)=>i%6<3&&Math.abs(v)>.01&&Math.abs(Math.abs(v)-.5)>.01),
  'Panel silhouette must use extruded trapezoid vertices, not a rescaled cube');
assert.equal(panel.vertices,36,'The prism must include both caps and all four edge faces');
for(let i=0;i<panel.geometry.length;i+=6)assert(Math.abs(Math.hypot(...panel.geometry.slice(i+3,i+6))-1)<1e-5,'Prism face normals must be unit length');
draws.length=0;
const roof=g.rows.at(-1)[0].roofParts[0];
roof.state='loose';Object.assign(roof,{x:0,y:2,z:4,roll:.3,pitch:-.2});bay.viewMembers=[roof];
render(w,1,true);
const tilted=draws.find(d=>d.a[2]?.every((v,i)=>Math.abs(v-[0,2,4][i])<1e-6));
assert(tilted?.a[7]?.some(v=>Math.abs(v)>.1),'The roof rest slope must be packed separately from its rigid motion');
assert(Math.abs(tilted.a[5][0]-.3)<1e-6&&Math.abs(tilted.a[5][1]+.2)<1e-6);
console.log('Closed panel prisms, physical face normals and independent roof rest basis reached production rendering.');
