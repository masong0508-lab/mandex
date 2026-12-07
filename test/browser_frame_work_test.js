/* Exercise production spring forces and the cloud submission stage in Node.
 * The live Canvas oracle is separate so these checks need no browser install. */
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const {performance} = require('node:perf_hooks');
const html = fs.readFileSync(path.join(__dirname, '../web/index.html'), 'utf8');
const args = process.argv.slice(2);
const mode = args.find(arg => arg === '--spring' || arg === '--cloud');
const benchmark = args.includes('--benchmark');
for (const arg of args) assert(['--spring', '--cloud', '--benchmark'].includes(arg), 'unknown argument ' + arg);

function cut(start, stop) {
  const a = html.indexOf(start), b = html.indexOf(stop, a + start.length);
  assert(a >= 0 && b > a, 'production source missing ' + start);
  return html.slice(a, b);
}

const noop = () => {};
const gradient = () => ({addColorStop: noop});
const context2d = new Proxy({createLinearGradient: gradient, createRadialGradient: gradient}, {
  get(target, key) { return target[key] ?? noop; }
});
function canvas() {
  return {width: 960, height: 540, style: {}, getContext: () => context2d, addEventListener: noop};
}
const platform = {
  assert, console, performance, setInterval: noop, requestAnimationFrame: noop,
  addEventListener: noop, document: {addEventListener: noop, getElementById: canvas, createElement: canvas}
};
platform.window = platform;
const game = vm.createContext(platform);
vm.runInContext(cut('<script>', '</script>').slice(8), game, {filename: 'web/index.html'});

// Frozen from web/index.html at 7ed3034. The force loop is independent of
// the code under test. Effects and material thresholds use production code.
const BASELINE = String.raw`
let WOB_ACTIVE=new Uint32Array(0);
const WOB_NEIGHBORS=[0,0,0,0];
function wobStep(dt){
  for(let m=1;m<MAT.length;m++)FD[m]=Math.max(0,1-MAT[m].damp*dt);
  if(WOB_ACTIVE.length!==grid.length)WOB_ACTIVE=new Uint32Array(grid.length);
  const NB=WOB_NEIGHBORS;let occupied=0;
  for(let y=0;y<ROWS-1;y++){const lean=LEANK*(ROWS-1-y);
    for(let x=0;x<COLS;x++){const i=y*COLS+x,m=grid[i];if(!m)continue;
      WOB_ACTIVE[occupied++]=i;
      const bk=brk[i],Ki=MAT[m].K;let ax=0,ay=0;
      NB[0]=x+1<COLS?i+1:-1;NB[1]=x>0?i-1:-1;NB[2]=i+COLS;NB[3]=y>0?i-COLS:-1;
      for(let d=0;d<4;d++){const j=NB[d];if(j<0||((bk>>d)&1))continue;const mj=grid[j];if(!mj)continue;
        const Kj=MAT[mj].K,K=Ki<Kj?Ki:Kj;
        ax+=K*clamp(ox[j]-ox[i],-2,2);ay+=K*clamp(oy[j]-oy[i],-2,2)}
      const a=INVD[m],f=FD[m];
      ovx[i]=clamp((ovx[i]+(ax*a+(lean-HOMEK)*ox[i])*dt)*f,-WOB_VMAX,WOB_VMAX);
      ovy[i]=clamp((ovy[i]+(ay*a-HOMEK*oy[i])*dt)*f,-WOB_VMAX,WOB_VMAX)}}
  let maxv=0,maxo=0;
  for(let k=0;k<occupied;k++){const i=WOB_ACTIVE[k];
    ox[i]=clamp(ox[i]+ovx[i]*dt,-WOB_OMAX,WOB_OMAX);oy[i]=clamp(oy[i]+ovy[i]*dt,-WOB_OMAX,WOB_OMAX);
    const sv=Math.abs(ovx[i])+Math.abs(ovy[i]),so=Math.abs(ox[i])+Math.abs(oy[i]);if(sv>maxv)maxv=sv;if(so>maxo)maxo=so}
  for(let k=0;k<occupied;k++){const i=WOB_ACTIVE[k],m=grid[i];if(!m)continue;
    const x=i%COLS,y=(i/COLS)|0;
    for(let d=0;d<3;d+=2){const j=d===0?(x+1<COLS?i+1:-1):i+COLS;if(j<0||((brk[i]>>d)&1))continue;const mj=grid[j];if(!mj)continue;
      const s=Math.abs(ox[j]-ox[i])+Math.abs(oy[j]-oy[i]);
      if(s>WOB_MIN_JOINT&&s>jointBreakLimit(i,j,m,mj)){brk[i]|=1<<d;brk[j]|=1<<(d^1);needSupport=true;if(crackEv<4){crackEv++;crackFx(x,y,m,d)}}}}
  if(maxv<.6&&maxo<.03){if(++wobQuiet>20){ox.fill(0);oy.fill(0);ovx.fill(0);ovy.fill(0);wobOn=false;wobQuiet=0}}else wobQuiet=0}
`;

