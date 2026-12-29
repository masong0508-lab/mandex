/* Full standalone browser engine; real controls, physics, progression and save
 * handlers. Only Canvas/DOM/audio/clock transports are replaced for Node. */
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const crypto = require('node:crypto');
const html = fs.readFileSync(process.env.MANDEX_WEB_SOURCE || path.join(__dirname, '../web/index.html'), 'utf8');
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const noop = () => {};
const dom = new Map(), keyboard = new Map(), timers = [], texts = [];
function listen(map, type, fn) { if (!map.has(type)) map.set(type, []); map.get(type).push(fn); }
const context = new Proxy({
  createLinearGradient: () => ({addColorStop: noop}), createRadialGradient: () => ({addColorStop: noop}),
  measureText: text => ({width: String(text).length * 8}), fillText: text => texts.push(String(text))
}, {get: (object, key) => object[key] ?? noop});
function canvas(main = false) {
  return {width: 960, height: 540, style: {}, getContext: () => context,
    getBoundingClientRect: () => ({left: 0, top: 0, width: 960, height: 540}),
    addEventListener: (type, fn) => { if (main) listen(dom, type, fn); },
    setPointerCapture: noop, releasePointerCapture: noop};
}
const screen = canvas(true), storage = new Map(); let writes = 0, failWrites = false;
let cosmeticSeed = 19;
const math = Object.create(Math);
math.random = () => ((cosmeticSeed = (Math.imul(cosmeticSeed, 1103515245) + 12345) >>> 0) / 4294967296);
const platform = {
  console, Math: math, performance: {now: () => 0}, setTimeout: noop,
  setInterval: fn => timers.push(fn), requestAnimationFrame: noop,
  addEventListener: (type, fn) => listen(keyboard, type, fn),
  document: {addEventListener: noop, getElementById: () => screen, createElement: () => canvas()},
  localStorage: {getItem: key => storage.get(key) ?? null,
    setItem(key, value) { writes++; if (failWrites) throw Error('test volume unavailable'); storage.set(key, value); }},
};
platform.window = platform;
const game = vm.createContext(platform);
vm.runInContext(script, game, {filename: 'web/index.html'});
const api = vm.runInContext(`({
  start(options={},target=24,lives=2) {
    Object.assign(OPT(),{fight:true,collapse:true,tool:'none'},options);
    CAM.on=CAM.manual=false;W=960;H=540;WEB_UI.viewportW=960;WEB_UI.viewportH=540;
    load(-1,{name:'Replay control fixture',custom:true,men:lives,walk:true,build(){
      rect(0,59,120,1,STEEL);tgt(target,59,'thrower',2);rect(48,52,4,7,WOOD);
    }});
  },
  load, update:()=>update(WEB_SIM_DT), step:()=>replayTick(),
  status:()=>({state,level,men,mode:man.mode,x:man.x,y:man.y,count:REPLAY.count,committed:REPLAY.committed,
    ticks:REPLAY.ticks,active:REPLAY.active,ended:REPLAY.ended,played:REPLAY.played,speed:REPLAY.speed,
    partial:REPLAY.partial,label:replayLabel(),seed:simulationSeed}),
  world:()=>({state,level,men,score,shownScore,time,winT,loseT,freeze,slow,needSupport,chunkId,
    wobOn,wobQuiet,sandOn,sandT,combo,comboPeak,comboLeft,bankLeft,lv:{...lv},pw,phase:CL.relayPhase,
    slingK,zonePaid,seed:simulationSeed,
    man:Object.fromEntries(['mode','x','y','vx','vy','ang','spin','face','t','R','dive','gt','hitCd','inf','bel',
      'seated','vlv','pwr','beaned','burped','burpT','wt','gr','pT','pCd','stomp','jumpLatched','jumpBuffer',
      'jumpHold','walkSafe','safeX','safeY','walkJam','chargePunch','tension','tubeCd','chug'].map(k=>[k,man[k]])),
    targets:targets.map(t=>Object.fromEntries(['x','y','vy','r','alive','t','kind','face','cd','wind','swing','stun','pan',
      'hp','armor','inv','dodge','heal','b2','ckT','wk','blink','collapseRolled','roomId','dd','mv'].map(k=>[k,t[k]]))),
    cases:cases.map(c=>[c.x,c.y,c.vx,c.vy,c.rot,c.vr,c.l]),
    chunks:chunks.map(c=>[c.id,c.x,c.y,c.vx,c.vy,c.ang,c.w,c.rest,c.m,c.rad,
      c.cells.map(a=>[a.lx,a.ly,a.wx,a.wy,a.m,a.h,a.dead])]),
    cells:[grid,hp,anch,brk,ox,oy,ovx,ovy].map(a=>Array.from(new Uint8Array(a.buffer))),
  }),
  progress:()=>JSON.stringify(PD), dirty:()=>[pdDirty,resultSaveFailed], save:pdSave, achievements:achCheck,
  replay:replayStart, stop:replayStop, again:replayRestart, speed:replaySpeed,
  tool: id=>{openToolPicker();return toolPickerSelect(id)}, equip:equipShotTool,
  grab:beginSlingAim, aim:aimSlingPoint, release:releaseSlingAim, cancel:()=>cancelAim(),
  dive, chug:startChug, valve:seatAtValve, quit:walkQuit,
  keys:n=>Object.assign(KEYS,n), hold:n=>{sodaHold=n}, drawReplay,
  ended:()=>REPLAY.ended, tape:()=>Array.from(REPLAY.tape.slice(0,REPLAY.count*4)),
  mutateOptions:()=>{OPT().fight=false;OPT().noBurst=true},
  unlock:()=>{PD.unlockAll=true},
  idleStage:()=>{Object.assign(OPT(),{fight:false});load(0)},
  relay:()=>{load(640);const first=REPLAY.initial;update(WEB_SIM_DT);const n=REPLAY.count;
    load(640,undefined,1,{men:8,score:3000,shownScore:0,combo:0,comboPeak:0,comboLeft:0,lv:{...lv}});
    return REPLAY.initial===first&&REPLAY.count===n&&CL.relayPhase===1},
})`, game);
function key(code, down = true) {
  const event = {code, key: code === 'Escape' ? 'Escape' : code.startsWith('Key') ? code.slice(3).toLowerCase() : code,
    repeat: false, preventDefault: noop};
  for (const fn of keyboard.get(down ? 'keydown' : 'keyup') || []) fn(event);
}
function pointer(type, x, y, id = 1) {
  const event = {pointerId: id, clientX: x, clientY: y, button: 0, preventDefault: noop};
  for (const fn of dom.get(type) || []) fn(event);
}
function digest() { return crypto.createHash('sha256').update(JSON.stringify(api.world())).digest('hex'); }
function progress() { return {json: api.progress(), disk: [...storage], writes, dirty: [...api.dirty()]}; }
function sameProgress(before) { assert.deepEqual(progress(), before, 'playback must not change earned progress, pending status or save bytes'); }

