// Exercise both production wake paths against the original circular distance
// predicate, including exactly tangent, diagonally distant and inside points.
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert/strict');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function section(a,b){const i=html.indexOf(a);return html.slice(i,html.indexOf(b,i))}
const code=section('function wake(ch)','function markDmg(')+
  section('function cleanChunks(dt)','//  THE MAN: plowing physics');
function paintWake(method){
  let calls=0;const math=Object.create(Math);
  math.hypot=(x,y)=>{calls++;return Math.hypot(x,y)};
  const near=[[8.9999,0],[9,0],[-9,0],[0,9],[0,-9],[6,6],[7,7],[0,0]];
  const points=[...near,...Array.from({length:96},(_,i)=>[44+i,19])];
  const make=(x,y,rest)=>({x:200+x,y:200+y,id:1,age:1,vx:rest?0:50,vy:0,w:0,rad:3,rest,restT:0,sleep:0,cells:[{}]});
  const chunks=points.map(([x,y])=>make(x,y,true));
  if(method==='clean')chunks.push(make(0,0,false));
  const run=new Function('chunks','Math','const V=1.5,WW=960,WH=540,live=()=>true;'+code+
    (method==='clean'?';cleanChunks(0);':';wakeAt(200,200,6);'));
  run(chunks,math);
  assert.deepEqual(chunks.slice(0,points.length).map(c=>!c.rest),points.map(([x,y])=>Math.hypot(x,y)<9));
  // cleanChunks computes one speed per body in addition to the near pairs.
  assert(calls<=4+(method==='clean'?chunks.length:0),'far/tangent candidates unnecessarily call hypot');
}
for(const kind of ['source','clean'])paintWake(kind);
console.log('SLEEPER_AXIS_PASS both wake paths, 208 distance/tangent cases');
