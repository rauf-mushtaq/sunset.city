// The fittings of the rooms: shelves of goods, fridges, tills, counters, sofas, chairs, tables, desks, beds, lamps, plants, rugs, safes and the things that lie about on them.
// Each is a real modelled piece (furniture.js: R.put) where there is one that suits the place, with a drawn one for when the scans are off. All are given in the
// room's own metres (interior.js Room), at the height of the floor they are on (R.lift), and facing f (0: towards the back of the room).
import * as THREE from 'three';
import { RoundedBoxGeometry } from 'three/addons/geometries/RoundedBoxGeometry.js';
import { mergeGeoms } from './geom.js';
import { SIZE } from './furniture.js';
import { SCANS, scanTex } from './scans.js';

const C = h => new THREE.Color(h), GRAPH = C(0x2a2d32), BLACK = C(0x151618), WHITE = C(0xf0f1f2), STEEL = C(0xb9bec4);
// The same place, the same choice (0..1).
export const pick = (x, z, k = 0) => { const s = Math.sin(x * 12.9898 + z * 78.233 + k * 37.719) * 43758.5453; return s - Math.floor(s); };
const choose = (list, x, z, k) => list[Math.min(list.length - 1, (pick(x, z, k) * list.length) | 0)];
// A point u across and w forward from (x, z), for something facing f.
export const at = (x, z, f, u, w) => [x + u * Math.cos(f) + w * Math.sin(f), z - u * Math.sin(f) + w * Math.cos(f)];
const solid = (R, x, z, f, w, d, h) => { const q = Math.abs(Math.cos(f)) > 0.7, hx = (q ? w : d) / 2, hz = (q ? d : w) / 2; R.block(x - hx, z - hz, x + hx, z + hz, R.lift, R.lift + h); };
const tint = (c, k = 0.45) => { const m = Math.max(c.r, c.g, c.b, 0.01); return new THREE.Color(1 - k + k * c.r / m, 1 - k + k * c.g / m, 1 - k + k * c.b / m); };

// ---- Shops -----------------------------------------------------------------------------------------------------------------------------------------------
// A shelving unit standing in an aisle, goods on both long sides. kind: what is on it (assets/rooms/shelf_<kind>).
export function gondola(R, x0, z0, x1, z1, h = 1.55, kind = 'goods', col = C(0xd4d8dc)) {
  const long = x1 - x0 > z1 - z0, q = 0.11, wood = kind === 'wines' || kind === 'books' || kind === 'folded', mat = wood ? 'wood' : 'prop';
  if (long) { R.box(mat, x0 + 0.02, z0 + q, x1 - 0.02, z1 - q, 0.1, h - 0.03, col); R.goods(x0 + 0.03, z0 + q - 0.004, x1 - 0.03, z0 + q - 0.004, 0.12, h, 0, -1, kind); R.goods(x0 + 0.03, z1 - q + 0.004, x1 - 0.03, z1 - q + 0.004, 0.12, h, 0, 1, kind); for (const x of [x0, x1 - 0.03]) R.box(mat, x, z0 - 0.01, x + 0.03, z1 + 0.01, 0, h + 0.03, col); }
  else { R.box(mat, x0 + q, z0 + 0.02, x1 - q, z1 - 0.02, 0.1, h - 0.03, col); R.goods(x0 + q - 0.004, z0 + 0.03, x0 + q - 0.004, z1 - 0.03, 0.12, h, -1, 0, kind); R.goods(x1 - q + 0.004, z0 + 0.03, x1 - q + 0.004, z1 - 0.03, 0.12, h, 1, 0, kind); for (const z of [z0, z1 - 0.03]) R.box(mat, x0 - 0.01, z, x1 + 0.01, z + 0.03, 0, h + 0.03, col); }
  R.box('prop', x0 + 0.02, z0 + 0.02, x1 - 0.02, z1 - 0.02, 0, 0.1, BLACK); R.box(mat, x0, z0, x1, z1, h, h + 0.03, col); R.block(x0, z0, x1, z1, 0, h + 0.03);
}
// Shelves against a wall (the box they fill), full of things, open on the side (fx, fz).
export function shelves(R, x0, z0, x1, z1, h, fx, fz, kind = 'goods', col = null) {
  const wood = kind === 'wines' || kind === 'books' || kind === 'folded', mat = wood ? 'wood' : 'prop', c = col || (wood ? C(0xb89468) : C(0xd4d8dc)), q = 0.12, a = 0.05;
  R.box(mat, x0 + (fx < 0 ? q : 0), z0 + (fz < 0 ? q : 0), x1 - (fx > 0 ? q : 0), z1 - (fz > 0 ? q : 0), 0, h, c); R.block(x0, z0, x1, z1, R.lift, R.lift + h); const o = q - 0.004;
  if (fz) { const z = fz < 0 ? z0 + o : z1 - o; R.goods(x0 + 0.03, z, x1 - 0.03, z, a, h - 0.03, fx, fz, kind); for (const x of [x0, x1 - 0.03]) R.box(mat, x, z0, x + 0.03, z1, 0, h + 0.03, c); }
  else { const x = fx < 0 ? x0 + o : x1 - o; R.goods(x, z0 + 0.03, x, z1 - 0.03, a, h - 0.03, fx, fz, kind); for (const z of [z0, z1 - 0.03]) R.box(mat, x0, z, x1, z + 0.03, 0, h + 0.03, c); }
  R.box(mat, x0, z0, x1, z1, h, h + 0.035, c);
}
// A glass-fronted fridge standing against the back wall (its front at z, facing the door): lit inside, a door every 0.8 m.
export function fridge(R, x0, x1, z, depth, glassBox) {
  const body = C(0xc4cad0), n = Math.max(1, Math.round((x1 - x0) / 0.8)), H = 2.12;
  R.box('metal', x0, z + 0.16, x1, z + depth, 0, H, body); for (const x of [x0, x1 - 0.05]) R.box('metal', x, z, x + 0.05, z + depth, 0, H, body);
  R.box('prop', x0, z + 0.01, x1, z + 0.16, 0, 0.16, BLACK); R.goods(x0 + 0.05, z + 0.156, x1 - 0.05, z + 0.156, 0.18, 1.86, 0, -1, 'drinks'); R.block(x0, z, x1, z + depth, 0, H + 0.24);
  R.box('emit', x0 + 0.05, z + 0.02, x1 - 0.05, z + 0.06, 1.88, 1.9, C(0xe8f6ff).multiplyScalar(3)); R.box('metal', x0, z, x1, z + depth, 1.9, H, body);
  R.box('prop', x0, z - 0.03, x1, z + 0.1, H, H + 0.24, C(0x1d5f96)); R.box('emit', x0 + 0.04, z - 0.035, x1 - 0.04, z - 0.03, H + 0.03, H + 0.21, C(0x7cc8ff).multiplyScalar(1.5));
  for (let k = 0; k <= n; k++) { const x = x0 + (x1 - x0) * k / n; R.box('metal', x - 0.025, z - 0.02, x + 0.025, z + 0.015, 0.14, 1.92, GRAPH); if (k < n) R.box('metal', x + 0.05, z - 0.07, x + 0.075, z - 0.045, 0.85, 1.35, STEEL); }
  for (const y of [0.14, 1.88]) R.box('metal', x0, z - 0.02, x1, z + 0.015, y, y + 0.05, GRAPH); glassBox(R, x0 + 0.02, z - 0.012, x1 - 0.02, z - 0.004, 0.18, 1.88);
}
// A till on a counter (y: its top), worked from the +z side. screen: a flat one, for a bank or a chain store.
export function till(R, x, z, y, screen = false, f = 0) {
  if (!screen && R.put('CashRegister_01', x, z, f, { y, fit: [0, 0.44, 0] })) return;
  const b = (k, u0, w0, u1, w1, y0, y1, c) => { const [ax, az] = at(x, z, f, u0, w0), [bx, bz] = at(x, z, f, u1, w1); R.box(k, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y0, y1, c); };
  b('metal', -0.21, -0.2, 0.21, 0.2, y, y + 0.11, C(0x2a2d32)); b('metal', -0.16, 0.2, 0.16, 0.205, y + 0.03, y + 0.08, STEEL); b('metal', -0.03, -0.03, 0.03, 0.03, y + 0.11, y + 0.24, GRAPH);
  b('prop', -0.2, -0.015, 0.2, 0.015, y + 0.2, y + 0.46, BLACK); b('emit', -0.18, 0.015, 0.18, 0.018, y + 0.22, y + 0.44, C(0x8fc4ff).multiplyScalar(0.9)); b('prop', -0.09, -0.05, 0.09, -0.02, y + 0.3, y + 0.4, BLACK); b('emit', -0.08, -0.052, 0.08, -0.05, y + 0.32, y + 0.38, C(0x7fe3a8).multiplyScalar(1.4));
}
// A strongbox against the back wall, its door facing the front of the room: hinges, a spoked wheel and a keypad with a red light.
const WHEEL = new THREE.MeshStandardMaterial({ color: 0xc8ccd0, metalness: 1, roughness: 0.25 });
export function safe(R, x0, z0, x1, z1, h) {
  const body = C(0x33373c), door = C(0x454a50), cx = (x0 + x1) / 2, cy = h * 0.52; R.box('metal', x0, z0, x1, z1, 0, h, body, true);
  R.box('metal', x0 + 0.06, z0 - 0.035, x1 - 0.06, z0 + 0.01, 0.07, h - 0.06, door); for (const y of [h * 0.2, h * 0.74]) R.box('metal', x0 + 0.03, z0 - 0.055, x0 + 0.075, z0 - 0.01, y, y + 0.14, STEEL);
  const w = new THREE.Group(); w.position.set(R.ox + cx, R.oy + R.lift + cy, R.oz + z0 - 0.085); w.add(new THREE.Mesh(new THREE.TorusGeometry(0.13, 0.014, 8, 24), WHEEL)); for (let k = 0; k < 3; k++) { const s = new THREE.Mesh(new THREE.CylinderGeometry(0.009, 0.009, 0.26, 8), WHEEL); s.rotation.z = k * Math.PI / 3; w.add(s); }
  const hub = new THREE.Mesh(new THREE.CylinderGeometry(0.035, 0.035, 0.08, 14).rotateX(Math.PI / 2), WHEEL); hub.position.z = 0.02; w.add(hub); R.loose.push(w);
  R.box('prop', x1 - 0.27, z0 - 0.05, x1 - 0.13, z0 - 0.03, cy - 0.06, cy + 0.12, BLACK); R.box('emit', x1 - 0.25, z0 - 0.054, x1 - 0.15, z0 - 0.05, cy + 0.075, cy + 0.1, C(0xff3a2a).multiplyScalar(2.2));
  for (let k = 0; k < 9; k++) R.box('prop', x1 - 0.25 + (k % 3) * 0.036, z0 - 0.056, x1 - 0.223 + (k % 3) * 0.036, z0 - 0.05, cy - 0.045 + ((k / 3) | 0) * 0.036, cy - 0.018 + ((k / 3) | 0) * 0.036, C(0xc8ccd0));
}
// Posters of offers along a wall, printed on paper in thin frames. at: [[x, y, z, facing x, facing z], ...] (y: the middle of it).
const OFFERS = [['2 FOR 1', 'ALL SOFT DRINKS', '#c8202c', '#ffffff'], ['FRESH', 'BREAD EVERY MORNING', '#1c7a3c', '#f7eed2'], ['ICE COLD', 'ANY TWO FOR 3.00', '#0f4fa8', '#ffffff'], ['HOT DOGS', 'ONLY 1.99', '#f0b400', '#7a1420'], ['LOTTO', 'PLAY HERE', '#5a2a86', '#ffd86a'], ['COFFEE', 'ANY SIZE 1.50', '#3a2418', '#f4dcb4']];
let offerMat = null;
export function posters(R, list, w = 0.6, h = 0.86) {
  if (!offerMat) {
    const cv = document.createElement('canvas'); cv.width = 1536; cv.height = 368; const g = cv.getContext('2d');
    OFFERS.forEach(([a, b, bg, fg], i) => {
      const x = i * 256; g.save(); g.beginPath(); g.rect(x, 0, 256, 368); g.clip(); g.fillStyle = bg; g.fillRect(x, 0, 256, 368); g.fillStyle = fg; g.globalAlpha = 0.13; for (let k = 0; k < 9; k++) { g.beginPath(); g.moveTo(x + 128, 190); g.arc(x + 128, 190, 330, k * 0.698, k * 0.698 + 0.35); g.fill(); } g.globalAlpha = 1;
      g.textAlign = 'center'; g.textBaseline = 'middle'; let s = 86; do g.font = `800 ${s -= 4}px 'Barlow Condensed', Barlow, sans-serif`; while (g.measureText(a).width > 220); g.fillText(a, x + 128, 150); s = 40; do g.font = `700 ${s -= 2}px 'Barlow Condensed', Barlow, sans-serif`; while (g.measureText(b).width > 214); g.fillText(b, x + 128, 232); g.fillRect(x + 40, 268, 176, 5); g.restore();
    });
    const t = new THREE.CanvasTexture(cv); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; offerMat = new THREE.MeshStandardMaterial({ map: t, roughness: 0.45, envMapIntensity: 0.6 });
  }
  const pos = [], uv = [], nor = [], ix = [];
  list.forEach(([x, y, z, fx, fz], k) => {
    const i = (pick(x, z, 3) * 6 + k) % 6 | 0, rx = fz, rz = -fx, o = pos.length / 3; for (const [u, v] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) { pos.push(R.ox + x + rx * u * w / 2 + fx * 0.022, R.oy + R.lift + y + v * h / 2, R.oz + z + rz * u * w / 2 + fz * 0.022); nor.push(fx, 0, fz); uv.push((i + (u + 1) / 2) / 6, (v + 1) / 2); } ix.push(o, o + 1, o + 2, o, o + 2, o + 3);
    const e = 0.025, hx = Math.abs(rx) * (w / 2 + e) + Math.abs(fx) * 0.01, hz = Math.abs(rz) * (w / 2 + e) + Math.abs(fz) * 0.01; R.box('prop', x + fx * 0.01 - hx, z + fz * 0.01 - hz, x + fx * 0.01 + hx, z + fz * 0.01 + hz, y - h / 2 - e, y + h / 2 + e, BLACK);
  });
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2)); g.setIndex(ix); R.loose.push(new THREE.Mesh(g, offerMat));
}