api.start();
const trace = [];
function tick() { api.update(); trace.push(digest()); }
tick(); tick();
pointer('pointerdown', 128, 362);
pointer('pointermove', 108, 362);
pointer('pointerup', 108, 362);
for (let i = 0; i < 1600 && api.status().state === 'play'; i++) tick();
assert.equal(api.status().state, 'win', 'the recorded public sling input physically earns a win');
assert.equal(JSON.parse(api.progress()).st.customWins, 1);
const earned = progress(), finalWorld = digest(), finalState = api.status();
assert.equal(finalState.partial, false);
assert.equal(finalState.ticks, trace.length);
assert(api.tape().some((v, i) => i % 4 === 0 && v === 8), 'the public drag records world-space aim commands');

for (let speed = 0; speed < 3; speed++) {
  key('KeyX'); assert(api.status().active, 'Results X starts replay');
  for (let i = 0; i < speed; i++) key('KeyX');
  assert.equal(api.status().speed, speed);
  let shown = 0, polls = 0;
  while (!api.ended()) {
    // Rendering/audio randomness and rejected live inputs must not move the simulation stream.
    for (let i = 0; i < polls % 17; i++) math.random();
    key('Space'); key('KeyR'); key('KeyM'); pointer('pointermove', 0, 0, 99);
    api.update(); polls++;
    if (api.status().played > shown) {
      assert.equal(digest(), trace[shown], `same physics after recorded tick ${shown + 1} at speed ${speed}`); shown++;
    }
    for (const fn of timers) fn();
    sameProgress(earned);
  }
  assert.equal(shown, trace.length);
  assert.equal(polls, trace.length * (1 << speed), 'speed changes playback cadence, never simulation dt');
  texts.length = 0; api.drawReplay(); assert(texts.includes('CLIP ENDED'));
  key('Escape'); assert(!api.status().active); sameProgress(earned);
  assert.equal(digest(), finalWorld, 'return restores the exact earned world, score and RNG');
}

console.log(`MX_BROWSER_REPLAY_PASS public sling win, ${trace.length} complete ticks, exact physics at 1x/half/quarter, unchanged progress/save`);
assert(api.relay(), 'relay continuation keeps the initial stage, seed and accumulated tape');
console.log('MX_BROWSER_REPLAY_PASS relay load retains one attempt');

