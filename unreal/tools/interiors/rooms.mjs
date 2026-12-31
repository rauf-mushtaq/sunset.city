// Sunset City's interiors, designed here: a corner shop, an apartment, a boxing gym, a garage and a bank; a liquor store, a diner, a jeweller's,
// an office and someone's house; and the front each of them has in the street (its shop front, its sign's place and the door that opens).
//
//   node unreal/tools/interiors/rooms.mjs          writes Interiors/interiors.json (what the editor builds: sunset_interiors.py) and
//                                                   Source/.../Private/SunsetCityInteriorData.h (where the game puts everything: SunsetCityInteriors.cpp)
//
// A room is in Unreal's numbers (cm): x from the door's wall (x = 0) into the room, y across it (0 in the middle), z up from the floor.
// Its walls, floor, ceiling and fittings are boxes and drums with Poly Haven's surfaces (made into meshes by the editor); its furniture and
// everything on the shelves are Poly Haven's models (catalog.mjs), each turned to face +x with its feet at its origin; models.json has their
// sizes (sunset_interiors.py measure). Lamps are real lights (lumens, colour temperature); glows are lit panels (nits); blocks are what
// you bump into (walls stop the camera too, furniture does not); spots are where you do things (the counter, the bed, a bag).
import fs from 'fs';
import path from 'path';
import { fileURLToPath } from 'url';
import { ALWAYS, PICTURES, MODELS, SURFACES, MARKS, surfaceMaps, surfaceTone, PLUGIN, catalogJson } from './catalog.mjs';
import { commonRoot, fileUrl } from './preview.mjs';
import { designMore, designFronts } from './rooms2.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const SIZES = JSON.parse(fs.readFileSync(path.join(here, 'models.json'), 'utf8'));

// ------------------------------------------------------------------------------------------------------------------ the tools

