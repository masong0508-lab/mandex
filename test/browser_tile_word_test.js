/* Compare the actual browser tile painter to a frozen scalar reference.
   Include odd-width custom maps, shifted byte views, damage, cracks,
   wobble, live mutations and a fresh grid on each level transition. */
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function cut(a,b){const i=html.indexOf(a),j=html.indexOf(b,i+a.length);assert(i>=0&&j>i,'production source missing '+a);return html.slice(i,j)}
const helper=cut('let standingWordGrid=null,standingWords=null;','function draw(){');
const optimized=cut('  const tileWords=standingTileWords(grid);','  /* At high zoom, most collapsed rubble');
const reference=String.raw`  for(let y=cy0;y<cy1;y++)for(let x=cx0;x<cx1;x++){const i=idx(x,y),m=grid[i];if(!m)continue;const r=hp[i]/MAT[m].hp;let px=x*V,py=y*V;
    if(wobOn){px=Math.round(px+ox[i]*V);py=Math.round(py+oy[i]*V)}   // swaying with the wobble
    ctx.drawImage(SPR[m][hsh(x,y)&3][r>.66?0:r>.33?1:2],px,py,V,V);
    if(brk[i]){ctx.fillStyle=m===GLASS?'rgba(255,255,255,.95)':'rgba(15,8,4,.8)';const b=brk[i];   // snapped joints show as cracks
      if(b&1)ctx.fillRect(px+6,py+1,2,3);if(b&2)ctx.fillRect(px,py+4,2,3);if(b&4)ctx.fillRect(px+3,py+6,4,2);if(b&8)ctx.fillRect(px+1,py,4,2)}}`;
const env=String.raw`
const V=8,GLASS=4,ROWS=60;
const MAT=Array.from({length:9},(_,i)=>({hp:10+i*12}));
const SPR=Array.from({length:9},(_,m)=>Array.from({length:4},(_,v)=>Array.from({length:3},(_,d)=>m*100+v*10+d)));
const hsh=(x,y)=>Math.imul(x,1234567)^Math.imul(y,9876543);
let COLS,grid,hp,brk,ox,oy,wobOn,trace;
const idx=(x,y)=>y*COLS+x;
const ctx={fillStyle:'',drawImage(...a){trace.push(['tile',...a])},fillRect(...a){trace.push(['crack',this.fillStyle,...a])}};
function run(g,cols,x0,x1,y0,y1,wob){
  COLS=cols;grid=g;wobOn=wob;trace=[];
  hp=Float32Array.from(g,(m,i)=>MAT[m].hp*[1,.5,.12][i%3]);
  brk=Uint8Array.from(g,(m,i)=>m?i%16:0);
  ox=Float32Array.from(g,(m,i)=>m?(i%11-5)*.55:0);
  oy=Float32Array.from(g,(m,i)=>m?(i%7-3)*.68:0);
  if(wob){
    wobBatch(0,0);
    if(g.byteOffset===0)assert(wobMatches(new Uint32Array(g.buffer)));
  }
  paint(x0,x1,y0,y1);return trace;
}
`;
const topology=cut('let WOB_ACTIVE=', 'const WOB_K=')+cut('function wobBatch(dt,count){','  for(let m=1;m<MAT.length;m++)FD[m]')+'}';
function build(src){return new Function('assert',env+topology+helper+'\nfunction paint(cx0,cx1,cy0,cy1){'+src+'\n}\nreturn {run,view:standingTileWords};')(assert)}
const before=build(reference),after=build(optimized);
let seed=483;
function rnd(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed}
let cases=0;
for(const cols of [7,31,120,121,180,359,360])for(const offset of [0,1,4])for(const density of [0,1,10,25,50,90,100]){
  const g=new Uint8Array(new ArrayBuffer(cols*60+offset),offset,cols*60);
  for(let i=0;i<g.length;i++)g[i]=rnd()%100<density?1+rnd()%8:0;
  const view=after.view(g);
  assert.equal(!!view,offset!==1);
  if(view){assert.equal(view.buffer,g.buffer);assert.equal(view.byteOffset,g.byteOffset);assert.strictEqual(after.view(g),view);}
  for(let k=0;k<40;k++){
    const x0=rnd()%cols,x1=x0+1+rnd()%(cols-x0),y0=rnd()%60,y1=y0+1+rnd()%(60-y0);
    assert.deepEqual(after.run(g,cols,x0,x1,y0,y1,!!(k&1)),before.run(g,cols,x0,x1,y0,y1,!!(k&1)),'tile/crack order or visibility changed');
    const i=rnd()%g.length;g[i]=g[i]?0:8;cases++;
  }
}
assert.equal(after.view(new Proxy(new Uint8Array(120),{})),null);
const stage=new Function('CL',cut('function activeStageName(){','function drawHUD(){')+'return activeStageName();');
assert.equal(stage({name:'Relay mission',stageName:'Active sector'}),'Active sector');
assert.equal(stage({name:'Custom stage'}),'Custom stage');
assert(html.includes('stageName:layout.name'),'relay load keeps active sector name');
assert(html.includes('WEB_UI.toolPicker!==webDrawPicker')&&html.includes('webDrawPicker=WEB_UI.toolPicker'),'picker open and close invalidate the render deadline');
console.log('WEB_TILE_WORD_PASS cases='+cases+' mutation=1 zero_copy=1 stage_labels=1 picker_repaint=1');
