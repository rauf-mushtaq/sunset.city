// What the towns outside the city are built with (areas.mjs): shapes that are not boxes, buildings with real windows, roofs, palms, rocks,
// umbrellas and boats. All in Unreal's numbers (cm; x, y, z up).
import { Room, F, fpt, rad } from './rooms.mjs';
import { SURFACES } from './catalog.mjs';

const r1 = v => Math.round(v * 10) / 10;
const r0 = v => Math.round(v);
export const lerp = (a, b, t) => a + (b - a) * t;
export const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
export const smooth = t => { t = clamp(t, 0, 1); return t * t * (3 - 2 * t); };

// Smooth noise, the same every time (-1 to 1).
function hash2(x, y, seed) { let h = Math.imul(x | 0, 374761393) ^ Math.imul(y | 0, 668265263) ^ Math.imul(seed | 0, 1274126177); h = Math.imul(h ^ (h >>> 13), 1274126177); return ((h ^ (h >>> 16)) >>> 0) / 4294967296 * 2 - 1; }
export function noise(x, y, seed = 1) {
  const x0 = Math.floor(x), y0 = Math.floor(y), u = smooth(x - x0), v = smooth(y - y0);
  return lerp(lerp(hash2(x0, y0, seed), hash2(x0 + 1, y0, seed), u), lerp(hash2(x0, y0 + 1, seed), hash2(x0 + 1, y0 + 1, seed), u), v);
}
export const fbm = (x, y, seed = 1, n = 4) => { let a = 0, k = 0.5; for (let i = 0; i < n; i++) { a += k * noise(x, y, seed + i * 17); x *= 2.03; y *= 2.03; k *= 0.5; } return a; };

export function turn(v, yaw, pitch = 0, roll = 0) {          // (roll about x, then pitch, then yaw: as Unreal turns things)
  let [x, y, z] = v;
  const cr = Math.cos(rad(roll)), sr = Math.sin(rad(roll)); [y, z] = [y * cr + z * sr, -y * sr + z * cr];
  const cp = Math.cos(rad(pitch)), sp = Math.sin(rad(pitch)); [x, z] = [x * cp - z * sp, x * sp + z * cp];
  const cy = Math.cos(rad(yaw)), sy = Math.sin(rad(yaw)); return [x * cy - y * sy, x * sy + y * cy, z];
}

// ------------------------------------------------------------------------------------------------------------------ an area