const springSource = cut('let WOB_ACTIVE=', '// sand: no cohesion');
const environment = [
  cut('const MAT=[null,', 'const WOOD='),
  cut('const WOB_STEPS=', 'function clearLinks('),
  cut('function shade(', 'function paintCell('),
  cut('function chip(', 'function spark('),
  cut('function lordShock(', '// ---------- MOBILE TNT'),
  cut('const FD=new Float32Array', 'let WOB_ACTIVE=')
].join('\n');

const springHarness = String.raw`
const ROWS = 60, V = 8, GLASS = 4, state = 'play';
const MOBILE = ['walker', 'bat', 'thrower', 'boss', 'shield', 'sprinter', 'healer'];
const clamp = (v, low, high) => v < low ? low : v > high ? high : v;
let COLS, grid, hp, brk, ox, oy, ovx, ovy;
let needSupport, wobOn, wobQuiet, crackEv, targets, events, rngCalls, seed, tracing, parts;
const SFX = {crack() { if (tracing) events.push(['crack']); }};
const fxLimit = () => 1400, fxAdmissionCount = () => parts;
function P(p) {
  parts++;
  if (tracing) events.push(['particle', p]);
}
function rnd() {
  seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
  rngCalls++;
  if (tracing) events.push(['rng', seed]);
  return seed / 4294967296;
}
function reset(scene, strength, key, trace) {
  COLS = scene.width;
  grid = scene.grid.slice();
  if (!hp || hp.length !== grid.length) {
    hp = new Float32Array(grid.length);
    brk = new Uint8Array(grid.length);
    ox = new Float32Array(grid.length);
    oy = new Float32Array(grid.length);
    ovx = new Float32Array(grid.length);
    ovy = new Float32Array(grid.length);
  }
  hp.set(scene.hp); brk.set(scene.brk);
  ox.fill(0); oy.fill(0); ovx.fill(0); ovy.fill(0);
  needSupport = false; wobOn = true; wobQuiet = 0; crackEv = 0;
  events = []; parts = 0; tracing = false; rngCalls = 0; seed = key;
  targets = [{x: V * 3, y: V * 3, alive: true, kind: 'walker'},
             {x: V * (COLS - 4), y: V * (ROWS - 3), alive: true, kind: 'boss'}];
  if (strength) {
    for (let i = 0; i < grid.length - COLS; i++) if (grid[i] && rnd() < .64) {
      hp[i] *= [1, .5, .25, .1][(rnd() * 4) | 0];
      ox[i] = (rnd() - .5) * strength;
      oy[i] = (rnd() - .5) * strength;
      ovx[i] = (rnd() - .5) * strength * 90;
      ovy[i] = (rnd() - .5) * strength * 90;
      if (rnd() < .06) brk[i] |= 1 + ((rnd() * 15) | 0);
    }
  }
  seed = key; rngCalls = 0; tracing = trace;
}
function run(dt, count = 1) {
  for (let i = 0; i < count; i++) {
    crackEv = 0;
    wobStep(dt);
  }
}
function runBatch(dt,count){
  crackEv=0;
  if(typeof wobBatch==='function')wobBatch(dt,count);
  else for(let i=0;i<count;i++)wobStep(dt);
}
function changeCell(i,material){
  grid[i]=material;hp[i]=material?MAT[material].hp:0;
  brk[i]=0;ox[i]=oy[i]=ovx[i]=ovy[i]=0;
}
function countGridReads(work){
  grid=new Proxy(grid,{get(target,key){
    if(typeof key==='string'&&Number.isInteger(+key))work.reads++;
    return target[key];
  }});
}
function snapshot() {
  return {
    lattice: [ox, oy, ovx, ovy, brk].map(a => Buffer.from(a.buffer.slice(0))),
    needSupport, wobOn, wobQuiet, crackEv, targets: targets.map(t => ({...t})),
    rngCalls, seed, events: events.splice(0)
  };
}
function countOffsetReads(work) {
  const wrap = ar => new Proxy(ar, {
    get(target, key) {
      if (typeof key === 'string' && Number.isInteger(+key)) work.offsetReads++;
      const value = target[key];
      return typeof value === 'function' ? value.bind(target) : value;
    }
  });
  ox = wrap(ox); oy = wrap(oy);
}
function groundOffset(x,dx,dy){
  const i=grid.length-COLS+x;ox[i]=dx;oy[i]=dy;
}
return {reset, run, runBatch, changeCell, countGridReads, snapshot, countOffsetReads, groundOffset};
`;

