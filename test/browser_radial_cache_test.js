/* Compare actual production radial routines against frozen pre-cache formulas.
 * Includes -0 at clipped world edges, nonstandard radii, signed impulses,
 * odd-width custom levels and a bounded cache after repeated blasts. */
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function section(a,b){const i=html.indexOf(a),j=html.indexOf(b,i+a.length);assert(i>=0&&j>i,a);return html.slice(i,j)}
const old="function blast(cx,cy,r,power){let spent=0;const R=Math.ceil(r);\n  // Damage outside the world is a no-op. Clip the scan, retaining the\n  // original row-major order and exact distance/power for each real cell.\n  const left=Math.max(-R,Math.ceil(-cx)),right=Math.min(R,Math.floor(COLS-1-cx)),\n        top=Math.max(-R,Math.ceil(-cy)),bottom=Math.min(R,Math.floor(ROWS-1-cy));\n  for(let j=top;j<=bottom;j++)for(let i=left;i<=right;i++){const d=Math.hypot(i,j);if(d>r)continue;spent+=damageCell(cx+i,cy+j,power*(1-d/r)+(d<1?power*.25:0))}return spent}\nfunction wobKick(cx,cy,r,vx,vy){\n  // Impact coordinates/radii are integer cell units. Clip the rectangle\n  // before visiting cells, retaining the exact original circle and order.\n  const left=Math.max(-r,-cx),right=Math.min(r,COLS-1-cx),\n        top=Math.max(-r,-cy),bottom=Math.min(r,ROWS-2-cy),rr=r*r;\n  for(let j=top;j<=bottom;j++){\n    const row=(cy+j)*COLS+cx,j2=j*j;\n    for(let i=left;i<=right;i++){\n      const d2=i*i+j2;if(d2>rr)continue;\n      const k=row+i;if(!grid[k])continue;\n      const f=1-Math.sqrt(d2)/(r+1);wobAdd(k,vx*f,vy*f);\n    }\n  }\n  wobOn=true;wobQuiet=0;\n}\nfunction wobBlast(cx,cy,r,speed){\n  const left=Math.max(-r,-cx),right=Math.min(r,COLS-1-cx),\n        top=Math.max(-r,-cy),bottom=Math.min(r,ROWS-2-cy),rr=r*r;\n  for(let j=top;j<=bottom;j++){\n    const row=(cy+j)*COLS+cx,j2=j*j;\n    for(let i=left;i<=right;i++){\n      const d2=i*i+j2;if(d2>rr)continue;\n      const k=row+i;if(!grid[k])continue;\n      const d=Math.sqrt(d2),f=1-d/(r+1),dx=d2?i/d:0,dy=d2?j/d:-1,v=speed*f;\n      wobAdd(k,dx*v,dy*v);\n    }\n  }\n  wobOn=true;wobQuiet=0;\n}\n";
const current=section('function blast(cx,cy,r,power){','function applyImpulse(')+section('function wobKick(cx,cy,r,vx,vy){','const FD=new Float32Array');
const setup=`
let COLS=120,ROWS=60,grid,events,wobOn,wobQuiet;
function damageCell(x,y,d){events.push([x,y,d]);return d;}
function wobAdd(i,x,y){events.push([i,x,y]);}
function run(width,cx,cy,r,kind,power,density){
 COLS=width;grid=new Uint8Array(width*ROWS);
 for(let i=0;i<grid.length;i++)grid[i]=(i*17+13)%101<density?1:0;
 events=[];wobOn=false;wobQuiet=9;
 let value=kind===0?blast(cx,cy,r,power):kind===1?wobKick(cx,cy,r,power,-power/3):wobBlast(cx,cy,r,power);
 return [events,value,wobOn,wobQuiet];
}
return {run,bytes:()=>[blast.distance7,wobBlast.radial14,...(wobKick.tables||[])].reduce((sum,a)=>sum+(a?a.byteLength:0),0)};`;
const counts=[{hypot:0,sqrt:0},{hypot:0,sqrt:0}];
const f=[old,current].map((s,i)=>{
 const math=Object.create(Math);
 math.hypot=(x,y)=>{counts[i].hypot++;return Math.hypot(x,y)};
 math.sqrt=x=>{counts[i].sqrt++;return Math.sqrt(x)};
 return new Function('Math',s+'\n'+setup)(math);
});
let cases=0,impulses=0;
for(const width of [119,120,360])
for(const [x,y] of [[-8,-3],[0,0],[1,58],[width-1,59],[width+7,60],[55,30]])
for(const density of [0,33,100])for(const power of [0,-15,26,95,1.25])
for(const [kind,r] of [[0,7],[0,5.5],[1,2],[1,4],[1,5],[1,6],[1,3],[2,14],[2,6]]){
 const a=f[0].run(width,x,y,r,kind,power,density),b=f[1].run(width,x,y,r,kind,power,density);
 assert.deepStrictEqual(b,a,'radial parity '+[width,x,y,r,kind,power,density]);
 cases++;impulses+=a[0].length;
}
assert(counts[1].hypot<counts[0].hypot&&counts[1].sqrt<counts[0].sqrt);
assert(f[1].bytes()===225*8+29*29*3*8+(5+17+26+37)*8);
console.log('BROWSER_RADIAL_CACHE_PASS cases='+cases+' ordered_effects='+impulses+' hypot='+counts[0].hypot+'->'+counts[1].hypot+' sqrt='+counts[0].sqrt+'->'+counts[1].sqrt+' cache_bytes='+f[1].bytes());
