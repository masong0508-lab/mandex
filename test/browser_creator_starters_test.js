/* Browser level creator features: 106 validated starter buildings, reversible
 * world edits on touch/desktop, a bounded history, and correct save identity. */
'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert');
const html=fs.readFileSync(path.join(__dirname,'../web/index.html'),'utf8');
function fragment(a,b){const i=html.indexOf(a),j=html.indexOf(b,i+a.length);
  assert(i>=0&&j>i,'Missing production fragment '+a);return html.slice(i,j)}
const codecs=fragment('function encodeCells(','function encodeSharedLevel(');
const editor=fragment('function eState(){','function eCell(');
const create=new Function(`
 const ROWS=60,EMIN=28;let COLS=120,notice='';
 const toast=(k,title,detail)=>{notice=title};
 let starterPage=0;const buttons=[];
 const panel=()=>{},txt=()=>{},btn=(x,y,w,h,label,action)=>buttons.push({label,action});
 const E={g:new Uint8Array(7200),t:[],men:5,mat:1,undo:[],redo:[],
          starters:false,id:3,name:'Old Design',drag:null};
 ${codecs}
 ${editor}
 return {E,eState,eSnap,eUndo,eRedo,eAdjustMen,eStarterPattern,eApplyStarter,validateSharedLevel,E_STARTERS,
          encodeCells,drawStarterMenu,buttons,get starterPage(){return starterPage},get notice(){return notice}};
`)();
const old=create.E;
old.g[30*120+40]=2;
old.t=[[60,31]];old.id=3;old.name='Old Design';old.men=4;
const previous=old.g.slice();
const patterns=new Set();
for(let kind=0;kind<3;kind++){
  const a=create.eStarterPattern(kind),b=create.eStarterPattern(kind);
  assert.strictEqual(a.grid.length,120*60,'fixed creator dimensions');
  assert.deepStrictEqual(a.level,b.level,'starter layout must be deterministic');
  assert.strictEqual(a.level.t.length>=2,true,'starter has viable landlords');
  assert.strictEqual(a.level.m,6,'starter includes reasonable shot allowance');
  assert.deepStrictEqual(create.validateSharedLevel(a.level),a.level,
    'starter can be shared and played with existing codec');
  for(let y=0;y<60;y++)for(let x=0;x<28;x++)
    assert.strictEqual(a.grid[y*120+x],0,'sling area remains open');
  patterns.add(JSON.stringify(a.level.c));
}
assert.strictEqual(patterns.size,3,'starter designs are distinct');
assert.strictEqual(create.E_STARTERS.length,106);
const expanded=new Set();
for(let id=18;id<106;id++){
  const a=create.eStarterPattern(id),b=create.eStarterPattern(id);
  assert.deepStrictEqual(a.level,b.level);
  assert.deepStrictEqual(create.validateSharedLevel(a.level),a.level);
  for(const [x,y] of a.level.t){
    assert(a.grid[y*120+x]>0,'tenant has a real platform');
    for(let j=1;j<=5;j++)assert(!a.grid[(y-j)*120+x],'tenant clearance');
  }
  const key=JSON.stringify(a.level.c);assert(!expanded.has(key),'unique expansion geometry');expanded.add(key);
}
assert.strictEqual(expanded.size,88);
// Freeze every previous blueprint record and check new structural support.
let legacyHash=2166136261;
const allPatterns=new Set(),lim=[0,6,9,14,2,2,16,8,8];
let newTargets=0,newCells=0;
for(let id=0;id<create.E_STARTERS.length;id++){
  const p=create.eStarterPattern(id),key=JSON.stringify(p.level.c);
  assert(!allPatterns.has(key),'distinct blueprint '+id);allPatterns.add(key);
  if(id<90){
    const value=JSON.stringify(p.level);
    for(let i=0;i<value.length;i++)legacyHash=Math.imul(legacyHash^value.charCodeAt(i),16777619)>>>0;
    continue;
  }
  const g=p.grid,h=new Uint8Array(g.length).fill(255),q=[];
  for(let i=7080;i<7200;i++)if(g[i]){h[i]=0;q.push(i)}
  for(let k=0;k<q.length;k++){
    const i=q[k],x=i%120;
    for(const [d,inside,up] of [[1,x<119,false],[-1,x>0,false],[120,i<7080,false],[-120,i>=120,true]]){
      if(!inside)continue;const n=i+d,m=g[n],v=up?0:h[i]+1;
      if(m&&v<h[n]&&v<=lim[m]){h[n]=v;q.push(n)}
    }
  }
  for(let i=0;i<g.length;i++){
    if(g[i]){assert(h[i]!==255,'unsupported material '+id+':'+i);newCells++}
    if(i%120<28)assert(!g[i],'sling space '+id);
  }
  newTargets+=p.level.t.length;
}
assert.strictEqual(legacyHash,592216866);
assert.strictEqual(allPatterns.size,106);
assert.strictEqual(newTargets,92);
assert.strictEqual(newCells,11876);
for(let page=0;page<18;page++){
  create.buttons.length=0;create.drawStarterMenu(0,0,240,270);
  assert.strictEqual(create.starterPage,page);
  assert.deepStrictEqual(create.buttons.slice(0,-3).map(b=>b.label),create.E_STARTERS.slice(page*6,page*6+6));
  create.buttons.find(b=>b.label==='NEXT >').action();
}
assert.strictEqual(create.starterPage,0,'last page wraps to first');
create.buttons.length=0;create.drawStarterMenu(0,0,240,270);
create.buttons.find(b=>b.label==='< PREV').action();
assert.strictEqual(create.starterPage,17);
create.buttons.length=0;create.drawStarterMenu(0,0,240,270);
create.buttons.find(b=>b.label===create.E_STARTERS[105]).action();
assert.strictEqual(old.name,create.E_STARTERS[105]);
assert.strictEqual(old.id,-1);
create.eUndo();assert.deepStrictEqual(old.g,previous);assert.strictEqual(old.id,3);
create.eApplyStarter(0);
assert.strictEqual(old.id,-1,'starter creates new level rather than overwriting loaded project');
assert.strictEqual(old.name,'THREE-STOREY TOWER','starter name appears in editor');
assert.strictEqual(old.undo.length,1,'starter is one reversible action');
const selected=old.g.slice(),name=old.name;
create.eUndo();
assert.deepStrictEqual(old.g,previous,'undo restores whole previous world');
assert.strictEqual(old.id,3,'undo restores previous custom level save ID');
assert.strictEqual(old.name,'Old Design','undo restores previous name');
assert.strictEqual(old.men,4,'undo restores previous man count');
assert.deepStrictEqual(old.t,[[60,31]],'undo restores landlord positions');
create.eRedo();
assert.deepStrictEqual(old.g,selected,'redo restores new starter world');
assert.strictEqual(old.name,name,'redo restores starter name');
assert.strictEqual(old.id,-1,'redo cannot overwrite prior saved level');
create.eUndo();
create.eSnap();old.g[40*120+40]=3;
assert.strictEqual(old.redo.length,0,'new edit invalidates redo history');
create.eRedo();
assert.strictEqual(old.g[40*120+40],3,'redo cannot replay stale branch');
for(let i=0;i<60;i++){create.eSnap();old.g[45*120+40]=i%8}
assert(old.undo.length<=24,'undo snapshots stay within memory cap');
old.men=5;
assert.strictEqual(create.eAdjustMen(-1),true,'changing character count records an edit');
assert.strictEqual(old.men,4);
create.eUndo();assert.strictEqual(old.men,5,'Undo restores character count');
create.eRedo();assert.strictEqual(old.men,4,'Redo reapplies character count');
old.men=1;let history=old.undo.length;
assert.strictEqual(create.eAdjustMen(-1),false,'minimum is an unchanged edit');
assert.strictEqual(old.undo.length,history,'minimum must not consume an undo state');
old.men=12;history=old.undo.length;
assert.strictEqual(create.eAdjustMen(1),false,'maximum is an unchanged edit');
assert.strictEqual(old.undo.length,history,'maximum must not consume an undo state');
assert(html.includes("['MEN -',()=>eAdjustMen(-1)]") &&
       html.includes("['MEN +',()=>eAdjustMen(1)]") &&
       html.includes("btn(x,y2,26,24,'-',()=>eAdjustMen(-1)") &&
       html.includes("btn(x+98,y2,26,24,'+',()=>eAdjustMen(1)"),
       'desktop and portrait count controls use the reversible helper');
assert.strictEqual(create.eStarterPattern(1).level.n,'BREAKAWAY BRIDGE');
assert.strictEqual(create.eStarterPattern(2).level.n,'FACTORY WORKSHOP');
assert(html.includes("'STARTER BUILDS'")&&html.includes("'STARTERS'")&&
       html.includes("'REDO',eRedo"),'desktop and mobile expose feature buttons');
assert(html.includes("if(E.starters)return;"),'starter overlay blocks accidental edits');
const a=html.indexOf('<script>'),b=html.indexOf('</script>',a);
new Function(html.slice(a+8,b));
console.log('BROWSER_STARTERS_PASS original=18 expansion=88 supported_new=16 pages=18 undo_redo=1 saved_id=1 memory_cap=24 mobile=1 men_undo=1 syntax=1');