function makeSpring(source, neighborScratch) {
  if (neighborScratch) {
    source = source.replace(/const WOB_NEIGHBORS\s*=\s*\[0,\s*0,\s*0,\s*0\];/,
      'const WOB_NEIGHBORS = neighborScratch;');
  }
  return new Function('neighborScratch', environment + source + springHarness)(neighborScratch);
}

function synthetic(width, filled) {
  const rows = 60, n = width * rows;
  const grid = new Uint8Array(n), hp = new Float32Array(n), brk = new Uint8Array(n);
  const fullHP = [0, 20, 40, 85, 5, 8, 150, 60, 12];
  for (let y = 0; filled && y < rows; y++) {
    for (let x = 0; x < width; x++) {
      // Connected patches straddle the sides, top and immovable ground.
      // The four-cell band at x=60 exercises axes besides the world edges.
      if (x >= 10 && x < width - 10 && (x < 60 || x > 63) && y > 9 && y < rows - 10) continue;
      const i = y * width + x;
      const m = grid[i] = 1 + (x + 3 * y) % 8;
      hp[i] = fullHP[m] * [1, .5, .25, .125][(x + y) % 4];
      if ((x + y * 5) % 11 === 0) brk[i] = 1 << ((x + y) % 4);
    }
  }
  return {name: (filled ? 'boundary/slab ' : 'empty ') + width, width, grid, hp, brk};
}

function neighborWork(source, scene) {
  const work = {reads: 0, writes: 0, offsetReads: 0};
  const scratch = new Proxy([0, 0, 0, 0], {
    get(target, key) { work.reads++; return target[key]; },
    set(target, key, value) { work.writes++; target[key] = value; return true; }
  });
  const sim = makeSpring(source, scratch);
  sim.reset(scene, .2, 0xc029d1, false);
  sim.countOffsetReads(work);
  sim.run(1 / 180, 3);
  return work;
}

function median(samples) {
  return samples.sort((a, b) => a - b)[samples.length >> 1];
}

function pairedBenchmark(reference, current, authored) {
  for (const scene of authored) {
    for (const strength of [.01, .25]) {
      function sample(sim) {
        let measuredMs = 0;
        for (let i = 0; i < 10; i++) {
          sim.reset(scene, strength, 0x11ac5 + i, false);
          const start = performance.now();
          for(let frame=0;frame<8;++frame)sim.runBatch(1/180,3);
          measuredMs += performance.now() - start;
        }
        return measuredMs * 1000 / 240;
      }
      for (let i = 0; i < 5; i++) { sample(reference); sample(current); }
      const old = [], next = [];
      for (let i = 0; i < 9; i++) {
        if (i % 2) { next.push(sample(current)); old.push(sample(reference)); }
        else { old.push(sample(reference)); next.push(sample(current)); }
      }
      console.log('BROWSER_SPRING_HOST_AB ' + JSON.stringify({
        level: scene.name, columns: scene.width, strength,
        baselineUs: +median(old).toFixed(2), productionUs: +median(next).toFixed(2)
      }));
    }
  }
}

