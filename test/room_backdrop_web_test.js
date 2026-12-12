/* Extract the production browser room-support functions and exercise
 * real logic on a synthetic structure; no mocked replacement algorithm. */
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const source=fs.readFileSync(require('path').join(__dirname,'../web/index.html'),'utf8');
const start=source.indexOf('function roomFrameSupport(r){');
const end=source.indexOf('function kill(x,y,bvx,bvy)',start);
assert(start>=0&&end>start,'room-support functions missing');
const program=`
const COLS=30,ROWS=18,grid=new Uint8Array(COLS*ROWS);
const paper=new Uint16Array(COLS*ROWS),interiors=[{x:7,y:4,w:12,h:8}];
let paperFrameInit=[],paperDirty=false;
const idx=(x,y)=>y*COLS+x,inb=(x,y)=>x>=0&&y>=0&&x<COLS&&y<ROWS;
`+source.slice(start,end)+`
const r=interiors[0];for(let x=r.x;x<r.x+r.w;x++){grid[idx(x,r.y-1)]=1;grid[idx(x,r.y+r.h)]=1}
for(let y=r.y;y<r.y+r.h;y++){grid[idx(r.x-1,y)]=1;grid[idx(r.x+r.w,y)]=1}
for(let y=r.y;y<r.y+r.h;y++)for(let x=r.x;x<r.x+r.w;x++)paper[idx(x,y)]=1;
paperFrameInit=interiors.map(roomFrameSupport);
const original=paperFrameInit[0];if(original<10)throw Error('missing frame');
paperDirty=true;paperRoomUpdate();
if(!paper[idx(13,8)])throw Error('intact room lost wallpaper');
paperHit(13,8);if(paper[idx(13,8)])throw Error('direct impact failed to tear wallpaper');
paper.fill(1);let removed=0;
for(let x=r.x;x<r.x+r.w&&removed<original/4;x++){
  if(grid[idx(x,r.y-1)]){grid[idx(x,r.y-1)]=0;removed++}
}
paperDirty=true;paperRoomUpdate();
if(!paper[idx(13,8)]||paperFrameInit[0]!==original)throw Error('minor damage destroyed room');
grid.fill(0);paperDirty=true;paperRoomUpdate();
if(paperFrameInit[0]!==0)throw Error('unsupported browser room did not collapse');
for(let y=r.y;y<r.y+r.h;y++)for(let x=r.x;x<r.x+r.w;x++)
  if(paper[idx(x,y)])throw Error('floating browser wallpaper remained');
// Exact uncapped and capped counts, including partially off-map rooms.
let seed=0x9d8fe45;
function random(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed>>>8}
for(let k=0;k<512;k++){
  const r={x:random()%40-5,y:random()%24-3,w:1+random()%36,h:1+random()%22};
  for(let i=0;i<grid.length;i++)grid[i]=random()%100<[10,40,60,95][k%4]?1:0;
  let full=0;
  for(let x=r.x;x<r.x+r.w;x++){
    if(inb(x,r.y-1)&&grid[idx(x,r.y-1)])++full;
    if(inb(x,r.y+r.h)&&grid[idx(x,r.y+r.h)])++full;
  }
  for(let y=r.y;y<r.y+r.h;y++){
    if(inb(r.x-1,y)&&grid[idx(r.x-1,y)])++full;
    if(inb(r.x+r.w,y)&&grid[idx(r.x+r.w,y)])++full;
  }
  const limit=Math.floor(4*(r.w+r.h)/5)+1;
  if(roomFrameSupport(r)!==full||roomFrameSupportLimit(r,limit)!==Math.min(full,limit))
    throw Error('room support cap mismatch '+k);
}
// A detached room may extend past either edge of a custom map. Verify
// the exact row footprint and untouched cells, including overlaps.
for(let k=0;k<256;k++){
  grid.fill(0);paper.fill(17);interiors.length=0;
  for(let j=0;j<5;j++)interiors.push({
    x:random()%46-8,y:random()%34-8,w:1+random()%35,h:1+random()%24
  });
  const expected=paper.slice();
  for(const r of interiors)for(let y=r.y;y<r.y+r.h;y++)for(let x=r.x;x<r.x+r.w;x++)
    if(inb(x,y))expected[idx(x,y)]=0;
  paperFrameInit=interiors.map(()=>20);paperDirty=true;paperRoomUpdate();
  if(paperDirty||paperFrameInit.some(n=>n!==0))throw Error('row clear bookkeeping mismatch '+k);
  for(let i=0;i<paper.length;i++)if(paper[i]!==expected[i])throw Error('row clear footprint mismatch '+k);
}
'web room backdrop: impacts, partial damage and collapse passed; 512 capped count cases and 256 clipped clear worlds passed';
`;
const result=vm.runInNewContext(program,{});
assert(/passed/.test(result));
console.log(result);