// A town: pieces, things, blocks, lamps, glows and spots as a room has them, and what only a town has.
export class Area extends Room {
  constructor(name, title, o) {
    super(name, title, { w: 100, d: 100, h: 100, ev: 12, ...o });
    Object.assign(this, { area: true, doors: [], walks: [], cars: [], signs: [], ramps: [], spins: [], bobs: [], grounds: [] });
  }
  raw(piece, shape) { if (!SURFACES[shape.s]) throw new Error('no surface ' + shape.s); (this.pieces[piece] ||= []).push(shape); }
  // flat four-sided faces: quads: [[a, b, c, d], ...] (a three-sided one: c twice)
  quads(piece, quads, s) { this.raw(piece, { t: 'quads', s, p: quads.flat(2).map(r1) }); }
  // a skin over rings of points (each ring as many): smooth, closed round, its ends capped unless open
  loft(piece, rings, s, o = {}) { this.raw(piece, { t: 'loft', s, n: rings[0].length, p: rings.flat(2).map(r1), ...(o.open ? { open: true } : {}), ...(o.flat ? { flat: true } : {}) }); }
  // a pipe along a line, its radius along the way
  tube(piece, path, radii, sides, s, o) {
    const rings = [];
    let side = null;
    for (let i = 0; i < path.length; i++) {
      const a = path[Math.max(0, i - 1)], b = path[Math.min(path.length - 1, i + 1)];
      const d = [b[0] - a[0], b[1] - a[1], b[2] - a[2]], l = Math.hypot(...d) || 1, t = d.map(v => v / l);
      if (!side) side = Math.abs(t[2]) > 0.9 ? [1, 0, 0] : [-t[1], t[0], 0];
      const k = side[0] * t[0] + side[1] * t[1] + side[2] * t[2]; side = side.map((v, j) => v - k * t[j]); const m = Math.hypot(...side); side = side.map(v => v / m);
      const up = [t[1] * side[2] - t[2] * side[1], t[2] * side[0] - t[0] * side[2], t[0] * side[1] - t[1] * side[0]];
      const r = Array.isArray(radii) ? radii[i] : radii;
      rings.push(Array.from({ length: sides }, (_, j) => { const q = 2 * Math.PI * j / sides, c = Math.cos(q) * r, z = Math.sin(q) * r; return path[i].map((v, n) => v + side[n] * c + up[n] * z); }));
    }
    this.loft(piece, rings, s, o);
  }
  // a turned shape: [[radius, z], ...] round x, y
  lathe(piece, x, y, profile, sides, s, o) { this.loft(piece, profile.map(([r, z]) => Array.from({ length: sides }, (_, j) => { const q = 2 * Math.PI * (j + 0.5) / sides; return [x + Math.cos(q) * r, y + Math.sin(q) * r, z]; })), s, o); }
  // a box turned any way
  obox(piece, c, half, rot, s) {
    const P = (a, b, d) => turn([a * half[0], b * half[1], d * half[2]], rot.yaw || 0, rot.pitch || 0, rot.roll || 0).map((v, i) => v + c[i]);
    this.quads(piece, [
      [P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), P(1, -1, 1)], [P(-1, 1, -1), P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1)],
      [P(1, 1, -1), P(-1, 1, -1), P(-1, 1, 1), P(1, 1, 1)], [P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1)],
      [P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1)], [P(-1, 1, -1), P(1, 1, -1), P(1, -1, -1), P(-1, -1, -1)]], s);
  }
  // a bar from a to b (w thick)
  bar(piece, a, b, w, s) {
    const d = [b[0] - a[0], b[1] - a[1], b[2] - a[2]], l = Math.hypot(...d);
    this.obox(piece, a.map((v, i) => (v + b[i]) / 2), [l / 2, w / 2, w / 2], { yaw: Math.atan2(d[1], d[0]) / rad(1), pitch: Math.atan2(d[2], Math.hypot(d[0], d[1])) / rad(1) }, s);
  }
  // the outline [[x, z], ...] in a frame's own numbers, drawn from y0 to y1 (a gable roof)
  prism(piece, f, outline, y0, y1, s) {
    const n = outline.length, q = [];
    for (let i = 0; i < n; i++) { const a = outline[i], b = outline[(i + 1) % n]; q.push([fpt(f, a[0], y0, a[1]), fpt(f, b[0], y0, b[1]), fpt(f, b[0], y1, b[1]), fpt(f, a[0], y1, a[1])]); }
    for (const y of [y0, y1]) for (let i = 1; i + 1 < n; i++) q.push([outline[0], outline[i], outline[i + 1], outline[i + 1]].map(p => fpt(f, p[0], y, p[1])));
    this.quads(piece, q, s);
  }
  // Something made once (parts()) and put down many times. solid: [half length, half width, height] of what stops you, or nothing.
  part(name, x, y, z = 0, yaw = 0, o = {}) {
    const scale = Array.isArray(o.scale) ? o.scale : [o.scale ?? 1, o.scale ?? 1, o.scale ?? 1];
    this.props.push({ token: `SCR_area_parts_${name}_X`, part: name, at: [r1(x), r1(y), r1(z)], yaw: r1(yaw), scale, take: -1 });
    if (o.solid) {
      const c = Math.abs(Math.cos(rad(yaw))), s = Math.abs(Math.sin(rad(yaw))), [hx, hy, h] = o.solid;
      this.block([x - hx * c - hy * s, y - hx * s - hy * c, z], [x + hx * c + hy * s, y + hx * s + hy * c, z + h], 1);
    }
  }
  door(f, y, kind, front) { const p = fpt(f, 0, y, 0); this.doors.push({ at: p.map(r1), yaw: ((f.yaw % 360) + 360) % 360, kind, front: front || kind }); }
  sign(text, at, yaw, size, color) { this.signs.push({ text, at: at.map(r1), yaw, size, color }); }
  // what a slope is walked on: four corners
  ramp(a, b, c, d) { this.ramps.push([a, b, c, d].map(p => p.map(r1))); }
}

// The ground: heights on a grid (whole cm), and the height between them as its triangles have it.
export class Ground {
  constructor(x0, y0, d, nx, ny, h) { Object.assign(this, { x0, y0, d, nx, ny }); this.h = []; for (let j = 0; j < ny; j++) for (let i = 0; i < nx; i++) this.h.push(r0(h(x0 + i * d, y0 + j * d))); }
  at(x, y) {
    const u = clamp((x - this.x0) / this.d, 0, this.nx - 1.001), v = clamp((y - this.y0) / this.d, 0, this.ny - 1.001), i = Math.floor(u), j = Math.floor(v), a = u - i, b = v - j;
    const H = (p, q) => this.h[(j + q) * this.nx + i + p];
    return a >= b ? H(0, 0) + a * (H(1, 0) - H(0, 0)) + b * (H(1, 1) - H(1, 0)) : H(0, 0) + b * (H(0, 1) - H(0, 0)) + a * (H(1, 1) - H(0, 1));          // (cut from corner to corner)
  }
  shape(s) { return { t: 'grid', s, x0: this.x0, y0: this.y0, d: this.d, nx: this.nx, h: this.h }; }
}

