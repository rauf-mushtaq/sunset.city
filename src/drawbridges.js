// The drawbridges: two of the new city's bridges open in the middle. Two leaves of LEAF metres turn up about their piers, bells ringing and barriers
// down, wait, and come down again; whoever drives up one of them fast enough flies off the end and lands on the other. They open when you come near.
// This file has the rules (where they are, how they move, the height of the road on them: plain numbers, so the ground, the traffic, the police, the people
// and the tests agree) and the drawing (assets/bridge/drawbridge.glb, made in Blender by tools/blender/drawbridge.py). The other bridges' steel arches are drawn here too (archbridge.py).
import * as THREE from 'three';
import { NET } from './roadnet.js';
import { WATER_Y } from './rivercourse.js';
import { DECKS, LEAF, deckH, pointAt } from './deck.js';
import { clamp } from './util.js';
import { loadNamed } from './scans.js';

export { LEAF };
export const DECK_W = 15.5, OPEN = 23 * Math.PI / 180, GATE = 10;          // (half the deck's width, how far up they go, the barriers' distance from the hinge)
const EASE = 1.4, NEAR = 250, KERB = 0.15;                                             // (the bend at the hinge is eased over this much each side: what a tyre makes of it)
const WARN = 3.2, UP = 6.5, HOLD = 15, DOWN = 7.5, REST = 30;

// ---- Where they are: the bridges that open (deck.js) -----------------------------------------------------------------------------------------------------------
export const DRAWS = DECKS.filter(q => q.draw).map((D, i) => {
  const s = (D.h0 + D.h1) / 2, [x, z] = pointAt(D.e, s), a = pointAt(D.e, D.h0), c = pointAt(D.e, D.h1), l = Math.hypot(c[0] - a[0], c[1] - a[1]);
  return { i, e: D.e, name: D.e.name, H: D.H, s, s0: D.h0, s1: D.h1, x: (a[0] + c[0] + x * 2) / 4, z: (a[1] + c[1] + z * 2) / 4, tx: (c[0] - a[0]) / l, tz: (c[1] - a[1]) / l, hw: D.e.hw, state: 'closed', a: 0, k: 0, t: 0, rest: 0, gate: 0, broke: [null, null] };
});
// The part of an edge that is a drawbridge's leaves ([from, to] along it), or null: newcity.js leaves the deck, its markings and its piers out there.
export const leafSpan = e => { const d = DRAWS.find(q => q.e === e); return d ? [d.s0, d.s1] : null; };
// How many are not lying closed just now (nearly always none: then nobody has to ask any more).
export const DRAW = { n: 0, on: true };

// ---- The road on them ----------------------------------------------------------------------------------------------------------------------------------------
const _w = { d: null, u: 0, v: 0, y: 0, gap: false };
const span = (d, x, z) => { const dx = x - d.x, dz = z - d.z; _w.d = d; _w.u = dx * d.tx + dz * d.tz; _w.v = -dx * d.tz + dz * d.tx; return _w; };
// The leaf at (x, z) of a bridge that is not closed: { d, u (along from the middle), v (across), y (the height of the road there), gap (over the water between the leaves) }, or null.
export function drawAt(x, z) {
  if (!DRAW.n) return null;
  for (const d of DRAWS) {
    if (!d.a || Math.abs(x - d.x) > 34 || Math.abs(z - d.z) > 34) continue;
    span(d, x, z); if (Math.abs(_w.u) > LEAF + EASE || Math.abs(_w.v) > DECK_W + 0.6) continue;
    const from = LEAF - Math.abs(_w.u); _w.gap = from > LEAF * Math.cos(d.a);
    _w.y = _w.gap ? WATER_Y - 1.5 : (from < 0 ? deckH(d.e, d.s + _w.u) : d.H) + Math.tan(d.a) * (from <= -EASE ? 0 : from >= EASE ? from : (from + EASE) ** 2 / (4 * EASE)) + (Math.abs(_w.v) > d.hw ? KERB : 0); return _w;
  }
  return null;
}
// The bridge whose barriers (x, z) is between, open or not, or null.
export function between(x, z, more = 0) { for (const d of DRAWS) { if (Math.abs(x - d.x) > 60 || Math.abs(z - d.z) > 60) continue; span(d, x, z); if (Math.abs(_w.u) < LEAF + GATE + more && Math.abs(_w.v) < DECK_W + 1) return _w; } return null; }
// Driving towards a bridge that is opening: how far to its barrier (Infinity: none in the way).
export function gateAhead(x, z, fx, fz) {
  if (!DRAW.n) return Infinity;
  for (const d of DRAWS) {
    if (d.state === 'closed' || Math.abs(x - d.x) > 110 || Math.abs(z - d.z) > 110) continue;
    span(d, x, z); const dir = fx * d.tx + fz * d.tz > 0 ? 1 : -1, to = -(LEAF + GATE) - _w.u * dir; if (Math.abs(_w.v) > d.hw + 2) continue;
    if (to > -1.5 && to < 80) return Math.max(0, to - 3.5);
    if (d.a > 0 && to <= -1.5 && _w.u * dir < -LEAF) return Math.max(0, -LEAF - 3 - _w.u * dir);          // (inside the barriers when it went up: stop short of the leaf)
  }
  return Infinity;
}