function springTest() {
  const authored = vm.runInContext(
    '[0,39,19,59,1109,1110,1133,1205].map(id=>{load(id);return {name:CL.name,width:COLS,grid,hp,brk}})',
    game);
  const scene120 = synthetic(120, true), scene360 = synthetic(360, true);
  const scenes = [...authored, scene120, scene360, synthetic(120, false)];
  const reference = makeSpring(BASELINE), current = makeSpring(springSource);
  let checks = 0, bytes = 0, cracks = 0, quietTransitions = 0, maxRng = 0;
  for (const scene of scenes) for (const strength of [0, .04, .25, 1.4]) {
    for (const dt of [1 / 180, 1 / 300]) {
      for (const sim of [reference, current]) sim.reset(scene, strength, 0xc029d1, true);
      for (let tick = 0; tick < 24; tick++) {
        reference.run(dt);
        current.run(dt);
        const expected = reference.snapshot(), actual = current.snapshot();
        assert.deepEqual(actual, expected, [scene.name, strength, dt, tick].join(' / '));
        checks++;
        bytes += expected.lattice.reduce((n, a) => n + a.byteLength, 0);
        cracks += expected.crackEv;
        maxRng = Math.max(maxRng, expected.rngCalls);
        if (!expected.wobOn) quietTransitions++;
      }
    }
  }
  assert(cracks > 0 && quietTransitions > 0 && maxRng > 0, 'fixtures must exercise fractures, RNG and quiet clearing');
  // The ground row is not integrated, but its offsets still affect links.
  // Compare cold and stressed ground fixtures to the independent solver.
  let groundChecks=0;
  for(const scene of [scene120,scene360])for(const strength of [0,.01,.04])
    for(const [x,dx,dy] of [[0,0,0],[1,.7,0],[3,0,1.2],[scene.width-1,-1.1,.8]]){
      for(const sim of [reference,current]){
        sim.reset(scene,strength,0xc029d1,true);
        sim.groundOffset(x,dx,dy);
      }
      for(let tick=0;tick<8;tick++){
        reference.run(1/180);current.run(1/180);
        assert.deepEqual(current.snapshot(),reference.snapshot(),'ground boundary fracture parity');
        groundChecks++;
      }
    }
  console.log('WEB_QUIET_FRACTURE_GROUND_PASS '+groundChecks);
  let batches=0;
  for(const scene of [scene120,scene360,synthetic(120,false)])for(const strength of [0,.04,1.4]){
    for(const sim of [reference,current])sim.reset(scene,strength,0x77b41,true);
    for(let tick=0;tick<16;tick++){
      // Topology changes between frames: clear a cell, replace a material,
      // and introduce a new connected cell. The next batch must rebuild.
      if(tick%4===0){
        const i=scene.width*(10+tick)+(tick*17)%scene.width;
        for(const sim of [reference,current])sim.changeCell(i,tick&4?0:4);
      }
      const n=1+tick%4;
      reference.runBatch(1/180,n);current.runBatch(1/180,n);
      assert.deepEqual(current.snapshot(),reference.snapshot(),'batched spring state '+[scene.name,strength,tick,n]);
      batches++;
    }
  }
  const workOld={reads:0},workNew={reads:0};
  for(const [sim,work] of [[reference,workOld],[current,workNew]]){
    sim.reset(scene360,.25,0x5512,false);
    sim.countGridReads(work);sim.runBatch(1/180,3);
  }
  assert(workNew.reads<workOld.reads,'batched topology must reduce grid lookups');
  console.log('WEB_SPRING_BATCH_PASS batches='+batches+' grid_reads='+workOld.reads+'->'+workNew.reads);
  // Test the actual zero-copy word view on sparse/unaligned arrays,
  // and across replacement backing buffers of the same length.
  const replace=makeSpring(springSource),bytewise=makeSpring(BASELINE);
  let replacements=0;
  for(const width of [120,360,360,120,7,31,121,359]){
    const scene=synthetic(width,true);
    for(let n=0;n<2;++n){
      for(const sim of [replace,bytewise])sim.reset(scene,.3,0xa921+n,true);
      replace.runBatch(1/180,3);bytewise.runBatch(1/180,3);
      assert.deepEqual(replace.snapshot(),bytewise.snapshot(),'word scan replacement '+width);
      replacements++;
    }
  }
  console.log('WEB_SPRING_WORD_VIEW_PASS replacements='+replacements);

  const was = neighborWork(BASELINE, scene360), now = neighborWork(springSource, scene360);
  const occupied = scene360.grid.slice(0, -scene360.width).filter(Boolean).length;
  assert.equal(was.reads, occupied * 4 * 3);
  assert.equal(was.writes, occupied * 4 * 3);
  assert.equal(now.reads + now.writes, 0, 'production still dispatches springs through the per-cell neighbor scratch');
  assert(now.offsetReads < was.offsetReads, 'current cell offsets should be read once in the force pass');
  console.log('BROWSER_SPRING_WORK_PASS ' + JSON.stringify({
    checks, bytes, cracks, quietSnapshots: quietTransitions, maxRng, before: was, after: now
  }));
  if (benchmark) pairedBenchmark(reference, current, [authored[0], authored[1], authored[2], authored[5]]);
}