// ------------------------------------------------------------------------------------------------------------------ buildings

// One wall of a building, 20 cm thick, with holes for its windows (the dark glass is the building's core, behind it). In its own frame: x 0 is
// its outside, x goes in, y along it (y0 to y1). rows: [{ z0, z1, sill, head, win: [[a, b], ...] }].
function face(R, piece, f, y0, y1, rows, o) {
  const B = (a, b, s) => R.fb(piece, f, a, b, s), wall = (a, b, s) => B([a[0], a[1] - 0.6, a[2] - 0.6], [b[0], b[1] + 0.6, b[2] + 0.6], s);          // (strips of wall lie over each other a little: no hairline of glass between them)
  for (const r of rows) {
    if (!r.win || !r.win.length) { wall([0, y0, r.z0], [20, y1, r.z1], r.s || o.s); continue; }
    const s = r.s || o.s;
    if (r.sill > r.z0) wall([0, y0, r.z0], [20, y1, r.sill], s);
    if (r.z1 > r.head) wall([0, y0, r.head], [20, y1, r.z1], s);
    let y = y0;
    for (const [a, b] of r.win) { if (a > y) wall([0, y, r.sill], [20, a, r.head], s); y = b; }
    if (y < y1) wall([0, y, r.sill], [20, y1, r.head], s);
    for (const [a, b] of r.win) {
      const fr = o.frame || 'paint_white', n = Math.max(1, Math.round((b - a) / 85));
      for (let i = 0; i <= n; i++) { const m = lerp(a, b - 5, i / n); B([10, m, r.sill], [16, m + 5, r.head], fr); }
      B([10, a, r.sill], [16, b, r.sill + 5], fr); B([10, a, r.head - 5], [16, b, r.head], fr);
      if (r.head - r.sill > 170) B([10, a, r.head - 60], [16, b, r.head - 56], fr);
      B([-6, a - 8, r.sill - 7], [10, b + 8, r.sill], o.trim || fr);
      const k = R.rand();
      if (!r.shop && k < 0.55) B([16.5, a + 5, r.head - 5 - (r.head - r.sill) * (0.2 + 0.7 * k)], [18.5, b - 5, r.head - 5], k < 0.2 ? 'cloth_white' : 'paint_cream');          // (a blind, part of the way down)
    }
  }
}