// ---- How they move -------------------------------------------------------------------------------------------------------------------------------------------
const ease = t => t * t * (3 - 2 * t);
// who: { x, z, speed, foot }; may: whether they may open now (not in a race); cars: the traffic; say(kind, d): the sounds and the notices ('bell', 'motor', 'warn', 'shut').
export function stepDraws(dt, who, may, cars, say) {
  DRAW.n = 0; if (!NET.on || !DRAW.on) return;
  for (const d of DRAWS) {
    const far = Math.hypot(who.x - d.x, who.z - d.z), side = Math.sign((who.x - d.x) * d.tx + (who.z - d.z) * d.tz) || 1;
    if (Math.abs((who.x - d.x) * d.tx + (who.z - d.z) * d.tz) > LEAF + 1) d.side = side;          // (the side you were last on the road at)
    d.t += dt; d.rest = Math.max(0, d.rest - dt); const go = s => { d.state = s; d.t = 0; };
    if (d.state === 'closed') {
      const v = d.far === undefined ? 0 : (d.far - far) / Math.max(dt, 1e-3); d.far = far;
      if (may && !d.rest && far > 24 && (far < 70 || (far < NEAR && v > 5))) { d.from = side; d.crossed = false; go('warn'); say('warn', d); }
    } else if (d.state === 'warn') {
      const busy = cars && cars.some(c => c.active && c.mode === 'drive' && Math.abs(c.x - d.x) < 40 && Math.abs(c.z - d.z) < 40 && Math.abs(span(d, c.x, c.z).u) < LEAF + GATE - 1 && Math.abs(_w.v) < d.hw + 1);
      if (d.t > WARN && (!busy || d.t > 11)) { go('up'); say('motor', d); }
    } else if (d.state === 'up') { d.k = Math.min(1, d.t / UP); if (d.k >= 1) go('open'); }
    else if (d.state === 'open') {
      if (side !== d.from && far > LEAF + 8) d.crossed = true;
      // (up long enough; or a little after you have jumped it; but not while you are still on your way to it, or on it)
      if ((d.t > HOLD * 2.6 || far > LEAF + GATE + 4) && ((d.t > HOLD && (far > 130 || d.crossed || d.t > HOLD * 2.6)) || (d.crossed && d.t > 5))) { go('down'); say('motor', d); }
    } else if (d.state === 'down') { d.k = 1 - Math.min(1, d.t / DOWN); if (d.k <= 0) { d.k = 0; go('closed'); d.rest = REST; d.broke = [null, null]; d.far = undefined; say('shut', d); } }
    d.a = OPEN * ease(d.k); if (d.state !== 'closed') DRAW.n++;
    d.gate = clamp(d.gate + (d.state === 'closed' || (d.state === 'warn' && d.t < 1.2) || (d.state === 'down' && d.k < 0.02) ? -dt / 2 : dt / 2.2), 0, 1);
    if (d.state !== 'closed') { const b = Math.floor(d.t / 0.55); if (b !== d.bell && far < 260 && (d.state !== 'open' || d.t < 3)) say('bell', d); d.bell = b; if (d.state === 'up' || d.state === 'down') { const m = Math.floor(d.t / 0.3); if (m !== d.hum && far < 200) say('hum', d); d.hum = m; } }
    for (const b of d.broke) if (b) { b.t += dt; b.vy -= 14 * dt; b.x += b.vx * dt; b.y = Math.max(b.lo + 0.1, b.y + b.vy * dt); b.z += b.vz * dt; if (b.y <= b.lo + 0.1) { b.vx *= Math.exp(-4 * dt); b.vz *= Math.exp(-4 * dt); b.spin *= Math.exp(-5 * dt); b.vy = Math.abs(b.vy) > 2 ? -b.vy * 0.3 : 0; b.tip = 0; } b.yaw += b.spin * dt; b.roll += b.tip * dt; }
  }
}
// Put one straight into a state (for the tests and the pictures).
export function setDraw(d, state, k = state === 'open' ? 1 : 0) { d.state = state; d.t = 0; d.k = k; d.a = OPEN * ease(k); d.gate = state === 'closed' ? 0 : 1; d.rest = state === 'closed' ? 1e6 : 0; d.from = d.side || 1; d.crossed = false; DRAW.n = DRAWS.filter(q => q.state !== 'closed').length; }

