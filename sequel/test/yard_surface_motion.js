// Run production instance packing and GLSL through GLES 3.0. Requires Node,
// Python 3, libEGL and libGLESv2 (Mesa's surfaceless driver works in CI).
// An optional source directory lets the same assertions verify a baseline.
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const {spawnSync} = require('node:child_process');
const source = path.resolve(process.argv[2] || path.join(__dirname, '../web'));
let program, vao, arrayBuffer, nextId = 0;
const programs = [], captures = [];
const uniformNames = 'eye right up look lens mirror tiles flashPoint flash dawn normals relief wet reflectRoad clouds foundry docks placement'.split(' ');
const gl = new Proxy({
  createShader(type) { return {type}; },
  shaderSource(shader, text) { shader.source = text; },
  createProgram() { const p = {id: nextId++, shaders: [], uniforms: {}}; programs.push(p); return p; },
  attachShader(p, shader) { p.shaders.push(shader); },
  getShaderParameter() { return true; },
  getProgramParameter(p, key) { return key === 'ACTIVE_UNIFORMS' ? uniformNames.length : true; },
  getActiveUniform(p, i) { return {name: uniformNames[i]}; },
  getUniformLocation(p, name) { return {p, name}; },
  useProgram(p) { program = p; },
  createBuffer() { return {data: []}; },
  createVertexArray() { return {attributes: {}}; },
  bindVertexArray(v) { vao = v; },
  bindBuffer(target, buffer) { if (target === 'ARRAY_BUFFER') arrayBuffer = buffer; },
  bufferData(target, data, usage, offset = 0, length = data.length) {
    if (target === 'ARRAY_BUFFER' && typeof data !== 'number') arrayBuffer.data = Array.from(data.subarray(offset, offset + length));
  },
  vertexAttribPointer(location, size, type, normalized, stride, offset) {
    vao.attributes[location] = {buffer: arrayBuffer, size, stride: stride / 4, offset: offset / 4};
  },
  vertexAttribDivisor(location, divisor) { vao.attributes[location].divisor = divisor; },
  drawElementsInstanced(mode, count, type, offset, instances) {
    if (program !== programs[0] || program.uniforms.mirror?.[0] !== 1) return;
    for (let i = 0; i < instances; i++) {
      const attributes = {};
      for (const [location, a] of Object.entries(vao.attributes)) {
        if (!a.divisor) continue;
        const offset = a.offset + i * a.stride;
        attributes[location] = a.buffer.data.slice(offset, offset + a.size);
      }
      captures.push(attributes);
    }
  }
}, {
  get(object, key) {
    if (key in object) return object[key];
    if (key.toUpperCase() === key) return key;
    if (key.startsWith('uniform')) return (location, ...values) => { location.p.uniforms[location.name] = values; };
    if (key.startsWith('create')) return () => ({id: nextId++});
    return () => {};
  }
});
const canvas = {clientWidth: 320, clientHeight: 240, getContext: () => gl};
const game = {
  memory: {buffer: new ArrayBuffer(384 * 6 * 16)},
  gh_sling_vertices: () => 0, gh_sling_pose: () => 0,
  gh_hands_draw: () => 0, gh_sling_draw: () => 0
};
const context = vm.createContext({game, canvas, window: {devicePixelRatio: 1}, document: {}, navigator: {}});
vm.runInContext(['salvage', 'market_art', 'market_gl'].map(file => fs.readFileSync(path.join(source, file + '.js'), 'utf8')).join('\n'), context);
// Leave production object generation, culling, packing and shaders intact.
// Texture upload and unrelated scenery are unnecessary for this probe.
vm.runInContext('marketTiles=uploadNormals=marketStreet=marketTrack=nightSiding=mandexTorso=()=>{};', context);
const yard = vm.runInContext('salvageYard', context);
const render = vm.runInContext('marketRenderer(canvas)', context);
const cases = [], extraFailures = [];
function near(a, b) { return a.length === b.length && a.every((x, i) => Math.abs(x - b[i]) < 2e-5); }
function recordInstance(scene, center, extent, label) {
  Object.assign(scene.player, {x: center[0], y: center[1], z: center[2] - 8, yaw: 0, pitch: 0});
  captures.length = 0;
  render(scene, 1, true);
  const found = captures.filter(a => near(a[2], center) && near(a[3], extent));
  if (found.length !== 1) throw Error(`Expected one ${label} instance, got ${found.length}`);
  return found[0];
}
for (const [name, choose] of [
  ['brick', m => m.role === 'parapet' && m.material === 'masonry'],
  ['floor', m => m.role === 'floor'],
  ['steel', m => m.material === 'steel']
]) {
  const scene = yard(() => {}, 0);
  scene.population.configure({pedestrians: 0, enemies: 0});
  // Wall infill now has painted and plaster skins. The retained hotel
  // parapet is actual brickwork and exercises the same six metric faces.
  const building = scene.buildings.find(g => g.plan.kind === (name === 'brick' ? 'hotel' : 'retail'));
  const bay = (name === 'brick' ? building.rows.at(-1) : building.rows[0])[0], member = bay.members.find(choose);
  if (!member) throw Error('Missing test member: ' + name);
  bay.members = [member]; scene.bodies = [bay]; scene.renderTier = 2; scene.bump = true;
  const original = {x: member.x, y: member.y, z: member.z};
  function capture(label) {
    let center = [member.x, member.y, member.z];
    if (member.state === 'fixed') {
      const c = Math.cos(bay.roll), s = Math.sin(bay.roll), p = Math.cos(bay.pitch), q = Math.sin(bay.pitch);
      const v = s * member.dx + c * member.dy;
      center = [bay.x + c * member.dx - s * member.dy, bay.y + v * p - member.dz * q, bay.z + v * q + member.dz * p];
    }
    return recordInstance(scene, center, [member.w, member.h, member.d], `${name}/${label}`);
  }
  const fixed = capture('fixed');
  member.state = 'loose';
  const detached = capture('detached');
  Object.assign(member, {x: original.x + 1.31, y: original.y + .24, z: original.z + .63, roll: .43, pitch: -.36});
  const moved = capture('moved');
  Object.assign(member, original, {state: 'fixed', roll: 0, pitch: 0});
  Object.assign(bay, {state: 'falling', roll: -.27, pitch: .19});
  const falling = capture('falling');
  cases.push({name, origin: Object.values(original), states: {fixed, detached, moved, falling}});
}
// Expose the unchanged production generator, as yard_damage does for kick.
// This exercises slot reuse without an unrelated multi-second collapse.
const rubbleYard = vm.runInNewContext(fs.readFileSync(path.join(source, 'salvage.js'), 'utf8')
  .replace('world,{step,trace', 'world,{fracture,step,trace') + '\nsalvageYard');
