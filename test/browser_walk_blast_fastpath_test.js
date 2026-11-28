/* Execute production browser collision, radial search, walking strikes
 * and explosion tiles against their frozen pre-optimization functions. */
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function section(a,b){const i=html.indexOf(a),j=html.indexOf(b,i+a.length);assert(i>=0&&j>i,a);return html.slice(i,j)}
const walk=section('function wBlocked(','function enterWalk()');
const hit=section('function walkHit(','function parryCase(');
const blast=section('function blast(cx,cy,r,power){','function applyImpulse(');
const damage=section('function damageCell(','function blast(');
const refGrid="  for(let i=0;i<3;i++){\n    const qx=i===0?x0:i===1?x:x2;\n    if(solidAt(qx,y0)||solidAt(qx,y1)||solidAt(qx,y)||solidAt(qx,y3)||solidAt(qx,y4))return true;\n  }";
const refHit="function walkHit(cx,cy,hw,hh,dmg){let dealt=0;const x0=Math.floor((cx-hw)/V),x1=Math.floor((cx+hw)/V),y0=Math.floor((cy-hh)/V),y1=Math.floor((cy+hh)/V);\n  for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){if(inb(x,y)&&grid[idx(x,y)]===RUBBER)continue;dealt+=damageCell(x,y,dmg)}   // bounce pads shrug off fists\n  for(const ch of chunks){if(Math.hypot(ch.x-cx,ch.y-cy)>ch.rad+hw+hh)continue;let hit=false;";
const optHit="function walkHit(cx,cy,hw,hh,dmg){let dealt=0;\n  const x0=Math.max(0,Math.floor((cx-hw)/V)),x1=Math.min(COLS-1,Math.floor((cx+hw)/V)),\n        y0=Math.max(0,Math.floor((cy-hh)/V)),y1=Math.min(ROWS-1,Math.floor((cy+hh)/V));\n  for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){if(grid[idx(x,y)]===RUBBER)continue;dealt+=damageCell(x,y,dmg)}   // bounce pads shrug off fists\n  for(const ch of chunks){\n    const dx=ch.x-cx,dy=ch.y-cy,reach=ch.rad+hw+hh;\n    if(Math.abs(dx)>reach||Math.abs(dy)>reach||Math.hypot(dx,dy)>reach)continue;\n    let hit=false;";
const refBlast="function blast(cx,cy,r,power){let spent=0;const R=Math.ceil(r);\n  for(let j=-R;j<=R;j++)for(let i=-R;i<=R;i++){const d=Math.hypot(i,j);if(d>r)continue;spent+=damageCell(cx+i,cy+j,power*(1-d/r)+(d<1?power*.25:0))}return spent}";
const oldGridStart=walk.indexOf('  // The static samples use cell coordinates;');
const oldGridEnd=walk.indexOf('  for(const ch of chunks){',oldGridStart);
assert(oldGridStart>=0&&oldGridEnd>oldGridStart);
const walkRef=walk.slice(0,oldGridStart)+refGrid+'\n'+walk.slice(oldGridEnd);
const radialRef=`function radialOld(m){
  for(let r=4;r<=200;r+=4)for(let a=0;a<16;a++){
    const an=-Math.PI/2+(a%2?1:-1)*Math.ceil(a/2)*.4;
    if(walkPlace(m,m.x+Math.cos(an)*r,m.y+Math.sin(an)*r))return true;
  }
  return false;
}`;
assert(hit.includes(optHit));
const hitRef=hit.replace(optHit,refHit);
const setup=`
let COLS=120;const ROWS=60,V=8,RC=4,WHW=7,WHH=19,RUBBER=7,TNT=5;
let WW=COLS*V,grid,hp,paper,chunks=[],cases=[],targets=[],events=[];
const MAT=Array.from({length:9},()=>({c:'#fff'}));
const idx=(x,y)=>y*COLS+x,inb=(x,y)=>x>=0&&x<COLS&&y>=0&&y<ROWS;
function solidAt(px,py){if(!grid)return false;const gx=Math.floor(px/V),gy=Math.floor(py/V);if(gy>=ROWS)return true;return inb(gx,gy)&&grid[idx(gx,gy)]>0}
const rnd=()=>.5,chip=(...p)=>events.push(['chip',...p]),wake=ch=>{ch.rest=false;events.push(['wake',ch.id])};
function movedTntBoom(a){a.dead=true;events.push(['tnt',a.wx,a.wy])}
function killTarget(t){t.alive=false;events.push(['target',t.id])}
function parryCase(c){events.push(['parry',c.id])}
function kill(x,y){const i=idx(x,y),v=hp[i];events.push(['kill',x,y,grid[i]]);grid[i]=0;hp[i]=0;return v}
function paperHit(x,y){paper[idx(x,y)]=0;events.push(['paper',x,y])}
function init(width,pattern){COLS=width;WW=width*V;grid=new Uint8Array(COLS*ROWS);hp=new Float32Array(grid.length);paper=new Uint8Array(grid.length);chunks=[];cases=[];targets=[];events=[];
  for(let i=0;i<grid.length;i++){if(pattern===1&&i%11===0||pattern===2&&i%3!==0)grid[i]=1+i%8;hp[i]=grid[i]?1+i%60:0;paper[i]=i%7===0?1:0;}}
function snapshot(){return JSON.stringify([Array.from(grid),Array.from(hp),Array.from(paper),chunks,cases,targets,events])}
`;
function factory(w,h,b,radial){
  let floors=0,trig=0,hypot=0;
  const math=Object.create(Math);
  math.floor=x=>{floors++;return Math.floor(x)};
  math.cos=x=>{trig++;return Math.cos(x)};math.sin=x=>{trig++;return Math.sin(x)};
  math.hypot=(...v)=>{hypot++;return Math.hypot(...v)};
  const f=new Function('Math',setup+w+h+damage+b+radialRef+`
    return {init,blocked:wBlocked,radial(m){return `+radial+`(m)},
      strike:walkHit,blast,snapshot,fill(m){grid.fill(m)},
      wall(x0,y0,x1,y1){for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++)grid[idx(x,y)]=6},
      missing(){grid=null},rubble(){
        chunks=[{id:1,x:80,y:80,rad:40,rest:true,cells:[{wx:80,wy:80,m:1,h:12,dead:false},{wx:96,wy:96,m:5,h:2,dead:false},{wx:80,wy:80,m:1,h:50,dead:true}]},
          {id:2,x:2200,y:100,rad:30,rest:true,cells:[{wx:2200,wy:100,m:1,h:50,dead:false}]}];
        cases=[{id:1,x:80,y:80}];targets=[{id:1,x:81,y:80,r:7,alive:true}];
      }};
  `)(math);
  return {f,count:()=>({floors,trig,hypot})};
}
const old=factory(walkRef,hitRef,refBlast,'radialOld'),now=factory(walk,hit,blast,'walkRadialEscape');
let gridChecks=0,hitChecks=0,blastChecks=0;
for(const width of [120,240,360])for(const pattern of [0,1,2]){
  old.f.init(width,pattern);now.f.init(width,pattern);
  for(const x of [-24,0,7,8,16,80,width*8-8,width*8,width*8+24])
    for(const y of [-24,0,19,160,460,480,504])
      for(const dx of [-.5,0,.5,4,7.99])for(const dy of [-.5,0,.5,4,7.99]){
        assert.strictEqual(now.f.blocked(x+dx,y+dy),old.f.blocked(x+dx,y+dy),'stationary-grid parity '+width);
        gridChecks++;
      }
}
const before=old.count().floors,after=now.count().floors;
assert(after<before,'floor operations must decrease');
old.f.missing();now.f.missing();assert.strictEqual(now.f.blocked(0,600),old.f.blocked(0,600),'no-grid behavior');
for(const pattern of [0,1,2,3]){
  old.f.init(120,0);now.f.init(120,0);
  if(pattern===1){old.f.wall(45,20,75,40);now.f.wall(45,20,75,40)}
  if(pattern===2){old.f.wall(0,0,12,15);now.f.wall(0,0,12,15)}
  if(pattern===3){old.f.fill(6);now.f.fill(6)}
  const m={x:pattern===2?18:480,y:pattern===2?22:240,walkSafe:false},n={...m};
  assert.strictEqual(now.f.radial(m),old.f.radial(n),'radial escape result');
  assert.deepStrictEqual(m,n,'radial escape landing and state');
}
assert(now.count().trig<old.count().trig,'radial direction reuse');
for(const width of [120,360])for(const [cx,cy] of [[0,0],[80,80],[width*8-1,479],[-100,-100],[width*8+80,480]]){
  old.f.init(width,2);now.f.init(width,2);old.f.rubble();now.f.rubble();
  assert.strictEqual(now.f.strike(cx,cy,18,16,24),old.f.strike(cx,cy,18,16,24),'strike damage');
  assert.strictEqual(now.f.snapshot(),old.f.snapshot(),'strike state/event order');hitChecks++;
}
for(const width of [120,360])for(const [cx,cy] of [[-7,0],[-2,3],[0,0],[6,6],[60,30],[width-1,59],[width+2,61],[width+8,59]])for(const r of [3,5.5,7]){
  old.f.init(width,2);now.f.init(width,2);
  assert.strictEqual(now.f.blast(cx,cy,r,95),old.f.blast(cx,cy,r,95),'blast damage');
  assert.strictEqual(now.f.snapshot(),old.f.snapshot(),'blast grid, wallpaper and damage order');blastChecks++;
}
assert(now.count().hypot<old.count().hypot,'distant hits and off-map blasts reduce distance work');
const start=html.indexOf('<script>'),end=html.indexOf('</script>',start);
new Function(html.slice(start+8,end));
console.log('WEB_WALK_BLAST_FASTPATH_PASS grid='+gridChecks+' strikes='+hitChecks+' blasts='+blastChecks+' floors='+before+'->'+after+' trig='+old.count().trig+'->'+now.count().trig+' hypot='+old.count().hypot+'->'+now.count().hypot);
