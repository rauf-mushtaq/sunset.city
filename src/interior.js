// Inside a building. A shop, a bank or a museum is a room built when you walk in (rooms.js has the plans) and put high above the city, straight over the
// door you went in by. The camera then sees only camera layer 1: the room, you, the people in it, and the sparks of a shot; everything outside is on
// layer 0 and is not drawn at all (so a room costs less than the street). The room has its own lights and its own reflections, and walls, furniture,
// the floor, and the bullets all work from the room's own list of boxes, never the city's. The streets round the door go on being simulated, so the police
// really do arrive outside it.
import * as THREE from 'three';
import { scanSet, scanTex, SCANS } from './scans.js';
import { scanProp } from './props.js';
import { GB, circlePoly, mergeGeoms } from './geom.js';
import { clamp, mulberry32 } from './util.js';
import { attachSSR } from './ssr.js';
import { attachMirror } from './mirror.js';
import { roomEnv, viewMaterial, WindowSun } from './roomlight.js';
import { SIZE, placeKit, restKit } from './furniture.js';
import { posters, plant as pottedPlant } from './fittings.js';
import { softLight } from './softshadow.js';
import { CONTACT } from './walker.js';

export const STAGE_Y = 1800;

// ---- Pixels for the floors and walls (built from arrays, not drawn on a canvas: a canvas made late can fail on an iPad) ----------------------------------------
function dataTex(S, fn) {
  const d = new Uint8Array(S * S * 4);
  for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) { const c = fn(x / S, y / S, x, y), o = (y * S + x) * 4; d[o] = c[0]; d[o + 1] = c[1]; d[o + 2] = c[2]; d[o + 3] = 255; }
  const t = new THREE.DataTexture(d, S, S, THREE.RGBAFormat); t.colorSpace = THREE.SRGBColorSpace; t.wrapS = t.wrapT = THREE.RepeatWrapping;
  t.magFilter = THREE.LinearFilter; t.minFilter = THREE.LinearMipmapLinearFilter; t.generateMipmaps = true; t.anisotropy = 4; t.needsUpdate = true; return t;
}
const hash = (x, y) => { const h = Math.sin(x * 127.1 + y * 311.7) * 43758.5453; return h - Math.floor(h); };
const noise = (x, y, f) => { const xi = Math.floor(x * f), yi = Math.floor(y * f), xf = x * f - xi, yf = y * f - yi, u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf); return (hash(xi, yi) * (1 - u) + hash(xi + 1, yi) * u) * (1 - v) + (hash(xi, yi + 1) * (1 - u) + hash(xi + 1, yi + 1) * u) * v; };
// Surfaces with depth: a colour, a normal map (worked out from a height field, so tile joints, brick mortar and wood grain catch the light) and a roughness
// map (joints duller than the faces). fn(u, v, x, y) returns [r, g, b, height 0..1, roughness 0..1]. Made the first time a room needs them.
function surfaceTex(S, fn, bump = 2.5) {
  const col = new Uint8Array(S * S * 4), nrm = new Uint8Array(S * S * 4), rgh = new Uint8Array(S * S * 4), h = new Float32Array(S * S);
  for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) {
    const c = fn(x / S, y / S, x, y), o = (y * S + x) * 4; col[o] = c[0]; col[o + 1] = c[1]; col[o + 2] = c[2]; col[o + 3] = 255; h[y * S + x] = c[3] ?? 0.5;
    const r = Math.round((c[4] ?? 0.6) * 255); rgh[o] = r; rgh[o + 1] = r; rgh[o + 2] = r; rgh[o + 3] = 255;
  }
  for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) {
    const hx = h[y * S + ((x + 1) % S)] - h[y * S + ((x - 1 + S) % S)], hy = h[((y + 1) % S) * S + x] - h[((y - 1 + S) % S) * S + x];
    let nx = -hx * bump, ny = -hy * bump, nz = 1; const l = Math.hypot(nx, ny, nz); nx /= l; ny /= l; nz /= l;
    const o = (y * S + x) * 4; nrm[o] = (nx * 0.5 + 0.5) * 255; nrm[o + 1] = (-ny * 0.5 + 0.5) * 255; nrm[o + 2] = (nz * 0.5 + 0.5) * 255; nrm[o + 3] = 255;
  }
  const mk = (d, srgb) => { const t = new THREE.DataTexture(d, S, S, THREE.RGBAFormat); if (srgb) t.colorSpace = THREE.SRGBColorSpace; t.wrapS = t.wrapT = THREE.RepeatWrapping; t.magFilter = THREE.LinearFilter; t.minFilter = THREE.LinearMipmapLinearFilter; t.generateMipmaps = true; t.anisotropy = 8; t.needsUpdate = true; return t; };
  return { map: mk(col, true), normalMap: mk(nrm, false), roughnessMap: mk(rgh, false) };
}
const fbm = (u, v, f) => 0.5 * noise(u, v, f) + 0.25 * noise(u, v, f * 2.03) + 0.125 * noise(u, v, f * 4.1) + 0.125 * noise(u, v, f * 8.3);
export const SURF = {};
const SURFACES = {
  // Vinyl floor tiles (a shop, a petrol station's kiosk): 4 x 4 tiles of a greyish white with a darker one now and then, scuffed, sealed joints.
  vinyl: () => surfaceTex(512, (u, v) => {
    const tu = (u * 4) % 1, tv = (v * 4) % 1, ix = Math.floor(u * 4), iy = Math.floor(v * 4), e = Math.min(tu, 1 - tu, tv, 1 - tv), joint = e < 0.008, alt = hash(ix, iy) > 0.82;
    const tone = (alt ? 0.7 : 0.9) * (0.97 + 0.04 * hash(ix + 7, iy)) * (0.95 + 0.06 * fbm(u, v, 18)), scuff = Math.pow(noise(u * 3 + 0.3, v * 9, 6), 6) * 0.25;
    const g = joint ? 0.55 : tone - scuff; return [g * 236, g * 236, g * 230, joint ? 0.2 : 0.62 + 0.04 * fbm(u, v, 30), joint ? 0.85 : 0.42 + 0.2 * scuff + 0.08 * noise(u, v, 40)];
  }, 3),
  // Polished marble in squares (a bank, a museum): veins of grey through white, pale joints.
  marble: () => surfaceTex(512, (u, v) => {
    const tu = (u * 2) % 1, tv = (v * 2) % 1, e = Math.min(tu, 1 - tu, tv, 1 - tv), joint = e < 0.006, checker = (Math.floor(u * 2) + Math.floor(v * 2)) & 1;
    const w = fbm(u + 3 * checker, v, 3), vein = Math.abs(Math.sin((u * 5 + w * 5 + v * 2.2) * 6.28)), k = (checker ? 0.83 : 0.93) * (1 - 0.3 * Math.pow(1 - vein, 9)) * (0.96 + 0.05 * fbm(u, v, 24));
    const g = joint ? 0.7 : k; return [g * 252, g * 248, g * 240, joint ? 0.3 : 0.55, joint ? 0.5 : 0.08 + 0.05 * noise(u, v, 30)];
  }, 2),
  // Black granite with flecks (a jeweller).
  granite: () => surfaceTex(512, (u, v, x, y) => {
    const tu = (u * 2) % 1, tv = (v * 2) % 1, joint = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.006, f = hash(x, y), fleck = f > 0.985 ? 0.6 : f > 0.94 ? 0.3 : 0.12;
    const g = joint ? 0.3 : fleck + 0.05 * fbm(u, v, 12); return [g * 230, g * 220, g * 215, joint ? 0.3 : 0.55, joint ? 0.6 : 0.1];
  }, 2),
  // Rubber gym flooring: black tiles a metre square, with coloured flecks, the joints between them.
  rubber: () => surfaceTex(512, (u, v, x, y) => {
    const tu = (u * 4) % 1, tv = (v * 4) % 1, joint = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.006, f = hash(x * 1.7, y * 2.3);
    const c = f > 0.965 ? [0.62, 0.62, 0.64] : f > 0.94 ? [0.55, 0.42, 0.12] : f > 0.92 ? [0.18, 0.35, 0.6] : [0.12, 0.12, 0.13];
    const k = 0.9 + 0.12 * fbm(u, v, 16); return [c[0] * 255 * k, c[1] * 255 * k, c[2] * 255 * k, joint ? 0.15 : 0.55 + 0.15 * hash(x, y), joint ? 1 : 0.86];
  }, 4),
  // Grey rubber sports flooring (a health club's gym floor): tiles a metre square, speckled with pale and coloured granules, the joints between them.
  gymfloor: () => surfaceTex(512, (u, v, x, y) => {
    const tu = (u * 4) % 1, tv = (v * 4) % 1, joint = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.005, f = hash(x * 1.7, y * 2.3);
    const c = f > 0.95 ? [0.62, 0.63, 0.65] : f > 0.925 ? [0.2, 0.22, 0.24] : f > 0.915 ? [0.55, 0.45, 0.2] : [0.34, 0.35, 0.37];
    const k = 0.92 + 0.1 * fbm(u, v, 14); return [c[0] * 255 * k, c[1] * 255 * k, c[2] * 255 * k, joint ? 0.15 : 0.55 + 0.12 * hash(x, y), joint ? 1 : 0.82];
  }, 3),
  // Terrazzo (an office lobby): pale polished stone flecked with chips, in big slabs with brass strips between them.
  terrazzo: () => surfaceTex(512, (u, v, x, y) => {
    const tu = (u * 2) % 1, tv = (v * 2) % 1, joint = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.004, f = hash(x * 2.1, y * 1.7), chip = f > 0.9 ? (f > 0.97 ? 0.45 : f > 0.94 ? 0.62 : 0.78) : 0;
    const g = (chip || 0.9 + 0.04 * fbm(u, v, 9)); return joint ? [176, 146, 92, 0.6, 0.3] : [g * 238, g * 234, g * 226, 0.55, 0.1 + 0.05 * noise(u, v, 30)];
  }, 1.5),
  // Carpet (a cinema, a hotel corridor): a dark red pile with a pattern of small diamonds.
  carpet: () => surfaceTex(256, (u, v, x, y) => {
    const du = Math.abs(((u * 8) % 1) - 0.5), dv = Math.abs(((v * 8) % 1) - 0.5), dia = du + dv < 0.18 ? 1 : 0, pile = 0.85 + 0.15 * hash(x, y);
    const c = dia ? [150, 108, 52] : [92, 22, 30]; return [c[0] * pile, c[1] * pile, c[2] * pile, 0.5 + 0.2 * hash(x * 3, y), 0.95];
  }, 1.2),
  // Stone flags (a cathedral's floor): big worn slabs of pale grey-brown stone in courses, the joints dark.
  flags: () => surfaceTex(512, (u, v, x, y) => {
    const rows = 4, r = Math.floor(v * rows), lv = (v * rows) % 1, off = hash(r, 3) * 0.6, lu = (u * 2.5 + off) % 1, c = Math.floor(u * 2.5 + off), joint = lv < 0.012 || lu < 0.008;
    const tone = 0.78 + 0.18 * hash(c, r), wear = 0.94 + 0.08 * fbm(u, v, 6); const g = joint ? 0.35 : tone * wear; return [g * 214, g * 202, g * 182, joint ? 0.1 : 0.5 + 0.08 * fbm(u, v, 20), joint ? 0.9 : 0.6];
  }, 2.5),
  // Ashlar (a cathedral's walls): courses of dressed stone, fine joints.
  ashlar: () => surfaceTex(512, (u, v, x, y) => {
    const rows = 8, r = Math.floor(v * rows), lv = (v * rows) % 1, lu = (u * 3 + (r & 1) * 0.5) % 1, c = Math.floor(u * 3 + (r & 1) * 0.5), joint = lv < 0.03 || lu < 0.012;
    const g = joint ? 0.62 : (0.84 + 0.12 * hash(c, r)) * (0.95 + 0.07 * fbm(u, v, 16)); return [g * 226, g * 214, g * 192, joint ? 0.1 : 0.55, 0.85];
  }, 2.5),
  // Polished concrete (a warehouse, a loft): grey, mottled, with saw cuts and a few stains.
  slab: () => surfaceTex(512, (u, v, x, y) => {
    const tu = (u * 2) % 1, tv = (v * 2) % 1, cut = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.003, m = fbm(u * 0.8, v * 0.8, 5), st = Math.pow(fbm(u + 7, v, 3), 3) * 0.25;
    const g = (0.62 + 0.18 * m) * (1 - st); return [g * 200, g * 198, g * 194, cut ? 0.1 : 0.55, cut ? 0.9 : 0.35 + 0.2 * m];
  }, 1.5),
  // Large polished porcelain tiles in dark grey, a fine joint between them (a car showroom: the cars stand out on it, and it mirrors them).
  showroom: () => surfaceTex(512, (u, v, x, y) => {
    const tu = (u * 2) % 1, tv = (v * 2) % 1, joint = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.0035, t = Math.floor(u * 2) + Math.floor(v * 2) * 2, m = fbm(u * 1.3 + t, v * 1.3, 4);
    const g = joint ? 0.16 : (0.3 + 0.05 * m) * (0.97 + 0.06 * hash(t, 3)); return [g * 196, g * 199, g * 204, joint ? 0.12 : 0.55, joint ? 0.85 : 0.1 + 0.08 * m];
  }, 2.4),
  // Oak boards (a museum's galleries).
  oak: () => surfaceTex(512, (u, v) => {
    const plank = Math.floor(u * 8), local = (u * 8) % 1, off = hash(plank, 1), lv = (v + off) % 1, row = Math.floor((v + off) * 2), end = (lv * 2) % 1 < 0.006;
    const tone = 0.78 + 0.22 * hash(plank, row), grain = 0.86 + 0.14 * Math.sin((local * 9 + fbm(u * 0.4, v * 3, 5) * 6) * 3.1), gap = local < 0.012 || end;
    const g = tone * grain * (gap ? 0.45 : 1); return [160 * g, 112 * g, 70 * g, gap ? 0.1 : 0.55 + 0.05 * grain, gap ? 0.8 : 0.32];
  }, 3),
  // Plaster: painted, faintly uneven.
  plaster: () => surfaceTex(256, (u, v) => { const n = fbm(u, v, 9), g = 0.94 + 0.05 * n; return [g * 246, g * 240, g * 230, n, 0.88]; }, 1.2),
  // Painted brick (a gym): stretcher bond, the mortar recessed.
  brick: () => surfaceTex(512, (u, v) => {
    const rows = 16, cols = 6, r = Math.floor(v * rows), lv = (v * rows) % 1, lu = (u * cols + (r & 1) * 0.5) % 1, c = Math.floor(u * cols + (r & 1) * 0.5);
    const mortar = lv < 0.09 || lu < 0.025, face = 0.93 + 0.06 * hash(c, r) + 0.05 * fbm(u, v, 20), round = Math.min(1, Math.min(lv - 0.09, 1 - lv, lu - 0.025, 1 - lu) * 18);
    const g = mortar ? 0.8 : face; return [g * 238, g * 234, g * 226, mortar ? 0.0 : 0.45 + 0.4 * Math.max(0, round) + 0.08 * noise(u, v, 60), mortar ? 0.95 : 0.8];
  }, 3.5),
  // A suspended ceiling: tiles of 0.57 m with a grid between them and the pits of acoustic board.
  ceiling: () => surfaceTex(512, (u, v, x, y) => {
    const tu = (u * 7) % 1, tv = (v * 7) % 1, e = Math.min(tu, 1 - tu, tv, 1 - tv), grid = e < 0.018, pit = hash(x, y) > 0.97;
    const g = grid ? 1 : 0.95 - (e < 0.03 ? 0.12 : 0) - (pit ? 0.06 : 0) + 0.02 * noise(u, v, 40); return [g * 244, g * 243, g * 238, grid ? 0.5 : 0.5 - (pit ? 0.06 : 0) + Math.min(0, e - 0.035) * 3, grid ? 0.45 : 0.95];
  }, 0.6),
  // Bare concrete overhead (the gym's high ceiling, painted dark).
  concrete: () => surfaceTex(256, (u, v) => { const n = fbm(u, v, 7), g = 0.85 + 0.15 * n; return [g * 200, g * 200, g * 198, n, 0.9]; }, 1.5),
  // A police station's floor: concrete painted grey-green and sealed, worn paler where people walk, scuffed black by shoes, a saw cut every two metres.
  epoxy: () => surfaceTex(512, (u, v, x, y) => {
    const tu = (u * 2) % 1, tv = (v * 2) % 1, cut = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.004, wear = Math.pow(fbm(u * 0.6, v * 0.6, 3), 2) * 0.35, scuff = Math.pow(noise(u * 2 + 0.7, v * 7, 9), 8) * 0.5, spot = hash(x, y) > 0.995 ? 0.12 : 0;
    const g = (0.86 + 0.08 * fbm(u, v, 14)) * (1 - scuff * 0.6) - spot; return [(0.5 + wear * 0.4) * 255 * g, (0.56 + wear * 0.35) * 255 * g, (0.53 + wear * 0.3) * 255 * g, cut ? 0.1 : 0.55 + 0.05 * fbm(u, v, 30), cut ? 0.9 : 0.35 + wear * 0.5 + scuff * 0.3];
  }, 2),
  // Painted concrete blocks (the cells and the corridor): big blocks in a running bond, the joints sunk, the paint thick and a little shiny, chipped here and there.
  block: () => surfaceTex(512, (u, v, x, y) => {
    const rows = 12, cols = 4, r = Math.floor(v * rows), lv = (v * rows) % 1, lu = (u * cols + (r & 1) * 0.5) % 1, c = Math.floor(u * cols + (r & 1) * 0.5);
    const joint = lv < 0.05 || lu < 0.022, pits = hash(x * 3.1, y * 1.7) > 0.985 ? 0.25 : 0, round = Math.min(1, Math.min(lv - 0.05, 1 - lv, lu - 0.022, 1 - lu) * 25), chip = Math.pow(noise(u * 5 + c, v * 5, 11), 9) > 0.35 ? 0.1 : 0;
    const g = (joint ? 0.86 : 0.95 + 0.04 * hash(c, r)) - chip; return [g * 240, g * 238, g * 230, joint ? 0.05 : 0.5 + 0.35 * Math.max(0, round) - pits + 0.05 * fbm(u, v, 40), joint ? 0.7 : 0.55 + pits];
  }, 3),
};
// Each surface is drawn here, then the photo-scan of the real material takes its place when it has loaded (scans.js; those with one), at its real size:
// how many metres one copy of the scan covers (tools/scans/textures.py).
const SURF_M = { vinyl: 1.8, terrazzo: 2, checker: 3, marble: 1.5, granite: 2.3, showroom: 2.3, rubber: 1.6, gymfloor: 1.6, flags: 4, slab: 2, epoxy: 4, oak: 1.2, parquet: 3.4, laminate: 1.7, plaster: 2, ashlar: 2.4, brick: 2, concrete: 2.71, woodgrain: 1.2 };
const LIKE = { checker: 'vinyl', parquet: 'oak', laminate: 'oak', woodgrain: 'oak' };          // (drawn as, until its scan comes)
export function surface(name) {
  if (SURF[name]) return SURF[name];
  const S = SURFACES[LIKE[name] || name](); if (!SURF_M[name]) return (SURF[name] = S);
  SURF[name] = scanSet(S, 'in_' + name); for (const t of [S.map, S.normalMap, S.roughnessMap]) t.anisotropy = 8; return SURF[name];
}
// A surface laid on something whose texture coordinates run one unit to every m metres.
function lay(name, m) { const S = surface(name), k = SCANS.on && SURF_M[name] ? m / SURF_M[name] : 1; for (const t of [S.map, S.normalMap, S.roughnessMap]) t.repeat.set(k, k); return S; }
// Which surfaces a kind of place has: [floor, walls, ceiling], and how the floor shines.
// (clearcoat: how much the floor shines, as the real thing does: a lacquered showroom or a polished stone banking hall a good deal, a shop's vinyl or an
// oiled oak floor only a little, a warehouse's concrete hardly at all; cr: how blurred its reflections are; mir: how much of a mirror it is, mirror.js)
const LOOK = {
  petrol: ['vinyl', 'plaster', 'ceiling', { mir: 0.5, clearcoat: 0.12, cr: 0.35, rough: 1 }], shop: ['vinyl', 'plaster', 'ceiling', { mir: 0.5, clearcoat: 0.12, cr: 0.35, rough: 1 }],
  jeweller: ['granite', 'plaster', 'plaster', { mir: 0.85, clearcoat: 0.38, cr: 0.22, rough: 1 }], bank: ['marble', 'ashlar', 'plaster', { mir: 0.85, clearcoat: 0.4, cr: 0.22, rough: 1, glow: 0.25 }],
  museum: ['parquet', 'plaster', 'plaster', { mir: 0.22, clearcoat: 0.15, cr: 0.4, rough: 0.9 }], gym: ['gymfloor', 'plaster', 'concrete', { glow: 0.06, clearcoat: 0.05, cr: 0.5, rough: 1 }],
  police: ['epoxy', 'block', 'concrete', { glow: 0.06, mir: 0.45, clearcoat: 0.22, cr: 0.3, rough: 0.9 }],
  liquor: ['vinyl', 'plaster', 'ceiling', { mir: 0.5, clearcoat: 0.12, cr: 0.35, rough: 1 }], electronics: ['terrazzo', 'plaster', 'ceiling', { mir: 0.45, clearcoat: 0.25, cr: 0.3, rough: 0.8 }],
  exchange: ['terrazzo', 'plaster', 'ceiling', { mir: 0.8, clearcoat: 0.35, cr: 0.25, rough: 1 }], clothes: ['laminate', 'plaster', 'ceiling', { mir: 0.22, clearcoat: 0.15, cr: 0.4, rough: 0.9 }], guns: ['epoxy', 'block', 'ceiling', { mir: 0.45, clearcoat: 0.2, cr: 0.35, rough: 0.9 }], gallery: ['laminate', 'plaster', 'ceiling', { mir: 0.22, clearcoat: 0.15, cr: 0.4, rough: 0.9 }],
  // The buildings you can walk into to look round (rooms-visit.js).
  // (glow: the light a white ceiling gets back from a bright room, which the room's few lamps, all below it, do not give it)
  office: ['terrazzo', 'plaster', 'ceiling', { mir: 0.8, clearcoat: 0.35, cr: 0.25, rough: 1, glow: 0.45 }], flats: ['oak', 'plaster', 'plaster', { mir: 0.22, clearcoat: 0.15, cr: 0.4, rough: 0.85, glow: 0.4 }],
  home: ['oak', 'plaster', 'plaster', { mir: 0.22, clearcoat: 0.15, cr: 0.4, rough: 0.85, glow: 0.38 }], store: ['vinyl', 'plaster', 'ceiling', { mir: 0.5, clearcoat: 0.15, cr: 0.35, rough: 0.95, glow: 0.42 }],
  hotel: ['marble', 'plaster', 'plaster', { mir: 0.85, clearcoat: 0.4, cr: 0.22, rough: 1, glow: 0.32 }], cinema: ['carpet', 'plaster', 'concrete', { glow: 0.06, clearcoat: 0, rough: 1 }],
  church: ['flags', 'ashlar', 'ashlar', { clearcoat: 0.04, cr: 0.5, rough: 0.95, glow: 0.22 }], warehouse: ['slab', 'block', 'concrete', { clearcoat: 0.06, cr: 0.5, rough: 0.95, glow: 0.15 }],
  dealer: ['showroom', 'plaster', 'ceiling', { mir: 1, clearcoat: 0.65, cr: 0.12, rough: 0.9, glow: 0.5 }],
  // The small businesses along the streets (rooms-shops.js).
  diner: ['checker', 'plaster', 'ceiling', { mir: 0.5, clearcoat: 0.3, cr: 0.25, rough: 0.8, glow: 0.38 }], cafe: ['oak', 'brick', 'plaster', { mir: 0.22, clearcoat: 0.18, cr: 0.4, rough: 0.85, glow: 0.3 }],
  laundry: ['vinyl', 'plaster', 'ceiling', { mir: 0.5, clearcoat: 0.2, cr: 0.3, rough: 0.9, glow: 0.45 }], bowling: ['carpet', 'block', 'concrete', { clearcoat: 0, rough: 1, glow: 0.05 }],
  garage: ['epoxy', 'block', 'concrete', { mir: 0.45, clearcoat: 0.25, cr: 0.35, rough: 0.8, glow: 0.2 }], motel: ['carpet', 'plaster', 'ceiling', { clearcoat: 0, rough: 1, glow: 0.3 }],
};
export const TEX = {};
// Shading that light gives a real room and a few lamps do not (no shader works it out from the room itself): the floor darker towards the walls, the walls
// darker towards the floor and the ceiling, and darker still into the corners. From where each point is in the room's box (u: the box, set each room).
function roomAO(mat, u) {
  const prev = mat.onBeforeCompile, prevKey = mat.customProgramCacheKey;
  mat.onBeforeCompile = (sh, r) => {
    if (prev) prev.call(mat, sh, r);
    Object.assign(sh.uniforms, u);
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vAoW;').replace('#include <project_vertex>', '#include <project_vertex>\nvAoW = (modelMatrix * vec4(transformed, 1.0)).xyz;');
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>
varying vec3 vAoW; uniform vec4 uAoBox; uniform vec2 uAoY;
float roomAO(vec3 p) {
  if (uAoY.y <= uAoY.x) return 1.0;
  float dx = max(min(p.x - uAoBox.x, uAoBox.y - p.x), 0.0), dz = max(min(p.z - uAoBox.z, uAoBox.w - p.z), 0.0);
  float e = min(dx, dz), h = max(p.y - uAoY.x, 0.0), t = max(uAoY.y - p.y, 0.0);
  float a = mix(0.5, 1.0, smoothstep(0.0, 1.3, length(vec2(h, e))));
  a *= mix(0.72, 1.0, smoothstep(0.0, 0.9, length(vec2(t, e))));
  a *= mix(0.7, 1.0, smoothstep(0.0, 1.0, length(vec2(dx, dz))));
  return a;
}`).replace('#include <map_fragment>', '#include <map_fragment>\nfloat aoK = roomAO(vAoW);').replace('#include <opaque_fragment>', 'outgoingLight *= aoK;\n#include <opaque_fragment>');
  };
  mat.customProgramCacheKey = () => (prevKey ? prevKey.call(mat) : '') + '|roomAO';
  mat.needsUpdate = true;
}
function makeTextures() {
  if (TEX.marble) return;
  // Polished stone in squares: veins of grey through white (or black), a pale line between the tiles. One texture is 2 x 2 tiles.
  const stone = (light) => dataTex(128, (u, v) => {
    const tu = (u * 2) % 1, tv = (v * 2) % 1, edge = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.012, checker = (Math.floor(u * 2) + Math.floor(v * 2)) & 1;
    const vein = Math.abs(Math.sin((u * 7 + noise(u, v, 6) * 3.4 + v * 3) * 6.28)), base = (checker ? 0.78 : 0.9) * (light ? 1 : 0.2) + (light ? 0 : (checker ? 0.04 : 0)), k = base * (1 - 0.22 * Math.pow(1 - vein, 7)) * (0.94 + 0.06 * noise(u, v, 30));
    const g = edge ? (light ? 0.6 : 0.5) : k; return [g * 255, g * 252, g * 245];
  });
  TEX.marble = stone(true); TEX.blackstone = stone(false);
  TEX.lino = dataTex(64, (u, v) => { const tu = (u * 4) % 1, tv = (v * 4) % 1, edge = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.03, ch = (Math.floor(u * 4) + Math.floor(v * 4)) & 1, g = edge ? 0.45 : (ch ? 0.86 : 0.72) * (0.96 + 0.04 * noise(u, v, 40)); return [g * 238, g * 240, g * 236]; });
  TEX.wood = dataTex(128, (u, v) => { const plank = Math.floor(u * 6), local = (u * 6) % 1, tone = 0.82 + 0.18 * hash(plank, 3), grain = 0.9 + 0.1 * noise(u * 0.3 + plank, v, 40), gap = local < 0.02 ? 0.4 : 1, g = tone * grain * gap; return [150 * g, 106 * g, 68 * g]; });
  TEX.carpet = dataTex(64, (u, v, x, y) => { const g = 0.82 + 0.18 * hash(x, y) + 0.08 * noise(u, v, 8); return [86 * g, 40 * g, 48 * g]; });
  TEX.plaster = dataTex(64, (u, v) => { const g = 0.92 + 0.08 * noise(u, v, 12) + 0.04 * noise(u, v, 40); return [g * 244, g * 238, g * 228]; });
  // A suspended ceiling: tiles of 0.57 m with a dark grid between them and a little speckle (one texture covers 4 m).
  TEX.ceil = dataTex(128, (u, v) => { const tu = (u * 7) % 1, tv = (v * 7) % 1, grid = Math.min(tu, 1 - tu, tv, 1 - tv) < 0.024, g = grid ? 0.5 : 0.93 + 0.05 * noise(u, v, 50) + 0.03 * noise(u, v, 9); return [g * 238, g * 236, g * 230]; });
  // Books on a shelf: rows of spines in many colours, each row a little different (4 rows to a copy, 1.6 m along).
  TEX.books = dataTex(256, (u, v, x, y) => {
    const row = Math.floor(v * 4), lv = (v * 4) % 1, w = [0.07, 0.05, 0.09, 0.06][row], col = Math.floor(u / w), lu = (u / w) % 1, hgt = 0.55 + 0.35 * hash(col, row * 7);
    const pal = [[210, 58, 58], [232, 192, 48], [58, 120, 210], [58, 168, 96], [240, 240, 236], [226, 122, 48], [138, 74, 194], [40, 40, 44], [200, 160, 110]], c = pal[Math.floor(hash(col * 3.1, row) * pal.length)];
    if (lv < 0.06) return [150, 156, 162];                                                       // the shelf's edge
    if (lv > 0.06 + hgt * 0.94 || lu < 0.06 || lu > 0.94) return [36, 34, 32];                   // the dark gap behind and between
    const band = lv > 0.35 && lv < 0.55 ? 1.25 : 1, sh = 0.8 + 0.25 * Math.sin(lu * 3.1);
    return [Math.min(255, c[0] * band * sh), Math.min(255, c[1] * band * sh), Math.min(255, c[2] * band * sh)];
  });
  // Goods on a supermarket shelf: on each shelf a run of one product (boxes, bottles, tins or packets), faced up in rows, each with its label; white
  // shelves with a price strip along the edge (4 shelves to a copy, 1.6 m along).
  TEX.goods = dataTex(256, (u, v, x, y) => {
    const row = Math.floor(v * 4), lv = (v * 4) % 1, kind = row % 4, run = Math.floor(u * 3), prod = Math.floor(hash(run * 3.7, row * 1.3) * 9);
    const pal = [[210, 58, 58], [232, 192, 48], [58, 120, 210], [58, 168, 96], [240, 240, 236], [226, 122, 48], [138, 74, 194], [40, 40, 44], [200, 160, 110]], c = pal[prod];
    if (lv < 0.07) return lv < 0.035 ? [235, 236, 238] : [252, 214, 60];                        // the shelf, and its price strip
    const w = [0.045, 0.028, 0.034, 0.05][kind], lu = (u / w) % 1, top = [0.82, 0.88, 0.5, 0.7][kind];
    if (lv > 0.07 + top * 0.9) return [212, 214, 216];                                          // the white back of the shelf above the goods
    if (lu < 0.05 || lu > 0.95) return [c[0] * 0.45, c[1] * 0.45, c[2] * 0.45];                    // between one and the next
    const hh = (lv - 0.07) / (top * 0.9);
    if (kind === 1 && hh > 0.78) { if (lu < 0.3 || lu > 0.7) return [212, 214, 216]; return [40, 40, 44]; }      // bottles: a neck and a cap
    if (kind === 2 && (hh < 0.08 || hh > 0.92)) return [180, 184, 188];                          // tins: the rims
    const label = hh > 0.32 && hh < 0.64, sh = 0.82 + 0.22 * Math.sin(lu * 3.1);
    if (label) return [Math.min(255, 245 * sh), Math.min(255, 242 * sh), Math.min(255, 232 * sh)].map((q, i) => q * (0.9 + 0.1 * (i === 0 ? c[0] / 255 : i === 1 ? c[1] / 255 : c[2] / 255)));
    return [c[0] * sh, c[1] * sh, c[2] * sh];
  });
  // A frame of a film (the cinema's screen, the televisions): a sunset over a city skyline, two figures.
  TEX.film = dataTex(256, (u, v0) => {
    const v = 1 - v0;                                                                            // (a data texture's first row is the bottom of the picture)
    const sky = [[255, 170, 90], [240, 110, 90], [120, 70, 130], [40, 40, 90]], t = v, i = Math.min(2, Math.floor(t * 3)), f = t * 3 - i, c = sky[i].map((a, k) => a + (sky[i + 1][k] - a) * f);
    const sun = Math.hypot(u - 0.62, (v - 0.32) * 1.6); if (sun < 0.09) return [255, 236, 190];
    const bld = 0.18 + 0.32 * Math.abs(Math.sin(Math.floor(u * 22) * 12.9898)) * (Math.floor(u * 22) % 3 ? 1 : 0.6); if (1 - v < bld) { const win = ((u * 160) % 1 < 0.4 && ((1 - v) * 90) % 1 < 0.5 && hash(Math.floor(u * 160), Math.floor(v * 90)) > 0.6); return win ? [255, 210, 130] : [26, 22, 34]; }
    if (Math.abs(u - 0.3) < 0.02 && v > 0.5 && v < 0.78 || Math.abs(u - 0.35) < 0.018 && v > 0.53 && v < 0.78) return [20, 16, 24];
    return c;
  });
  // Artificial turf (a sled track): green blades, darker and lighter, in stripes a metre wide.
  TEX.turf = dataTex(128, (u, v, x, y) => { const blade = hash(x * 3.1, y * 1.3), stripe = Math.floor(u * 2) & 1, g = (0.78 + 0.3 * blade) * (stripe ? 0.92 : 1.04) * (0.94 + 0.08 * noise(u, v, 12)); return [58 * g, 118 * g, 52 * g]; });
  TEX.concrete = dataTex(64, (u, v) => { const g = 0.72 + 0.2 * noise(u, v, 10) + 0.08 * noise(u, v, 50); return [g * 200, g * 200, g * 196]; });
  // Pictures for the walls of a gallery: a few soft shapes in a few colours.
  for (let k = 0; k < 4; k++) TEX['art' + k] = dataTex(64, (u, v) => {
    const pal = [[[30, 60, 110], [230, 180, 70], [190, 70, 50]], [[20, 80, 60], [230, 220, 180], [200, 120, 40]], [[70, 30, 90], [240, 140, 160], [250, 230, 120]], [[40, 40, 44], [220, 90, 60], [240, 240, 235]]][k];
    const a = noise(u + k, v, 3), b = noise(v, u + 2 * k, 5), c = a > 0.55 ? pal[1] : b > 0.5 ? pal[2] : pal[0], s = 0.82 + 0.3 * noise(u, v, 20);
    const edge = Math.min(u, 1 - u, v, 1 - v) < 0.06; return edge ? [70, 46, 20] : [c[0] * s, c[1] * s, c[2] * s];
  });
  for (const t of Object.values(TEX)) t.repeat.set(1, 1);
}

// ---- Scanned furniture (rooms-visit.js puts the scanned sofas and chairs in R.scanned): one instanced mesh of each in the room, each piece turned to
// face its way, a sofa stretched to its width, and tinted a little towards the colour the room asked for.
const SCAN_FIT = {};
function scanFurniture(R) {
  const m4 = new THREE.Matrix4(), q = new THREE.Quaternion(), up = new THREE.Vector3(0, 1, 0), p = new THREE.Vector3(), s = new THREE.Vector3(), c = new THREE.Color();
  for (const [name, list] of Object.entries(R.scanned)) {
    if (!list.length) continue; const F = SCAN_FIT[name] || (SCAN_FIT[name] = scanProp(name, true)); if (!F) continue;
    const im = new THREE.InstancedMesh(F.g, F.mat, list.length);
    list.forEach((it, i) => {
      q.setFromAxisAngle(up, it.f); p.set(R.ox + it.x, R.oy + it.y, R.oz + it.z); s.set(it.sx, 1, 1); m4.compose(p, q, s); im.setMatrixAt(i, m4);
      const k = Math.max(it.col.r, it.col.g, it.col.b, 0.01); c.setRGB(0.55 + 0.45 * it.col.r / k, 0.55 + 0.45 * it.col.g / k, 0.55 + 0.45 * it.col.b / k); im.setColorAt(i, c);
    });
    im.castShadow = true; im.receiveShadow = true; im.computeBoundingSphere(); R.loose.push(im);
  }
}

const SHELF = ['goods', 'books', 'drinks', 'wines', 'pharm', 'parts', 'folded'];                      // (what can be on a shelf)
// ---- A room under construction --------------------------------------------------------------------------------------------------------------------------
// Everything is given in the room's own metres: the door is in the middle of the front wall (x = 0, z = 0) and the room runs back along +z.
export const C = h => new THREE.Color(h);
export class Room {
  constructor(kind, ox, oz) {
    this.kind = kind; this.ox = ox; this.oz = oz; this.oy = STAGE_Y;
    this.gb = { floor: new GB(true), wall: new GB(true), ceil: new GB(true), prop: new GB(true), metal: new GB(true), emit: new GB(true), wood: new GB(true), turf: new GB(true), goods: new GB(true), books: new GB(true), drinks: new GB(true), wines: new GB(true), pharm: new GB(true), parts: new GB(true), folded: new GB(true), screen: new GB(true), art: [] };      // (wood: oak boards and timber; turf: artificial grass; goods: packets on shelves; screen: a picture that glows)
    this.boxes = []; this.circs = []; this.scanned = {}; this.kit = {}; this.windows = []; this.lamps = []; this.gb.view = new GB(true); this.items = []; this.spots = []; this.cams = []; this.lasers = []; this.loose = []; this.lights = [];
    this.W = 10; this.D = 8; this.H = 3; this.lift = 0;              // (lift: everything boxed or drummed in goes up by this much: furniture on a gallery)
  }
  // Boxes: x0, z0, x1, z1 across the floor, y0..y1 up. `solid` makes it a thing to walk round (and to be shot at).
  box(kind, x0, z0, x1, z1, y0, y1, col, solid = false) {
    y0 += this.lift; y1 += this.lift; if (kind === 'view') { if (x1 - x0 < z1 - z0) { x0 -= 0.012; x1 += 0.012; } else { z0 -= 0.012; z1 += 0.012; } }          // (just proud of the wall it is in)
    const m = Math.min(x1 - x0, z1 - z0, y1 - y0);
    if (BEVEL.has(kind) && m > 0.03) this.gb[kind].bevelBox(this.ox + x0, this.oz + z0, this.ox + x1, this.oz + z1, this.oy + y0, this.oy + y1, Math.min(0.018, m * 0.1), 1.2, col);      // (furniture: soft edges)
    else this.gb[kind].box(this.ox + x0, this.oz + z0, this.ox + x1, this.oz + z1, this.oy + y0, this.oy + y1, 1.2, col);
    if (solid) this.boxes.push({ x0: this.ox + x0, x1: this.ox + x1, z0: this.oz + z0, z1: this.oz + z1, y0: this.oy + y0, y1: this.oy + y1 });
  }
  // A real piece of furniture (furniture.js), its middle at (x, z) and its foot at y, facing f (0: towards the back of the room, +z). o.s: how many times its own size (a number,
  // or [wide, high, deep]); o.fit: [w, h, d] in metres (0: in proportion); o.col: a tint; o.solid: something to walk round. False if there are to be no scans: draw something.
  put(name, x, z, f = 0, o = {}) {
    const S = SIZE[name]; if (!S || !SCANS.on) return false; let s = o.s ?? 1;
    if (o.fit) { const k = o.fit.map((m, i) => m ? m / S[i] : 0), one = Math.min(...k.filter(Boolean)); s = k.map(q => q || one); }
    const [sx, sy, sz] = Array.isArray(s) ? s : [s, s, s], y = (o.y || 0) + this.lift; (this.kit[name] || (this.kit[name] = [])).push({ x: this.ox + x, y: this.oy + y, z: this.oz + z, f, s, col: o.col });
    if (o.solid) {
      const w = S[0] * sx / 2, d = S[2] * sz / 2, c = Math.abs(Math.cos(f)), n = Math.abs(Math.sin(f)), y0 = this.oy + y, y1 = y0 + S[1] * sy;
      if (Math.min(c, n) < 0.1) { const hx = c > n ? w : d, hz = c > n ? d : w; this.boxes.push({ x0: this.ox + x - hx, x1: this.ox + x + hx, z0: this.oz + z - hz, z1: this.oz + z + hz, y0, y1 }); }
      else this.circs.push({ x: this.ox + x, z: this.oz + z, r: Math.min(Math.max(w, d), Math.min(w, d) * 1.3), y0, y1 });
    }
    return true;
  }
  // A lamp the air glows round: cone: the cosine of half the angle it shines down in (-1: all round).
  glow(x, y, z, col, reach = 3, cone = -1) { this.lamps.push({ x: this.ox + x, y: this.oy + this.lift + y, z: this.oz + z, c: col, reach, cone }); }
  // A box with a different colour on top (a counter with a worktop).
  // (one the height of a counter is joined like one: a dark foot set back, and framed panels along each face)
  slab(kind, x0, z0, x1, z1, y0, y1, col, top, solid = true) {
    const h = y1 - y0, W = x1 - x0, L = z1 - z0, joined = h > 0.7 && h < 1.3 && Math.max(W, L) > 0.8;
    this.box(kind, x0, z0, x1, z1, y0 + (joined ? 0.09 : 0), y1 - 0.05, col, solid); this.box(kind, x0 - 0.04, z0 - 0.04, x1 + 0.04, z1 + 0.04, y1 - 0.05, y1, top); if (!joined) return;
    this.box('prop', x0 + 0.05, z0 + 0.05, x1 - 0.05, z1 - 0.05, y0, y0 + 0.09, C(0x17181b)); const a = y0 + 0.09, b = y1 - 0.05, e = 0.012, w = 0.055, c2 = col.clone().multiplyScalar(1.12);
    const face = (p, q, put) => { const n = Math.max(1, Math.round((q - p) / 0.95)); put(p, q, a, a + 0.07); put(p, q, b - 0.06, b); for (let k = 0; k <= n; k++) { const m = p + (q - p - w) * k / n; put(m, m + w, a + 0.07, b - 0.06); } };
    if (W > 0.5) { face(x0, x1, (p, q, h0, h1) => this.box(kind, p, z0 - e, q, z0 + 0.004, h0, h1, c2)); face(x0, x1, (p, q, h0, h1) => this.box(kind, p, z1 - 0.004, q, z1 + e, h0, h1, c2)); }
    if (L > 0.5) { face(z0, z1, (p, q, h0, h1) => this.box(kind, x0 - e, p, x0 + 0.004, q, h0, h1, c2)); face(z0, z1, (p, q, h0, h1) => this.box(kind, x1 - 0.004, p, x1 + e, q, h0, h1, c2)); }
  }
  floor(x0, z0, x1, z1, col, s = 4) { this.gb.floor.flat(this.ox + x0, this.oz + z0, this.ox + x1, this.oz + z1, this.oy, s, col); }
  ceil(x0, z0, x1, z1, y, col) { this.gb.ceil.ceil(this.ox + x0, this.oz + z0, this.ox + x1, this.oz + z1, this.oy + y, 4, col); }
  // A round column or drum.
  drum(kind, x, z, r, y0, y1, col, solid = true, n = 14) {
    y0 += this.lift; y1 += this.lift; const pts = []; for (let i = 0; i < n; i++) { const a = -i / n * Math.PI * 2; pts.push([this.ox + x + Math.cos(a) * r, this.oz + z + Math.sin(a) * r]); }
    this.gb[kind].extrude(pts, this.oy + y0, this.oy + y1, 2, 2, col, 0, true); this.gb[kind].cap(pts.slice().reverse(), this.oy + y1, 2, col);
    if (solid) this.circs.push({ x: this.ox + x, z: this.oz + z, r: r + 0.05, y0: this.oy + y0, y1: this.oy + y1 });
  }
  light(x, y, z, k = 1, col = 0xfff1d8) { this.lights.push({ x: this.ox + x, y: this.oy + y, z: this.oz + z, k, col }); }
  // A ceiling light panel (glows, and is bloomed).
  panel(x, z, w, d, y, col = C(0xfff3dc), k = 3.2) { const c = col.clone().multiplyScalar(k); this.gb.emit.ceil(this.ox + x - w / 2, this.oz + z - d / 2, this.ox + x + w / 2, this.oz + z + d / 2, this.oy + y - 0.02, 1, c); }
  // The four walls, floor and ceiling of the room. The front wall has the way out: a glass door, bright with the day.
  shell(W, D, H, o) {
    this.W = W; this.D = D; this.H = H; this.floorS = o.floorS ?? 2.4; const t = 0.3, wall = o.wall ?? C(0xe8e2d6), trim = o.trim ?? C(0xb8aea0);
    this.floor(-W / 2, 0, W / 2, D, o.floor ?? C(0xffffff), o.floorS ?? 2.4); this.ceil(-W / 2, 0, W / 2, D, H, o.ceil ?? C(0xf4f0e8));
    this.box('wall', -W / 2 - t, D, W / 2 + t, D + t, 0, H, wall);                                                   // the back
    this.box('wall', -W / 2 - t, -t, -W / 2, D + t, 0, H, wall); this.box('wall', W / 2, -t, W / 2 + t, D + t, 0, H, wall);          // the sides
    const dw = 1.1;                                                                                                   // the front, round the door
    this.box('wall', -W / 2 - t, -t, -dw, 0, 0, H, wall); this.box('wall', dw, -t, W / 2 + t, 0, 0, H, wall); this.box('wall', -dw, -t, dw, 0, 2.5, H, wall);
    this.box('view', -dw + 0.05, -0.05, dw - 0.05, -0.02, 0, 2.5, C(0xffffff).multiplyScalar(2)); this.windows.push({ side: 'front', a0: -dw + 0.05, a1: dw - 0.05, y0: 0, y1: 2.5, door: true });          // the street through the door
    this.box('metal', -dw - 0.06, -0.08, -dw + 0.05, 0.1, 0, 2.55, C(0x2b2d30)); this.box('metal', dw - 0.05, -0.08, dw + 0.06, 0.1, 0, 2.55, C(0x2b2d30)); this.box('metal', -dw, -0.08, dw, 0.1, 2.5, 2.6, C(0x2b2d30));
    // Skirting and a picture rail all round, in the trim colour.
    this.box('prop', -W / 2, 0.02, -W / 2 + 0.04, D, 0, 0.14, trim); this.box('prop', W / 2 - 0.04, 0.02, W / 2, D, 0, 0.14, trim); this.box('prop', -W / 2, D - 0.04, W / 2, D, 0, 0.14, trim);
    this.exit = { x: this.ox, z: this.oz + 0.35 };
    // The room's edges: walking into one is stopped by `keepIn`, and a bullet stops at it.
    this.bounds = { x0: this.ox - W / 2, x1: this.ox + W / 2, z0: this.oz + 0.08, z1: this.oz + D, y0: this.oy, y1: this.oy + H };
  }
  // A thing to do: id, type, where, how long it takes (s), what it is worth, a label for the prompt, and the object to hide when it is done.
  item(it) { it.x += this.ox; it.z += this.oz; it.y = (it.y ?? 1) + this.oy; it.state = 'ready'; this.items.push(it); return it; }
  // Somewhere raised to stand on (a gallery, a landing, a stage), h above the floor.
  deck(x0, z0, x1, z1, h) { (this.decks || (this.decks = [])).push({ x0: this.ox + x0, x1: this.ox + x1, z0: this.oz + z0, z1: this.oz + z1, h }); }
  // A solid thing in the way only between y0 and y1 (a railing up on a gallery, a wall under the stairs).
  block(x0, z0, x1, z1, y0, y1) { this.boxes.push({ x0: this.ox + x0, x1: this.ox + x1, z0: this.oz + z0, z1: this.oz + z1, y0: this.oy + y0, y1: this.oy + y1 }); }
  // A railing along a line at height h (a top rail, a mid rail, posts every 1.2 m, or a glass panel), that keeps you on whatever it edges.
  rail(x0, z0, x1, z1, h, col, glass = false) {
    const along = Math.abs(x1 - x0) > Math.abs(z1 - z0), t = 0.03;
    const bx = (a0, a1, y0, y1, w = t) => along ? this.box('metal', Math.min(x0, x1), z0 - w, Math.max(x0, x1), z0 + w, y0, y1, col) : this.box('metal', x0 - w, Math.min(z0, z1), x0 + w, Math.max(z0, z1), y0, y1, col);
    bx(0, 0, h + 1.0, h + 1.06, 0.035);
    if (glass) { const m = new THREE.Mesh(new THREE.BoxGeometry(along ? Math.abs(x1 - x0) : 0.02, 0.95, along ? 0.02 : Math.abs(z1 - z0)), this.mats.glass); m.position.set(this.ox + (x0 + x1) / 2, this.oy + h + 0.5, this.oz + (z0 + z1) / 2); m.renderOrder = 3; this.loose.push(m); }
    else bx(0, 0, h + 0.5, h + 0.53);
    const L = along ? Math.abs(x1 - x0) : Math.abs(z1 - z0), n = Math.max(1, Math.round(L / 1.2));
    for (let k = 0; k <= n; k++) { const f = k / n, px = along ? Math.min(x0, x1) + L * f : x0, pz = along ? z0 : Math.min(z0, z1) + L * f; this.box('metal', px - 0.025, pz - 0.025, px + 0.025, pz + 0.025, h, h + 1.0, col); }
    this.block(along ? Math.min(x0, x1) : x0 - 0.05, along ? z0 - 0.05 : Math.min(z0, z1), along ? Math.max(x0, x1) : x0 + 0.05, along ? z0 + 0.05 : Math.max(z0, z1), h, h + 1.1);
  }
  // A flight of steps over (x0, z0)-(x1, z1), rising towards dir ('+z', '-z', '+x', '-x') from h0 to h1: each step a deck you walk up and a block under it
  // (to the floor). sides: which long sides get a railing and a wall under it ('a' the low-x / low-z side, 'b' the other, 'ab' both).
  stairs(x0, z0, x1, z1, dir, h0, h1, kind, col, sides = 'ab', railCol = C(0x2a2c30), glass = false) {
    const n = Math.max(1, Math.round((h1 - h0) / 0.18)), rise = (h1 - h0) / n, zDir = dir[1] === 'z', a0 = zDir ? z0 : x0, a1 = zDir ? z1 : x1, len = a1 - a0, up = dir[0] === '+';
    for (let k = 0; k < n; k++) {
      const top = h0 + rise * (k + 1), s0 = up ? a0 + len * k / n : a1 - len * (k + 1) / n, s1 = s0 + len / n;
      const [qx0, qz0, qx1, qz1] = zDir ? [x0, s0, x1, s1] : [s0, z0, s1, z1];
      this.box(kind, qx0, qz0, qx1, qz1, 0, top, col); this.box('prop', zDir ? qx0 : (up ? qx1 - 0.03 : qx0), zDir ? (up ? qz1 - 0.03 : qz0) : qz0, zDir ? qx1 : (up ? qx1 : qx0 + 0.03), zDir ? (up ? qz1 : qz0 + 0.03) : qz1, top - 0.004, top + 0.002, C(0x2a2a2c));     // (a dark nosing on each step)
      this.deck(qx0, qz0, qx1, qz1, top);
    }
    for (const sd of sides) {
      const lineA = zDir ? (sd === 'a' ? x0 : x1) : (sd === 'a' ? z0 : z1);
      // The railing follows the slope in steps of a metre; under it, a wall to the floor keeps anyone below from walking into the flight.
      const m = Math.max(1, Math.round(Math.abs(len) / 1.0));
      for (let k = 0; k < m; k++) {
        const s0 = a0 + len * k / m, s1 = a0 + len * (k + 1) / m, f = (k + 0.5) / m, h = h0 + (h1 - h0) * (up ? f : 1 - f);
        if (zDir) { this.box('metal', lineA - 0.03, s0, lineA + 0.03, s1, h + 0.98, h + 1.04, railCol); this.box('metal', lineA - 0.02, (s0 + s1) / 2 - 0.02, lineA + 0.02, (s0 + s1) / 2 + 0.02, h, h + 1.0, railCol); }
        else { this.box('metal', s0, lineA - 0.03, s1, lineA + 0.03, h + 0.98, h + 1.04, railCol); this.box('metal', (s0 + s1) / 2 - 0.02, lineA - 0.02, (s0 + s1) / 2 + 0.02, lineA + 0.02, h, h + 1.0, railCol); }
      }
      if (zDir) this.block(lineA - 0.06, Math.min(z0, z1), lineA + 0.06, Math.max(z0, z1), 0, h1 + 1.1); else this.block(Math.min(x0, x1), lineA - 0.06, Math.max(x0, x1), lineA + 0.06, 0, h1 + 1.1);
    }
  }
  // Goods on shelves: what is on them (a picture of real things set out in rows, with its relief: tools/blender/shelves.py) from x0..x1 or z0..z1 along a line, y0 to y1, facing (fx, fz),
  // and in front of it the shelves themselves, with a strip for the prices along the edge. kind: goods | drinks | wines | pharm | parts | folded | books.
  goods(x0, z0, x1, z1, y0, y1, fx, fz, kind = 'goods') {
    const L = Math.hypot(x1 - x0, z1 - z0), U = [x1 - x0, 0, z1 - z0], V = [0, y1 - y0, 0], y = this.oy + this.lift + y0, o = [this.ox + x0, y, this.oz + z0];
    // (the quad faces along U x V: flip it if that is not the way asked; and no two runs of shelves start at the same place in the picture)
    const nx = U[1] * V[2] - U[2] * V[1], nz = U[0] * V[1] - U[1] * V[0], rows = Math.max(1, Math.round((y1 - y0) / 0.42)), u = L / 1.6, h = Math.abs(Math.sin(x0 * 12.9 + z0 * 78.2 + fx * 3.1 + fz * 5.7)) * 97, u0 = Math.floor(h % 8) / 8, v0 = Math.floor(h * 3.7 % 4) / 4;
    if (nx * fx + nz * fz >= 0) this.gb[kind].quad(o, U, V, u0, v0, u0 + u, v0 + rows / 4, C(0xffffff));
    else this.gb[kind].quad([this.ox + x1, y, this.oz + z1], [-U[0], 0, -U[2]], V, u0, v0, u0 + u, v0 + rows / 4, C(0xffffff));
    if (!SCANS.on) return;
    const wood = kind === 'wines' || kind === 'books' || kind === 'folded', mat = wood ? 'wood' : 'metal', col = C(wood ? (kind === 'wines' ? 0x6a4a30 : 0xb89468) : kind === 'parts' ? 0x7a8088 : 0xe2e5e8), d = 0.105, rh = (y1 - y0) / rows, xa = Math.min(x0, x1), xb = Math.max(x0, x1), za = Math.min(z0, z1), zb = Math.max(z0, z1);
    const slab = (e0, e1, h0, h1, m, c) => this.box(m, xa + Math.min(fx * e0, fx * e1), za + Math.min(fz * e0, fz * e1), xb + Math.max(fx * e0, fx * e1), zb + Math.max(fz * e0, fz * e1), h0, h1, c);
    for (let k = 0; k < rows; k++) { const h0 = y0 + k * rh; slab(0, d, h0 - 0.022, h0 + 0.002, mat, col); if (!wood && kind !== 'parts') slab(d, d + 0.006, h0 - 0.03, h0 + 0.006, 'prop', C(kind === 'pharm' ? 0x2a8a5a : 0xf2d24a)); }
  }
  spot(role, x, z, face = Math.PI, o = {}) { this.spots.push({ role, x: this.ox + x, z: this.oz + z, face, ...o }); }
}

// Plants in pots: a pot with soil, and a fan of long curved leaves out of it, each tapering to a point and lighter towards its tip. The leaves of all the
// plants in a room are made into one mesh (plantMesh), so they cost one draw.
export function leafGeom(L, Wd, bend, n = 7) {
  const pos = [], col = [], idx = [];
  for (let i = 0; i <= n; i++) {
    const t = i / n, w = Wd * Math.pow(Math.sin(Math.PI * (0.06 + t * 0.9)), 0.7) * (1 - 0.85 * t * t), y = L * t * (1 - 0.25 * bend * t), z = bend * t * t * L, k = 0.5 + 0.5 * t;
    for (const s of [-1, 1]) { pos.push(s * w / 2, y, z + (s > 0 ? 0.004 : 0)); col.push(k, k, k); }
    if (i) { const a = (i - 1) * 2; idx.push(a, a + 1, a + 3, a, a + 3, a + 2); }
  }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3)); g.setIndex(idx); g.computeVertexNormals(); return g;
}
export const LEAF_GREENS = [0x2f6b34, 0x3c7a3a, 0x285c2c, 0x4a8240].map(h => new THREE.Color(h));
export function plant(R, x, z, h = 1.6, pot = C(0xe8e4dc)) {
  R.drum('prop', x, z, 0.3, 0, 0.55, pot); R.drum('prop', x, z, 0.27, 0.55, 0.56, C(0x2a2018), false);
  const leaves = R.plantLeaves || (R.plantLeaves = []), seed = Math.abs(Math.sin(x * 12.9 + z * 78.2)) * 1000, n = 18;
  for (let k = 0; k < n; k++) {
    const r1 = (Math.sin(seed + k * 3.7) + 1) / 2, r2 = (Math.sin(seed * 1.3 + k * 5.1) + 1) / 2, L = h * (0.45 + 0.4 * r1), g = leafGeom(L, 0.09 + 0.07 * r2, 0.35 + 0.5 * r2);
    g.rotateX(-(0.12 + 0.55 * (1 - L / h) + 0.2 * r2)); g.rotateY(k / n * Math.PI * 2 + r1); g.translate(R.ox + x + Math.sin(k * 2.4) * 0.05, R.oy + 0.52, R.oz + z + Math.cos(k * 2.4) * 0.05);
    const c = LEAF_GREENS[k % 4], a = g.attributes.color; for (let i = 0; i < a.count; i++) a.setXYZ(i, a.getX(i) * c.r, a.getY(i) * c.g, a.getZ(i) * c.b);
    leaves.push(g);
  }
}
export function plantMesh(R) {
  if (!R.plantLeaves || !R.plantLeaves.length) return;
  const m = new THREE.Mesh(mergeGeoms(R.plantLeaves), new THREE.MeshStandardMaterial({ vertexColors: true, roughness: 0.62, side: THREE.DoubleSide, envMapIntensity: 0.6 }));
  m.castShadow = true; m.frustumCulled = false; R.loose.push(m); for (const g of R.plantLeaves) g.dispose(); R.plantLeaves = null;
}
// ---- Dressing every room: the finishing touches (a doormat, an exit sign, a clock, smoke detectors, plants, posters, a fire extinguisher) --------------------
let exitTex = null;
function exitSign(R, x, y, z) {
  if (!exitTex) { const c = document.createElement('canvas'); c.width = 256; c.height = 84; const g = c.getContext('2d'); g.fillStyle = '#0b5a2c'; g.fillRect(0, 0, 256, 84); g.fillStyle = '#eafff0'; g.font = 'bold 62px Arial'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText('EXIT', 128, 45); exitTex = new THREE.CanvasTexture(c); exitTex.colorSpace = THREE.SRGBColorSpace; }
  const m = new THREE.Mesh(new THREE.PlaneGeometry(0.6, 0.18), new THREE.MeshBasicMaterial({ map: exitTex, color: new THREE.Color(1.3, 1.3, 1.3) })); m.position.set(R.ox + x, R.oy + y, R.oz + z); return m;
}
function decorate(R, venue) {
  const rnd = mulberry32((venue.seed | 0) * 131 + 7), W = R.W, D = R.D, H = R.H, dark = C(0x1c1d20), white = C(0xf2f0e8);
  { const m = new THREE.Mesh(new THREE.BoxGeometry(1.9, 0.014, 0.78), new THREE.MeshStandardMaterial({ color: 0x17171a, roughness: 1, envMapIntensity: 0.25, normalMap: surface('rubber').normalMap })); m.position.set(R.ox, R.oy + 0.007, R.oz + 0.51); m.userData.noShadow = true; R.loose.push(m); }          // the doormat
  R.box('prop', -0.34, 0.0, 0.34, 0.07, H - 0.4, H - 0.2, dark); R.loose.push(exitSign(R, 0, H - 0.3, 0.075));   // the exit sign over the door
  const cx = W * 0.22, cy = Math.min(H - 0.55, 2.3), CD = venue.kind === 'police' ? 5.6 : D;                                                  // (a police station's is on the lobby's back wall, not in a cell)
  if (!R.put('wall_clock', cx, CD - 0.005, Math.PI, { y: cy, s: 1.45 })) {
  R.box('prop', cx - 0.23, CD - 0.06, cx + 0.23, CD, cy - 0.23, cy + 0.23, dark); R.box('prop', cx - 0.2, CD - 0.075, cx + 0.2, CD - 0.06, cy - 0.2, cy + 0.2, white);   // a wall clock,
  R.box('metal', cx - 0.012, CD - 0.085, cx + 0.012, CD - 0.075, cy, cy + 0.15, dark); R.box('metal', cx, CD - 0.085, cx + 0.1, CD - 0.075, cy - 0.012, cy + 0.012, dark); }  // with its hands
  for (const [x, z] of [[-W / 4, D * 0.3], [W / 4, D * 0.3], [-W / 4, D * 0.72], [W / 4, D * 0.72]]) R.box('prop', x - 0.08, z - 0.08, x + 0.08, z + 0.08, H - 0.05, H, white);    // smoke detectors
  for (const x of [-W / 2 + 1.0, W / 2 - 1.0]) R.box('prop', x - 0.3, D * 0.5 - 0.3, x + 0.3, D * 0.5 + 0.3, H - 0.03, H, C(0xcfd2d4));                                         // air vents
  // Plants in the front corners.
  for (const sx of [-1, 1]) pottedPlant(R, sx * (W / 2 - 0.45), 0.55, 1.3 + (sx > 0 ? 0.2 : 0), plant);
  // A fire extinguisher by the door (a red drum on a white plate), and, in the shops, posters on the walls.
  R.box('prop', W / 2 - 0.03, 0.8, W / 2, 1.1, 0.6, 1.2, white); if (!R.put('korean_fire_extinguisher_01', W / 2 - 0.2, 0.95, -Math.PI / 2, { y: 0.62, s: 0.9 })) R.drum('prop', W / 2 - 0.12, 0.95, 0.07, 0.62, 1.12, C(0xc4302a), false, 10);
  if (venue.kind === 'petrol' || venue.kind === 'shop') posters(R, [-1, 1].flatMap(sx => [0, 1, 2].map(k => [sx * W / 2, 1.95, 2.15 + k * (D - 3) / 3 + rnd() * 0.3, -sx, 0])));
}

// ---- Soft things drawn flat: shadows, the corners of the room, daylight at the door and pools of light ------------------------------------------------------
// A rectangle with a soft edge: alpha `a` inside (x0..x1, z0..z1) falling to nothing `m` metres outside it; `inward` makes only the ring, falling to nothing `m` metres INSIDE it (a wall's foot).
function softRect(out, x0, z0, x1, z1, y, m, a, rgb, inward = false) {
  const base = out.pos.length / 3, c = [[x0, z0], [x0, z1], [x1, z1], [x1, z0]], o = c.map(([x, z], i) => [x + (i === 0 || i === 1 ? -m : m) * (inward ? -1 : 1), z + (i === 0 || i === 3 ? -m : m) * (inward ? -1 : 1)]);
  for (const [x, z] of c) { out.pos.push(x, y, z); out.col.push(rgb[0], rgb[1], rgb[2], a); }
  for (const [x, z] of o) { out.pos.push(x, y, z); out.col.push(rgb[0], rgb[1], rgb[2], 0); }
  if (!inward) out.idx.push(base, base + 1, base + 2, base, base + 2, base + 3);
  for (let k = 0; k < 4; k++) { const k2 = (k + 1) % 4; out.idx.push(base + k, base + k2, base + 4 + k2, base + k, base + 4 + k2, base + 4 + k); }
}
function softMeshes(R, mats, real) {          // (real: the sun and the lamps light the floor themselves)
  const sh = { pos: [], col: [], idx: [] }, gl = { pos: [], col: [], idx: [] }, y = R.oy + 0.012, b = R.bounds, m = [];
  for (const q of R.boxes) { const h = q.y1 - q.y0; if (q.y0 > R.oy + 0.2 || h < 0.3 || q.dead) continue; softRect(sh, q.x0 - 0.03, q.z0 - 0.03, q.x1 + 0.03, q.z1 + 0.03, y, Math.min(0.5, 0.18 + 0.2 * h), 0.3 + 0.2 * Math.min(h, 1.5) / 1.5, [0.02, 0.015, 0.01]); }
  for (const c of R.circs) softRect(sh, c.x - c.r, c.z - c.r, c.x + c.r, c.z + c.r, y, 0.3, 0.4, [0.02, 0.015, 0.01]);
  softRect(sh, b.x0, b.z0, b.x1, b.z1, y, 0.9, 0.38, [0.02, 0.015, 0.01], true);                                                              // the foot of every wall is a little darker
  softRect(sh, b.x0, b.z0, b.x1, b.z1, b.y1 - 0.012, 0.8, 0.3, [0.02, 0.015, 0.01], true);                                                    // and so are the corners of the ceiling
  // Daylight through the door, lying on the floor and spreading as it goes in (where no real sun shines in).
  if (!real) { const i0 = gl.pos.length / 3, x = R.ox, z = R.oz, yy = R.oy + 0.016, L = 3.4; for (const [px, pz, a] of [[x - 1.1, z + 0.08, 0.32], [x + 1.1, z + 0.08, 0.32], [x + 2.4, z + L, 0], [x - 2.4, z + L, 0]]) { gl.pos.push(px, yy, pz); gl.col.push(0.78, 0.9, 1.0, a); } gl.idx.push(i0, i0 + 1, i0 + 2, i0, i0 + 2, i0 + 3); }
  if (!real) for (const l of R.lights) softRect(gl, l.x - 0.4, l.z - 0.4, l.x + 0.4, l.z + 0.4, R.oy + 0.02, 1.7, 0.12 * l.k, [1.0, 0.86, 0.6]);                // a pool of warm light under each lamp
  for (const [d, mat] of [[sh, mats.shade], [gl, mats.glow]]) {
    if (!d.idx.length) continue; const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(d.pos, 3)); g.setAttribute('color', new THREE.Float32BufferAttribute(d.col, 4)); g.setIndex(d.idx);
    const mesh = new THREE.Mesh(g, mat); mesh.frustumCulled = false; mesh.renderOrder = 2; m.push(mesh);
  }
  return m;
}
// Specks of dust in the air of the room, drifting in the light.
function makeDust(R) {
  const n = 70, b = R.bounds, rnd = mulberry32(R.ox * 7 + R.oz * 13 + 1), pos = new Float32Array(n * 3), seed = new Float32Array(n);
  for (let i = 0; i < n; i++) { pos.set([b.x0 + 0.3 + rnd() * (b.x1 - b.x0 - 0.6), R.oy + 0.4 + rnd() * (R.H - 0.8), b.z0 + 0.3 + rnd() * (b.z1 - b.z0 - 0.6)], i * 3); seed[i] = rnd() * 6.28; }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.BufferAttribute(pos, 3));
  const points = new THREE.Points(g, new THREE.PointsMaterial({ size: 0.028, color: 0xfff1d8, transparent: true, opacity: 0.32, blending: THREE.AdditiveBlending, depthWrite: false, sizeAttenuation: true }));
  points.frustumCulled = false; let t = 0;
  return { points, step(dt) { t += dt; const a = g.attributes.position.array; for (let i = 0; i < n; i++) { a[i * 3] += Math.sin(t * 0.21 + seed[i]) * 0.0011; a[i * 3 + 1] += Math.sin(t * 0.17 + seed[i] * 2) * 0.0008 - 0.0002; a[i * 3 + 2] += Math.cos(t * 0.19 + seed[i] * 3) * 0.0011; if (a[i * 3 + 1] < R.oy + 0.3) a[i * 3 + 1] = R.oy + R.H - 0.4; } g.attributes.position.needsUpdate = true; } };
}

// ---- The inside of a building ------------------------------------------------------------------------------------------------------------------------
const BEVEL = new Set(['prop', 'metal', 'wood']);             // (what gets bevelled edges: the furniture, the counters, the machines; not the walls)
export class Interior {
  // env: { scene, camera, renderer, walker, audio, hud }
  constructor(env) {
    this.env = env; this.active = false; this.room = null; this.group = null; this.venue = null; this.floorY = STAGE_Y; this.t = 0;
    makeTextures();
    const m = (cls, o) => new cls(o);
    this.mats = {
      floor: m(THREE.MeshPhysicalMaterial, { map: TEX.marble, vertexColors: true, roughness: 0.3, clearcoat: 0.5, clearcoatRoughness: 0.18, envMapIntensity: 0.9 }),
      wall: m(THREE.MeshStandardMaterial, { map: TEX.plaster, vertexColors: true, roughness: 0.92, envMapIntensity: 0.6 }),
      ceil: m(THREE.MeshStandardMaterial, { map: TEX.ceil, vertexColors: true, roughness: 0.95, envMapIntensity: 0.4 }),
      prop: m(THREE.MeshStandardMaterial, { vertexColors: true, roughness: 0.55, metalness: 0.05, envMapIntensity: 0.9 }),
      metal: m(THREE.MeshStandardMaterial, { vertexColors: true, roughness: 0.48, metalness: 0.85, envMapIntensity: 0.9 }),
      emit: m(THREE.MeshBasicMaterial, { vertexColors: true }),
      wood: m(THREE.MeshPhysicalMaterial, { vertexColors: true, roughness: 0.62, clearcoat: 0.12, clearcoatRoughness: 0.45, envMapIntensity: 0.6 }),
      turf: m(THREE.MeshStandardMaterial, { map: TEX.turf, vertexColors: true, roughness: 1, envMapIntensity: 0.3 }),
      ...Object.fromEntries(SHELF.map(k => [k, m(THREE.MeshStandardMaterial, { map: k === 'books' ? TEX.books : TEX.goods, vertexColors: true, roughness: k === 'books' ? 0.75 : 0.6, envMapIntensity: 0.7 })])),
      screen: m(THREE.MeshBasicMaterial, { map: TEX.film, vertexColors: true, toneMapped: false }),
      glass: m(THREE.MeshPhysicalMaterial, { color: 0x000000, transparent: true, opacity: 1, roughness: 0.03, metalness: 0, envMapIntensity: 1.5, side: THREE.DoubleSide, depthWrite: false, blending: THREE.AdditiveBlending }),          // (clear: it adds what it reflects to what is behind it, and nothing else)
      gem: m(THREE.MeshStandardMaterial, { color: 0xffffff, roughness: 0.02, metalness: 0.2, emissive: 0x6688aa, emissiveIntensity: 0.5, envMapIntensity: 2.4 }),
    };
    // The furniture, the counters and the gym's machines: a scan's grain (leather, neutral grey) under each thing's own colour; the steel: the wear of a
    // scanned metal plate (where it is rubbed bright and where it is dull). See tools/scans/textures.py.
    if (SCANS.on) {
      const P = this.mats.prop; P.map = scanTex('propgrain_diff.webp'); P.normalMap = scanTex('propgrain_nor.webp', false, '#8080ff'); P.roughnessMap = scanTex('propgrain_rough.webp', false); P.color.setScalar(1.25); P.normalScale.set(0.6, 0.6);
      const Wd = this.mats.wood; Wd.map = scanTex('in_oak_diff.webp'); Wd.normalMap = scanTex('in_oak_nor.webp', false, '#8080ff'); Wd.roughnessMap = scanTex('in_oak_rough.webp', false); Wd.color.setScalar(1.6); Wd.normalScale.set(0.7, 0.7);      // (timber with its grain, tinted by each piece's own colour)
      const Mt = this.mats.metal; Mt.roughnessMap = scanTex('metalwear_rough.webp', false); Mt.normalMap = scanTex('metalwear_nor.webp', false, '#8080ff'); Mt.normalScale.set(0.4, 0.4); Mt.roughness = 0.6;
    }
    attachSSR(this.mats.floor, { range: 22, rough: 0.35, view: 30 });
    // The room's own shading (roomAO, on all the light the surface sends back, its shine too): darker where the floor meets the walls, where the walls meet the ceiling and in the corners, as light is in a real room.
    this.aoU = { uAoBox: { value: new THREE.Vector4(0, 0, 0, 0) }, uAoY: { value: new THREE.Vector2(0, 0) } };
    for (const k of ['floor', 'wall', 'ceil']) roomAO(this.mats[k], this.aoU);
    attachMirror(this.mats.floor, 'vAoW'); this.mats.view = viewMaterial();                              // (a polished floor shows the lights, the counters and the people)
    // Soft shadows under furniture and along the walls, the daylight spilling in at the door and the pools of light under the lamps (drawn with a transparency of their own at every corner).
    this.mats.shade = new THREE.MeshBasicMaterial({ vertexColors: true, transparent: true, depthWrite: false, side: THREE.DoubleSide });
    this.mats.glow = new THREE.MeshBasicMaterial({ vertexColors: true, transparent: true, depthWrite: false, side: THREE.DoubleSide, blending: THREE.AdditiveBlending });
    this.dust = null;
    // Four lights for every room (the same number always, so no shader is ever rebuilt when a different room is entered).
    this.lights = []; for (let i = 0; i < 4; i++) { const l = new THREE.PointLight(0xfff1d8, 1, 16, 1.6); l.layers.set(1); l.visible = false; env.scene.add(l); this.lights.push(l); }
    // The light that casts the room's shadows (only where the graphics have shadows at all).
    if (env.shadows) {
      const K = this.key = new THREE.DirectionalLight(0xfff4e6, 1.3); K.layers.set(1); K.visible = false; K.castShadow = true;
      K.shadow.mapSize.set(env.shadows >= 2 ? 2048 : 1024, env.shadows >= 2 ? 2048 : 1024); K.shadow.bias = -0.0004; K.shadow.normalBias = 0.03; K.shadow.radius = 4;
      env.scene.add(K); env.scene.add(K.target);
    }
    if (env.shadows) this.sun = new WindowSun(env.scene, env.shadows >= 2);
    this.env0 = null; this.saved = null; this.fade = 0; this.mir = 0;
  }
  get ready() { return !!this.room; }
  // The room's own reflections: a plain bright room, put through the same filter the sky is.
  makeEnv() {
    if (this.roomEnv) return this.roomEnv;
    const r = this.env.renderer, s = new THREE.Scene(), box = new THREE.Mesh(new THREE.BoxGeometry(20, 8, 20), new THREE.MeshBasicMaterial({ color: 0x8a8378, side: THREE.BackSide }));
    s.add(box);
    for (const [x, z] of [[-5, -5], [5, -5], [-5, 5], [5, 5], [0, 0]]) { const p = new THREE.Mesh(new THREE.BoxGeometry(5, 0.2, 5), new THREE.MeshBasicMaterial({ color: new THREE.Color(1, 0.93, 0.8).multiplyScalar(7) })); p.position.set(x, 3.8, z); s.add(p); }
    const w = new THREE.Mesh(new THREE.BoxGeometry(0.2, 4, 10), new THREE.MeshBasicMaterial({ color: new THREE.Color(0.8, 0.9, 1).multiplyScalar(4) })); w.position.set(-9.8, 1.5, 0); s.add(w);
    const pm = new THREE.PMREMGenerator(r); this.roomEnv = pm.fromScene(s, 0.03).texture; pm.dispose(); box.geometry.dispose(); return this.roomEnv;
  }
  // The pictures of what is on the shelves (a fridge's are lit from inside), the first time a room with them is built; off the graphics card when it is left (dispose).
  stock(k) {
    const m = this.mats[k]; if (!SCANS.on || m.userData.real) return; m.userData.real = true;
    const f = '../rooms/shelf_' + k; m.map = scanTex(f + '_diff.webp'); m.normalMap = scanTex(f + '_nor.webp', false, '#8080ff'); m.roughnessMap = scanTex(f + '_rough.webp', false); m.roughness = 1; for (const t of [m.map, m.normalMap]) t.anisotropy = 8;
    if (k === 'drinks') { m.emissive.set(0xffffff); m.emissiveMap = m.map; m.emissiveIntensity = 0.55; } m.needsUpdate = true;
  }
  // Builds the room for a venue ({ kind, x, z, seed }) at the stage above its door.
  build(venue, plan) {
    this.dispose();
    const R = new Room(venue.kind, Math.round(venue.x), Math.round(venue.z)); R.mats = this.mats; R.art = [TEX.art0, TEX.art1, TEX.art2, TEX.art3]; plan(R, venue); decorate(R, venue); plantMesh(R); scanFurniture(R); this.room = R;
    const g = new THREE.Group(); g.visible = false;
    if (R.gb.wood.count && !this.mats.wood.map) { const O = lay('woodgrain', 1.2), wm = this.mats.wood; wm.map = O.map; wm.normalMap = O.normalMap; wm.roughnessMap = O.roughnessMap; wm.needsUpdate = true; }
    for (const k of SHELF) if (R.gb[k].count) this.stock(k);
    for (const k of ['floor', 'wall', 'ceil', 'prop', 'metal', 'emit', 'wood', 'turf', ...SHELF, 'screen', 'view']) {
      const gb = R.gb[k]; if (!gb.count) continue; const mesh = new THREE.Mesh(gb.geometry(), this.mats[k]); mesh.frustumCulled = false;
      mesh.receiveShadow = k !== 'emit' && k !== 'view'; mesh.castShadow = k === 'prop' || k === 'metal' || k === 'wood'; g.add(mesh);
    }
    for (const o of R.loose) { o.traverse(m => { if (m.isMesh && m.material !== this.mats.glass) { m.receiveShadow = true; if (m.castShadow === false && !m.material.transparent && !m.userData.noShadow) m.castShadow = true; } }); g.add(o); }
    for (const m of softMeshes(R, this.mats, !!this.sun)) g.add(m);
    if (this.sun) { const m = this.sun.build(R); if (m) g.add(m); }
    this.full = placeKit(R, g, () => this.group === g, () => { if (this.key) this.key.shadow.needsUpdate = true; });
    this.dust = makeDust(R); g.add(this.dust.points);
    g.traverse(o => o.layers.set(1)); this.env.scene.add(g); this.group = g; this.venue = venue;
    // The surfaces of this kind of place.
    const look = LOOK[venue.kind] || LOOK.shop, F = lay(look[0], R.floorS || 2.4), Wl = lay(look[1], 1.2), Cl = lay(look[2], look[2] === look[1] ? 1.2 : 4), fm = this.mats.floor;
    fm.map = F.map; fm.normalMap = F.normalMap; fm.roughnessMap = F.roughnessMap; fm.roughness = look[3].rough; fm.clearcoat = look[3].clearcoat; fm.clearcoatRoughness = look[3].cr ?? 0.3; fm.normalScale.set(1, 1); fm.ior = look[3].mir > 0.7 ? 1.75 : 1.5; this.mir = (look[3].mir || 0) / 1.5; fm.needsUpdate = true;
    const wm = this.mats.wall; wm.map = Wl.map; wm.normalMap = Wl.normalMap; wm.roughnessMap = Wl.roughnessMap; wm.roughness = 1; wm.needsUpdate = true;
    const cm = this.mats.ceil; cm.map = Cl.map; cm.normalMap = Cl.normalMap; cm.roughnessMap = Cl.roughnessMap; cm.roughness = 1; cm.emissiveMap = Cl.map; cm.emissive.setScalar(1); cm.emissiveIntensity = look[3].glow ?? 0.32; cm.needsUpdate = true;
    // Shadows: one light from overhead (a soft directional, square over the room) that casts them, with the room's other lamps filling in.
    if (this.key) {
      const b = R.bounds, cx = (b.x0 + b.x1) / 2, cz = (b.z0 + b.z1) / 2, half = Math.max(b.x1 - b.x0, b.z1 - b.z0) / 2 + 1, K = this.key, sc = K.shadow.camera;
      K.position.set(cx + 1.5, R.oy + R.H + 6, cz - 2.5); K.target.position.set(cx, R.oy, cz); K.target.updateMatrixWorld();
      sc.left = -half; sc.right = half; sc.top = half; sc.bottom = -half; sc.near = 1; sc.far = R.H + 14; sc.updateProjectionMatrix(); softLight(K, 0.05); K.shadow.needsUpdate = true;
      K.intensity = venue.kind === 'gym' ? 4.6 : 4.0;
      // With a light that casts shadows, less of the room's soft all-round light (its reflections) and more of the light from overhead: the shadows under
      // people, counters and columns show, polished floors stop glowing white where they reflect the bright ceiling, and colours stay rich.
      g.traverse(o => { if (!o.isMesh) return; for (const m of [].concat(o.material)) if (m && m.envMapIntensity !== undefined && !m.userData.envDim) { m.userData.envDim = true; m.envMapIntensity *= 0.45; } });
    }
    { const b = R.bounds; this.aoU.uAoBox.value.set(b.x0, b.x1, b.z0 - 0.08, b.z1); this.aoU.uAoY.value.set(b.y0, b.y1); }
    R.lights.forEach((l, i) => { const L = this.lights[i]; if (!L) return; L.position.set(l.x, l.y, l.z); L.color.set(l.col); L.intensity = 14 * l.k; L.distance = Math.max(R.W, R.D) * 1.3; });
    if (this.key) { this.key.shadow.autoUpdate = this.sun.light.shadow.autoUpdate = false; this.key.shadow.needsUpdate = this.sun.light.shadow.needsUpdate = true; }
    return R;
  }
  dispose() {
    if (this.room) { restKit(this.room); for (const k of SHELF) if (this.mats[k].userData.real) for (const t of ['map', 'normalMap', 'roughnessMap']) this.mats[k][t].dispose(); }
    if (this.group) { this.env.scene.remove(this.group); this.group.traverse(o => { if (o.geometry) o.geometry.dispose(); }); this.group = null; }
    this.room = null; this.dust = null;
  }
  // ---- Going in and out ---------------------------------------------------------------------------------------------------------------------------
  enter() {
    const { scene, camera, walker } = this.env, R = this.room;
    this.saved = { env: scene.environment, exposure: this.env.renderer.toneMappingExposure, layers: camera.layers.mask };
    if (this.env.view) this.env.view(this.venue);                                             // (the street as it is now, for the windows)
    scene.environment = roomEnv(this.env.renderer, this.venue.kind, t => { if (this.active) scene.environment = t; }) || this.makeEnv(); camera.layers.set(1); this.group.visible = true; for (const L of this.lights) L.visible = true; if (this.key) this.key.visible = true; if (this.sun) this.sun.light.visible = this.sun.on;
    for (let i = R.lights.length; i < this.lights.length; i++) this.lights[i].intensity = 0;
    this.env.renderer.toneMappingExposure = 0.6 * 1.24;          // (the lamps are as bright at any hour: the eye settles on the room, not on the time of day)
    walker.interior = this; this.active = true; this.t = 0; CONTACT.in = true;
    walker.place(R.exit.x, R.exit.z + 1.0, 0); walker.y = STAGE_Y; this.floorY = STAGE_Y;
  }
  exit() {
    const { scene, camera, walker } = this.env;
    this.env.renderer.toneMappingExposure = this.saved.exposure; scene.environment = this.saved.env; camera.layers.mask = this.saved.layers; this.group.visible = false; for (const L of this.lights) L.visible = false; if (this.key) this.key.visible = false; if (this.sun) this.sun.light.visible = false;
    walker.interior = null; this.active = false; CONTACT.in = false;
  }
  // The air round the lamps (air.js), this frame.
  airLamps(A) { for (const l of this.room.lamps) A.add(l.x, l.y, l.z, l.c.r * 0.012, l.c.g * 0.012, l.c.b * 0.012, l.reach, 0, -1, 0, l.cone); }
  update(dt) {
    this.t += dt; if (this.dust) this.dust.step(dt);
    if (this.key) (this.turn = !this.turn) ? this.key.shadow.needsUpdate = true : this.sun.light.shadow.needsUpdate = this.sun.on;          // (the two lights that cast shadows take turns)
  }
  // ---- What the walker and the camera ask of it ------------------------------------------------------------------------------------------------
  // The floor, or a raised deck (a boxing ring, a step of a staircase, a gallery). y (if given) is where the feet are: the highest deck under the point that is
  // no more than a step above them (so you walk up stairs, and under a gallery you stay on the floor).
  ground(x, z, y) {
    const R = this.room, d = R && R.decks; if (!d || x === undefined) return _ground;
    const lim = y === undefined ? Infinity : y - R.oy + 0.55; let best = 0;
    for (const q of d) if (x > q.x0 && x < q.x1 && z > q.z0 && z < q.z1 && q.h <= lim && q.h > best) best = q.h;
    if (best <= 0) return _ground; _deck.y = R.oy + best; return _deck;
  }
  ceil() { return this.room.bounds.y1; }
  inside(x, z, pad = 0) { const b = this.room.bounds; return x > b.x0 + pad && x < b.x1 - pad && z > b.z0 + pad && z < b.z1 - pad; }
  // The boxes and posts within r of a point, in the shape the city's colliders have.
  // y (if given) is where the feet are: only what is at the height of a body counts (a gallery's railing is not in the way of someone underneath it).
  solids(x, z, r, out, y) {
    out.length = 0; const R = this.room, at = y !== undefined, lo = at ? y + 0.04 : 0, hi = at ? y + 1.7 : 0;
    for (const b of R.boxes) { if (b.dead || (at && (b.y0 > hi || b.y1 <= lo))) continue; if (x > b.x0 - r && x < b.x1 + r && z > b.z0 - r && z < b.z1 + r) out.push({ type: 'box', x0: b.x0, x1: b.x1, z0: b.z0, z1: b.z1 }); }
    for (const c of R.circs) { if (c.dead || (at && c.y0 !== undefined && (c.y0 > hi || c.y1 <= lo))) continue; if (Math.abs(x - c.x) < r + c.r && Math.abs(z - c.z) < r + c.r) out.push({ type: 'circ', x: c.x, z: c.z, r: c.r }); }
    return out;
  }
  keepIn(w, r) { const b = this.room.bounds; w.x = clamp(w.x, b.x0 + r, b.x1 - r); w.z = clamp(w.z, b.z0 + r, b.z1 - r); }
  // The distance along a ray to the first wall, ceiling, floor or piece of furniture (or maxD), and which it was: 'wall' | 'ground' | 'none'.
  trace(ox, oy, oz, dx, dy, dz, maxD) {
    const R = this.room, b = R.bounds; let best = maxD, type = 0;
    const slab = (x0, x1, y0, y1, z0, z1, inside) => {                                           // ray against a box, from outside or from inside
      let tmin = -1e9, tmax = 1e9; const o = [ox, oy, oz], d = [dx, dy, dz], lo = [x0, y0, z0], hi = [x1, y1, z1];
      for (let i = 0; i < 3; i++) { if (Math.abs(d[i]) < 1e-9) { if (o[i] < lo[i] || o[i] > hi[i]) return inside ? 1e9 : -1; continue; } let t1 = (lo[i] - o[i]) / d[i], t2 = (hi[i] - o[i]) / d[i]; if (t1 > t2) [t1, t2] = [t2, t1]; tmin = Math.max(tmin, t1); tmax = Math.min(tmax, t2); }
      if (tmin > tmax) return inside ? 1e9 : -1; return inside ? tmax : (tmax < 0 ? -1 : Math.max(tmin, 0));
    };
    const tw = slab(b.x0, b.x1, b.y0, b.y1, b.z0, b.z1, true); if (tw < best) { best = tw; type = (oy + dy * tw) <= b.y0 + 0.02 ? 2 : 1; }
    for (const q of R.boxes) { if (q.dead) continue; const t = slab(q.x0, q.x1, q.y0, q.y1, q.z0, q.z1, false); if (t >= 0 && t < best) { best = t; type = 1; } }
    for (const c of R.circs) {
      if (c.dead) continue; const ex = c.x - ox, ez = c.z - oz, hl = Math.hypot(dx, dz); if (hl < 1e-6) continue; const s = (ex * dx + ez * dz) / hl, d2 = ex * ex + ez * ez - s * s; if (s < 0 || d2 > c.r * c.r) continue;
      const th = (s - Math.sqrt(c.r * c.r - d2)) / hl, y = oy + dy * th; if (th >= 0 && th < best && y > c.y0 && y < c.y1) { best = th; type = 1; }
    }
    return { t: best, type };
  }
}
const _ground = { y: STAGE_Y, kind: 'tile', grass: false }, _deck = { y: STAGE_Y, kind: 'tile', grass: false };
