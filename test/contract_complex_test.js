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
assert.strictEqual(data.length,456);
let hash=2166136261,prior=JSON.stringify(data.slice(0,408));
for(let i=0;i<prior.length;i++)hash=Math.imul(hash^prior.charCodeAt(i),16777619)>>>0;
assert.strictEqual(hash,554120105,'previous 408 recipes unchanged');
const build=new Function(`
 const V=8,COLS=120,ROWS=60,SAND=8,RUBBER=7,STEEL=6,TNT=5,GLASS=4,STONE=3,
 MAT=Array.from({length:9},()=>({hp:2})),rnd=()=>.5,idx=(x,y)=>120*y+x,
 inb=(x,y)=>x>=0&&x<120&&y>=0&&y<60;
 let grid,hp,anch,interiors,targets,pads,tubes;
 ${section('function set(x,y,m)','const LEVELS=[')}
 ${section('// BEGIN RECOVERED CONTRACTS','// END RECOVERED CONTRACTS')}
 return i=>{
   grid=new Uint8Array(7200);hp=new Float32Array(7200);anch=new Uint8Array(7200);
   interiors=[];targets=[];pads=[];tubes=[];CONTRACTS[i].build();
   return {grid,targets};
 };
`)();
const unique=new Map(),lim=[0,6,9,14,2,2,16,8,8];let cells=0,tenants=0;
for(let i=0;i<data.length;i++){
 const {grid:g,targets:ts}=build(i),key=g.join(',');
 assert(!unique.has(key),'duplicate grid '+i);unique.set(key,i);
 if(i<408)continue;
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
assert.strictEqual(cells,30198);assert.strictEqual(tenants,192);
console.log('CONTRACT_COMPLEX_PASS 456 distinct layouts; 48 supported additions; 192 tenants; 30198 cells');