// A building: w along the street (y), d deep (x, in), floors above a ground floor g high. f: the middle of its front wall at the pavement,
// facing out along -x of the frame. o: s (walls), trim, accent, frame; door: [{ y, half, kind, front }] (the front goes on a plain bit of wall);
// ledge (shades over the windows), balcony (every nth window), round (a rounded corner's radius), fin (a tower over the middle), neon.
export function building(R, piece, f, o) {
  const W = o.w / 2, D = o.d, g = o.g ?? 400, fh = o.fh ?? 320, n = o.floors ?? 0, H = g + n * fh, r = o.round || 0, trim = o.trim || 'paint_white';
  const B = (a, b, s) => R.fb(piece, f, a, b, s);
  const doors = (o.door || []).map(q => ({ half: 150, ...q }));
  // windows along a stretch, evenly, not where a front goes
  const windows = (a, b, w, gap, keep = []) => {
    const out = [], N = Math.max(0, Math.floor((b - a - gap) / (w + gap))), step = N ? (b - a) / N : 0;
    for (let i = 0; i < N; i++) { const m = a + (i + 0.5) * step; if (!keep.some(k => m + w / 2 > k.y - k.half - 25 && m - w / 2 < k.y + k.half + 25)) out.push([m - w / 2, m + w / 2]); }
    return out;
  };
  const ww = o.win ?? 170, wg = o.gap ?? 130, ya = -W + r, yb = W - r;
  const upper = (a, b, back) => Array.from({ length: n }, (_, i) => { const z = g + i * fh; return { z0: z, z1: z + fh, sill: z + (o.balcony && !back ? 14 : 90), head: z + 255, win: windows(a, b, ww, back ? wg * 1.8 : wg, o.fin && !back && a === ya && b === yb ? [{ y: o.finY ?? 0, half: (o.finW ?? 90) + (o.balcony ? 25 : 0) }] : []) }; });
  const ground = { z0: 0, z1: g, sill: 55, head: Math.min(g - 90, 285), shop: true, s: o.base, win: o.blank ? [] : windows(ya, yb, o.shopWin ?? 260, 60, doors) };
  // the core (its outside is the glass)
  if (r) { B([20, ya, 0], [r, yb, H], 'glass_dark'); B([r, -W + 20, 0], [D - 20, W - 20, H], 'glass_dark'); } else B([20, -W + 20, 0], [D - 20, W - 20, H], 'glass_dark');
  const rows = [ground, ...upper(ya, yb)];
  face(R, piece, f, ya, yb, rows, { ...o, trim });
  const back = fpt(f, D, 0, 0), bf = F(back[0], back[1], f.yaw + 180, back[2]);
  face(R, piece, bf, -W, W, [{ z0: 0, z1: g, s: o.base }, ...upper(-W, W, true)], { ...o, trim });
  const sides = [];
  for (const e of [-1, 1]) {
    const p = fpt(f, D / 2, e * W, 0), sf = F(p[0], p[1], f.yaw - e * 90, p[2]);          // (its own x goes in from the side)
    const far = D / 2 - 20, near = D / 2 - Math.max(20, r), lo = e < 0 ? -far : -near, hi = e < 0 ? near : far;          // (the street is at its y + on one side, - on the other)
    face(R, piece, sf, lo, hi, [{ z0: 0, z1: g, s: o.base }, ...upper(lo, hi)], { ...o, trim });
    sides.push([sf, lo, hi]);
  }
  // rounded corners to the street: rings of wall with the glass between them
  if (r) for (const e of [-1, 1]) {
    const cy = e * (W - r), C = (z0, z1, rad2, s) => R.fc(piece, f, [r, cy, (z0 + z1) / 2], z1 - z0, rad2, s, { n: 28 });
    C(0, H, r - 14, 'glass_dark');
    C(0, g + 0.6, r, o.base || o.s);
    for (let i = 0; i < n; i++) { const z = g + i * fh; C(z, z + 90, r, o.s); C(z + 255, z + fh + 0.6, r, o.s); for (let k = 0; k < 5; k++) { const q = rad(180 - e * (10 + k * 18)); R.fc(piece, f, [r + Math.cos(q) * (r - 7), cy + Math.sin(q) * (r - 7), z + 172], 166, 4, o.frame || 'paint_white', { n: 6 }); } }
  }
  // shades over each row of windows, balconies
  for (let i = 0; i < n; i++) {
    const z = g + i * fh;
    if (o.ledge) {
      B([-46, ya, z + 262], [0, yb, z + 271], trim);
      if (r) for (const e of [-1, 1]) R.fc(piece, f, [r, e * (W - r), z + 266.5], 9, r + 46, trim, { n: 28 });
      for (const [sf, lo, hi] of sides) R.fb(piece, sf, [-46, lo, z + 262], [0, hi, z + 271], trim);
    }
    if (o.balcony) rows[i + 1].win.forEach(([a, b], k) => {
      if (k % o.balcony) return;
      B([-120, a - 20, z - 10], [0, b + 20, z + 6], trim); B([-120, a - 20, z + 6], [-112, b + 20, z + 78], o.rail || o.s);
      for (const y of [a - 20, b + 12]) B([-112, y, z + 6], [0, y + 8, z + 78], o.rail || o.s);
      B([-121, a - 21, z + 96], [-115, b + 21, z + 101], 'chrome'); for (const y of [a - 19, (a + b) / 2, b + 15]) B([-119, y, z + 78], [-116, y + 3, z + 96], 'chrome');
      if (R.rand() < 0.4) { const p = fpt(f, -62, (a + b) / 2, z + 6); R.prop('plastic_chair', p[0], p[1], p[2], f.yaw + 180 + (R.rand() - 0.5) * 60, { solid: false }); }
    });
  }
  // the ground floor's edge, a band over it, the parapet and what is on the roof
  { let y = ya; for (const q of [...doors].sort((a, b) => a.y - b.y)) { if (q.y - q.half > y) B([-5, y, 0], [0, q.y - q.half, 24], 'paint_dark'); y = q.y + q.half; } if (y < yb) B([-5, y, 0], [0, yb, 24], 'paint_dark'); }
  B([-14, ya, g - 26], [0, yb, g - 6], trim);
  const pr = o.parapet ?? 85;
  B([0, ya, H], [18, yb, H + pr], o.s); B([D - 18, -W, H], [D, W, H + pr], o.s); for (const e of [-W, W - 18]) B([r || 18, e, H], [D - 18, e + 18, H + pr], o.s);
  if (r) for (const e of [-1, 1]) { R.fc(piece, f, [r, e * (W - r), H + pr / 2], pr, r, o.s, { n: 28 }); R.fc(piece, f, [r, e * (W - r), H + pr + 5], 10, r + 6, trim, { n: 28 }); }
  B([-6, ya, H + pr], [24, yb, H + pr + 10], trim); B([D - 24, -W - 6, H + pr], [D + 6, W + 6, H + pr + 10], trim); for (const e of [-W - 6, W - 24]) B([r || -6, e, H + pr], [D + 6, e + 30, H + pr + 10], trim);
  B([r || 0, -W, H - 4], [D, W, H + 3], 'pavement'); if (r) B([0, ya, H - 4], [r, yb, H + 3], 'pavement');
  if (!o.bare) {
    const u = (x, y, a, b, h, s) => B([x, y, H], [x + a, y + b, H + h], s);
    u(D * 0.55, -W * 0.45, 260, 320, 250, o.s); u(D * 0.55 - 8, -W * 0.45 - 8, 276, 336, 258, trim); B([D * 0.55 - 3, -W * 0.45 + 90, H], [D * 0.55, -W * 0.45 + 180, H + 205], 'paint_grey');
    for (let i = 0; i < 3; i++) { const x = D * 0.32 + i * 170, y = W * 0.15 + (i % 2) * 210; u(x, y, 110, 130, 95, 'fridge_white'); R.fc(piece, f, [x + 55, y + 65, H + 97], 6, 42, 'paint_dark', { n: 16 }); B([x - 1, y + 10, H + 20], [x, y + 120, H + 84], 'paint_grey'); }
  }
  // a tower over the middle: steps up, with ribs
  if (o.fin) {
    const a = o.accent || trim, y = o.finY ?? 0, m = o.finW ?? 90, top = H + pr + (o.finUp ?? 260);
    B([-34, y - m, g], [30, y + m, top - 90], o.s); B([-40, y - m * 0.62, g], [36, y + m * 0.62, top - 35], a); B([-46, y - m * 0.3, g], [42, y + m * 0.3, top], trim);
    B([-52, y - 5, g + 20], [-46, y + 5, top + 120], 'chrome');
  }
  // a shade over the way in (a hotel's name stands on it)
  if (o.canopy) for (const q of doors) { B([-190, q.y - 270, 352], [0, q.y + 270, 374], trim); for (const e of [-262, 254]) R.fc(piece, f, [-180, q.y + e + 4, 176], 352, 5, 'chrome', { n: 10 }); if (o.neon) B([-193, q.y - 273, 356], [-190, q.y + 273, 364], o.neon); }
  if (o.neon) {
    const t = o.neon;
    B([-9, ya, H + pr - 14], [0, yb, H + pr - 6], t); B([-18, ya, g - 6], [-10, yb, g + 2], t);
    if (r) for (const e of [-1, 1]) { R.fc(piece, f, [r, e * (W - r), H + pr - 10], 8, r + 9, t, { n: 28 }); R.fc(piece, f, [r, e * (W - r), g - 2], 8, r + 14, t, { n: 28 }); }
    if (o.fin) for (const e of [-1, 1]) { const y = (o.finY ?? 0) + e * (o.finW ?? 90) * 0.62; B([-43, y - 3, g + 30], [-37, y + 3, H + pr + (o.finUp ?? 260) - 40], t); }
  }
  // what stops you, and the doors
  R.fblock(f, [0, -W, -60], [D, W, H + pr], 0);
  for (const q of doors) R.door(f, q.y, q.kind, q.front);
  return { H, top: H + pr };
}