const rubbleScene = rubbleYard(() => {}, 0);
rubbleScene.population.configure({pedestrians: 0, enemies: 0});
rubbleScene.renderTier = 2; rubbleScene.bump = true;
const sourceBay = rubbleScene.tower.rows.flat().find(b => !b.beam);
rubbleScene.fracture(sourceBay, 2, 4, 1);
rubbleScene.bodies = [];
const firstSlot = rubbleScene.rubble[0];
function rubbleCase(name) {
  const p = rubbleScene.rubble[0], origin = [p.x, p.y, p.z];
  if (!near([p.mapX, p.mapY, p.mapZ], origin)) extraFailures.push(`${name}: spawn did not reset all mapping coordinates`);
  const capture = () => recordInstance(rubbleScene, [p.x, p.y, p.z], [p.w, p.h, p.d], name);
  const fixed = capture();
  p.x += 1.31; p.y += .24; p.z += .63; p.roll += .43; p.pitch -= .36;
  const moved = capture();
  cases.push({name, origin, states: {fixed, moved}});
}
rubbleCase('rubble');
sourceBay.x += 37; sourceBay.y += 3; sourceBay.z += 11;
for (let i = 0; i < 73; i++) rubbleScene.fracture(sourceBay, 2, 4, 1);
if (rubbleScene.rubble.length !== 512 || rubbleScene.rubble[0] !== firstSlot)
  extraFailures.push('The recycle probe did not reuse the first bounded rubble slot');
rubbleCase('recycled-rubble');

// Fittings emitted by the generic part helper also keep their own phase.
// Use ordinary traffic for the van translation, then a rigid wreck pose.
function partCenter(body, offset) {
  const [u, v, l] = offset, c = Math.cos(body.roll), s = Math.sin(body.roll);
  const p = Math.cos(body.pitch), q = Math.sin(body.pitch), y = s * u + c * v;
  return [body.x + c * u - s * v, body.y + y * p - l * q, body.z + y * q + l * p];
}
for (const name of ['van-bumper', 'pier-cap']) {
  const scene = yard(() => {}, name === 'van-bumper' ? 5 : 0);
  scene.population.configure({pedestrians: 0, enemies: 0});
  scene.renderTier = 2; scene.bump = true;
  const body = name === 'van-bumper' ? scene.bodies.find(b => b.kind === 'van' && b.vz > 1) : scene.piers[0];
  scene.bodies = [body];
  const offset = name === 'van-bumper' ? [0, -.33, (body.direction || -1) * 2.11] : [0, 2.21, 0];
  const extent = name === 'van-bumper' ? [2.1, .14, .13] : [2.13, .81, 3.74];
  const origin = partCenter(body, offset);
  const capture = label => recordInstance(scene, partCenter(body, offset), extent, `${name}/${label}`);
  const fixed = capture('fixed');
  if (name === 'van-bumper') {
    for (let i = 0; i < 30; i++) scene.step(1 / 60, 0, 0, false, false);
    if (Math.hypot(...partCenter(body, offset).map((x, i) => x - origin[i])) < 1)
      extraFailures.push('The van probe did not advance through the production traffic simulation');
  } else {
    body.x += 1.07; body.y += .23; body.z += .81;
  }
  const moved = capture('moved');
  Object.assign(body, {state: 'loose', roll: .37, pitch: -.29});
  const rotated = capture('rotated');
  cases.push({name, origin, states: {fixed, moved, rotated}});
}
const shaders = programs[0].shaders;
const input = {
  vertex: shaders.find(s => s.type === 'VERTEX_SHADER').source,
  fragment: shaders.find(s => s.type === 'FRAGMENT_SHADER').source,
  cases, extraFailures
};
const result = spawnSync(process.env.PYTHON || 'python3', [path.join(__dirname, 'yard_surface_shader.py')], {
  input: JSON.stringify(input), encoding: 'utf8', maxBuffer: 1024 * 1024
});
process.stdout.write(result.stdout || ''); process.stderr.write(result.stderr || '');
if (result.error) throw result.error;
process.exit(result.status === null ? 1 : result.status);