// ---- Somewhere to sit, eat, work and sleep -----------------------------------------------------------------------------------------------------------------
// Which sofa, chair and lamp suit which kind of place.
const SOFA = { home: 'sofa_03', flats: 'sofa_02', hotel: 'Sofa_01', jeweller: 'Sofa_01', cinema: 'sofa_03', motel: 'sofa_03' }, FANCY = { hotel: 1, jeweller: 1, casino: 1 };
const LAMP = { warehouse: 'hanging_industrial_lamp', garage: 'hanging_industrial_lamp', cafe: 'hanging_industrial_lamp', gym: 'hanging_industrial_lamp', hotel: 'Chandelier_03', jeweller: 'Chandelier_03', casino: 'Chandelier_03', church: 'lantern_chandelier_01', home: 'Chandelier_01', museum: 'lantern_chandelier_01' };
// A sofa w wide for someone facing f: returns where its sitters go.
export function sofa(R, x, z, f, w, col) {
  const n = Math.max(1, Math.floor(w / 0.75)), out = []; for (let k = 0; k < n; k++) out.push(at(x, z, f, -w / 2 + 0.5 + k * (w - 1) / Math.max(1, n - 1), 0.02));
  const name = SOFA[R.kind] || 'sofa_02', each = SIZE[name][0] * (name === 'Sofa_01' ? 1.25 : 1), m = Math.max(1, Math.round(w / each)), h = name === 'Sofa_01' ? 1.0 : name === 'sofa_03' ? 0.94 : 0.78;      // (a long one is two or three, side by side)
  let real = false; for (let k = 0; k < m; k++) { const [px, pz] = at(x, z, f, -w / 2 + (k + 0.5) * w / m, 0); real = R.put(name, px, pz, f, { fit: [w / m * 0.98, h, 0.9], col: name === 'Sofa_01' ? tint(col, 0.5) : null }) || real; }
  if (real) { solid(R, x, z, f, w, 0.86, 0.75); return out; }
  const b = (k, u0, w0, u1, w1, y0, y1, c) => { const [ax, az] = at(x, z, f, u0, w0), [bx, bz] = at(x, z, f, u1, w1); R.box(k, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y0, y1, c); };
  b('prop', -w / 2, -0.45, w / 2, 0.45, 0.08, 0.42, col); b('prop', -w / 2, -0.47, w / 2, -0.24, 0.42, 0.92, col); for (const s of [-1, 1]) b('prop', s > 0 ? w / 2 - 0.16 : -w / 2, -0.45, s > 0 ? w / 2 : -w / 2 + 0.16, 0.45, 0.4, 0.66, col); solid(R, x, z, f, w, 0.9, 0.75); return out;
}
// A chair for someone facing f. kind: 'dining' (upholstered) | 'carved' | 'plastic' | 'school' | 'easy' (an armchair) | 'lounge' (a swivel one).
const CHAIR = { dining: ['dining_chair_02', 0], carved: ['gallinera_chair', 0], plastic: ['plastic_monobloc_chair_01', 0], school: ['SchoolChair_01', 0.92], easy: ['modern_arm_chair_01', 0.92], wing: ['ArmChair_01', 0.98], lounge: ['mid_century_lounge_chair', 1.1] };
export function chair(R, x, z, f, col, kind = 'dining') {
  const [name, h] = CHAIR[kind] || CHAIR.dining, y0 = R.lift;
  if (!R.put(name, x, z, f, { fit: h ? [0, h, 0] : null, col: kind === 'plastic' && col ? tint(col, 0.8) : null })) {
    const b = (k, u0, w0, u1, w1, a, c, q) => { const [ax, az] = at(x, z, f, u0, w0), [bx, bz] = at(x, z, f, u1, w1); R.box(k, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), a, c, q); }, c = col || C(0x2c2e33);
    b('prop', -0.22, -0.22, 0.22, 0.22, 0.42, 0.48, c); b('prop', -0.22, -0.26, 0.22, -0.2, 0.48, 0.92, c); for (const [u, w] of [[-0.19, -0.19], [0.19, -0.19], [-0.19, 0.19], [0.19, 0.19]]) b('metal', u - 0.015, w - 0.015, u + 0.015, w + 0.015, 0, 0.42, GRAPH);
  }
  const big = kind === 'easy' || kind === 'wing' || kind === 'lounge'; R.circs.push({ x: R.ox + x, z: R.oz + z, r: big ? 0.42 : 0.28, y0: R.oy + y0, y1: R.oy + y0 + 0.9 });
}
// A bar stool (its seat at 0.72): 'metal' with a back, or 'wood'.
export function stool(R, x, z, f = 0, kind = 'metal', col = null) {
  if (!R.put(kind === 'wood' ? 'bar_chair_round_01' : 'metal_stool_03', x, z, f, { s: kind === 'wood' ? 1.04 : 1.02, col })) { R.drum('metal', x, z, 0.03, 0, 0.72, STEEL, false, 8); R.drum('prop', x, z, 0.2, 0.68, 0.76, col || BLACK, false, 14); R.drum('metal', x, z, 0.2, 0, 0.03, STEEL, false, 14); }
  R.circs.push({ x: R.ox + x, z: R.oz + z, r: 0.25, y0: R.oy + R.lift, y1: R.oy + R.lift + 0.8 });
}
// A table over (x0, z0)-(x1, z1): a long one is several, end to end. kind: 'wood' | 'cloth' (a check cloth on it).
export function table(R, x0, z0, x1, z1, h, col, kind = 'wood') {
  const lx = x1 - x0, lz = z1 - z0, long = Math.max(lx, lz), wide = Math.min(lx, lz), f = lx >= lz ? 0 : Math.PI / 2, n = Math.max(1, Math.round(long / (kind === 'cloth' ? 2.4 : 1.9))), cx = (x0 + x1) / 2, cz = (z0 + z1) / 2; let real = false;
  for (let k = 0; k < n; k++) { const [px, pz] = at(cx, cz, f, -long / 2 + (k + 0.5) * long / n, 0); real = R.put(kind === 'cloth' ? 'dining_table' : 'wooden_table_02', px, pz, f, { fit: [long / n, h * (kind === 'cloth' ? 1.08 : 1), wide * (kind === 'cloth' ? 1.15 : 1)], col: col ? tint(col, 0.5) : null }) || real; }
  if (!real) { R.box('wood', x0, z0, x1, z1, h - 0.04, h, col || C(0xffffff)); for (const [x, z] of [[x0 + 0.06, z0 + 0.06], [x1 - 0.06, z0 + 0.06], [x0 + 0.06, z1 - 0.06], [x1 - 0.06, z1 - 0.06]]) R.box('metal', x - 0.025, z - 0.025, x + 0.025, z + 0.025, 0, h - 0.04, GRAPH); }
  R.block(x0, z0, x1, z1, R.lift, R.lift + h);
}
export function roundTable(R, x, z, r, h, col) {
  if (!R.put(r > 0.55 ? 'round_wooden_table_01' : 'round_wooden_table_02', x, z, pick(x, z) * 6, { fit: [r * 2, h, r * 2] })) { R.drum('wood', x, z, r, h - 0.04, h, col || C(0xffffff), false, 20); R.drum('metal', x, z, 0.04, 0, h - 0.04, GRAPH, false, 8); R.drum('metal', x, z, 0.24, 0, 0.03, GRAPH, false, 14); }
  R.circs.push({ x: R.ox + x, z: R.oz + z, r: r + 0.02, y0: R.oy + R.lift, y1: R.oy + R.lift + h });
}
// A low table, w by d. kind: 'round' (marble) | 'modern' | 'black' | 'carved'.
export function lowTable(R, x, z, w, d, kind = 'modern', f = 0) {
  const [name, h] = { round: ['coffee_table_round_01', 0.42], modern: ['modern_coffee_table_01', 0.4], black: ['modern_coffee_table_02', 0.36], carved: ['CoffeeTable_01', 0.46] }[kind];
  if (!R.put(name, x, z, f, { fit: [w, h, d] })) { const q = Math.abs(Math.cos(f)) > 0.7, hx = (q ? w : d) / 2, hz = (q ? d : w) / 2; R.box('wood', x - hx, z - hz, x + hx, z + hz, 0.3, h, C(0x8a6a4a)); R.box('wood', x - hx + 0.08, z - hz + 0.08, x + hx - 0.08, z + hz - 0.08, 0, 0.3, C(0x5a4636)); }
  solid(R, x, z, f, w, d, h); return h;
}
// Things on top of something: a cup and saucer set, a laptop, papers. y: the top.
export function clutter(R, x, z, y, f = 0, kind = 'desk') {
  const k = pick(x, z, 7), p = (n, u, w, o) => { const [a, b] = at(x, z, f, u, w); R.put(n, a, b, f + (o.turn || 0), { y, ...o }); };
  if (kind === 'desk') { if (k < 0.55) p('desk_lamp_arm_01', -0.62, -0.18, { s: 0.62, turn: 2.6 }); if (k > 0.3) p('stationery_supplies', 0.55, -0.1, { s: 1, turn: k * 5 }); if (k > 0.45) p('clipboard', 0.5, 0.18, { s: 0.9, turn: k * 2 }); else p('binder_notebook', -0.5, 0.16, { s: 0.8, turn: k }); if (k > 0.75) p('potted_plant_04', -0.68, -0.12, { s: 0.7 }); }
  else if (kind === 'tea') p('tea_set_01', 0, 0, { s: 0.8, turn: k * 0.6 });
  else if (kind === 'vase') p(choose(['ceramic_vase_01', 'ceramic_vase_02', 'ceramic_vase_04', 'antique_ceramic_vase_01'], x, z, 2), 0, 0, { s: 1 });
  else if (kind === 'fruit') { p('wooden_bowl_01', 0, 0, { s: 1.1 }); for (let i = 0; i < 4; i++) { const a = i * 1.7; p('food_apple_01', Math.cos(a) * 0.055, Math.sin(a) * 0.055, { s: 0.85, y: y + 0.035, turn: a }); } p('lemon', 0.01, 0, { s: 0.9, y: y + 0.09 }); }
}
// A desk at (x, z) for someone facing f, a screen and a keyboard on it and their chair before it: returns where the sitter goes.
export function desk(R, x, z, f, drawScreen, laptop = false) {
  const h = 0.76, b = (k, u0, w0, u1, w1, y0, y1, c) => { const [ax, az] = at(x, z, f, u0, w0), [bx, bz] = at(x, z, f, u1, w1); R.box(k, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y0, y1, c); };
  if (R.put('metal_office_desk', x, z, f + Math.PI, { fit: [1.62, h, 0.78] })) clutter(R, x, z, h, f + Math.PI); else { b('wood', -0.8, -0.35, 0.8, 0.4, 0.7, h, C(0xffffff)); for (const u of [-0.76, 0.76]) b('metal', u - 0.02, -0.33, u + 0.02, 0.38, 0, 0.7, GRAPH); }
  solid(R, x, z, f, 1.62, 0.78, h);
  if (!(laptop && R.put('classic_laptop', ...at(x, z, f, 0, 0.08), f + Math.PI, { y: h, s: 0.62 }))) { b('prop', -0.31, 0.19, 0.31, 0.215, h + 0.1, h + 0.46, BLACK); b('metal', -0.02, 0.215, 0.02, 0.24, h, h + 0.24, STEEL); b('metal', -0.11, 0.13, 0.11, 0.29, h, h + 0.012, STEEL); const a = at(x, z, f, -0.295, 0.188), c = at(x, z, f, 0.295, 0.188); drawScreen(R, a[0], a[1], c[0], c[1], h + 0.115, h + 0.445, -Math.sin(f), -Math.cos(f), 0.8); b('prop', -0.2, -0.14, 0.2, -0.01, h, h + 0.018, C(0x2a2a2c)); b('prop', 0.26, -0.12, 0.32, -0.02, h, h + 0.03, C(0x2a2a2c)); }
  const c = at(x, z, f, 0, -0.62); chair(R, c[0], c[1], f, C(0x2c2e33)); return c;
}
// A bed w wide, its head at the f side.
export function bed(R, x, z, f, w = 1.8) {
  if (R.put('GothicBed_01', x, z, f + Math.PI, { fit: [w, 1.42, 2.1] })) { solid(R, x, z, f, w, 2.1, 0.6); return; }
  const b = (k, u0, w0, u1, w1, y0, y1, c) => { const [ax, az] = at(x, z, f, u0, w0), [bx, bz] = at(x, z, f, u1, w1); R.box(k, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y0, y1, c); };
  b('wood', -w / 2 - 0.05, -1.05, w / 2 + 0.05, 1.05, 0, 0.32, C(0xffffff)); b('prop', -w / 2, -1.0, w / 2, 1.0, 0.32, 0.55, C(0xf2f0ea)); b('prop', -w / 2 + 0.02, -0.6, w / 2 - 0.02, 1.0, 0.55, 0.6, C(0x6a7f94)); b('wood', -w / 2 - 0.05, 1.0, w / 2 + 0.05, 1.08, 0, 1.15, C(0x9a7a5a)); for (const s of [-1, 1]) b('prop', s * w / 4 - 0.33, 0.62, s * w / 4 + 0.33, 0.92, 0.55, 0.7, C(0xfafaf6)); solid(R, x, z, f, w, 2.1, 0.6);
}
// A woven rug: a border, a field of small motifs and a medallion, in its own colour (one picture for every rug, tinted).
let rugTex = null;
export function rug(R, x0, z0, x1, z1, col) {
  if (!rugTex) {
    const N = 512, cv = document.createElement('canvas'); cv.width = cv.height = N; const g = cv.getContext('2d'), L = ['#ffffff', '#d9cfbb', '#8f8678', '#5c564e', '#efe6d2']; g.fillStyle = L[0]; g.fillRect(0, 0, N, N);
    for (const [m, c] of [[0, 3], [14, 4], [22, 2], [58, 4], [66, 0]]) { g.fillStyle = L[c]; g.fillRect(m, m, N - 2 * m, N - 2 * m); }
    const dia = (x, y, r, c) => { g.fillStyle = L[c]; g.beginPath(); g.moveTo(x, y - r); g.lineTo(x + r, y); g.lineTo(x, y + r); g.lineTo(x - r, y); g.fill(); };
    for (let k = 0; k < 15; k++) { const q = 40 + k * 30.9; for (const [x, y] of [[q, 40], [q, N - 40], [40, q], [N - 40, q]]) { dia(x, y, 13, 4); dia(x, y, 7, 3); } }
    for (let i = 0; i < 9; i++) for (let j = 0; j < 9; j++) { const x = 92 + i * 41, y = 92 + j * 41; dia(x, y, (i + j) % 2 ? 12 : 8, (i + j) % 2 ? 2 : 4); if ((i + j) % 2) dia(x, y, 6, 4); }
    for (const [r, c] of [[104, 3], [94, 4], [84, 2], [58, 4], [46, 3], [22, 4]]) dia(N / 2, N / 2, r, c);
    const d = g.getImageData(0, 0, N, N), p = d.data; for (let i = 0; i < p.length; i += 4) { const x = (i / 4) % N, y = (i / 4 / N) | 0, k = 0.86 + 0.16 * ((x + y * 2) % 4 < 2 ? 1 : 0.55) * (0.8 + 0.2 * Math.abs(Math.sin(x * 91.7 + y * 47.3))); p[i] *= k; p[i + 1] *= k; p[i + 2] *= k; } g.putImageData(d, 0, 0);
    rugTex = new THREE.CanvasTexture(cv); rugTex.colorSpace = THREE.SRGBColorSpace; rugTex.anisotropy = 8;
  }
  const w = x1 - x0, d = z1 - z0, m = new THREE.Mesh(new THREE.BoxGeometry(w, 0.014, d), new THREE.MeshStandardMaterial({ map: rugTex, color: col.clone().multiplyScalar(1.5), roughness: 1, envMapIntensity: 0.4, bumpMap: rugTex, bumpScale: 0.6 }));
  m.position.set(R.ox + (x0 + x1) / 2, R.oy + R.lift + 0.007, R.oz + (z0 + z1) / 2); m.castShadow = false; m.userData.flat = true; R.loose.push(m);
}
// A lamp hanging from the ceiling (H up), its foot at y, r the size of it. col: its light (already as bright as it glows).
export function pendant(R, x, z, y, r, col, H, name = LAMP[R.kind] || 'modern_ceiling_lamp_01') {
  const S = SIZE[name], big = name.includes('andelier'), h = big ? Math.max(1.1, r * 2) : name === 'hanging_industrial_lamp' ? 1.36 : 0.95, k = (big ? h : Math.max(h, h * r / 0.3)) / S[1], top = y + S[1] * k;
  if (R.put(name, x, z, pick(x, z) * 6, { y: Math.min(top, H), s: k })) { if (top < H - 0.02) { R.box('metal', x - 0.007, z - 0.007, x + 0.007, z + 0.007, top - 0.02, H, BLACK); R.drum('metal', x, z, 0.06, H - 0.04, H, GRAPH, false, 12); } }
  else { R.box('metal', x - 0.006, z - 0.006, x + 0.006, z + 0.006, y + 0.2, H, BLACK); R.drum('prop', x, z, r, y + 0.12, y + 0.2, GRAPH, false, 16); R.drum('emit', x, z, r * 0.9, y, y + 0.12, col, false, 16); }
  if (name === 'hanging_industrial_lamp') R.drum('emit', x, z, 0.07 * k / (1.36 / 1.36), y + 0.09, y + 0.15, col, false, 12);
  R.glow(x, y + 0.2, z, col, big ? 3.6 : 2.6, name === 'hanging_industrial_lamp' ? 0.5 : -1);
}
// Pots of plants, h high, and a tree (the same plant grown big, in a planter).
export function plant(R, x, z, h, old) { const n = h > 1.15 ? 'potted_plant_01' : 'potted_plant_02'; if (!R.put(n, x, z, pick(x, z) * 6, { fit: [0, h, 0] })) return old(R, x, z, h); R.circs.push({ x: R.ox + x, z: R.oz + z, r: 0.3, y0: R.oy + R.lift, y1: R.oy + R.lift + h }); }
export function tree(R, x, z, h, old) { if (!R.put('potted_plant_01', x, z, pick(x, z) * 6, { fit: [0, h * 0.82, 0] })) return old(R, x, z, h); R.circs.push({ x: R.ox + x, z: R.oz + z, r: h * 0.16, y0: R.oy + R.lift, y1: R.oy + R.lift + h * 0.8 }); }
// A picture in a frame on a wall, its middle at (x, y, z), facing (fx, fz), about w wide.
export function picture(R, x, y, z, fx, fz, w = 0.8) { const n = choose(['fancy_picture_frame_01', 'fancy_picture_frame_02', 'fancy_picture_frame_01', 'hanging_picture_frame_03'], x, z, 5), s = w / SIZE[n][0]; return R.put(n, x + fx * 0.01, z + fz * 0.01, Math.atan2(fx, fz), { y, s: n === 'hanging_picture_frame_03' ? s * 0.6 : s }); }
// Boxes, crates and drums in a heap against something: n of them round (x, z).
export function stores(R, x, z, n, kinds = ['cardboard_box_01', 'wooden_crate_01', 'plastic_crate_02', 'plastic_container'], spread = 1.2) {
  let any = false; for (let k = 0; k < n; k++) { const a = pick(x, z, k) * 6.3, r = spread * Math.sqrt((k + 0.4) / n), nm = choose(kinds, x + k, z, 9), px = x + Math.cos(a + k * 2.4) * r, pz = z + Math.sin(a + k * 2.4) * r; any = R.put(nm, px, pz, a, { s: 1.15, solid: true }) || any; if (any && nm === 'cardboard_box_01' && pick(px, pz) < 0.5) R.put(nm, px, pz, a + 0.3, { y: SIZE[nm][1] * 1.15, s: 1 }); } return any;
}