function cloudTest() {
  const samples = vm.runInContext(String.raw`
    // Execute the unchanged draw() entry up to the completed background
    // composite. Intercept painter calls to observe selection and order.
    const drawSource = draw.toString();
    const cutAt = drawSource.indexOf("if(state==='cutscene')");
    assert(cutAt > 0, 'gameplay background stage present');
    const paintBackground = new Function(drawSource.slice(drawSource.indexOf('{') + 1, cutAt));
    const savedCloudPainter = drawCloud;
    const drawn = [];
    drawCloud = c => {drawn.push(c.id); savedCloudPainter(c);};
    const rows = [];
    const layouts = [
      {id:5, width:960, height:540, zoom:1, camera:false, x:150, y:18},
      {id:5, width:540, height:960, zoom:1.8, camera:true, x:150.25, y:-28.5},
      {id:39, width:960, height:540, zoom:1.8, camera:true, x:1700.5, y:18.25},
      {id:39, width:960, height:540, zoom:1.8, camera:true, x:1700.5, y:18.25, allOut:true}
    ];
    for (let i = 0; i < CH1; i++) PD.stars[i] = 1;
    for (const cel of [false, true]) for (const s of layouts) {
      PD.opt.artStyle = cel ? 'golden-cels' : 'classic'; refreshArt(); load(s.id);
      assert.equal(CEL_ACTIVE, cel);
      W = cv.width = s.width; H = cv.height = s.height;
      Object.assign(CAM, {on:s.camera,z:s.zoom,x:s.x,y:s.y});
      const midY = s.y + H / (2 * s.zoom);
      const midX = s.x + W / (2 * s.zoom);
      clouds.splice(0, clouds.length,
        {id:'far-left',x:s.x-500,y:midY,s:.7,v:1},
        {id:'left-edge',x:s.x-26.25,y:midY,s:1.1,v:0},
        {id:'far-up',x:midX,y:s.y-500,s:1,v:1},
        {id:'center',x:midX,y:midY,s:1,v:1},
        {id:'right-edge',x:s.x+W/s.zoom+26.25,y:midY,s:1.1,v:0},
        {id:'far-right',x:s.x+W/s.zoom+500,y:midY,s:.7,v:1},
        {id:'far-down',x:midX,y:s.y+H/s.zoom+500,s:1,v:1});
      if (s.allOut) for (const c of clouds) c.y = s.y - 500;
      drawn.length = 0;
      ctx.globalAlpha = .41;
      ctx.fillStyle = '#284161';
      paintBackground();
      const wanted = s.allOut ? [] : s.camera ? ['left-edge','center','right-edge'] : clouds.map(c=>c.id);
      assert.deepEqual(drawn, wanted, 'cloud painter selection and order with camera ' + s.camera);
      if (s.allOut) assert.equal(ctx.globalAlpha, cel ? .41 : 1, 'keep post-painter opacity before compositing the skyline');
      if (s.allOut && !cel) assert.equal(ctx.fillStyle, '#fff', 'all-culled Classic clouds leave the skyline painter white');
      rows.push(drawn.length);
    }
    drawCloud = savedCloudPainter;
    rows;
  `, game);
  console.log('BROWSER_CLOUD_WORK_PASS ' + JSON.stringify({painterCalls:samples}));
}

if (mode !== '--cloud') springTest();
if (mode !== '--spring') cloudTest();
