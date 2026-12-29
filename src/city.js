// Sunset City: a 25 x 25 grid of roads (about 4.4 km across) with a downtown of
// towers, mid-rise streets, low-rise neighbourhoods and suburbs, parks, palms,
// street lights and signs. The city is built in regions of 2 x 2 blocks that
// stream in around the player (and out again behind), merged by material so
// each region is a few dozen draw calls.
import { addRoof } from './roofs.js';
import { addPool } from './pools.js';
import { poolMaterial, rippleTex } from './water.js';
import * as THREE from 'three';
import * as T from './textures.js';
import { mulberry32, clamp, hash3 } from './util.js';
import { buildVenue, venueKindFor, addVenue, glazing, roomCol } from './venues.js';
import { placeScans } from './scanlife.js';
import { GB, rectPoly, chamferRect, roundedRect, circlePoly, scalePoly, offsetPoly, mergeGeoms, ccw, quadToward, tube } from './geom.js';
import { makeProps } from './props.js';
import { loadScanModels } from './scans.js';
import { TOD } from './tod.js';
import { Q } from './quality.js';
import { attachSSR } from './ssr.js';
import { attachMirror, HAS_MIRROR } from './mirror.js';
import { waterSurface, riverSdf, inRiverBox } from './rivercourse.js';
import { isRound, RB } from './junctions.js';
import { heightBL, hillyArea, plaza as plazaAt } from './hills.js';
import { AVENUES, roadSdf, nearAvenueArea, nearestAvenue, lotPieces, polyArea } from './avenues.js';
export { mergeGeoms, puddles, macro };
// Is a point within `m` metres of the river or a lake (or in it)? Nothing is put there.
import { NET } from './roadnet.js';
import { netRegion, netSurface } from './newcity.js';
const wet = (x, z, m = 3) => (inRiverBox(x, z, m) && riverSdf(x, z) < m) || roadSdf(x, z) < m;      // (in or by the river, or on one of the roads that cut across the grid)

export { SP, N, isBlvd, hw, medianHalf, laneW, laneCount, laneOffset, SIDEWALK, EDGE, LIMIT, REGION, isPark, blockRect, isLakeBlock, landmarkAt, signatureAt, isPlaza } from './grid.js';
import { SP, N, isBlvd, hw, medianHalf, laneW, laneCount, laneOffset, SIDEWALK, EDGE, LIMIT, REGION, isPark, blockRect, landmarkAt, signatureAt, isPlaza, dealerAt, helipadAt } from './grid.js';
const CURB = 0.15, MEDIAN_H = 0.18, CORNER = 5;
const R = 2;                          // blocks per region side
const NR = (2 * N) / R;               // regions per side

// ---------------------------------------------------------------------------
// Collision data: boxes (buildings) and circles (trees, poles) in a grid hash.
// Colliders come and go with the regions that own them.
// ---------------------------------------------------------------------------
const CELL = 40;
const grid = new Map();
const key = (cx, cz) => (cx + 2000) * 4096 + (cz + 2000);
function cellsOf(c, fn) {
  const x0 = c.type === 'box' ? c.x0 : c.x - c.r, x1 = c.type === 'box' ? c.x1 : c.x + c.r;
  const z0 = c.type === 'box' ? c.z0 : c.z - c.r, z1 = c.type === 'box' ? c.z1 : c.z + c.r;
  for (let cx = Math.floor(x0 / CELL); cx <= Math.floor(x1 / CELL); cx++)
    for (let cz = Math.floor(z0 / CELL); cz <= Math.floor(z1 / CELL); cz++) fn(key(cx, cz));
}
function addCollider(c, list) {
  cellsOf(c, k => { let a = grid.get(k); if (!a) grid.set(k, a = []); a.push(c); });
  list.push(c);
}
function removeColliders(list) {
  for (const c of list) cellsOf(c, k => { const a = grid.get(k); if (!a) return; const i = a.indexOf(c); if (i >= 0) a.splice(i, 1); if (!a.length) grid.delete(k); });
}
export { addCollider, removeColliders };
// Raised ground for someone on foot (the steps and the podium in front of a bank or a museum): the top of the highest one under (x, z) that is no higher
// than maxY (where the feet are, and a step up), or null.
const _pq = [];
export function padAt(x, z, maxY) {
  queryColliders(x, z, 0.01, _pq); let best = null;
  for (const c of _pq) if (c.pad != null && c.pad <= maxY && (best == null || c.pad > best) && x >= c.x0 && x <= c.x1 && z >= c.z0 && z <= c.z1) best = c.pad;
  return best;
}
export const colliderCount = () => { let n = 0; for (const a of grid.values()) n += a.length; return n; };       // (for the tests: nothing may be left in the street by a region that is gone)
// Street furniture that can be smashed. Each such collider carries `brk` (what it is and which instance of its instanced mesh);
// breaking one hides that instance, removes the collider and remembers it, so it stays broken when the region streams back in.
const BROKEN = new Set(), TAKEN = new Set();
const brkKey = (x, z) => Math.round(x * 10) + ',' + Math.round(z * 10);
const ZERO_M = new THREE.Matrix4().makeScale(0, 0, 0);
export function breakProp(c) {
  const b = c.brk; if (!b || b.broken) return null;
  b.broken = true; BROKEN.add(b.key); if (b.kind === 'lamp' && b.region) b.region.dark.add(b.i);
  for (const im of b.ims || []) { im.setMatrixAt(b.i, ZERO_M); im.instanceMatrix.needsUpdate = true; }
  removeColliders([c]);
  if (b.region) { const k = b.region.colliders.indexOf(c); if (k >= 0) b.region.colliders.splice(k, 1); }
  return b;
}
const STATIC = [];
export const addStaticCollider = c => addCollider(c, STATIC);   // for things that never go away (bunker walls)
let qid = 0;
export function queryColliders(x, z, r, out) {
  out.length = 0; qid++;
  for (let cx = Math.floor((x - r) / CELL); cx <= Math.floor((x + r) / CELL); cx++)
    for (let cz = Math.floor((z - r) / CELL); cz <= Math.floor((z + r) / CELL); cz++) {
      const a = grid.get(key(cx, cz)); if (!a) continue;
      for (const c of a) if (c.q !== qid) { c.q = qid; out.push(c); }
    }
  return out;
}

// ---------------------------------------------------------------------------
// What's under a point: height, and whether it's grass.
// ---------------------------------------------------------------------------
export function surfaceAt(x, z) {
  const s = surfaceFlat(x, z), h = heightBL(x, z);
  if (h) s.y += h;
  return s;
}
function surfaceFlat(x, z) {
  const ax = Math.abs(x), az = Math.abs(z);
  if (ax > EDGE || az > EDGE) {
    const out = Math.max(ax, az) - EDGE;
    return out < 6 ? { y: CURB, grass: false } : { y: 0, grass: true };
  }
  if (NET.on) return netSurface(x, z);                                    // (the new city's roads: newcity.js)
  const ws = waterSurface(x, z);                                          // the deck of a bridge, or water
  if (ws) return { y: ws.y, grass: false, water: ws.water };
  if (roadSdf(x, z) < 0) return { y: 0, grass: false };                       // a road cut across the grid: down at road level, not up on the pavement
  const kx = clamp(Math.round(x / SP), -N, N), kz = clamp(Math.round(z / SP), -N, N);
  const dx = Math.abs(x - kx * SP), dz = Math.abs(z - kz * SP);
  const onAve = dx < hw(kx), onSt = dz < hw(kz);
  if (onAve && onSt) return { y: 0, grass: false };
  if (onAve) return dx < medianHalf(kx) && dz > hw(kz) + 7 ? { y: MEDIAN_H, grass: true } : { y: 0, grass: false };
  if (onSt) return dz < medianHalf(kz) && dx > hw(kx) + 7 ? { y: MEDIAN_H, grass: true } : { y: 0, grass: false };
  // Inside a block; the corners are rounded off.
  const bi = clamp(Math.floor(x / SP), -N, N - 1), bj = clamp(Math.floor(z / SP), -N, N - 1), b = blockRect(bi, bj);
  const ex = Math.min(x - b.x0, b.x1 - x), ez = Math.min(z - b.z0, b.z1 - z);
  if (ex < CORNER && ez < CORNER && Math.hypot(CORNER - ex, CORNER - ez) > CORNER) return { y: 0, grass: false };
  if (isPark(bi, bj) && x > b.x0 + SIDEWALK && x < b.x1 - SIDEWALK && z > b.z0 + SIDEWALK && z < b.z1 - SIDEWALK) return { y: CURB, grass: true };
  return { y: CURB, grass: false };
}

// ---------------------------------------------------------------------------
// Traffic signals share a clock; the lamps are drawn by whichever regions are loaded.
// ---------------------------------------------------------------------------
export const SIGNAL_CYCLE = 34;
export function signalState(t) {
  const c = ((t % SIGNAL_CYCLE) + SIGNAL_CYCLE) % SIGNAL_CYCLE;
  if (c < 13) return { Z: 'G', X: 'R' };
  if (c < 16) return { Z: 'A', X: 'R' };
  if (c < 17) return { Z: 'R', X: 'R' };
  if (c < 30) return { Z: 'R', X: 'G' };
  if (c < 33) return { Z: 'R', X: 'A' };
  return { Z: 'R', X: 'R' };
}

// Districts with a character of their own: the old town round the cathedral (low brick and plaster with tiled roofs), and the docks along the
// east end of the river (warehouses, container yards and cranes on the quays).
export const CIVIC = new Map();                    // (the banks, hotels and cinemas built so far: for the tests and debugging)
const oldTown = (i, j) => i >= -5 && i <= -2 && j >= 2 && j <= 4 && !landmarkAt(i, j);
const docksBlock = (i, j) => (i === 3 || i === 4) && j === -1;
const col = h => new THREE.Color(h);
const STUCCO = ['#efe6d8', '#e8d6c0', '#d9c3a5', '#f1ddd0', '#cfc6bd', '#e6cfc4', '#d8d0c0', '#c4b4a6', '#e9c9b0', '#d5c9b6'].map(col);
const GLASS = ['#d6e2ee', '#c4d0dc', '#e2dcd2', '#b4c4d6', '#ccd4cc', '#ffffff'].map(col);
const BRICK = ['#ffffff', '#f0e4dc', '#e6d8d0', '#d8ccc4'].map(col);
const MODERN = ['#ffffff', '#f2f0ea', '#e4e6e8'].map(col);
const SHOP = ['#f2e8dc', '#e7d2bc', '#d4b79a', '#c9c2b8', '#e9dccb', '#d8c4ae', '#bfa58f'].map(col);
const HOUSE = ['#ffffff', '#f4eee2', '#ebe0cc', '#dfe6ea', '#f0e4cf', '#e8d4c4', '#d8e0d0'].map(col);
const LOUVRE_DARK = new THREE.Color(0.16, 0.17, 0.19), LOUVRE_LIGHT = new THREE.Color(0.5, 0.52, 0.54);          // (the plant floors' louvres on tall towers)
const PLASTER = col('#ece6da'), CHIMNEY = col('#8c5240');          // (smooth render as the houses' walls show it, and the brick of a chimney)
const TILES = ['#c8673f', '#a4402a', '#7c5641', '#5d636b', '#c88456', '#3f4044'].map(col);          // (the roof tiles' colours: terracotta, red clay, brown, slate, sandy, dark grey; the texture is near grey)
const WHITE = new THREE.Color(1, 1, 1), STONE = new THREE.Color(0.2, 0.2, 0.22), METAL = new THREE.Color(0.55, 0.6, 0.66);
const GRASS_TINT = new THREE.Color(0.95, 1, 0.9);

const COLORED = new Set(['park', 'mark', 'amark', 'glass', 'apt', 'shop', 'brick', 'modern', 'house', 'civic', 'roof', 'tile', 'plain', 'props', 'pool', 'vglass', 'vmetal']);
const KEYS = ['nroad', 'walk', 'curb', 'park', 'mark', 'amark', 'acurb', 'glass', 'apt', 'shop', 'brick', 'modern', 'house', 'civic', 'roof', 'tile', 'plain', 'lot', 'props', 'sign', 'rail', 'gantry', 'pool', 'water', 'vglass', 'vmetal'];
const FAR_KEYS = ['nroad', 'walk', 'curb', 'park', 'mark', 'amark', 'acurb', 'glass', 'apt', 'shop', 'brick', 'modern', 'house', 'civic', 'roof', 'tile', 'plain', 'lot'];          // (plain: smooth painted or stone surfaces seen from afar, gable walls, chimneys, columns)
const DETAIL_KEYS = ['props', 'sign', 'rail', 'gantry', 'pool', 'water', 'vglass', 'vmetal'];          // (vglass, vmetal: the glazing and the metalwork of the fronts of the places you can walk into, venues.js)
const CASTS = new Set(['glass', 'apt', 'shop', 'brick', 'modern', 'house', 'civic', 'roof', 'tile', 'plain', 'props', 'pool', 'vmetal']);
const SIGN_POOL = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13];                              // (the ordinary shops' signs: the other cells are the places' own)
const UPV = new THREE.Vector3(0, 1, 0);                                   // (a hedge turned to face a street of the new city: newcity.js)
const snap = h => Math.max(3.5, Math.round(h / 3.5) * 3.5);

const GROUND = new Set(['nroad', 'walk', 'curb', 'park', 'mark', 'amark', 'acurb', 'lot']);            // (surfaces that follow the ground; everything else stands level on a base)
class Ctx {
  // On hilly ground every vertex of a ground surface is lifted to the height of the ground under it, and everything that stands on the ground
  // (a building, a sign, a crane) is lifted by one amount, the highest ground under its lot, with its walls carried down to the lowest.
  constructor(hilly = false) {
    this.gb = {}; for (const k of KEYS) this.gb[k] = new GB(COLORED.has(k));
    this.hilly = hilly; this.base = 0; this.drop = 0;
    if (hilly) for (const k of KEYS) { const g = this.gb[k]; if (GROUND.has(k)) { g.lift = (x, y, z) => heightBL(x, z); g.fine = 12; } else g.lift = (x, y, z) => this.base - (y < 0.35 ? this.drop : 0); }
    this.colliders = [];
    this.L = { bushes: [], trees: [], palms: [], lamps: [], poles: [], hedges: [], hydrants: [], bins: [], benches: [], sigZ: [], sigX: [], bills: [], parked: [], scans: [] };
    this.signN = 0;
  }
  H(x, z) { return this.hilly ? heightBL(x, z) : (this.baseY || 0); }
  // Everything lifted by `y`: a town on a level pad outside the city is built with the city's own pieces at its height.
  level(y) { this.baseY = y; for (const k of KEYS) this.gb[k].lift = () => y; return this; }
  setLot(lot) {
    if (!this.hilly) return; let hi = 0, lo = 1e9;
    for (const fx of [0, 0.5, 1]) for (const fz of [0, 0.5, 1]) { const h = heightBL(lot.x0 + (lot.x1 - lot.x0) * fx, lot.z0 + (lot.z1 - lot.z0) * fz); hi = Math.max(hi, h); lo = Math.min(lo, h); }
    this.base = hi; this.drop = hi - lo + 0.25;
  }
  setPoint(x, z, drop = 0.3) { if (this.hilly) { this.base = heightBL(x, z); this.drop = drop; } }
}

// Low-frequency variation on large surfaces, so the repeating texture doesn't
// show: a second, much larger sample of the same texture darkens and
// lightens big patches.
function macro(mat, scale, amount) {
  mat.onBeforeCompile = sh => {
    sh.fragmentShader = sh.fragmentShader.replace('#include <map_fragment>', `#include <map_fragment>
      { vec3 mc = texture2D(map, vMapUv * ${scale.toFixed(3)} + vec2(0.37, 0.11)).rgb;
        vec3 mc2 = texture2D(map, vMapUv * ${(scale * 0.31).toFixed(4)} + vec2(0.71, 0.53)).rgb;
        float mean = dot(texture2D(map, vec2(0.5), 16.0).rgb, vec3(0.3333)) + 1e-4;
        float m = dot(mc + mc2, vec3(0.1667)) / mean - 1.0;
        diffuseColor.rgb *= 1.0 + clamp(m, -1.0, 1.0) * ${amount.toFixed(2)}; }`);
  };
  mat.customProgramCacheKey = () => 'macro' + scale;
  return mat;
}
// A road that has been driven on for years (on top of the texture, which repeats every few metres): from where each point is in the world, so it never
// repeats and is the same every time you pass. Broad paler and darker stretches where the tarmac has faded unevenly; patches where it has been dug up
// and filled in (a rectangle of newer, darker tarmac with a sealed edge, in about one stretch in ten); dark oil drips; and a scatter of pale grit.
function roadWear(mat) {
  const prev = mat.onBeforeCompile, key = Object.prototype.hasOwnProperty.call(mat, 'customProgramCacheKey') ? mat.customProgramCacheKey() : '';
  mat.onBeforeCompile = (sh, r) => {
    if (prev) prev.call(mat, sh, r);
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vRwW;').replace('#include <project_vertex>', '#include <project_vertex>\nvRwW = (modelMatrix * vec4(transformed, 1.0)).xyz;');
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>
varying vec3 vRwW;
float rwH(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float rwN(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(rwH(i), rwH(i + vec2(1, 0)), f.x), mix(rwH(i + vec2(0, 1)), rwH(i + vec2(1, 1)), f.x), f.y); }`)
      .replace('#include <map_fragment>', `#include <map_fragment>
      { vec2 wp = vRwW.xz;
        float fade = rwN(wp * 0.03) * 0.55 + rwN(wp * 0.13 + 7.1) * 0.3 + rwN(wp * 0.6 + 3.3) * 0.15;
        vec2 sz = vec2(9.0, 4.2), c = floor(wp / sz), f = fract(wp / sz); float h = rwH(c + 0.5), e = rwH(c + 9.5);
        vec2 lo = vec2(0.08 + 0.2 * e, 0.12 + 0.15 * h), hi = vec2(0.92 - 0.25 * h, 0.88 - 0.2 * e);
        float inP = h > 0.9 ? step(lo.x, f.x) * step(f.x, hi.x) * step(lo.y, f.y) * step(f.y, hi.y) : 0.0;
        float edge = inP * (1.0 - smoothstep(0.0, 0.012, min(min(f.x - lo.x, hi.x - f.x) * sz.x, min(f.y - lo.y, hi.y - f.y) * sz.y) - 0.035));
        float oil = smoothstep(0.8, 0.93, rwN(wp * 1.3 + 1.7)) * smoothstep(0.45, 0.7, rwN(wp * 0.09 + 5.0));
        float grit = step(0.985, rwH(floor(wp * 22.0)));
        diffuseColor.rgb *= (0.86 + 0.3 * fade) * mix(1.0, 0.74, inP) * (1.0 + 0.35 * edge) * (1.0 - 0.22 * oil * (1.0 - inP)) * (1.0 + 0.4 * grit); }`);
  };
  mat.customProgramCacheKey = () => key + '|wear';
  return mat;
}
// Wet weather: puddles. Where a patch of tarmac is flooded, its roughness drops to that of still water (so the ray-traced reflections
// show up sharp and mirror-like there), it darkens, and its grain disappears, while the rest stays damp. The patches come from noise in
// world space, so they're the same every time you pass. `wet` is how much of it (0..1), `damp` darkens the rest in rain by day (the
// night streets are already tuned wet).
export const WETNESS = { wet: { value: 0 }, damp: { value: 0 }, rip: { value: 0 }, t: { value: 0 } };          // (rip: 1 while it rains, so the puddles are pocked with rain rings; t: the clock for them)
function puddles(mat, cover = 0.6, kind = '') {
  const prev = mat.onBeforeCompile, key = Object.prototype.hasOwnProperty.call(mat, 'customProgramCacheKey') ? mat.customProgramCacheKey() : (prev ? prev.toString() : '');
  mat.onBeforeCompile = (sh, r) => {
    if (prev) prev.call(mat, sh, r);
    sh.uniforms.uWet = WETNESS.wet; sh.uniforms.uDamp = WETNESS.damp; sh.uniforms.uRip = WETNESS.rip; sh.uniforms.uRipT = WETNESS.t;
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vPdW;')
      .replace('#include <begin_vertex>', `#include <begin_vertex>
        #ifdef USE_INSTANCING
          vPdW = (modelMatrix * instanceMatrix * vec4(transformed, 1.0)).xyz;
        #else
          vPdW = (modelMatrix * vec4(transformed, 1.0)).xyz;
        #endif`);
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>
      varying vec3 vPdW; uniform float uWet, uDamp, uRip, uRipT;
      float pdH(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
      float pdN(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(pdH(i), pdH(i + vec2(1.0, 0.0)), f.x), mix(pdH(i + vec2(0.0, 1.0)), pdH(i + vec2(1.0, 1.0)), f.x), f.y); }`)
      .replace('#include <roughnessmap_fragment>', `#include <roughnessmap_fragment>
        float pdn = 0.55 * pdN(vPdW.xz * 0.045) + 0.3 * pdN(vPdW.xz * 0.13 + 7.3) + 0.15 * pdN(vPdW.xz * 0.41 + 2.1);
        float dry = (1.0 - clamp(uWet, 0.0, 1.0)) * 0.22, puddle = smoothstep(${(0.66 - cover * 0.18).toFixed(3)} + dry, ${(0.73 - cover * 0.18).toFixed(3)} + dry, pdn) * clamp(uWet * 4.0, 0.0, 1.0);      // (drying after the rain: the shallow edges go first, the deep middles last)
        roughnessFactor = mix(roughnessFactor, 0.03, puddle);
        diffuseColor.rgb *= (1.0 - 0.3 * puddle) * mix(1.0, 0.74, uDamp * uWet);
        ${kind ? `
        // Wear and dirt, in world space so it is the same wherever you look: ${kind === 'road' ? 'oil and rubber stains (darker and a little smoother) and patches of different tarmac' : 'damp stains, and the odd dark spot of chewing gum'}.
        { float ws = 0.6 * pdN(vPdW.xz * 0.7) + 0.4 * pdN(vPdW.xz * 2.3 + 4.7);
          float stain = smoothstep(${kind === 'road' ? '0.58, 0.76' : '0.5, 0.7'}, ws) * (1.0 - puddle);
          diffuseColor.rgb *= 1.0 - ${kind === 'road' ? '0.38' : '0.34'} * stain;
          ${kind === 'road' ? 'roughnessFactor = mix(roughnessFactor, 0.42, stain * 0.55);' : ''}
          ${kind === 'walk' ? `vec2 gc = vPdW.xz * 16.0; vec2 gf = fract(gc) - 0.5; float gum = step(0.9955, pdH(floor(gc))) * smoothstep(0.3, 0.12, length(gf));
          diffuseColor.rgb *= 1.0 - 0.55 * gum;` : ''}
          ${kind === 'road' ? 'diffuseColor.rgb *= 1.0 + 0.06 * (pdN(vPdW.xz * 0.19 + 9.1) - 0.5);' : ''} }` : ''}`)
      .replace('#include <normal_fragment_maps>', `#include <normal_fragment_maps>
        normal = normalize(mix(normal, nonPerturbedNormal, puddle));
        if (uRip > 0.5 && puddle > 0.05) {
          // Rain rings: every cell of the road gets a drop about once a second; it spreads as a ring that fades, tilting the surface (so the reflection shivers).
          vec2 rp = vPdW.xz * 2.6, ci = floor(rp), cf = fract(rp) - 0.5;
          vec2 ce = (vec2(pdH(ci + 3.1), pdH(ci + 7.7)) - 0.5) * 0.45, dv = cf - ce;
          float rph = fract(uRipT * 0.9 + pdH(ci) * 9.0), rr = length(dv), rband = smoothstep(0.075, 0.0, abs(rr - rph * 0.5)) * (1.0 - rph) * (1.0 - rph);
          vec3 rnv = (viewMatrix * vec4(dv.x, 0.0, dv.y, 0.0)).xyz;
          normal = normalize(normal + normalize(rnv + 1e-5) * rband * 0.6 * puddle);
        }`);
  };
  mat.customProgramCacheKey = () => key + '|puddles' + cover + kind;
  return mat;
}
// The facades, made to look lived-in and weathered:
//  - Rooms behind the windows. Each window bay of the texture (a cell of the facade grid: one storey high, one bay wide) has a room behind it, drawn
//    by "interior mapping": the line of sight is followed through the glass into a box (back wall, side walls, floor and ceiling) and the surface it
//    meets is shaded, so the room has real depth and shifts as you walk past. Each room has its own wall colour and floor, furniture against the back
//    wall, sometimes blinds half down or curtains drawn; offices have rows of ceiling panels and desks, shops have shelves. By day the rooms are dim
//    (an inside seen from the street), at night the rooms whose windows are lit (the emissive map) glow with their light. Ordinary windows are clear
//    glass: little reflection looking straight in, more and more towards a glancing angle (Fresnel); the towers' glass keeps its mirror coating with
//    the offices faintly behind it.
//  - Weathering: dirt and shade at the foot of walls, grey rain streaks running down from ledges and from under each window sill, and large blotches
//    where the paint or plaster has aged differently (the facade meshes are in world coordinates).
// kind: 0 office tower, 1 apartment block, 2 shop, 3 house. grid: the texture's cells (bays across, storeys up); room: a room's width, height and depth
// in metres; sill: the height of the window sills in a storey (0..1) and the span of the window across the bay (for the streaks), or null.
//  - Depth: every facade has a height map (textures.js) and the walls are drawn with parallax occlusion mapping: the line of sight is stepped down into
//    the height field, so a window sits back in its opening with the reveal showing on the far side, a sill or a mullion stands proud, the mortar is
//    a little back from the bricks; the sun's light is stepped back up towards the sun, so the head of each opening throws a shadow into it; and the
//    recesses get less of the sky. Out to about 55 m (beyond, it is too small to see), on Medium and up, and the performance guard can turn it off.
// kind: 0 office tower, 1 apartment block, 2 shop, 3 house. grid: the texture's cells (bays across, storeys up); room: a room's width, height and depth
// in metres; sill: the height of the window sills in a storey (0..1) and the span of the window across the bay (for the streaks), or null; fac: the
// facade (its height map and the metres one copy of it covers).
const ROOM_LIGHT = TOD.night ? 0.01 : TOD.lampsOn ? 0.045 : TOD.hemiI * 0.07;           // (how bright a room looks from the street by daylight: dim)
export const FACADE = { pom: { value: Q.name === 'low' ? 0 : 1 } };
// The glass of a shop front, a door or a display window (venues.js): clear and reflective (little reflection looking straight in, more at a glancing
// angle), with the lit inside of the place behind it, by the same interior mapping as the windows, in the pane's own metres (a box's UVs run a
// quarter of a metre per unit from its corner: geom.js). The room behind is 3.4 m wide, 3.3 m high (its floor 0.6 m under the bottom of the pane: a
// display window stands on a riser) and 6 m deep; its walls are the pane's vertex colour, and it has a counter or display along the back, lit
// cases, ceiling lights, and a floor. Bright by day too: a shop is lit inside.
function shopGlass(mat) {
  mat.onBeforeCompile = sh => {
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nvarying vec2 vSgUv; varying vec3 vSgC;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvSgUv = uv * 4.0;\n#ifdef USE_COLOR\nvSgC = color;\n#else\nvSgC = vec3(0.8);\n#endif');
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>
      varying vec2 vSgUv; varying vec3 vSgC;
      float sgH(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }`)
      .replace('#include <emissivemap_fragment>', `#include <emissivemap_fragment>
        {
          vec3 N = normalize(vNormal), D = normalize(-vViewPosition), q0 = dFdx(-vViewPosition), q1 = dFdy(-vViewPosition); vec2 s0 = dFdx(vSgUv), s1 = dFdy(vSgUv);
          vec3 T = normalize(cross(q1, N) * s0.x + cross(N, q0) * s1.x + 1e-7), B = normalize(cross(q1, N) * s0.y + cross(N, q0) * s1.y + 1e-7);
          vec3 RS = vec3(3.4, 3.3, 6.0); vec2 lc = vec2(vSgUv.x, vSgUv.y + 0.6) / RS.xy; vec2 cid = floor(lc), cf = fract(lc);
          vec3 rd = vec3(dot(D, T) / RS.x, dot(D, B) / RS.y, max(-dot(D, N), 0.02) / RS.z);                 // (the line of sight, into the room, in room units; D runs from the eye to the glass)
          vec3 ro = vec3(cf, 0.0);
          vec3 tt = vec3(rd.x > 0.0 ? (1.0 - ro.x) / rd.x : -ro.x / min(rd.x, -1e-5), rd.y > 0.0 ? (1.0 - ro.y) / rd.y : -ro.y / min(rd.y, -1e-5), 1.0 / rd.z);
          float t = min(min(tt.x, tt.y), tt.z); vec3 h = clamp(ro + rd * t, 0.0, 1.0); float r1 = sgH(cid + 3.1), lamp = 0.0;
          vec3 wall = vSgC, col;
          // Goods on shelves: rows of little coloured blocks (a different colour for each), on the back wall above a counter and the length of the side walls.
          #define GOODS(u, v) mix(wall * 0.55, vec3(0.25 + 0.6 * sgH(floor(vec2(u * 14.0, v * 9.0)) + cid), 0.22 + 0.5 * sgH(floor(vec2(u * 14.0, v * 9.0)) + cid + 5.3), 0.2 + 0.45 * sgH(floor(vec2(u * 14.0, v * 9.0)) + cid + 9.1)), step(0.3, fract(v * 9.0)) * step(0.15, fract(u * 14.0)))
          // What kind of place (in the hundredths of the colour's red: venues.js): 0 a shop, 1 a jeweller, 2 a gym, 3 an office or a front desk.
          float style = floor(fract(vSgC.r * 100.0 + 0.001) * 4.0 + 0.1);
          vec3 floorC = style == 2.0 ? vec3(0.07, 0.07, 0.075) : style == 1.0 ? vec3(0.32, 0.27, 0.22) : vec3(0.28, 0.26, 0.24);
          if (t == tt.z) {
            col = wall;
            if (style == 0.0) { if (h.y < 0.3) col = vec3(0.16, 0.15, 0.14); if (h.y > 0.27 && h.y < 0.31) col = vec3(1.4, 1.3, 1.1); if (h.y > 0.36 && h.y < 0.76) col = GOODS(h.x, h.y); }
            else if (style == 1.0) { vec2 nc = vec2(fract(h.x * 3.0), h.y); if (abs(nc.x - 0.5) < 0.3 && nc.y > 0.36 && nc.y < 0.62) { col = vec3(0.9, 0.82, 0.7) * 1.4; if (abs(nc.x - 0.5) < 0.1 && abs(nc.y - 0.47) < 0.05) col = vec3(2.2, 1.7, 0.9); } if (h.y < 0.3) col = vec3(0.1, 0.07, 0.06); }
            else if (style == 2.0) { if (h.y > 0.12 && h.y < 0.68) col = mix(vec3(0.5, 0.55, 0.6), vec3(0.75, 0.8, 0.85), fract(h.x * 1.7 + 0.3)); if (h.y > 0.12 && h.y < 0.4 && fract(h.x * 6.0) < 0.12) col = vec3(0.05); if (h.y > 0.7 && h.y < 0.78) col = vec3(0.95, 0.75, 0.15); }
            else { if (h.y > 0.38 && h.y < 0.6 && abs(fract(h.x * 2.0) - 0.5) < 0.3) col = vec3(0.55, 0.45, 0.3); if (h.y < 0.3) col = vec3(0.3, 0.32, 0.36); }
          }
          else if (t == tt.y) { col = rd.y < 0.0 ? floorC * (0.85 + 0.15 * step(0.5, fract(h.x * 6.0))) : vec3(0.85); if (rd.y > 0.0 && abs(fract(h.x * 2.0) - 0.5) < 0.18 && abs(fract(h.z * 3.0) - 0.5) < 0.12) lamp = 1.0; }
          else {
            col = wall * 0.85;
            if (style == 0.0 && h.z > 0.15 && h.y > 0.05 && h.y < 0.72) col = GOODS(h.z, h.y);
            if (style == 1.0 && h.y > 0.3 && h.y < 0.62 && fract(h.z * 3.0) < 0.75) col = vec3(0.35, 0.22, 0.14) * (h.y > 0.58 ? 2.5 : 1.0);
            if (style == 2.0 && h.y < 0.5 && fract(h.z * 2.5) < 0.55) col = vec3(0.08, 0.08, 0.09) + vec3(0.6) * step(0.92, fract(h.y * 6.0));
          }
          // In front of the back wall, partway in (a plane at 30% of the depth): a shop's counter, a jeweller's lit glass case, a gym's machine, a front desk.
          { float tc = 0.3 / rd.z; vec3 hc = ro + rd * tc;
            if (tc < t && abs(hc.x - 0.5) < 0.33) {
              if (style == 2.0) { float fx = fract(hc.x * 3.0); if (hc.y < 0.45 && (fx < 0.08 || fx > 0.92 || abs(hc.y - 0.12) < 0.025 || abs(hc.y - 0.42) < 0.02)) { col = vec3(0.06, 0.06, 0.07); h = hc; } }
              else if (hc.y < 0.3) { col = style == 1.0 ? (hc.y > 0.22 ? vec3(2.0, 1.8, 1.4) : vec3(0.08, 0.06, 0.05)) : hc.y > 0.27 ? vec3(1.3, 1.25, 1.1) : mix(vec3(0.12, 0.1, 0.09), wall * 0.4, step(0.5, fract(hc.x * 5.0 + r1))); h = hc; }
            } }
          vec3 dd = vec3(min(h.x, 1.0 - h.x), min(h.y, 1.0 - h.y), 1.0 - h.z); float mid = dd.x + dd.y + dd.z - min(dd.x, min(dd.y, dd.z)) - max(dd.x, max(dd.y, dd.z));
          col *= (0.6 + 0.4 * smoothstep(0.0, 0.15, mid)) * mix(1.05, 0.6, h.z);
          vec3 room = col * ${(TOD.night ? 0.85 : TOD.lampsOn ? 0.6 : 0.24).toFixed(2)} + lamp * vec3(${TOD.night || TOD.lampsOn ? '2.2, 2.1, 1.9' : '1.2, 1.15, 1.05'});          // (by day a shop is darker than the street, and its window mostly a reflection)
          float Fr = 0.04 + 0.96 * pow(1.0 - clamp(dot(-D, N), 0.0, 1.0), 5.0);
          totalEmissiveRadiance += room * (1.0 - Fr);
        }`);
  };
  mat.customProgramCacheKey = () => 'shopGlass1';
  return mat;
}                    // (the depth: on, or off on Low and when the performance guard needs it)
const DEPTH = 0.3, POM_R = Q.name === 'ultra' ? ['70.0', '120.0'] : ['32.0', '55.0'], POM_N = Q.name === 'ultra' ? 18 : 12;          // (Ultra, on a PC: the depth out to 120 m, in finer steps)
                                                                       // metres from the outermost face (height 1) to the deepest (0)