// ---- Things to look at, and to take ------------------------------------------------------------------------------------------------------------------------
// Real paintings (photographs of them given to everyone by the Art Institute of Chicago, CC0: assets/rooms/paintings.webp, twelve in a sheet), framed: number k, its middle at
// (x, y, z), facing (fx, fz), h high. Returns the picture with its frame (to be hidden when it is stolen).
const ASPECT = [1.255, 1.213, 1.253, 1.043, 1.642, 0.781, 1.293, 1.283, 1.707, 1.341, 1.642, 1.259]; let paintMat = null; const FRAMES = [0xb8893e, 0x5a3a22, 0xc9a24a, 0x2a2018];
export const paintingWide = (k, h) => h * ASPECT[k % 12];
export function painting(R, k, x, y, z, fx, fz, h = 1.1) {
  k %= 12; if (!paintMat) paintMat = new THREE.MeshStandardMaterial({ map: scanTex('../rooms/paintings.webp', true, '#6a6458'), roughness: 0.5, envMapIntensity: 0.5 });
  const w = h * ASPECT[k], g = new THREE.Group(), e = Math.max(0.05, h * 0.085), pic = new THREE.PlaneGeometry(w, h), uv = pic.attributes.uv; for (let i = 0; i < 4; i++) uv.setXY(i, (k % 4 + 0.004 + uv.getX(i) * 0.992) / 4, 1 - ((k / 4 | 0) + 0.996 - uv.getY(i) * 0.992) / 3);
  const p = new THREE.Mesh(pic, paintMat); p.position.z = 0.03; g.add(p); const col = FRAMES[k % 4], gold = col === 0xb8893e || col === 0xc9a24a, fm = new THREE.MeshStandardMaterial({ color: col, metalness: gold ? 0.85 : 0, roughness: gold ? 0.42 : 0.5 });
  // (the frame: a moulding of three steps, mitred at the corners)
  const prof = [[0, 0.035], [0.15, 0.05], [0.3, 0.05], [0.55, 0.075], [0.8, 0.07], [1, 0.045], [1, 0]], pos = [], ix = []; const ring = prof.map(([a, d]) => { const X = w / 2 + e * a, Y = h / 2 + e * a; return [[-X, -Y, d], [X, -Y, d], [X, Y, d], [-X, Y, d]]; });
  for (let r = 0; r + 1 < ring.length; r++) for (let s = 0; s < 4; s++) { const a = ring[r][s], b = ring[r][(s + 1) % 4], c = ring[r + 1][(s + 1) % 4], d = ring[r + 1][s], o = pos.length / 3; pos.push(...a, ...b, ...c, ...d); ix.push(o, o + 2, o + 1, o, o + 3, o + 2); }
  const fg = new THREE.BufferGeometry(); fg.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); fg.setIndex(ix); fg.computeVertexNormals(); g.add(new THREE.Mesh(fg, fm));
  g.position.set(R.ox + x + fx * 0.005, R.oy + R.lift + y, R.oz + z + fz * 0.005); g.rotation.y = Math.atan2(fx, fz); R.loose.push(g); return g;
}
// Copies of something the game already has a model of (a gun), each at [x, y, z, a turn about x, y and z]: one draw for each of its materials.
export function copies(R, model, list) {
  model.updateMatrixWorld(true); const inv = model.matrixWorld.clone().invert(), m4 = new THREE.Matrix4(), e = new THREE.Euler(), q = new THREE.Quaternion(), one = new THREE.Vector3(1, 1, 1), v = new THREE.Vector3();
  model.traverse(o => { if (!o.isMesh) return; const im = new THREE.InstancedMesh(o.geometry.clone().applyMatrix4(inv.clone().multiply(o.matrixWorld)), o.material, list.length); list.forEach(([x, y, z, a = 0, b = 0, c = 0], i) => im.setMatrixAt(i, m4.compose(v.set(R.ox + x, R.oy + R.lift + y, R.oz + z), q.setFromEuler(e.set(a, b, c, 'YXZ')), one))); im.computeBoundingSphere(); im.castShadow = true; R.loose.push(im); });
}
// A crown: a band with points, a ball on each, and stones round it.
export function crown() {
  const g = new THREE.Group(), gold = new THREE.MeshStandardMaterial({ color: 0xe0b040, metalness: 1, roughness: 0.22, envMapIntensity: 1.5, side: THREE.DoubleSide }), n = 64, pos = [], ix = [];
  for (let i = 0; i <= n; i++) { const a = i / n * Math.PI * 2, p = Math.abs(((i / n * 8) % 1) - 0.5) * 2, top = 0.09 + 0.12 * p ** 1.6; for (const [r, y] of [[0.135, 0], [0.142, 0.05], [0.16, top]]) pos.push(Math.sin(a) * r, y, Math.cos(a) * r); if (i < n) for (const k of [0, 1]) { const o = i * 3 + k; ix.push(o, o + 3, o + 1, o + 1, o + 3, o + 4); } }
  const b = new THREE.BufferGeometry(); b.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); b.setIndex(ix); b.computeVertexNormals(); g.add(new THREE.Mesh(b, gold)); for (const y of [0.008, 0.052]) g.add(new THREE.Mesh(new THREE.TorusGeometry(y > 0.03 ? 0.143 : 0.137, 0.008, 8, 48).rotateX(Math.PI / 2).translate(0, y, 0), gold));
  const ball = new THREE.SphereGeometry(0.014, 12, 8), gem = new THREE.OctahedronGeometry(0.017, 0); for (let k = 0; k < 8; k++) { const a = (k + 0) / 8 * Math.PI * 2, s = new THREE.Mesh(ball, gold); s.position.set(Math.sin(a) * 0.161, 0.218, Math.cos(a) * 0.161); g.add(s); const c = [0xd01030, 0x1040d0, 0x10a050][k % 3], j = new THREE.Mesh(gem, new THREE.MeshPhysicalMaterial({ color: c, roughness: 0.03, clearcoat: 1, emissive: c, emissiveIntensity: 0.35, envMapIntensity: 2 })); j.position.set(Math.sin(a) * 0.146, 0.03, Math.cos(a) * 0.146); g.add(j); }
  return g;
}
// A crate of fruit, its foot at y: rows of the same thing, each turned its own way.
const FRUITS = { apple: ['food_apple_01', 0.085, 1], lemon: ['lemon', 0.08, 1], onion: ['yellow_onion', 0.08, 1], bread: ['croissant', 0.19, 1], bananas: ['bananas', 0.4, 0.6] };
export function crate(R, x, z, y = 0, fruit = 'apple', f = 0) {
  if (!R.put('plastic_crate_02', x, z, f, { y, s: 1.05 })) return false; const [n, d, s] = FRUITS[fruit], wx = 0.42, wz = 0.32, nx = Math.max(1, Math.round(wx / d)), nz = Math.max(1, Math.round(wz / (fruit === 'bread' ? 0.09 : d)));
  for (let l = 0; l < (fruit === 'bananas' ? 1 : 2); l++) for (let i = 0; i < nx - l; i++) for (let j = 0; j < nz - l; j++) { const [px, pz] = at(x, z, f, -wx / 2 + (i + 0.5 + l / 2) * wx / nx, -wz / 2 + (j + 0.5 + l / 2) * wz / nz); R.put(n, px, pz, fruit === 'bread' ? f + pick(px, pz) * 0.5 : pick(px, pz) * 6.3, { y: y + 0.12 + l * (fruit === 'bread' ? 0.05 : 0.065), s: s * (0.92 + 0.16 * pick(pz, px)) }); }
  return true;
}
// Shelving with things on it: a rack model, and what goes on each of its shelves from the bottom up (a name, or [name, scale, turn]), spread along it.
const TOPS = { steel_frame_shelves_01: [0.13, 0.64, 1.15, 1.65, 2.13], worn_metal_rack: [0.43, 0.92, 1.41, 1.9], wooden_bookshelf_worn: [0.11, 0.39, 0.67, 0.96, 1.28, 1.66], steel_frame_shelves_02: [0.13, 0.64, 1.15, 1.65, 2.13] };
export function rack(R, name, x, z, f, rows) {
  if (!R.put(name, x, z, f, { solid: true })) { R.box('metal', x - 0.5, z - 0.25, x + 0.5, z + 0.25, 0, 1.9, C(0x6a7076), true); return; } const W = SIZE[name][0] - 0.12;
  rows.forEach((row, k) => { let tot = 0; const w = row.map(i => { const [n, s = 1, t = 0] = Array.isArray(i) ? i : [i], S = SIZE[n], q = Math.abs(Math.cos(t)) > 0.7 ? S[0] : S[2]; tot += q * s; return [n, s, t, q * s]; }), gap = Math.max(0, (W - tot) / w.length); let u = -W / 2 + gap / 2; for (const [n, s, t, q] of w) { const [px, pz] = at(x, z, f, u + q / 2, 0.02); R.put(n, px, pz, f + t + (pick(px, pz, k) - 0.5) * 0.25, { y: TOPS[name][k] + 0.005, s }); u += q + gap; } });
}
// An espresso machine, a coffee grinder and a stack of cups on a back counter (y its top), worked from the f side.
export function espresso(R, x, z, y, f = Math.PI) {
  const b = (k, u0, w0, u1, w1, y0, y1, c) => { const [ax, az] = at(x, z, f, u0, w0), [bx, bz] = at(x, z, f, u1, w1); R.box(k, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y + y0, y + y1, c); }, d = (k, u, w, r, y0, y1, c) => { const [px, pz] = at(x, z, f, u, w); R.drum(k, px, pz, r, y + y0, y + y1, c, false, 14); }, red = C(0x8a1c20);
  b('metal', -0.42, -0.26, 0.42, 0.24, 0.03, 0.1, STEEL); b('metal', -0.42, -0.26, 0.42, -0.02, 0.1, 0.5, STEEL); b('prop', -0.44, -0.27, 0.44, 0.2, 0.36, 0.5, red); b('metal', -0.42, -0.25, 0.42, 0.18, 0.5, 0.525, STEEL); b('metal', -0.36, 0.02, 0.36, 0.22, 0.1, 0.108, C(0x55585c));
  for (const u of [-0.2, 0.2]) { d('metal', u, 0.1, 0.04, 0.28, 0.36, STEEL); d('metal', u, 0.1, 0.034, 0.255, 0.28, GRAPH); b('prop', u - 0.012, 0.12, u + 0.012, 0.28, 0.262, 0.282, BLACK); d('metal', u + 0.13, 0.2, 0.02, 0.41, 0.43, STEEL); } for (const u of [-0.4, 0.4]) d('metal', u, 0.16, 0.008, 0.14, 0.4, STEEL);
  for (let i = 0; i < 5; i++) for (let j = 0; j < 2; j++) d('prop', -0.32 + i * 0.16, -0.16 + j * 0.13, 0.036, 0.525, 0.575 + ((i + j) % 2) * 0.05, WHITE);
  b('prop', 0.56, -0.18, 0.78, 0.1, 0, 0.34, BLACK); d('prop', 0.67, -0.04, 0.085, 0.34, 0.54, C(0x4a2c18)); d('metal', 0.67, -0.04, 0.09, 0.54, 0.56, GRAPH);
}
// Clothes on hangers: each at [x, y (the bar), z, a turn, how long, colour], hanging side on: shoulders sloping from a hook, sleeves, and folds falling to the hem.
let hangGeo = null, hangMat = null, hookGeo = null, hookMat = null;
function garmentGeo() {
  const rows = 10, cols = 8, pos = [], ix = [], prof = v => (v < 0.06 ? 0.3 + v / 0.06 * 0.32 : v < 0.16 ? 0.62 + (v - 0.06) * 3.8 : v < 0.5 ? 1 - (v - 0.16) * 0.55 : 0.81 + (v - 0.5) * 0.2);          // (half its width at each height: collar, shoulders, sleeves, body)
  for (const s of [1, -1]) { const o = pos.length / 3; for (let r = 0; r <= rows; r++) for (let c = 0; c <= cols; c++) { const v = r / rows, u = c / cols * 2 - 1, w = 0.24 * prof(v), edge = Math.sqrt(Math.max(0, 1 - u * u)), fold = Math.sin(u * 9 + v * 2.2 + s) * 0.006 * v + Math.sin(u * 17 - v * 3) * 0.003 * v; pos.push(s * (edge * (0.02 + 0.014 * Math.sin(Math.min(1, v * 3) * 1.57)) + fold * edge), -v, u * w); } for (let r = 0; r < rows; r++) for (let c = 0; c < cols; c++) { const a = o + r * (cols + 1) + c, b = a + cols + 1; if (s > 0) ix.push(a, a + 1, b, b, a + 1, b + 1); else ix.push(a, b, a + 1, b, b + 1, a + 1); } }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setIndex(ix); g.computeVertexNormals(); return g;
}
export function garments(R, list) {
  if (!list.length) return; if (!hangGeo) { hangGeo = garmentGeo(); hangMat = new THREE.MeshPhysicalMaterial({ color: 0xffffff, roughness: 0.92, sheen: 0.4, sheenRoughness: 0.6, side: THREE.DoubleSide, envMapIntensity: 0.6 }); hookGeo = new THREE.TorusGeometry(0.022, 0.003, 6, 14, 4.4).rotateY(Math.PI / 2).translate(0, 0.0, 0); hookMat = new THREE.MeshStandardMaterial({ color: 0xc0c4c8, metalness: 1, roughness: 0.3 }); }
  const m = new THREE.InstancedMesh(hangGeo, hangMat, list.length), h = new THREE.InstancedMesh(hookGeo, hookMat, list.length), M = new THREE.Matrix4(), q = new THREE.Quaternion(), up = new THREE.Vector3(0, 1, 0), v = new THREE.Vector3(), s = new THREE.Vector3();
  list.forEach(([x, y, z, f, len, col], i) => { q.setFromAxisAngle(up, f); m.setMatrixAt(i, M.compose(v.set(R.ox + x, R.oy + R.lift + y - 0.05, R.oz + z), q, s.set(1, len, 1))); m.setColorAt(i, col); h.setMatrixAt(i, M.compose(v.set(R.ox + x, R.oy + R.lift + y - 0.012, R.oz + z), q, s.set(1, 1, 1))); });
  m.castShadow = m.receiveShadow = true; m.computeBoundingSphere(); h.computeBoundingSphere(); R.loose.push(m, h);
}
// A rail of clothes from x0 to x1 at z (or along z when `along`): two legs with feet, a bar, and what hangs on it.
export function rail(R, x0, x1, z, cols, rnd, y = 1.58, along = false) {
  const P = (u, w) => (along ? [w, u] : [u, w]), b = (u0, w0, u1, w1, a, c) => { const [ax, az] = P(u0, w0), [bx, bz] = P(u1, w1); R.box('metal', Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), a, c, STEEL); }, list = [];
  for (const x of [x0, x1]) { b(x - 0.015, z - 0.015, x + 0.015, z + 0.015, 0, y); b(x - 0.02, z - 0.26, x + 0.02, z + 0.26, 0.02, 0.05); } b(x0, z - 0.012, x1, z + 0.012, y - 0.024, y);
  let c = cols[(rnd() * cols.length) | 0], run = 0; for (let x = x0 + 0.09; x < x1 - 0.06; x += 0.062 + rnd() * 0.03) { if (run-- <= 0) { c = cols[(rnd() * cols.length) | 0]; run = 2 + rnd() * 5; } const [px, pz] = P(x, z), k = 0.94 + rnd() * 0.12; list.push([px, y, pz, (along ? Math.PI / 2 : 0) + (rnd() - 0.5) * 0.16, 0.72 + ((c * 7) % 5) * 0.1 + rnd() * 0.04, new THREE.Color(c).multiplyScalar(k)]); }
  garments(R, list); const [ax, az] = P(x0, z - 0.28), [bx, bz] = P(x1, z + 0.28); R.block(Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), R.lift, R.lift + y);
}
// A shop's dummy in a window, turned f: a torso on a stand, dressed.
let dummyGeo = null;
export function dummy(R, x, z, f, col) {
  if (!dummyGeo) { const P = [[0.0, 0.86], [0.13, 0.87], [0.165, 0.93], [0.16, 1.0], [0.125, 1.12], [0.14, 1.26], [0.175, 1.38], [0.17, 1.46], [0.09, 1.515], [0.052, 1.54], [0.05, 1.6], [0.075, 1.64], [0.088, 1.72], [0.075, 1.8], [0.03, 1.84], [0, 1.845]].map(p => new THREE.Vector2(...p)); dummyGeo = [new THREE.LatheGeometry(P.slice(0, 9), 26), new THREE.LatheGeometry(P.slice(8), 22)]; }
  const g = new THREE.Group(), cloth = new THREE.Mesh(dummyGeo[0], new THREE.MeshPhysicalMaterial({ color: col, roughness: 0.9, sheen: 0.5, envMapIntensity: 0.6 })), head = new THREE.Mesh(dummyGeo[1], new THREE.MeshStandardMaterial({ color: 0xece6dc, roughness: 0.35 })); cloth.scale.z = 0.68; head.scale.z = 0.95; for (const m of [cloth, head]) { m.castShadow = true; g.add(m); }
  g.position.set(R.ox + x, R.oy + R.lift, R.oz + z); g.rotation.y = f; R.loose.push(g); R.drum('metal', x, z, 0.17, 0, 0.02, STEEL, false, 24); R.drum('metal', x, z, 0.014, 0.02, 0.88, STEEL, false, 10); R.circs.push({ x: R.ox + x, z: R.oz + z, r: 0.22, y0: R.oy + R.lift, y1: R.oy + R.lift + 1.8 });
}
// Slot machines: a cabinet with a leaning screen, buttons and a lit top, each at [x, z, facing, which game]. Four games, drawn once.
let slotMat = null; const GAMES = [['LUCKY 7s', '#c8102e', '#ffd34a'], ['GOLD RUSH', '#8a5a00', '#ffe9a0'], ['DEEP BLUE', '#0a3a8a', '#7fe0ff'], ['WILD NIGHT', '#4a0a6a', '#ff8af0']];
export function slots(R, list) {
  if (!slotMat) {
    const cv = document.createElement('canvas'); cv.width = 1024; cv.height = 512; const g = cv.getContext('2d'); g.textAlign = 'center'; g.textBaseline = 'middle';
    GAMES.forEach(([n, bg, fg], i) => {
      const x = i * 256, q = g.createLinearGradient(x, 0, x, 512); q.addColorStop(0, bg); q.addColorStop(1, '#08040c'); g.fillStyle = q; g.fillRect(x, 0, 256, 512); g.fillStyle = fg; g.font = `italic 800 52px 'Barlow Condensed', Barlow, sans-serif`; g.fillText(n, x + 128, 62);          // (the lit top, then the reels)
      for (let c = 0; c < 3; c++) for (let r = 0; r < 3; r++) { const cx = x + 50 + c * 78, cy = 190 + r * 82; g.fillStyle = r === 1 ? '#fffbe8' : '#d8d4c4'; g.fillRect(cx - 36, cy - 38, 72, 76); const s = (c * 2 + r * 3 + i + (r === 1 ? 5 - c * 2 : 0)) % 4; if (s === 0) { g.fillStyle = '#d0142a'; g.font = '900 64px Barlow, sans-serif'; g.fillText('7', cx, cy + 4); } else if (s === 1) { g.fillStyle = '#1a1a1a'; g.fillRect(cx - 32, cy - 15, 64, 30); g.fillStyle = '#ffd34a'; g.font = '800 28px Barlow, sans-serif'; g.fillText('BAR', cx, cy + 2); } else if (s === 2) { g.fillStyle = '#c0102a'; for (const [u, v] of [[-13, 10], [13, 14]]) { g.beginPath(); g.arc(cx + u, cy + v, 14, 0, 7); g.fill(); } g.strokeStyle = '#2a7a2a'; g.lineWidth = 4; g.beginPath(); g.moveTo(cx - 13, cy); g.quadraticCurveTo(cx, cy - 26, cx + 8, cy - 28); g.quadraticCurveTo(cx + 12, cy - 12, cx + 13, cy + 2); g.stroke(); } else { g.fillStyle = '#e0a010'; g.beginPath(); for (let k = 0; k < 10; k++) { const a = -1.571 + k * 0.628, rr = k % 2 ? 12 : 29; g.lineTo(cx + Math.cos(a) * rr, cy + Math.sin(a) * rr); } g.fill(); } }
      g.strokeStyle = fg; g.lineWidth = 5; g.strokeRect(x + 10, 148, 236, 250); g.fillStyle = fg; g.fillRect(x + 6, 270, 244, 3); g.font = "700 26px 'Barlow Condensed', Barlow, sans-serif"; g.fillText('CREDIT ' + (120 + i * 415) + '   WIN ' + i * 50, x + 128, 432);
    });
    const t = new THREE.CanvasTexture(cv); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; slotMat = new THREE.MeshStandardMaterial({ color: 0x000000, emissive: 0xffffff, emissiveMap: t, emissiveIntensity: 1.1, roughness: 0.12 });
  }
  const pos = [], uv = [], ix = [];
  for (const [x, z, f, k] of list) {
    const b = (kd, u0, w0, u1, w1, y0, y1, c) => { const [ax, az] = at(x, z, f, u0, w0), [bx, bz] = at(x, z, f, u1, w1); R.box(kd, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y0, y1, c); }, body = C(0x141318), gold = C(0xc9a24a), i = k % 4;
    b('prop', -0.34, -0.36, 0.34, 0.3, 0, 0.72, body); b('metal', -0.34, 0.3, 0.34, 0.315, 0.1, 0.62, C([0x7a1020, 0x6a4a10, 0x103a7a, 0x4a1060][i])); b('prop', -0.34, -0.36, 0.34, 0.42, 0.72, 0.8, body); b('metal', -0.35, 0.42, 0.35, 0.435, 0.72, 0.8, gold); b('prop', -0.34, -0.36, 0.34, 0.02, 0.8, 1.86, body);
    for (const u of [-0.35, 0.34]) { b('metal', u, -0.3, u + 0.01, 0.3, 0.8, 0.86, gold); b('metal', u, -0.36, u + 0.01, 0.04, 0.86, 1.88, gold); } for (let q = 0; q < 5; q++) b('emit', -0.26 + q * 0.11, 0.24, -0.19 + q * 0.11, 0.31, 0.8, 0.812, C([0xff4a3a, 0xffd34a, 0xffffff, 0x5dff8a, 0x4ad8ff][q]).multiplyScalar(1.5));
    const quad = (y0, w0, y1, w1, v0, v1) => { const o = pos.length / 3; for (const [u, y, w, tu, tv] of [[-0.31, y0, w0, 0, v0], [0.31, y0, w0, 1, v0], [0.31, y1, w1, 1, v1], [-0.31, y1, w1, 0, v1]]) { const [px, pz] = at(x, z, f, u, w); pos.push(R.ox + px, R.oy + R.lift + y, R.oz + pz); uv.push((i + 0.004 + tu * 0.992) / 4, tv); } ix.push(o, o + 1, o + 2, o, o + 2, o + 3); };
    quad(0.84, 0.2, 1.5, 0.035, 0.11, 0.735); quad(1.54, 0.03, 1.82, 0.03, 0.76, 0.99); b('prop', -0.33, 0.0, 0.33, 0.2, 0.8, 0.835, body); solid(R, x, z, f, 0.7, 0.8, 1.85);
  }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2)); g.setIndex(ix); g.computeVertexNormals(); const m = new THREE.Mesh(g, slotMat); m.castShadow = false; R.loose.push(m);
}