// A house of one floor with a pitched roof. o: s, roof, trim, w, d, h; door: { y, kind }.
export function house(R, piece, f, o) {
  const W = o.w / 2, D = o.d, h = o.h ?? 345, s = o.s, trim = o.trim || 'paint_white', up = o.up ?? 210, B = (a, b, m) => R.fb(piece, f, a, b, m);
  const dy = o.door.y ?? 0, half = o.door.half ?? 150, row = win => [{ z0: 0, z1: h, sill: 95, head: 235, win }];
  B([20, -W + 20, 0], [D - 20, W - 20, h], 'glass_dark');
  const front = []; for (const [a, b] of [[-W, dy - half - 20], [dy + half + 20, W]]) if (b - a > 260) front.push([(a + b) / 2 - 95, (a + b) / 2 + 95]);
  face(R, piece, f, -W, W, row(front), { s, trim });
  const bp = fpt(f, D, 0, 0); face(R, piece, F(bp[0], bp[1], f.yaw + 180, bp[2]), -W, W, row([[-W * 0.55 - 70, -W * 0.55 + 70], [W * 0.5 - 70, W * 0.5 + 70]]), { s, trim });
  for (const e of [-1, 1]) { const p = fpt(f, D / 2, e * W, 0); face(R, piece, F(p[0], p[1], f.yaw - e * 90, p[2]), -D / 2 + 20, D / 2 - 20, row([[-70, 70]]), { s, trim }); }
  // the roof: two slopes with eaves, the gable ends filled in
  const e = 55, k = up / (D / 2), t = 16, lo = h - e * k;
  R.prism(piece, f, [[-e, lo], [D / 2, h + up], [D + e, lo], [D + e, lo + t], [D / 2, h + up + t], [-e, lo + t]].map(p => p), -W - 40, W + 40, o.roof);
  R.prism(piece, f, [[0, h], [D, h], [D / 2, h + up]], -W, -W + 18, s); R.prism(piece, f, [[0, h], [D, h], [D / 2, h + up]], W - 18, W, s);
  for (const y of [-W - 44, W + 40]) for (const [xa, za, xb, zb] of [[-e, lo, D / 2, h + up], [D / 2, h + up, D + e, lo]]) R.prism(piece, f, [[xa, za - 6], [xb, zb - 6], [xb, zb + t + 3], [xa, za + t + 3]], y, y + 4, trim);
  for (const y of [-W, W - 10]) B([-3, y, 0], [2, y + 10, h], trim);
  B([D * 0.62, W * 0.4, h], [D * 0.62 + 60, W * 0.4 + 60, h + up + 70], 'brick'); B([D * 0.62 - 5, W * 0.4 - 5, h + up + 70], [D * 0.62 + 65, W * 0.4 + 65, h + up + 80], 'pavement');
  B([-6, -W - 4, -14], [D + 4, W + 4, 14], 'pavement');
  R.fblock(f, [0, -W, -60], [D, W, h + up * 0.6], 0);
  R.door(f, dy, o.door.kind, o.door.front);
}

