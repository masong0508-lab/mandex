/* Actual production-function differential checks: destruction, district
   rewards and spring topology. References frozen at 3b015707. */
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function cut(a,b){const i=html.indexOf(a),j=html.indexOf(b,i+a.length);assert(i>=0&&j>i,'missing '+a);return html.slice(i,j)}
const oldPaper="function paperHit(x,y){paperTorn=true;for(let j=y-1;j<=y+1;j++)for(let i=x-1;i<=x+1;i++)if(inb(i,j))paper[idx(i,j)]=0}\n";
const oldLinks="function clearLinks(i){const x=i%COLS,y=(i/COLS)|0;brk[i]=0;for(let d=0;d<4;d++){const nx=x+DX[d],ny=y+DY[d];if(inb(nx,ny))brk[idx(nx,ny)]&=~(1<<(d^1))}}\n";
const oldZone="function zoneAdvance(move=true){\n  if(!CL.slings)return false;\n  // Pay each genuinely cleared non-final district exactly once, even\n  // if the player manually switches slings or clears districts out of order.\n  let paid=0;\n  for(let z=0;z<CL.slings.length-1;z++){\n    if(zonePaid[z]||targets.some(t=>t.alive&&t.zone===z))continue;\n    zonePaid[z]=1;paid+=CL.zoneMen||4;score+=3000;\n  }\n  if(paid){men+=paid;flash=Math.max(flash,.5);SFX.wooo&&SFX.wooo();}\n  if(move&&!targets.some(t=>t.alive&&t.zone===slingK)){\n    for(let n=1;n<CL.slings.length;n++){\n      const z=(slingK+n)%CL.slings.length;\n      if(targets.some(t=>t.alive&&t.zone===z)){goSling(z);banner=2.2;break;}\n    }\n  }\n  if(paid)popText(SX,SY-56,'DISTRICT CLEARED!  +'+paid+' MEN','#7dff5a',24);\n  return !!paid;\n}\n";
const oldScan="function wobBatch(dt,count){\n  if(WOB_ACTIVE.length!==grid.length){\n    WOB_ACTIVE=grid.length<=65536?new Uint16Array(grid.length):new Uint32Array(grid.length);\n    WOB_MATERIAL=new Uint8Array(grid.length);WOB_LINKS=new Uint16Array(grid.length);\n  }\n  if(WOB_ROWS.length!==ROWS)WOB_ROWS=new Uint32Array(ROWS);\n  let occupied=0;\n  // A sparse wide building has large runs of empty cells. Skip all-zero\n  // four-byte words without copying the grid or changing row-major order.\n  // Recreate the view on level replacement, not on each simulation tick.\n  if(ArrayBuffer.isView(grid)&&grid.BYTES_PER_ELEMENT===1&&\n     !(grid.byteOffset&3)&&!(grid.byteLength&3)&&!(COLS&3)){\n    if(!WOB_GRID_WORDS||WOB_GRID_WORDS.buffer!==grid.buffer||\n       WOB_GRID_WORDS.byteOffset!==grid.byteOffset||WOB_GRID_WORDS.byteLength!==grid.byteLength)\n      WOB_GRID_WORDS=new Uint32Array(grid.buffer,grid.byteOffset,grid.byteLength/4);\n  }else WOB_GRID_WORDS=null;\n  const words=WOB_GRID_WORDS;\n  for(let y=0;y<ROWS-1;y++){\n    const row=y*COLS;\n    WOB_ROWS[y]=occupied;\n    for(let x=0;x<COLS;x++){\n      const i=row+x;\n      if(words&&!(x&3)&&!words[i>>>2]){x+=3;continue;}\n      const m=grid[i];if(!m)continue;\n      WOB_ACTIVE[occupied]=i;WOB_MATERIAL[occupied]=m;\n      // Four material nibbles in original +x,-x,+y,-y order.\n      WOB_LINKS[occupied++]=(x+1<COLS?grid[i+1]:0)|\n        ((x>0?grid[i-1]:0)<<4)|(grid[i+COLS]<<8)|((y>0?grid[i-COLS]:0)<<12);\n    }\n  }\n  WOB_ROWS[ROWS-1]=occupied;\n";
const newPaper=cut('function paperHit(x,y){','function kill(x,y,bvx,bvy){');
const newLinks=cut('function clearLinks(i){','function wobZero(i){');
const newZone=cut('function zoneAdvance(move=true){','function relayAdvance(){');
const newScan=cut('let wobSnapshot=', 'const WOB_K=')+cut('function wobBatch(dt,count){','  for(let m=1;m<MAT.length;m++)FD[m]');
let seed=0x5314aa;
function rnd(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed}
function makeGrid(p,l,cols){
  return new Function('COLS',
    'const ROWS=60,DX=[1,-1,0,0],DY=[0,0,1,-1],brk=new Uint8Array(COLS*ROWS),paper=new Uint16Array(COLS*ROWS);let paperTorn=false;const idx=(x,y)=>y*COLS+x,inb=(x,y)=>x>=0&&x<COLS&&y>=0&&y<ROWS;'+p+l+'return {paperHit,clearLinks,brk,paper,torn:()=>paperTorn};')(cols);
}
let links=0,papers=0;
const widths=[1,2,7,31,120,121,359,360];
for(const cols of widths){
  const a=makeGrid(oldPaper,oldLinks,cols),b=makeGrid(newPaper,newLinks,cols),size=cols*60;
  for(let i=0;i<size;i++){
    if(i%64===0)for(let k=0;k<size;k++)a.brk[k]=b.brk[k]=rnd()&255;
    a.clearLinks(i);b.clearLinks(i);
    assert.equal(Buffer.compare(a.brk,b.brk),0,'joint '+cols+' '+i);links++;
  }
  for(let y=-2;y<=61;y++)for(let x=-2;x<=cols+1;x++){
    a.paper.fill(0x1234);b.paper.fill(0x1234);a.paperHit(x,y);b.paperHit(x,y);
    assert.equal(Buffer.compare(Buffer.from(a.paper.buffer),Buffer.from(b.paper.buffer)),0,'paper '+cols+' '+x+' '+y);
    assert.equal(a.torn(),b.torn());papers++;
  }
}
function makeZone(src,s){
  const setup="const {CL,targets,zonePaid}=structuredClone(s);let {score,men,flash,banner,slingK}=s,SX=10,SY=20;const events=[],SFX={wooo(){events.push('paid')}};function goSling(z){slingK=z;SX=z*10;SY=z*20;events.push(['move',z]);}function popText(...args){events.push(args)}";
  return new Function('s',setup+src+'return (moves)=>{const results=moves.map(m=>zoneAdvance(m));return {results,zonePaid,score,men,flash,banner,slingK,events};};')(s);
}
let zones=0;
for(const n of [0,1,2,3,5,12,31,32,33,40])for(let k=0;k<256;k++){
  const s={CL:{slings:Array.from({length:n},()=>({})),zoneMen:k%2?4:7},targets:Array.from({length:rnd()%150},()=>({alive:!!(rnd()&1),zone:(rnd()%(n+3))-1})),zonePaid:Array.from({length:n},()=>rnd()%3===0?1:0),score:200,men:8,flash:k%2?.9:.2,banner:0,slingK:n?rnd()%n:0};
  if(k%4===0)s.targets.push({alive:true,zone:'0'},{alive:true,zone:NaN},{alive:true,zone:0.5});
  assert.deepEqual(makeZone(oldZone,s)([true,false,true]),makeZone(newZone,s)([true,false,true]),'zone '+n+' '+k);zones++;
}
// Execute the topology phase of the actual solver, including its reusable
// scratch arrays and word-view cache. The existing spring suite additionally
// compares the complete simulated physics state against its scalar solver.
function makeScan(src){
  const setup='let COLS,grid;const ROWS=60;let WOB_ACTIVE=new Uint16Array(0),WOB_MATERIAL=new Uint8Array(0),WOB_LINKS=new Uint16Array(0),WOB_ROWS=new Uint32Array(0),WOB_GRID_WORDS=null;';
  const tail='return {active:Array.from(WOB_ACTIVE.subarray(0,occupied)),mat:Array.from(WOB_MATERIAL.subarray(0,occupied)),links:Array.from(WOB_LINKS.subarray(0,occupied)),rows:Array.from(WOB_ROWS)};}return(g,cols)=>{grid=g;COLS=cols;return wobBatch(0,0)};';
  return new Function(setup+src+tail)();
}
const aScan=makeScan(oldScan),bScan=makeScan(newScan);
let scans=0;
for(const cols of widths)for(const offset of [0,1,4])for(let k=0;k<24;k++){
  const grid=new Uint8Array(new ArrayBuffer(cols*60+offset),offset,cols*60);
  for(let i=0;i<grid.length;i++)grid[i]=(rnd()%100<(k%4)*12)?1+rnd()%8:0;
  for(const i of [-1,-1,0,cols-1,grid.length-cols,grid.length-1]){
    if(i>=0)grid[i]=(grid[i]+1)%9;
    assert.deepEqual(aScan(grid,cols),bScan(grid,cols),'topology '+cols+' '+offset+' '+k+' '+i);scans++;
  }
}
console.log('WEB_DESTRUCTION_GRID_PASS links='+links+' paper='+papers+' zones='+zones+' topology='+scans);
