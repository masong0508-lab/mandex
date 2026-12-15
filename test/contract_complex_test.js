/* Execute real browser builders. Freeze the previous recipe catalog and
   validate the new geometry and material-span support without a renderer. */
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function section(a,b){
 const i=html.indexOf(a),j=html.indexOf(b,i+a.length);
 assert(i>=0&&j>i,'missing '+a);return html.slice(i,j);
}
const start=html.indexOf('CONTRACT_DATA=');
const data=JSON.parse(html.slice(start+14,html.indexOf(';\nconst CONTRACT_KINDS=',start)));
assert.strictEqual(data.length,504);
let frozen=2166136261,recipes=JSON.stringify(data.slice(0,456));
for(let i=0;i<recipes.length;i++)frozen=Math.imul(frozen^recipes.charCodeAt(i),16777619)>>>0;
assert.strictEqual(frozen,2464428205,'previous 456 recipes unchanged');
let hash=2166136261,prior=JSON.stringify(data.slice(0,408));
for(let i=0;i<prior.length;i++)hash=Math.imul(hash^prior.charCodeAt(i),16777619)>>>0;
assert.strictEqual(hash,554120105,'previous 408 recipes unchanged');
const build=new Function(`
 const V=8,COLS=120,ROWS=60,SAND=8,RUBBER=7,STEEL=6,TNT=5,GLASS=4,STONE=3,
 MAT=Array.from({length:9},()=>({hp:2})),rnd=()=>.5,idx=(x,y)=>120*y+x,
 inb=(x,y)=>x>=0&&x<120&&y>=0&&y<60;
 let grid,hp,anch,interiors,targets,pads,tubes;
 ${section('let simulationSeed=','function killTarget(')}
 ${section('function set(x,y,m)','const LEVELS=[')}
 ${section('// BEGIN RECOVERED CONTRACTS','// END RECOVERED CONTRACTS')}
 return i=>{
   grid=new Uint8Array(7200);hp=new Float32Array(7200);anch=new Uint8Array(7200);
   interiors=[];targets=[];pads=[];tubes=[];CONTRACTS[i].build();
   return {grid,targets,tubes};
 };
`)();
const unique=new Map(),lim=[0,6,9,14,2,2,16,8,8];let cells=0,tenants=0;
for(let i=0;i<data.length;i++){
 const {grid:g,targets:ts,tubes}=build(i),key=g.join(',');
 assert(!unique.has(key),'duplicate grid '+i);unique.set(key,i);
 if(i<408)continue;
 if(i===456){assert.strictEqual(cells,30198);assert.strictEqual(tenants,192);}
 if(i===480){assert.strictEqual(cells,40670);assert.strictEqual(tenants,264);}
 if(i>=456 && i<480){
  assert.strictEqual(tubes.length,3);assert.strictEqual(ts.length,3);
  const exits=new Set();
  for(const t of tubes){
   const x=t.bx/8,y=t.by/8;
   assert(x>t.ax/8 && y>=4 && y<56);
   const target=ts.find(u=>u.x>t.bx && u.x<t.bx+12*8 && u.y>t.by && u.y<t.by+3*8);
   assert(target,'exit must lead to a tenant');
   exits.add(target);
   for(const [cx,cy] of [[t.ax/8,t.ay/8],[x,y]]){
    for(let j=Math.floor(cy)-2;j<=Math.floor(cy)+2;j++)
     for(let k=Math.floor(cx)-2;k<=Math.floor(cx)+2;k++)assert(!g[j*120+k],'clear mouth');
   }
  }
  assert.strictEqual(exits.size,3,'one destination per tenant');
 }
 assert(data[i].walk&&ts.length>=3&&ts.length<=12,'walking job and target count');
 const heights=new Uint8Array(7200).fill(255),q=[];
 for(let j=7080;j<7200;j++)if(g[j]){heights[j]=0;q.push(j)}
 for(let k=0;k<q.length;k++){
  const j=q[k],x=j%120;
  for(const [d,ok,up] of [[1,x<119,false],[-1,x>0,false],[120,j<7080,false],[-120,j>=120,true]]){
   if(!ok)continue;
   const n=j+d,m=g[n],v=up?0:heights[j]+1;
   if(m&&v<heights[n]&&v<=lim[m]){heights[n]=v;q.push(n)}
  }
 }
 for(let j=0;j<7200;j++)if(g[j]){cells++;assert(heights[j]!==255,'unsupported cell '+i+':'+j);}
 for(const t of ts){
  const x=Math.floor(t.x/8),y=(t.y+7)/8;tenants++;
  assert(g[y*120+x],'tenant floor');
  for(let dx=-2;dx<=2;dx++)assert(!g[(y-1)*120+x+dx],'tenant horizontal clearance');
  for(let dy=1;dy<=5;dy++)assert(!g[(y-dy)*120+x],'tenant vertical clearance');
 }
}
assert.strictEqual(tenants,412);assert.strictEqual(cells,58574);
console.log('CONTRACT_COMPLEX_PASS 504 distinct layouts, 96 supported additions, 412 tenants, '+cells+' cells');