// ------------------------------------------------------------------------------------------------------------------ what grows, and stands about

export function palm(R, piece, seed, tall, lean) {
  const u = i => (hash2(i, seed, 91) + 1) / 2, path = [], radii = [], N = 16, dir = u(1) * 6.28;
  for (let i = 0; i <= N; i++) { const t = i / N, b = lean * (t * t * 1.25 - 0.25 * t); path.push([Math.cos(dir) * b, Math.sin(dir) * b, -30 + (tall + 30) * t]); radii.push((i === 0 ? 27 : 21 - 8 * t) + (i % 2 ? 0.9 : 0)); }
  R.tube(piece, path, radii, 12, 'bark_palm');
  const top = path[N], leaves = [], dead = [];
  const frond = (q, rise, len, droop, out, thin) => {
    // its spine: out and up, then over
    const P = t => { const r = len * t * (1 - 0.18 * t), z = rise * len * t - droop * len * t * t; return [top[0] + Math.cos(q) * r, top[1] + Math.sin(q) * r, top[2] + z]; };
    const S = [-Math.sin(q), Math.cos(q), 0], M = 9;
    for (let i = 0; i < M; i++) { const a = P(i / M), b = P((i + 1) / M), w0 = 3.2 * (1 - i / M) + 0.5, w1 = 3.2 * (1 - (i + 1) / M) + 0.5; out.push([a.map((v, k) => v - S[k] * w0), a.map((v, k) => v + S[k] * w0), b.map((v, k) => v + S[k] * w1), b.map((v, k) => v - S[k] * w1)]); }
    const L = thin ? 15 : 25;
    for (let i = 1; i <= L; i++) {
      const t = 0.1 + 0.9 * i / L, a = P(t), b = P(Math.min(1, t + 0.022)), f0 = P(Math.min(1, t + 0.08));
      const fw = [f0[0] - a[0], f0[1] - a[1], f0[2] - a[2]], fl = Math.hypot(...fw) || 1, l = (thin ? 46 : 74) * Math.sin(Math.PI * Math.min(0.93, 0.16 + 0.78 * t)) * (0.85 + 0.3 * u(i * 3 + q * 50));
      for (const e of [-1, 1]) {
        const hang = 0.42 + 0.35 * u(i * 7 + e + q * 20), tip = [0, 1, 2].map(k => a[k] + S[k] * e * l * 0.84 + (k === 2 ? -l * hang : 0) + fw[k] / fl * l * 0.42);
        const mid = [0, 1, 2].map(k => a[k] + S[k] * e * l * 0.45 + (k === 2 ? -l * hang * 0.28 : 0) + fw[k] / fl * l * 0.26), mw = fw.map(v => v / fl * 2.6);
        out.push([a, b, mid.map((v, k) => v + mw[k]), mid.map((v, k) => v - mw[k])], [mid.map((v, k) => v - mw[k]), mid.map((v, k) => v + mw[k]), tip, tip]);
      }
    }
  };
  for (let i = 0; i < 19; i++) { const q = i * 2.39996 + u(i + 5) * 0.4, ring = i / 19; frond(q, lerp(0.95, 0.05, ring), 285 + 70 * u(i + 40), lerp(0.75, 0.95, ring), leaves); }
  for (let i = 0; i < 5; i++) frond(i * 1.257 + u(i + 70), -0.25, 170 + 40 * u(i + 80), 0.95, dead, true);
  R.quads(piece, leaves, 'palm_leaf'); R.quads(piece, dead, 'palm_dead');
  for (let i = 0; i < 6; i++) { const q = i * 1.05; R.lathe(piece, top[0] + Math.cos(q) * 20, top[1] + Math.sin(q) * 20, [[1, top[2] - 38], [9, top[2] - 32], [12, top[2] - 22], [9, top[2] - 12], [1, top[2] - 7]], 8, i % 2 ? 'palm_dead' : 'cactus'); }
}