function compareClip(expected, source, label) {
  const before = progress(), end = digest(); assert(api.replay());
  let tick = 0;
  while (!api.ended()) {
    api.update(); assert.equal(digest(), expected[tick], `${label}, tick ${tick + 1}`); tick++;
  }
  assert.equal(tick, expected.length); sameProgress(before);
  assert.equal(api.status().state, source);
  assert(api.again()); api.update(); api.stop();
  sameProgress(before); assert.equal(digest(), end, `${label}, abort/restart returns original world`);
}
function finishMiss(tick, budget = 1500) {
  for (let n = 0; n < budget && api.status().state === 'play'; n++) {
    const s = api.status();
    if (s.mode === 'aim') { api.grab(1); api.aim(210, 380); api.release(); }
    if (s.mode === 'walk') key('KeyG');
    tick();
  }
  assert.equal(api.status().state, 'lose', 'public missed launches/Next Man reach a real loss');
}

// Every mutation below is a public action or a held key; no actor or earned
// progress is injected to make the playback route succeed.
api.start({fight: true}, 100, 1);
const walkTrace = [], walkTick = () => { api.update(); walkTrace.push(digest()); };
walkTick();
assert(api.tool('turbo')); assert(api.tool('none')); assert(api.tool('beans'));
api.grab(1); api.aim(100, 380); walkTick(); api.cancel(); walkTick();
assert.equal(api.status().x, 128, 'cancelled drag restores its public grab origin');
api.grab(1); api.aim(108, 362); api.release();
for (let i = 0; i < 5; i++) walkTick();
key('Space'); key('Space', false); walkTick();
key('Space'); key('Space', false);
for (let i = 0; i < 180 && api.status().mode !== 'walk'; i++) walkTick();
assert.equal(api.status().mode, 'walk', 'recorded jet/dive physically lands in walking mode');
for (const k of ['KeyD', 'KeyJ', 'Space']) key(k);
for (let i = 0; i < 18; i++) walkTick();
for (const k of ['KeyD', 'KeyJ', 'Space']) key(k, false);
key('KeyS'); for (let i = 0; i < 15; i++) walkTick(); key('KeyS', false);
finishMiss(walkTick);
api.mutateOptions();
compareClip(walkTrace, 'lose', 'ordered tool/drag cancel/jet/dive/held walking/exit');
console.log(`MX_BROWSER_REPLAY_PASS ${walkTrace.length} ticks of ordered tools, drag cancellation, jet/dive, held walking and changed current Options`);

api.unlock(); api.start({fight: false, noBurst: false}, 100, 1);
const airTrace = [], airTick = () => { api.update(); airTrace.push(digest()); };
airTick(); assert(api.tool('valve')); api.valve();
for (let i = 0; i < 20; i++) airTick();
api.grab(7); api.aim(108, 362); api.release();
finishMiss(airTick); compareClip(airTrace, 'lose', 'air valve, inflation and release');
console.log(`MX_BROWSER_REPLAY_PASS ${airTrace.length} ticks of valve use, inflation and a real loss`);

api.start({fight: false}, 100, 1);
const sodaTrace = [], sodaTick = () => { api.update(); sodaTrace.push(digest()); };
sodaTick(); assert(api.tool('burp')); api.hold(true); api.chug();
for (let i = 0; i < 80; i++) sodaTick();
api.hold(false); for (let i = 0; i < 90; i++) sodaTick();
api.grab(4); api.aim(108, 362); api.release();
for (let i = 0; i < 5; i++) sodaTick(); key('Space'); key('Space', false);
finishMiss(sodaTick); compareClip(sodaTrace, 'lose', 'held chug/release and burp blast');
console.log(`MX_BROWSER_REPLAY_PASS ${sodaTrace.length} ticks of held/released chug and burp blast`);

api.idleStage(); const prefix = [];
for (let i = 0; i < 2; i++) { api.update(); prefix.push(digest()); }
for (let i = 0; i < 8192; i++) api.equip('none');
assert.equal(api.status().partial, true);
assert.equal(api.status().count, 2, 'capacity discards actions after the last complete simulation tick');
finishMiss(() => api.update());
compareClip(prefix, 'play', 'bounded event-cap prefix');
assert.match(api.status().label, /^PARTIAL CLIP/);

api.idleStage();
for (let i = 0; i < 3600; i++) api.update();
const minute = digest(); api.update();
assert.equal(api.status().partial, true); assert.equal(api.status().ticks, 3600);
assert.equal(api.status().count, 3600);
finishMiss(() => api.update());
failWrites = true; api.save();
const failedSave = progress(), sourceWorld = digest();
assert.deepEqual([...api.dirty()], [true, true]); assert(api.replay());
for (const fn of timers) fn();
while (!api.ended()) api.update();
assert.equal(digest(), minute, '60-second prefix ends at its exact fixed-tick boundary');
sameProgress(failedSave);
texts.length = 0; api.drawReplay(); assert(texts.some(t => t.includes('PARTIAL CLIP · FIRST 60.0s')));
key('KeyB'); sameProgress(failedSave); assert.equal(digest(), sourceWorld);
failWrites = false;
console.log('MX_BROWSER_REPLAY_PASS 8192-event tail trimming, 3600-tick cap, partial labels and preserved pending/failed save status');
