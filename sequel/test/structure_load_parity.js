// Compare the production browser and native integer structural solvers.
// The C executable's normal mode independently tests graph reachability,
// conservation, symmetry, local overload and maximum legal concentrations.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const {spawnSync}=require('node:child_process');
const solve=vm.runInNewContext(fs.readFileSync(path.join(__dirname,'../web/salvage.js'),'utf8')+'\nyardStructureSolve');
const executable=process.argv[2]||path.join(__dirname,'../dreamcast/build/structure_load_test');
const cases=[];
function intact(width,floors,mass=64,steel=0){
  return {width,floors,cells:Array.from({length:width*floors},()=>({fixed:1,mass,steel,
    column:[255,255,255,255],beam:[255,255],deck:[255,255]}))};
}
for(let width=1;width<=8;width++)for(let floors=1;floors<=16;floors++)for(let steel=0;steel<=1;steel++)
  cases.push(intact(width,floors,255,steel));

for(let side=0;side<2;side++)for(let different=0;different<2;different++){
  const t=intact(2,1),supported=t.cells[side],wing=t.cells[1-side];
  wing.column.fill(0);
  if(different){supported.mass=128;supported.beam.fill(64);wing.mass=16;}
  cases.push(t);
}
for(let corner=0;corner<4;corner++)for(let steel=0;steel<=1;steel++){
  const t=intact(1,1,64,steel);t.cells[0].column[corner]=0;cases.push(t);
}
const concentrated=intact(8,16,255);
for(let i=0;i<8;i++)concentrated.cells[i].column.fill(0);
concentrated.cells[0].column[0]=255;cases.push(concentrated);
const disconnected=intact(8,16,255);
for(let i=0;i<8;i++)disconnected.cells[i].fixed=0;
cases.push(disconnected);

let seed=0xd37b58a1;
function random(){seed^=seed<<13;seed^=seed>>>17;seed^=seed<<5;return seed>>>0;}
function strength(){const n=random();return (n&3)?1+(n>>>8)%255:0;}
for(let test=0;test<4096;test++){
  const width=1+random()%8,floors=1+random()%16,cells=[];
  for(let k=0;k<width*floors;k++)cells.push({fixed:(random()&7)?1:0,mass:random()&255,steel:random()&1,
    column:Array.from({length:4},strength),beam:Array.from({length:2},strength),deck:Array.from({length:2},strength)});
  cases.push({width,floors,cells});
}
const input=cases.map(t=>t.width+' '+t.floors+'\n'+t.cells.map(c=>
  [c.fixed,c.mass,c.steel,...c.column,...c.beam,...c.deck].join(' ')).join('\n')).join('\n')+'\n';
const native=spawnSync(executable,['--vectors'],{input,encoding:'utf8',maxBuffer:64*1024*1024});
assert.equal(native.status,0,native.error?.message||native.stderr);
const lines=native.stdout.trim().split('\n');assert.equal(lines.length,cases.length);
let cells=0;
for(let i=0;i<cases.length;i++){
  const t=cases[i];assert.equal(lines[i],JSON.stringify(solve(t.width,t.floors,t.cells)),
    `Native/browser structural result differs in case ${i} (${t.width} x ${t.floors})`);
  cells+=t.cells.length;
}
console.log(`STRUCTURE_LOAD_PARITY_PASS cases=${cases.length} cells=${cells}`);
