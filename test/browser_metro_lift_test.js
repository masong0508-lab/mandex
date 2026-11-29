/* Production packed maps and real fixed-tick walking/flight tube code. */
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const html = fs.readFileSync(path.join(__dirname, '../web/index.html'), 'utf8');
const vm = require('node:vm');
const DT = 1 / 60;
const V = 8;
const noop = () => {};
const gradient = () => ({addColorStop: noop});
const context = new Proxy({createLinearGradient: gradient, createRadialGradient: gradient}, {
  get(target, key) { return target[key] ?? noop; }
});
function canvas() {
  return {width: 960, height: 540, style: {}, getContext: () => context, addEventListener: noop};
}
const platform = {
  console, performance: {now: () => 0}, setInterval: noop, setTimeout: noop, requestAnimationFrame: noop,
  addEventListener: noop, document: {addEventListener: noop, getElementById: canvas, createElement: canvas},
};
platform.window = platform;
const game = vm.createContext(platform);
const script = html.match(/<script>([\s\S]*?)<\/script>/);
assert(script, 'Standalone game script is present');
vm.runInContext(script[1], game, {filename: 'index.html'});
const start = vm.runInContext(`(sector, x = 16) => {
  muted=true; OPT().fight=false; OPT().collapse=false;
  for(const key of Object.keys(KEYS)) delete KEYS[key];
  load(1109, null, sector);
  man.x=x*V; man.y=57.5*V; enterWalk(); man.gr=true;
  return {
    m:man, tubes, layout:CL,
    get men(){return men},
    liftReady(){return walkLiftReady(man)},
    coverFirstExit(){rect(45,30,5,11,STEEL)},
    step(keys={}){
      for(const key of Object.keys(KEYS)) delete KEYS[key];
      Object.assign(KEYS, keys);
      update(WEB_SIM_DT);
      return tubes.findIndex(tube=>tube.pulseAt===time);
    }
  };
}`, game);

let checks = 0, failures = 0;
function check(condition, message) {
  ++checks;
  if (!condition) {
    ++failures;
    console.error('Metro lift: ' + message);
  }
}

let probe = start(0);
check(!probe.liftReady(), 'LIFT is hidden away from the mouth');
probe = start(0, 29);
const before = {...probe.m};
check(probe.liftReady() && probe.liftReady() && Object.keys(probe.m).every(key => Object.is(before[key], probe.m[key])) &&
  Object.keys(before).length === Object.keys(probe.m).length, 'readiness at the mouth leaves the actor untouched');
for (const [field, value] of [['gr', false], ['walkJam', DT], ['tubeCd', DT], ['wt', 0]]) {
  probe = start(0, 29);
  probe.m[field] = value;
  check(!probe.liftReady(), `${field} hides the LIFT action when a ride is unavailable`);
}
check(!start(17, 29).liftReady(), 'mountain street tubes keep their ordinary controls');

for (let sector = 0; sector < 7; ++sector) {
  const sim = start(sector), jump = sector === 6 ? 30 : 60;
  let entered = false, transfer = 0;
  for (let frame = 0; frame < 110; ++frame) {
    if (sim.step({KeyD: true, Space: frame >= jump && frame < jump + 24}) >= 0) {
      transfer = frame + 1;
      break;
    }
    if (sim.m.x >= 35 * V && sim.m.y > 54 * V) {
      entered = true;
      break;
    }
  }
  check(entered && !transfer, `sector ${sector + 1} Right/Jump reaches the real ground floor (transfer tick ${transfer || 'none'})`);
  const ride = start(sector, 29.625); // beyond the street pad in Canyon of Towers
  check(ride.step({KeyS: true}) === 0 && ride.m.x === 47 * V && ride.m.y === (sector % 2 ? 30 : 38) * V,
    `sector ${sector + 1} still allows deliberate boarding to the roof`);
}

let sim = start(0, 29);
check(sim.step() < 0 && sim.m.x === 29 * V, 'standing at the mouth does not board');
sim = start(0, 29);
const timer = sim.m.wt, stock = sim.men;
check(sim.step({KeyS: true}) === 0 && sim.m.x === 47 * V && sim.m.y === 38 * V && sim.m.mode === 'walk',
  'fresh grounded Stomp rides the authored lift');
check(sim.men === stock && sim.m.wt === timer - DT && sim.m.walkSafe && sim.m.safeX === 29 * V,
  'the ride preserves stock and the safe point, and charges only the normal tick');
check(sim.step({KeyS: true}) < 0 && sim.m.y < 38 * V && sim.m.vy < 0 && !sim.m.stomp,
  'holding the board press lets the lift finish its upward launch');
Object.assign(sim.m, {x: 16 * V, y: 35 * V, vx: 0, vy: 0, gr: false, stomp: false});
sim.step();
sim.step({KeyS: true});
check(sim.m.stomp && sim.m.vy >= 720, 'release and a fresh airborne press restore the stomp');

sim = start(0, 29);
check(sim.step({Space: true, KeyS: true}) < 0 && sim.m.x === 29 * V && !sim.m.gr &&
  sim.m.vy < 0 && !sim.m.stomp,
  'simultaneous Jump takes precedence over boarding');
let jumpPreserved = true;
for (let frame = 0; frame < 4; ++frame)
  if (sim.step({Space: true, KeyS: true}) >= 0 || sim.m.vy >= 0 || sim.m.stomp) jumpPreserved = false;