// ---- Homes, cinemas, warehouses, garages -------------------------------------------------------------------------------------------------------------------
// A fitted kitchen along the back wall (its face at zb), x0 to x1: cupboards and drawers with handles, a worktop, tiles, an oven under a hob and a hood, a sink with a tap,
// and things left out on the top. col: the doors; top: the worktop.
export function kitchen(R, x0, x1, zb, col, top) {
  const n = Math.max(4, Math.round((x1 - x0) / 0.62)), w = (x1 - x0) / n, zf = zb - 0.6, hob = Math.floor(n * 0.62), sink = Math.floor(n * 0.28), g = 0.004, door = col.clone().multiplyScalar(1.08), inner = col.clone().multiplyScalar(0.55);
  R.box('prop', x0 + 0.02, zf + 0.06, x1 - 0.02, zb, 0, 0.1, BLACK); R.box('prop', x0, zf + 0.02, x1, zb, 0.1, 0.87, inner); R.block(x0, zf - 0.02, x1, zb, 0, 0.92); R.box('prop', x0 - 0.02, zf - 0.03, x1 + 0.02, zb, 0.87, 0.91, top);
  R.box('prop', x0, zb - 0.012, x1, zb, 0.91, 1.46, C(0xf1f0ea)); for (let y = 0.98; y < 1.45; y += 0.08) R.box('prop', x0, zb - 0.0135, x1, zb - 0.012, y, y + 0.004, C(0xb9b6ae)); for (let x = x0 + 0.16; x < x1; x += 0.16) R.box('prop', x, zb - 0.0135, x + 0.004, zb - 0.012, 0.91, 1.46, C(0xb9b6ae));
  const front = (a, b, y0, y1, bar) => { R.box('prop', a + g, zf, b - g, zf + 0.02, y0 + g, y1 - g, door); if (bar === 'h') { const c = (a + b) / 2; R.box('metal', c - 0.1, zf - 0.028, c + 0.1, zf - 0.018, y1 - 0.06, y1 - 0.05, STEEL); for (const u of [-0.09, 0.09]) R.box('metal', c + u - 0.004, zf - 0.02, c + u + 0.004, zf, y1 - 0.059, y1 - 0.051, STEEL); } else { const c = bar === 'l' ? a + 0.05 : b - 0.05; R.box('metal', c - 0.005, zf - 0.028, c + 0.005, zf - 0.018, y1 - 0.26, y1 - 0.08, STEEL); } };
  for (let k = 0; k < n; k++) {
    const a = x0 + k * w, b = a + w;
    if (k === hob) { R.box('metal', a + g, zf - 0.004, b - g, zf + 0.02, 0.12, 0.86, C(0x9aa0a6)); R.box('prop', a + 0.05, zf - 0.008, b - 0.05, zf - 0.003, 0.2, 0.62, BLACK); R.box('metal', a + 0.06, zf - 0.05, b - 0.06, zf - 0.036, 0.665, 0.68, STEEL); R.box('emit', (a + b) / 2 - 0.05, zf - 0.007, (a + b) / 2 + 0.05, zf - 0.004, 0.74, 0.78, C(0x4ad8a0).multiplyScalar(1.4)); for (const u of [-0.2, -0.13, 0.13, 0.2]) R.drum('metal', (a + b) / 2 + u, zf - 0.012, 0.014, 0.75, 0.778, STEEL, false, 10); }
    else if (k % 4 === 1) for (let d = 0; d < 3; d++) front(a, b, 0.11 + d * 0.25, 0.36 + d * 0.25, 'h'); else front(a, b, 0.11, 0.86, k % 2 ? 'l' : 'r');
    if (k === hob) { R.box('metal', a + 0.02, zb - 0.45, b - 0.02, zb, 1.62, 1.7, C(0xb0b5ba)); R.box('metal', (a + b) / 2 - 0.14, zb - 0.28, (a + b) / 2 + 0.14, zb, 1.7, 2.35, C(0xb0b5ba)); R.box('emit', a + 0.1, zb - 0.4, b - 0.1, zb - 0.36, 1.612, 1.622, C(0xfff0d8).multiplyScalar(3)); }
    else { R.box('prop', a, zb - 0.33, b, zb, 1.46, 2.2, inner); R.box('prop', a + g, zb - 0.35, b - g, zb - 0.33, 1.46 + g, 2.2 - g, door); R.box('metal', (k % 2 ? a + 0.05 : b - 0.05) - 0.005, zb - 0.378, (k % 2 ? a + 0.05 : b - 0.05) + 0.005, zb - 0.368, 1.52, 1.68, STEEL); R.box('emit', a + 0.05, zb - 0.3, b - 0.05, zb - 0.28, 1.452, 1.46, C(0xfff0d8).multiplyScalar(2.2)); }
  }
  R.box('metal', x0, zb - 0.02, x1, zb, 2.2, 2.202, STEEL); const hx = x0 + (hob + 0.5) * w; R.box('prop', hx - 0.28, zf + 0.05, hx + 0.28, zb - 0.06, 0.91, 0.916, BLACK); for (const [u, v, r] of [[-0.14, 0.18, 0.09], [0.14, 0.18, 0.07], [-0.14, 0.41, 0.07], [0.14, 0.41, 0.09]]) { R.drum('prop', hx + u, zf + v, r, 0.916, 0.9175, C(0x55585e), false, 24); R.drum('prop', hx + u, zf + v, r - 0.008, 0.9175, 0.918, BLACK, false, 24); }
  const sx = x0 + (sink + 0.5) * w; R.box('metal', sx - 0.27, zf + 0.09, sx + 0.27, zf + 0.45, 0.905, 0.914, STEEL); R.box('prop', sx - 0.23, zf + 0.12, sx + 0.23, zf + 0.42, 0.914, 0.9145, C(0x5a5f64)); R.drum('metal', sx, zf + 0.49, 0.022, 0.91, 0.94, STEEL, false, 14); R.drum('metal', sx, zf + 0.49, 0.012, 0.94, 1.2, STEEL, false, 10); R.box('metal', sx - 0.01, zf + 0.3, sx + 0.01, zf + 0.5, 1.19, 1.21, STEEL); R.drum('metal', sx, zf + 0.31, 0.011, 1.15, 1.2, STEEL, false, 10);
  const put = (nm, x, d, o) => R.put(nm, x, zf + d, Math.PI + (o.turn || 0), { y: 0.912, ...o }); put('brass_pan_01', hx - 0.14, 0.24, { s: 1, turn: 0.4, y: 0.92 }); put('vintage_microwave', x1 - w * 0.9, 0.34, { s: 0.5 }); put('brass_pot_01', hx + 0.14, 0.41, { s: 0.7, y: 0.92 }); put('all_purpose_cleaner', sx + 0.4, 0.5, { s: 0.8 }); put('potted_plant_04', sx - 0.42, 0.5, { s: 0.9 });
  clutter(R, x0 + w * 0.6, zf + 0.3, 0.912, 0, 'fruit'); put('oil_tin', hx + 0.42, 0.48, { s: 1 }); put('wine_burgundy', hx + 0.55, 0.5, {});
}
// A tall two-door fridge, its front at z facing the front of the room.
export function icebox(R, x, z, w = 0.92, h = 1.9) { const c = C(0xc2c7cc); R.box('metal', x - w / 2, z + 0.03, x + w / 2, z + 0.72, 0.03, h, C(0x8a9096), true); for (const s of [-1, 1]) { R.box('metal', x + (s < 0 ? -w / 2 : 0.003), z - 0.03, x + (s < 0 ? -0.003 : w / 2), z + 0.03, 0.05, h, c); R.box('metal', x + s * 0.045 - 0.01, z - 0.075, x + s * 0.045 + 0.01, z - 0.055, 0.7, 1.5, STEEL); } R.box('prop', x - w * 0.36, z - 0.033, x - w * 0.14, z - 0.028, 1.12, 1.42, BLACK); }
const loose = g => g.index ? g.toNonIndexed() : g;                                          // (rounded boxes come without an index already)
// Seats of a cinema, each at [x, y (its floor), z], all facing `f`: a sprung cushion, a high curved back, arms with cup holders.
let seatGeo = null;
export function cinemaSeats(R, list, f, col = C(0x8a1420)) {
  if (!seatGeo) {
    const S = [], F = [], box = (w, h, d, r, x, y, z, rx = 0, to = S) => to.push(loose(new RoundedBoxGeometry(w, h, d, 1, r).rotateX(rx).translate(x, y, z)));
    box(0.56, 0.16, 0.56, 0.06, 0, 0.42, 0.03, -0.06); box(0.56, 0.78, 0.13, 0.06, 0, 0.8, -0.28, -0.16); box(0.42, 0.2, 0.1, 0.045, 0, 1.12, -0.3, -0.12); box(0.44, 0.24, 0.06, 0.028, 0, 0.63, -0.19, -0.1);
    for (const s of [-1, 1]) { box(0.07, 0.07, 0.52, 0.03, s * 0.325, 0.66, 0.02, 0, F); box(0.05, 0.6, 0.4, 0.015, s * 0.325, 0.34, -0.02, 0, F); F.push(loose(new THREE.CylinderGeometry(0.05, 0.042, 0.07, 14, 1, true).translate(s * 0.325, 0.67, 0.27))); }
    seatGeo = [mergeGeoms(S), mergeGeoms(F)];
  }
  const mats = [new THREE.MeshPhysicalMaterial({ color: col, roughness: 0.88, sheen: 1, sheenRoughness: 0.45, sheenColor: col.clone().multiplyScalar(1.6), envMapIntensity: 0.7 }), new THREE.MeshStandardMaterial({ color: 0x141418, roughness: 0.5 })], M = new THREE.Matrix4().makeRotationY(f);
  seatGeo.forEach((g, i) => { const m = new THREE.InstancedMesh(g, mats[i], list.length); list.forEach(([x, y, z], k) => { M.setPosition(R.ox + x, R.oy + y, R.oz + z); m.setMatrixAt(k, M); }); m.castShadow = m.receiveShadow = true; m.computeBoundingSphere(); R.loose.push(m); });
}
// A bench in a booth, w wide, for someone facing f: a padded seat and a tall back sewn in upright channels, piped along the top.
let boothMat = null;
export function booth(R, x, z, f, w, col) {
  if (!boothMat) boothMat = new Map(); const key = col.getHex(); if (!boothMat.has(key)) boothMat.set(key, new THREE.MeshPhysicalMaterial({ color: col, roughness: 0.38, clearcoat: 0.25, clearcoatRoughness: 0.5, envMapIntensity: 0.8 }));
  const S = [], n = Math.round(w / 0.16), cw = w / n; S.push(new RoundedBoxGeometry(w, 0.15, 0.52, 3, 0.055).translate(0, 0.4, 0.02)); for (let k = 0; k < n; k++) S.push(new THREE.CapsuleGeometry(cw * 0.52, 0.58, 4, 10).scale(1, 1, 0.75).rotateX(-0.1).translate(-w / 2 + (k + 0.5) * cw, 0.83, -0.22).toNonIndexed()); S.push(new THREE.CapsuleGeometry(0.035, w - 0.07, 4, 10).rotateZ(Math.PI / 2).translate(0, 1.2, -0.27).toNonIndexed());
  const m = new THREE.Mesh(mergeGeoms(S), boothMat.get(key)); m.castShadow = true; m.position.set(R.ox + x, R.oy + R.lift, R.oz + z); m.rotation.y = f; R.loose.push(m);
  const b = (k, u0, w0, u1, w1, y0, y1, c) => { const [ax, az] = at(x, z, f, u0, w0), [bx, bz] = at(x, z, f, u1, w1); R.box(k, Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz), y0, y1, c); }; b('prop', -w / 2, -0.33, w / 2, -0.26, 0, 1.2, BLACK); b('prop', -w / 2 + 0.02, -0.3, w / 2 - 0.02, 0.22, 0, 0.34, C(0x1c1c1f)); b('metal', -w / 2 + 0.01, 0.22, w / 2 - 0.01, 0.23, 0.05, 0.1, STEEL); solid(R, x, z, f, w, 0.6, 1.1);
}
// Lit lettering on a panel, w by h metres, its middle at (x, z) and its foot at y, facing (fx, fz): what a place is called. serif: for the smart ones.
export function sign(R, words, x, y, z, w, h, fx, fz, { fg = '#ffe2a0', bg = '#121214', serif = false, k = 1.5 } = {}) {
  const cv = document.createElement('canvas'), H = 160; cv.height = H; cv.width = Math.min(2048, Math.round(H * w / h)); const W = cv.width, g = cv.getContext('2d'); g.fillStyle = bg; g.fillRect(0, 0, W, H);
  g.fillStyle = fg; g.textAlign = 'center'; g.textBaseline = 'middle'; let s = H * 0.66; const face = () => { g.font = serif ? `600 ${s}px Georgia, 'Times New Roman', serif` : `800 ${s}px 'Barlow Condensed', Barlow, sans-serif`; if ('letterSpacing' in g) g.letterSpacing = `${s * (serif ? 0.16 : 0.08)}px`; }; face(); while (g.measureText(words).width > W * 0.92 && s > 12) { s -= 4; face(); }
  g.shadowColor = fg; g.shadowBlur = 16; g.globalAlpha = 0.7; g.fillText(words, W / 2, H * 0.53); g.shadowBlur = 0; g.globalAlpha = 1; g.fillText(words, W / 2, H * 0.53);
  const t = new THREE.CanvasTexture(cv); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshStandardMaterial({ map: t, emissiveMap: t, emissive: 0xffffff, emissiveIntensity: k, roughness: 0.4, envMapIntensity: 0.6 }));
  m.position.set(R.ox + x + fx * 0.012, R.oy + R.lift + y + h / 2, R.oz + z + fz * 0.012); m.rotation.y = Math.atan2(fx, fz); R.loose.push(m); return m;
}
// Cartons: each [x, y (its foot), z, w, h, d, turn]: brown card, taped along the top, with labels and arrows (one picture for every side of every box).
let cartonMat = null;
export function cartons(R, list) {
  if (!list.length) return;
  if (!cartonMat) {
    const cv = document.createElement('canvas'); cv.width = cv.height = 256; const g = cv.getContext('2d'); g.fillStyle = '#b98d5e'; g.fillRect(0, 0, 256, 256); for (let i = 0; i < 700; i++) { g.fillStyle = `rgba(${i % 2 ? '70,45,20' : '235,205,160'},${0.03 + 0.05 * pick(i, 1)})`; g.fillRect(0, pick(i, 2) * 256, 256, 1 + pick(i, 3) * 2); }
    g.fillStyle = 'rgba(90,60,30,.5)'; for (const q of [0, 253]) { g.fillRect(q, 0, 3, 256); g.fillRect(0, q, 256, 3); } g.fillStyle = 'rgba(225,200,150,.75)'; g.fillRect(108, 0, 40, 70); g.fillStyle = '#efece4'; g.fillRect(150, 150, 82, 62); g.fillStyle = '#222'; for (let k = 0; k < 18; k++) g.fillRect(158 + k * 3.8, 158, 1 + (k * 7 % 3), 26); g.fillRect(158, 190, 50, 4); g.fillRect(158, 198, 34, 4);
    g.strokeStyle = g.fillStyle = 'rgba(50,30,15,.8)'; g.lineWidth = 6; for (const x of [44, 84]) { g.beginPath(); g.moveTo(x, 214); g.lineTo(x, 170); g.stroke(); g.beginPath(); g.moveTo(x - 13, 176); g.lineTo(x, 156); g.lineTo(x + 13, 176); g.fill(); } g.fillRect(28, 220, 72, 4);
    const t = new THREE.CanvasTexture(cv); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; cartonMat = new THREE.MeshStandardMaterial({ map: t, roughness: 0.9, envMapIntensity: 0.5 });
  }
  const m = new THREE.InstancedMesh(new THREE.BoxGeometry(1, 1, 1).translate(0, 0.5, 0), cartonMat, list.length), M = new THREE.Matrix4(), q = new THREE.Quaternion(), up = new THREE.Vector3(0, 1, 0), v = new THREE.Vector3(), s = new THREE.Vector3(), c = new THREE.Color();
  list.forEach(([x, y, z, w, h, d, t = 0], i) => { q.setFromAxisAngle(up, t); m.setMatrixAt(i, M.compose(v.set(R.ox + x, R.oy + R.lift + y, R.oz + z), q, s.set(w, h, d))); const k = 0.82 + 0.3 * pick(x, z, i); m.setColorAt(i, c.setRGB(k, k * (0.96 + 0.05 * pick(z, x, i)), k * 0.96)); }); m.castShadow = m.receiveShadow = true; m.computeBoundingSphere(); R.loose.push(m);
}
// A wooden pallet at (x, z), y up, 1.2 by 1.0, and the cartons on it (added to `list`), n layers of them.
export function pallet(R, x, z, y, n, list, col = C(0xc9a878)) {
  for (let k = 0; k < 5; k++) R.box('wood', x - 0.6, z - 0.5 + k * 0.22, x + 0.6, z - 0.38 + k * 0.22, y + 0.11, y + 0.135, col); for (const u of [-0.55, 0, 0.55]) R.box('wood', x + u - 0.05, z - 0.5, x + u + 0.05, z + 0.5, y, y + 0.11, col);
  const nx = 2 + (pick(x, z, 1) < 0.5 ? 1 : 0), nz = 2, h = 0.3 + 0.12 * pick(x, z + y, 2); for (let l = 0; l < n; l++) for (let i = 0; i < nx; i++) for (let j = 0; j < nz; j++) { if (l === n - 1 && pick(x + i, z + j, y + l) < 0.22) continue; list.push([x - 0.56 + (i + 0.5) * 1.12 / nx, y + 0.135 + l * h, z - 0.46 + (j + 0.5) * 0.92 / nz, 1.12 / nx - 0.015, h - 0.004, 0.92 / nz - 0.015, pick(x + i, z + j, l) < 0.5 ? 0 : Math.PI]); }
}
// A real car (one of the traffic's) standing in a room, its wheels at y, pointing f. main.js gives the way to make one (roomCars.make); without it, nothing.
export const roomCars = { make: null };
export function parked(R, x, z, y, f, model, col) { const m = roomCars.make && roomCars.make(model, col); if (!m) return false; m.position.set(R.ox + x, R.oy + R.lift + y, R.oz + z); m.rotation.y = f; m.traverse(o => { if (o.name === 'cockpit') o.visible = false; }); R.loose.push(m); return true; }