function facadeFx(mat, kind, grid, room, sill, clear, fac) {
  const f = v => v.toFixed(3), TEXM = `vec2(${f(fac.w)}, ${f(fac.h)})`, grad = (chunk, from) => THREE.ShaderChunk[chunk].split(from).join(from.replace('texture2D(', 'textureGrad(').replace(/v\w+Uv \)/, 'pUv, fGx, fGy )'));     // (a chunk with its texture lookup moved to the parallax coordinates, sampled with the true gradients)
  mat.onBeforeCompile = sh => {
    sh.uniforms.tHeight = { value: fac.heightMap }; sh.uniforms.uPom = FACADE.pom;
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vWP;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvWP = transformed;');
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>
      varying vec3 vWP; uniform sampler2D tHeight; uniform float uPom;
      #define fcQ (floor(vColor.rgb * 255.0 + 0.5) / 255.0)          // (the building's own colour, to pick its random numbers by: rounded, as the rounding error across a wall would make a different number of every pixel)
      vec2 pUv, fGx, fGy; vec3 fT, fB, fN; float fH = 1.0, fDepth = 0.0;
      float gmH(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
      float gmN(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(gmH(i), gmH(i + vec2(1.0, 0.0)), f.x), mix(gmH(i + vec2(0.0, 1.0)), gmH(i + vec2(1.0, 1.0)), f.x), f.y); }
      ${kind === 0 ? `// Each tower its own (from its colour, which city.js jitters per building): the tint of its glass, and what its walls are made of between the panes:
      // a full curtain wall, ribbon windows over solid spandrel panels, or deep vertical fins. fcPanel: 1 where this pixel is panel, not glass.
      vec3 fcTint, fcPanelC; float fcV, fcPanel = 0.0;
      void fcSetup(vec2 uv, vec3 vc) {
        float b = gmH(floor(vc.rg * 517.0 + vc.b * 91.0 + 0.5) * vec2(0.37, 1.13));
        float tb = fract(b * 7.31); fcV = fract(b * 3.17);
        fcTint = tb < 0.2 ? vec3(0.62, 0.78, 0.92) : tb < 0.36 ? vec3(0.6, 0.82, 0.74) : tb < 0.52 ? vec3(0.95, 0.76, 0.55) : tb < 0.7 ? vec3(0.9, 0.92, 0.95) : tb < 0.85 ? vec3(0.42, 0.46, 0.52) : vec3(0.98, 0.88, 0.62);
        float pb = fract(b * 13.7);
        fcPanelC = pb < 0.3 ? vec3(0.13, 0.14, 0.15) : pb < 0.55 ? vec3(0.78, 0.78, 0.76) : pb < 0.75 ? vec3(0.55, 0.36, 0.26) : vec3(0.72, 0.66, 0.55);
        vec2 cf = fract(uv * vec2(${f(grid[0])}, ${f(grid[1])}));
        if (fcV > 0.4 && fcV < 0.72) fcPanel = 1.0 - smoothstep(0.3, 0.32, cf.y);                                     // ribbon windows: a solid band under each
        else if (fcV >= 0.72) fcPanel = max(1.0 - smoothstep(0.07, 0.09, cf.x), smoothstep(0.91, 0.93, cf.x) * step(0.5, fract(b * 29.0)));   // fins: the edge of each bay
      }` : ''}`)
      .replace('void main() {', `void main() {
        // Parallax occlusion: the wall's own frame (along it, up it, out of it) from how the position and the texture coordinates change across the pixel.
        pUv = vMapUv; fGx = dFdx(vMapUv); fGy = dFdy(vMapUv);
        fN = inverseTransformDirection(vNormal, viewMatrix);
        { vec3 dp1 = dFdx(vWP), dp2 = dFdy(vWP), dp2p = cross(dp2, fN), dp1p = cross(fN, dp1);
          fT = normalize(dp2p * fGx.x + dp1p * fGy.x + 1e-7); fB = normalize(dp2p * fGx.y + dp1p * fGy.y + 1e-7); }
        fDepth = ${f(DEPTH)} * uPom * (1.0 - smoothstep(${POM_R[0]}, ${POM_R[1]}, length(vViewPosition)));
        if (fDepth > 0.001) {
          vec3 Vw = normalize(cameraPosition - vWP), Vt = vec3(dot(Vw, fT), dot(Vw, fB), dot(Vw, fN));
          vec2 duv = -Vt.xy / max(Vt.z, 0.2) * fDepth / ${TEXM} / ${POM_N}.0, cuv = vMapUv;
          float ls = 1.0 / ${POM_N}.0, cur = 1.0, hh = textureGrad(tHeight, cuv, fGx, fGy).r;
          for (int i = 0; i < ${POM_N}; i++) { if (hh >= cur) break; cur -= ls; cuv += duv; hh = textureGrad(tHeight, cuv, fGx, fGy).r; }
          vec2 puv = cuv - duv; float ph = textureGrad(tHeight, puv, fGx, fGy).r;
          float d1 = max(hh - cur, 0.0), d0 = max(cur + ls - ph, 0.0), t = d0 / max(d0 + d1, 1e-4);
          pUv = mix(puv, cuv, t); fH = clamp(mix(cur + ls, cur, t), 0.0, 1.0);
        }`)
      .replace('#include <roughnessmap_fragment>', grad('roughnessmap_fragment', 'texture2D( roughnessMap, vRoughnessMapUv )'))
      .replace('#include <metalnessmap_fragment>', grad('metalnessmap_fragment', 'texture2D( metalnessMap, vMetalnessMapUv )'))
      .replace('#include <normal_fragment_maps>', grad('normal_fragment_maps', 'texture2D( normalMap, vNormalMapUv )') + (kind === 0 ? `
        // Real tower glass is never quite flat: each pane bows a little and sits a hair off true, so the reflection of the sky and the buildings
        // round it breaks up pane by pane (half a bay wide, a storey high). The solid panels do not.
        fcSetup(pUv, fcQ);
        { float gq = smoothstep(0.3, 0.55, metalnessFactor) * (1.0 - fcPanel);
          if (gq > 0.001) {
            vec2 pc = pUv * vec2(${f(grid[0] * 2)}, ${f(grid[1])}), pid = floor(pc), pf = fract(pc) - 0.5;
            float a = gmH(pid + fcQ.rg * 37.0) - 0.5, c = gmH(pid + fcQ.gb * 53.0 + 4.0) - 0.5;
            vec3 Tn = normalize(tbn[0]), Bn = normalize(tbn[1]);
            normal = normalize(normal + (Tn * (a * 0.9 + pf.x * 0.7) + Bn * (c * 0.9 + pf.y * 0.5)) * 0.055 * gq);
          } }` : ''))
      .replace('#include <lights_fragment_end>', `#include <lights_fragment_end>
        if (fDepth > 0.001) {
          // In a recess: less of the sky (it is shut in on four sides), and the sun only where the head and sides of the opening let it in.
          reflectedLight.indirectDiffuse *= mix(0.5, 1.0, smoothstep(0.25, 0.85, fH)); reflectedLight.indirectSpecular *= mix(0.6, 1.0, smoothstep(0.25, 0.85, fH));
          #if NUM_DIR_LIGHTS > 0
          if (fH < 0.97) {
            vec3 Lw = normalize((vec4(directionalLights[0].direction, 0.0) * viewMatrix).xyz), Lt = vec3(dot(Lw, fT), dot(Lw, fB), dot(Lw, fN));
            if (Lt.z > 0.02) {
              vec2 dl = Lt.xy / max(Lt.z, 0.12) * fDepth / ${TEXM}; float shd = 1.0;
              for (int i = 1; i <= 6; i++) { float sx = float(i) / 6.0 * (1.0 - fH); if (textureGrad(tHeight, pUv + dl * sx, fGx, fGy).r > fH + sx + 0.015) { shd = 0.15; break; } }
              reflectedLight.directDiffuse *= shd; reflectedLight.directSpecular *= shd;
            }
          }
          #endif
        }`)
      .replace('#include <map_fragment>', grad('map_fragment', 'texture2D( map, vMapUv )') + `
        diffuseColor.rgb *= mix(0.55, 1.0, smoothstep(0.0, 4.5, vWP.y));
        { float along = vWP.x * 1.7 + vWP.z * 2.3;                                   // (which way a wall runs does not matter: the streaks are cut from the position along it)
          float st = gmN(vec2(along * 3.1, vWP.y * 0.11)) * 0.65 + gmN(vec2(along * 9.0 + 3.0, vWP.y * 0.23)) * 0.35;
          float streak = smoothstep(0.56, 0.9, st) * smoothstep(2.0, 12.0, vWP.y) * 0.22;
          float tonal = gmN(vec2(along * 0.45, vWP.y * 0.05 + 7.0)) * 0.6 + gmN(vec2(along * 0.12 + 3.0, vWP.y * 0.02)) * 0.4;
          diffuseColor.rgb *= (1.0 - streak) * (0.88 + 0.2 * tonal);
          ${sill ? `{ vec2 sc = pUv * vec2(${f(grid[0])}, ${f(grid[1])}); vec2 sf = fract(sc), si = floor(sc);          // (a dark streak under each sill)
            float under = ${f(sill[0])} - sf.y, wx = smoothstep(${f(sill[1])}, ${f(sill[1] + 0.03)}, sf.x) * (1.0 - smoothstep(${f(sill[2] - 0.03)}, ${f(sill[2])}, sf.x));
            float drip = gmN(vec2(sf.x * 26.0 + si.x * 7.0, si.y * 3.1)) * gmN(vec2(sf.x * 9.0 + si.y, si.x));
            float len = 0.15 + 0.5 * gmH(si + 0.5);
            diffuseColor.rgb *= 1.0 - step(0.0, under) * (1.0 - smoothstep(0.0, len, under)) * wx * drip * 0.5; }` : ''}
        }`)
      .replace('#include <emissivemap_fragment>', grad('emissivemap_fragment', 'texture2D( emissiveMap, vEmissiveMapUv )') + `
        {
          float gk = smoothstep(0.3, 0.55, metalnessFactor);
          ${kind === 0 ? `if (fcPanel > 0.001) {                                                       // the solid panels: painted metal, stone or terracotta, matt-ish, a little weathered
            float pn = 0.9 + 0.2 * gmN(vWP.xz * 0.7 + vWP.y * 0.3);
            diffuseColor.rgb = mix(diffuseColor.rgb, fcPanelC * pn, fcPanel); metalnessFactor = mix(metalnessFactor, 0.15, fcPanel); roughnessFactor = mix(roughnessFactor, 0.55, fcPanel);
            totalEmissiveRadiance *= 1.0 - fcPanel; gk *= 1.0 - fcPanel; }
          diffuseColor.rgb *= mix(vec3(1.0), fcTint, gk);                             // (the glass's own tint: its coating colours what it reflects)` : ''}
          if (gk > 0.001) {
            vec2 cell = pUv * vec2(${f(grid[0])}, ${f(grid[1])}), cid = floor(cell), cf = fract(cell);
            vec3 D = normalize(-vViewPosition), Tn = normalize(tbn[0]), Bn = normalize(tbn[1]), Nn = normalize(tbn[2]);
            vec3 rd = vec3(dot(D, Tn) / ${f(room[0])}, dot(D, Bn) / ${f(room[1])}, max(-dot(D, Nn), 0.02) / ${f(room[2])});
            vec3 ro = vec3(cf, 0.0);
            vec3 tt = vec3(rd.x > 0.0 ? (1.0 - ro.x) / rd.x : -ro.x / min(rd.x, -1e-5), rd.y > 0.0 ? (1.0 - ro.y) / rd.y : -ro.y / min(rd.y, -1e-5), 1.0 / rd.z);
            float t = min(min(tt.x, tt.y), tt.z);
            vec3 h = clamp(ro + rd * t, 0.0, 1.0);
            vec2 rid = cid + floor(fcQ.rg * 40.0 + 0.5) * 3.0;                    // (the building's colour, rounded, so every pixel of a room draws the same numbers)
            float r1 = gmH(rid), r2 = gmH(rid + 7.13), r3 = gmH(rid + 13.7), r4 = gmH(rid + 21.9);
            vec3 wallC = mix(vec3(0.78, 0.74, 0.66), vec3(0.6, 0.64, 0.66), r1);
            if (r2 > 0.82) wallC = vec3(0.7, 0.55, 0.42); else if (r2 < 0.1) wallC = vec3(0.56, 0.6, 0.52);
            vec3 floorC = r3 < 0.5 ? vec3(0.36, 0.25, 0.16) : r3 < 0.8 ? vec3(0.32, 0.31, 0.32) : vec3(0.52, 0.48, 0.42);
            vec3 col; float lamp = 0.0;
            if (t == tt.z) {                                                           // the back wall, and what stands against it
              col = wallC;
              ${kind === 2 ? `if (fract(h.y * 5.0) < 0.12 && h.y < 0.8) col = vec3(0.3, 0.27, 0.24); else if (h.y < 0.8) col = mix(vec3(0.5, 0.2, 0.15), vec3(0.2, 0.35, 0.5), gmH(floor(vec2(h.x * 9.0, h.y * 5.0)) + rid));` :
              kind === 0 ? `if (h.y < 0.22 && fract(h.x * 2.0 + r1) < 0.7) col = vec3(0.42, 0.42, 0.44); if (h.y > 0.22 && h.y < 0.36 && fract(h.x * 2.0 + r1) < 0.55) col = vec3(0.3, 0.32, 0.36);` :
              `float fx0 = 0.12 + r3 * 0.4, fw = 0.28 + r1 * 0.22;
              if (h.y < 0.22 + r2 * 0.08 && h.x > fx0 && h.x < fx0 + fw) col = mix(vec3(0.3, 0.22, 0.18), vec3(0.45, 0.47, 0.5), r4);
              if (abs(h.y - 0.6) < 0.08 && abs(h.x - 0.28 - r2 * 0.44) < 0.09) col = mix(vec3(0.4, 0.3, 0.25), vec3(0.3, 0.4, 0.5), r1);
              if (r4 > 0.7 && h.x > 0.78 && h.y < 0.72) col = vec3(0.42, 0.3, 0.2);`}
            } else if (t == tt.y) {
              col = rd.y < 0.0 ? floorC : vec3(0.86, 0.85, 0.82);
              ${kind === 0 ? `if (rd.y > 0.0) lamp = step(0.4, r3) * (1.0 - smoothstep(0.13, 0.18, abs(fract(h.x * 2.0) - 0.5))) * (1.0 - smoothstep(0.09, 0.13, abs(fract(h.z * 3.0) - 0.5)));` : `if (rd.y > 0.0 && length(vec2(h.x - 0.5, h.z - 0.45)) < 0.07) lamp = 1.0;`}
              ${kind === 0 ? `if (rd.y < 0.0 && fract(h.z * 3.0 + 0.2) < 0.3 && fract(h.x * 2.0 + r1) < 0.7) col = vec3(0.5, 0.48, 0.45);` : ''}
            } else {
              col = wallC * 0.86;
              ${kind === 2 ? `if (fract(h.y * 5.0) < 0.12 && h.y < 0.8) col = vec3(0.3, 0.27, 0.24);` : ''}
            }
            vec3 dd = vec3(min(h.x, 1.0 - h.x), min(h.y, 1.0 - h.y), 1.0 - h.z);
            float mid = dd.x + dd.y + dd.z - min(dd.x, min(dd.y, dd.z)) - max(dd.x, max(dd.y, dd.z));
            col *= (0.55 + 0.45 * smoothstep(0.0, 0.16, mid)) * mix(1.15, 0.5, h.z);  // (dark in the corners; light falls off away from the window)
            vec3 lit = texture2D(emissiveMap, (cid + vec2(cf.x, 0.62)) / vec2(${f(grid[0])}, ${f(grid[1])}), 3.0).rgb;
            vec3 roomRad = col * (${f(ROOM_LIGHT)} + lit * emissive * 0.85) + lamp * (${kind === 0 ? f(TOD.night ? 0.1 : 0.26) + ' + ' : ''}lit * emissive * 1.6);      // (the ceiling panels are on in some offices all day; a home's lamp only when its window is lit)
            // Blinds or curtains in front of the room, just behind the glass.
            if (r4 < 0.3 && cf.y > 1.0 - r2 * 0.6) roomRad = mix(vec3(0.62, 0.6, 0.55), vec3(0.5, 0.52, 0.55), r1) * (0.75 + 0.25 * step(0.4, fract(cf.y * 40.0))) * (${f(ROOM_LIGHT * 1.6)} + lit * emissive * 0.8);
            else if (r4 > 0.86 && abs(cf.x - 0.5) > 0.3 - r3 * 0.1) roomRad = mix(vec3(0.6, 0.45, 0.35), vec3(0.75, 0.72, 0.65), r2) * (0.8 + 0.2 * sin(cf.x * 90.0)) * (${f(ROOM_LIGHT * 1.4)} + lit * emissive * 0.85);
            float cosT = clamp(dot(-D, Nn), 0.0, 1.0), Fr = 0.04 + 0.96 * pow(1.0 - cosT, 5.0);
            ${clear ? `metalnessFactor = mix(metalnessFactor, 0.0, gk); roughnessFactor = mix(roughnessFactor, 0.06, gk); diffuseColor.rgb = mix(diffuseColor.rgb, vec3(0.02), gk);
            totalEmissiveRadiance = mix(totalEmissiveRadiance, roomRad * (1.0 - Fr), gk);` :
            `totalEmissiveRadiance = mix(totalEmissiveRadiance, roomRad * (1.0 - Fr) * 0.55 + totalEmissiveRadiance * 0.25, gk);`}
          }
        }`);
  };
  mat.customProgramCacheKey = () => 'facade7-' + kind + grid + room + sill + clear + fac.w + fac.h;
  return mat;
}

const frame = () => new Promise(r => requestAnimationFrame(() => setTimeout(r, 0)));

export class City {
  constructor(scene) {
    this.scene = scene;
    this.group = new THREE.Group(); scene.add(this.group);
    this.regions = new Map(); this.sites = []; this.job = null; this.deadline = 0; this.version = 0; this.parkCache = []; this.parkVersion = -1;
    this.sig = { Z: 'G', X: 'R' };
  }

  // Textures and materials (done once, with progress messages).
  async init(progress = () => {}) {
    const step = async (msg, fn) => { progress(msg); await frame(); return fn(); };
    const asp = await step('Paving the roads…', T.asphalt);
    const con = await step('Laying the pavements…', T.concrete);
    const grass = await step('Growing the grass…', T.ground);
    const facG = await step('Glazing the towers…', T.facadeGlass);
    const facM = await step('Casting concrete…', T.facadeModern);
    const facA = await step('Plastering apartments…', T.facadeApartment);
    const facB = await step('Laying brick…', T.facadeBrick);
    const facS = await step('Fitting shop fronts…', T.facadeShop);
    const facH = await step('Building houses…', T.facadeHouse);
    const facC = await step('Carving stone…', T.facadeCivic);
    const misc = await step('Hanging the signs…', () => ({ roof: T.roofTex(), tile: T.roofTileTex(), plain: T.plainTex(), rail: T.railTex(), sign: T.signAtlas(), gantry: T.gantryAtlas() }));
    this.tx = { asp, con, grass };
    await step('Gathering the scans…', loadScanModels);
    this.props = makeProps();
    const std = o => new THREE.MeshStandardMaterial(o);
    const fac = (f, ei, env, fx) => facadeFx(std({
      map: f.map, emissiveMap: f.emissiveMap, roughnessMap: f.ormMap, metalnessMap: f.ormMap, normalMap: f.normalMap, normalScale: new THREE.Vector2(1, 1),
      emissive: 0xffffff, emissiveIntensity: ei, vertexColors: true, metalness: 1, roughness: 1, envMapIntensity: env,
    }), ...fx, f);
    // Road and pavement materials come from these so that the bridges (which must not be cut by the river) can have their own copies.
    const makeWalk = () => { const w = macro(std({ color: 0xc2b8b4, map: con.map, normalMap: con.normalMap, roughness: TOD.wet ? 0.62 : 0.92, envMapIntensity: TOD.wet ? 1.5 : 1 }), 0.06, 0.3); attachSSR(w, { range: 70, rough: 0.7, unless: HAS_MIRROR ? 'gMirK > 0.5' : '' }); puddles(w, 0.45, 'walk'); return attachMirror(w); };
    const makeAsphalt = () => { const a = roadWear(macro(std({ color: new THREE.Color(TOD.road).multiplyScalar(TOD.wet ? 1 : 0.78), map: asp.map, roughnessMap: asp.roughnessMap, normalMap: asp.normalMap, normalScale: TOD.wet ? new THREE.Vector2(0.4, 0.4) : new THREE.Vector2(0.55, 0.55), roughness: TOD.wet ? 0.4 : 0.79, metalness: 0, envMapIntensity: TOD.wet ? 2.0 : 0.85 }), 0.045, 0.35)); attachSSR(a, { range: 90, rough: 0.64, unless: HAS_MIRROR ? 'gMirK > 0.5' : '' }); puddles(a, 0.7, 'road'); return attachMirror(a); };
    this.makeWalk = makeWalk; this.makeAsphalt = makeAsphalt;
    const a2c = Q.msaa > 0;
    const m = this.mat = {
      walk: makeWalk(),
      curb: std({ color: 0xc8c0bc, map: con.map, roughness: 0.9 }),
      park: std({ color: 0x8fa070, map: grass, roughness: 1, vertexColors: true }),
      mark: std({ vertexColors: true, color: 0xd4d2cc, roughness: 0.82, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }),
      // (the rooms behind the windows: kind, the texture's grid of bays and storeys, a room's size, where the sills are, clear glass or a mirror coating)
      glass: fac(facG, TOD.windows, 1.5, [0, [4, 4], [4, 3.5, 7], null, false]), modern: fac(facM, TOD.windows, 1.3, [0, [4, 4], [4, 3.5, 7], null, false]),
      apt: fac(facA, TOD.windows * 1.05, 0.8, [1, [4, 4], [4, 3.5, 4.5], [0.26, 0.24, 0.76], true]),
      brick: fac(facB, TOD.windows * 1.05, 0.7, [1, [4, 4], [4, 3.5, 4.5], [0.25, 0.26, 0.74], true]),
      shop: fac(facS, TOD.lampsOn ? 2.0 : 0.3, 0.8, [2, [3, 1], [4, 5.25, 6], null, true]), house: fac(facH, TOD.windows * 1.05, 0.8, [3, [2, 2], [4, 3, 4], null, true]),
      civic: fac(facC, TOD.windows * 1.05, 0.8, [1, [4, 4], [4, 3.5, 5], [0.14, 0.25, 0.75], true]),          // (the bank and the museum: ashlar, tall windows in stone surrounds)
      roof: std({ map: misc.roof, vertexColors: true, roughness: 0.95 }),
      tile: std({ map: misc.tile, normalMap: misc.tile.normalMap, normalScale: new THREE.Vector2(1.1, 1.1), vertexColors: true, roughness: 0.82 }),
      plain: std({ map: misc.plain, color: new THREE.Color(1.28, 1.28, 1.28), vertexColors: true, roughness: 0.86 }),          // (the texture is near white, ~0.78 in linear terms: `color` makes up for it, so a colour given to `plain` is the colour seen)
      lot: std({ color: 0x8a8486, map: asp.map, roughnessMap: asp.roughnessMap, roughness: 1 }),
      props: std({ map: misc.plain, color: new THREE.Color(1.28, 1.28, 1.28), vertexColors: true, roughness: 0.78, metalness: 0 }),          // (painted panels, stone, render: matt, with the fine grain of a real surface; the metal parts are vmetal)
      vmetal: std({ vertexColors: true, roughness: 0.4, metalness: 1, envMapIntensity: 1.0 }),          // (brushed aluminium, brass, steel: frames, handles, push bars)
      vglass: attachSSR(shopGlass(std({ vertexColors: true, color: 0x050607, roughness: 0.04, metalness: 0, envMapIntensity: 2.4 })), { range: 60, rough: 0.2, view: 90 }),
      pool: std({ vertexColors: true, roughness: 0.35, metalness: 0 }),
      water: poolMaterial(TOD.lampsOn, rippleTex()),
      sign: std({ map: misc.sign, emissiveMap: misc.sign, emissive: 0xffffff, emissiveIntensity: TOD.signs, roughness: 0.5, side: THREE.DoubleSide }),
      rail: std({ map: misc.rail, ...(a2c ? { alphaTest: 0.5, alphaToCoverage: true } : { transparent: true, depthWrite: false, alphaTest: 0.03 }), side: THREE.DoubleSide, roughness: 0.5, metalness: 0.4 }),     // (without multisampling the bars are blended, not cut out: cut out, a railing a little way off broke into shimmering moiré)
      gantry: std({ map: misc.gantry, emissiveMap: misc.gantry, emissive: 0xffffff, emissiveIntensity: 0.35, roughness: 0.6, side: THREE.DoubleSide }),
    };
    for (const k of ['glass', 'modern', 'shop']) attachSSR(m[k], { range: 110, rough: 0.45, view: 160, strength: 0.85 });
    attachSSR(m.water, { range: 60, rough: 0.3, view: 90 });
    m.asphalt = makeAsphalt();
    m.nroad = makeAsphalt();                                                     // (the new city's bridge decks: asphalt over the river, where the big plane is cut away)
    m.amark = std({ vertexColors: true, color: 0xd4d2cc, roughness: 0.82, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }); m.acurb = std({ color: 0xc8c0bc, map: con.map, roughness: 0.9 });      // (the markings and kerb of the roads cut across the grid: never cut away themselves)
    m.hillAsphalt = makeAsphalt();
    for (const a of [m.asphalt, m.hillAsphalt]) if (a === m.asphalt) { a.polygonOffset = true; a.polygonOffsetFactor = 1; a.polygonOffsetUnits = 1; }          // (the flat plane is pushed back a little, so the ground of a hilly region, which is at the true height, always wins over it)
    this.style = {
      glass: { fac: facG, pal: GLASS }, modern: { fac: facM, pal: MODERN }, apt: { fac: facA, pal: STUCCO },
      brick: { fac: facB, pal: BRICK }, shop: { fac: facS, pal: SHOP }, house: { fac: facH, pal: HOUSE }, civic: { fac: facC, pal: [new THREE.Color(0.86, 0.82, 0.74)] },
    };
    // The road surface: one big plane under everything.
    const ground = new GB(); ground.flat(-EDGE, -EDGE, EDGE, EDGE, -0.05, 10);          // (a few centimetres down, so that the ground of a hilly region, which is exactly at the true height, always wins)
    const gm = new THREE.Mesh(ground.geometry(), m.asphalt); gm.receiveShadow = Q.shadows; gm.layers.enable(2); gm.frustumCulled = false;
    this.group.add(gm); this.ground = gm;
    // The hills, for the far view: a coarse mesh a little under the ground of the regions that are loaded (which has all the detail), so the hills
    // show from a distance too, even where the buildings aren't built.
    {
      const cell = 60, nc = Math.round(2 * EDGE / cell), x0 = -EDGE, z0 = -EDGE, pos = [], idx = [], nor = [], at = new Map();
      const vid = (i, j) => { const k = i * 4096 + j; let v = at.get(k); if (v === undefined) { const x = x0 + i * cell, z = z0 + j * cell, e = 4, gx = (heightBL(x + e, z) - heightBL(x - e, z)) / (2 * e), gz = (heightBL(x, z + e) - heightBL(x, z - e)) / (2 * e), l = Math.hypot(gx, 1, gz); v = pos.length / 3; pos.push(x, heightBL(x, z) - 0.45, z); nor.push(-gx / l, 1 / l, -gz / l); at.set(k, v); } return v; };
      for (let j = 0; j < nc; j++) for (let i = 0; i < nc; i++) {
        const xa = x0 + i * cell, za = z0 + j * cell; if (!hillyArea(xa, za, xa + cell, za + cell) || !(heightBL(xa, za) + heightBL(xa + cell, za) + heightBL(xa, za + cell) + heightBL(xa + cell, za + cell) > 0)) continue;
        const a = vid(i, j), b = vid(i + 1, j), c2 = vid(i, j + 1), d = vid(i + 1, j + 1); idx.push(a, c2, b, b, c2, d);
      }
      if (idx.length) {
        const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3)); g.setIndex(idx);
        const hm = new THREE.Mesh(g, new THREE.MeshStandardMaterial({ color: 0x4a4a4e, roughness: 1 })); hm.layers.enable(2); hm.frustumCulled = false; this.group.add(hm); this.coarseHills = hm;
      }
    }
  }

  allMaterials() {
    const out = [];
    const add = o => { for (const v of Object.values(o)) { if (v && v.isMaterial) out.push(v); else if (v && typeof v === 'object') add(v); } };
    add(this.mat); add(this.props.mat); if (this.matCut) add(this.matCut); if (this.matRoad) add(this.matRoad);
    return out;
  }

  // --- Streaming ----------------------------------------------------------------
  regionAt(x, z) { return [clamp(Math.floor((x + N * SP) / REGION), 0, NR - 1), clamp(Math.floor((z + N * SP) / REGION), 0, NR - 1)]; }
  // The road surface of a hilly region: a mesh on the real height, a cell every 12 m (the pavements and everything else are on top of it).
  hillGround(ri, rj) {
    const n = 30, step = REGION / n, x0 = -N * SP + ri * REGION, z0 = -N * SP + rj * REGION, w = n + 1, pos = new Float32Array(w * w * 3), nor = new Float32Array(w * w * 3), uv = new Float32Array(w * w * 2), idx = [];
    for (let j = 0; j <= n; j++) for (let i = 0; i <= n; i++) {
      const x = x0 + i * step, z = z0 + j * step, k = j * w + i, gx = (heightBL(x + 2, z) - heightBL(x - 2, z)) / 4, gz = (heightBL(x, z + 2) - heightBL(x, z - 2)) / 4, l = Math.hypot(gx, 1, gz);
      pos[k * 3] = x; pos[k * 3 + 1] = heightBL(x, z); pos[k * 3 + 2] = z; nor[k * 3] = -gx / l; nor[k * 3 + 1] = 1 / l; nor[k * 3 + 2] = -gz / l; uv[k * 2] = x / 10; uv[k * 2 + 1] = -z / 10;
    }
    for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) { const a = j * w + i, b = a + 1, c = a + w, d = c + 1; idx.push(a, c, b, b, c, d); }
    const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.BufferAttribute(pos, 3)); g.setAttribute('normal', new THREE.BufferAttribute(nor, 3)); g.setAttribute('uv', new THREE.BufferAttribute(uv, 2)); g.setIndex(idx); g.computeBoundingSphere();
    const m = new THREE.Mesh(g, this.mat.hillAsphalt); m.receiveShadow = Q.shadows; m.layers.enable(2); return m;
  }
  nearRiver(ri, rj) {
    const x0 = -N * SP + ri * REGION, z0 = -N * SP + rj * REGION;
    return inRiverBox(x0 + REGION / 2, z0 + REGION / 2, REGION / 2 + 40);
  }
  regionCenter(ri, rj) { return [-N * SP + (ri + 0.5) * REGION, -N * SP + (rj + 0.5) * REGION]; }

  // Build every region within `radius` of (x, z) before the first frame.
  async loadAround(x, z, radius, progress = () => {}) {
    const [pi, pj] = this.regionAt(x, z), list = [];
    for (let ri = Math.max(0, pi - radius); ri <= Math.min(NR - 1, pi + radius); ri++)
      for (let rj = Math.max(0, pj - radius); rj <= Math.min(NR - 1, pj + radius); rj++) list.push([ri, rj, Math.hypot(ri - pi, rj - pj)]);
    list.sort((a, b) => a[2] - b[2]);
    this.deadline = Infinity; this.dropJob();
    for (let k = 0; k < list.length; k++) {
      const [ri, rj] = list[k];
      if (!this.regions.has(ri + ',' + rj)) { const gen = this.genRegion(ri, rj); let r; do { r = gen.next(); } while (!r.done); this.finish(ri, rj, r.value); }
      progress(`Building the city… ${Math.round((k + 1) / list.length * 100)}%`);
      await frame();
    }
  }

  // The same, all at once (a short hitch): for jumping to somewhere far away.
  loadNow(x, z, radius) {
    const [pi, pj] = this.regionAt(x, z); this.deadline = Infinity; this.dropJob();
    for (let ri = Math.max(0, pi - radius); ri <= Math.min(NR - 1, pi + radius); ri++) for (let rj = Math.max(0, pj - radius); rj <= Math.min(NR - 1, pj + radius); rj++) {
      if (this.regions.has(ri + ',' + rj)) continue;
      const gen = this.genRegion(ri, rj); let r; do { r = gen.next(); } while (!r.done); this.finish(ri, rj, r.value);
    }
  }

  // The street lamps near the camera, for the light in the air under them (air.js).
  airLamps(air, p) {
    const col = TOD.night ? [0.2, 0.145, 0.085] : [0.13, 0.085, 0.045];
    const put = r => { if (!r.street) return; r.street.forEach((it, i) => {
      const dx = it[0] - p.x, dz = it[1] - p.z; if (dx * dx + dz * dz > 110 * 110 || r.dark.has(i)) return;
      air.add(it[0] + Math.sin(it[2]) * 2.9, (it[3] || 0) + 8.25 + (r.Hh ? r.Hh(it[0], it[1]) : r.y0), it[1] + Math.cos(it[2]) * 2.9, col[0], col[1], col[2], 11, 0, -1, 0, 0.55);
    }); };
    for (const r of this.regions.values()) { const [cx, cz] = this.regionCenter(r.ri, r.rj); if (Math.abs(cx - p.x) < REGION / 2 + 110 && Math.abs(cz - p.z) < REGION / 2 + 110) put(r); }
    for (const s of this.sites) if (s.region) put(s.region);
  }
  // Hides what is further than `far` from (x, z), for the drawing of the street reflected in a wet road (mirror.js): small things sooner than buildings.
  thin(x, z, far, hide) {
    for (const r of this.regions.values()) {
      const [cx, cz] = this.regionCenter(r.ri, r.rj), d = Math.hypot(Math.max(Math.abs(x - cx) - REGION / 2, 0), Math.max(Math.abs(z - cz) - REGION / 2, 0));
      if (d > far * 0.25) { hide(r.detail); hide(r.trees); } if (d > far * 2) hide(r.far);
    }
  }
  update(x, z, budget = 4) {
    const [pi, pj] = this.regionAt(x, z), lr = Q.loadR;
    for (const [k, r] of this.regions) {
      if (Math.max(Math.abs(r.ri - pi), Math.abs(r.rj - pj)) > lr + 1) this.unload(k, r);
      else {
        const [cx, cz] = this.regionCenter(r.ri, r.rj);
        const dist = Math.hypot(Math.max(Math.abs(x - cx) - REGION / 2, 0), Math.max(Math.abs(z - cz) - REGION / 2, 0));
        r.detail.visible = dist < Q.detailR; r.trees.visible = dist < Q.treeR;
      }
    }
    if (this.job && Math.max(Math.abs(this.job.ri - pi), Math.abs(this.job.rj - pj)) > lr + 1) this.dropJob();
    const t0 = performance.now(); this.deadline = t0 + budget;
    while (performance.now() < this.deadline) {
      if (!this.job) {
        let best = null, bd = 1e9;
        for (let ri = Math.max(0, pi - lr); ri <= Math.min(NR - 1, pi + lr); ri++) for (let rj = Math.max(0, pj - lr); rj <= Math.min(NR - 1, pj + lr); rj++) {
          if (this.regions.has(ri + ',' + rj)) continue;
          const d = Math.hypot(ri - pi, rj - pj); if (d < bd) { bd = d; best = [ri, rj]; }
        }
        if (!best) return;
        const ctx = this.newCtx(best[0], best[1]);
        this.job = { ri: best[0], rj: best[1], ctx, gen: this.genRegion(best[0], best[1], ctx), made: false };
      }
      const r = this.job.gen.next();
      if (!r.done) continue;
      if (!this.job.made) { this.job.made = true; this.job.gen = this.finishGen(this.job.ri, this.job.rj, this.job.ctx); }       // (the pieces are built, now hand them to the scene: in steps too)
      else this.job = null;
    }
  }
  // Give up on the region being built (the player has gone far from it): its colliders were already put in the street, so take them out.
  dropJob() { if (this.job) { removeColliders(this.job.ctx.colliders); this.job = null; } }

  unload(k, r) {
    this.group.remove(r.group);
    r.group.traverse(o => { if (o.isInstancedMesh) o.dispose(); else if (o.geometry) o.geometry.dispose(); });
    removeColliders(r.colliders);
    this.regions.delete(k); this.version++;
  }

  setSignals(state) {
    this.sig = state;
    for (const r of this.regions.values()) for (const ax of ['Z', 'X']) for (const k of ['R', 'A', 'G']) { const m = r.lamps[ax][k]; if (m) m.visible = state[ax] === k; }
  }
  parkedList() {
    if (this.parkVersion !== this.version) { this.parkCache = []; for (const r of this.regions.values()) for (const p of r.parked) this.parkCache.push(p); for (const s of this.sites) for (const p of s.parked) this.parkCache.push(p); this.parkVersion = this.version; }
    return this.parkCache;
  }

  // --- Making a region ---------------------------------------------------------------
  newCtx(ri, rj) { const x0 = -N * SP + ri * REGION, z0 = -N * SP + rj * REGION; return new Ctx(hillyArea(x0, z0, x0 + REGION, z0 + REGION)); }
  *genRegion(ri, rj, ctx = this.newCtx(ri, rj)) {
    if (NET.on) { const x0 = -N * SP + ri * REGION, z0 = -N * SP + rj * REGION; yield* netRegion(this, ctx, x0, z0, x0 + REGION, z0 + REGION, addCollider, brkKey); return ctx; }       // (the new city: newcity.js)
    for (let bi = 0; bi < R; bi++) for (let bj = 0; bj < R; bj++) {
      yield* this.genBlock(ctx, -N + ri * R + bi, -N + rj * R + bj);
      yield;
    }
    yield* this.avenues(ctx, ri, rj);
    return ctx;
  }

  finish(ri, rj, ctx) { const g = this.finishGen(ri, rj, ctx); while (!g.next().done); }
  // Hand a built region to the scene. Turning the pieces into meshes and instanced props is a few milliseconds of work (more on a tablet), so it is
  // done in steps too, with a look at the clock between them (`this.deadline` is Infinity when everything is wanted at once).
  *finishGen(ri, rj, ctx, site = false) {
    const over = () => performance.now() > this.deadline;
    if (!site && this.regions.has(ri + ',' + rj)) this.unload(ri + ',' + rj, this.regions.get(ri + ',' + rj));         // (never two of the same region)
    const region = { ri, rj, group: new THREE.Group(), far: new THREE.Group(), detail: new THREE.Group(), trees: new THREE.Group(), colliders: ctx.colliders, parked: ctx.L.parked, lamps: { Z: {}, X: {} }, street: ctx.L.lamps, dark: new Set(), Hh: ctx.hilly ? heightBL : null, y0: ctx.baseY || 0 };
    region.group.add(region.far, region.detail, region.trees);
    const mesh = (k, grp, far, set = null) => {
      const gb = ctx.gb[k]; if (!gb.count) return;
      const m = new THREE.Mesh(gb.geometry(), set && set[k] ? set[k] : this.mat[k]);
      m.castShadow = CASTS.has(k) && Q.shadows; m.receiveShadow = Q.shadows && k !== 'sign';
      if (far) m.layers.enable(2);
      grp.add(m);
    };
    if (ctx.hilly) region.far.add(this.hillGround(ri, rj));
    const rx0 = -N * SP + ri * REGION, rz0 = -N * SP + rj * REGION;
    const set = site ? null : this.matCut && this.nearRiver(ri, rj) ? this.matCut : this.matRoad && nearAvenueArea(rx0, rz0, rx0 + REGION, rz0 + REGION) ? this.matRoad : null;       // (only regions by the river or a road across the grid need materials that cut it away)
    for (const k of FAR_KEYS) { mesh(k, region.far, true, set); if (over()) yield; }
    for (const k of DETAIL_KEYS) { mesh(k, region.detail, false); if (over()) yield; }
    const P = this.props, L = ctx.L;
    const m4 = new THREE.Matrix4(), q = new THREE.Quaternion(), v = new THREE.Vector3(), s = new THREE.Vector3(), up = new THREE.Vector3(0, 1, 0);
    const inst = (geom, mat, list, place, cast, grp, tint) => {
      if (!list.length) return null;
      const im = new THREE.InstancedMesh(geom, mat, list.length);
      const rnd = mulberry32(list.length * 977 + Math.floor(list[0][0]));
      const c = new THREE.Color();
      list.forEach((it, n) => { place(it, rnd); im.setMatrixAt(n, m4); if (tint) { tint(c, rnd); im.setColorAt(n, c); } });
      im.castShadow = cast && Q.shadows; im.receiveShadow = false; im.computeBoundingSphere(); grp.add(im); return im;
    };
    const Hh = ctx.hilly ? heightBL : ctx.baseY ? () => ctx.baseY : () => 0;
    const atN = (x, y, z, yaw, sc) => { q.setFromAxisAngle(up, yaw); s.set(sc, sc, sc); v.set(x, y, z); m4.compose(v, q, s); };
    const at = (x, y, z, yaw, sc) => atN(x, y + Hh(x, z), z, yaw, sc);
    const placeTree = (t, rnd) => { const sc = t[2]; q.setFromAxisAngle(up, rnd() * 6.28); s.set(sc * (0.86 + rnd() * 0.32), sc * (0.9 + rnd() * 0.26), sc * (0.86 + rnd() * 0.32)); v.set(t[0], t[3] + Hh(t[0], t[1]), t[1]); m4.compose(v, q, s); };   // (no two crowns the same shape)
    const leaf = (c, rnd) => { const r = rnd(); c.setRGB(0.8 + r * 0.35, 0.88 + r * 0.2, 0.75 + r * 0.2); };
    inst(P.geo.treeCore, P.mat.treeCore, L.trees, placeTree, true, region.trees);
    inst(P.geo.treeCards, P.mat.treeCards, L.trees, placeTree, true, region.trees, leaf);
    inst(P.geo.bushCore, P.mat.bushCore, L.bushes, placeTree, false, region.trees);
    inst(P.geo.bushCards, P.mat.bushCards, L.bushes, placeTree, false, region.trees, leaf);
    // Flowering shrubs: about 4 bushes in 10 carry flowers (hot pink, red, orange, violet or white), the rest are plain green.
    const FLOWERS = [[3.2, 0.45, 1.2], [3.4, 0.2, 0.3], [3.6, 1.4, 0.25], [1.9, 0.5, 2.6], [3.0, 2.6, 0.9], [3.4, 3.2, 2.4]];
    inst(P.geo.bushBloom, P.mat.bushBloom, L.bushes.filter((b, i) => (i * 7 + 3) % 5 < 2), placeTree, false, region.trees, (c, rnd) => { const f = FLOWERS[(rnd() * FLOWERS.length) | 0]; c.setRGB(f[0], f[1], f[2]); });
    inst(P.geo.palmTrunk, P.mat.palmTrunk, L.palms, placeTree, true, region.trees);
    inst(P.geo.palmFronds, P.mat.palmFronds, L.palms, placeTree, true, region.trees, leaf);
    if (over()) yield;
    const placeYaw = it => at(it[0], it[3], it[1], it[2], 1);
    const ims = { lamp: [], pole: [], hydrant: [], bin: [], bench: [] };
    const keep = (k, im) => { if (im) ims[k].push(im); return im; };
    keep('lamp', inst(P.geo.lamp, P.mat.lamp, L.lamps, placeYaw, true, region.detail));
    keep('lamp', inst(P.geo.bulb, P.mat.bulb, L.lamps, placeYaw, false, region.detail));
    if (TOD.lampsOn) { const pm = keep('lamp', inst(P.geo.pool, P.mat.pool, L.lamps, it => at(it[0], 0.03, it[1], it[2], 1), false, region.detail)); if (pm) pm.renderOrder = 1; }
    keep('pole', inst(P.geo.pole, P.mat.pole, L.poles, placeYaw, true, region.detail));
    inst(P.geo.hedge, P.mat.hedge, L.hedges, it => { if (it[4]) q.setFromAxisAngle(UPV, it[4]); else q.identity(); s.set(it[2], 0.95, it[3]); v.set(it[0], CURB + Hh(it[0], it[1]), it[1]); m4.compose(v, q, s); }, true, region.detail);
    keep('hydrant', inst(P.geo.hydrant, P.mat.hydrant, L.hydrants, placeYaw, false, region.detail));
    keep('bin', inst(P.geo.bin, P.mat.bin, L.bins, placeYaw, false, region.detail));
    keep('bench', inst(P.geo.bench, P.mat.bench, L.benches, placeYaw, false, region.detail));
    if (over()) yield;
    inst(P.geo.billFrame, P.mat.billFrame, L.bills, it => atN(it.x, it.y, it.z, it.yaw, 1), true, region.far);
    inst(P.geo.billFace, P.mat.billFace, L.bills, it => atN(it.x, it.y, it.z, it.yaw, 1), false, region.far);
    if (L.scans.length) placeScans(region.detail, L.scans);                                     // (the scanned people, fronts and the wreck: scanlife.js)
    // Wires between neighbouring poles on the same pavement.
    const pts = [];
    for (let i = 1; i < L.poles.length; i++) {
      const a = L.poles[i - 1], b = L.poles[i];
      if (a[4] !== b[4]) continue;
      const ox = Math.cos(a[2]), oz = -Math.sin(a[2]);
      for (const off of [-1.1, 0, 1.1]) {
        const y0 = CURB + (off === 0 ? 10.6 : 10.28), S = 9, ha = Hh(a[0], a[1]), hb = Hh(b[0], b[1]);
        for (let k = 0; k < S; k++) {
          const t0 = k / S, t1 = (k + 1) / S;
          const Pt = t => [a[0] + (b[0] - a[0]) * t + ox * off, y0 + ha + (hb - ha) * t - 0.7 * 4 * t * (1 - t), a[1] + (b[1] - a[1]) * t + oz * off];
          // each piece of wire is two crossed ribbons 2.4 cm wide (one up and down, one side to side), so it can be seen from any side
          const A = Pt(t0), B = Pt(t1), dx = B[0] - A[0], dz = B[2] - A[2], dl = Math.hypot(dx, dz) || 1, nx = -dz / dl * 0.012, nz = dx / dl * 0.012;
          pts.push(A[0], A[1] - 0.012, A[2], A[0], A[1] + 0.012, A[2], B[0], B[1] + 0.012, B[2], A[0], A[1] - 0.012, A[2], B[0], B[1] + 0.012, B[2], B[0], B[1] - 0.012, B[2],
            A[0] - nx, A[1], A[2] - nz, A[0] + nx, A[1], A[2] + nz, B[0] + nx, B[1], B[2] + nz, A[0] - nx, A[1], A[2] - nz, B[0] + nx, B[1], B[2] + nz, B[0] - nx, B[1], B[2] - nz);
        }
      }
    }
    if (over()) yield;
    if (pts.length) { const wg = new THREE.BufferGeometry(); wg.setAttribute('position', new THREE.Float32BufferAttribute(pts, 3)); region.detail.add(new THREE.Mesh(wg, P.mat.wire)); }
    // Traffic signals: a pole and arm, two heads, and a red, amber and green lamp on each.
    const all = [...L.sigZ, ...L.sigX];
    inst(P.geo.sigPole, P.mat.sigDark, all, it => at(it[0], CURB, it[1], it[2], 1), true, region.detail);
    inst(P.geo.sigArm, P.mat.sigDark, all, it => { q.setFromAxisAngle(up, it[2]); s.set(1, 1, it[3]); v.set(it[0], CURB + Hh(it[0], it[1]), it[1]); m4.compose(v, q, s); }, true, region.detail);
    const fwd = new THREE.Vector3();
    const heads = { Z: [], X: [] };
    for (const [ax, list] of [['Z', L.sigZ], ['X', L.sigX]]) for (const it of list) for (const f of [0.55, 0.95]) heads[ax].push([it[0], it[1], it[2], it[3] * f]);
    const placeHead = (h, dy = 0, dxl = 0) => {
      q.setFromAxisAngle(up, h[2]); fwd.set(Math.sin(h[2]), 0, Math.cos(h[2]));
      v.set(h[0] + fwd.x * h[3] + Math.cos(h[2]) * dxl, CURB + 5.5 + dy + Hh(h[0], h[1]), h[1] + fwd.z * h[3] - Math.sin(h[2]) * dxl); s.set(1, 1, 1); m4.compose(v, q, s);
    };
    inst(P.geo.sigHead, P.mat.sigHead, [...heads.Z, ...heads.X], h => placeHead(h), true, region.detail);
    for (const ax of ['Z', 'X']) for (const [k, dy] of [['R', 0.3], ['A', 0], ['G', -0.3]]) {
      const lm = inst(P.geo.sigLamp, P.mat.sigLamp[k], heads[ax], h => placeHead(h, dy, 0.17), false, region.detail);
      if (lm) { lm.visible = this.sig[ax] === k; region.lamps[ax][k] = lm; }
    }
    for (const c of ctx.colliders.slice()) if (c.brk) { c.brk.ims = ims[c.brk.kind]; c.brk.region = region; if (BROKEN.has(c.brk.key)) breakProp(c); }   // (things already smashed stay smashed)
    if (site) return region;                                                      // (a site outside the city is added to the scene by towns.js)
    this.group.add(region.group);
    this.regions.set(ri + ',' + rj, region); this.version++;
  }
  // Build a site outside the city from a context filled with the city's pieces (see towns.js): its meshes and instanced props, not yet in the scene.
  buildSite(ctx) { const g = this.finishGen(null, null, ctx, true); let r; do { r = g.next(); } while (!r.done); return r.value; }
  newCtx0(y) { return new Ctx(false).level(y); }

  // --- One block: pavement, furniture, road markings and buildings --------------------
  *genBlock(ctx, i, j) {
    const rnd = mulberry32(Math.imul(i + 1000, 73856093) ^ Math.imul(j + 1000, 19349663));
    const b = blockRect(i, j), gb = ctx.gb, L = ctx.L;
    const park = isPark(i, j);
    const ix0 = b.x0 + SIDEWALK, ix1 = b.x1 - SIDEWALK, iz0 = b.z0 + SIDEWALK, iz1 = b.z1 - SIDEWALK;
    const cx = (b.x0 + b.x1) / 2, cz = (b.z0 + b.z1) / 2, d = Math.max(Math.abs(cx), Math.abs(cz));
    const zone = d < 520 ? 'down' : d < 1000 ? 'mid' : d < 1500 ? 'low' : 'sub';
    ctx.cur = [i, j]; ctx.old = oldTown(i, j);

    // The pavement slab, with rounded corners and a kerb round it.
    const pad = roundedRect(b.x0, b.z0, b.x1, b.z1, CORNER, 5);
    gb.walk.cap(pad, CURB, 6, WHITE);
    gb.curb.extrude(pad, 0, CURB, 4.5, 4.5, WHITE, 0, true);
    this.outerStrip(ctx, i, j, b, rnd);
    if (performance.now() > this.deadline) yield;

    // Street furniture along the four sides of the block.
    const sides = [
      { line: i, axis: 'x', c: b.x0, from: b.z0, to: b.z1, out: -1 },
      { line: i + 1, axis: 'x', c: b.x1, from: b.z0, to: b.z1, out: 1 },
      { line: j, axis: 'z', c: b.z0, from: b.x0, to: b.x1, out: -1 },
      { line: j + 1, axis: 'z', c: b.z1, from: b.x0, to: b.x1, out: 1 },
    ];
    for (const [si, s] of sides.entries()) {
      if (performance.now() > this.deadline) yield;
      const blvd = isBlvd(s.line), len = s.to - s.from, nLamps = Math.max(2, Math.round(len / 34));
      for (let n = 0; n < nLamps; n++) {
        const t = s.from + 8 + (len - 16) * (n / (nLamps - 1)), p = s.c + s.out * -0.8;
        const yaw = s.axis === 'x' ? (s.out < 0 ? -Math.PI / 2 : Math.PI / 2) : (s.out < 0 ? Math.PI : 0);
        const [x, z] = s.axis === 'x' ? [p, t] : [t, p];
        if (!wet(x, z, 3)) { L.lamps.push([x, z, yaw, CURB]); addCollider({ type: 'circ', x, z, r: 0.25, brk: { kind: 'lamp', i: L.lamps.length - 1, yaw, key: brkKey(x, z) } }, ctx.colliders); }
        if (n < nLamps - 1) {
          const r2 = rnd(), tq = t + (len - 16) / (nLamps - 1) * 0.28;
          const [qx, qz] = s.axis === 'x' ? [s.c - s.out * 0.7, tq] : [tq, s.c - s.out * 0.7];
          if (wet(qx, qz, 3)) { /* nothing in the water */ }
          else if (r2 < 0.12) { L.hydrants.push([qx, qz, 0, CURB]); addCollider({ type: 'circ', x: qx, z: qz, r: 0.3, brk: { kind: 'hydrant', i: L.hydrants.length - 1, yaw: 0, key: brkKey(qx, qz) } }, ctx.colliders); }
          else if (r2 < 0.3) { const by = rnd() * 6; L.bins.push([qx, qz, by, CURB]); addCollider({ type: 'circ', x: qx, z: qz, r: 0.3, brk: { kind: 'bin', i: L.bins.length - 1, yaw: by, key: brkKey(qx, qz) } }, ctx.colliders); }
          else if (r2 < 0.38 && blvd && !wet(...(s.axis === 'x' ? [s.c - s.out * 3.9, tq] : [tq, s.c - s.out * 3.9]), 3)) { const [bx, bz] = s.axis === 'x' ? [s.c - s.out * 3.9, tq] : [tq, s.c - s.out * 3.9]; L.benches.push([bx, bz, yaw + Math.PI, CURB]); addCollider({ type: 'circ', x: bx, z: bz, r: 0.55, brk: { kind: 'bench', i: L.benches.length - 1, yaw: yaw + Math.PI, key: brkKey(bx, bz) } }, ctx.colliders); }
        }
        if (!blvd && s.out > 0 && n % 2 === 0 && !wet(...(s.axis === 'x' ? [s.c - s.out * 4.3, t] : [t, s.c - s.out * 4.3]), 3)) {
          const pp = s.c - s.out * 4.3, [px, pz] = s.axis === 'x' ? [pp, t] : [t, pp];
          L.poles.push([px, pz, s.axis === 'x' ? 0 : Math.PI / 2, CURB, i + ',' + j + ',' + si]); addCollider({ type: 'circ', x: px, z: pz, r: 0.25, brk: { kind: 'pole', i: L.poles.length - 1, yaw: s.axis === 'x' ? 0 : Math.PI / 2, key: brkKey(px, pz) } }, ctx.colliders);
        }
        if (n < nLamps - 1) {
          const tm = t + (len - 16) / (nLamps - 1) / 2, pt = s.c - s.out * 2.6;
          const [tx, tz] = s.axis === 'x' ? [pt, tm] : [tm, pt];
          if (blvd) { if ((n + i + j) % 3 === 2) this.tree(ctx, tx, tz, 1.1 + rnd() * 0.5, CURB, false); else this.tree(ctx, tx, tz, 0.9 + rnd() * 0.35, CURB, true); if (!wet(tx, tz, 4)) L.bushes.push([tx + (rnd() - 0.5) * 3, tz + (rnd() - 0.5) * 3, 0.8 + rnd() * 0.6, CURB]); }
          else if (rnd() < 0.8) this.tree(ctx, tx, tz, 0.85 + rnd() * 0.5, CURB, false);
        }
      }
    }

    // The roads this block owns: the avenue on its west side, the street on its
    // north side, and (on the far edge of the map) the ring roads.
    if (performance.now() > this.deadline) yield;
    this.segment(ctx, 'x', i, j, rnd); this.segment(ctx, 'z', j, i, rnd);
    if (performance.now() > this.deadline) yield;
    if (i === N - 1) this.segment(ctx, 'x', N, j, rnd);
    if (j === N - 1) this.segment(ctx, 'z', N, i, rnd);
    this.junction(ctx, i, j);
    if (i === N - 1) this.junction(ctx, N, j);
    if (j === N - 1) this.junction(ctx, i, N);
    if (i === N - 1 && j === N - 1) this.junction(ctx, N, N);

    const lm = landmarkAt(i, j);
    if (lm && lm !== 'wheel') { if (lm === 'cathedral') this.square(ctx, b, rnd); return; }                     // (landmarks.js builds it)
    const sg = signatureAt(i, j);
    if (sg) { this.signature(ctx, { x0: ix0, z0: iz0, x1: ix1, z1: iz1 }, sg, rnd); return; }                       // a skyscraper that fills the block
    if (plazaAt(i, j)) { this.plaza(ctx, { x0: ix0, z0: iz0, x1: ix1, z1: iz1 }, rnd); return; }
    if (park) {
      const lawn = roundedRect(ix0, iz0, ix1, iz1, 3, 4);
      gb.park.cap(lawn, CURB + 0.03, 18, GRASS_TINT);
      gb.curb.extrude(lawn, CURB, CURB + 0.03, 4.5, 4.5, WHITE, 0, true);
      const mx = (ix0 + ix1) / 2, mz = (iz0 + iz1) / 2;
      gb.walk.flat(ix0, mz - 1.6, ix1, mz + 1.6, CURB + 0.05, 6, WHITE); gb.walk.flat(mx - 1.6, iz0, mx + 1.6, iz1, CURB + 0.05, 6, WHITE);
      for (let k = 0; k < 40; k++) {
        const bx = ix0 + 4 + rnd() * (ix1 - ix0 - 8), bz = iz0 + 4 + rnd() * (iz1 - iz0 - 8);
        if (Math.abs(bx - mx) > 3 && Math.abs(bz - mz) > 3 && !wet(bx, bz, 3) && !(landmarkAt(i, j) && Math.abs(bx - mx) < 32 && Math.abs(bz - mz) < 16)) L.bushes.push([bx, bz, 0.9 + rnd() * 0.9, CURB + 0.03]);
      }
      for (let k = 0; k < 44; k++) {
        const x = ix0 + 6 + rnd() * (ix1 - ix0 - 12), z = iz0 + 6 + rnd() * (iz1 - iz0 - 12);
        if (Math.abs(x - mx) < 4 || Math.abs(z - mz) < 4) continue;
        if (landmarkAt(i, j) && Math.abs(x - mx) < 32 && Math.abs(z - mz) < 16) continue;               // (room for the wheel)
        this.tree(ctx, x, z, 1.0 + rnd() * 0.8, CURB + 0.03, rnd() < 0.25);
      }
      for (let k = 0; k < 6; k++) { const px = k < 3 ? mx + 3 : mx - 3, pz = mz - 24 + k * 16; if (!wet(px, pz, 4)) L.benches.push([px, pz, k < 3 ? -Math.PI / 2 : Math.PI / 2, CURB + 0.05]); }
      if (helipadAt(i, j)) this.helipad(ctx, mx, mz);              // (after everything random in the park, so nothing else moves)
      return;
    }

    // Buildings on lots.
    const houseBlock = zone === 'sub' ? hash3(i, j, 5) < 0.93 : zone === 'low' ? hash3(i, j, 5) < 0.5 : false;
    const maxLot = zone === 'down' ? 60 : zone === 'mid' ? 44 : houseBlock ? 30 : 36;
    const lots = []; subdivide({ x0: ix0, z0: iz0, x1: ix1, z1: iz1 }, maxLot, rnd, lots);
    // A car dealership's block: its showroom takes the big enough lot on the named face nearest the named point (grid.js DEALERS).
    const dl = dealerAt(i, j); let dealerLot = null;
    if (dl) {
      let bd = 1e9;
      for (const lot of lots) {
        const w = lot.x1 - lot.x0, d = lot.z1 - lot.z0, on = dl.dir[0] ? (dl.dir[0] < 0 ? lot.x0 - ix0 < 0.5 : ix1 - lot.x1 < 0.5) : (dl.dir[1] < 0 ? lot.z0 - iz0 < 0.5 : iz1 - lot.z1 < 0.5);
        if (!on || Math.min(w, d) < 24 || Math.max(w, d) < 30 || this.nearWater(lot)) continue;
        const c = dl.dir[0] ? (lot.z0 + lot.z1) / 2 : (lot.x0 + lot.x1) / 2, sc = Math.abs(c - dl.at); if (sc < bd) { bd = sc; dealerLot = lot; }
      }
    }
    for (const lot of lots) {
      ctx.setLot(lot);
      if (this.nearWater(lot)) { this.riverLot(ctx, lot, rnd); continue; }
      if (yield* this.avenueLot(ctx, lot, zone, d, rnd)) continue;
      const faces = [];
      if (lot.x0 - ix0 < 0.5) faces.push({ dir: [-1, 0], line: i, axis: 'x' });
      if (ix1 - lot.x1 < 0.5) faces.push({ dir: [1, 0], line: i + 1, axis: 'x' });
      if (lot.z0 - iz0 < 0.5) faces.push({ dir: [0, -1], line: j, axis: 'z' });
      if (iz1 - lot.z1 < 0.5) faces.push({ dir: [0, 1], line: j + 1, axis: 'z' });
      if (lot === dealerLot) { const fi = faces.findIndex(f => f.dir[0] === dl.dir[0] && f.dir[1] === dl.dir[1]); buildVenue(this, ctx, lot, [faces[fi], ...faces.filter((_, k) => k !== fi)], zone, 'dealer', rnd); if (performance.now() > this.deadline) yield; continue; }
      const onBlvd = faces.some(f => isBlvd(f.line)), hz = hash3(Math.round(lot.x0), Math.round(lot.z0), 61);
      // (banks: about one big lot in fourteen downtown and in the middle city, one in twenty-five further out, and now and then one in the suburbs)
      const civic = faces.length && !houseBlock && lot.x1 - lot.x0 > 22 && lot.z1 - lot.z0 > 22 ? (zone === 'down' || zone === 'mid' ? (hz < 0.07 ? 'bank' : hz < 0.09 ? 'hotel' : hz < 0.105 ? 'cinema' : null) : zone === 'low' && hz < 0.04 ? 'bank' : zone === 'sub' && hz < 0.02 ? 'bank' : null) : null;
      const vk = !civic && !houseBlock ? venueKindFor(zone, lot, faces) : null;
      if (civic) this.civic(ctx, lot, faces, zone, civic, rnd);
      else if (vk === 'museum') this.civic(ctx, lot, faces, zone, 'museum', rnd);
      else if (vk) buildVenue(this, ctx, lot, faces, zone, vk, rnd);
      else if (!houseBlock && zone !== 'sub' && !faces.length === false && hz > 0.97 && lot.x1 - lot.x0 > 26) this.construction(ctx, lot, faces, rnd);
      else if (houseBlock && !onBlvd) this.addHouse(ctx, lot, faces, rnd);
      else if (!faces.length && (zone === 'low' || zone === 'sub') && rnd() < 0.4) this.parkingLot(ctx, lot, rnd);
      else this.addBuilding(ctx, lot, faces, zone, d, onBlvd, rnd);
      if (performance.now() > this.deadline) yield;
    }
  }

  // Is any part of this lot close to the water? (Samples round the edge and across the middle.)
  nearWater(lot) {
    if (!inRiverBox((lot.x0 + lot.x1) / 2, (lot.z0 + lot.z1) / 2, 140)) return false;
    for (const fx of [0, 0.25, 0.5, 0.75, 1]) for (const fz of [0, 0.25, 0.5, 0.75, 1]) if (riverSdf(lot.x0 + (lot.x1 - lot.x0) * fx, lot.z0 + (lot.z1 - lot.z0) * fz) < 12) return true;
    return false;
  }
  // The land beside the water: a lawn with a gravel walk along the quay, trees, bushes and benches looking out over the river.
  riverLot(ctx, lot, rnd) {
    if (ctx.cur && docksBlock(ctx.cur[0], ctx.cur[1])) return this.dockLot(ctx, lot, rnd);
    const G = ctx.gb, L = ctx.L, lw = lot.x1 - lot.x0, ld = lot.z1 - lot.z0;
    G.park.cap(rectPoly({ x0: lot.x0 + 0.3, z0: lot.z0 + 0.3, x1: lot.x1 - 0.3, z1: lot.z1 - 0.3 }), CURB + 0.03, 18, GRASS_TINT);
    const n = Math.round(lw * ld / 150);
    for (let k = 0; k < n; k++) {
      const x = lot.x0 + 2 + rnd() * (lw - 4), z = lot.z0 + 2 + rnd() * (ld - 4), d = riverSdf(x, z);
      if (d < 5.5) continue;
      if (rnd() < 0.3) { if (!wet(x, z, 3)) L.bushes.push([x, z, 0.8 + rnd() * 0.8, CURB + 0.03]); } else this.tree(ctx, x, z, 0.95 + rnd() * 0.7, CURB + 0.03, rnd() < 0.3);
    }
    // benches along the quay, facing the water
    for (let k = 0; k < Math.round((lw + ld) / 40); k++) {
      const x = lot.x0 + 1 + rnd() * (lw - 2), z = lot.z0 + 1 + rnd() * (ld - 2), d = riverSdf(x, z);
      if (d < 2.6 || d > 4.2) continue;
      const gx = riverSdf(x + 1, z) - riverSdf(x - 1, z), gz = riverSdf(x, z + 1) - riverSdf(x, z - 1), yaw = Math.atan2(-gx, -gz);       // looking at the water
      L.benches.push([x, z, yaw, CURB + 0.03]); addCollider({ type: 'circ', x, z, r: 0.55, brk: { kind: 'bench', i: L.benches.length - 1, yaw, key: brkKey(x, z) } }, ctx.colliders);
    }
  }

  tree(ctx, x, z, sc, y, palm) {
    if (wet(x, z, 2.5)) return;
    (palm ? ctx.L.palms : ctx.L.trees).push([x, z, sc, y]);
    addCollider({ type: 'circ', x, z, r: palm ? 0.4 : 0.45 }, ctx.colliders);
  }
  // A helipad (rides.js: the helicopter waits on it): the trees cleared from a square round it, a concrete pad, a yellow ring and an H.
  helipad(ctx, x, z) {
    const G = ctx.gb, R = 15, y = CURB + 0.06, yellow = new THREE.Color(0.95, 0.76, 0.12), conc = new THREE.Color(0.62, 0.62, 0.6);
    this.clearTrees(ctx, x - R - 2, z - R - 2, x + R + 2, z + R + 2);
    for (let i = ctx.L.benches.length - 1; i >= 0; i--) { const p = ctx.L.benches[i]; if (Math.abs(p[0] - x) < 12.5 && Math.abs(p[1] - z) < 12.5) ctx.L.benches.splice(i, 1); }      // (the park's benches on the pad: they have no colliders, and nothing after them in this block has been numbered yet)
    G.walk.flat(x - 12, z - 12, x + 12, z + 12, y, 6, conc);
    // The paint, as the road markings are painted (the marking material takes the colour and sits just over what is under it).
    for (let k = 0; k < 40; k++) { const a = k / 40 * Math.PI * 2, px = x + Math.cos(a) * 10, pz = z + Math.sin(a) * 10; G.mark.flat(px - 0.45, pz - 0.45, px + 0.45, pz + 0.45, y + 0.02, 10, yellow); }
    G.mark.flat(x - 3.2, z - 4.2, x - 2.0, z + 4.2, y + 0.02, 10, yellow); G.mark.flat(x + 2.0, z - 4.2, x + 3.2, z + 4.2, y + 0.02, 10, yellow); G.mark.flat(x - 2.0, z - 0.6, x + 2.0, z + 0.6, y + 0.02, 10, yellow);
  }
  // Take the street trees, palms and bushes out of a rectangle (and the trees' colliders with them): the pavement in front of the steps of a bank.
  clearTrees(ctx, x0, z0, x1, z1) {
    const inR = p => p[0] > x0 && p[0] < x1 && p[1] > z0 && p[1] < z1, gone = [];
    for (const key of ['trees', 'palms', 'bushes']) { const a = ctx.L[key]; for (let i = a.length - 1; i >= 0; i--) if (inR(a[i])) { if (key !== 'bushes') gone.push(a[i]); a.splice(i, 1); } }
    if (!gone.length) return;
    const cs = ctx.colliders.filter(c => c.type === 'circ' && !c.brk && gone.some(t => t[0] === c.x && t[1] === c.z));
    removeColliders(cs); for (const c of cs) ctx.colliders.splice(ctx.colliders.indexOf(c), 1);
  }

  // A strip of pavement and palms beyond the ring road, on the edges of the map.
  outerStrip(ctx, i, j, b, rnd) {
    const S = 6, gb = ctx.gb;
    const add = (x0, z0, x1, z1, palmsAlong) => {
      gb.walk.flat(x0, z0, x1, z1, CURB, 6, WHITE); gb.curb.walls(x0, z0, x1, z1, 0, CURB, 4.5, 4.5, WHITE);
      for (let t = 10; t < palmsAlong; t += 26) ctx.L.palms.push(x1 - x0 < z1 - z0 ? [(x0 + x1) / 2, z0 + t, 0.85 + rnd() * 0.45, CURB] : [x0 + t, (z0 + z1) / 2, 0.85 + rnd() * 0.45, CURB]);
    };
    if (i === -N) add(-N * SP - hw(-N) - S, b.z0, -N * SP - hw(-N), b.z1, b.z1 - b.z0);
    if (i === N - 1) add(N * SP + hw(N), b.z0, N * SP + hw(N) + S, b.z1, b.z1 - b.z0);
    if (j === -N) add(b.x0, -N * SP - hw(-N) - S, b.x1, -N * SP - hw(-N), b.x1 - b.x0);
    if (j === N - 1) add(b.x0, N * SP + hw(N), b.x1, N * SP + hw(N) + S, b.x1 - b.x0);
  }

  // Road markings, medians and signs on one stretch of road: line k of the given
  // axis ('x': an avenue at x = k*SP running along z; 'z': a street at z = k*SP
  // running along x), between crossing lines `seg` and `seg + 1`.
  segment(ctx, axis, k, seg, rnd) {
    const gb = ctx.gb, C = k * SP, rs = axis === 'x' ? -1 : 1;
    const W = new THREE.Color(0.9, 0.9, 0.86), Y = new THREE.Color(0.92, 0.7, 0.2);
    const rect = (a0, a1, c0, c1, y, color) => {
      const [p0, p1] = [Math.min(a0, a1), Math.max(a0, a1)], [q0, q1] = [Math.min(c0, c1), Math.max(c0, c1)];
      if (axis === 'x') gb.mark.flat(C + q0, p0, C + q1, p1, y, 10, color); else gb.mark.flat(p0, C + q0, p1, C + q1, y, 10, color);
    };
    const m = medianHalf(k), lw = laneW(k), nl = laneCount(k), H = hw(k);
    const aA = seg * SP + hw(seg), aB = (seg + 1) * SP - hw(seg + 1);
    const rA = (axis === 'x' ? isRound(k, seg) : isRound(seg, k)) ? RB.outer + 1.5 - hw(seg) : 0, rB = (axis === 'x' ? isRound(k, seg + 1) : isRound(seg + 1, k)) ? RB.outer + 1.5 - hw(seg + 1) : 0;   // (round a roundabout, the crossings and lane lines start further out)
    for (const [a0, dir] of [[aA + 0.6 + rA, 1], [aB - 0.6 - rB, -1]]) {                 // crosswalks and stop lines
      for (let c = -H + 1; c < H - 1; c += 1.25) rect(a0, a0 + dir * 4, c, c + 0.6, 0.012, W);
      const side = dir > 0 ? -rs : rs;
      rect(a0 + dir * 5.2, a0 + dir * 5.7, side * m, side * (m + nl * lw), 0.012, W);
    }
    const s0 = aA + 6.5 + rA, s1 = aB - 6.5 - rB;
    for (const side of [-1, 1]) {
      for (let b = 1; b < nl; b++) { const c = side * (m + b * lw); for (let a = s0; a < s1 - 3; a += 9) rect(a, a + 3, c - 0.07, c + 0.07, 0.012, W); }
      const ce = side * (m + nl * lw); rect(s0, s1, ce - 0.08, ce + 0.08, 0.012, W);
    }
    if (m === 0) { rect(s0, s1, -0.25, -0.1, 0.012, Y); rect(s0, s1, 0.1, 0.25, 0.012, Y); }
    else {
      for (const side of [-1, 1]) rect(s0, s1, side * (m + 0.25), side * (m + 0.4), 0.012, Y);
      const a0 = aA + 7, a1 = aB - 7;                                          // raised median with palms
      if (axis === 'x') { gb.park.flat(C - m, a0, C + m, a1, MEDIAN_H, 18, WHITE); gb.curb.walls(C - m, a0, C + m, a1, 0, MEDIAN_H, 4.5, 4.5, WHITE); }
      else { gb.park.flat(a0, C - m, a1, C + m, MEDIAN_H, 18, WHITE); gb.curb.walls(a0, C - m, a1, C + m, 0, MEDIAN_H, 4.5, 4.5, WHITE); }
      for (let a = a0 + 6; a < a1 - 3; a += 21) if (!wet(axis === 'x' ? C : a, axis === 'x' ? a : C, 3)) ctx.L.palms.push(axis === 'x' ? [C, a, 0.95 + rnd() * 0.35, MEDIAN_H] : [a, C, 0.95 + rnd() * 0.35, MEDIAN_H]);
      for (let a = a0 + 3; a < a1 - 1; a += 5.5) {                                // a lush strip of bushes down the median
        const o = (rnd() - 0.5) * 2.2, sc = 0.9 + rnd() * 0.7;
        if (!wet(axis === 'x' ? C : a, axis === 'x' ? a : C, 3)) ctx.L.bushes.push(axis === 'x' ? [C + o, a, sc, MEDIAN_H] : [a, C + o, sc, MEDIAN_H]);
      }
      if (hash3(k, seg, axis === 'x' ? 1 : 2) < 0.2 && !wet(axis === 'x' ? (aA + aB) / 2 : C, axis === 'x' ? C : (aA + aB) / 2, 60)) this.gantry(ctx, axis, k, (aA + aB) / 2, m, lw, nl, H);
    }
  }

  // An overhead road sign over a boulevard, one panel over each direction.
  gantry(ctx, axis, k, a, m, lw, nl, H) {
    ctx.setPoint(axis === 'x' ? k * SP : a, axis === 'x' ? a : k * SP);
    const gb = ctx.gb, C = k * SP, dark = new THREE.Color(0.5, 0.52, 0.55), ext = H + 1.4;
    const n = (hash3(k, Math.round(a), 7) * 16) | 0, cc = n % 2, rr = (n / 2) | 0;
    const u0 = cc / 2 + 0.003, u1 = (cc + 1) / 2 - 0.003, v0 = 1 - (rr + 1) / 8 + 0.003, v1 = 1 - rr / 8 - 0.003;
    const w = 9, y0 = 4.9, h = 2.6, mid = m + nl * lw / 2;
    if (axis === 'x') {
      for (const s of [-1, 1]) { gb.props.box(C + s * ext - 0.3, a - 0.3, C + s * ext + 0.3, a + 0.3, 0, 8, 4, dark); addCollider({ type: 'circ', x: C + s * ext, z: a, r: 0.45 }, ctx.colliders); }
      gb.props.box(C - ext, a - 0.35, C + ext, a + 0.35, 7.3, 8, 4, dark);
      gb.gantry.quad([C + mid - w / 2, y0, a + 0.4], [w, 0, 0], [0, h, 0], u0, v0, u1, v1);
      gb.gantry.quad([C - mid + w / 2, y0, a - 0.4], [-w, 0, 0], [0, h, 0], u0, v0, u1, v1);
    } else {
      for (const s of [-1, 1]) { gb.props.box(a - 0.3, C + s * ext - 0.3, a + 0.3, C + s * ext + 0.3, 0, 8, 4, dark); addCollider({ type: 'circ', x: a, z: C + s * ext, r: 0.45 }, ctx.colliders); }
      gb.props.box(a - 0.35, C - ext, a + 0.35, C + ext, 7.3, 8, 4, dark);
      gb.gantry.quad([a - 0.4, y0, C + mid - w / 2], [0, 0, w], [0, h, 0], u0, v0, u1, v1);
      gb.gantry.quad([a + 0.4, y0, C - mid + w / 2], [0, 0, -w], [0, h, 0], u0, v0, u1, v1);
    }
  }

  // Traffic signals on the four corners of junction (i, j), facing the approaches.
  junction(ctx, i, j) {
    if (isRound(i, j)) return this.roundabout(ctx, i, j);
    for (const [dx, dz] of [[0, 1], [0, -1], [1, 0], [-1, 0]]) {
      if (Math.abs(i - dx) > N || Math.abs(j - dz) > N) continue;
      const rx = -dz, rz = dx, lat = dz !== 0 ? hw(i) : hw(j), lon = dz !== 0 ? hw(j) : hw(i);
      const x = i * SP + rx * (lat + 2.2) - dx * (lon + 2.2), z = j * SP + rz * (lat + 2.2) - dz * (lon + 2.2);
      (dz !== 0 ? ctx.L.sigZ : ctx.L.sigX).push([x, z, Math.atan2(dz, -dx), Math.min(lat - 1, 8.5)]);
      addCollider({ type: 'circ', x, z, r: 0.3 }, ctx.colliders);
    }
  }

  // A quay in the docks: tarmac, rows of containers stacked up to three high, and (often) a container crane straddling the quay edge.
  dockLot(ctx, lot, rnd) {
    const G = ctx.gb, lw = lot.x1 - lot.x0, ld = lot.z1 - lot.z0, cols = [[0.75, 0.12, 0.1], [0.1, 0.3, 0.6], [0.15, 0.5, 0.3], [0.9, 0.5, 0.1], [0.55, 0.55, 0.58], [0.88, 0.88, 0.85], [0.45, 0.28, 0.16], [0.8, 0.7, 0.15]].map(c => new THREE.Color(...c));
    G.lot.flat(lot.x0 + 0.4, lot.z0 + 0.4, lot.x1 - 0.4, lot.z1 - 0.4, CURB + 0.012, 10);
    for (let z = lot.z0 + 2.5, row = 0; z + 2.5 < lot.z1 - 1; z += 2.9, row++) {
      if (row % 4 === 3) continue;                                                              // an aisle
      for (let x = lot.x0 + 2; x + 12.2 < lot.x1 - 1;) {
        const run = 1 + Math.floor(rnd() * 3), ok = [0, 12.2].every(dx => riverSdf(x + dx, z + 1.25) > 12) && riverSdf(x + 6, z + 1.25) > 12;
        if (rnd() < 0.78 && ok) {
          const hgt = 1 + Math.floor(rnd() * 3), c = cols[(rnd() * cols.length) | 0];
          for (let h = 0; h < hgt; h++) G.props.box(x, z, x + 12, z + 2.5, CURB + h * 2.65, CURB + (h + 1) * 2.62, 3, h % 2 ? cols[(rnd() * cols.length) | 0] : c);
          addCollider({ type: 'box', x0: x, z0: z, x1: x + 12, z1: z + 2.5 }, ctx.colliders);
        }
        x += 12.6 * (rnd() < 0.2 ? 2 : 1);
      }
    }
    if (rnd() < 0.55) {                                                                         // a crane at the quay: walk from the middle of the lot toward the water
      let px = (lot.x0 + lot.x1) / 2, pz = (lot.z0 + lot.z1) / 2;
      for (let k = 0; k < 40 && riverSdf(px, pz) > 5; k++) { const gx = riverSdf(px + 1, pz) - riverSdf(px - 1, pz), gz = riverSdf(px, pz + 1) - riverSdf(px, pz - 1), l = Math.hypot(gx, gz) || 1; px -= gx / l * 3; pz -= gz / l * 3; }
      if (riverSdf(px, pz) < 8 && riverSdf(px, pz) > 0 && px > lot.x0 + 8 && px < lot.x1 - 8 && pz > lot.z0 + 8 && pz < lot.z1 - 8) {
        const gx = riverSdf(px + 1, pz) - riverSdf(px - 1, pz), gz = riverSdf(px, pz + 1) - riverSdf(px, pz - 1), l = Math.hypot(gx, gz) || 1, yaw = Math.atan2(-gx / l, -gz / l);
        const T = new GB(true), blue = new THREE.Color(0.15, 0.3, 0.55), grey = new THREE.Color(0.7, 0.72, 0.76), org = new THREE.Color(0.9, 0.45, 0.1);
        for (const u of [-7, 7]) for (const w of [-5, 5]) tube(T, [u, CURB, w], [u, 30, w], 0.7, blue);
        for (const w of [-5, 5]) tube(T, [-7, 30, w], [7, 30, w], 0.6, blue);
        for (const u of [-7, 7]) tube(T, [u, 30, -5], [u, 30, 5], 0.6, blue);
        for (const u of [-5, 5]) tube(T, [u, 32, -30], [u, 32, 42], 0.55, org);
        tube(T, [-5, 32, -30], [5, 32, -30], 0.4, org); tube(T, [-5, 32, 42], [5, 32, 42], 0.4, org);
        T.box(-4, -14, 4, -6, 28, 33, 3, grey); T.box(-2, 17, 2, 21, 29.5, 31, 3, grey); tube(T, [0, 29.5, 19], [0, 9, 19], 0.15, grey); T.box(-6, 17, 6, 21, 8.3, 10.9, 3, org);
        G.props.addTransformed(T, yaw, px, 0, pz);
        const c = Math.cos(yaw), sn = Math.sin(yaw);
        for (const u of [-7, 7]) for (const w of [-5, 5]) addCollider({ type: 'circ', x: px + u * c + w * sn, z: pz - u * sn + w * c, r: 0.9 }, ctx.colliders);
      }
    }
  }
  // The square in front of the cathedral: rows of trees along it, benches round the fountain, bushes down the sides of the church.
  square(ctx, b, rnd) {
    const L = ctx.L, mx = (b.x0 + b.x1) / 2, fz = b.z1 - 20, n = 9;
    for (let k = 0; k < n; k++) { const x = b.x0 + 12 + k * ((b.x1 - b.x0 - 24) / (n - 1)); for (const zz of [b.z1 - 6, b.z1 - 44]) { if (Math.abs(x - mx) < 10 && zz > b.z1 - 30) continue; this.tree(ctx, x, zz, 1.1 + rnd() * 0.5, CURB, rnd() < 0.2); } }
    for (let k = 0; k < 6; k++) {
      const a = k / 6 * Math.PI * 2 + 0.5, bx = mx + Math.cos(a) * 9.5, bz = fz + Math.sin(a) * 9.5, yaw = Math.atan2(-Math.cos(a), -Math.sin(a));
      L.benches.push([bx, bz, yaw, CURB]); addCollider({ type: 'circ', x: bx, z: bz, r: 0.55, brk: { kind: 'bench', i: L.benches.length - 1, yaw, key: brkKey(bx, bz) } }, ctx.colliders);
    }
    for (let z = b.z0 + 10; z < b.z1 - 60; z += 9) for (const x of [b.x0 + 9, b.x1 - 9]) L.bushes.push([x + (rnd() - 0.5) * 3, z, 0.9 + rnd() * 0.5, CURB]);
  }

  // --- Civic buildings, café terraces, plazas, construction sites and the signature skyscrapers -------------------------------------
  // Where a point is on a building's face: t along it, o out from it (f.dir is the way the face looks).
  facePt(b, f, t, o) {
    const [dx, dz] = f.dir, base = dx < 0 ? b.x0 : dx > 0 ? b.x1 : dz < 0 ? b.z0 : b.z1, mid = dx !== 0 ? (b.z0 + b.z1) / 2 : (b.x0 + b.x1) / 2;
    return dx !== 0 ? [base + dx * o, mid + t] : [mid + t, base + dz * o];
  }
  // A box on a building's face, from t0 to t1 along it and o0 to o1 out from it.
  faceBox(gb, b, f, t0, t1, o0, o1, y0, y1, col) {
    const [x0, z0] = this.facePt(b, f, t0, o0), [x1, z1] = this.facePt(b, f, t1, o1);
    gb.box(Math.min(x0, x1), Math.min(z0, z1), Math.max(x0, x1), Math.max(z0, z1), y0, y1, 4, col);
  }
  // A lit sign on a building's face (a cell of the sign atlas: 0 bank, 1 hotel, 2 cinema, 3 cash machine), `w` wide and `h` tall, centred at t.
  faceSign(ctx, b, f, special, t, o, y, w, h) {
    const [px, pz] = this.facePt(b, f, t, o), [dx, dz] = f.dir, [u0, v0, u1, v1] = this.signUV(ctx, special);
    ctx.gb.sign.quad([px - dz * w / 2, y, pz + dx * w / 2], [dz * w, 0, -dx * w], [0, h, 0], u0, v0, u1, v1);
  }
  // A bank, a hotel or a cinema: an ordinary mass with the front of the real thing. The bank is stone with a portico of columns under a pediment,
  // steps, bronze doors, its name in gold and a cash machine on the pavement; the hotel a tall tower with a canopy and flags; the cinema a marquee.
  civic(ctx, lot, faces, zone, kind, rnd) {
    CIVIC.set(kind + Math.round(lot.x0) + ',' + Math.round(lot.z0), [kind, (lot.x0 + lot.x1) / 2, (lot.z0 + lot.z1) / 2]);
    const f = faces[0], g = 1.0 + rnd() * 1.4, b = { x0: lot.x0 + g, z0: lot.z0 + g, x1: lot.x1 - g, z1: lot.z1 - g }, G = ctx.gb;
    for (const ff of faces) { if (ff.dir[0] < 0) b.x0 = lot.x0 + 0.3; if (ff.dir[0] > 0) b.x1 = lot.x1 - 0.3; if (ff.dir[1] < 0) b.z0 = lot.z0 + 0.3; if (ff.dir[1] > 0) b.z1 = lot.z1 - 0.3; }
    const stone = new THREE.Color(0.86, 0.82, 0.74), dark = new THREE.Color(0.16, 0.12, 0.09), gold = new THREE.Color(0.85, 0.65, 0.2), along = f.dir[0] !== 0 ? b.z1 - b.z0 : b.x1 - b.x0;
    if (kind === 'bank' || kind === 'museum') {
      this.buildMass(ctx, b, 'civic', kind === 'museum' ? 17 : 20 + Math.floor(rnd() * 2) * 3.5, faces, rnd, { rect: true, use: kind, color: kind === 'museum' ? new THREE.Color(0.9, 0.86, 0.78) : stone });
      { const [vx, vz] = this.facePt(b, f, 0, 4.4); addVenue({ kind, x: vx, z: vz, dx: f.dir[0], dz: f.dir[1] }); }
      const W = Math.min(along - 6, 20);
      this.portico(ctx, b, f, W, col(kind === 'museum' ? '#e6dfcf' : '#ddd3bf'));
      this.faceSign(ctx, b, f, kind === 'museum' ? 7 : 0, 0, 2.58, CURB + 11.0, Math.min(7.5, W * 0.45), 1.4);
      const [kx, kz] = this.facePt(b, f, W / 2 + 3.2, 1.0); const kb = { x0: kx - 0.55, x1: kx + 0.55, z0: kz - 0.55, z1: kz + 0.55 };                                                    // a cash machine on the pavement, with its queue marker
      G.props.box(kb.x0, kb.z0, kb.x1, kb.z1, CURB, CURB + 2.2, 3, new THREE.Color(0.25, 0.27, 0.3)); this.faceSign(ctx, { x0: kb.x0 + 0.55, x1: kb.x0 + 0.55, z0: kb.z0 + 0.55, z1: kb.z0 + 0.55 }, f, 3, 0, 0.58, CURB + 1.5, 0.9, 0.45);
      addCollider({ type: 'box', ...kb }, ctx.colliders);
    } else if (kind === 'hotel') {
      this.buildMass(ctx, b, 'modern', 40 + Math.floor(rnd() * 5) * 3.5, faces, rnd, { rect: true, use: 'hotel' });
      const W = Math.min(along - 8, 14);
      this.faceBox(G.props, b, f, -W / 2, W / 2, 0, 4.2, CURB + 5.2, CURB + 5.7, new THREE.Color(0.2, 0.22, 0.26));                                                                      // the canopy
      for (const t of [-W / 2 + 0.6, W / 2 - 0.6]) { const [cx, cz] = this.facePt(b, f, t, 3.7); G.props.box(cx - 0.18, cz - 0.18, cx + 0.18, cz + 0.18, CURB, CURB + 5.2, 3, gold); addCollider({ type: 'circ', x: cx, z: cz, r: 0.3 }, ctx.colliders); }
      this.faceSign(ctx, b, f, 1, 0, 0.12, CURB + 6.4, Math.min(8.5, W * 0.7), 2.1);
      for (const t of [-W / 2 - 1.5, W / 2 + 1.5]) { const [px, pz] = this.facePt(b, f, t, 1.0), [dx, dz] = f.dir; G.props.box(px - 0.07, pz - 0.07, px + 0.07, pz + 0.07, CURB, CURB + 7.5, 3, new THREE.Color(0.7, 0.7, 0.72)); G.gantry.quad([px + 0.1 * (dx ? 0 : 1), CURB + 5.4, pz + 0.1 * (dz ? 0 : 1)], [-dz * 1.9, 0, dx * 1.9], [0, 1.2, 0], 0.02, 0.02, 0.2, 0.1); addCollider({ type: 'circ', x: px, z: pz, r: 0.2 }, ctx.colliders); }   // two flagpoles
    } else {
      this.buildMass(ctx, b, 'brick', 14, faces, rnd, { rect: true, use: 'cinema' });
      const W = Math.min(along - 4, 13);
      this.faceBox(G.props, b, f, -W / 2, W / 2, 0, 3.4, CURB + 4.6, CURB + 5.1, new THREE.Color(0.9, 0.2, 0.55));                                                                      // the lit marquee
      this.faceSign(ctx, b, f, 2, 0, 0.1, CURB + 5.4, Math.min(10, W * 0.85), 3.4);
      for (let k = 0; k < 3; k++) { const t = -W / 2 + 1.6 + k * ((W - 3.2) / 2); this.faceBox(G.props, b, f, t - 0.7, t + 0.7, -0.05, 0.12, CURB + 1.2, CURB + 3.2, new THREE.Color(0.6 + rnd() * 0.4, 0.2 + rnd() * 0.5, 0.3 + rnd() * 0.5)); }   // film posters
    }
  }
  // The front of a classical bank or museum, `W` wide between the outer columns: three steps up to a podium, six fluted columns (each on a square
  // plinth and a round base, tapering a little as it rises, with a moulded capital and a square abacus), the entablature over them (architrave,
  // a tall frieze for the name, a cornice with a row of dentils under it), and a low pediment with its raking cornices and roof. Behind the columns,
  // tall bronze doors in a stone surround with a fanlight over them, and a bronze lantern on a post at each end of the steps. The big stone pieces are
  // `plain` (seen from afar); the small ones (dentils, door panels, lanterns) are props, only drawn near by. No random numbers: the city's must come
  // out as before.
  portico(ctx, b, f, W, stone) {
    const G = ctx.gb, [dx, dz] = f.dir, out = [dx, 0, dz], P = (t, o, y) => { const [x, z] = this.facePt(b, f, t, o); return [x, y, z]; };
    const shade = k => stone.clone().multiplyScalar(k), bronze = col('#6b4a2a'), gold = col('#c9a24a');
    const box = (gb, t0, t1, o0, o1, y0, y1, c) => this.faceBox(gb, b, f, t0, t1, o0, o1, y0, y1, c);
    const E = W / 2 + 1.2, y0 = CURB, yP = CURB + 1.0;                                                   // (E: half the width of the entablature and the podium)
    { const [ax, az] = this.facePt(b, f, -E - 2, 0), [bx, bz] = this.facePt(b, f, E + 2, 6); this.clearTrees(ctx, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz)); }
    // The steps and the podium.
    for (let k = 0; k < 3; k++) box(G.plain, -E - 0.6 + k * 0.15, E + 0.6 - k * 0.15, 0, 4.2 - k * 0.42, y0 + k * 0.333, y0 + (k + 1) * 0.333, shade(0.96 - k * 0.02));
    // (and something to walk up: each step is ground at its own height for anyone on foot, `pad`, and a low wall to a car; see padAt)
    { const lift = ctx.hilly ? ctx.base : (ctx.baseY || 0);                                    // (on a hill the building, its steps too, stands at the plot's height)
      for (let k = 0; k < 3; k++) { const [ax, az] = this.facePt(b, f, -E - 0.6 + k * 0.15, 0), [bx, bz] = this.facePt(b, f, E + 0.6 - k * 0.15, 4.2 - k * 0.42); addCollider({ type: 'box', x0: Math.min(ax, bx), z0: Math.min(az, bz), x1: Math.max(ax, bx), z1: Math.max(az, bz), pad: lift + y0 + (k + 1) * 0.333 }, ctx.colliders); } }
    const under = (t0, t1, o0, o1, y, c) => { const [ax, az] = this.facePt(b, f, t0, o0), [bx, bz] = this.facePt(b, f, t1, o1); G.plain.ceil(Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y, 4, c); };     // (box() makes no underside)
    // The columns.
    const n = 6, step = W / (n - 1), oC = 1.85, H0 = yP, H1 = CURB + 10.2, flutes = 20;
    const fluted = (cx, cz, r) => { const pts = []; for (let k = 0; k < flutes * 2; k++) { const a = Math.PI / 2 - Math.PI * k / flutes, rr = k % 2 ? r * 0.92 : r; pts.push([cx + rr * Math.cos(a), cz + rr * Math.sin(a)]); } return pts; };
    for (let k = 0; k < n; k++) {
      const t = -W / 2 + k * step, [cx, cz] = this.facePt(b, f, t, oC);
      G.plain.box(cx - 0.66, cz - 0.66, cx + 0.66, cz + 0.66, H0, H0 + 0.24, 4, shade(0.95));                                      // plinth
      G.plain.extrude(circlePoly(cx, cz, 0.62, 16), H0 + 0.24, H0 + 0.36, 4, 4, shade(0.97), 0, true);                              // torus
      G.plain.loft(circlePoly(cx, cz, 0.62, 16), H0 + 0.36, circlePoly(cx, cz, 0.54, 16), H0 + 0.46, 4, shade(0.97));
      G.plain.loft(fluted(cx, cz, 0.54), H0 + 0.46, fluted(cx, cz, 0.47), H1 - 0.62, 4, shade(1.0));                              // the shaft, fluted and tapering
      G.plain.extrude(circlePoly(cx, cz, 0.5, 16), H1 - 0.62, H1 - 0.52, 4, 4, shade(0.97), 0, true);                               // necking ring
      G.plain.loft(circlePoly(cx, cz, 0.5, 16), H1 - 0.52, circlePoly(cx, cz, 0.68, 16), H1 - 0.24, 4, shade(0.98));               // echinus
      G.plain.box(cx - 0.74, cz - 0.74, cx + 0.74, cz + 0.74, H1 - 0.24, H1, 4, shade(0.95));                                      // abacus
      addCollider({ type: 'circ', x: cx, z: cz, r: 0.6 }, ctx.colliders);
    }
    // Pilasters against the wall behind the end columns.
    for (const t of [-W / 2, W / 2]) box(G.plain, t - 0.55, t + 0.55, 0, 0.22, yP, H1, shade(0.97));
    // The entablature: architrave in two fasciae, the frieze, the cornice with its dentils.
    const yA = H1, yF = yA + 0.8, yC = yF + 1.55, yT = yC + 0.55;
    box(G.plain, -E + 0.3, E - 0.3, 0, 2.45, yA, yA + 0.38, shade(0.93)); under(-E + 0.3, E - 0.3, 0, 2.45, yA, shade(0.8)); box(G.plain, -E + 0.25, E - 0.25, 0, 2.52, yA + 0.38, yF, shade(0.95));
    box(G.plain, -E + 0.3, E - 0.3, 0, 2.48, yF, yC, shade(0.97));
    box(G.plain, -E + 0.1, E - 0.1, 0, 2.62, yC, yC + 0.16, shade(0.92)); under(-E + 0.1, E - 0.1, 2.4, 2.62, yC, shade(0.75));            // bed moulding
    box(G.plain, -E - 0.2, E + 0.2, 0, 2.9, yC + 0.16, yT, shade(1.0)); under(-E - 0.2, E + 0.2, 2.5, 2.9, yC + 0.16, shade(0.75));          // corona
    for (let t = -E + 0.25; t < E - 0.2; t += 0.32) box(G.props, t, t + 0.15, 2.62, 2.74, yC + 0.0, yC + 0.16, shade(0.98));        // dentils
    // The pediment: a triangle of stone (the tympanum) set back, raking cornices along its two top edges, and the low roof over it.
    const rise = (E + 0.2) * 0.24, apex = yT + rise, rake = (t, o, dy = 0) => P(t, o, yT + rise * (1 - Math.abs(t) / (E + 0.2)) + dy);
    quadToward(G.plain, P(-E + 0.3, 2.4, yT), P(E - 0.3, 2.4, yT), P(0, 2.4, apex - 0.42), P(0, 2.4, apex - 0.42), [[0, 0], [0, 0], [0, 0], [0, 0]], shade(0.9), out);
    for (const sgn of [-1, 1]) {
      const tE = sgn * (E + 0.2);
      quadToward(G.plain, rake(tE, 2.9, -0.05), rake(0, 2.9, -0.05), rake(0, 2.9, 0.42), rake(tE, 2.9, 0.42), [[0, 0], [0, 0], [0, 0], [0, 0]], shade(1.0), out);           // the raking cornice's face
      quadToward(G.plain, rake(tE, 2.9, -0.05), rake(0, 2.9, -0.05), rake(0, 2.45, -0.05), rake(tE, 2.45, -0.05), [[0, 0], [0, 0], [0, 0], [0, 0]], shade(0.8), [0, -1, 0]);   // and its underside
      quadToward(G.plain, rake(tE, 2.45, -0.05), rake(0, 2.45, -0.05), rake(0, 2.45, -0.4), rake(tE, 2.45, -0.4), [[0, 0], [0, 0], [0, 0], [0, 0]], shade(0.85), out);
      const side = dx !== 0 ? [0, 1, sgn * 0.3] : [sgn * 0.3, 1, 0];                                                   // (t runs along +z on a face across x, along +x otherwise)
      quadToward(G.plain, rake(tE, 2.9, 0.42), rake(0, 2.9, 0.42), rake(0, -0.05, 0.42), rake(tE, -0.05, 0.42), [[0, 0], [0, 0], [0, 0], [0, 0]], col('#8e8a82'), side);   // the roof, lead grey
    }
    // The doorway: a deep stone surround (jambs, a lintel, a cornice on top), and set back in it bronze doors in panels with a fanlight over them.
    const dw = 1.45, dh = yP + 4.6, dt = dh + 1.35;
    for (const [a0, a1] of [[-dw - 0.55, -dw], [dw, dw + 0.55]]) box(G.plain, a0, a1, 0, 0.28, yP, dt, shade(1.02));
    box(G.plain, -dw - 0.55, dw + 0.55, 0, 0.28, dt, dt + 0.45, shade(1.02)); under(-dw, dw, 0, 0.28, dt, shade(0.8));
    box(G.plain, -dw - 0.8, dw + 0.8, 0, 0.42, dt + 0.45, dt + 0.75, shade(0.95)); under(-dw - 0.8, dw + 0.8, 0.28, 0.42, dt + 0.45, shade(0.75));
    box(G.plain, -dw, dw, 0, 0.03, yP, dt, col('#141210'));                                                                      // (behind the doors, dark)
    for (const s0 of [-1, 1]) {                                                                                                        // two leaves
      const a0 = s0 < 0 ? -dw + 0.04 : 0.02, a1 = s0 < 0 ? -0.02 : dw - 0.04;
      box(G.vmetal, a0, a1, 0.03, 0.09, yP, dh, bronze);
      for (const [p0, p1] of [[0.25, 1.75], [2.05, 3.55], [3.8, 4.4]]) box(G.vmetal, a0 + 0.14, a1 - 0.14, 0.09, 0.11, yP + p0, yP + p1, bronze.clone().multiplyScalar(1.25));   // raised panels
      const hx = s0 < 0 ? a1 - 0.12 : a0 + 0.05; box(G.vmetal, hx, hx + 0.07, 0.11, 0.17, yP + 1.6, yP + 2.6, gold);                  // the pull handles
    }
    box(G.props, -dw, dw, 0.03, 0.05, dh + 0.12, dt, col('#1d2a30'));                                                                // fanlight glass
    for (let k = -3; k <= 3; k++) box(G.vmetal, k * 0.38 - 0.025, k * 0.38 + 0.025, 0.05, 0.08, dh + 0.12, dt, bronze);
    box(G.vmetal, -dw, dw, 0.03, 0.09, dh, dh + 0.12, bronze);
    // Lanterns on posts at the ends of the steps.
    for (const t of [-E - 0.2, E + 0.2]) {
      const [lx, lz] = this.facePt(b, f, t, 3.7);
      G.vmetal.box(lx - 0.16, lz - 0.16, lx + 0.16, lz + 0.16, y0, y0 + 0.5, 3, bronze); G.vmetal.box(lx - 0.06, lz - 0.06, lx + 0.06, lz + 0.06, y0 + 0.5, y0 + 2.7, 3, bronze);
      G.props.box(lx - 0.2, lz - 0.2, lx + 0.2, lz + 0.2, y0 + 2.7, y0 + 3.25, 3, TOD.lampsOn ? new THREE.Color(3.2, 2.4, 1.3) : new THREE.Color(1.0, 0.92, 0.75));
      G.vmetal.box(lx - 0.25, lz - 0.25, lx + 0.25, lz + 0.25, y0 + 3.25, y0 + 3.33, 3, bronze); G.vmetal.box(lx - 0.08, lz - 0.08, lx + 0.08, lz + 0.08, y0 + 3.33, y0 + 3.5, 3, bronze);
      addCollider({ type: 'circ', x: lx, z: lz, r: 0.25 }, ctx.colliders);
    }
  }
  // A café terrace in front of a shop: round tables, chairs and a striped umbrella over each, on the pavement.
  terrace(ctx, b, f, rnd) {
    const G = ctx.gb, along = f.dir[0] !== 0 ? b.z1 - b.z0 : b.x1 - b.x0, n = Math.min(4, Math.floor((along - 3) / 4.2)), cols = [[0.8, 0.15, 0.12], [0.15, 0.4, 0.7], [0.9, 0.7, 0.2], [0.2, 0.55, 0.3]].map(c => new THREE.Color(...c));
    const t0 = (rnd() - 0.5) * Math.max(0, along - n * 4.2 - 3) * 0.5;
    for (let k = 0; k < n; k++) {
      const t = t0 + (k - (n - 1) / 2) * 4.2, [px, pz] = this.facePt(b, f, t, 1.15), col = cols[(rnd() * cols.length) | 0];
      G.props.extrude(circlePoly(px, pz, 0.42, 8), CURB, CURB + 0.78, 3, 3, new THREE.Color(0.15, 0.15, 0.17), 0, true); G.props.cap(circlePoly(px, pz, 0.45, 8), CURB + 0.78, 3, new THREE.Color(0.85, 0.82, 0.75));
      G.props.box(px - 0.04, pz - 0.04, px + 0.04, pz + 0.04, CURB + 0.78, CURB + 2.3, 3, new THREE.Color(0.8, 0.8, 0.8));
      G.props.loft(circlePoly(px, pz, 1.5, 10), CURB + 2.15, circlePoly(px, pz, 0.12, 10), CURB + 2.65, 4, col);
      for (const a of [0.6, 2.2, 3.8, 5.4]) G.props.box(px + Math.cos(a) * 0.72 - 0.2, pz + Math.sin(a) * 0.72 - 0.2, px + Math.cos(a) * 0.72 + 0.2, pz + Math.sin(a) * 0.72 + 0.2, CURB, CURB + 0.46, 3, new THREE.Color(0.2, 0.2, 0.22));
      addCollider({ type: 'circ', x: px, z: pz, r: 0.55 }, ctx.colliders);
    }
  }
  // A paved square instead of a block of buildings: a fountain, rows of trees, benches round it, stalls selling things under striped canopies.
  plaza(ctx, r, rnd) {
    const G = ctx.gb, L = ctx.L, cx = (r.x0 + r.x1) / 2, cz = (r.z0 + r.z1) / 2, stone = new THREE.Color(0.8, 0.77, 0.72);
    G.walk.cap(rectPoly({ x0: r.x0 + 1, z0: r.z0 + 1, x1: r.x1 - 1, z1: r.z1 - 1 }), CURB + 0.04, 5, new THREE.Color(1.05, 1.0, 0.95));
    G.props.extrude(circlePoly(cx, cz, 7, 28), CURB, CURB + 0.8, 4, 4, stone, 0, true); G.props.cap(circlePoly(cx, cz, 7, 28), CURB + 0.8, 4, stone); G.props.cap(circlePoly(cx, cz, 6.5, 28), CURB + 0.86, 4, new THREE.Color(0.3, 0.6, 0.75));
    for (let k = 0; k < 4; k++) { const a = k * Math.PI / 2 + 0.4; G.props.extrude(circlePoly(cx + Math.cos(a) * 2.6, cz + Math.sin(a) * 2.6, 0.45, 8), CURB + 0.8, CURB + 3.8, 3, 3, stone, 0, true); }
    G.props.extrude(circlePoly(cx, cz, 0.7, 10), CURB + 0.8, CURB + 4.8, 3, 3, stone, 0, true); G.props.cap(circlePoly(cx, cz, 0.7, 10), CURB + 4.8, 3, stone);
    addCollider({ type: 'circ', x: cx, z: cz, r: 7 }, ctx.colliders);
    for (let k = 0; k < 8; k++) { const a = k / 8 * Math.PI * 2 + 0.2, bx = cx + Math.cos(a) * 9.6, bz = cz + Math.sin(a) * 9.6, yaw = Math.atan2(-Math.cos(a), -Math.sin(a)); L.benches.push([bx, bz, yaw, CURB + 0.04]); addCollider({ type: 'circ', x: bx, z: bz, r: 0.55, brk: { kind: 'bench', i: L.benches.length - 1, yaw, key: brkKey(bx, bz) } }, ctx.colliders); }
    for (let x = r.x0 + 12; x < r.x1 - 8; x += 15) for (const z of [r.z0 + 10, r.z1 - 10]) this.tree(ctx, x, z, 1.1 + rnd() * 0.5, CURB + 0.04, rnd() < 0.3);
    for (let z = r.z0 + 28; z < r.z1 - 20; z += 15) for (const x of [r.x0 + 10, r.x1 - 10]) this.tree(ctx, x, z, 1.1 + rnd() * 0.5, CURB + 0.04, rnd() < 0.3);
    // a pattern in the paving, a clock tower at the north end, a bandstand, and planters down the middle
    const line = new THREE.Color(0.55, 0.53, 0.5);
    for (let x = r.x0 + 12; x < r.x1 - 6; x += 12) G.mark.flat(x - 0.07, r.z0 + 1, x + 0.07, r.z1 - 1, CURB + 0.055, 10, line);
    for (let z = r.z0 + 12; z < r.z1 - 6; z += 12) G.mark.flat(r.x0 + 1, z - 0.07, r.x1 - 1, z + 0.07, CURB + 0.055, 10, line);
    const tx = cx, tz = r.z0 + 11, tw = new THREE.Color(0.8, 0.74, 0.62), face = new THREE.Color(0.96, 0.95, 0.9);
    G.props.box(tx - 3, tz - 3, tx + 3, tz + 3, CURB + 0.04, CURB + 24, 4, tw); G.props.box(tx - 3.4, tz - 3.4, tx + 3.4, tz + 3.4, CURB + 24, CURB + 25, 4, new THREE.Color(0.55, 0.5, 0.42));
    G.roof.loft([[tx - 3.6, tz + 3.6], [tx + 3.6, tz + 3.6], [tx + 3.6, tz - 3.6], [tx - 3.6, tz - 3.6]], CURB + 25, [[tx, tz], [tx, tz], [tx, tz], [tx, tz]], CURB + 33, 5, new THREE.Color(0.2, 0.3, 0.28));
    for (const [dx, dz] of [[0, 1], [0, -1], [1, 0], [-1, 0]]) for (let k = 0; k < 16; k++) {                                  // four clock faces
      const a = k / 16 * Math.PI * 2, b = (k + 1) / 16 * Math.PI * 2, P = t => { const u = Math.cos(t) * 2.1, v = Math.sin(t) * 2.1; return [tx + dx * 3.04 - dz * u, CURB + 19 + v, tz + dz * 3.04 + dx * u]; };
      quadToward(G.props, [tx + dx * 3.04, CURB + 19, tz + dz * 3.04], P(a), P(b), [tx + dx * 3.04, CURB + 19, tz + dz * 3.04], [[0, 0], [1, 0], [1, 1], [0, 1]], face, [dx, 0, dz]);
    }
    G.props.box(tx - 0.08 + 0.02, tz + 3.05, tx + 0.08, tz + 3.1, CURB + 19, CURB + 20.7, 3, new THREE.Color(0.1, 0.1, 0.1)); G.props.box(tx - 0.08, tz + 3.05, tx + 1.0, tz + 3.1, CURB + 19, CURB + 19.15, 3, new THREE.Color(0.1, 0.1, 0.1));
    addCollider({ type: 'box', x0: tx - 3, x1: tx + 3, z0: tz - 3, z1: tz + 3 }, ctx.colliders);
    const bx = cx - 44, bz = cz, copper = new THREE.Color(0.3, 0.55, 0.5);
    G.props.extrude(circlePoly(bx, bz, 4.6, 8), CURB + 0.04, CURB + 0.9, 3, 3, stone, 0, false); G.props.cap(circlePoly(bx, bz, 4.6, 8), CURB + 0.9, 3, stone);
    for (let k = 0; k < 8; k++) { const a = k / 8 * Math.PI * 2 + 0.39; G.props.box(bx + Math.cos(a) * 4.1 - 0.15, bz + Math.sin(a) * 4.1 - 0.15, bx + Math.cos(a) * 4.1 + 0.15, bz + Math.sin(a) * 4.1 + 0.15, CURB + 0.9, CURB + 4.2, 3, new THREE.Color(0.92, 0.9, 0.86)); }
    G.roof.loft(circlePoly(bx, bz, 5.2, 8), CURB + 4.2, circlePoly(bx, bz, 0.2, 8), CURB + 7.4, 5, copper); addCollider({ type: 'circ', x: bx, z: bz, r: 4.6 }, ctx.colliders);
    for (const s of [-1, 1]) for (let k = 0; k < 4; k++) {
      const px = cx + s * (16 + k * 15) - 1, pz = cz - 1; G.props.box(px, pz, px + 2, pz + 2, CURB + 0.04, CURB + 0.75, 3, new THREE.Color(0.7, 0.68, 0.65)); L.bushes.push([px + 1, pz + 1, 0.9 + rnd() * 0.5, CURB + 0.75]); addCollider({ type: 'box', x0: px, x1: px + 2, z0: pz, z1: pz + 2 }, ctx.colliders);
    }
    const cols = [[0.85, 0.2, 0.15], [0.2, 0.5, 0.8], [0.95, 0.75, 0.2], [0.25, 0.65, 0.35], [0.9, 0.45, 0.1]].map(c => new THREE.Color(...c));
    for (const rowZ of [cz - 27, cz + 27]) for (let k = 0; k < 6; k++) {
      const sx = cx - 40 + k * 16 + 1, col = cols[(rnd() * cols.length) | 0];
      G.props.box(sx, rowZ - 1.4, sx + 3.4, rowZ + 1.4, CURB + 0.04, CURB + 1.0, 3, new THREE.Color(0.55, 0.4, 0.28));                                       // the counter
      G.props.loft([[sx - 0.3, rowZ + 1.8], [sx + 3.7, rowZ + 1.8], [sx + 3.7, rowZ - 1.8], [sx - 0.3, rowZ - 1.8]], CURB + 2.4, [[sx + 1.7, rowZ + 0.4], [sx + 1.7, rowZ + 0.4], [sx + 1.7, rowZ - 0.4], [sx + 1.7, rowZ - 0.4]], CURB + 3.1, 4, col);
      for (const dx of [0, 3.4]) for (const dz of [-1.5, 1.5]) G.props.box(sx + dx - 0.05, rowZ + dz - 0.05, sx + dx + 0.05, rowZ + dz + 0.05, CURB + 0.04, CURB + 2.4, 3, new THREE.Color(0.7, 0.7, 0.72));
      for (let q = 0; q < 4; q++) G.props.box(sx + 0.2 + q * 0.8, rowZ - 0.5, sx + 0.7 + q * 0.8, rowZ + 0.4, CURB + 1.0, CURB + 1.35, 3, cols[(q + k) % cols.length]);          // things for sale
      addCollider({ type: 'box', x0: sx - 0.2, x1: sx + 3.6, z0: rowZ - 1.5, z1: rowZ + 1.5 }, ctx.colliders);
    }
  }
  // A building site: a fence, the concrete frame of a few storeys, a tall crane with its jib and counterweight, heaps of sand and a site hut.
  construction(ctx, lot, faces, rnd) {
    const G = ctx.gb, grey = new THREE.Color(0.6, 0.6, 0.6), org = new THREE.Color(0.95, 0.55, 0.1), yel = new THREE.Color(0.95, 0.8, 0.1);
    G.lot.flat(lot.x0 + 0.5, lot.z0 + 0.5, lot.x1 - 0.5, lot.z1 - 0.5, CURB + 0.012, 10);
    for (const [a, c, e, d] of [[lot.x0 + 1, lot.z0 + 1, lot.x1 - 1, lot.z0 + 1.3], [lot.x0 + 1, lot.z1 - 1.3, lot.x1 - 1, lot.z1 - 1], [lot.x0 + 1, lot.z0 + 1, lot.x0 + 1.3, lot.z1 - 1], [lot.x1 - 1.3, lot.z0 + 1, lot.x1 - 1, lot.z1 - 1]]) G.props.box(a, c, e, d, CURB, CURB + 2.2, 3, rnd() < 0.5 ? org : grey);
    const fx = (lot.x0 + lot.x1) / 2 - 3, fz = (lot.z0 + lot.z1) / 2, W = Math.min(lot.x1 - lot.x0 - 18, 24), D = Math.min(lot.z1 - lot.z0 - 18, 18), floors = 2 + Math.floor(rnd() * 3), conc = new THREE.Color(0.62, 0.61, 0.58);
    for (let fl = 0; fl <= floors; fl++) { const y = CURB + fl * 3.6; G.props.box(fx - W / 2, fz - D / 2, fx + W / 2, fz + D / 2, y, y + 0.3, 4, conc); }
    for (let i = 0; i <= 3; i++) for (let j = 0; j <= 2; j++) G.props.box(fx - W / 2 + i * W / 3 - 0.25, fz - D / 2 + j * D / 2 - 0.25, fx - W / 2 + i * W / 3 + 0.25, fz - D / 2 + j * D / 2 + 0.25, CURB, CURB + floors * 3.6 + 2.4, 3, conc);
    addCollider({ type: 'box', x0: fx - W / 2, x1: fx + W / 2, z0: fz - D / 2, z1: fz + D / 2 }, ctx.colliders);
    const T = new GB(true), cx = lot.x1 - 8, cz = lot.z1 - 8, mast = 40 + floors * 3;                                    // the crane
    for (const [dx, dz] of [[-0.7, -0.7], [0.7, -0.7], [0.7, 0.7], [-0.7, 0.7]]) tube(T, [dx, CURB, dz], [dx, mast, dz], 0.12, yel);
    for (let y = 2; y < mast; y += 3) { tube(T, [-0.7, y, -0.7], [0.7, y + 3, -0.7], 0.06, yel); tube(T, [-0.7, y, 0.7], [0.7, y + 3, 0.7], 0.06, yel); }
    tube(T, [-9, mast + 1.2, 0], [34, mast + 1.2, 0], 0.4, yel); tube(T, [-9, mast + 1.2, 0.9], [34, mast + 1.2, 0.9], 0.1, yel); T.box(-0.9, -0.9, 0.9, 0.9, mast, mast + 1.2, 3, grey); T.box(-9.5, -1.1, -5, 1.1, mast - 2.4, mast + 1.2, 3, new THREE.Color(0.35, 0.35, 0.37)); T.box(-0.6, 1.0, 1.4, 2.6, mast - 1.6, mast + 0.8, 3, org);
    tube(T, [24, mast + 0.8, 0], [24, mast - 14, 0], 0.05, grey); T.box(23.5, -0.6, 24.5, 0.6, mast - 16, mast - 14, 3, org);
    G.props.addTransformed(T, rnd() * Math.PI * 2, cx, 0, cz); addCollider({ type: 'circ', x: cx, z: cz, r: 1.6 }, ctx.colliders);
    for (let k = 0; k < 3; k++) { const px = lot.x0 + 5 + rnd() * 6, pz = lot.z0 + 5 + rnd() * (lot.z1 - lot.z0 - 10); G.props.loft(circlePoly(px, pz, 2.2, 8), CURB, circlePoly(px, pz, 0.3, 8), CURB + 1.9, 4, new THREE.Color(0.78, 0.7, 0.52)); }
    G.props.box(lot.x0 + 3, lot.z1 - 7, lot.x0 + 9, lot.z1 - 3, CURB, CURB + 2.6, 3, new THREE.Color(0.9, 0.9, 0.88));
  }
  // The signature skyscrapers: each block a different silhouette (see SIGNATURE in grid.js).
  signature(ctx, r, kind, rnd) {
    const G = ctx.gb, cx = (r.x0 + r.x1) / 2, cz = (r.z0 + r.z1) / 2, fg = this.style.glass.fac, fm = this.style.modern.fac, metal = METAL;
    const rect = (w, d, ox = 0, oz = 0, a = 0) => { const c = Math.cos(a), s = Math.sin(a); return [[-w / 2, d / 2], [w / 2, d / 2], [w / 2, -d / 2], [-w / 2, -d / 2]].map(([x, z]) => [cx + ox + x * c + z * s, cz + oz - x * s + z * c]); };
    const chamfer = (w, ch, ox = 0, oz = 0) => chamferRect({ x0: cx + ox - w / 2, x1: cx + ox + w / 2, z0: cz + oz - w / 2, z1: cz + oz + w / 2 }, ch);
    const colGlass = () => GLASS[(rnd() * GLASS.length) | 0], colMod = () => MODERN[(rnd() * MODERN.length) | 0], trim = new THREE.Color(0.93, 0.92, 0.9), gold = new THREE.Color(0.9, 0.7, 0.25);
    const sect = (poly, y0, y1, style, col, uo = 0) => {
      const st = this.style[style]; G[style].extrude(poly, y0, y1, st.fac.w, st.fac.h, col, uo, true);
      G.roof.cap(poly, y1, 8, new THREE.Color(0.52, 0.52, 0.54)); G.roof.extrude(offsetPoly(poly, 0.05), y1, y1 + 0.9, 8, 8, trim, 0, false);
    };
    const light = (x, z, y) => G.props.box(x - 0.5, z - 0.5, x + 0.5, z + 0.5, y, y + 1.4, 3, new THREE.Color(0.95, 0.2, 0.15));
    const mast = (x, z, y0, len) => { G.props.box(x - 0.25, z - 0.25, x + 0.25, z + 0.25, y0, y0 + len, 3, metal); light(x, z, y0 + len); };
    const tip = (poly, y0, y1, col, px = cx, pz = cz) => { G.roof.loft(poly, y0, poly.map(() => [px, pz]), y1, 6, col); };
    // a wide podium under every one of them, with a stone plinth, so they stand on something
    const plinth = (w, h) => { sect(rect(w, w), CURB, CURB + h, 'modern', new THREE.Color(0.93, 0.91, 0.87)); addCollider({ type: 'box', x0: cx - w / 2, x1: cx + w / 2, z0: cz - w / 2, z1: cz + w / 2, bld: { use: 'office', h } }, ctx.colliders); };
    if (kind === 'crown') {                                                              // an art-deco tower: setbacks, corner fins, a stepped crown, a spire
      plinth(110, 12); let y = CURB + 12, c = colMod();
      for (const [w, h] of [[74, 100], [60, 44], [46, 40], [32, 30]]) { sect(chamfer(w, 5), y, y + h, 'modern', c, 0); for (const [sx, sz] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) G.props.box(cx + sx * (w / 2 - 1.6) - 0.9, cz + sz * (w / 2 - 1.6) - 0.9, cx + sx * (w / 2 - 1.6) + 0.9, cz + sz * (w / 2 - 1.6) + 0.9, y, y + h + 2.5, 3, trim); y += h; }
      tip(chamfer(22, 3), y, y + 22, gold); mast(cx, cz, y + 22, 30);
    } else if (kind === 'twist') {                                                       // twenty-degree turns, storey on storey
      plinth(100, 10); let y = CURB + 10; const c = colGlass();
      for (let k = 0; k < 11; k++) { sect(rect(46 - k * 1.2, 46 - k * 1.2, 0, 0, k * 0.13), y, y + 17, 'glass', c, k * 0.13); y += 17; }
      mast(cx, cz, y, 22);
    } else if (kind === 'pyramid') {
      plinth(96, 10); const c = colGlass(); sect(chamfer(56, 6), CURB + 10, CURB + 130, 'glass', c);
      G.glass.loft(chamfer(56, 6), CURB + 130.9, chamfer(56, 6).map(() => [cx, cz]), CURB + 182, 8, new THREE.Color(0.7, 0.82, 0.92)); mast(cx, cz, CURB + 182, 14);
    } else if (kind === 'twin') {                                                        // two towers and a sky bridge
      plinth(112, 10);
      for (const [ox, h] of [[-32, 154], [32, 140]]) { sect(chamfer(38, 4, ox, 0), CURB + 10, CURB + h, 'modern', colMod()); tip(chamfer(24, 3, ox, 0), CURB + h + 1, CURB + h + 14, metal, cx + ox, cz); G.props.box(cx + ox - 0.25, cz - 0.25, cx + ox + 0.25, cz + 0.25, CURB + h + 14, CURB + h + 34, 3, metal); light(cx + ox, cz, CURB + h + 34); }
      G.glass.box(cx - 14, cz - 9, cx + 14, cz + 9, CURB + 96, CURB + 108, 4, new THREE.Color(0.55, 0.65, 0.8)); G.props.box(cx - 14, cz - 9.2, cx + 14, cz + 9.2, CURB + 108, CURB + 109.2, 3, metal);
    } else if (kind === 'round') {                                                       // a drum with a ring round it halfway up
      plinth(100, 10); const c = colGlass(); sect(circlePoly(cx, cz, 26, 36), CURB + 10, CURB + 178, 'glass', c);
      G.props.extrude(circlePoly(cx, cz, 33, 40), CURB + 118, CURB + 121, 4, 4, new THREE.Color(0.22, 0.24, 0.28), 0, true); G.props.cap(circlePoly(cx, cz, 33, 40), CURB + 121, 4, new THREE.Color(0.3, 0.32, 0.36));
      G.props.extrude(circlePoly(cx, cz, 10, 20), CURB + 178.9, CURB + 182, 4, 4, trim, 0, true); mast(cx, cz, CURB + 182, 30);
    } else if (kind === 'lean') {                                                        // each storey a little to one side
      plinth(100, 10); let y = CURB + 10; const c = colMod();
      for (let k = 0; k < 9; k++) { sect(rect(44, 44, -16 + k * 3.8, 0), y, y + 17.5, 'modern', c, k * 0.1); y += 17.5; }
      mast(cx + 15, cz, y, 22);
    } else if (kind === 'portal') {                                                      // two slabs joined at the top, a gap you can see through
      plinth(112, 10);
      for (const ox of [-26, 26]) sect(rect(24, 46, ox, 0), CURB + 10, CURB + 160, 'glass', colGlass());
      sect(rect(28, 46, 0, 0), CURB + 112, CURB + 160, 'modern', colMod());
    } else if (kind === 'needle') {                                                      // slim, very tall, with a long spire
      plinth(84, 10); sect(chamfer(28, 4), CURB + 10, CURB + 190, 'glass', colGlass()); sect(chamfer(20, 3), CURB + 191, CURB + 232, 'glass', colGlass()); tip(chamfer(14, 2), CURB + 233, CURB + 252, metal); mast(cx, cz, CURB + 252, 40);
    } else if (kind === 'terrace') {                                                     // stepped back, a garden on every roof
      plinth(110, 8); let y = CURB + 8; const c = colMod();
      for (const w of [86, 72, 58, 44, 30]) { sect(rect(w, w), y, y + 24, 'modern', c); G.park.cap(rect(w + 6, w + 6).map(p => p), y + 24.2, 18, GRASS_TINT); y += 24; for (let k = 0; k < 8; k++) { const a = k / 8 * Math.PI * 2; ctx.L.bushes.push([cx + Math.cos(a) * (w / 2 + 1.5), cz + Math.sin(a) * (w / 2 + 1.5), 1.0 + rnd() * 0.6, y + 0.2]); } }
      mast(cx, cz, y, 24);
    } else {                                                                             // a thin wide blade, turned off the grid
      plinth(110, 10); sect(rect(86, 18, 0, 0, 0.35), CURB + 10, CURB + 185, 'glass', colGlass()); sect(rect(60, 14, 0, 0, 0.35), CURB + 186, CURB + 205, 'glass', colGlass()); mast(cx, cz, CURB + 205, 20);
    }
  }

  // --- The roads that are not on the grid (avenues.js) -------------------------------------------------------------------
  // The kerb along each edge, the markings down the middle and along the lanes, lamps and trees along the pavements. Each stretch is made by the
  // region its middle is in.
  *avenues(ctx, ri, rj) {
    const x0 = -N * SP + ri * REGION, z0 = -N * SP + rj * REGION, x1 = x0 + REGION, z1 = z0 + REGION, G = ctx.gb, L = ctx.L, rnd = mulberry32(Math.imul(ri + 11, 7919) ^ Math.imul(rj + 7, 104729));
    const lineW = new THREE.Color(0.9, 0.9, 0.86), lineY = new THREE.Color(0.92, 0.7, 0.2), uv = [[0, 0], [1, 0], [1, 1], [0, 1]];
    const onGrid = (x, z) => { const kx = clamp(Math.round(x / SP), -N, N), kz = clamp(Math.round(z / SP), -N, N); return Math.abs(x - kx * SP) < hw(kx) + 2 || Math.abs(z - kz * SP) < hw(kz) + 2; };
    for (const A of AVENUES) for (let i = 0; i < A.n - 1; i++) {
      const mx = (A.x[i] + A.x[i + 1]) / 2, mz = (A.z[i] + A.z[i + 1]) / 2; if (mx < x0 || mx >= x1 || mz < z0 || mz >= z1) continue;
      if (performance.now() > this.deadline) yield;
      const ax = A.x[i], az = A.z[i], bx = A.x[i + 1], bz = A.z[i + 1], nx = -A.tz[i], nz = A.tx[i], len = Math.hypot(bx - ax, bz - az), s0 = A.s[i];
      const cr = nearestAvenue(mx, mz, A); if (cr && cr.d < cr.a.W + 7) continue;                // (where another road crosses this one the junction is left open: no kerb, no lines, no lamps)
      const P = (o, f, y) => [ax + (bx - ax) * f + nx * o, y, az + (bz - az) * f + nz * o];
      const strip = (o0, o1, col, f0 = 0, f1 = 1) => quadToward(G.amark, P(o0, f0, 0.012), P(o0, f1, 0.012), P(o1, f1, 0.012), P(o1, f0, 0.012), uv, col, [0, 1, 0]);
      for (const s of [-1, 1]) {                                                                      // the kerb, facing the road
        const o = s * (A.hw - 0.02), pa = P(o, 0, 0), pb = P(o, 1, 0);
        quadToward(G.acurb, pa, pb, [pb[0], CURB, pb[2]], [pa[0], CURB, pa[2]], [[0, 0], [len / 4, 0], [len / 4, 0.04], [0, 0.04]], WHITE, [-nx * s, 0, -nz * s]);
      }
      if (A.kind === 'diag') {
        strip(-0.22, -0.08, lineY); strip(0.08, 0.22, lineY);                                         // a double yellow line down the middle
        for (const s of [-1, 1]) {
          strip(s * (A.hw - 0.75) - 0.07, s * (A.hw - 0.75) + 0.07, lineW);                          // a solid edge line each side
          for (let d0 = Math.floor(s0 / 9) * 9; d0 < s0 + len; d0 += 9) { const f0 = Math.max(0, (d0 - s0) / len), f1 = Math.min(1, (d0 + 3 - s0) / len); if (f1 > f0) strip(s * 5.4 - 0.07, s * 5.4 + 0.07, lineW, f0, f1); }      // dashes between the lanes
        }
      } else for (let d0 = Math.floor(s0 / 8) * 8; d0 < s0 + len; d0 += 8) { const f0 = Math.max(0, (d0 - s0) / len), f1 = Math.min(1, (d0 + 3 - s0) / len); if (f1 > f0) strip(-0.07, 0.07, lineW, f0, f1); }      // (a dashed line down a lane road)
      // lamps every 38 m on alternate sides, trees between them (the lamps lean over the road)
      if (Math.floor(A.s[i + 1] / 38) > Math.floor(s0 / 38)) {
        const s = Math.floor(s0 / 38) % 2 ? 1 : -1, o = s * (A.hw + 1.1), x = mx + nx * o, z = mz + nz * o, yaw = Math.atan2(-nx * s, -nz * s);
        if (!onGrid(x, z) && roadSdf(x, z) > 0.5 && !wet(x, z, 0.5)) { L.lamps.push([x, z, yaw, CURB]); addCollider({ type: 'circ', x, z, r: 0.25, brk: { kind: 'lamp', i: L.lamps.length - 1, yaw, key: brkKey(x, z) } }, ctx.colliders); }
      }
      if (A.kind === 'diag' && Math.floor((A.s[i + 1] + 19) / 38) > Math.floor((s0 + 19) / 38)) for (const s of [-1, 1]) { const o = s * (A.hw + 3.3), x = mx + nx * o, z = mz + nz * o; if (!onGrid(x, z)) this.tree(ctx, x, z, 1.1 + rnd() * 0.5, CURB, false); }
    }
  }
  // A lot that a road across the grid goes through or by. A diagonal cuts it into wedges: a building on each (shaped to it), or a little park where
  // too small. A winding road just turns it to lawn.
  *avenueLot(ctx, lot, zone, d, rnd) {
    const res = lotPieces(lot); if (!res) return false;
    if (res.hill) { this.riverLot(ctx, lot, rnd); return true; }                  // (a winding road through a lot: the lot goes to lawn)
    for (const poly of res.pieces) {
      const inner = offsetPoly(poly, -(1.1 + rnd() * 1.1)), a = polyArea(inner), per = inner.reduce((s, p, k) => s + Math.hypot(p[0] - inner[(k + 1) % inner.length][0], p[1] - inner[(k + 1) % inner.length][1]), 0);
      if (inner.length < 3 || a < 330 || 2 * a / per < 4.6 || polyArea(poly) < 80) this.pocketPark(ctx, poly, rnd); else this.polyBuilding(ctx, ccw(inner), zone, d, rnd);
      if (performance.now() > this.deadline) yield;
    }
    return true;
  }
  // A building on any convex footprint (a wedge between a diagonal road and the grid): its walls straight up, a flat roof, a plinth; the colliders
  // are a stack of boxes down it.
  polyBuilding(ctx, P, zone, d, rnd) {
    const { style: st0, h } = this.pickStyle(zone, d, true, [], rnd, ctx), style = st0 === 'shop' ? 'apt' : st0, { fac, pal } = this.style[style], G = ctx.gb; let col = pal[(rnd() * pal.length) | 0];
    if (style === 'glass' || style === 'modern') col = col.clone().offsetHSL(0, 0, (hash3(Math.round(P[0][0]), Math.round(P[0][1]), 211) - 0.5) * 0.05);          // (as buildMass: each tower its own glass)
    const top = CURB + h, rc = new THREE.Color(0.55 + rnd() * 0.15, 0.53 + rnd() * 0.12, 0.52 + rnd() * 0.1), trim = new THREE.Color(0.93, 0.92, 0.9).multiplyScalar(0.9 + rnd() * 0.1);
    G[style].extrude(P, CURB, top, fac.w, fac.h, col, Math.floor(rnd() * 4) / 4, false);
    G.roof.cap(P, top, 8, rc); G.roof.extrude(offsetPoly(P, 0.05), top, top + 0.75, 8, 8, trim, 0, false);
    G.props.extrude(offsetPoly(P, 0.25), CURB, CURB + 1.1, 4, 4, STONE, 0, false);
    let zmin = 1e9, zmax = -1e9; for (const p of P) { zmin = Math.min(zmin, p[1]); zmax = Math.max(zmax, p[1]); }
    const span = z => { let lo = 1e9, hi = -1e9; for (let k = 0; k < P.length; k++) { const a = P[k], b = P[(k + 1) % P.length]; if ((a[1] <= z && b[1] > z) || (b[1] <= z && a[1] > z)) { const x = a[0] + (z - a[1]) / (b[1] - a[1]) * (b[0] - a[0]); lo = Math.min(lo, x); hi = Math.max(hi, x); } } return [lo, hi]; };
    for (let z = zmin; z < zmax - 0.2; z += 1.5) { const [l0, h0] = span(Math.min(zmax - 0.01, z + 0.01)), [l1, h1] = span(Math.max(zmin + 0.01, Math.min(zmax - 0.01, z + 1.49))), lo = Math.max(l0, l1) + 0.1, hi = Math.min(h0, h1) - 0.1; if (hi - lo > 0.5) addCollider({ type: 'box', x0: lo, x1: hi, z0: z, z1: Math.min(zmax, z + 1.5) }, ctx.colliders); }
  }
  // A wedge too small to build on: a little park with a few trees and a bench.
  pocketPark(ctx, P, rnd) {
    if (polyArea(P) < 30) return;
    ctx.gb.park.cap(P, CURB + 0.03, 18, GRASS_TINT);
    const inner = offsetPoly(P, -2.5), inside = (q, x, z) => { for (let k = 0; k < q.length; k++) { const a = q[k], b = q[(k + 1) % q.length]; if ((b[0] - a[0]) * (z - a[1]) - (b[1] - a[1]) * (x - a[0]) > 0) return false; } return true; };
    let xs = P.map(p => p[0]), zs = P.map(p => p[1]); const bx0 = Math.min(...xs), bx1 = Math.max(...xs), bz0 = Math.min(...zs), bz1 = Math.max(...zs), n = Math.min(6, Math.round(polyArea(P) / 140));
    for (let k = 0, t = 0; k < n && t < 40; t++) { const x = bx0 + rnd() * (bx1 - bx0), z = bz0 + rnd() * (bz1 - bz0); if (inner.length >= 3 && inside(inner, x, z)) { this.tree(ctx, x, z, 0.9 + rnd() * 0.6, CURB + 0.03, rnd() < 0.3); k++; } }
  }

  // A roundabout: a kerbed island with something on it (a fountain, an obelisk, a grove or a statue), a white line round it, and a
  // small island splitting each side street's traffic. No traffic lights. Cars circle it (traffic.js) and can't drive over it.
  roundabout(ctx, i, j) {
    ctx.setPoint(i * SP, j * SP, 1.6);
    const cx = i * SP, cz = j * SP, G = ctx.gb, L = ctx.L, Ri = RB.island, rnd = mulberry32(Math.imul(i + 500, 7919) ^ Math.imul(j + 500, 104729)), kind = Math.floor(hash3(i, j, 43) * 4);
    const ring = circlePoly(cx, cz, Ri, 40);
    G.curb.extrude(ring, 0, 0.24, 4.5, 4.5, WHITE, 0, true);
    G.park.cap(ring, 0.24, 18, GRASS_TINT);
    const stone = new THREE.Color(0.78, 0.76, 0.72), gold = new THREE.Color(0.9, 0.7, 0.25), water = new THREE.Color(0.3, 0.6, 0.75), white = new THREE.Color(0.93, 0.92, 0.9);
    const y0 = 0.24, disc = (r, n = 20) => circlePoly(cx, cz, r, n);
    if (kind === 0) {                                                                    // a fountain: a stone basin, water, a column and a bowl
      G.props.extrude(disc(4.6, 24), y0, y0 + 0.7, 4, 4, stone, 0, true); G.props.cap(disc(4.6, 24), y0 + 0.7, 4, stone);
      G.props.cap(disc(4.2, 24), y0 + 0.78, 4, water);
      G.props.extrude(disc(0.55, 12), y0, y0 + 3.2, 4, 4, stone, 0, true); G.props.cap(disc(0.55, 12), y0 + 3.2, 4, stone);
      G.props.loft(disc(1.9, 16), y0 + 2.9, disc(0.6, 16), y0 + 2.3, 4, stone); G.props.cap(disc(1.7, 16), y0 + 2.88, 4, water);
    } else if (kind === 1) {                                                             // an obelisk on a stepped plinth
      for (let s = 0; s < 3; s++) G.props.box(cx - 3 + s * 0.7, cz - 3 + s * 0.7, cx + 3 - s * 0.7, cz + 3 - s * 0.7, y0 + s * 0.35, y0 + s * 0.35 + 0.35, 4, stone);
      const sq = h => [[cx - h, cz + h], [cx + h, cz + h], [cx + h, cz - h], [cx - h, cz - h]], h0 = 1.05, tall = 13 + rnd() * 4;
      G.props.loft(sq(h0), y0 + 1.05, sq(h0 * 0.52), y0 + tall, 4, white);
      G.props.loft(sq(h0 * 0.52), y0 + tall, [[cx, cz], [cx, cz], [cx, cz], [cx, cz]], y0 + tall + 1.4, 4, gold);
      for (let k = 0; k < 4; k++) { const a = k * Math.PI / 2 + Math.PI / 4; this.tree(ctx, cx + Math.cos(a) * 5.2, cz + Math.sin(a) * 5.2, 0.9, y0, true); }
    } else if (kind === 2) {                                                             // a small wood
      for (let k = 0; k < 7; k++) { const a = k / 7 * Math.PI * 2 + rnd(), r = k ? 3.2 + rnd() * 1.4 : 0; this.tree(ctx, cx + Math.cos(a) * r, cz + Math.sin(a) * r, 1.2 + rnd() * 0.8, y0, k % 3 === 2); }
      for (let k = 0; k < 10; k++) { const a = rnd() * 6.28, r = 3 + rnd() * 3; L.bushes.push([cx + Math.cos(a) * r, cz + Math.sin(a) * r, 0.7 + rnd() * 0.6, y0]); }
    } else {                                                                             // a statue on a column, ringed with flower beds
      G.props.extrude(disc(2.6), y0, y0 + 0.9, 4, 4, stone, 0, true); G.props.cap(disc(2.6), y0 + 0.9, 4, stone);
      G.props.extrude(disc(0.9, 12), y0 + 0.9, y0 + 4.6, 4, 4, stone, 0, true); G.props.cap(disc(0.9, 12), y0 + 4.6, 4, stone);
      G.props.box(cx - 0.45, cz - 0.3, cx + 0.45, cz + 0.3, y0 + 4.6, y0 + 6.1, 3, gold); G.props.box(cx - 0.3, cz - 0.25, cx + 0.3, cz + 0.25, y0 + 6.1, y0 + 6.7, 3, gold);
      for (let k = 0; k < 14; k++) { const a = k / 14 * Math.PI * 2; L.bushes.push([cx + Math.cos(a) * 4.8, cz + Math.sin(a) * 4.8, 0.55 + rnd() * 0.25, y0]); }
    }
    addCollider({ type: 'circ', x: cx, z: cz, r: Ri }, ctx.colliders);
    // a white line round the island (a strip of quads), and a splitter island on each minor approach
    const lineCol = new THREE.Color(0.9, 0.9, 0.86), n = 48, ringStrip = (gb, r0, r1, y, col) => {
      for (let k = 0; k < n; k++) {
        const a = k / n * Math.PI * 2, b = (k + 1) / n * Math.PI * 2, P = (r, t) => [cx + Math.cos(t) * r, y, cz + Math.sin(t) * r];
        quadToward(gb, P(r0, a), P(r0, b), P(r1, b), P(r1, a), [[P(r0, a)[0] / 6, P(r0, a)[2] / 6], [P(r0, b)[0] / 6, P(r0, b)[2] / 6], [P(r1, b)[0] / 6, P(r1, b)[2] / 6], [P(r1, a)[0] / 6, P(r1, a)[2] / 6]], col, [0, 1, 0]);
      }
    };
    ringStrip(G.walk, Ri, Ri + 1.5, 0.05, WHITE);                                                     // a paved apron round the kerb (for lorries), a step above the road
    G.curb.extrude(circlePoly(cx, cz, Ri + 1.5, 48), 0, 0.05, 4.5, 4.5, WHITE, 0, true);
    ringStrip(G.mark, Ri + 1.7, Ri + 1.9, 0.014, lineCol);
    for (const [dx, dz] of [[0, 1], [0, -1], [1, 0], [-1, 0]]) {
      if (isBlvd(dx !== 0 ? j : i)) continue;                                            // a boulevard has its median
      const rx = -dz, rz = dx, P = (t, s) => [cx + dx * t + rx * s, cz + dz * t + rz * s];
      const isl = ccw([P(RB.outer + 1.0, -0.9), P(RB.outer + 1.0, 0.9), P(RB.outer + 9, 0.15), P(RB.outer + 9, -0.15)]);
      G.walk.cap(isl, CURB + 0.03, 6, WHITE); G.curb.extrude(isl, 0, CURB + 0.03, 4.5, 4.5, WHITE, 0, false);
    }
  }

  // --- Buildings ----------------------------------------------------------------------
  pickStyle(zone, d, onBlvd, faces, rnd, ctx) {
    const r = rnd();
    let style, h;
    if (ctx && ctx.old) {                                                  // the old town: three or four storeys of brick, plaster and shops
      if (onBlvd && r < 0.5) { style = 'shop'; h = 5 + rnd() * 1.4; } else { style = rnd() < 0.5 ? 'brick' : 'apt'; h = 10.5 + Math.floor(rnd() * 3) * 3.5; }
    } else if (ctx && ctx.cur && docksBlock(ctx.cur[0], ctx.cur[1])) {   // the docks: long low warehouses
      style = rnd() < 0.6 ? 'brick' : 'modern'; h = 8.4 + Math.floor(rnd() * 2) * 3.5;
    } else if (zone === 'down') {
      style = r < 0.62 ? 'glass' : r < 0.9 ? 'modern' : 'apt';
      h = style === 'apt' ? 28 + rnd() * 18 : 46 + Math.pow(rnd(), 1.15) * 150 * clamp(1.35 - d / 520, 0.4, 1);
    } else if (zone === 'mid') {
      if (onBlvd && r < 0.4) { style = 'shop'; h = 4.8 + rnd() * 1.6; }
      else if (r < 0.62) { style = rnd() < 0.45 ? 'brick' : 'apt'; h = 10.5 + Math.floor(rnd() * 6) * 3.5; }
      else { style = rnd() < 0.5 ? 'glass' : 'modern'; h = 17 + rnd() * 38; }
    } else if (zone === 'low') {
      if (onBlvd && r < 0.6) { style = 'shop'; h = 4.6 + rnd() * 1.8; }
      else if (r < 0.75) { style = rnd() < 0.5 ? 'brick' : 'apt'; h = 7 + Math.floor(rnd() * 4) * 3.5; }
      else { style = 'modern'; h = 10.5 + rnd() * 14; }
    } else {
      style = onBlvd ? 'shop' : rnd() < 0.5 ? 'apt' : 'brick';
      h = style === 'shop' ? 4.6 + rnd() * 1.6 : 7 + Math.floor(rnd() * 3) * 3.5;
    }
    if (!faces.length && style === 'shop') { style = 'apt'; h = 7 + Math.floor(rnd() * 3) * 3.5; }
    return { style, h: style === 'shop' ? h : snap(h) };
  }

  addBuilding(ctx, lot, faces, zone, d, onBlvd, rnd) {
    const { style, h } = this.pickStyle(zone, d, onBlvd, faces, rnd, ctx);
    const g = 1.0 + rnd() * 1.6;
    const b = { x0: lot.x0 + g, z0: lot.z0 + g, x1: lot.x1 - g, z1: lot.z1 - g };
    // Shops and towers build right up to the pavement; low blocks sit behind a hedge.
    const front = (style === 'apt' || style === 'brick') && zone !== 'down' ? 3.6 : 0.3;
    for (const f of faces) {
      if (f.dir[0] < 0) b.x0 = lot.x0 + front; if (f.dir[0] > 0) b.x1 = lot.x1 - front;
      if (f.dir[1] < 0) b.z0 = lot.z0 + front; if (f.dir[1] > 0) b.z1 = lot.z1 - front;
      if (front > 1) this.hedgeRow(ctx, lot, f);
    }
    if (style !== 'shop') {                                                    // whole window bays, so facades don't end mid-window
      for (const [lo, hi] of [['x0', 'x1'], ['z0', 'z1']]) {
        const len = b[hi] - b[lo], q = Math.floor(len / 4) * 4;
        if (q >= 8 && q < len) { const mid = (b[lo] + b[hi]) / 2; b[lo] = mid - q / 2; b[hi] = mid + q / 2; }
      }
    }
    if (b.x1 - b.x0 < 6 || b.z1 - b.z0 < 6) return;
    this.buildMass(ctx, b, style, h, faces, rnd);
  }

  // A pitched roof over the rectangle (x0, z0)-(x1, z1) of walls whose tops are at ey: a hip roof (four slopes) or a gable roof (two slopes, and a
  // gable wall at each end in the colour `wall`), its eaves `e` out from the walls, rising `rise` to a ridge along the longer side. Tiles are laid with
  // the courses along the eaves (the texture's v runs up each slope, 2 m to a copy), and there is everything a real roof has round its edge: a fascia
  // board, a gutter in front of it and downpipes at the corners, the soffit under the overhang, a ridge cap along the top and (o.chimney) a brick
  // chimney with a cap and pots.
  pitchedRoof(ctx, x0, z0, x1, z1, ey, o = {}) {
    const G = ctx.gb, e = o.e ?? 0.55, rise = o.rise ?? 3.2, col = o.col || TILES[0], gable = !!o.gable, T = 2.0;
    const ex0 = x0 - e, ex1 = x1 + e, ez0 = z0 - e, ez1 = z1 + e, wx = ex1 - ex0, wz = ez1 - ez0, alongX = wx >= wz, ry = ey + rise;
    const hx = (ex0 + ex1) / 2, hz = (ez0 + ez1) / 2, half = alongX ? (gable ? wx / 2 : (wx - wz) / 2) : (gable ? wz / 2 : (wz - wx) / 2);
    const rA = alongX ? [hx - half, hz] : [hx, hz - half], rB = alongX ? [hx + half, hz] : [hx, hz + half];
    // One slope: a quad (a trapezium, or a triangle at a hipped end) from the eave line (p, q) up to the ridge points (rq, rp), its UVs along the eave and up the slope.
    const slope = (p, q, rq, rp) => {
      const ux = q[0] - p[0], uz = q[1] - p[1], ul = Math.hypot(ux, uz) || 1, dx = ux / ul, dz = uz / ul;
      const uv = P => { const along = (P[0] - p[0]) * dx + (P[2] - p[1]) * dz, h = Math.abs((P[0] - p[0]) * dz - (P[2] - p[1]) * dx), s2 = Math.hypot(h, P[1] - ey); return [along / T, s2 / T]; };
      const A = [p[0], ey, p[1]], B = [q[0], ey, q[1]], C = [rq[0], ry, rq[1]], D = [rp[0], ry, rp[1]];
      G.tile.q4(A, B, C, D, [uv(A), uv(B), uv(C), uv(D)], col);
    };
    const c00 = [ex0, ez0], c10 = [ex1, ez0], c11 = [ex1, ez1], c01 = [ex0, ez1];
    // (round the eaves anticlockwise seen from above, z down the page: each slope faces out)
    if (alongX) { slope(c01, c11, rB, rA); slope(c10, c00, rA, rB); if (!gable) { slope(c11, c10, rB, rB); slope(c00, c01, rA, rA); } }
    else { slope(c11, c10, rA, rB); slope(c00, c01, rB, rA); if (!gable) { slope(c10, c00, rA, rA); slope(c01, c11, rB, rB); } }
    // The ridge cap.
    if (alongX) G.tile.box(rA[0], hz - 0.11, rB[0], hz + 0.11, ry - 0.06, ry + 0.08, 4, col.clone().multiplyScalar(0.8)); else G.tile.box(hx - 0.11, rA[1], hx + 0.11, rB[1], ry - 0.06, ry + 0.08, 4, col.clone().multiplyScalar(0.8));
    // The edge: the soffit under the overhang, the fascia board, the gutter (dark grey, a little in front of it and lower), downpipes at the corners. The
    // walls, fascia and boards are in `plain`, which is drawn at any distance (props are only drawn near by).
    const trim = o.fascia || trimWhite, soffit = o.soffit || trimWhite, gutter = new THREE.Color(0.22, 0.23, 0.24), Z = [[0, 0], [0, 0], [0, 0], [0, 0]];
    if (gable) {
      // In the frame of the roof: `a` along the ridge, `t` across it. The gable walls go right up under the tiles (a band, then the triangle), and
      // along each verge there is a barge board and the underside of the overhang.
      const P = (a, t, y) => alongX ? [a, y, t] : [t, y, a], ce0 = alongX ? ez0 : ex0, ce1 = alongX ? ez1 : ex1, cm = (ce0 + ce1) / 2, halfW = (ce1 - ce0) / 2;
      const c0 = alongX ? z0 : x0, c1 = alongX ? z1 : x1, yAt = t => ey + rise * (1 - Math.abs(t - cm) / halfW), wall = (o.wall || WHITE).clone().multiply(PLASTER);
      const ends = alongX ? [[x0, ex0, -1], [x1, ex1, 1]] : [[z0, ez0, -1], [z1, ez1, 1]];
      for (const [a, ae, out] of ends) {
        const dir = alongX ? [out, 0, 0] : [0, 0, out], u = yAt(c0) - 0.05;
        quadToward(G.plain, P(a, c0, ey), P(a, c1, ey), P(a, c1, u), P(a, c0, u), Z, wall, dir);
        quadToward(G.plain, P(a, c0, u), P(a, c1, u), P(a, cm, ry - 0.05), P(a, cm, ry - 0.05), Z, wall, dir);
        for (const [t0, t1] of [[ce0, cm], [cm, ce1]]) {
          quadToward(G.plain, P(ae, t0, yAt(t0) + 0.04), P(ae, t1, yAt(t1) + 0.04), P(ae, t1, yAt(t1) - 0.2), P(ae, t0, yAt(t0) - 0.2), Z, trim, dir);
          quadToward(G.plain, P(ae, t0, yAt(t0) - 0.2), P(ae, t1, yAt(t1) - 0.2), P(a, t1, yAt(t1) - 0.2), P(a, t0, yAt(t0) - 0.2), Z, soffit, [0, -1, 0]);
        }
      }
      // Along the two eaves: the soffit, the fascia and the gutter.
      for (const [t, out] of [[ce0, -1], [ce1, 1]]) {
        const w0 = alongX ? ex0 : ez0, w1 = alongX ? ex1 : ez1, tw = alongX ? (out < 0 ? z0 : z1) : (out < 0 ? x0 : x1), dir = alongX ? [0, 0, out] : [out, 0, 0];
        quadToward(G.plain, P(w0, t, ey + 0.04), P(w1, t, ey + 0.04), P(w1, t, ey - 0.24), P(w0, t, ey - 0.24), Z, trim, dir);
        quadToward(G.plain, P(w0, t, ey - 0.22), P(w1, t, ey - 0.22), P(w1, tw, ey - 0.22), P(w0, tw, ey - 0.22), Z, soffit, [0, -1, 0]);
        const g0 = t + out * 0.02, g1 = t + out * 0.14;
        if (alongX) G.props.box(w0, Math.min(g0, g1), w1, Math.max(g0, g1), ey - 0.2, ey - 0.06, 3, gutter); else G.props.box(Math.min(g0, g1), w0, Math.max(g0, g1), w1, ey - 0.2, ey - 0.06, 3, gutter);
      }
    } else {
      const eave = [c01, c11, c10, c00];
      G.props.ceil(ex0, ez0, ex1, ez1, ey - 0.22, 4, soffit);
      G.plain.extrude(eave, ey - 0.24, ey + 0.04, 4, 4, trim, 0, false);
      G.props.extrude(offsetPoly(eave, 0.07), ey - 0.2, ey - 0.06, 4, 4, gutter, 0, false);
    }
    for (const [cx, cz] of [[x0 + 0.08, z0 + 0.08], [x1 - 0.08, z1 - 0.08]]) G.props.box(cx - 0.045, cz - 0.045, cx + 0.045, cz + 0.045, o.base ?? CURB, ey - 0.12, 3, gutter);
    if (o.chimney) {                                                                                              // a brick chimney through the slope, with a cap and two pots
      const [cx, cz] = o.chimney, brick = CHIMNEY, top = ry + 0.9;
      G.plain.box(cx - 0.4, cz - 0.3, cx + 0.4, cz + 0.3, ey + rise * 0.25, top, 3, brick); G.plain.box(cx - 0.48, cz - 0.38, cx + 0.48, cz + 0.38, top, top + 0.1, 3, PLASTER);
      for (const s2 of [-0.18, 0.18]) G.props.extrude(circlePoly(cx + s2, cz, 0.1, 8), top + 0.1, top + 0.42, 2, 2, new THREE.Color(0.62, 0.36, 0.26), 0, true);
    }
  }

  hedgeRow(ctx, lot, f) {
    const e = f.dir[0] < 0 ? lot.x0 + 0.9 : f.dir[0] > 0 ? lot.x1 - 0.9 : f.dir[1] < 0 ? lot.z0 + 0.9 : lot.z1 - 0.9;
    const [a0, a1] = f.dir[0] !== 0 ? [lot.z0 + 1, lot.z1 - 1] : [lot.x0 + 1, lot.x1 - 1], mid = (a0 + a1) / 2;
    for (const [p0, p1] of [[a0, mid - 3.2], [mid + 3.2, a1]]) if (p1 - p0 > 1) {          // (a gap in the middle for the path to the front door)
      const hd = f.dir[0] !== 0 ? [e, (p0 + p1) / 2, 1.0, p1 - p0] : [(p0 + p1) / 2, e, p1 - p0, 1.0];
      ctx.L.hedges.push(hd);
      addCollider({ type: 'box', x0: hd[0] - hd[2] / 2, x1: hd[0] + hd[2] / 2, z0: hd[1] - hd[3] / 2, z1: hd[1] + hd[3] / 2 }, ctx.colliders);
    }
  }

  buildMass(ctx, b, style, h, faces, rnd, opt = {}) {
    const { fac, pal } = this.style[style], gb = ctx.gb[style], G = ctx.gb;
    let c = opt.color || pal[(rnd() * pal.length) | 0]; const uOff = Math.floor(rnd() * 4) / 4;
    // (a tower's colour nudged a little, by where it stands: the facade shader takes its glass tint and its kind of wall from it, so no two neighbours match)
    if (!opt.color && (style === 'glass' || style === 'modern')) { const hv = hash3(Math.round(b.x0), Math.round(b.z0), 211); c = c.clone().offsetHSL(0, 0, (hv - 0.5) * 0.05); }
    const w = b.x1 - b.x0, d = b.z1 - b.z0, cx = (b.x0 + b.x1) / 2, cz = (b.z0 + b.z1) / 2;
    const tower = style === 'glass' || style === 'modern';
    const r = rnd();
    let poly = rectPoly(b), kind = 'rect';
    if (opt.rect) kind = 'rect';
    else if (tower && h > 50 && Math.min(w, d) > 24 && r < 0.3) { kind = 'round'; poly = circlePoly(cx, cz, Math.min(w, d) / 2 - 0.5, 28); }
    else if (tower && r < 0.62) { kind = 'chamfer'; poly = chamferRect(b, 2.5 + rnd() * 3); }
    else if (tower && Math.min(w, d) > 20 && r < 0.8) { kind = 'rounded'; poly = roundedRect(b.x0, b.z0, b.x1, b.z1, 4 + rnd() * 3, 4); }
    const rc = new THREE.Color(0.55 + rnd() * 0.15, 0.53 + rnd() * 0.12, 0.52 + rnd() * 0.1);
    const trim = new THREE.Color(0.93, 0.92, 0.9).multiplyScalar(0.9 + rnd() * 0.1);
    const plan0 = !tower || h < 56 ? [[1, 1]] : rnd() < 0.5 ? [[0.62, 1], [0.38, 0.78]] : [[0.5, 1], [0.3, 0.82], [0.2, 0.62]];
    // A helipad on the roof (roofs.js): about a third of the towers of 45 m and up that are wide enough, not round, and not a place you walk into. Such a tower
    // rises straight to a flat roof (no setbacks, no crown: the random numbers are drawn as before all the same, so the city round it comes out the same).
    const pad = tower && !opt.rect && !ctx.use && kind !== 'round' && h >= 45 && Math.min(w, d) >= 26 && hash3(Math.round(b.x0), Math.round(b.z0), 97) < 0.34;
    const plan = pad ? [[1, 1]] : plan0;
    let y = CURB, topP = poly;
    plan.forEach(([frac, sc], t) => {
      const last = t === plan.length - 1;
      const th = last ? Math.max(3.5, CURB + h - y) : snap(h * frac);
      const P = t === 0 ? poly : scalePoly(poly, sc);
      gb.extrude(P, y, y + th, fac.w, fac.h, c, uOff + t * 0.25, true, style === 'shop');
      // A tall tower's plant floors: every 30 to 45 m a band of louvres (dark, a little proud of the glass) with a slab edge over it, so a tower
      // reads storey by storey from far off, not as one sheet of glass. Placed by a hash of where the building stands (not the city's random numbers).
      if (tower && th > 34) {
        const hb = hash3(Math.round(b.x0), Math.round(b.z0), 223), gap = 30 + hb * 15, lc = hb < 0.5 ? LOUVRE_DARK : LOUVRE_LIGHT, Po = offsetPoly(P, 0.16), Ps = offsetPoly(P, 0.34);
        for (let yy = y + 18 + hb * 10; yy < y + th - 9; yy += gap) { const yb = CURB + Math.round((yy - CURB) / 3.5) * 3.5; G.props.extrude(Po, yb, yb + 2.4, 4, 4, lc, 0, false); G.roof.extrude(Ps, yb + 2.4, yb + 2.7, 8, 8, trim, 0, false); G.roof.cap(Ps, yb + 2.7, 8, trim); }
      }
      G.roof.cap(P, y + th, 8, rc);
      G.roof.extrude(offsetPoly(P, 0.05), y + th, y + th + 0.75, 8, 8, trim, 0, false);
      y += th; topP = P;
    });
    const top = y;
    if (tower) G.props.extrude(offsetPoly(poly, 0.25), CURB, CURB + 1.2, 4, 4, STONE, 0, false);       // stone plinth
    else G.roof.extrude(offsetPoly(poly, 0.4), top - 0.5, top + 0.05, 4, 4, trim, 0, false);           // cornice
    if ((style === 'apt' || style === 'brick') && kind === 'rect') {
      // A ground floor that is not just another storey: a base course of stone, a ledge over the ground floor, and a front door on the street.
      const base = (style === 'brick' ? new THREE.Color(0.5, 0.47, 0.44) : new THREE.Color(0.66, 0.62, 0.56)).multiplyScalar(0.85 + hash3(Math.round(b.x0), Math.round(b.z0), 71) * 0.2);     // (a hash, not rnd(): the city's random numbers must come out in the same order as before)
      G.roof.extrude(offsetPoly(poly, 0.07), CURB, CURB + 0.7, 2, 2, base, 0, false);
      if (h > 7) G.roof.extrude(offsetPoly(poly, 0.1), CURB + 3.38, CURB + 3.6, 8, 8, trim, 0, false);
      if (faces.length) this.entrance(ctx, b, faces[0], trim, base);
    }
    if (tower && !ctx.use && !opt.rect && (kind === 'rect' || kind === 'chamfer')) for (const f of faces.slice(0, 2)) this.streetFront(ctx, b, f, kind === 'chamfer' ? 6.5 : 2.5);          // (shops along the street at its foot)
    if (tower && h > 105 && rnd() < 0.55) {
      const tc = clamp(h * 0.08, 6, 14), small = scalePoly(topP, 0.55);                                   // tapered crown and mast
      if (!pad) G.roof.loft(topP, top, small, top + tc, 8, METAL); if (!pad) G.roof.cap(small, top + tc, 8, METAL);
      const [mx, mz] = [cx, cz], mh = 12 + rnd() * 10; if (!pad) G.roof.box(mx - 0.2, mz - 0.2, mx + 0.2, mz + 0.2, top + tc, top + tc + mh, 4, METAL);
    } else {
      for (let k = 0; k < 1 + rnd() * 2; k++) {
        const ax = b.x0 + 2 + rnd() * Math.max(1, w - 6), az = b.z0 + 2 + rnd() * Math.max(1, d - 6);
        if (kind === 'round' && Math.hypot(ax - cx, az - cz) > Math.min(w, d) / 2 - 3) continue;
        const bw = 1.6 + rnd() * 1.5, bd = 1.2 + rnd(), bh = 1.1 + rnd(), fan = rnd() < 0.7;
        if (pad) continue;                                                                                    // (the roof is kept clear for the helicopter)
        G.props.box(ax, az, ax + bw, az + bd, top, top + bh, 4, new THREE.Color(0.62, 0.62, 0.6));
        if (fan) G.props.cap(circlePoly(ax + 0.8, az + 0.6, 0.38, 10), top + 1.12, 3, new THREE.Color(0.2, 0.2, 0.22));                // (the fan of an air-conditioning unit)
      }
      // A water tank on legs and a television aerial on the roof of the ordinary buildings: the things you see from above.
      if (!tower && style !== 'civic' && h > 9 && w > 9 && d > 9 && kind !== 'round') {          // (not on the bank: it was built as a tower before, and drew no numbers here)
        if (rnd() < 0.5) {
          const tx = b.x0 + w * (0.25 + rnd() * 0.5), tz = b.z0 + d * (0.25 + rnd() * 0.5), tr = 1.2 + rnd() * 0.5, th = 2.0 + rnd() * 0.8, tc = new THREE.Color(0.55, 0.47, 0.4), lg = tr * 0.68;
          for (const [lx, lz] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) G.props.box(tx + lx * lg - 0.07, tz + lz * lg - 0.07, tx + lx * lg + 0.07, tz + lz * lg + 0.07, top, top + 1.4, 3, METAL);
          G.props.extrude(circlePoly(tx, tz, tr, 12), top + 1.4, top + 1.4 + th, 4, 4, tc, 0, true); G.props.cap(circlePoly(tx, tz, tr, 12), top + 1.4 + th, 4, tc);
          G.props.loft(circlePoly(tx, tz, tr * 1.05, 12), top + 1.4 + th, circlePoly(tx, tz, 0.1, 12), top + 1.4 + th + 0.9, 4, new THREE.Color(0.34, 0.32, 0.31));
        }
        if (rnd() < 0.6) {
          const ax = b.x0 + 1.5 + rnd() * (w - 3), az = b.z0 + 1.5 + rnd() * (d - 3), hgt = 3 + rnd() * 2.5;
          G.props.box(ax - 0.03, az - 0.03, ax + 0.03, az + 0.03, top, top + hgt, 3, METAL);
          for (const [y, wd] of [[0.55, 0.8], [0.35, 0.65], [0.15, 0.5]]) G.props.box(ax - wd / 2, az - 0.015, ax + wd / 2, az + 0.015, top + hgt - y * 2, top + hgt - y * 2 + 0.03, 3, METAL);
        }
      }
    }
    if (ctx.old && kind === 'rect' && h < 30 && style !== 'shop') {                                 // a hip roof of tiles over the flat one
      const e = 0.6, wx = w + 2 * e, wz = d + 2 * e, rise = Math.min(4.2, Math.min(wx, wz) * 0.3), tile = TILES[(rnd() * TILES.length) | 0];
      this.pitchedRoof(ctx, b.x0, b.z0, b.x1, b.z1, top + 0.05, { e, rise: Math.min(5.5, Math.min(wx, wz) * 0.36) || rise, col: tile, base: CURB });
    }
    const bld = { use: opt.use || ctx.use || style, venue: !!(opt.use || ctx.use), h: top - CURB, base: ctx.hilly ? ctx.base : (ctx.baseY || 0) };          // (base: how far the building is lifted on hilly ground, so its roof is at CURB + h + base)                                   // (what the building is, for walking into it: main.js buildingNear)
    if (kind === 'round') addCollider({ type: 'circ', x: cx, z: cz, r: Math.min(w, d) / 2, bld }, ctx.colliders);
    else addCollider({ type: 'box', x0: b.x0, z0: b.z0, x1: b.x1, z1: b.z1, bld }, ctx.colliders);
    if (pad) this.rooftop(ctx, b, top, faces);
    if ((style === 'apt' || style === 'brick' || style === 'modern') && (kind === 'rect' || kind === 'chamfer') && h >= 10 && h < 70) this.balconies(ctx, b, h, faces, kind === 'chamfer' ? 5.5 : 1.5, rnd);
    if (style === 'shop' && faces.length) {
      // (one business, one name: the second face has the first's sign; and the building knows it, for what is inside: venues.js insideKindFor)
      let cell = null; for (const f of faces.slice(0, 2)) { this.shopSign(ctx, b, f, h, rnd, cell); if (cell == null) cell = ctx.lastSign; }
      bld.sign = cell;
      if (hash3(Math.round(b.x0), Math.round(b.z0), 63) < 0.4) this.terrace(ctx, b, faces[0], rnd);
      if (isBlvd(faces[0].line) && rnd() < 0.3) this.poleSign(ctx, b, faces[0], rnd);
    }
    if (!tower && faces.length && ctx.L.bills.length < 2 && rnd() < 0.05) ctx.L.bills.push({ x: cx, z: cz, y: top + 2 + ctx.base, yaw: Math.atan2(faces[0].dir[0], faces[0].dir[1]) });
  }

  // The roof of a tower with a helipad (roofs.js): the pad (concrete, a yellow ring and an H) in the middle, a lift room in one corner with its door
  // towards the pad, and a steel ladder with a safety cage up the outside of the wall from the pavement to over the parapet. No random numbers.
  rooftop(ctx, b, top, faces) {
    const G = ctx.gb, cx = (b.x0 + b.x1) / 2, cz = (b.z0 + b.z1) / 2, w = b.x1 - b.x0, d = b.z1 - b.z0, y = top + 0.03, lift = ctx.hilly ? ctx.base : (ctx.baseY || 0);
    // (the paint is drawn with the building's own pieces, not the road markings': those follow the ground under them, and on a hill that is below the roof)
    const yellow = new THREE.Color(0.95, 0.76, 0.12), conc = new THREE.Color(0.58, 0.58, 0.56), white = new THREE.Color(0.92, 0.92, 0.9);
    // The lift room, in the corner away from the street, so the pad is shifted the other way to clear it.
    const f = faces[0] || { dir: [0, -1] }, sx = f.dir[0] !== 0 ? -f.dir[0] : 1, sz = f.dir[1] !== 0 ? -f.dir[1] : 1;
    const hx = sx > 0 ? b.x1 - 5 : b.x0 + 5, hz = sz > 0 ? b.z1 - 5 : b.z0 + 5;
    const hut = { x0: hx - 1.7, x1: hx + 1.7, z0: hz - 1.7, z1: hz + 1.7 };
    G.props.box(hut.x0, hut.z0, hut.x1, hut.z1, top, top + 3.0, 4, new THREE.Color(0.7, 0.7, 0.68)); G.props.box(hut.x0 - 0.1, hut.z0 - 0.1, hut.x1 + 0.1, hut.z1 + 0.1, top + 3.0, top + 3.2, 4, new THREE.Color(0.4, 0.4, 0.42));
    const dz = -sz, door = { x: hx, z: hz + dz * 2.5 };                                                     // (the door is in the side towards the middle of the roof)
    G.props.box(hx - 0.55, dz > 0 ? hut.z1 : hut.z0 - 0.04, hx + 0.55, dz > 0 ? hut.z1 + 0.04 : hut.z0, top, top + 2.2, 3, new THREE.Color(0.25, 0.27, 0.3));
    G.props.box(hx - 0.25, Math.min(dz > 0 ? hut.z1 : hut.z0, (dz > 0 ? hut.z1 : hut.z0) + dz * 0.05), hx + 0.25, Math.max(dz > 0 ? hut.z1 : hut.z0, (dz > 0 ? hut.z1 : hut.z0) + dz * 0.05), top + 2.35, top + 2.5, 3, new THREE.Color(0.3, 1.0, 0.5));
    const px = cx - sx * 2.0, pz = cz - sz * 2.0, R = Math.min(8.5, Math.min(w, d) / 2 - 3);
    G.roof.flat(px - R - 1, pz - R - 1, px + R + 1, pz + R + 1, y, 8, conc);
    for (let k = 0; k < 44; k++) { const a = k / 44 * Math.PI * 2, qx = px + Math.cos(a) * R, qz = pz + Math.sin(a) * R; G.props.flat(qx - 0.4, qz - 0.4, qx + 0.4, qz + 0.4, y + 0.03, 10, yellow); }
    G.props.flat(px - 3.2, pz - 4.2, px - 2.0, pz + 4.2, y + 0.03, 10, white); G.props.flat(px + 2.0, pz - 4.2, px + 3.2, pz + 4.2, y + 0.03, 10, white); G.props.flat(px - 2.0, pz - 0.6, px + 2.0, pz + 0.6, y + 0.03, 10, white);
    // The ladder: on the street face, 8 m in from a corner, standing 0.35 m off the wall; rails, rungs every 0.3 m, hoops of the cage every 1.5 m from 3 m up.
    const fd = faces[0] ? f.dir : [0, -1], along = fd[0] !== 0 ? [0, 1] : [1, 0], lw = fd[0] !== 0 ? d : w, t = lw / 2 - 8;
    const wallX = fd[0] < 0 ? b.x0 : fd[0] > 0 ? b.x1 : cx, wallZ = fd[1] < 0 ? b.z0 : fd[1] > 0 ? b.z1 : cz;
    const lx = (fd[0] !== 0 ? wallX : cx) + along[0] * t + fd[0] * 0.35, lz = (fd[1] !== 0 ? wallZ : cz) + along[1] * t + fd[1] * 0.35, steel = new THREE.Color(0.32, 0.33, 0.35);
    const piece = (u0, u1, o0, o1, y0, y1) => { const ax = lx + along[0] * u0 + fd[0] * o0, az = lz + along[1] * u0 + fd[1] * o0, bx = lx + along[0] * u1 + fd[0] * o1, bz = lz + along[1] * u1 + fd[1] * o1; G.props.box(Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y0, y1, 3, steel); };
    const yTop = top + 1.1;
    for (const u of [-0.26, 0.22]) piece(u, u + 0.04, -0.03, 0.03, CURB, yTop);                             // the rails
    for (let yy = CURB + 0.3; yy < yTop - 0.1; yy += 0.3) piece(-0.24, 0.24, -0.02, 0.02, yy, yy + 0.035);    // rungs
    for (let yy = CURB + 3; yy < top - 0.5; yy += 1.5) { piece(-0.42, -0.38, 0, 0.7, yy, yy + 0.05); piece(0.38, 0.42, 0, 0.7, yy, yy + 0.05); piece(-0.42, 0.42, 0.66, 0.7, yy, yy + 0.05); }
    for (let yy = CURB + 2.6; yy < yTop - 0.2; yy += 8) { piece(-0.24, 0.24, -0.35, -0.02, yy, yy + 0.05); }   // stand-offs to the wall
    const ladder = { x: lx + fd[0] * 0.75, z: lz + fd[1] * 0.75, tx: lx - fd[0] * 1.6, tz: lz - fd[1] * 1.6, h: Math.atan2(-fd[0], -fd[1]), lx, lz };
    addRoof({ bx0: b.x0, bx1: b.x1, bz0: b.z0, bz1: b.z1, x0: b.x0 + 1.1, x1: b.x1 - 1.1, z0: b.z0 + 1.1, z1: b.z1 - 1.1, y: top + lift, pad: { x: px, z: pz, r: R, h: Math.atan2(sx, sz) }, hut: { ...hut, door }, ladder });
  }
  // The foot of a tower on a street: not a bare wall but a row of shops: stone piers, lit display windows (the inside of a shop behind each, see shopGlass),
  // a fascia with the shop's name over each, a door in some, and a coloured canvas awning over every other one. Worked out from where the building
  // stands (hash3), not the city's random numbers, so everything else in the city comes out as it was.
  streetFront(ctx, b0, f, margin) {
    const b = { ...b0 }; if (f.dir[0] < 0) b.x0 -= 0.27; else if (f.dir[0] > 0) b.x1 += 0.27; else if (f.dir[1] < 0) b.z0 -= 0.27; else b.z1 += 0.27;          // (in front of the tower's stone plinth)
    const G = ctx.gb, along = f.dir[0] !== 0 ? b.z1 - b.z0 : b.x1 - b.x0, use = along - 2 * margin; if (use < 8) return;
    const n = Math.max(1, Math.floor(use / 5.6)), bw = use / n, Y = CURB, hx = Math.round(b.x0), hz = Math.round(b.z0);
    const pier = new THREE.Color(0.42, 0.41, 0.4).multiplyScalar(0.85 + hash3(hx, hz, 301) * 0.3), fasciaC = [new THREE.Color(0.08, 0.08, 0.09), new THREE.Color(0.85, 0.83, 0.78), new THREE.Color(0.16, 0.22, 0.2)];
    const AWN = [new THREE.Color(0.55, 0.08, 0.07), new THREE.Color(0.1, 0.3, 0.18), new THREE.Color(0.1, 0.16, 0.34), new THREE.Color(0.82, 0.76, 0.62), new THREE.Color(0.2, 0.2, 0.22)];
    const ROOM = [[0.92, 0.88, 0.8, 0], [0.86, 0.86, 0.84, 3], [0.95, 0.9, 0.78, 1], [0.9, 0.86, 0.82, 0]];
    const fb = (gb, t0, t1, o0, o1, y0, y1, c) => this.faceBox(gb, b, f, t0, t1, o0, o1, y0, y1, c);
    const tL = -along / 2 + margin;
    fb(G.props, tL - 0.4, tL, 0, 0.32, Y, Y + 4.0, pier);
    for (let k = 0; k < n; k++) {
      const h = hash3(hx + k * 7, hz, 311), t0 = tL + k * bw, t1 = t0 + bw - 0.4, tc = (t0 + t1) / 2, rc = ROOM[(h * ROOM.length) | 0];
      fb(G.props, t1, t1 + 0.4, 0, 0.32, Y, Y + 4.0, pier);                                                             // a pier between the shops
      glazing(this, ctx, b, f, t0 + 0.12, t1 - 0.12, 0.45, 3.0, { room: roomCol(rc[0], rc[1], rc[2], rc[3]), riser: new THREE.Color(0.2, 0.2, 0.21), bay: 1.7 });
      if (h < 0.55) { fb(G.props, tc - 0.55, tc + 0.55, 0.04, 0.1, Y, Y + 2.5, new THREE.Color(0.1, 0.1, 0.11)); fb(G.vmetal, tc - 0.03, tc + 0.03, 0.1, 0.16, Y + 0.95, Y + 1.25, new THREE.Color(0.7, 0.72, 0.75)); }   // a door
      fb(G.props, t0, t1, 0, 0.34, Y + 3.15, Y + 3.95, fasciaC[((h * 17) | 0) % fasciaC.length]);                     // the fascia
      this.faceSign(ctx, b, f, -1, tc, 0.36, Y + 3.25, Math.min(3.6, (t1 - t0) * 0.7), 0.6);
      if ((k + ((hash3(hx, hz, 313) * 2) | 0)) % 2 === 0) {                                                             // an awning: the canvas and its hanging edge
        const ac = AWN[((h * 31) | 0) % AWN.length];
        fb(G.props, t0 + 0.1, t1 - 0.1, 0.34, 1.6, Y + 3.02, Y + 3.1, ac); fb(G.props, t0 + 0.1, t1 - 0.1, 1.55, 1.62, Y + 2.72, Y + 3.1, ac);
        fb(G.props, t0 + 0.1, t0 + 0.16, 0.34, 1.6, Y + 2.85, Y + 3.1, ac); fb(G.props, t1 - 0.16, t1 - 0.1, 0.34, 1.6, Y + 2.85, Y + 3.1, ac);
      }
    }
  }
  // A front door in the middle bay of a street face (the bays are 4 m wide from the corners): a door of two dark leaves set back in a stone surround,
  // a step, and a flat canopy over it.
  entrance(ctx, b, f, trim, stone) {
    const G = ctx.gb, alongX = f.dir[0] === 0, a0 = alongX ? b.x0 : b.z0, a1 = alongX ? b.x1 : b.z1, len = a1 - a0, nb = Math.round(len / 4);
    if (len < 8 || Math.abs(nb * 4 - len) > 0.05) return;
    const c = a0 + 4 * Math.floor(nb / 2) + 2, W = 1.8, H = 2.8, J = 0.24, s = alongX ? f.dir[1] : f.dir[0], wall = alongX ? (s < 0 ? b.z0 : b.z1) : (s < 0 ? b.x0 : b.x1);
    const door = new THREE.Color(0.09, 0.085, 0.08), canopy = new THREE.Color(0.18, 0.18, 0.19);
    // A box from `o0` to `o1` metres out from the wall, from `p0` to `p1` along it, between heights y0 and y1.
    const bx = (gb, p0, p1, o0, o1, y0, y1, col) => {
      const w0 = wall + s * o0, w1 = wall + s * o1;
      if (alongX) gb.box(p0, Math.min(w0, w1), p1, Math.max(w0, w1), y0, y1, 4, col); else gb.box(Math.min(w0, w1), p0, Math.max(w0, w1), p1, y0, y1, 4, col);
    };
    bx(G.props, c - W / 2, c - 0.015, 0, 0.04, CURB, CURB + H, door); bx(G.props, c + 0.015, c + W / 2, 0, 0.04, CURB, CURB + H, door);
    bx(G.roof, c - W / 2 - J, c - W / 2, 0, 0.16, CURB, CURB + H + J, trim); bx(G.roof, c + W / 2, c + W / 2 + J, 0, 0.16, CURB, CURB + H + J, trim);
    bx(G.roof, c - W / 2 - J, c + W / 2 + J, 0, 0.16, CURB + H, CURB + H + J, trim);
    bx(G.roof, c - W / 2 - 0.3, c + W / 2 + 0.3, 0, 0.55, CURB - 0.02, CURB + 0.16, stone);
    bx(G.props, c - W / 2 - 0.6, c + W / 2 + 0.6, 0, 1.15, CURB + H + J + 0.08, CURB + H + J + 0.2, canopy);
  }

  // Thin slab balconies with railings cut from a bar texture (no solid boxes).
  balconies(ctx, b, h, faces, margin, rnd) {
    const slab = new THREE.Color(0.93, 0.92, 0.9), D = 1.3, RH = 1.05, G = ctx.gb;
    const rail = (x0, z0, x1, z1, y) => G.rail.quad([x0, y, z0], [x1 - x0, 0, z1 - z0], [0, RH, 0], 0, 0, Math.hypot(x1 - x0, z1 - z0), 1);
    for (const f of faces) {
      const along = f.dir[0] !== 0 ? [b.z0, b.z1] : [b.x0, b.x1], len = along[1] - along[0] - margin * 2;
      if (len < 6) continue;
      const nb = Math.max(1, Math.floor(len / 9)), bw = Math.min(6, len / nb - 2);
      for (let fl = 1; fl * 3.5 < h - 2; fl++) {
        const y = CURB + fl * 3.5 - 0.15;
        for (let k = 0; k < nb; k++) {
          const c = along[0] + margin + (k + 0.5) * len / nb, a0 = c - bw / 2, a1 = c + bw / 2;
          if (f.dir[0] !== 0) {
            const x = f.dir[0] < 0 ? b.x0 : b.x1, xo = x + f.dir[0] * D;
            G.props.box(Math.min(x, xo), a0, Math.max(x, xo), a1, y, y + 0.14, 4, slab);
            rail(xo, a0, xo, a1, y + 0.14); rail(x, a0, xo, a0, y + 0.14); rail(x, a1, xo, a1, y + 0.14);
          } else {
            const z = f.dir[1] < 0 ? b.z0 : b.z1, zo = z + f.dir[1] * D;
            G.props.box(a0, Math.min(z, zo), a1, Math.max(z, zo), y, y + 0.14, 4, slab);
            rail(a0, zo, a1, zo, y + 0.14); rail(a0, z, a0, zo, y + 0.14); rail(a1, z, a1, zo, y + 0.14);
          }
        }
      }
    }
  }

  signUV(ctx, special = -1) {
    const n = special <= -10 ? -special - 10 : special >= 4 ? 20 + special : special >= 0 ? 28 + special : SIGN_POOL[ctx.signN++ % SIGN_POOL.length], cc = n % 4, rr = (n / 4) | 0; ctx.lastSign = n;     // (-10 - n: cell n itself; the shops' signs are cells 0 to 21, 22 is the car dealership's and 23 a police station's)     // (cells 24 to 27: petrol, shop, jeweller, museum; 28 to 31: the bank, hotel, cinema and cash-machine signs)
    return [cc / 4 + 0.004, 1 - (rr + 1) / 8 + 0.004, (cc + 1) / 4 - 0.004, 1 - rr / 8 - 0.004];
  }
  shopSign(ctx, b, f, h, rnd, cell = null) {
    const gb = ctx.gb.sign, along = f.dir[0] !== 0 ? b.z1 - b.z0 : b.x1 - b.x0;
    const w = Math.min(along * 0.55, 10), sh = Math.min(1.5, w / 2.2), y0 = CURB + h * 0.74;
    const [u0, v0, u1, v1] = this.signUV(ctx, cell == null ? -1 : -10 - cell), t = 0.35;
    if (f.dir[0] !== 0) {
      const x = f.dir[0] < 0 ? b.x0 : b.x1, zc = (b.z0 + b.z1) / 2 + (rnd() - 0.5) * (along - w) * 0.6, s = f.dir[0], xo = x + s * t;
      if (s > 0) gb.quad([xo, y0, zc + w / 2], [0, 0, -w], [0, sh, 0], u0, v0, u1, v1); else gb.quad([xo, y0, zc - w / 2], [0, 0, w], [0, sh, 0], u0, v0, u1, v1);
    } else {
      const z = f.dir[1] < 0 ? b.z0 : b.z1, xc = (b.x0 + b.x1) / 2 + (rnd() - 0.5) * (along - w) * 0.6, s = f.dir[1], zo = z + s * t;
      if (s > 0) gb.quad([xc - w / 2, y0, zo], [w, 0, 0], [0, sh, 0], u0, v0, u1, v1); else gb.quad([xc + w / 2, y0, zo], [-w, 0, 0], [0, sh, 0], u0, v0, u1, v1);
    }
  }
  poleSign(ctx, b, f, rnd) {
    ctx.setPoint((b.x0 + b.x1) / 2, (b.z0 + b.z1) / 2);
    const s = f.dir[0] !== 0 ? f.dir[0] : f.dir[1], G = ctx.gb;
    let x, z;
    if (f.dir[0] !== 0) { x = (f.dir[0] < 0 ? b.x0 : b.x1) + s * (SIDEWALK - 1.2); z = b.z0 + 2; }
    else { z = (f.dir[1] < 0 ? b.z0 : b.z1) + s * (SIDEWALK - 1.2); x = b.x0 + 2; }
    const ph = 8 + rnd() * 3, dark = new THREE.Color(0.18, 0.18, 0.2);
    G.props.box(x - 0.18, z - 0.18, x + 0.18, z + 0.18, CURB, CURB + ph, 2, dark);
    addCollider({ type: 'circ', x, z, r: 0.3 }, ctx.colliders);
    const [u0, v0, u1, v1] = this.signUV(ctx), w = 4.2, sh = 2.1, y0 = CURB + ph;
    if (f.dir[0] !== 0) {
      G.sign.quad([x - w / 2, y0, z + 0.25], [w, 0, 0], [0, sh, 0], u0, v0, u1, v1); G.sign.quad([x + w / 2, y0, z - 0.25], [-w, 0, 0], [0, sh, 0], u0, v0, u1, v1);
      G.props.walls(x - w / 2, z - 0.25, x + w / 2, z + 0.25, y0, y0 + sh, 4, 4, dark);
    } else {
      G.sign.quad([x + 0.25, y0, z + w / 2], [0, 0, -w], [0, sh, 0], u0, v0, u1, v1); G.sign.quad([x - 0.25, y0, z - w / 2], [0, 0, w], [0, sh, 0], u0, v0, u1, v1);
      G.props.walls(x - 0.25, z - w / 2, x + 0.25, z + w / 2, y0, y0 + sh, 4, 4, dark);
    }
  }

  // A detached house: plaster walls, a hip roof of tiles, a lawn, a driveway,
  // a hedge along the front and a few trees.
  addHouse(ctx, lot, faces, rnd) {
    const G = ctx.gb, f = faces.length ? faces[0].dir : [0, 1], fac = this.style.house.fac;
    const lw = lot.x1 - lot.x0, ld = lot.z1 - lot.z0;
    G.park.cap(rectPoly({ x0: lot.x0 + 0.6, z0: lot.z0 + 0.6, x1: lot.x1 - 0.6, z1: lot.z1 - 0.6 }), CURB + 0.03, 18, GRASS_TINT);
    const alongX = f[0] === 0;                                                    // the street runs along x
    const W = 11 + Math.floor(rnd() * 4), D = 9 + Math.floor(rnd() * 3), sb = 7 + rnd() * 3;
    const span = alongX ? lw : ld, depth = alongX ? ld : lw;
    if (span < W + 4 || depth < D + sb + 3) { this.tree(ctx, (lot.x0 + lot.x1) / 2, (lot.z0 + lot.z1) / 2, 1 + rnd() * 0.6, CURB + 0.03, false); return; }
    const hb = { x0: 0, x1: 0, z0: 0, z1: 0 };
    const cx = (lot.x0 + lot.x1) / 2, cz = (lot.z0 + lot.z1) / 2;
    if (alongX) { hb.x0 = cx - W / 2; hb.x1 = cx + W / 2; if (f[1] < 0) { hb.z0 = lot.z0 + sb; hb.z1 = hb.z0 + D; } else { hb.z1 = lot.z1 - sb; hb.z0 = hb.z1 - D; } }
    else { hb.z0 = cz - W / 2; hb.z1 = cz + W / 2; if (f[0] < 0) { hb.x0 = lot.x0 + sb; hb.x1 = hb.x0 + D; } else { hb.x1 = lot.x1 - sb; hb.x0 = hb.x1 - D; } }
    const floors = rnd() < 0.55 ? 2 : 1, hf = floors === 2 ? 6.2 : 3.3, wall = HOUSE[(rnd() * HOUSE.length) | 0];
    G.house.extrude(rectPoly(hb), CURB, CURB + hf, fac.w, fac.h, wall, Math.floor(rnd() * 8) / 8, false);
    // The roof: hipped or gabled (from where the house is, not from rnd: the city's random numbers must come out as before), a real pitch.
    const e = 0.55, ey = CURB + hf, rise = 2.4 + rnd() * 0.9, tile = TILES[(rnd() * TILES.length) | 0];
    const hx = (hb.x0 + hb.x1) / 2, hz = (hb.z0 + hb.z1) / 2, hh = hash3(Math.round(hx), Math.round(hz), 81), span2 = Math.min(hb.x1 - hb.x0, hb.z1 - hb.z0) + 2 * e;
    const chim = rnd() < 0.6;
    this.pitchedRoof(ctx, hb.x0, hb.z0, hb.x1, hb.z1, ey, { e, rise: Math.max(rise, span2 * (0.34 + hh * 0.12)), col: TILES[Math.floor(hh * 97) % TILES.length] || tile, gable: hh < 0.4, wall, chimney: chim ? [hx + 1.5 * (hh < 0.7 ? 1 : -1), hz] : null });
    addCollider({ type: 'box', x0: hb.x0, z0: hb.z0, x1: hb.x1, z1: hb.z1, bld: { use: 'home', h: hf } }, ctx.colliders);
    // Driveway and front hedge.
    const dw = 3.2;
    if (alongX) { const zf = f[1] < 0 ? lot.z0 : hb.z1, zt = f[1] < 0 ? hb.z0 : lot.z1; G.walk.flat(cx + W / 2 - dw - 1, Math.min(zf, zt), cx + W / 2 - 1, Math.max(zf, zt), CURB + 0.05, 6, WHITE); }
    else { const xf = f[0] < 0 ? lot.x0 : hb.x1, xt = f[0] < 0 ? hb.x0 : lot.x1; G.walk.flat(Math.min(xf, xt), cz + W / 2 - dw - 1, Math.max(xf, xt), cz + W / 2 - 1, CURB + 0.05, 6, WHITE); }
    if (faces.length) this.hedgeRow(ctx, lot, faces[0]);
    // A swimming pool in the back garden (a little under half of the houses have room for one).
    let pool = null;
    if (rnd() < 0.5) {
      const pw = 3.6 + rnd() * 1.2, pl = 7 + rnd() * 2.5, lx = alongX ? pl : pw, lz = alongX ? pw : pl, m = 1.9;
      let bx0, bx1, bz0, bz1;
      if (alongX) { bx0 = lot.x0 + 1; bx1 = lot.x1 - 1; if (f[1] < 0) { bz0 = hb.z1 + 1.2; bz1 = lot.z1 - 1; } else { bz1 = hb.z0 - 1.2; bz0 = lot.z0 + 1; } }
      else { bz0 = lot.z0 + 1; bz1 = lot.z1 - 1; if (f[0] < 0) { bx0 = hb.x1 + 1.2; bx1 = lot.x1 - 1; } else { bx1 = hb.x0 - 1.2; bx0 = lot.x0 + 1; } }
      if (bx1 - bx0 >= lx + 2 * m && bz1 - bz0 >= lz + 2 * m) {
        const px = (bx0 + bx1) / 2 + (rnd() - 0.5) * Math.max(0, bx1 - bx0 - lx - 2 * m), pz = (bz0 + bz1) / 2 + (rnd() - 0.5) * Math.max(0, bz1 - bz0 - lz - 2 * m);
        pool = { x0: px - lx / 2, z0: pz - lz / 2, x1: px + lx / 2, z1: pz + lz / 2 };
        addPool(ctx, CURB, (a, b, c, d) => addCollider({ type: 'box', x0: a, z0: b, x1: c, z1: d }, ctx.colliders), pool.x0, pool.z0, pool.x1, pool.z1, rnd);
      }
    }
    for (let k = 0; k < 1 + Math.floor(rnd() * 3); k++) {
      const tx = lot.x0 + 3 + rnd() * (lw - 6), tz = lot.z0 + 3 + rnd() * (ld - 6);
      if (tx > hb.x0 - 2.5 && tx < hb.x1 + 2.5 && tz > hb.z0 - 2.5 && tz < hb.z1 + 2.5) continue;
      if (pool && tx > pool.x0 - 3.5 && tx < pool.x1 + 3.5 && tz > pool.z0 - 3.5 && tz < pool.z1 + 3.5) continue;
      this.tree(ctx, tx, tz, 0.8 + rnd() * 0.7, CURB + 0.03, rnd() < 0.3);
    }
  }

  // A parked car, with the colliders that keep you out of it; one that has been driven away (takeParked) stays gone when its region comes back.
  parkCar(ctx, p, cols) {
    if (TAKEN.has(brkKey(p.x, p.z))) return;
    p.cols = cols; p.colList = ctx.colliders; for (const c of cols) addCollider(c, ctx.colliders); ctx.L.parked.push(p);
  }
  takeParked(p) {
    TAKEN.add(brkKey(p.x, p.z)); if (p.cols) { removeColliders(p.cols); for (const c of p.cols) { const k = p.colList.indexOf(c); if (k >= 0) p.colList.splice(k, 1); } p.cols = null; }
    for (const r of this.regions.values()) { const k = r.parked.indexOf(p); if (k >= 0) r.parked.splice(k, 1); }
    for (const st of this.sites) { const k = st.parked.indexOf(p); if (k >= 0) st.parked.splice(k, 1); }
    this.parkVersion = -1;
  }

  parkingLot(ctx, lot, rnd) {
    ctx.gb.lot.flat(lot.x0 + 0.5, lot.z0 + 0.5, lot.x1 - 0.5, lot.z1 - 0.5, CURB + 0.01, 10);
    const alongX = lot.x1 - lot.x0 > lot.z1 - lot.z0, white = new THREE.Color(0.85, 0.85, 0.8);
    const n = Math.floor(((alongX ? lot.x1 - lot.x0 : lot.z1 - lot.z0) - 4) / 3);
    for (let k = 0; k <= n; k++) {
      const t = (alongX ? lot.x0 : lot.z0) + 2 + k * 3;
      for (const side of [0, 1]) {
        const a = side ? (alongX ? lot.z1 - 6 : lot.x1 - 6) : (alongX ? lot.z0 + 1 : lot.x0 + 1);
        if (alongX) ctx.gb.mark.flat(t - 0.06, a, t + 0.06, a + 5, CURB + 0.02, 10, white); else ctx.gb.mark.flat(a, t - 0.06, a + 5, t + 0.06, CURB + 0.02, 10, white);
        if (k < n && rnd() < 0.3) {
          const c = t + 1.5, m = a + 2.5, yaw = alongX ? (side ? Math.PI : 0) : (side ? -Math.PI / 2 : Math.PI / 2);
          const px = alongX ? c : m, pz = alongX ? m : c, type = (rnd() * 3) | 0, ci = (rnd() * 12) | 0;
          this.parkCar(ctx, { x: px, z: pz, h: yaw, y: CURB + ctx.H(px, pz), type, ci }, [{ type: 'circ', x: px, z: pz, r: 1.3 }]);
        }
      }
    }
  }
}
const trimWhite = new THREE.Color(0.95, 0.94, 0.92);

function subdivide(r, max, rnd, out) {
  const w = r.x1 - r.x0, d = r.z1 - r.z0;
  if (w <= max && d <= max) { out.push(r); return; }
  const t = 0.35 + rnd() * 0.3;
  if (w > d) { const x = r.x0 + w * t; subdivide({ ...r, x1: x }, max, rnd, out); subdivide({ ...r, x0: x }, max, rnd, out); }
  else { const z = r.z0 + d * t; subdivide({ ...r, z1: z }, max, rnd, out); subdivide({ ...r, z0: z }, max, rnd, out); }
}

// Road graph for traffic and the minimap: nodes are intersections (i, j).
export function nodePos(i, j) { return [i * SP, j * SP]; }