// A rock: a ball knocked about, flat underneath.
export function rock(R, piece, seed, r, squash, s, o = {}) {
  const rings = [], N = o.n ?? 12, M = o.m ?? 18;
  for (let i = 0; i <= N; i++) {
    const a = -Math.PI / 2 + Math.PI * i / N;
    rings.push(Array.from({ length: M }, (_, j) => { const q = 2 * Math.PI * j / M, x = Math.cos(a) * Math.cos(q), y = Math.cos(a) * Math.sin(q), z = Math.sin(a); const k = 1 + 0.55 * fbm(x * 1.4 + 9 + z, y * 1.4 + 5 - z, seed, 4) + 0.12 * Math.round(2 * fbm(x * 2 + z * 2, y * 2, seed + 5, 2)); return [x * r * k * (o.long ?? 1), y * r * k, Math.max(-0.25, z * k * squash) * r]; }));
  }
  R.loft(piece, rings, s);
}

// A saguaro: a ribbed trunk, arms that come out and turn up.
export function cactus(R, piece, seed, tall, arms) {
  const u = i => (hash2(i, seed, 33) + 1) / 2, ribs = 11, sides = ribs * 2;
  const limb = (path, r) => {
    const rings = [], N = path.length;
    for (let i = 0; i < N; i++) {
      const a = path[Math.max(0, i - 1)], b = path[Math.min(N - 1, i + 1)], d = [b[0] - a[0], b[1] - a[1], b[2] - a[2]], l = Math.hypot(...d), t = d.map(v => v / l);
      let s = Math.abs(t[2]) > 0.95 ? [1, 0, 0] : [-t[1], t[0], 0]; const m = Math.hypot(...s); s = s.map(v => v / m);
      const p = [t[1] * s[2] - t[2] * s[1], t[2] * s[0] - t[0] * s[2], t[0] * s[1] - t[1] * s[0]], q0 = i / (N - 1), rr = r * (q0 > 0.86 ? Math.sqrt(Math.max(0.02, 1 - ((q0 - 0.86) / 0.14) ** 2)) : 1) * (0.9 + 0.1 * Math.min(1, q0 * 6));
      rings.push(Array.from({ length: sides }, (_, j) => { const q = 2 * Math.PI * j / sides, k = rr * (j % 2 ? 0.84 : 1); return path[i].map((v, n) => v + s[n] * Math.cos(q) * k + p[n] * Math.sin(q) * k); }));
    }
    R.loft(piece, rings, 'cactus');
  };
  limb(Array.from({ length: 13 }, (_, i) => [0, 0, -15 + (tall + 15) * i / 12]), tall * 0.052);
  for (let k = 0; k < arms; k++) {
    const q = k * 2.6 + u(k) * 1.2, z = tall * (0.34 + 0.2 * u(k + 9)), out = tall * (0.15 + 0.05 * u(k + 4)), up = tall * (0.24 + 0.24 * u(k + 2)), path = [];
    for (let i = 0; i <= 12; i++) { const t = i / 12, a = Math.min(1, t / 0.42) * Math.PI / 2, x = Math.sin(a) * out, rise = out * 0.55 * (1 - Math.cos(a)) + Math.max(0, t - 0.42) / 0.58 * up; path.push([Math.cos(q) * x, Math.sin(q) * x, z + rise]); }
    limb(path, tall * 0.036);
  }
}