function rng(seed) {
  let a = seed >>> 0;
  return () => { a = (a + 0x6D2B79F5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}
const hash = s => [...s].reduce((h, c) => (Math.imul(h, 31) + c.charCodeAt(0)) | 0, 7);
const r1 = v => Math.round(v * 10) / 10;
export const rad = d => d * Math.PI / 180;
const WINDOW_DAY = [0.78, 0.86, 1.0];          // overcast sky, through glass
export const lux = (lm, w, h) => lm / (Math.PI * Math.max(0.01, w * h / 10000));          // how bright a panel giving lm lumens looks (nits)

export function sizeOf(key, scale = 1) {
  const s = SIZES[key] && SIZES[key].size;
  if (!s) throw new Error('no size for ' + key + ' (run sunset_interiors.py measure)');
  const sc = Array.isArray(scale) ? scale : [scale, scale, scale];
  return [s[0] * sc[0], s[1] * sc[1], s[2] * sc[2]];
}
const levelsOf = key => (SIZES[key].levels || []).filter(l => l[1] >= 0.5);
// Where a lamp model's bulb is, in the room, put at x, y, z and turned by yaw.
export function glowAt(key, x, y, z, yaw) {
  const g = SIZES[key].glow_at || [0, 0, sizeOf(key)[2] * 0.8];
  const c = Math.cos(rad(yaw)), s = Math.sin(rad(yaw));
  return [r1(x + g[0] * c - g[1] * s), r1(y + g[0] * s + g[1] * c), r1(z + g[2])];
}

// A frame: a place and a turn (a multiple of 90 degrees), so furniture made of boxes can be drawn facing +x and put anywhere.
export function F(x, y, yaw = 0, z = 0) { return { x, y, z, yaw }; }
export function fpt(f, lx, ly, lz = 0) {
  const c = Math.round(Math.cos(rad(f.yaw)) * 1e6) / 1e6, s = Math.round(Math.sin(rad(f.yaw)) * 1e6) / 1e6;
  return [f.x + lx * c - ly * s, f.y + lx * s + ly * c, f.z + lz];
}
function fbox(f, lmin, lmax) {
  const a = fpt(f, lmin[0], lmin[1], lmin[2]), b = fpt(f, lmax[0], lmax[1], lmax[2]);
  return [[Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.min(a[2], b[2])], [Math.max(a[0], b[0]), Math.max(a[1], b[1]), Math.max(a[2], b[2])]];
}
function faxis(f, axis) {
  if (axis === 'z') return 'z';
  const turned = Math.abs(Math.round(f.yaw / 90)) % 2 === 1;
  return (axis === 'x') !== turned ? 'x' : 'y';
}

export class Room {
  constructor(name, title, o) {
    Object.assign(this, { name, title, pieces: {}, props: [], blocks: [], lamps: [], glows: [], marks: [], spots: [], folk: [], shots: [] }, o);
    this.rand = rng(hash(name));
  }
  sizeOf(key) { return sizeOf(key); }
  box(piece, min, max, s, o = {}) {
    if (!SURFACES[s]) throw new Error('no surface ' + s);
    if (max.some((v, i) => v - min[i] < 0.05)) return;
    (this.pieces[piece] ||= []).push({ t: 'box', min: min.map(r1), max: max.map(r1), s, ...o });
  }
  cyl(piece, c, len, r, s, o = {}) {
    if (!SURFACES[s]) throw new Error('no surface ' + s);
    (this.pieces[piece] ||= []).push({ t: 'cyl', c: c.map(r1), len: r1(len), r: r1(r), s, ...o });
  }
  fb(piece, f, lmin, lmax, s, o) { const [a, b] = fbox(f, lmin, lmax); this.box(piece, a, b, s, o); }
  fc(piece, f, lc, len, r, s, o = {}) { this.cyl(piece, fpt(f, lc[0], lc[1], lc[2]), len, r, s, { ...o, axis: faxis(f, o.axis || 'z') }); }
  block(min, max, kind = 0) { this.blocks.push({ min: min.map(r1), max: max.map(r1), kind }); }
  fblock(f, lmin, lmax, kind = 1) { const [a, b] = fbox(f, lmin, lmax); this.block(a, b, kind); }
  // A model: solid (you bump into it) unless it is small or up off the floor.
  prop(key, x, y, z = 0, yaw = 0, o = {}) {
    if (!MODELS[key]) throw new Error('no model ' + key);
    const scale = o.scale ?? 1;
    const sc = Array.isArray(scale) ? scale : [scale, scale, scale];
    const sz = sizeOf(key, sc);
    this.props.push({ key, at: [r1(x), r1(y), r1(z)], yaw: r1(yaw), scale: sc, take: o.take ?? -1 });          // (take: goes when that spot is robbed)
    if (o.solid ?? (z < 5 && sz[2] >= 35)) {
      const c = Math.cos(rad(yaw)), s = Math.sin(rad(yaw)), hx = sz[0] / 2, hy = sz[1] / 2;
      const ex = Math.abs(hx * c) + Math.abs(hy * s), ey = Math.abs(hx * s) + Math.abs(hy * c);
      this.block([x - ex, y - ey, z], [x + ex, y + ey, z + sz[2]], 1);
    }
    return sz;
  }
  fprop(key, f, lx, ly, lz = 0, lyaw = 0, o) { const p = fpt(f, lx, ly, lz); return this.prop(key, p[0], p[1], p[2], f.yaw + lyaw, o); }
  // Something on a wall (the frame's back), at ly along it, its foot at lz; o.off: how far off the wall.
  hang(key, f, ly, lz, o = {}) {
    const sc = Array.isArray(o.scale) ? o.scale[0] : o.scale ?? 1;
    return this.fprop(key, f, sizeOf(key)[0] * sc / 2 + (o.off ?? 0.1), ly, lz, o.turn || 0, { solid: false, ...o });
  }
  // type: point | spot | rect; at, look (spots and panels shine at it), lm (lumens), k (colour temperature), reach (cm),
  // w, h (a panel's size), cone (a spot's half angle), shadow, window (a window's daylight: the game dims it at night), soft (how big what shines
  // is, in cm: the bigger, the softer its shadows). type 'sun': a beam with a hard edge, from far enough off to be nearly straight.
  // A light. Pointing along +x of its own frame (pitch, then yaw, as Unreal turns it); a panel (rect) is w wide along its own y and h high
  // along its own z, so a panel pointing straight down at yaw 0 is w across the room's y and h along its x.
  lamp(l) {
    const d = l.look ? l.look.map((v, i) => v - l.at[i]) : [0, 0, -1];
    const yaw = Math.atan2(d[1], d[0]) * 180 / Math.PI, pitch = Math.atan2(d[2], Math.hypot(d[0], d[1])) * 180 / Math.PI;
    this.lamps.push({ type: 'point', k: 3000, reach: 1000, cone: 45, w: 0, h: 0, soft: l.type === 'rect' ? 0 : 4, shadow: false, window: false, ...l, pitch: r1(pitch), yaw: r1(yaw) });
  }
  glow(min, max, color, nits, o = {}) { this.glows.push({ min: min.map(r1), max: max.map(r1), color, nits: Math.round(nits), window: !!o.window }); }
  fglow(f, lmin, lmax, color, nits, o) { const [a, b] = fbox(f, lmin, lmax); this.glow(a, b, color, nits, o); }
  // A mark on a wall or a floor (catalog.mjs: MARKS): its middle, the way it is seen from (f's +x, or 'up' for a floor), how wide and high.
  mark(key, f, lx, ly, lz, w, h, o = {}) {
    if (!MARKS[key]) throw new Error('no mark ' + key);
    const p = fpt(f, lx, ly, lz);
    this.marks.push({ key, at: p.map(r1), pitch: o.up ? 90 : 0, yaw: r1(f.yaw + (o.turn || 0)), w: r1(w), h: r1(h), deep: r1(o.deep ?? 6) });
  }
  spot(kind, x, y, o = {}) { this.spots.push({ kind, at: [r1(x), r1(y), r1(o.z ?? 0)], yaw: r1(o.yaw ?? 0), r: o.r ?? 80 }); }
  // Someone who is in there: what they do (one of the plugin's Moves that goes round and round), where, and whether they work there.
  person(move, x, y, yaw, o = {}) { this.folk.push({ move, at: [r1(x), r1(y), r1(o.z ?? 0)], yaw: r1(yaw), staff: !!o.staff }); }
  shot(name, at, look, fov = 75) { this.shots.push({ name, at, look, fov }); }
}

// ------------------------------------------------------------------------------------------------------------------ walls, doors, windows

const T = 20;          // the walls' thickness

// The floor, the ceiling and four walls (holes: {front: [{a0, a1, z0, z1, block}], ...}: a0..a1 along the wall).
export function shell(R, o) {
  const { w, d, h } = R, W = w / 2;
  R.box('floor', [-T, -W - T, -T - 4], [d + T, W + T, o.floorTop ?? 0], o.floor);          // (floorTop: lower, where a floor of our own lies on it)
  R.block([-T - 30, -W - T - 30, -T - 40], [d + T + 30, W + T + 30, 0], 0);
  R.box('ceiling', [-T, -W - T, h], [d + T, W + T, h + T], o.ceiling);
  R.block([-T - 30, -W - T - 30, h], [d + T + 30, W + T + 30, h + T + 40], 0);
  const holes = o.holes || {};
  wall(R, 'wall_front', 'x', -T, 0, [-W - T, W + T], [0, h], o.walls.front, holes.front);
  wall(R, 'wall_back', 'x', d, d + T, [-W - T, W + T], [0, h], o.walls.back, holes.back);
  wall(R, 'wall_left', 'y', -W - T, -W, [0, d], [0, h], o.walls.left, holes.left);
  wall(R, 'wall_right', 'y', W, W + T, [0, d], [0, h], o.walls.right, holes.right);
  if (o.skirting !== false) skirting(R, o.skirting || 'paint_white', holes);
}

function wall(R, piece, fixed, f0, f1, run, zr, s, holes = []) {
  const [upper, lower, line] = Array.isArray(s) ? s : [s];          // ([upper, lower, height]: painted another colour up to there)
  const mk = (a0, a1, z0, z1, solid = true) => {
    if (a1 - a0 < 0.05 || z1 - z0 < 0.05) return;
    if (lower && z0 < line && z1 > line) { mk(a0, a1, z0, line, solid); mk(a0, a1, line, z1, solid); return; }
    const s = lower && z1 <= line ? lower : upper;
    const min = fixed === 'x' ? [f0, a0, z0] : [a0, f0, z0], max = fixed === 'x' ? [f1, a1, z1] : [a1, f1, z1];
    R.box(piece, min, max, s);
    if (solid) R.block(min, max, 0);
  };
  let cur = run[0];
  for (const hl of [...holes].sort((a, b) => a.a0 - b.a0)) {
    mk(cur, hl.a0, zr[0], zr[1]);
    mk(hl.a0, hl.a1, zr[0], hl.z0);
    mk(hl.a0, hl.a1, hl.z1, zr[1]);
    if (hl.block) {
      const min = fixed === 'x' ? [f0, hl.a0, hl.z0] : [hl.a0, f0, hl.z0], max = fixed === 'x' ? [f1, hl.a1, hl.z1] : [hl.a1, f1, hl.z1];
      R.block(min, max, 0);
    }
    cur = hl.a1;
  }
  mk(cur, run[1], zr[0], zr[1]);
}

// The skirting board round the bottom of the walls (not across a doorway).
function skirting(R, s, holes) {
  const { w, d } = R, W = w / 2, H = 9, D = 1.4;
  const along = (name, gaps, lo, hi, mk) => {
    let cur = lo;
    for (const g of [...(gaps || [])].filter(g => g.z0 < 1).sort((a, b) => a.a0 - b.a0)) { if (g.a0 > cur) mk(cur, g.a0); cur = Math.max(cur, g.a1); }
    if (hi > cur) mk(cur, hi);
  };
  along('front', holes.front, -W, W, (a, b) => R.box('trim', [0, a, 0], [D, b, H], s));
  along('back', holes.back, -W, W, (a, b) => R.box('trim', [d - D, a, 0], [d, b, H], s));
  along('left', holes.left, 0, d, (a, b) => R.box('trim', [a, -W, 0], [b, -W + D, H], s));
  along('right', holes.right, 0, d, (a, b) => R.box('trim', [a, W - D, 0], [b, W, H], s));
}

const wallFrame = (R, wallName) => {
  // a frame on the wall's inside face, x pointing into the room, y along the wall (to the right, seen from inside)
  const { w, d } = R, W = w / 2;
  return { front: F(0, 0, 0), back: F(d, 0, 180), left: F(0, -W, 90), right: F(0, W, -90) }[wallName];
};
// a0..a1 along the wall, as the holes have it, into the frame's own y (which runs the other way on two of the walls)
const alongToLocal = (wallName, a) => (wallName === 'back' || wallName === 'left' ? -a : a);
const holeLocal = (wallName, a0, a1) => { const p = alongToLocal(wallName, a0), q = alongToLocal(wallName, a1); return [Math.min(p, q), Math.max(p, q)]; };

// The way in: the doorway, its frame and architrave. The door itself is the front's (front, below): one leaf that swings open, seen from both
// sides. The way out is right by it; you come in a couple of steps further, clear of the door's swing.
export function entryDoor(R, wallName, a, o = {}) {
  const f = wallFrame(R, wallName);
  const [y0, y1] = holeLocal(wallName, a - 48, a + 48), H = 212;
  const P = 'door', fr = o.frame || 'paint_white';
  // lining the opening, and the architrave on the room's side
  R.fb(P, f, [-T, y0, 0], [0, y0 + 2, H], fr); R.fb(P, f, [-T, y1 - 2, 0], [0, y1, H], fr); R.fb(P, f, [-T, y0, H - 2], [0, y1, H], fr);
  R.fb(P, f, [0, y0 - 7, 0], [1.8, y0 + 1, H + 7], fr); R.fb(P, f, [0, y1 - 1, 0], [1.8, y1 + 7, H + 7], fr); R.fb(P, f, [0, y0 - 7, H - 1], [1.8, y1 + 7, H + 7], fr);
  const p = fpt(f, 80, (y0 + y1) / 2), q = fpt(f, o.spawn ?? 125, (y0 + y1) / 2);
  R.spot('exit', p[0], p[1], { yaw: f.yaw + 180, r: 85 });
  R.spawn = { at: [r1(q[0]), r1(q[1]), 0], yaw: f.yaw };
  R.doorY = r1((y0 + y1) / 2);
  return { a0: a - 50, a1: a + 50, z0: 0, z1: H + 2, block: true };
}

// A doorway between two rooms, its door standing open against the wall.
export function doorway(R, piece, f, y0, y1, o = {}) {
  const H = 210, fr = o.frame || 'paint_white', th = o.t || 12;
  R.fb(piece, f, [-th, y0, 0], [0, y0 + 2, H], fr); R.fb(piece, f, [-th, y1 - 2, 0], [0, y1, H], fr); R.fb(piece, f, [-th, y0, H - 2], [0, y1, H], fr);
  for (const side of [0, -th]) {
    const x0 = side === 0 ? 0 : -th - 1.8, x1 = side === 0 ? 1.8 : -th;
    R.fb(piece, f, [x0, y0 - 7, 0], [x1, y0 + 1, H + 7], fr); R.fb(piece, f, [x0, y1 - 1, 0], [x1, y1 + 7, H + 7], fr); R.fb(piece, f, [x0, y0 - 7, H - 1], [x1, y1 + 7, H + 7], fr);
  }
  if (o.leaf) {
    // opened right back against the wall beside the doorway, hinged at y0
    const wdt = y1 - y0 - 5;
    R.fb(piece, f, [2.5, y0 - 8 - wdt, 0.8], [6.5, y0 - 8, H - 2.4], o.leaf);
    R.fc(piece, f, [8.5, y0 - 8 - wdt + 9, 102], 4, 0.9, 'chrome', { axis: 'x' });
    R.fc(piece, f, [7.2, y0 - 8 - wdt + 9, 102], 1.2, 2.6, 'chrome', { axis: 'x' });
    R.fc(piece, f, [1.2, y0 - 8 - wdt - 2, 12], 2.4, 1.4, 'black_matte', { axis: 'x' });          // (the door stop)
  }
}

// A window: the hole in the wall, its frame, the sill, a blind (0 up .. 1 right down), and the daylight it lets in.
export function windowIn(R, wallName, a0, a1, z0, z1, o = {}) {
  const f = wallFrame(R, wallName), P = o.piece || 'windows';
  const [y0, y1] = holeLocal(wallName, a0, a1);
  const fr = o.frame || 'paint_white', fw = 5;
  R.fglow(f, [-T, y0, z0], [-T + 1, y1, z1], WINDOW_DAY, o.nits ?? 2600, { window: true });
  // the frame, near the outside, and its bars
  R.fb(P, f, [-14, y0, z0], [-8, y0 + fw, z1], fr); R.fb(P, f, [-14, y1 - fw, z0], [-8, y1, z1], fr);
  R.fb(P, f, [-14, y0, z0], [-8, y1, z0 + fw], fr); R.fb(P, f, [-14, y0, z1 - fw], [-8, y1, z1], fr);
  const n = Math.max(1, Math.round((y1 - y0) / 95));
  for (let i = 1; i < n; i++) { const y = y0 + (y1 - y0) * i / n; R.fb(P, f, [-14, y - 3, z0], [-8, y + 3, z1], fr); }
  if (o.transom) R.fb(P, f, [-14, y0, o.transom - 3], [-8, y1, o.transom + 3], fr);
  if (o.sill !== false) R.fb(P, f, [-8, y0 - 5, z0 - 3], [4, y1 + 5, z0], o.sillSurface || 'paint_white');
  let open = 1;
  if (o.blinds) {
    // a venetian blind: a rail, and slats down to where it has been let down to
    const drop = (z1 - z0 - 6) * o.blinds;
    R.fb(P, f, [-6, y0 + 1, z1 - 6], [-1, y1 - 1, z1], 'paint_white');
    const pitch = 3.4;
    for (let z = z1 - 6 - pitch; z > z1 - 6 - drop; z -= pitch) R.fb(P, f, [-5, y0 + 2, z], [-2.2, y1 - 2, z + 0.35], o.slats || 'paint_white');
    open = 1 - 0.7 * o.blinds;
  }
  const mid = (y0 + y1) / 2, zm = (z0 + z1) / 2, area = (y1 - y0) * (z1 - z0);
  const lm = Math.PI * (o.nits ?? 2600) * area / 10000 * 0.45 * open * (o.light ?? 1);          // (light: less of it, where the sun comes in as well)
  R.lamp({ type: 'rect', at: fpt(f, 3, mid, zm), look: fpt(f, 300, mid, zm - 80), lm: Math.round(lm), k: 6500, reach: 1600, w: r1(y1 - y0), h: r1(z1 - z0), shadow: true, window: true });
  return { a0, a1, z0, z1, block: true };
}

// The sun through a window of windowIn's: a beam that comes in along dir (the way the light goes) and falls where it falls. lux: how bright it is
// at the glass (the city's own sun is 2000; dirty glass takes a good part of it).
export function sunIn(R, wallName, a0, a1, z0, z1, dir, lux = 1100) {
  const f = wallFrame(R, wallName), [y0, y1] = holeLocal(wallName, a0, a1), n = Math.hypot(...dir), far = 1200;
  const mid = fpt(f, -10, (y0 + y1) / 2, (z0 + z1) / 2), at = mid.map((v, i) => v - dir[i] / n * far);
  const cone = Math.atan(Math.hypot(a1 - a0, z1 - z0) * 0.53 / far) * 180 / Math.PI;
  R.lamp({ type: 'sun', at, look: mid, lm: Math.round(lux * (far / 100) ** 2 * 2 * Math.PI * (1 - Math.cos(rad(cone)))), k: 5200, reach: far + 2600, cone, soft: 5.6, shadow: true, window: true });
}

// Ceiling lights
export function panelLight(R, x, y, o = {}) {
  const { h } = R, L = o.len || 120, Wd = o.wid || 20, lm = o.lm || 4500, alongY = !!o.alongY;
  const hx = alongY ? Wd / 2 : L / 2, hy = alongY ? L / 2 : Wd / 2;
  R.box('lights', [x - hx - 2, y - hy - 2, h - 7], [x + hx + 2, y + hy + 2, h], o.housing || 'tbar');
  R.glow([x - hx, y - hy, h - 7.3], [x + hx, y + hy, h - 7], [1, 1, 1], lux(lm, L, Wd) * 0.8);
  R.lamp({ type: 'rect', at: [x, y, h - 8], look: [x, y, 0], lm, k: o.k || 4000, reach: o.reach || 1200, w: alongY ? L : Wd, h: alongY ? Wd : L, shadow: !!o.shadow });
}
export function downlight(R, x, y, o = {}) {
  const { h } = R;
  R.cyl('lights', [x, y, h - 0.6], 1.2, 6.5, o.trim || 'paint_white', { n: 24 });
  R.glow([x - 3.4, y - 3.4, h - 1.5], [x + 3.4, y + 3.4, h - 1.2], [1, 0.92, 0.8], lux(o.lm || 550, 7, 7) * 0.5);
  R.lamp({ type: 'spot', at: [x, y, h - 3], look: [x, y, 0], lm: o.lm || 550, k: o.k || 3000, reach: 900, cone: o.cone || 55, shadow: !!o.shadow });
}
function batten(R, x, y, o = {}) {
  // a bare fluorescent batten: a white box with a tube under it
  const { h } = R, L = 150, lm = o.lm || 5200;
  R.box('lights', [x - L / 2, y - 5, h - 6], [x + L / 2, y + 5, h], 'paint_white');
  R.glow([x - L / 2 + 4, y - 1.4, h - 9.2], [x + L / 2 - 4, y + 1.4, h - 6.4], [0.95, 0.98, 1], lux(lm, L, 2.8) * 0.5);
  R.lamp({ type: 'rect', at: [x, y, h - 10], look: [x, y, 0], lm, k: o.k || 4300, reach: 1400, w: 3, h: L - 8, shadow: !!o.shadow });
}

// Hanging lamps (models) with their light where the model glows.
export function hangLamp(R, key, x, y, o = {}) {
  const sz = sizeOf(key, o.scale ?? 1), z = R.h - sz[2] + (o.drop ? -o.drop : 0);
  R.prop(key, x, y, z, o.yaw || 0, { scale: o.scale ?? 1, solid: false });
  const lz = z + (key === 'lamp_hanging' ? 14 : 5);
  R.lamp({ type: o.type || 'spot', at: [x, y, lz], look: [x, y, 0], lm: o.lm || 2500, k: o.k || 3000, reach: o.reach || 1200, cone: o.cone || 60, soft: o.soft ?? 9, shadow: o.shadow !== false });
}

// A fire extinguisher on its bracket (on a wall facing the frame's +x).
export function extinguisher(R, f, ly) {
  const P = 'safety';
  R.fb(P, f, [0, ly - 4, 82], [3, ly + 4, 90], 'black_matte');
  R.fc(P, f, [10.5, ly, 62], 46, 7.5, 'paint_red', { n: 18 });
  R.fc(P, f, [10.5, ly, 87], 4, 3.2, 'black_matte', { n: 12 });
  R.fc(P, f, [10.5, ly, 92], 6, 1.4, 'chrome', { n: 8 });
  R.fb(P, f, [9, ly + 1, 93], [11, ly + 9, 94.5], 'black_matte');
  R.fc(P, f, [17.5, ly, 76], 22, 0.9, 'black_matte', { n: 6 });
}

// ------------------------------------------------------------------------------------------------------------------ shelves full of things

const pick = (list, rand) => list[Math.floor(rand() * list.length) % list.length];

// Fills one shelf (a box in the frame f's numbers: x from the back x0 to the front x1, y along it) with rows of things.
function fillShelf(R, f, box, z, clear, palette, o = {}) {
  const rand = R.rand, rows = o.rows ?? 2;
  let y = box[2] + 1.5;
  let guard = 0;
  while (guard++ < 200) {
    let key = null;
    for (let t = 0; t < 6 && !key; t++) { const k = pick(palette, rand); if (sizeOf(k)[2] <= clear) key = k; }
    if (!key) break;
    const s = sizeOf(key), n = o.facings ?? 2 + Math.floor(rand() * 3);
    let placed = 0;
    for (let i = 0; i < n; i++) {
      if (y + s[1] > box[3] - 1) break;
      if (rand() < (o.gaps ?? 0.08)) { y += s[1] + 0.6; continue; }          // (one sold)
      const cy = y + s[1] / 2;
      let cx = box[1] - s[0] / 2 - 1;
      for (let r = 0; r < rows && cx - s[0] / 2 >= box[0] - 0.5; r++) {
        const stack = s[2] < 9 ? Math.max(1, Math.min(o.stack ?? 3, Math.floor((clear - 1) / s[2]))) : 1;
        for (let k = 0; k < stack; k++) {
          const jit = stack > 1 ? 0 : (rand() - 0.5) * 6;
          R.fprop(key, f, cx + (rand() - 0.5) * 0.8, cy + (rand() - 0.5) * 0.6, z + k * s[2] + 0.05, (o.turn || 0) + jit, { solid: false });
        }
        cx -= s[0] + 0.8;
      }
      y += s[1] + 0.6;
      placed++;
    }
    if (!placed && y + 30 > box[3]) break;
    if (y >= box[3] - 3) break;
  }
}

// A shelf unit (a model) and what is on it: plan[i] is the palette for its i-th shelf (from the bottom), or null for none.
export function stockedShelf(R, key, x, y, yaw, plan, o = {}) {
  R.prop(key, x, y, 0, yaw, { scale: o.scale ?? 1 });
  const lv = levelsOf(key), f = F(x, y, yaw);
  lv.forEach((l, i) => {
    const p = plan[i];
    if (!p) return;
    if (o.tags) R.fb('tags', f, [l[2][1], l[2][2] + 1, l[0] - 3.5], [l[2][1] + 0.4, l[2][3] - 1, l[0] + 0.5], 'paint_white');          // (the price strip)
    const clear = i + 1 < lv.length ? lv[i + 1][0] - l[0] - 3 : (o.topClear ?? 38);
    fillShelf(R, f, l[2], l[0], clear, p, o);
  });
}

// ------------------------------------------------------------------------------------------------------------------ the corner shop

export const FOOD = ['can_beans', 'can_tomatoes', 'can_beans', 'tin_sardines', 'tin_fish', 'can_milk', 'box_salt', 'can_tomatoes'];
const HOUSE = ['cleaner', 'cleaner_pink', 'bleach', 'cleaner_5l', 'jug', 'cleaner', 'bleach'];
export const DRINK = ['wine_red', 'wine_white', 'wine_rose', 'fizz', 'wine_red', 'wine_white'];
const COLD = ['milk', 'milk', 'jug', 'cheese', 'milk'];
const SWEET = ['cake_berry', 'cake_carrot', 'cheese', 'buns'];

// An open chiller (a multideck): a run of units along the wall, lit inside, its shelves full.
export function chillerRun(R, f, y0, y1, palettes) {
  const P = 'chillers', D = 72, H = 205;
  R.fb(P, f, [0, y0, 0], [D - 4, y1, 8], 'black_matte');                                 // the plinth
  R.fb(P, f, [D - 8, y0, 8], [D, y1, 34], 'fridge_white');                               // the front below the well
  R.fb(P, f, [5, y0, 34], [D - 3, y1, 37], 'fridge_white');                              // the well's floor
  R.fb(P, f, [D - 4, y0, 37], [D, y1, 52], 'fridge_white');                              // its lip
  R.fc(P, f, [D - 2, (y0 + y1) / 2, 52.5], y1 - y0, 1.0, 'chrome', { axis: 'y' });
  R.fb(P, f, [0, y0, 34], [6, y1, H], 'fridge_white');                                  // the back
  R.fb(P, f, [0, y0 - 3, 0], [D, y0, H], 'black_matte'); R.fb(P, f, [0, y1, 0], [D, y1 + 3, H], 'black_matte');
  R.fb(P, f, [0, y0, H - 18], [D - 2, y1, H], 'black_matte');                           // the canopy
  R.fglow(f, [D - 16, y0 + 2, H - 18.4], [D - 8, y1 - 2, H - 18], [0.95, 0.98, 1], 2600);
  R.lamp({ type: 'rect', at: fpt(f, D - 12, (y0 + y1) / 2, H - 19), look: fpt(f, 10, (y0 + y1) / 2, 40), lm: Math.round((y1 - y0) * 14), k: 5000, reach: 400, w: y1 - y0 - 4, h: 8 });
  R.fblock(f, [0, y0 - 3, 0], [D, y1 + 3, H], 1);
  // the shelves, shallower going up, each with its own light under the front
  const levels = [[37, 6, D - 6], [80, 6, D - 14], [117, 6, D - 20], [154, 6, D - 26]];
  for (let i = 1; i < levels.length; i++) {
    const [z, x0, x1] = levels[i];
    R.fb(P, f, [x0, y0, z - 2], [x1, y1, z], 'steel');
    R.fb(P, f, [x1, y0, z - 4], [x1 + 1.2, y1, z + 2], 'paint_white');          // the price rail
    R.fglow(f, [x1 - 4, y0 + 1, z - 2.3], [x1 - 1, y1 - 1, z - 2], [0.95, 0.98, 1], 1800);
  }
  levels.forEach(([z, x0, x1], i) => {
    const clear = (i + 1 < levels.length ? levels[i + 1][0] - 2 : H - 18) - z - 3;
    if (palettes[i]) fillShelf(R, f, [x0, x1 - 1, y0 + 1, y1 - 1], z, clear, palettes[i], { rows: 3, gaps: 0.06 });
  });
}

function shop() {
  const R = new Room('shop', 'CORNER SHOP', { w: 900, d: 1100, h: 300, ev: 8.2, wb: 4600, kind: 'shop' });
  const W = 450;
  const holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', -250, { glass: true }));
  holes.front.push(windowIn(R, 'front', -440, -320, 40, 260, { frame: 'steel', sill: false, nits: 2400, transom: 220 }));
  holes.front.push(windowIn(R, 'front', -170, 440, 40, 260, { frame: 'steel', sill: false, nits: 2400, transom: 220 }));
  shell(R, { floor: 'terrazzo', ceiling: 'ceiling', walls: { front: 'stucco', back: 'stucco', left: 'stucco', right: 'stucco' }, holes, skirting: 'black_matte' });
  // the ceiling's tile grid
  for (let x = 30; x < R.d; x += 60) R.box('trim', [x - 0.8, -W, R.h - 0.6], [x + 0.8, W, R.h], 'tbar');
  for (let y = -W + 30; y < W; y += 60) R.box('trim', [0, y - 0.8, R.h - 0.6], [R.d, y + 0.8, R.h], 'tbar');
  // a mat inside the door
  R.box('floor_bits', [4, -330, 0], [124, -170, 1.2], 'mat');

  // along the left wall: food
  for (let i = 0; i < 7; i++) stockedShelf(R, 'shelf_steel', 200 + i * 110, -W + 26, 90, [FOOD, FOOD, FOOD, FOOD, i % 3 === 0 ? ['carton'] : null], { tags: true });
  // the first gondola: the house on one side, food on the other
  for (let i = 0; i < 5; i++) {
    stockedShelf(R, 'shelf_steel', 330 + i * 110, -195, -90, [HOUSE, HOUSE, HOUSE, HOUSE, null], { tags: true });
    stockedShelf(R, 'shelf_steel', 330 + i * 110, -145, 90, [FOOD, FOOD, SWEET, FOOD, null], { tags: true });
  }
  // the second: drink, and the house again
  for (let i = 0; i < 4; i++) {
    stockedShelf(R, 'shelf_steel', 500 + i * 110, 65, -90, [DRINK, DRINK, DRINK, DRINK, null], { tags: true });
    stockedShelf(R, 'shelf_steel', 500 + i * 110, 115, 90, [HOUSE, FOOD, DRINK, HOUSE, null], { tags: true });
  }
  // chillers along the back and the right wall
  chillerRun(R, F(R.d, 0, 180), -W + 8, W - 6, [COLD, COLD, SWEET, COLD]);
  chillerRun(R, F(0, W, -90), 470, 1020, [DRINK, ['jug', 'milk'], DRINK, DRINK]);

  // the counter, the till, and the shelves behind it
  const cf = F(230, 150, -90);         // local +x -> room -y (the customer's side), local y -> room +x
  R.fb('counter', cf, [-60, -130, 0], [-3, 130, 8], 'black_matte');
  R.fb('counter', cf, [-60, -130, 8], [0, 130, 96], 'panels');
  R.fb('counter', cf, [-62, -133, 96], [3, 133, 100], 'marble');
  R.fb('counter', cf, [-58, -128, 40], [-56, 128, 42], 'paint_white');
  R.fblock(cf, [-62, -133, 0], [3, 133, 100], 1);
  R.fprop('register', cf, -35, 60, 100, 180);                 // its keys face the clerk (local -x)
  for (let i = 0; i < 4; i++) R.fprop('cigarettes', cf, -8, -100 + i * 6.5, 100, 0);
  R.fb('counter', cf, [-30, -75, 100], [-4, -35, 101.5], 'steel');                      // a tray of bread
  R.fprop('buns', cf, -17, -55, 101.5, 90);
  R.fprop('croissant', cf, -12, -68, 101.5, 15); R.fprop('croissant', cf, -22, -44, 101.5, -10);
  for (let i = 0; i < 2; i++) stockedShelf(R, 'shelf_display', 160 + i * 110, W - 20, -90,
    [null, ['cigarettes'], ['cigarettes'], DRINK, ['wine_red', 'fizz'], null], { rows: 2, facings: 4 });
  R.prop('clock', 215, W - 2.4, 205, -90);
  R.prop('camera', 40, W - 22, R.h - 26, -40, { solid: false });
  R.prop('fire_alarm', 1.4, -140, 140, 0);
  extinguisher(R, F(0, 0, 0), -185);
  R.prop('wet_sign', 960, -90, 0, 120);
  // stock waiting to go out, and fruit by the door
  R.prop('carton', 990, -330, 0, 5); R.prop('carton', 990, -330, 34.2, -8); R.prop('carton', 935, -280, 0, 80);
  R.prop('crate', 965, -230, 0, 0); R.prop('crate', 965, -230, 26.4, 3);
  R.box('floor_bits', [150, -60, 0], [250, 40, 58], 'panels');
  R.block([150, -60, 0], [250, 40, 58], 1);
  for (let i = 0; i < 2; i++) {
    const cy = -34 + i * 50, fruit = i ? 'onion' : 'lemon';
    R.prop('crate_low', 200, cy + 9, 58, 0, { solid: false });
    for (let k = 0; k < 14; k++) R.prop(fruit, 200 + (R.rand() - 0.5) * 26, cy + 9 + (R.rand() - 0.5) * 34, 60 + (k > 8 ? 7 : 0), R.rand() * 360, { solid: false });
  }
  // the lights: rows of panels over the aisles, and one over the counter
  for (const y of [-300, -30, 250]) for (const x of [260, 560, 860]) panelLight(R, x, y, { lm: 4200, shadow: x === 560 });
  panelLight(R, 230, 180, { lm: 3800, shadow: true });

  R.spot('counter', 230, 105, { yaw: 90, r: 75 });
  R.spot('clerk', 230, 300, { yaw: -90, r: 40 });
  R.shot('in', [70, -250, 165], [700, 50, 120]);
  R.shot('counter', [600, -40, 170], [200, 300, 100]);
  R.shot('aisle', [1000, -300, 165], [150, -250, 110]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ the apartment

function apartment() {
  const R = new Room('apartment', 'APARTMENT', { w: 800, d: 1000, h: 270, ev: 5.6, wb: 4300, kind: 'home' });
  const W = 400;
  const holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', -280));
  holes.front.push(windowIn(R, 'front', 80, 360, 60, 225, { blinds: 0.55 }));
  holes.right.push(windowIn(R, 'right', 760, 940, 90, 225, { blinds: 0.35 }));
  shell(R, { floor: 'parquet', ceiling: 'ceiling', walls: { front: 'stucco_warm', back: 'stucco_warm', left: 'stucco_warm', right: 'brick' }, holes });

  // the bedroom's wall, with a doorway
  const PX = 680, dy0 = -60, dy1 = 32;
  for (const [a, b] of [[-W, dy0], [dy1, W]]) { R.box('partition', [PX, a, 0], [PX + 20, b, R.h], 'stucco_warm'); R.block([PX, a, 0], [PX + 20, b, R.h], 0); }
  R.box('partition', [PX, dy0, 212], [PX + 20, dy1, R.h], 'stucco_warm');
  doorway(R, 'partition', F(PX + 20, 0, 0), dy0, dy1, { t: 20, leaf: 'door_wood' });
  for (const [a, b] of [[-W, dy0 - 7], [dy1 + 7, W]]) { R.box('trim', [PX - 1.4, a, 0], [PX, b, 9], 'paint_white'); R.box('trim', [PX + 20, a, 0], [PX + 21.4, b, 9], 'paint_white'); }

  // the kitchen along the left wall
  const kf = F(0, -W, 90);          // local x: out from the wall (room +y), local y: along it (room -x)... (yaw 90: +x -> +y, +y -> -x)
  const K = 'kitchen', x0 = 120, x1 = 480, sx0 = 300, sx1 = 351;
  const run = (a, b) => {          // base units from room x = a to b
    R.fb(K, kf, [0, -b, 0], [55, -a, 10], 'black_matte');
    R.fb(K, kf, [0, -b, 10], [58, -a, 88], 'kitchen_wood');
    for (let x = a; x < b - 1; x += 60) {
      const e = Math.min(b, x + 60);
      R.fb(K, kf, [58, -e + 0.25, 10.5], [60, -x - 0.25, 87.5], 'kitchen_wood');
      R.fc(K, kf, [61.5, -(x + e) / 2, 80], 14, 0.6, 'chrome', { axis: 'y' });
    }
  };
  run(x0, sx0); run(sx1, x1);
  R.fb(K, kf, [0, -x1, 88], [62, -sx1, 92], 'marble'); R.fb(K, kf, [0, -sx0, 88], [62, -x0, 92], 'marble');
  R.fblock(kf, [0, -x1, 0], [62, -x0, 92], 1);
  R.fb(K, kf, [0, -x1, 92], [1.2, -x0, 150], 'tiles_white');
  // the sink and its tap
  R.fb(K, kf, [14, -250, 92], [50, -190, 92.4], 'steel'); R.fb(K, kf, [17, -247, 92.4], [47, -193, 92.5], 'black_gloss');
  R.fc(K, kf, [8, -220, 107], 30, 1.2, 'chrome'); R.fc(K, kf, [17, -220, 121], 18, 1.0, 'chrome', { axis: 'x' });
  // the cooker, its hood, the wall cupboards and the light under them
  R.prop('stove', (sx0 + sx1) / 2, -W + 33, 0, 90);
  R.fb(K, kf, [0, -sx1 - 6, 160], [50, -sx0 + 6, 170], 'steel'); R.fb(K, kf, [0, -sx1 + 12, 170], [26, -sx0 - 12, R.h], 'steel');
  for (const [a, b] of [[x0, sx0 - 6], [sx1 + 6, x1]]) {
    R.fb(K, kf, [0, -b, 150], [33, -a, 220], 'kitchen_wood');
    for (let x = a; x < b - 1; x += 50) { const e = Math.min(b, x + 50); R.fb(K, kf, [33, -e + 0.25, 150.5], [35, -x - 0.25, 219.5], 'kitchen_wood'); R.fc(K, kf, [36.5, -(x + e) / 2, 156], 12, 0.6, 'chrome', { axis: 'y' }); }
    R.fglow(kf, [26, -b + 3, 149.6], [30, -a - 3, 150], [1, 0.85, 0.65], 900);
    const m = fpt(kf, 28, -(a + b) / 2, 148);
    R.lamp({ type: 'rect', at: m, look: [m[0], m[1] + 30, 0], lm: Math.round((b - a) * 2.6), k: 3000, reach: 300, w: b - a - 6, h: 3 });
  }
  // the fridge
  R.fb(K, kf, [0, -545, 0], [64, -482, 192], 'fridge_white'); R.fb(K, kf, [64, -545, 118], [64.5, -482, 119], 'black_matte');
  R.fc(K, kf, [67, -490, 150], 40, 1.0, 'chrome'); R.fc(K, kf, [67, -490, 80], 50, 1.0, 'chrome');
  R.fblock(kf, [0, -545, 0], [66, -482, 192], 1);
  R.spot('fridge', 513, -W + 120, { yaw: -90, r: 70 });
  // on the worktop
  R.prop('microwave', 430, -W + 22, 92, 90);
  R.prop('kettle', 150, -W + 22, 92, 110);
  R.prop('board', 274, -W + 20, 92, 90 + 8);
  R.prop('bowl', 376, -W + 36, 92, 0);
  for (let k = 0; k < 5; k++) R.prop('lemon', 376 + (R.rand() - 0.5) * 12, -W + 36 + (R.rand() - 0.5) * 12, 93 + (k > 2 ? 5 : 0), R.rand() * 360);

  // the table
  R.prop('dining_table', 560, -190, 0, 0);
  for (const a of [200, 320, 80]) { const c = Math.cos(rad(a)), s = Math.sin(rad(a)); R.prop('dining_chair', 560 + c * 62, -190 + s * 62, 0, a + 180); }
  R.prop('vase', 560, -190, 74.6, 0, { scale: 0.7 });
  hangLamp(R, 'pendant', 560, -190, { lm: 900, k: 2700, type: 'point', reach: 700 });

  // the living room: the sofa facing the television, a rug, a table, an armchair, a lounge chair by the window
  R.box('floor_bits', [205, 130, 0], [455, 310, 1.0], 'rug');
  R.prop('sofa', 330, 60, 0, 90);
  R.prop('pillows', 300, 50, 38, 90, { solid: false, scale: 0.85 });
  R.prop('coffee_table', 330, 222, 0, 0);          // (along the sofa)
  R.prop('books', 300, 222, 39, 90, { scale: 0.5, solid: false });
  R.prop('plant_small', 365, 222, 39, 30, { solid: false });
  R.prop('armchair', 535, 235, 0, 180);
  R.prop('lounge_chair', 110, 295, 0, -40);
  R.prop('side_table', 205, 40, 0, 90);
  R.prop('desk_lamp', 200, 40, 55, 135, { solid: false });
  { const a = glowAt('desk_lamp', 200, 40, 55, 135); R.lamp({ type: 'spot', at: a, look: [a[0] + 10, a[1] + 25, 0], lm: 450, k: 2700, reach: 500, cone: 60, shadow: true }); }
  // the television on the sideboard
  R.prop('sideboard', 330, W - 27, 0, -90);
  const tv = F(330, W - 24, -90, 68);          // local +x -> room -y (towards the sofa)
  R.fb('tv', tv, [-6, -16, 0], [8, 16, 1.5], 'black_gloss'); R.fb('tv', tv, [-3, -3, 1.5], [0, 3, 14], 'black_gloss');
  R.fb('tv', tv, [-1, -71, 10], [3, 71, 92], 'black_gloss');
  R.fglow(tv, [3, 58, 10.6], [3.3, 59, 11.2], [1, 0.1, 0.05], 60);          // (it is off: its standby light)
  R.prop('plant_mid', 485, W - 38, 0, 10);
  R.prop('plant_big', 640, 355, 0, 0);
  R.prop('boombox', 250, W - 27, 68, -90, { scale: 0.6, solid: false });
  // the bookcase on the bedroom wall, pictures, a clock
  stockedShelf(R, 'shelf_display', PX - 19, 260, 180, [null, null, ['books'], ['books', 'vase'], ['books', 'plant_small'], null], { rows: 1, facings: 1, gaps: 0.2 });
  R.prop('picture_a', PX - 1, 110, 120, 180);
  R.prop('picture_b', PX - 2, -250, 135, 180);
  R.prop('clock', PX - 2.4, -130, 195, 180);
  R.prop('fire_alarm', 1.4, -170, 150, 0);
  // the lights
  for (const [x, y] of [[180, 110], [180, 300], [460, 110], [460, 310], [210, -250], [400, -250]]) downlight(R, x, y, { lm: 520, shadow: y === 110 });

  // the bedroom
  R.prop('bed', R.d - 104, 150, 0, 180);
  R.prop('pillows', R.d - 62, 150, 46, 180, { solid: false, scale: 0.9 });
  R.prop('nightstand', R.d - 23, 257, 0, 180); R.prop('nightstand', R.d - 23, 43, 0, 180);
  R.prop('alarm_clock', R.d - 20, 30, 68, 200, { solid: false });
  R.prop('desk_lamp', R.d - 22, 265, 68, 210, { solid: false });
  { const a = glowAt('desk_lamp', R.d - 22, 265, 68, 210); R.lamp({ type: 'spot', at: a, look: [a[0] - 40, a[1] - 20, 0], lm: 380, k: 2700, reach: 450, cone: 60, shadow: true }); }
  R.prop('picture_c', R.d - 1.2, 150, 168, 180);
  R.prop('drawers', 850, -W + 26, 0, 90);
  R.prop('books', 850, -W + 22, 143, 90, { solid: false });
  R.prop('plant_small', 820, -W + 25, 188, 0, { solid: false });
  R.prop('vase', 885, -W + 25, 188, 0, { scale: 0.6, solid: false });
  R.prop('mirror', PX + 21.4, 250, 95, 0);
  R.box('floor_bits', [790, -40, 0], [990, 60, 1.0], 'rug');
  // a built-in wardrobe on the back wall: four doors in pairs, on a dark plinth
  const wf = F(R.d, 0, 180);          // local +x: out from the back wall (room -x); local +y: room -y
  R.fb('wardrobe', wf, [0, 150, 0], [57, 390, 8], 'black_matte');
  R.fb('wardrobe', wf, [0, 150, 8], [58, 390, 230], 'kitchen_wood');
  for (let i = 0; i < 4; i++) {
    const y0 = 150 + i * 60;
    R.fb('wardrobe', wf, [58, y0 + 0.3, 9], [60, y0 + 59.7, 229], 'kitchen_wood');
    R.fc('wardrobe', wf, [61.5, i % 2 ? y0 + 5 : y0 + 55, 120], 46, 0.6, 'chrome');
  }
  R.fb('wardrobe', wf, [0, 148, 230], [60, 392, 233], 'paint_white');
  R.fblock(wf, [0, 150, 0], [61, 390, 233], 1);
  // a reading corner by the window
  R.prop('armchair', 812, 335, 0, -125);
  R.prop('side_table', 898, 352, 0, 0);
  R.prop('plant_small', 898, 352, 55, 40, { solid: false });
  for (const [x, y] of [[800, -200], [800, 150]]) downlight(R, x, y, { lm: 480, k: 2700, shadow: y > 0 });

  R.spot('bed', R.d - 110, 50, { yaw: 180, r: 80 });
  R.shot('in', [70, -280, 162], [600, 200, 100]);
  R.shot('living', [600, -50, 165], [200, 350, 80]);
  R.shot('kitchen', [620, 0, 165], [250, -380, 100]);
  R.shot('bedroom', [728, 380, 165], [990, -300, 75]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ the boxing gym

function gym() {
  const R = new Room('gym', 'BOXING GYM', { w: 1100, d: 1400, h: 450, ev: 6.0, wb: 5200, kind: 'gym' });
  const W = 550;
  const holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', -380, { leaf: 'metal_blue', frame: 'paint_grey' }));
  for (let i = 0; i < 4; i++) {
    holes.left.push(windowIn(R, 'left', 180 + i * 300, 380 + i * 300, 300, 395, { frame: 'steel_beam', sill: false, nits: 2000, piece: 'windows' }));
    sunIn(R, 'left', 180 + i * 300, 380 + i * 300, 300, 395, [0.25, 0.85, -0.42]);
  }
  // old bricks at the back and under the windows; the other two walls painted white over the bricks, oxblood to shoulder height
  const painted = ['gym_brick_white', 'gym_brick_dado', 140];
  shell(R, { floor: 'concrete', ceiling: 'gym_ceiling', walls: { front: painted, back: 'gym_brick', left: 'gym_brick', right: painted }, holes, skirting: 'black_matte' });
  const front = F(0, 0, 0), back = F(R.d, 0, 180), left = F(0, -W, 90), right = F(0, W, -90);
  for (const [f, a, b] of [[front, -326, W], [front, -W, -434], [right, 0, R.d]]) R.fb('trim', f, [0, a, 138.6], [0.25, b, 142], 'black_matte');          // (the line between the two)
  // the floor: rolls of rubber side by side, each its own batch
  for (let y = -W, i = 0; y < W - 1; y += 122.2, i++) {
    R.box('floor', [0, y + 0.15, 0], [R.d, Math.min(W, y + 122.05), 0.6], i % 3 === 1 ? 'gym_floor_b' : 'gym_floor', { off: [i * 31.7, i * 17.3] });
  }
  R.box('mats', [30, -452, 0.6], [150, -308, 1.9], 'mat');
  // steel across, purlins and sheeting over it, a spiral duct along with its outlets, pipes
  for (const x of [300, 650, 1000, 1300]) {
    R.prop('ibeam', x, 0, R.h - 44, 90, { scale: [1, 11, 1.1], solid: false });
    for (const y of [-W + 6, W - 6]) R.box('beams', [x - 14, y - 6, R.h - 62], [x + 14, y + 6, R.h - 44], 'steel_beam');
  }
  for (let y = -480; y <= 480; y += 160) R.box('beams', [0, y - 3.5, R.h - 12], [R.d, y + 3.5, R.h], 'steel_beam');
  for (let x = 50; x < R.d; x += 100) R.prop('duct', x, 420, R.h - 121, 90, { solid: false });
  for (let x = 100; x < R.d; x += 200) R.prop('duct_band', x, 420, R.h - 121.4, 90, { solid: false });
  for (const x of [250, 550, 850, 1150]) R.prop('air_grille', x, 393.2, R.h - 105, -90, { solid: false });
  R.cyl('beams', [R.d / 2, -500, R.h - 52], R.d, 4, 'paint_red', { axis: 'x', n: 14 });          // (the sprinklers' pipe and what hangs from it)
  for (let x = 120; x < R.d; x += 260) { R.cyl('beams', [x, -500, R.h - 58], 9, 1.1, 'brass', { n: 10 }); R.cyl('beams', [x, -500, R.h - 63], 0.5, 2.4, 'chrome', { n: 12 }); R.cyl('beams', [x - 60, -500, R.h - 30], 40, 0.5, 'steel', { n: 6 }); }
  for (const [x, z0] of [[40, 0], [48, 0]]) R.cyl('beams', [x, W - 4, (z0 + R.h) / 2], R.h - z0, 1.4, 'galvanised', { n: 10 });

  // the ring: a canvas over boards on steel, padded corners, four taped ropes
  const rx0 = 650, rx1 = 1250, ry0 = -70, ry1 = 530, H = 90, cx = (rx0 + rx1) / 2, cy = (ry0 + ry1) / 2;
  R.prop('ring', cx, cy, 0, 0, { solid: false });
  R.block([rx0 - 2, ry0 - 2, 0], [rx1 + 2, ry1 + 2, H], 1);
  const px0 = rx0 + 30, px1 = rx1 - 30, py0 = ry0 + 30, py1 = ry1 - 30;
  R.prop('ring_steps', rx0 - 61, ry0 + 90, 0, 0, { solid: false });
  R.block([rx0 - 120, ry0 + 40, 0], [rx0, ry0 + 140, 30], 1);
  R.prop('stool', px0 + 25, py0 + 25, H, 45, { solid: false });
  R.prop('stool', px1 - 25, py1 - 25, H, 225, { solid: false });
  R.prop('bottle', px0 + 12, py0 + 48, H, 0, { solid: false });
  R.prop('bottle', px1 - 40, py1 - 10, H, 0, { solid: false });
  R.prop('spit_bucket', px0 - 14, py0 + 34, H, 20, { solid: false }); R.prop('spit_bucket', px1 + 12, py1 - 40, H, 200, { solid: false });
  R.prop('towels_pile', px0 + 30, py0 - 12, H, 12, { solid: false, scale: 0.8 });

  // the heavy bags along the left wall, on their rail
  R.prop('bag_rail', 400, -W + 68.6, 187, 90, { solid: false });
  [[240, 'bag_vintage'], [400, 'bag_red'], [560, 'bag_taped']].forEach(([x, key], i) => {
    const y = -W + 130;
    R.prop(key, x, y, 235 - sizeOf(key)[2], [20, 140, 250][i], { solid: false });
    R.block([x - 20, y - 20, 66], [x + 20, y + 20, 190], 1);
    R.spot('bag', x, y + 75, { yaw: -90, r: 55 });
  });
  // the mirror, four sheets of it side by side, and the weights under it
  for (let i = 0; i < 4; i++) {
    const a = 130.4 + i * 122.5;
    R.box('mirror', [a, W - 1.4, 30], [a + 121.7, W - 0.7, 235], 'mirror');
    R.box('mirrorback', [a, W - 0.7, 30], [a + 121.7, W - 0.05, 235], 'black_matte');
    for (const x of [a + 22, a + 100]) for (const z of [29.2, 233.6]) R.box('mirrorback', [x - 1.4, W - 1.9, z], [x + 1.4, W, z + 2.2], 'chrome');
  }
  const rack = F(380, W - 75, -90);          // local +x -> room -y (out into the room)
  R.fprop('db_rack', rack, 0, -134, 0, 0, { solid: false }); R.fprop('rack3', rack, -4, 0, 0, 0, { solid: false }); R.fprop('db_rack', rack, 0, 134, 0, 0, { solid: false });
  R.fblock(rack, [-25, -200, 0], [25, 200, 85], 1);
  R.spot('weights', 380, W - 160, { yaw: 90, r: 70 });
  R.fprop('db_loose', rack, 46, -86, 0.6, 24, { solid: false }); R.fprop('db_loose', rack, 58, -58, 0.6, 71, { solid: false });
  [['kettle_black', 78], ['kettle_red', 102], ['kettle_rust', 126], ['kettle_white', 60]].forEach(([k, x], i) => R.prop(k, x, W - 34 - (i % 2) * 5, 0.6, -90 + [8, -14, 20, 40][i], { solid: false }));
  // the lockers inside the door, one of them open, and what has been put on top; a bench in front of them
  for (let i = 0; i < 8; i++) R.prop(i === 6 ? 'locker_open' : 'locker', i === 6 ? sizeOf('locker_open')[0] / 2 + 1 : 27.5, 160 + i * 40, 0.6, 0, { solid: false });
  R.block([0, 140, 0], [50, 460, 185], 1);
  R.prop('trophy_gold', 26, 158, 183, 8, { solid: false }); R.prop('trophy_a', 22, 196, 183, -12, { solid: false }); R.prop('trophy_b', 30, 226, 183, 20, { solid: false }); R.prop('trophy_c', 24, 252, 183, -6, { solid: false });
  R.prop('sportsbag', 27, 320, 183, 6, { solid: false }); R.prop('towels_roll', 28, 420, 183, 0, { solid: false });
  R.prop('bench', 110, 300, 0.6, 0);
  R.prop('boombox', 112, 262, 63.6, 0, { scale: 0.55, solid: false });
  R.prop('bottle', 108, 345, 63.6, 0, { solid: false });
  R.prop('towels_pile', 112, 312, 63.6, 30, { solid: false, scale: 0.75 });
  R.prop('boxing_boot', 118, 318, 0.6, 14, { solid: false }); R.prop('boxing_boot', 104, 334, 0.6, -28, { solid: false });
  R.prop('bench', 500, -W + 30, 0.6, 90);
  R.prop('headgear', 478, -W + 28, 63.6, 60, { solid: false }); R.prop('glove_red', 514, -W + 30, 63.6, 100, { solid: false }); R.prop('glove_red', 540, -W + 24, 63.6, 40, { solid: false });
  // a bench press and an incline bench, a rail of hooks, balls and plates: against the walls, out of the way
  R.prop('bench_press', 756, -W + 122, 0.6, 90);
  R.prop('plates_stack', 700, -W + 26, 0.6, 0, { solid: false }); R.prop('plate_big', 820, -W + 30, 0.6, 15, { solid: false }); R.prop('plate_small', 860, -W + 22, 0.6, 0, { solid: false });
  R.prop('bench_incline', 574, 372, 0.6, 90);
  R.prop('bench_hooks', R.d - 23, -150, 0.6, 180);
  R.fprop('gloves_hang', back, 34, 196, 94, 0, { solid: false }); R.fprop('rope_skip', back, 30, 122, 92, 0, { solid: false }); R.fprop('gloves_hang', back, 34, 96, 94, 160, { solid: false });
  R.fprop('sportsbag', back, 24, 176, 46.4, 8, { solid: false }); R.fprop('boxing_boot', back, 26, 128, 0.6, 20, { solid: false }); R.fprop('boxing_boot', back, 30, 114, 0.6, 5, { solid: false });
  for (const [x, y] of [[1378, -34], [1376, 0], [1372, 36]]) R.prop('medball', x, y, 0.6, x + y, { solid: false });
  R.hang('radiator', left, -950, 0.6, { off: 3 }); R.hang('radiator', left, -1190, 0.6, { off: 3 });
  // on the walls: the clock, the round timer and the bell, the club's name on the bricks, what is on tonight
  R.prop('clock', 2.4, 300, 292, 0, { scale: 1.6 });
  R.hang('round_timer', back, 150, 292); R.hang('ring_bell', back, -490, 150);
  R.prop('fire_alarm', 1.4, -270, 150, 0);
  R.prop('power_box', 20, -120, 120, 0);
  R.prop('plant_mid', 60, 40, 0.6, 0);
  R.hang('gym_board', front, 18, 122); R.hang('sign_exit', front, -380, 226); R.hang('first_aid', front, 118, 150);
  R.hang('gym_prices', front, -494, 128, { scale: 0.86 }); R.hang('sign_danger', front, -120, 182); R.hang('gym_rules', front, 508, 176);
  R.hang('photo_ring', front, 200, 236); R.hang('photo_gloves', front, 120, 226); R.hang('photo_corner', front, 398, 238); R.hang('photo_bags', front, 470, 256);
  [['poster_fight1', 790, 128], ['poster_fight3', 862, 122], ['poster_fight2', 1262, 126], ['poster_gloves', 1052, 132], ['poster_halo', 1120, 128]].forEach(([k, x, z]) => R.hang(k, left, -x, z));
  R.hang('poster_women', front, -168, 226); R.hang('poster_kids', front, -118, 224);
  R.hang('wall_fan', right, -706, 300); R.hang('wall_fan', back, 470, 318);
  for (const x of [840, 1060]) R.hang('gym_banner', right, -x, 208);
  R.mark('gym_mural', back, 0, -230, 302, 520, 228.5);
  // wear: leaks under the windows, dirt where the walls meet the floor, black heel marks, the damp ring of a bucket
  for (let i = 0; i < 4; i++) R.mark(i % 2 ? 'leak' : 'leak_long', left, 0, -(280 + i * 300) + [30, -20, 40, -30][i], 252, i % 2 ? 150 : 90, i % 2 ? 110 : 150);
  for (const [f, y, w] of [[left, -250, 480], [left, -720, 470], [left, -1180, 440], [back, -330, 420], [back, 60, 420], [back, 390, 330], [front, -10, 280], [front, 505, 90], [right, 80, 130], [right, -760, 300]]) R.mark('grime_low', f, 0, y, 24, w, 48);
  R.mark('scuffs', right, 0, -720, 70, 260, 120); R.mark('scuffs', front, 0, 60, 60, 200, 100); R.mark('scuffs', back, 0, 60, 62, 240, 110);
  for (const [x, y, s, t] of [[240, -330, 190, 0], [400, -335, 200, 90], [560, -330, 180, 200], [170, -380, 230, 40], [380, 380, 240, 130], [600, 20, 170, 70], [420, 60, 330, 300], [1330, 40, 150, 20], [200, 150, 220, 210]]) R.mark('scuffs_floor', F(x, y, t), 0, 0, 0.6, s, s, { up: true });
  R.mark('chalk', F(350, 400, 30), 0, 0, 0.6, 130, 130, { up: true }); R.mark('stain', F(618, -128, 0), 0, 0, 0.6, 46, 46, { up: true }); R.mark('stain', F(58, 486, 120), 0, 0, 0.6, 60, 60, { up: true });
  // the lights: industrial lamps over the ring, the bags and the weights
  for (const [x, y] of [[810, 90], [1090, 90], [810, 370], [1090, 370]]) hangLamp(R, 'lamp_hanging', x, y, { lm: 6500, k: 4000, cone: 65 });
  for (const x of [320, 560]) hangLamp(R, 'lamp_hanging', x, -W + 150, { lm: 5000, k: 4000, cone: 65 });
  for (const x of [250, 500]) hangLamp(R, 'lamp_hanging', x, W - 160, { lm: 5000, k: 4000, cone: 65 });
  for (const x of [850, 1150]) hangLamp(R, 'lamp_hanging', x, -320, { lm: 5000, k: 4000, cone: 65 });
  hangLamp(R, 'lamp_hanging', 200, 0, { lm: 4500, k: 4000, cone: 70 });
  hangLamp(R, 'lamp_hanging', 200, 330, { lm: 4500, k: 4000, cone: 70 });
  // floor mats for stretching (sewn vinyl, a seam down each), a speed bag on the back wall, water by the lockers
  [[880, -470, 'red'], [1090, -470, 'blue'], [880, -360, 'blue'], [1090, -360, 'red']].forEach(([x, y, c]) => {
    for (const k of [0, 1]) R.box('mats', [x + k * 100, y, 0.6], [x + 99.6 + k * 100, y + 99.6, 5], 'gym_vinyl_' + c, { bevel: 1.1 });
  });
  const sb = F(R.d, -380, 180);
  R.fprop('speed_bag', sb, 32, 0, 178, 0, { solid: false });
  R.fblock(sb, [0, -40, 170], [62, 40, 234], 1);
  R.spot('speedbag', R.d - 110, -380, { yaw: 0, r: 55 });
  R.prop('water_cooler', 19, 495, 0.6, 0, { solid: false });
  R.block([0, 478, 0], [34, 512, 142], 1);
  extinguisher(R, F(0, 0, 0), -270 + 60);

  R.shot('in', [70, -380, 165], [900, 200, 120]);
  R.shot('ring', [400, 0, 180], [950, 230, 130]);
  R.shot('bags', [750, -250, 170], [300, -430, 120]);
  R.shot('weights', [560, 180, 165], [330, 520, 95]);
  R.shot('lockers', [420, 60, 165], [20, 330, 130]);
  R.shot('corner', [560, -300, 160], [1390, -120, 170]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ the garage

function garage() {
  const R = new Room('garage', 'GARAGE', { w: 700, d: 1000, h: 380, ev: 6.3, wb: 4400, kind: 'garage' });
  const W = 350;
  const holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', 255, { leaf: 'metal_blue', frame: 'paint_grey' }));
  holes.front.push({ a0: -330, a1: 160, z0: 0, z1: 290, block: true });
  for (let i = 0; i < 3; i++) holes.left.push(windowIn(R, 'left', 250 + i * 230, 400 + i * 230, 270, 330, { frame: 'black_matte', sill: false, nits: 1800 }));
  shell(R, { floor: 'concrete', ceiling: 'ceiling_dark', walls: { front: 'plaster_grey', back: 'plaster_grey', left: 'plaster_grey', right: 'plaster_grey' }, holes, skirting: false });
  // a darker band low on the walls
  R.box('trim', [1, -W, 0], [R.d - 1, -W + 0.6, 110], 'paint_dark'); R.box('trim', [1, W - 0.6, 0], [R.d - 1, W, 110], 'paint_dark');
  R.box('trim', [R.d - 0.6, -W, 0], [R.d, W, 110], 'paint_dark');
  R.box('trim', [1, -W + 0.6, 109], [R.d - 1, -W + 1.2, 112], 'paint_yellow'); R.box('trim', [1, W - 1.2, 109], [R.d - 1, W - 0.6, 112], 'paint_yellow');
  R.box('trim', [R.d - 1.2, -W, 109], [R.d - 0.6, W, 112], 'paint_yellow');
  // the roller shutter, shut, with daylight under it
  R.box('shutter', [-9, -330, 1.2], [-5, 160, 292], 'shutter');
  R.box('shutter', [-10, -330, 0], [-4, 160, 1.2], 'black_matte');
  R.glow([-20, -330, 0], [-19, 160, 2.5], WINDOW_DAY, 1500, { window: true });
  for (const y of [-338, 160]) R.box('shutter', [-5, y, 0], [5, y + 8, 300], 'steel');
  R.box('shutter', [0, -340, 292], [45, 170, 335], 'black_matte');
  // the bay: yellow lines either side
  for (const y of [-240, 70]) R.box('floor_bits', [120, y - 4, 0], [880, y + 4, 0.3], 'paint_yellow');
  R.spot('park', 500, -85, { yaw: 0, r: 160 });
  // the workbench at the back, a board for tools above it
  R.prop('workbench', R.d - 49, -150, 0, 180);
  R.box('bench_wall', [R.d - 2.5, -250, 105], [R.d, -50, 205], 'panels');
  R.prop('drill', R.d - 40, -200, 78.8, 200, { solid: false });
  R.prop('toolbox', R.d - 30, -100, 78.8, 170, { solid: false });
  R.prop('spray_cans', R.d - 20, -45, 78.8, 190, { solid: false });
  R.prop('oil_tin', R.d - 55, -125, 78.8, 160, { solid: false });
  R.prop('clock', R.d - 2.4, -150, 240, 180);
  hangLamp(R, 'lamp_hanging', R.d - 60, -150, { lm: 2600, k: 3500, cone: 60 });
  // shelving and tools along the right wall
  stockedShelf(R, 'shelf_steel_big', 600, W - 37, -90, [['oil_tin', 'spray_cans', 'toolbox'], ['crate'], ['carton', 'crate_low'], ['carton']], { rows: 1, topClear: 60 });
  R.prop('tool_chest', 820, W - 22, 0, -90);
  R.prop('tool_cart', 870, 210, 0, -110);
  R.prop('generator', 340, W - 45, 0, -90);
  R.prop('jerrycan', 420, W - 15, 0, -80);
  R.prop('barrel', R.d - 32, W - 32, 0, 30);
  R.prop('barrel', R.d - 90, W - 30, 0, 75);
  R.prop('power_box', 150, -W + 21, 120, 90);
  R.prop('fire_alarm', 1.4, 180, 150, 0);
  // a stack of old tyres, shelves for the car's things on the left
  for (let i = 0; i < 4; i++) R.cyl('tyres', [140 + (i % 2) * 2, -285, 11 + i * 22], 21, 32, 'rubber_black', { n: 24 });
  R.block([108, -317, 0], [174, -253, 88], 1);
  for (let i = 0; i < 2; i++) stockedShelf(R, 'shelf_steel_narrow', 780 + i * 62, -W + 26, 90, [['jug', 'cleaner_5l'], HOUSE, ['oil_tin', 'spray_cans'], ['carton'], null], { rows: 1 });
  // the lights
  for (const x of [230, 520, 810]) for (const y of [-210, 60]) batten(R, x, y, { lm: 5200, shadow: x === 520 });
  // a ladder hung on the left wall
  for (const z of [192, 228]) R.box('ladder', [230, -W + 2, z], [560, -W + 7, z + 5], 'steel');
  for (let x = 245; x < 560; x += 28) R.cyl('ladder', [x, -W + 4.5, 212.5], 31, 1.3, 'steel', { n: 8 });
  for (const x of [270, 520]) R.box('ladder', [x - 3, -W, 186], [x + 3, -W + 9, 192], 'black_matte');
  // tools on the board over the bench (spanners, a hammer, screwdrivers, a saw)
  const tb = F(R.d - 2.5, -150, 180);          // local x: out of the board, local y: across it (room -y)
  for (let i = 0; i < 7; i++) R.fb('tools', tb, [0.5, -85 + i * 6, 150 - i * 1.5], [1.1, -82.5 + i * 6, 170 + i * 1.5], 'chrome');
  R.fb('tools', tb, [0.5, -25, 140], [2.5, -22, 168], 'door_wood'); R.fb('tools', tb, [0.5, -29, 168], [3.5, -18, 172], 'steel');
  for (let i = 0; i < 4; i++) { R.fc('tools', tb, [2, 0 + i * 7, 180], 10, 1.2, i % 2 ? 'paint_yellow' : 'paint_red', { n: 8 }); R.fc('tools', tb, [2, 0 + i * 7, 169], 12, 0.35, 'chrome', { n: 6 }); }
  R.fb('tools', tb, [0.5, 40, 120], [0.8, 85, 132], 'steel'); R.fb('tools', tb, [0.5, 32, 121], [2.5, 42, 131], 'door_wood');
  for (const [a, b] of [[-90, -88], [88, 90]]) R.fb('tools', tb, [0, a, 105], [3, b, 205], 'steel');
  // a trolley jack by the bay, an oil tray where the engine stands, a battery, an extinguisher by the door
  R.box('jack', [255, 128, 6], [335, 152, 18], 'paint_red');
  for (const [x, y] of [[262, 124], [262, 156], [328, 124], [328, 156]]) R.cyl('jack', [x, y, 5], 4, 5, 'black_matte', { axis: 'y', n: 12 });
  R.cyl('jack', [262, 140, 22], 4, 7, 'steel', { n: 14 }); R.cyl('jack', [385, 140, 19], 100, 1.6, 'paint_red', { axis: 'x', n: 8 });
  R.block([255, 120, 0], [335, 160, 25], 1);
  R.box('floor_bits', [700, -125, 0], [780, -45, 1.5], 'black_matte');
  R.box('battery', [R.d - 120, -230, 0], [R.d - 93, -213, 19], 'black_matte');
  R.cyl('battery', [R.d - 114, -226, 20], 2, 1.1, 'paint_red', { n: 8 }); R.cyl('battery', [R.d - 99, -226, 20], 2, 1.1, 'black_matte', { n: 8 });
  extinguisher(R, F(0, 0, 0), 330);

  R.shot('in', [70, 255, 165], [700, -150, 80]);
  R.shot('bench', [500, 100, 175], [990, -150, 90]);
  R.shot('shutter', [900, -100, 170], [0, -100, 120]);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ the bank

// A banking hall of 1924: walls of pale stone with fluted pilasters over a green marble foot, four marble columns with gilded capitals under a
// coffered ceiling, the tellers' line in green and cream marble and bronze across the back with one window open, and the vault's round door behind
// it. Everything you see of the building is our own models (catalog.mjs: b...); the plain walls behind them are what you bump into.
function bank() {
  const R = new Room('bank', 'BANK', { w: 1100, d: 1300, h: 460, ev: 6.7, wb: 5200, kind: 'bank' });
  const W = 550, D = R.d, still = { solid: false };
  const front = F(0, 0, 0), back = F(D, 0, 180), left = F(0, -W, 90), right = F(0, W, -90);          // (on them: left ly = -x, right ly = x, back ly = -y)
  const holes = { front: [], back: [], left: [], right: [] };
  holes.front.push(entryDoor(R, 'front', 0, { glass: true, frame: 'bronze_dark' }));
  for (const s of [-1, 1]) holes.front.push(windowIn(R, 'front', s < 0 ? -500 : 140, s < 0 ? -140 : 500, 70, 380, { frame: 'bronze_dark', sill: false, nits: 1000, light: 0.5, transom: 300 }));
  for (const [a0, a1] of [[200, 420], [520, 740]]) for (const w of ['left', 'right']) holes[w].push(windowIn(R, w, a0, a1, 320, 420, { frame: 'bronze_dark', sill: false, nits: 900, light: 0.6 }));
  holes.back.push({ a0: -150, a1: 150, z0: 0, z1: 290, block: true });          // (the vault's ring is let into the wall)
  shell(R, { floor: 'grout', floorTop: -2.1, ceiling: 'plaster_ivory', walls: { front: 'grout', back: 'grout', left: 'grout', right: 'grout' }, holes, skirting: false });
  R.box('vault', [D + 43, -170, -2], [D + 46, 170, 300], 'black_matte');

  // the stone of the walls and the floor
  R.prop('bfloor', D / 2, 0, -2, 0, still);
  R.prop('bwall_front', 3.5, 0, 0, 0, still); R.prop('bwall_back', D - 5.2, 0, 0, 180, still);
  R.prop('bwall_left', D / 2, -W - 0.8, 0, 90, still); R.prop('bwall_right', D / 2, W + 0.8, 0, -90, still);
  for (const y of [-95, 95]) R.hang('bcap_flat', front, y, 385, { off: 0 });
  for (const y of [-198, 198]) R.hang('bcap_flat', back, y, 385, { off: 0 });
  for (const x of [84, 470, 856]) { R.hang('bcap_flat', left, -x, 385, { off: 0 }); R.hang('bcap_flat', right, x, 385, { off: 0 }); }
  // four columns under the beams
  for (const x of [330, 720]) for (const y of [-330, 330]) {
    R.prop('bcolumn', x, y, 0, 0, still); R.prop('bcapital', x, y, 372, 0, still);
    R.block([x - 42, y - 42, 0], [x + 42, y + 42, R.h], 1);
  }
  // the ceiling: a cornice, beams, and coffers between them, each with a lantern, a small lamp or a flower in it
  R.prop('bcornice', D / 2, 0, 426, 0, still); R.prop('bbeams', D / 2, 0, 429.4, 0, still);
  const lantern = (x, y) => {
    R.prop('bmedal', x, y, 457.8, 0, still); R.prop('bpendant', x, y, 231.8, x < 400 ? 0 : 90, still);
    R.lamp({ type: 'spot', at: [x, y, 228], look: [x, y, 0], lm: 2700, k: 3100, reach: 1300, cone: 80, soft: 16, shadow: true });
    R.lamp({ type: 'spot', at: [x, y, 358], look: [x, y, 460], lm: 1500, k: 3100, reach: 700, cone: 76, soft: 14, shadow: true });
  };
  const small = (x, y, lm, o) => downlight(R, x, y, { lm, k: 3200, cone: 52, trim: 'bronze', ...o });
  const cx = [93, 243, 433.5, 616.5, 823.7, 1007, 1190.3];
  cx.forEach((x, i) => {
    for (const y of [-437, -212, 0, 212, 437]) {
      const wide = Math.abs(y) < 400, long = i > 1;
      R.prop(long ? (wide ? 'bcoffer_a' : 'bcoffer_b') : wide ? 'bcoffer_c' : 'bcoffer_d', x, y, 431, 0, still);
      if ((i === 1 || i === 3) && Math.abs(y) === 212) lantern(x, y);
      else if (y === 0 && (i === 1 || i === 3)) small(x, y, 700, { shadow: true });
      else if (i > 4 && y !== 0) small(x, y, Math.abs(y) === 212 ? 1500 : 1150, { shadow: i === 5, cone: 60, k: 4500 });          // (over the people who work here)
      else if (i === 6 && y === 0) for (const s of [-1, 1]) small(x + 18, s * 42, 520, { shadow: s > 0, cone: 44 });          // (on the vault's door)
      else if (i === 4 && Math.abs(y) === 212) R.prop('fspeaker', x, y, 458.8, 0, still);
      else R.prop('brosette', x, y, 453.4, (i * 90 + y) % 360, still);
    }
  });
  // lamps on the pilasters
  const sconce = (f, ly) => {
    R.hang('bsconce', f, ly, 203, { off: 10.4 });
    const p = fpt(f, 37.5, ly, 230);
    R.glow([p[0] - 1.6, p[1] - 1.6, p[2] - 4], [p[0] + 1.6, p[1] + 1.6, p[2] + 4], [1, 0.8, 0.55], 6000);
    R.lamp({ type: 'point', at: p, lm: 430, k: 2900, reach: 520, soft: 2.4, shadow: true });
  };
  for (const x of [84, 470, 856]) { sconce(left, -x); sconce(right, x); }

  // the tellers' line, its glass, and the lamps under its cornice
  R.prop('bcounter', 965.5, 0, 0, 180, still); R.prop('bcounter_glass', 944, 0, 136.2, 180, still);
  R.block([925, -W, 0], [1010, W, 306], 1);
  for (const y of [-300, 0, 300]) R.lamp({ type: 'rect', at: [944, y, 249], look: [944, y, 0], lm: 1300, k: 3400, reach: 520, w: 100, h: 6, shadow: true });
  for (const y of [-275, 275]) R.lamp({ type: 'rect', at: [990, y, 316], look: [1240, y, 452], lm: 6000, k: 4500, reach: 800, w: 480, h: 8, shadow: true });          // (a row of tubes along the top of it, out of sight, up at the staff's ceiling)
  const top = 106;
  R.prop('bnext', 929, 296, top, 180, still);
  R.prop('binsured', 927, 57, top, 186, still); R.prop('pinpad', 932, -46, top, 172, still);
  for (const [y, k] of [[-300, 0], [0, 1], [300, 2]]) {
    R.prop('bmonitor', 976, y + 38, top, k === 1 ? -14 : 6, still); R.prop('bkeys', 996, y + 30, top, k === 1 ? -8 : 3, still);
    R.prop('bnotes', 968, y - 34, top, k === 2 ? 12 : -6, still);
    if (k) R.prop('bstamps', 985, y - 62, top, 30 * k, still); else R.prop('bpens', 987, y - 60, top, 0, still);
    if (k !== 1) R.prop('bchair_exec', k ? 1056 : 1098, y + (k ? 4 : -48), 0, k ? 158 : 226, { solid: false, scale: 0.88 });
  }
  R.prop('btray', 972, 168, top, 4, still); R.prop('btray_clear', 974, -148, top, -5, still); R.prop('bcalc', 992, -20, top, 8, still); R.prop('bpens', 980, 84, top, 0, still);
  R.prop('bplant_white', 968, -205, top, 40, { scale: 0.42, solid: false });
  R.spot('teller', 860, 0, { yaw: 0, r: 85 });
  R.spot('clerk', 1045, 0, { yaw: 180, r: 40 });

  // the vault
  R.prop('bvault', D - 10, 0, 0, 180, still); R.prop('bvaultdoor', D - 2, 2.5, 35, 180, still);
  R.fblock(F(D, 0, 180), [0, -150, 0], [40, 150, 290], 0);
  R.hang('bclock', back, 0, 334, { off: 2.7 });
  R.hang('fkeypad', back, -243, 138, { off: 2.5 }); R.hang('fdome', back, 0, 392, { off: -40 });

  // the staff's side: filing cabinets, a plant, the copier, the water, a desk to sit down at with somebody
  R.prop('bfiles', 1085, -W + 31, 0, 90); R.prop('bfiles', 1133, -W + 31, 0, 90); R.prop('bfiles', 1205, -W + 31, 0, 90);
  for (const y of [-516, -469]) R.prop('bfiles', D - 31, y, 0, 180);
  R.prop('bfiles_open', D - 44.5, -421, 0, 180); R.prop('bfiles', D - 31, -374, 0, 180);
  R.prop('books', D - 28, -478, 140, 170, { scale: 0.7, solid: false }); R.prop('btray', D - 30, -372, 140, 176, still); R.prop('books', 1098, -W + 28, 140, 84, { scale: 0.6, solid: false });
  R.prop('bplant_white', D - 38, -285, 0, 25, {}); R.prop('bcooler', D - 27, 262, 0, 180, {});
  R.prop('bprinter', D - 34, 372, 0, 180, {}); R.prop('bshredder', D - 18, 446, 0, 180, {}); R.prop('bfiles', D - 31, 498, 0, 180);
  R.prop('bplant_white', D - 32, 498, 140, 200, { scale: 0.5, solid: false });
  R.prop('bdesk', 1130, 395, 0, 90); R.prop('bchair_captain', 1122, 319, 0, 92, { scale: 0.9 }); R.prop('bchair_captain', 1118, 474, 0, -82, { scale: 0.9 });
  R.prop('bmonitor_b', 1119, 417, 80.2, -92, still); R.prop('bkeys', 1121, 368, 80.2, -91, still); R.prop('bcalendar', 1066, 402, 80.2, -78, still); R.prop('bpens', 1196, 378, 80.2, 0, still);
  R.prop('btray_clear', 1064, 372, 80.2, 95, still); R.prop('blamp_desk', 1186, 410, 80.2, 200, still); R.prop('bcalc', 1170, 371, 80.2, -84, still);
  { const a = glowAt('blamp_desk', 1186, 410, 80.2, 200); R.lamp({ type: 'spot', at: [a[0], a[1], 108], look: [a[0] - 6, a[1] - 10, 0], lm: 320, k: 2800, reach: 420, cone: 62, soft: 4, shadow: true }); }
  R.prop('bbin', 1192, 330, 0, 0, still); R.prop('bcarpet', 1140, 392, 0.2, 90, { scale: [1.1, 0.92, 1], solid: false });

  // the customers' side: desks to write at, the rope posts, benches, a leather sofa and chairs round a table, palms, the cash machine
  for (const y of [-185, 185]) { R.prop('bwrite', 525, y, 0, 90, still); R.block([445, y - 32, 0], [605, y + 32, 106], 1); }
  R.prop('bqueue', 790, 285, 0, 180, still); R.prop('bqueue', 790, -285, 0, 0, still);
  for (const [a, b] of [[-420, -270], [-270, -150], [150, 270], [270, 420]]) R.block([786, a, 0], [794, b, 95], 1);
  R.prop('brunner', 388, 0, 0.2, 90, still);
  R.box('floor_bits', [5, -80, 0.2], [125, 80, 1.0], 'bronze_dark'); R.box('floor_bits', [7, -78, 1.0], [123, 78, 1.6], 'mat');
  for (const x of [215, 445, 615]) R.prop('bbench', x, -W + 35.5, 0, 90, { scale: [1.1, 1.05, 1.38] });
  R.hang('bposter_light', left, -310, 158, { off: 2.6 }); R.hang('bposter_car', left, -630, 158, { off: 2.6 });
  R.prop('bcarpet', 430, 452, 0.2, 90, still);
  R.prop('bsofa', 430, W - 59, 0, -90); R.prop('btable', 430, 396, 1.4, 91);
  R.prop('bmags', 414, 393, 44.2, -94, still); R.prop('bplant_white', 471, 402, 44.2, 60, { scale: 0.3, solid: false });
  R.prop('jplinth', 742, W - 32, 0.2, -90); R.prop('bbust', 742, W - 32, 90.2, -90, { scale: 0.82, solid: false });
  R.prop('barmchair', 245, 404, 0.2, -14); R.prop('barmchair', 615, 404, 0.2, 191);
  R.hang('bposter_home', right, 630, 158, { off: 2.6 }); R.hang('brates', right, 310, 160, { off: 2.6 });
  for (const [x, y, a, s] of [[82, -468, 20, 0.86], [82, 468, 200, 0.8], [862, -484, 130, 0.84], [862, 484, 290, 0.88]]) { R.prop('bplanter', x, y, 0.2, 0); R.prop('bpalm', x, y, 50.5 - 33.8 * s + 1, a, { scale: s, solid: false }); }
  R.prop('bleaflets', 668, -470, 0.2, 35); R.prop('bnotice', 172, -132, 0.2, 172); R.prop('bbin', 600, -240, 0.2, 0, still);
  R.fprop('batm', right, 27.2, 155, 0.2, 0, still); R.fprop('atm', right, 19, 155, 10.2, 0, { scale: [1, 1, 1.036], solid: false });
  R.fblock(right, [0, 116, 0], [54, 194, 198], 1);
  { const p = fpt(right, 30, 155, 174); R.lamp({ type: 'rect', at: p, look: [p[0], p[1] - 6, 0], lm: 420, k: 4000, reach: 260, w: 40, h: 5, shadow: true }); }          // (over its keys)

  // what the building has to have
  extinguisher(R, left, -122);
  R.hang('fpull', left, -28, 118, { off: 2.4 }); R.hang('fstrobe', left, -28, 226, { off: 2.4 }); R.hang('fswitch', right, 26, 112, { off: 2.4 }); R.hang('ftherm', right, 1046, 148, { off: 2.4 });
  R.hang('fexit', front, 0, 284, { off: 2.4 }); R.hang('femergency', left, -142, 330, { off: 2.4 }); R.hang('femergency', right, 142, 330, { off: 2.4 }); R.hang('fgrille_b', left, -782, 42, { off: 2.4 }); R.hang('fgrille_b', right, 782, 42, { off: 2.4 });
  for (const [f, ly] of [[left, -372], [left, -1010], [right, 228], [right, 1010], [back, 306], [back, -330]]) R.hang('fsocket', f, ly, 42, { off: 2.4 });
  R.hang('fdata', back, 330, 42, { off: 2.4 });
  for (const x of [168, 525, 915.3]) for (const y of [-212, 212]) R.prop('fsprinkler', x, y, 426, 0, still);
  for (const [x, y] of [[330, 60], [720, -60], [1098.7, 60]]) R.prop('fsmoke', x, y, 427.6, 0, still);
  R.prop('camera', 40, W - 26, 396, -40, still); R.prop('camera', 40, -W + 26, 396, 40, still); R.prop('camera', D - 40, W - 26, 396, -140, still);

  // where people have stood and walked for a hundred years
  for (const [x, y, w, a] of [[872, 0, 210, 0], [872, -300, 170, 40], [872, 300, 170, 200], [180, 0, 230, 90], [560, -30, 260, 10], [700, 150, 240, 120]]) R.mark('scuffs_floor', F(x, y, a), 0, 0, 0, w, w * 0.7, { up: true, deep: 8 });

  // the afternoon sun through the big windows, across the marble
  for (const s of [-1, 1]) sunIn(R, 'front', s < 0 ? -500 : 140, s < 0 ? -140 : 500, 70, 380, [0.74, 0.30, -0.60], 2600);

  // who is there: two more who work there, someone at a window, someone waiting their turn, someone filling in a form, two sitting down
  R.person('Idle_Counter', 1042, -296, 180, { staff: true }); R.person('Sit_Type', 1121, 321, 91, { staff: true });
  R.person('Idle_Clasp', 862, -300, 3, { z: 0.2 }); R.person('Idle_Clasp', 742, 116, -9, { z: 0.2 }); R.person('Idle_Write', 500, -237, 90, { z: 0.2 });
  R.person('Sit_Wait', 472, -W + 39, 90, { z: 0.2 }); R.person('Sit_Wait', 394, W - 61, -88, { z: 0.6 });

  R.shot('in', [70, 0, 165], [900, 0, 160]);
  R.shot('counter', [780, -160, 170], [1000, 60, 140]);
  R.shot('hall', [890, 215, 172], [120, -290, 150]);
  R.shot('sofa', [560, 215, 165], [330, 560, 90]);
  R.shot('vault', [905, -40, 170], [1300, 0, 170], 60);
  R.shot('staff', [1035, -330, 168], [1250, 430, 95]);
  R.shot('atm', [228, 262, 165], [150, 560, 122], 62);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ out

export function design() { return [shop(), apartment(), gym(), garage(), bank(), ...designMore()]; }
export const fronts = () => designFronts();

export function interiorsJson(rooms) {
  const used = new Set();
  for (const R of rooms) for (const p of [...R.props, ...(R.bobs || []).map(b => ({ key: b.prop }))]) if (p.key) used.add(p.key);          // (a town's own parts have no model of their own)
  for (const k of ALWAYS) used.add(k);
  const cat = catalogJson().models;
  const models = {};
  for (const k of [...used].sort()) models[k] = cat[k];
  const surfaces = {};
  const usedS = new Set();
  for (const R of rooms) for (const shapes of Object.values(R.pieces)) for (const s of shapes) usedS.add(s.s);
  for (const k of used) for (const s of SIZES[k]?.wears || []) usedS.add(s);          // (parts of our own models that wear one of the rooms' surfaces)
  for (const k of [...usedS].sort()) {
    const sf = SURFACES[k];
    const o = { maps: surfaceMaps(sf), size: sf.size ?? 2 };
    for (const f of ['color', 'rough', 'metal', 'bump', 'double', 'alpha', 'glow', 'lift', 'detail', 'detail_tile', 'detail_bump', 'marks', 'marks_tile', 'dust', 'wear', 'vary', 'fuzz', 'gem']) if (sf[f] !== undefined) o[f] = sf[f];
    surfaces[k] = o;
  }
  const marks = {};
  for (const k of [...new Set(rooms.flatMap(R => (R.marks || []).map(m => m.key)))].sort()) marks[k] = MARKS[k];
  const out = { models, surfaces, marks, pictures: { ...PICTURES }, rooms: {} };
  for (const R of rooms) {
    out.rooms[R.name] = { pieces: R.pieces };
    if (R.sea !== undefined) { const g = R.grounds[0]; (out.seas ||= {})[R.kind] = { z: R.sea, ground: { x0: g.x0, y0: g.y0, d: g.d, nx: g.nx, h: g.h } }; }          // (what the sea's paint is made from)
  }
  return out;
}

// The file: a line for each shape (a number to a line would make the towns' ground half a million of them).
export function interiorsText(j) {
  const L = ['{', ' "models": ' + JSON.stringify(j.models, null, 1).replace(/\n/g, '\n ') + ',', ' "surfaces": {', Object.entries(j.surfaces).map(([k, v]) => `  ${c(k)}: ${JSON.stringify(v)}`).join(',\n'), ' },', ' "marks": ' + JSON.stringify(j.marks || {}) + ',', ' "pictures": ' + JSON.stringify(j.pictures || {}) + ','];
  if (j.seas) L.push(` "seas": ${JSON.stringify(j.seas)},`);
  L.push(' "rooms": {', Object.entries(j.rooms).map(([k, v]) => `  ${c(k)}: { "pieces": {\n` + Object.entries(v.pieces).map(([p, shapes]) => `   ${c(p)}: [\n${shapes.map(q => '    ' + JSON.stringify(q)).join(',\n')}\n   ]`).join(',\n') + '\n  } }').join(',\n'), ' }', '}');
  return L.join('\n') + '\n';
}

export const c = s => JSON.stringify(s);
export const camel = n => n.split('_').map(w => w.charAt(0).toUpperCase() + w.slice(1)).join('');
export const f1 = v => { const r = r1(v); return (Number.isInteger(r) ? r.toFixed(1) : String(r)) + 'f'; };
const f3 = v => { const r = Math.round(v * 1000) / 1000; return (Number.isInteger(r) ? r.toFixed(1) : String(r)) + 'f'; };

// areas: towns whose surfaces' colours go in the list too.
export function dataHeader(rooms, fronts, areas = []) {
  const all = [...rooms, ...fronts];
  const L = [];
  L.push('// Sunset City\'s interiors: where everything goes. Made by unreal/tools/interiors/rooms.mjs (do not change it here: change that and run it).');
  L.push('// Unreal\'s numbers: cm, from the room\'s door (x into the room, y across, z up). SunsetCityInteriors.cpp builds the rooms from it.');
  L.push('#pragma once');
  L.push('');
  L.push('namespace SunsetInteriorData');
  L.push('{');
  L.push('\tstruct FProp { const char* Model; float X, Y, Z, Yaw, SX, SY, SZ; int Take; };          // Take: goes when that thing (case, loot or safe) is taken, or -1');
  L.push('\tstruct FBlock { float X0, Y0, Z0, X1, Y1, Z1; int Kind; };          // Kind 0: a wall (stops the camera too), 1: furniture');
  L.push('\tstruct FLamp { int Type; float X, Y, Z, Pitch, Yaw, Lumens, Kelvin, Reach, Cone, W, H, Soft; bool bShadow, bWindow; };          // Type 0 point, 1 spot, 2 panel, 3 the sun through a window; Soft: how big what shines is');
  L.push('\tstruct FGlow { float X0, Y0, Z0, X1, Y1, Z1, R, G, B, Nits; bool bWindow; };');
  L.push('\tstruct FSpot { const char* Kind; float X, Y, Z, Yaw, Radius; };');
  L.push('\tstruct FMark { const char* Name; float X, Y, Z, Pitch, Yaw, W, H, Deep; };          // painted, spilt or scuffed on what is behind it (looked at along -x of its own frame)');
  L.push('\tstruct FFolk { const char* Move; float X, Y, Z, Yaw; bool bStaff; };          // someone who is in there: what they do, and whether they work there');
  L.push('\tstruct FSurface { const char* Name; float R, G, B, Rough, Metal; };          // a wall\'s or floor\'s colour on its own (linear), if its material is missing');
  L.push('\tstruct FRoom');
  L.push('\t{');
  L.push('\t\tconst char* Name; const char* Title; const char* Kind; float SizeX, SizeY, SizeZ, EV, WB, SpawnX, SpawnY, SpawnYaw, DoorY;');
  L.push('\t\tconst char* const* Pieces; int NumPieces; const FProp* Props; int NumProps; const FBlock* Blocks; int NumBlocks;');
  L.push('\t\tconst FLamp* Lamps; int NumLamps; const FGlow* Glows; int NumGlows; const FSpot* Spots; int NumSpots; const FMark* Marks; int NumMarks; const FFolk* Folk; int NumFolk;');
  L.push('\t};');
  L.push('');
  const T = { point: 0, spot: 1, rect: 2, sun: 3 };
  for (const R of all) {
    const n = camel(R.name);
    const pieces = Object.keys(R.pieces).filter(k => R.pieces[k].length).sort();
    L.push(`\tstatic const char* const ${n}Pieces[] = { ${pieces.map(p => c(`SCR_${R.name}_${p}_X`)).join(', ')} };`);
    if (R.props.length) {
      L.push(`\tstatic const FProp ${n}Props[] = {`);
      for (const p of R.props) L.push(`\t\t{ ${c(`SCM_${p.key}_X`)}, ${[...p.at, p.yaw, ...p.scale].map(f1).join(', ')}, ${p.take} },`);
      L.push('\t};');
    }
    if (R.blocks.length) {
      L.push(`\tstatic const FBlock ${n}Blocks[] = {`);
      for (const b of R.blocks) L.push(`\t\t{ ${[...b.min, ...b.max].map(f1).join(', ')}, ${b.kind} },`);
      L.push('\t};');
    }
    if (R.lamps.length) {
      L.push(`\tstatic const FLamp ${n}Lamps[] = {`);
      for (const l of R.lamps) L.push(`\t\t{ ${T[l.type]}, ${[...l.at, l.pitch, l.yaw, l.lm, l.k, l.reach, l.cone, l.w, l.h, l.soft].map(f1).join(', ')}, ${l.shadow}, ${l.window} },`);
      L.push('\t};');
    }
    if (R.glows.length) {
      L.push(`\tstatic const FGlow ${n}Glows[] = {`);
      for (const g of R.glows) L.push(`\t\t{ ${[...g.min, ...g.max, ...g.color, g.nits].map(f1).join(', ')}, ${g.window} },`);
      L.push('\t};');
    }
    if ((R.marks || []).length) {
      L.push(`\tstatic const FMark ${n}Marks[] = {`);
      for (const m of R.marks) L.push(`\t\t{ ${c(`SCD_${m.key}_X`)}, ${[...m.at, m.pitch, m.yaw, m.w, m.h, m.deep].map(f1).join(', ')} },`);
      L.push('\t};');
    }
    if (R.spots.length) {
      L.push(`\tstatic const FSpot ${n}Spots[] = {`);
      for (const s of R.spots) L.push(`\t\t{ ${c(s.kind)}, ${[...s.at, s.yaw, s.r].map(f1).join(', ')} },`);
      L.push('\t};');
    }
    if ((R.folk || []).length) {
      L.push(`\tstatic const FFolk ${n}Folk[] = {`);
      for (const p of R.folk) L.push(`\t\t{ ${c(p.move)}, ${[...p.at, p.yaw].map(f1).join(', ')}, ${p.staff} },`);
      L.push('\t};');
    }
    L.push('');
  }
  const usedS = [...new Set([...all, ...areas].flatMap(R => Object.values(R.pieces).flatMap(shapes => shapes.map(s => s.s))))].sort();
  L.push('\tstatic const FSurface Surfaces[] = {');
  for (const k of usedS) { const t = surfaceTone(SURFACES[k]); L.push(`\t\t{ ${c('SCS_' + k + '_X')}, ${[...t.color, t.rough, t.metal].map(f3).join(', ')} },`); }
  L.push('\t};');
  L.push('');
  for (const [name, list] of [['Rooms', rooms], ['Fronts', fronts]]) {
    L.push(name === 'Rooms' ? '' : '\t// what each kind of place looks like from the street (x 0: the building\'s wall; y 0: the middle of the doorway): SunsetCityDoors.cpp');
    L.push(`\tstatic const FRoom ${name}[] = {`);
    for (const R of list) {
      const n = camel(R.name), sp = R.spawn || { at: [0, 0], yaw: 0 };
      const cnt = (a, len) => (len ? `${n}${a}, UE_ARRAY_COUNT(${n}${a})` : 'nullptr, 0');
      L.push(`\t\t{ ${c(R.name)}, ${c(R.title)}, ${c(R.kind)}, ${[R.d, R.w, R.h, R.ev, R.wb || 0, sp.at[0], sp.at[1], sp.yaw, R.doorY || 0].map(f1).join(', ')},`);
      L.push(`\t\t  ${cnt('Pieces', 1)}, ${cnt('Props', R.props.length)}, ${cnt('Blocks', R.blocks.length)}, ${cnt('Lamps', R.lamps.length)}, ${cnt('Glows', R.glows.length)}, ${cnt('Spots', R.spots.length)}, ${cnt('Marks', (R.marks || []).length)}, ${cnt('Folk', (R.folk || []).length)} },`);
    }
    L.push('\t};');
  }
  L.push('}');
  return L.join('\n') + '\n';
}

// What the browser preview draws: each room from its shots.
export function previewViews(rooms, fronts, made, builtDir, srcDir, w = 960, h = 600) {
  const root = commonRoot(builtDir, srcDir), url = p => fileUrl(root, path.resolve(builtDir, p));
  const byToken = Object.fromEntries(made.map(m => [m.token, url(m.path)]));
  const views = [];
  for (const R of [...rooms, ...fronts]) {
    const items = [];
    for (const p of Object.keys(R.pieces)) { const t = `SCR_${R.name}_${p}_X`; if (byToken[t]) items.push({ gltf: byToken[t], at: [0, 0, 0] }); }
    for (const p of R.props) { const t = `SCM_${p.key}_X`; if (byToken[t]) items.push({ gltf: byToken[t], at: p.at, yaw: p.yaw, scale: p.scale }); }
    const lights = R.lamps.map(l => ({ type: l.type, at: l.at, look: l.look, lm: l.lm, k: l.k, r: l.reach, cone: l.cone, shadow: l.shadow }));
    // (a front: by an afternoon sun)
    if (R.front) lights.push({ type: 'spot', at: [-900, -700, 1100], look: [0, 0, 120], lm: 2.2e6, k: 5600, r: 4000, cone: 30, shadow: true });
    // (a room: with its front's door in the doorway)
    if (!R.front && byToken[`SCR_front_${R.kind}_leaf_X`]) items.push({ gltf: byToken[`SCR_front_${R.kind}_leaf_X`], at: [0, R.doorY, 0] });
    const glows = R.glows.map(g => ({ min: g.min, max: g.max, color: g.color, nits: g.nits }));
    for (const s of R.shots) views.push({ name: `${R.name}-${s.name}`, w, h, ev: R.front ? 9.6 : R.ev, fill: R.front ? 1.6 : 0.35, camera: { at: s.at, look: s.look, fov: s.fov }, items, lights, glows });
  }
  return views;
}

// Everything there is: rooms, shop fronts, towns (areas.mjs, which is built out of this file, so it is only read once this one is done).
export async function everything() {
  const { designAreas, designParts, areaHeader } = await import('./areas.mjs');
  const rooms = design(), street = fronts(), areas = designAreas(), parts = designParts(), all = [...rooms, ...street, ...areas, parts];
  return { rooms, street, areas, parts, all, json: interiorsJson(all), header: dataHeader(rooms, street, [...areas, parts]), areaHeader: areaHeader(areas) };
}

async function main() {
  const { rooms, street, areas, parts, all, json, header, areaHeader } = await everything();
  const source = path.join(PLUGIN, 'Source', 'SunsetCityGame', 'Private');
  fs.writeFileSync(path.join(PLUGIN, 'Interiors', 'interiors.json'), interiorsText(json));
  fs.writeFileSync(path.join(source, 'SunsetCityInteriorData.h'), header);
  fs.writeFileSync(path.join(source, 'SunsetCityAreaData.h'), areaHeader);
  for (const R of all) console.log(`${R.name.padEnd(15)} ${Object.keys(R.pieces).length} pieces, ${R.props.length} things, ${R.lamps.length} lights, ${R.glows.length} glows, ${R.blocks.length} blocks${R.doors ? `, ${R.doors.length} doors` : ''}`);
  const unused = Object.keys(MODELS).filter(k => !json.models[k]), idle = Object.keys(SURFACES).filter(k => !json.surfaces[k]);
  if (unused.length) console.log('not used: ' + unused.join(' '));
  if (idle.length) console.log('surfaces not used: ' + idle.join(' '));
  if (process.argv[2] === '--views') {
    // --views <built folder> <downloads folder> <out.json>
    const { areaViews } = await import('./areas.mjs');
    const made = JSON.parse(fs.readFileSync(path.join(process.argv[3], 'made.json'), 'utf8')), built = path.resolve(process.argv[3]), src = path.resolve(process.argv[4]);
    fs.writeFileSync(process.argv[5], JSON.stringify([...previewViews(rooms, street, made, built, src), ...areaViews(areas, parts, street, made, built, src)]));
  }
}
if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) main().catch(e => { console.error(e); process.exit(1); });
