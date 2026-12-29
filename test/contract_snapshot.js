/* Invoke the original builders and target constructor on their actual grid.
   Supply the immutable archive HTML plus PR number when regenerating goldens. */
'use strict';
const fs=require('fs');
const html=fs.readFileSync(process.argv[2]||'web/index.html','utf8');
const pr=Number(process.argv[3]);
function section(a,b){
  const i=html.indexOf(a),j=html.indexOf(b,i+a.length);
  if(i<0||j<i)throw Error('missing section '+a);
  return html.slice(i,j);
}
const builders=section('function set(x,y,m)','const LEVELS=[');
// Archived PR 58/59 builders predate the isolated simulation RNG.
const rng=builders.includes('simulationRandom(')?section('let simulationSeed=','function killTarget('):'';
const levels=pr===58?section('const CH3_END=LEVELS.length;','// ---- pneumatic tubes'):
  pr===59?section('const CONTRACT_FAMILIES=','function contractStars('):
  section('// BEGIN RECOVERED CONTRACTS','// END RECOVERED CONTRACTS');
const snapshot=new Function(`
 const V=8,COLS=120,ROWS=60,SAND=8,RUBBER=7,STEEL=6,TNT=5,GLASS=4,STONE=3,
 MAT=Array.from({length:9},()=>({hp:2})),rnd=()=>.5,idx=(x,y)=>120*y+x,inb=(x,y)=>x>=0&&x<120&&y>=0&&y<60;
 const LEVELS=Array(60);
 let grid,hp,anch,interiors,targets,pads,tubes;
 ${rng}
 ${builders}
 ${levels}
 return i=>{
   grid=new Uint8Array(7200);hp=new Float32Array(7200);anch=new Uint8Array(7200);
   interiors=[];targets=[];pads=[];tubes=[];
   const q=${pr===58?'LEVELS[60+i]':pr===59?'buildContract(i)':'CONTRACTS[i]'};q.build();
   let gridHash=2166136261;for(const m of grid)gridHash=Math.imul(gridHash^m,16777619)>>>0;
   const kinds=['','walker','thrower','bat','shield','sprinter','boss','healer'];
   return {name:q.name,tip:q.tip,brief:q.brief||'',bonusPower:q.bonusPower||'',men:q.men,walk:!!q.walk,grid:gridHash,
     targets:targets.map(t=>[Math.floor(t.x/V),(t.y+7)/V,kinds.indexOf(t.kind),t.range/V,t.hp,t.hpMax,t.armor]),
     rooms:interiors.map(r=>[r.x,r.y,r.w,r.h,r.p]),pads:pads.map(p=>[p.x/V,p.y/V,p.w/V]),
     tubes:tubes.map(t=>[t.ax,t.ay,t.bx,t.by].map(n=>4*n/V))};
 }
`)();
for(let i=0;i<(pr===58?24:pr===59?72:96);i++)console.log(JSON.stringify(snapshot(i)));
