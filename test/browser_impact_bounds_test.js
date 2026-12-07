/* Exact production kick and radial spring impulse comparisons. */
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function cut(a,b){const i=html.indexOf(a),j=html.indexOf(b,i+a.length);assert(i>=0&&j>i,'missing '+a);return html.slice(i,j)}
const old="function wobKick(cx,cy,r,vx,vy){   // a shove (cells/s at the centre, fading to nothing at radius r)\n  for(let j=-r;j<=r;j++)for(let i=-r;i<=r;i++){const x=cx+i,y=cy+j,d2=i*i+j*j;if(!inb(x,y)||y>=ROWS-1||d2>r*r)continue;\n    const k=idx(x,y);if(!grid[k])continue;const f=1-Math.sqrt(d2)/(r+1);wobAdd(k,vx*f,vy*f)}\n  wobOn=true;wobQuiet=0}\nfunction wobBlast(cx,cy,r,speed){\n  for(let j=-r;j<=r;j++)for(let i=-r;i<=r;i++){const x=cx+i,y=cy+j,d2=i*i+j*j;if(!inb(x,y)||y>=ROWS-1||d2>r*r)continue;\n    const k=idx(x,y);if(!grid[k])continue;const d=Math.sqrt(d2),f=1-d/(r+1),dx=d2?i/d:0,dy=d2?j/d:-1,v=speed*f;wobAdd(k,dx*v,dy*v)}\n  wobOn=true;wobQuiet=0}\n";
const next=cut('function wobKick(','const FD=new Float32Array');
const wobAdd=cut('function wobAdd(','function wobKick(');
const env=`const ROWS=60,WOB_VMAX=45,MAT=[null,{d:.6},{d:1},{d:1.6},{d:.5},{d:.8},{d:2},{d:.7},{d:1.4}];
let grid,ovx,ovy,COLS,wobOn,wobQuiet,visits;
const idx=(x,y)=>y*COLS+x,inb=(x,y)=>x>=0&&y>=0&&x<COLS&&y<ROWS,clamp=(v,a,b)=>v<a?a:v>b?b:v;
`+wobAdd;
const run=`return (g,x,y,r,vx,vy,blast)=>{
COLS=g.length/ROWS;grid=g;ovx=Float32Array.from(g,(m,i)=>m?((i%29)-14)*2.75:0);ovy=Float32Array.from(g,(m,i)=>m?((i%31)-15)*2.5:0);wobOn=false;wobQuiet=7;visits=0;
if(blast)wobBlast(x,y,r,vx);else wobKick(x,y,r,vx,vy);
return {ovx,ovy,wobOn,wobQuiet,visits};
};`;
const oldLoop='for(let i=-r;i<=r;i++){',newLoop='for(let i=left;i<=right;i++){';
assert.equal(old.split(oldLoop).length,3);assert.equal(next.split(newLoop).length,3);
const before=new Function(env+old.replaceAll(oldLoop,oldLoop+'visits++;')+run)();
const after=new Function(env+next.replaceAll(newLoop,newLoop+'visits++;')+run)();
let seed=0x2714ea,checks=0,oldVisits=0,newVisits=0;const rng=()=>seed=(Math.imul(seed,1664525)+1013904223)>>>0;
for(const cols of [1,2,7,31,120,121,359,360]){
  const g=Uint8Array.from({length:cols*60},()=>rng()%10<5?1+rng()%8:0);
  for(const x of [-20,-1,0,1,Math.floor(cols/2),cols-1,cols,cols+15])
  for(const y of [-14,-1,0,25,58,59,60,73])
  for(const r of [0,2,5,14])for(const blast of [false,true]){
    const vx=(rng()%300-150)/7,vy=(rng()%300-150)/8;
    const a=before(g,x,y,r,vx,vy,blast),b=after(g,x,y,r,vx,vy,blast);
    assert.equal(a.wobOn,b.wobOn);assert.equal(a.wobQuiet,b.wobQuiet);
    assert.equal(Buffer.compare(Buffer.from(a.ovx.buffer),Buffer.from(b.ovx.buffer)),0,'horizontal impulse changed');
    assert.equal(Buffer.compare(Buffer.from(a.ovy.buffer),Buffer.from(b.ovy.buffer)),0,'vertical impulse changed');
    oldVisits+=a.visits;newVisits+=b.visits;checks++;
  }
}
assert(newVisits<oldVisits);
console.log('WEB_IMPACT_BOUNDS_PASS cases='+checks+' candidate_visits='+oldVisits+'->'+newVisits);