// A car driving through a lowered barrier snaps its arm off. Returns the bridge if one broke.
export function breakGate(x0, z0, x1, z1, vx, vz) {
  if (!DRAW.n) return null;
  for (const d of DRAWS) {
    if (d.gate < 0.5 || Math.abs(x1 - d.x) > 60 || Math.abs(z1 - d.z) > 60) continue; const u0 = span(d, x0, z0).u, u1 = span(d, x1, z1).u, v = _w.v;
    for (let k = 0; k < 2; k++) {
      // (leaf 0 is at -u, its right-hand lanes at +v; leaf 1 at +u, its right-hand lanes at -v)
      const sg = k ? 1 : -1, at = sg * (LEAF + GATE); if (d.broke[k] || (u0 - at) * (u1 - at) > 0 || v * -sg < 0.4 || v * -sg > 12) continue;
      const o = -sg * 6, yaw = Math.atan2(d.tx, d.tz); const lo = deckH(d.e, d.s + at); d.broke[k] = { t: 0, lo, x: d.x + d.tx * at - d.tz * o, y: lo + 1.1, z: d.z + d.tz * at + d.tx * o, vx: vx * 0.8, vy: 4.5, vz: vz * 0.8, yaw, roll: 0, spin: (v > 0 ? 1 : -1) * 5, tip: 7 }; return d;
    }
  }
  return null;
}
// The end of a leaf is a wall to a car that is lower than it: { nx, nz (away from it), pen } or null. (x, z): the car's end; y: the height of its underside.
const _e = { nx: 0, nz: 0, pen: 0, d: null, side: 0 };
export function leafEnd(x, z, y) {
  const w = drawAt(x, z); if (!w || w.gap || w.y - y < 0.75) return null; const c = LEAF - LEAF * Math.cos(w.d.a), sg = Math.sign(w.u), pen = Math.abs(w.u) - c; if (pen > 3) return null;
  _e.nx = -w.d.tx * sg; _e.nz = -w.d.tz * sg; _e.pen = pen; _e.d = w.d; _e.side = sg; return _e;
}
// In the water between (or under) the leaves: something at height y there.
export function inTheDrink(x, z, y) { const w = drawAt(x, z); return w && y < WATER_Y + 0.4 && Math.abs(w.u) < LEAF && (w.gap || w.y > y + 1) ? w.d : null; }
// The road in front of a barrier, in the lane towards the bridge: { x, z, h } on side sg (-1: where the edge comes from).
export function beforeGate(d, sg, back = 9) { const u = sg * (LEAF + GATE + back), o = -sg * d.hw * 0.55; return { x: d.x + d.tx * u - d.tz * o, z: d.z + d.tz * u + d.tx * o, h: Math.atan2(-d.tx * sg, -d.tz * sg) }; }