// A beach umbrella (in stripes) in the sand.
export function umbrella(R, piece, s1, s2) {
  R.cyl(piece, [0, 0, 100], 260, 2.2, 'paint_white', { n: 8 });
  const N = 16, a = [], b = [], top = [0, 0, 232], P = (i, r, z) => [Math.cos(i / N * 6.28318) * r, Math.sin(i / N * 6.28318) * r, z];
  for (let i = 0; i < N; i++) { const o = i % 4 < 2 ? a : b; o.push([top, P(i, 62, 221), P(i + 1, 62, 221), P(i + 1, 62, 221)], [P(i, 62, 221), P(i, 124, 192), P(i + 1, 124, 192), P(i + 1, 62, 221)], [P(i, 124, 192), P(i, 126, 178), P(i + 1, 126, 178), P(i + 1, 124, 192)]); }
  R.quads(piece, a, s1); R.quads(piece, b, s2);
  for (let i = 0; i < N; i += 2) R.bar(piece, [0, 0, 190], P(i, 108, 197), 1.2, 'steel');
}
// A lounger, its back up, a towel over it.
export function lounger(R, piece, towel) {
  for (const y of [-30, 26]) { R.box(piece, [-95, y, 26], [95, y + 4, 32], 'door_wood'); for (const x of [-80, 60]) R.box(piece, [x, y, 0], [x + 5, y + 4, 26], 'door_wood'); }
  for (let i = 0; i < 9; i++) R.box(piece, [-32 + i * 14, -28, 31], [-22 + i * 14, 28, 33.5], 'door_wood');
  R.obox(piece, [-66, 0, 52], [40, 28, 1.6], { pitch: -36 }, 'door_wood');
  R.box(piece, [-30, -24, 33.6], [94, 24, 36], towel); R.obox(piece, [-64, 0, 55.5], [38, 24, 1.4], { pitch: -36 }, towel); R.obox(piece, [-86, 0, 74], [10, 20, 4.5], { pitch: -36 }, 'cloth_white');
}

// A hull: from the stern (x -) to the bow (x +). beam: half its width.
export function hull(R, piece, len, beam, deep, high, s) {
  const rings = [], N = 14, M = 9;
  for (let i = 0; i <= N; i++) {
    const t = i / N, w = beam * (t < 0.55 ? 0.93 + 0.07 * Math.sin(t / 0.55 * Math.PI / 2) : Math.cos((t - 0.55) / 0.45 * Math.PI / 2) ** 0.72), up = high * (1 + 0.32 * t * t), keel = -deep * (1 - Math.max(0, t - 0.6) / 0.4 * 0.85), x = -len / 2 + len * t;
    const ring = [];
    for (let j = 0; j < M; j++) { const v = j / (M - 1), z = lerp(keel, up, v); ring.push([x + (t > 0.7 ? (z / high) * len * 0.05 * (t - 0.7) / 0.3 : 0), Math.max(0.6, w) * Math.min(1, 0.05 + 1.2 * Math.pow(v, 0.55) - 0.25 * v), z]); }
    rings.push([...ring, ...ring.slice().reverse().map(p => [p[0], -p[1], p[2]])]);
  }
  R.loft(piece, rings, s);
}

// A bush or a tuft of grass: thin leaves out of the ground in all directions (n of them, that long, this far from upright).
export function tuft(R, piece, seed, n, long, lean, s, wide = 1.6) {
  const u = i => (hash2(i, seed, 77) + 1) / 2, q = [];
  for (let i = 0; i < n; i++) {
    const a = i * 2.39996 + u(i), l = long * (0.55 + 0.45 * u(i + 200)), t = lean * Math.sqrt(u(i + 400)), r0 = long * 0.16 * u(i + 600), cs = Math.cos(a), sn = Math.sin(a);
    const P = k => { const w = t * (0.6 + 0.8 * k), h = l * k * Math.cos(w), o = r0 + l * k * Math.sin(w); return [cs * o, sn * o, h - 2]; }, w = [-sn * wide, cs * wide, 0], A = P(0), B = P(0.55), C = P(1);
    q.push([A.map((v, k) => v - w[k] * 0.5), A.map((v, k) => v + w[k] * 0.5), B.map((v, k) => v + w[k]), B.map((v, k) => v - w[k])], [B.map((v, k) => v - w[k]), B.map((v, k) => v + w[k]), C, C]);
  }
  R.quads(piece, q, s);
}