check(jumpPreserved, 'holding Jump and Stomp keeps the jump rising');
check(sim.step({KeyS: true}) < 0 && sim.m.vy < 0 && !sim.m.stomp,
  'releasing only Jump does not rearm the competing Stomp press');
sim.step();
check(sim.step({KeyS: true}) < 0 && sim.m.stomp && sim.m.vy >= 720,
  'a released and repressed Stomp still attacks during the jump');

sim = start(0, 29);
check(sim.step({Space: true}) < 0 && !sim.m.gr && sim.m.vy < 0, 'Jump alone leaves the lift mouth');
for (let frame = 0; frame < 90 && !sim.m.gr; ++frame) sim.step({Space: true});
check(sim.liftReady(), 'holding Jump through landing restores the LIFT prompt');
check(sim.step({Space: true, KeyS: true}) === 0 && sim.m.x === 47 * V && sim.m.y === 38 * V,
  'a new Stomp after landing boards while the spent Jump stays held');
check(sim.step({Space: true, KeyS: true}) < 0 && sim.m.vy < 0 && !sim.m.stomp, 'the later ride keeps its ascent');

sim = start(0, 29);
for (let frame = 0; frame < 12; ++frame) sim.step({Space: true});
// Release the first jump and tap Jump again just before touching down.
for (let frame = 0; frame < 90 && (sim.m.vy <= 0 || sim.m.y < 54.5 * V); ++frame) sim.step();
sim.step({Space: true});
for (let frame = 0; frame < 8 && !sim.m.gr; ++frame) sim.step();
check(sim.liftReady() && !sim.m.jumpLatched && sim.m.jumpBuffer > 0,
  'a released Jump tap remains buffered at the lift on landing');
check(sim.step({KeyS: true}) < 0 && sim.m.x === 29 * V && sim.m.vy < 0 && !sim.m.stomp,
  'the accepted buffered jump wins a fresh Stomp at the lift');
check(sim.step({KeyS: true}) < 0 && sim.m.vy < 0 && !sim.m.stomp,
  'holding Stomp preserves the buffered jump ascent');

sim = start(0, 29);
check(sim.step({TS: true}) === 0, 'touch Stomp boards before cooldown test');
Object.assign(sim.m, {x: 53 * V, y: 57.5 * V, vx: 0, vy: 0, gr: true});
let repeatedRide = false;
for (let frame = 0; frame < 62; ++frame)
  if (sim.step({TS: true}) >= 0) repeatedRide = true;
check(!repeatedRide && sim.m.x === 53 * V && sim.m.tubeCd === 0, 'a held touch does not chain beyond cooldown');
sim.step();
check(sim.step({TS: true}) === 1 && sim.m.x === 68 * V, 'release and repress boards the next lift');
sim = start(0, 29);
check(sim.step({TS: true}) === 0, 'a new walking life clears the consumed press');
Object.assign(sim.m, {x: 53 * V, y: 57.5 * V, vx: 0, vy: 0, gr: true});
repeatedRide = false;
for (let frame = 0; frame < 62; ++frame)
  if (sim.step() >= 0) repeatedRide = true;
check(!repeatedRide && sim.m.x === 53 * V && sim.m.tubeCd === 0, 'the cooldown advances with the boarding input released');

sim = start(0, 29);
sim.m.wt = DT;
check(sim.step({KeyS: true}) < 0 && sim.m.mode === 'done', 'an expired life cannot board');

for (const overlap of [false, true]) {
  sim = start(0, 29);
  sim.coverFirstExit();
  if (overlap) sim.tubes[1].ax = sim.tubes[0].ax;
  const selected = sim.step({KeyS: true});
  check(!sim.tubes[0].pulseAt && (overlap ? selected === 1 && sim.m.x === 68 * V :
    selected < 0 && sim.m.x === 29 * V && sim.m.tubeCd > 0),
  overlap ? 'the next clear lift remains eligible when the first exit is blocked' :
    'an obstructed lift preserves position and delays another attempt');
  if (!overlap) {
    Object.assign(sim.m, {x: 16 * V, y: 35 * V, vx: 0, vy: 0, gr: false});
    check(sim.step({KeyS: true}) < 0 && sim.m.stomp && sim.m.vy >= 720,
      'a blocked ride leaves the held press available for an ordinary airborne Stomp');
  }
}

for (const [sector, destY] of [[7, 8], [17, 6]]) {
  sim = start(sector);
  let selected = -1;
  for (let frame = 0; frame < 60 && selected < 0; ++frame) selected = sim.step({KeyD: true});
  check(selected === 0 && sim.m.x === 105 * V && sim.m.y === destY * V,
    `mountain sector ${sector + 1} still boards automatically`);
  if (sector === 17) {
    check(sim.layout.summitReached === true, 'the Summit route records the on-foot visit');
  }
}

sim = start(0);
Object.assign(sim.m, {mode: 'fly', x: 29 * V, y: 54 * V});
check(sim.step() === 0 && sim.m.mode === 'fly' && sim.m.x >= 47 * V && sim.m.x < 50 * V,
  'ordinary flight still enters a Metro tube automatically');

if (failures) {
  console.error(`BROWSER_METRO_LIFT_FAIL ${failures}/${checks}`);
  process.exitCode = 1;
} else {
  console.log(`BROWSER_METRO_LIFT_PASS checks=${checks} sectors=7 mountain=2`);
}