const ARCH = { 'Palmetto Avenue': 'palmetto', 'Basin Bridge Road': 'basin' };
// ---- Drawing them --------------------------------------------------------------------------------------------------------------------------------------------
const _m = new THREE.Matrix4(), _r = new THREE.Matrix4(), _t = new THREE.Matrix4(), _q = new THREE.Quaternion(), _eu = new THREE.Euler(), _p = new THREE.Vector3(), ONE = new THREE.Vector3(1, 1, 1);
export class Drawbridges {
  // Each bridge has its two halves as instances of the same parts, so it costs one draw for each material and part whatever is moving.
  constructor(scene) { this.scene = scene; this.sets = []; this.arches = []; this.mats = new Set(); this.lamps = []; }
  async load(city) {
    if (!NET.on || !DRAWS.length) return; let N; try { N = await loadNamed(new URL('../assets/bridge/drawbridge.glb', import.meta.url).href); } catch (e) { console.warn('the drawbridges did not load', e); }
    // The arches: one model each, standing over its road (its frame: the middle of the bridge at the origin, +z along it).
    await Promise.all(DECKS.filter(d => !d.draw && ARCH[d.e.name]).map(async d => {
      try {
        const A = await loadNamed(new URL('../assets/bridge/' + ARCH[d.e.name] + '.glb', import.meta.url).href), a = pointAt(d.e, d.s0), b = pointAt(d.e, d.s1), g = new THREE.Group(); g.position.set((a[0] + b[0]) / 2, 0, (a[1] + b[1]) / 2); g.rotation.y = Math.atan2(b[0] - a[0], b[1] - a[1]);
        for (const { geo, mat } of Object.values(A)[0]) { const m = new THREE.Mesh(geo, mat); m.castShadow = !/lamp/.test(mat.name); m.receiveShadow = true; g.add(m); if (mat.name === 'lampred') this.lamps.push({ m: mat, part: 'pier' }); this.mats.add(mat); }
        this.scene.add(g); this.arches.push({ d, g });
      } catch (e) { console.warn('a bridge did not load', e); }
    }));
    if (!N || !N.leaf) { DRAW.on = false; return; }
    const M = city.mat, paint = { road: [M.nroad, 1, 1, 1], walk: [M.nwalk, 1, 1, 1], mark: [M.amark, 0.9, 0.9, 0.86], marky: [M.amark, 0.92, 0.7, 0.2] }, own = new Map();
    const matOf = (part, m) => {
      if (paint[m.name]) return paint[m.name][0]; const k = m.name === 'lampred' ? part + m.name : m.name; if (own.has(k)) return own.get(k);
      const c = m.clone(); if (m.name === 'lampred') this.lamps.push({ m: c, part }); if (m.name === 'lampwarm') this.warm = c; own.set(k, c); this.mats.add(c); return c;
    };
    for (const d of DRAWS) {
      const group = new THREE.Group(), S = { d, group, leaf: [], pier: [], post: [], boom: [] };
      for (const part of ['leaf', 'pier', 'post', 'boom']) for (const { geo, mat } of N[part]) {
        const p = paint[mat.name]; if (p && !geo.attributes.color) { const n = geo.attributes.position.count, a = new Float32Array(n * 3); for (let i = 0; i < n; i++) { a[i * 3] = p[1]; a[i * 3 + 1] = p[2]; a[i * 3 + 2] = p[3]; } geo.setAttribute('color', new THREE.BufferAttribute(a, 3)); }
        const im = new THREE.InstancedMesh(geo, matOf(part, mat), 2); im.castShadow = !p && !/lamp|glass/.test(mat.name); im.receiveShadow = true; im.frustumCulled = true;
        im.boundingSphere = new THREE.Sphere(new THREE.Vector3(d.x, 6, d.z), 48); if (part === 'leaf' || part === 'boom') im.instanceMatrix.setUsage(THREE.DynamicDrawUsage); S[part].push(im); group.add(im);
      }
      this.scene.add(group); this.sets.push(S); this.pose(S, true);
    }
  }
  // The frame of half k (its hinge at the origin, the middle of the bridge towards +z), moved by (x, y, z) and turned by (rx, rz).
  put(list, k, d, x, y, z, rx = 0, rz = 0) {
    const sg = k ? 1 : -1, ax = d.tx * -sg, az = d.tz * -sg, yaw = Math.atan2(ax, az); _m.makeRotationY(yaw).setPosition(d.x + d.tx * sg * LEAF, 0, d.z + d.tz * sg * LEAF);
    _t.makeRotationFromEuler(_eu.set(rx, 0, rz)).setPosition(x, y, z); _m.multiply(_t); for (const im of list) { im.setMatrixAt(k, _m); im.instanceMatrix.needsUpdate = true; }
  }
  pose(S, all) {
    const d = S.d; for (let k = 0; k < 2; k++) {
      const g = deckH(d.e, d.s + (k ? 1 : -1) * (LEAF + GATE));          // (the height of the road at the barrier)
      this.put(S.leaf, k, d, 0, d.H, 0, -d.a);
      if (all) { this.put(S.pier, k, d, 0, d.H, 0); this.put(S.post, k, d, -11.8, g + KERB, -GATE); }
      const b = d.broke[k];
      if (!b) this.put(S.boom, k, d, -11.8, g + KERB + 1.02, -GATE, 0, (1 - ease(d.gate)) * 1.42);
      else { _q.setFromEuler(_eu.set(b.roll, b.yaw, 0)); _m.compose(_p.set(b.x, b.y, b.z), _q, ONE).multiply(_r.makeTranslation(-5.4, 0, 0)); for (const im of S.boom) { im.setMatrixAt(k, _m); im.instanceMatrix.needsUpdate = true; } }
    }
    S.was = d.a + d.gate * 10;
  }
  render(x, z, clock, night) {
    let any = false; for (const A of this.arches) A.g.visible = Math.hypot(x - A.g.position.x, z - A.g.position.z) < 1500;
    for (const S of this.sets) {
      const d = S.d; S.group.visible = Math.hypot(x - d.x, z - d.z) < 1100; if (d.state !== 'closed') any = true;
      if (d.a + d.gate * 10 !== S.was || d.broke[0] || d.broke[1]) this.pose(S, false);
    }
    const on = any && clock % 0.9 < 0.45; for (const l of this.lamps) l.m.emissiveIntensity = l.part === 'pier' ? (night ? 3 : 1.2) : on ? 7 : l.part === 'post' ? 0.03 : 0.3;
    if (this.warm) this.warm.emissiveIntensity = night ? 3.2 : 0.4;
  }
}
