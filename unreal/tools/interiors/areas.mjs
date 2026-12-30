// The towns outside the city, both made up for this game: PALMERA KEY, an island with a beach (pastel hotels along a sea road, a promenade with
// palms, a pier with a big wheel, boats), and COYOTE WELLS, a town on a desert road (a motel, a gas station, a diner, red rock all round).
// Taxis go there from JOBS AND TAXI (SunsetCityAreas.cpp builds them out beyond the city). Their buildings have the city's own fronts and rooms
// (rooms.mjs, rooms2.mjs), so every one of them can be walked into.
//
// rooms.mjs writes them: interiors.json (what the editor builds) and SunsetCityAreaData.h (where the game puts everything).
import path from 'path';
import { F, fpt, rad, c, camel, f1 } from './rooms.mjs';
import { Area, Ground, building, house, palm, rock, cactus, umbrella, lounger, hull, tuft, noise, fbm, smooth, lerp, clamp } from './areakit.mjs';
import { commonRoot, fileUrl } from './preview.mjs';

// ------------------------------------------------------------------------------------------------------------------ things made once

export function designParts() {
  const R = new Area('area_parts', 'Parts', { kind: 'parts' });
  palm(R, 'palm_a', 3, 860, 130); palm(R, 'palm_b', 8, 1040, 60); palm(R, 'palm_c', 15, 690, 190);
  umbrella(R, 'umb_red', 'cloth_red', 'cloth_white'); umbrella(R, 'umb_blue', 'cloth_blue', 'cloth_white'); umbrella(R, 'umb_yellow', 'cloth_yellow', 'cloth_white');
  lounger(R, 'lounge_blue', 'cloth_blue'); lounger(R, 'lounge_red', 'cloth_red');
  // a bench with a back
  for (const y of [-80, 74]) { R.box('bench', [-22, y, 0], [22, y + 6, 42], 'black_matte'); R.obox('bench', [-22, y + 3, 64], [2.5, 3, 26], { pitch: 8 }, 'black_matte'); }
  for (let i = 0; i < 4; i++) R.box('bench', [-20 + i * 10.5, -92, 42], [-11 + i * 10.5, 92, 45], 'door_wood');
  for (let i = 0; i < 3; i++) R.obox('bench', [-21.5 - i * 1.6, 0, 58 + i * 11], [1.4, 92, 4.4], { pitch: 8 }, 'door_wood');
  // surfboards, stood up
  for (const [k, a, b] of [['surf_a', 'cloth_yellow', 'cloth_red'], ['surf_b', 'cloth_white', 'cloth_blue']]) {
    const rings = (y0, y1, x) => Array.from({ length: 15 }, (_, i) => { const t = i / 14, w = 27 * Math.pow(Math.sin(Math.PI * clamp(0.04 + 0.93 * t, 0, 1)), 0.62), z = 4 + 212 * t, bend = 13 * (t - 0.45) ** 2 * 4; return Array.from({ length: 10 }, (_, j) => { const q = 2 * Math.PI * j / 10; return [bend + x + Math.cos(q) * 3.4 * Math.sin(Math.PI * clamp(t, 0.05, 0.95)), clamp(Math.sin(q) * w, y0, y1), z]; }); });
    R.loft(k, rings(-99, 99, 0), a); R.loft(k, rings(-5, 5, 0.7), b);
  }
  // the big wheel, its axle along x: two rims, spokes, cross bars, a hub; the tubs hang from it (the game turns it and keeps them upright)
  const WR = 1150, N = 32, P = (i, r, x) => [x, Math.cos(i / N * 2 * Math.PI) * r, Math.sin(i / N * 2 * Math.PI) * r];
  for (const x of [-105, 105]) for (let i = 0; i < N; i++) {
    R.bar('wheel', P(i, WR, x), P(i + 1, WR, x), 13, 'hull_white'); R.bar('wheel', P(i, WR - 110, x), P(i + 1, WR - 110, x), 8, 'hull_white');
    R.bar('wheel', P(i, WR - 110, x), P(i + 1, WR, x), 5, 'hull_white');
    if (i % 2 === 0) { R.bar('wheel', P(i, 70, x * 0.9), P(i, WR, x), 9, i % 4 ? 'paint_teal' : 'paint_pink'); }
    R.bar('wheel_lights', P(i, WR + 9, x), P(i + 1, WR + 9, x), 5, i % 2 ? 'neon_pink' : 'neon_gold');
  }
  for (let i = 0; i < N; i += 2) R.bar('wheel', P(i, WR, -112), P(i, WR, 112), 7, 'steel');
  R.cyl('wheel', [0, 0, 0], 300, 62, 'paint_pink', { axis: 'x', n: 24 }); R.cyl('wheel', [0, 0, 0], 330, 26, 'steel', { axis: 'x', n: 16 });
  for (const [k, s] of [['tub_a', 'paint_teal'], ['tub_b', 'paint_pink'], ['tub_c', 'paint_yellow']]) {
    R.lathe(k, 0, 0, [[40, -205], [66, -196], [78, -160], [80, -118], [74, -118], [70, -158], [58, -188], [1, -190]], 18, s, { open: true });
    R.lathe(k, 0, 0, [[82, -118], [84, -114], [82, -110]], 18, 'hull_white'); for (let i = 0; i < 4; i++) { const q = i * Math.PI / 2 + 0.6; R.bar(k, [Math.cos(q) * 74, Math.sin(q) * 74, -116], [Math.cos(q) * 60, Math.sin(q) * 60, -26], 4, 'hull_white'); }
    R.lathe(k, 0, 0, [[94, -30], [88, -22], [50, -6], [8, 2]], 18, s); R.cyl(k, [0, 0, 0], 220, 5, 'steel', { axis: 'x', n: 10 });
  }
  // a motor boat, a sailing boat
  hull(R, 'boat', 760, 125, 50, 92, 'hull_white'); R.box('boat', [-330, -96, 40], [150, 96, 46], 'door_wood'); R.box('boat', [-120, -70, 46], [90, 70, 150], 'hull_white');
  R.quads('boat', [[[90, -70, 150], [90, 70, 150], [135, 66, 96], [135, -66, 96]], [[-120, -72, 108], [90, -72, 108], [90, -72, 143], [-120, -72, 143]], [[-120, 72, 108], [90, 72, 108], [90, 72, 143], [-120, 72, 143]]], 'glass_dark');
  R.box('boat', [-150, -84, 200], [70, 84, 207], 'hull_white'); for (const [x, y] of [[-140, -76], [-140, 72], [60, -76], [60, 72]]) R.box('boat', [x, y, 150], [x + 4, y + 4, 200], 'steel'); R.box('boat', [-420, -26, 20], [-372, 26, 116], 'black_gloss'); R.box('boat', [-330, -60, 46], [-250, 60, 84], 'leather_red');
  hull(R, 'yacht', 1080, 140, 70, 105, 'hull_white'); R.box('yacht', [-440, -100, 98], [300, 100, 104], 'door_wood'); R.box('yacht', [-160, -72, 104], [210, 72, 142], 'hull_white'); R.box('yacht', [-140, -73, 114], [190, 73, 132], 'glass_dark');
  R.cyl('yacht', [90, 0, 720], 1240, 7, 'steel', { n: 10 }); R.bar('yacht', [90, 0, 200], [-400, 0, 196], 9, 'steel');
  const sail = (a, b, c, s) => { const q = [], M = 8; const at = (u, v) => { const p = [0, 1, 2].map(k => lerp(lerp(a[k], b[k], u), c[k], v)); p[1] += 58 * Math.sin(Math.PI * u) * (1 - v) + 30 * Math.sin(Math.PI * v) * u; return p; }; for (let i = 0; i < M; i++) for (let j = 0; j < M; j++) q.push([at(i / M, j / M), at((i + 1) / M, j / M), at((i + 1) / M, (j + 1) / M), at(i / M, (j + 1) / M)]); R.quads('yacht', q, s); };
  sail([82, 0, 214], [-385, 0, 208], [84, 0, 1310], 'cloth_white'); sail([505, 0, 140], [120, 0, 170], [98, 0, 1180], 'cloth_white');
  // the desert's: cacti, rocks, mesas, a petrol pump, a wind pump's head, a length of fence, a pole with its wires' arms
  cactus(R, 'cactus_a', 5, 520, 3); cactus(R, 'cactus_b', 12, 410, 2); cactus(R, 'cactus_c', 21, 230, 0);
  rock(R, 'rock_a', 3, 130, 0.72, 'rock_red', { long: 1.25 }); rock(R, 'rock_b', 11, 90, 0.95, 'rock_red'); rock(R, 'rock_c', 27, 210, 0.6, 'rock_red', { long: 1.5, n: 16, m: 24 });
  rock(R, 'stone_a', 41, 110, 0.7, 'rock_grey', { long: 1.3 }); rock(R, 'stone_b', 52, 70, 0.8, 'rock_grey');
  for (const [k, seed, r, h, long] of [['mesa_a', 4, 13000, 17000, 1.7], ['mesa_b', 9, 5200, 19000, 1.1], ['mesa_c', 17, 20000, 9500, 1.4]]) {
    // steep walls in steps of hard and soft rock, a skirt of fallen stone, a flat top
    const steps = [[2.15, -0.06], [1.62, 0.1], [1.3, 0.24], [1.19, 0.3], [1.15, 0.47], [1.07, 0.5], [1.05, 0.7], [0.98, 0.73], [0.96, 0.95], [0.9, 1.0], [0.45, 1.02], [0.01, 1.03]], M = 64;
    R.loft(k, steps.map(([w, z]) => Array.from({ length: M }, (_, j) => { const q = 2 * Math.PI * j / M, c = Math.cos(q), s = Math.sin(q), rough = w > 1.25 ? 0.12 : 0.2, d = 1 + 0.36 * fbm(c * 1.3 + 7, s * 1.3 + 3, seed, 3) + rough * fbm(c * 6, s * 6, seed + 3, 3) + 0.05 * fbm(c * 9, s * 9 + z * 6, seed + 8, 2); return [c * r * w * d * long, s * r * w * d, z * h * (z > 0.98 ? 1 : 1 + 0.05 * fbm(c * 2, s * 2, seed + 11, 2))]; })), 'rock_far');
  }
  R.box('pump', [-34, -48, 0], [34, 48, 12], 'pavement'); R.box('pump', [-24, -36, 12], [24, 36, 172], 'hull_white'); R.box('pump', [-25.5, -37.5, 128], [25.5, 37.5, 172], 'paint_red'); for (const x of [-26.4, 25.6]) { R.box('pump', [x, -24, 96], [x + 0.8, 24, 122], 'black_gloss'); R.box('pump', [x, -30, 30], [x + 0.8, 30, 88], 'paint_grey'); }
  for (const e of [-1, 1]) { R.box('pump', [-6, e * 38 - 3, 84], [8, e * 38 + 3, 112], 'black_matte'); R.tube('pump', Array.from({ length: 9 }, (_, i) => { const t = i / 8; return [6 + 22 * Math.sin(Math.PI * t), e * (40 + 5 * Math.sin(Math.PI * t)), lerp(98, 150, t) - 78 * Math.sin(Math.PI * t)]; }), 1.8, 7, 'rubber_black'); }
  for (let i = 0; i < 18; i++) { const q = 2 * Math.PI * i / 18, c = Math.cos(q), s = Math.sin(q), c2 = Math.cos(q + 0.24), s2 = Math.sin(q + 0.24); R.quads('windpump', [[[0, c * 60, s * 60], [0, c * 190, s * 190], [28, c2 * 190, s2 * 190], [12, c2 * 60, s2 * 60]]], 'iron_double'); }
  R.cyl('windpump', [0, 0, 0], 60, 14, 'steel', { axis: 'x', n: 14 }); for (const r of [62, 150]) for (let i = 0; i < 18; i++) { const a = 2 * Math.PI * i / 18, b = 2 * Math.PI * (i + 1) / 18; R.bar('windpump', [8, Math.cos(a) * r, Math.sin(a) * r], [8, Math.cos(b) * r, Math.sin(b) * r], 2.5, 'steel'); }
  for (const y of [-98, 0]) R.box('fence', [-5, y, -20], [5, y + 10, 112], 'siding'); for (const z of [34, 78]) R.box('fence', [-7, -100, z], [-4, 100, z + 14], 'siding');
  for (let i = 0; i < 11; i++) R.box('pickets', [-2, -98 + i * 18, 6], [1, -88 + i * 18, 92 + (i % 2) * 6], 'paint_white'); for (const z of [26, 70]) R.box('pickets', [1, -100, z], [5, 100, z + 7], 'paint_white');
  R.cyl('pole', [0, 0, 440], 960, 15, 'siding', { n: 12 }); for (const z of [860, 780]) { R.box('pole', [-7, -120, z], [7, 120, z + 12], 'siding'); for (const y of [-108, -56, 52, 104]) R.cyl('pole', [0, y, z + 19], 14, 4, 'black_gloss', { n: 8 }); } R.cyl('pole', [26, 0, 700], 90, 24, 'paint_grey', { n: 14 });
  tuft(R, 'sage_a', 3, 130, 62, 1.25, 'sage', 2.2); tuft(R, 'sage_a', 8, 40, 70, 0.9, 'straw', 1.0); tuft(R, 'sage_b', 12, 90, 40, 1.35, 'sage', 1.9); tuft(R, 'grass_dry', 20, 70, 52, 0.75, 'straw', 0.9);
  // a street barrier in red and white, a lifeguard's flag
  for (const y of [-130, 122]) R.box('barrier', [-20, y, 0], [20, y + 8, 6], 'black_matte'), R.box('barrier', [-3, y, 0], [3, y + 8, 105], 'black_matte'); for (let i = 0; i < 10; i++) { R.box('barrier', [-4, -150 + i * 30, 78], [4, -120 + i * 30, 102], i % 2 ? 'paint_red' : 'hull_white'); R.box('barrier', [-4, -150 + i * 30, 40], [4, -120 + i * 30, 56], i % 2 ? 'hull_white' : 'paint_red'); }
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ PALMERA KEY

const SEA = -100;

export function beach() {
  const R = new Area('area_beach', 'PALMERA KEY', { kind: 'beach', blurb: 'the beach: hotels, a promenade, a pier with a big wheel', sea: SEA });
  // The island: a flat town, sand all round it falling to the sea, widest to the east (x +). shore: 0 at the town's edge, 1 at the water.
  const shore = (x, y) => { const e = Math.max(0, x - 700) / 5400, w = Math.max(0, -11000 - x) / 1900, n = Math.max(0, Math.abs(y) - 13300) / 2100; return Math.hypot(Math.max(e, w), n) * (1 + 0.075 * Math.sin(y / 2300) + 0.05 * Math.sin(y / 870 + 1) + 0.04 * Math.sin(x / 1300)); };
  const high = (x, y) => {
    const t = shore(x, y);
    if (t <= 0) return -30;
    const slope = t < 1 ? lerp(-3, SEA, Math.pow(t, 1.5)) : SEA - 330 * (t - 1) - 260 * (t - 1) ** 2;
    return Math.max(-900, slope + 15 * smooth(t * 9) * (1 - smooth((t - 0.55) / 0.35)) * fbm(x / 700, y / 700, 3));
  };
  const G = new Ground(-15000, -18600, 300, 86, 125, high);
  R.grounds.push(G); R.raw('ground', G.shape('sand_dry'));
  // the wet sand: a strip along the water's edge, laid on the slope
  const wet = [], ring = [];
  for (let i = 0; i <= 96; i++) { const v = i / 96; ring.push([700, lerp(-13300, 13300, v), 1, 0]); }
  for (let i = 1; i <= 12; i++) { const q = i / 12 * Math.PI / 2; ring.push([700, 13300, Math.cos(q), Math.sin(q)]); }
  for (let i = 1; i <= 36; i++) ring.push([lerp(700, -11000, i / 36), 13300, 0, 1]);
  for (let i = 1; i <= 12; i++) { const q = i / 12 * Math.PI / 2; ring.push([-11000, 13300, -Math.sin(q), Math.cos(q)]); }
  for (let i = 1; i <= 96; i++) ring.push([-11000, lerp(13300, -13300, i / 96), -1, 0]);
  for (let i = 1; i <= 12; i++) { const q = i / 12 * Math.PI / 2; ring.push([-11000, -13300, -Math.cos(q), -Math.sin(q)]); }
  for (let i = 1; i <= 36; i++) ring.push([lerp(-11000, 700, i / 36), -13300, 0, -1]);
  for (let i = 1; i < 12; i++) { const q = i / 12 * Math.PI / 2; ring.push([700, -13300, Math.sin(q), -Math.cos(q)]); }
  const edge = ([x, y, nx, ny], t) => { const L = [nx > 0 ? 5400 : 1900, 2100]; let lo = 0, hi = 1.6; for (let k = 0; k < 22; k++) { const m = (lo + hi) / 2; if (shore(x + nx * L[0] * m, y + ny * L[1] * m) < t) lo = m; else hi = m; } const px = x + nx * L[0] * lo, py = y + ny * L[1] * lo; return [px, py, G.at(px, py) + 3.5]; };
  const bands = [0.935, 0.95, 0.965, 0.98, 1.0, 1.04, 1.08], lines = ring.map(p => bands.map(t => edge(p, t)));
  for (let i = 0; i < ring.length; i++) for (let j = 0; j + 1 < bands.length; j++) { const a = lines[i], b = lines[(i + 1) % ring.length]; wet.push([a[j], a[j + 1], b[j + 1], b[j]]); }
  R.quads('wet', wet, 'sand_wet');
  // the sea: one great sheet out to the horizon (its paint knows how deep it is near the island)
  R.raw('sea', { t: 'quads', s: 'sea', p: [-3000000, -3000000, SEA, 3000000, -3000000, SEA, 3000000, 3000000, SEA, -3000000, 3000000, SEA], uvbox: [G.x0, G.y0, G.x0 + (G.nx - 1) * G.d, G.y0 + (G.ny - 1) * G.d] });

  // the town's floor, the roads (level 0), the pavements round the blocks (a kerb up)
  const K = 14, slab = (x0, y0, x1, y1, z, s, o = {}) => { R.box(o.piece || 'streets', [x0, y0, z - 40], [x1, y1, z], s); if (!o.free) R.block([x0, y0, z - 60], [x1, y1, z], 1); };
  slab(-11000, -13300, 800, 13300, -1.5, 'pavement');
  const road = (x0, y0, x1, y1) => R.box('streets', [x0, y0, -20], [x1, y1, 0], 'asphalt');
  road(-2000, -12900, -900, 12900); road(-8200, -12900, -7100, 12900); for (const y of [-12900, -500, 11900]) road(-7100, y, -2000, y + 1000);
  R.block([-8200, -12900, -60], [-900, 12900, 0], 1);
  const paint = (x0, y0, x1, y1, s = 'line_white') => R.box('lines', [x0, y0, 0], [x1, y1, 0.7], s);
  for (const x of [-1450, -7650]) { paint(x - 14, -11700, x - 4, -700, 'line_yellow'); paint(x + 4, -11700, x + 14, -700, 'line_yellow'); paint(x - 14, 700, x - 4, 11700, 'line_yellow'); paint(x + 4, 700, x + 14, 11700, 'line_yellow'); }
  for (const y of [-12400, 0, 12400]) for (let x = -6900; x < -2200; x += 600) paint(x, y - 6, x + 300, y + 6);
  for (const y of [-11800, -760, 640, 11700]) for (let i = 0; i < 9; i++) { paint(-1950 + i * 118, y - 60, -1890 + i * 118, y + 180); paint(-8150 + i * 118, y - 60, -8090 + i * 118, y + 180); }
  for (let y = -11400; y < 11500; y += 640) if (Math.abs(y) > 1100) paint(-1985, y, -1780, y + 8);          // (the parking bays along the hotels)
  const kerb = (x0, y0, x1, y1, s = 'pavement') => { slab(x0, y0, x1, y1, K, s); };
  kerb(-7100, -11900, -2000, -500); kerb(-7100, 500, -2000, 11900); kerb(-11000, -12900, -8200, 12900); kerb(-900, -13300, -600, 13300); kerb(-8200, -13300, -900, -12900); kerb(-8200, 12900, -900, 13300);
  // the lawn with the palms, the promenade, its low wall with ways down to the sand
  slab(-600, -13300, 100, 13300, K + 3, 'grass'); slab(100, -13300, 800, 13300, K, 'paving');
  for (let y = -13300, i = 0; y < 13300; y += 1900, i++) {
    const a = y, b = Math.min(13300, y + 1550); if (a < 4500 && b > 3500) continue;          // (the pier's way in)
    R.box('wall', [752, a, 0], [796, b, 68], 'stucco_warm'); R.box('wall', [744, a - 6, 68], [804, b + 6, 78], 'paint_white'); R.block([748, a, 0], [800, b, 78], 1);
    for (const q of [a, b]) { R.box('wall', [736, q - 34, 0], [812, q + 34, 96], 'stucco_warm'); R.box('wall', [728, q - 42, 96], [820, q + 42, 106], 'paint_white'); R.lathe('wall', 774, q, [[8, 106], [26, 114], [31, 132], [24, 150], [2, 158]], 14, 'paint_white'); }
  }
  R.ramp([800, -13300, K], [800, 13300, K], [980, 13300, -8], [980, -13300, -8]); R.quads('wall', [[[800, -13300, K], [980, -13300, -14], [980, 13300, -14], [800, 13300, K]]], 'sand_dry');

  // the hotels along the sea road: the front of each faces the sea (in is -x)
  const S = (y, o, i) => building(R, 'b' + i, F(-2600, y, 180, K), o);
  const hotels = [
    [-10550, { w: 2100, d: 1700, floors: 3, s: 'deco_mint', accent: 'deco_coral', ledge: true, round: 230, neon: 'neon_cyan', door: [{ y: 0, half: 130, kind: 'home' }], fin: true, finUp: 300 }],
    [-8050, { w: 1900, d: 1500, floors: 0, g: 470, s: 'stucco_warm', trim: 'paint_teal', accent: 'paint_teal', round: 0, neon: 'neon_pink', door: [{ y: 0, half: 270, kind: 'diner' }], parapet: 60 }],
    [-5400, { w: 2400, d: 1800, floors: 5, s: 'deco_pink', accent: 'deco_lilac', ledge: true, balcony: 2, round: 260, neon: 'neon_pink', door: [{ y: 0, half: 130, kind: 'home' }], fin: true, finUp: 420, finW: 120 }],
    [-2700, { w: 1900, d: 1700, floors: 2, s: 'deco_lemon', accent: 'deco_sky', ledge: true, neon: 'neon_gold', door: [{ y: -420, half: 235, kind: 'shop' }, { y: 560, half: 215, kind: 'jeweller' }] }],
    [2050, { w: 2300, d: 1700, floors: 4, s: 'deco_sky', accent: 'deco_lemon', ledge: true, round: 240, neon: 'neon_cyan', door: [{ y: 0, half: 130, kind: 'home' }], fin: true, finUp: 340 }],
    [4800, { w: 2000, d: 1700, floors: 2, s: 'stucco', accent: 'paint_navy', g: 440, door: [{ y: 0, half: 290, kind: 'bank' }], neon: 'neon_gold', ledge: true }],
    [7500, { w: 2300, d: 1800, floors: 6, s: 'deco_coral', trim: 'paint_white', accent: 'deco_lemon', balcony: 1, round: 280, neon: 'neon_gold', door: [{ y: 0, half: 130, kind: 'home' }], fin: true, finUp: 460, finW: 130 }],
    [10350, { w: 2200, d: 1500, floors: 1, s: 'deco_lilac', accent: 'deco_mint', ledge: true, round: 200, neon: 'neon_pink', door: [{ y: -480, half: 225, kind: 'liquor' }, { y: 560, half: 235, kind: 'shop' }] }],
  ];
  const names = { [-10550]: 'THE TIDEWATER', [-5400]: 'HOTEL FLAMENCA', 2050: 'THE BLUE HERON', 7500: 'CORAL PALACE' };
  hotels.forEach(([y, o], i) => { S(y, names[y] ? { ...o, canopy: true } : o, i); if (names[y]) R.sign(names[y], [-2600 + 184, y, K + 374 + 30], 0, 62, [255, 236, 214]); });
  // and the back street: gyms, garages, offices, flats
  const back = [
    [-10300, { w: 2000, d: 1300, floors: 1, s: 'adobe_pale', door: [{ y: 0, half: 250, kind: 'gym' }] }], [-7600, { w: 2200, d: 1300, floors: 0, g: 480, s: 'stucco', trim: 'paint_navy', door: [{ y: -500, half: 260, kind: 'garage' }, { y: 480, half: 260, kind: 'garage' }], blank: true }],
    [-4700, { w: 2300, d: 1400, floors: 3, s: 'deco_mint', ledge: true, door: [{ y: 0, half: 250, kind: 'office' }] }], [-2000, { w: 1800, d: 1300, floors: 2, s: 'deco_coral', balcony: 2, door: [{ y: 0, half: 130, kind: 'home' }] }],
    [2000, { w: 1900, d: 1300, floors: 1, s: 'deco_lemon', door: [{ y: 0, half: 235, kind: 'shop' }] }], [4700, { w: 2300, d: 1400, floors: 2, s: 'deco_sky', ledge: true, balcony: 2, door: [{ y: 0, half: 130, kind: 'home' }] }],
    [7500, { w: 2100, d: 1300, floors: 1, s: 'stucco_warm', door: [{ y: 0, half: 225, kind: 'liquor' }] }], [10300, { w: 2100, d: 1300, floors: 3, s: 'deco_pink', ledge: true, door: [{ y: 0, half: 250, kind: 'office' }] }],
  ];
  back.forEach(([y, o], i) => building(R, 'k' + i, F(-6500, y, 0, K), o));
  // bins and boxes in the alley between the two rows
  for (let y = -10800, i = 0; y < 11000; y += 1500, i++) { if (Math.abs(y) < 1200) continue; const x = -4560 - (i % 3) * 60; R.box('alley', [x - 90, y, K], [x + 90, y + 260, K + 120], i % 2 ? 'metal_blue' : 'paint_green'); R.box('alley', [x - 94, y - 4, K + 120], [x + 94, y + 264, K + 130], 'black_matte'); R.block([x - 90, y, K], [x + 90, y + 260, K + 130], 1); R.prop('carton', x + 140, y + 60, K, i * 40, {}); }
  // houses behind the back street, with lawns and picket fences
  const homes = [[-11200, 'paint_cream', 'roof_clay'], [-8700, 'deco_sky', 'roof_clay'], [-6200, 'deco_lemon', 'roof_clay'], [-3700, 'stucco', 'roof_clay'], [3700, 'deco_pink', 'roof_clay'], [6200, 'paint_cream', 'roof_clay'], [8700, 'deco_mint', 'roof_clay'], [11200, 'stucco_warm', 'roof_clay']];
  homes.forEach(([y, s, roof], i) => {
    house(R, 'h' + i, F(-9150, y, 180, K), { w: 1300, d: 900, s, roof, door: { y: i % 2 ? 180 : -180, kind: 'house' } });
    R.box('lawns', [-9130, y - 1050, K - 5], [-8560, y + 1050, K + 3], 'grass'); R.box('lawns', [-10900, y - 1050, K - 5], [-10070, y + 1050, K + 3], 'grass');
    const dy = y - (i % 2 ? 180 : -180); R.box('lawns', [-9150, dy - 75, K], [-8560, dy + 75, K + 4.5], 'pavement');
    for (let q = y - 950; q <= y + 950; q += 200) if (Math.abs(q - dy) > 175) R.part('pickets', -8560, q, K, 0, { solid: [6, 100, 95] });
    R.part(['palm_a', 'palm_c', 'palm_b'][i % 3], -8820, y + (i % 2 ? -760 : 760), K, i * 70, { solid: [24, 24, 500], scale: 0.85 }); R.part('palm_b', -10500, y + 500, K, i * 133, { solid: [24, 24, 500] });
  });

  // palms, lamps, benches, bins along the lawn and the promenade
  for (let y = -12900, i = 0; y <= 12900; y += 860, i++) if (Math.abs(y - 4000) > 620) { R.part(['palm_a', 'palm_b', 'palm_c', 'palm_b'][i % 4], i % 2 ? -140 : -400, y, K, i * 77, { solid: [24, 24, 600], scale: 0.92 + 0.16 * R.rand() }); }
  for (let y = -12500, i = 0; y <= 12500; y += 1250, i++) {
    if (Math.abs(y - 4000) > 700) { R.prop('street_lamp', 150, y, K, 0, { scale: 1.25 }); R.lamp({ type: 'point', at: [150, y, K + 410], lm: 5200, k: 3000, reach: 1500 }); R.part('bench', 175, y + 420, K, 0, { solid: [26, 92, 88] }); R.part('bench', 175, y - 420, K, 0, { solid: [26, 92, 88] }); }
    R.prop('street_lamp', -2060, y + 300, K, 180, { scale: 1.35 }); if (i % 2) R.lamp({ type: 'point', at: [-2060, y + 300, K + 440], lm: 6000, k: 3000, reach: 1600 });
    if (i % 3 === 0) R.prop('bin', 165, y + 640, K, 0); if (i % 4 === 1) R.prop('hydrant', -870, y + 200, K, 0);
    R.part('palm_b', -2110, y - 330, K, i * 51, { solid: [24, 24, 600], scale: 0.9 }); if (Math.abs(y) > 1300) R.part('palm_c', -8380, y + 100, K, i * 97, { solid: [24, 24, 500] });
  }
  // cafe tables on the pavement
  for (const y of [-8050, -5400, 2050, 7500]) for (const o of [-760, -560, 560, 760]) { R.prop('cafe_set', -2370, y + o, K, 90 + (R.rand() - 0.5) * 30); R.part(y === 2050 ? 'umb_blue' : 'umb_red', -2370, y + o, K - 24, o, {}); }

  // the beach: umbrellas and loungers in loose rows, towels, volleyball, surfboards, lifeguards' huts
  const zAt = (x, y) => G.at(x, y);
  for (let r = 0; r < 3; r++) for (let y = -11800, i = 0; y < 11900; y += 760, i++) {
    const x = 1900 + r * 820 + 150 * noise(i, r, 5), yy = y + 200 * noise(i * 1.7, r + 9, 6); if (Math.abs(yy - 4000) < 1000 || R.rand() < 0.22) continue;
    if ([-7600, 0, 8600].some(l => Math.abs(yy - l) < 420) && r === 1) continue;
    const z = zAt(x, yy); R.part(['umb_red', 'umb_blue', 'umb_yellow'][(i + r) % 3], x, yy, z - 22, R.rand() * 90, {});
    for (const e of [-1, 1]) if (R.rand() < 0.85) R.part((i + r) % 2 ? 'lounge_blue' : 'lounge_red', x + 60, yy + e * 85, zAt(x + 60, yy + e * 85), 0 + e * 5, { solid: [95, 30, 40] });
  }
  for (let i = 0; i < 26; i++) { const x = 1300 + 3000 * R.rand(), y = -12000 + 24000 * R.rand(); if (Math.abs(y - 4000) < 900) continue; R.obox('towels', [x, y, zAt(x, y) + 2.4], [92, 46, 0.9], { yaw: R.rand() * 180 }, ['cloth_red', 'cloth_blue', 'cloth_yellow', 'cloth_white', 'paint_teal'][i % 5]); }
  for (const y of [-3600, 10700]) {
    const x = 2700, z = zAt(x, y); for (const e of [-1, 1]) { R.cyl('beach_bits', [x + e * 480, y, z + 110], 270, 5, 'paint_white', { n: 10 }); R.block([x + e * 480 - 6, y - 6, z], [x + e * 480 + 6, y + 6, z + 245], 1); }
    for (let k = 0; k <= 8; k++) R.box('beach_bits', [x - 475, y - 0.5, z + 140 + k * 12], [x + 475, y + 0.5, z + 141 + k * 12], 'cloth_white'); for (let k = 0; k <= 60; k++) R.box('beach_bits', [x - 475 + k * 15.8, y - 0.5, z + 140], [x - 474 + k * 15.8, y + 0.5, z + 236], 'cloth_white');
    for (const [a, b, c, d] of [[-480, -900, 480, -892], [-480, 892, 480, 900], [-484, -900, -476, 900], [476, -900, 484, 900]]) for (let k = 0; k < 12; k++) { const u = k / 12, v = (k + 1) / 12, along = c - a > d - b, x0 = along ? lerp(a, c, u) : a, x1 = along ? lerp(a, c, v) : c, y0 = along ? b : lerp(b, d, u), y1 = along ? d : lerp(b, d, v); R.quads('beach_bits', [[[x + x0, y + y0, zAt(x + x0, y + y0) + 2.5], [x + x1, y + y0, zAt(x + x1, y + y0) + 2.5], [x + x1, y + y1, zAt(x + x1, y + y1) + 2.5], [x + x0, y + y1, zAt(x + x0, y + y1) + 2.5]]], 'cloth_blue'); }
  }
  [[-7600, 'deco_coral', 'deco_lemon'], [0, 'deco_mint', 'deco_pink'], [8600, 'deco_sky', 'deco_coral']].forEach(([y, s, t], i) => {
    // a lifeguards' hut on legs, its ramp to the sand on the town's side, facing the sea
    const x = 3150, z = zAt(x, y), P = 'guard' + i, b = (a, c, m) => R.box(P, [x + a[0], y + a[1], z + a[2]], [x + c[0], y + c[1], z + c[2]], m);
    for (const px of [-190, 176]) for (const py of [-170, 156]) { b([px, py, -60], [px + 14, py + 14, 170], 'paint_white'); } R.bar(P, [x - 180, y - 163, z + 10], [x + 184, y - 163, z + 165], 9, 'paint_white'); R.bar(P, [x - 180, y + 163, z + 165], [x + 184, y + 163, z + 10], 9, 'paint_white');
    b([-210, -190, 170], [210, 190, 184], 'boards'); b([-130, -120, 184], [110, 120, 420], s); b([110, -80, 250], [112, 80, 360], 'glass_dark'); for (const e of [-121, 119]) b([-70, e, 250], [60, e + 2, 360], 'glass_dark'); b([106, -90, 240], [116, 90, 250], 'paint_white'); b([106, -90, 360], [116, 90, 370], 'paint_white');
    R.obox(P, [x + 10, y, z + 446], [190, 168, 6], { pitch: -7 }, t); R.obox(P, [x + 10, y, z + 455], [194, 172, 3], { pitch: -7 }, 'paint_white'); b([-132, -40, 184], [-130, 40, 385], 'paint_white');
    for (const [a, c] of [[[-210, -190], [210, -186]], [[-210, 186], [210, 190]], [[206, -190], [210, 190]]]) for (const h of [232, 274]) b([a[0], a[1], h], [c[0], c[1], h + 5], 'paint_white'); for (const [px, py] of [[-210, -190], [-210, 186], [206, -190], [206, 186], [0, -190], [0, 186], [206, 0]]) b([px, py, 184], [px + 4, py + 4, 279], 'paint_white');
    const low = zAt(x - 900, y); R.quads(P, [[[x - 210, y - 60, z + 184], [x - 210, y + 60, z + 184], [x - 900, y + 60, low + 4], [x - 900, y - 60, low + 4]], [[x - 210, y - 60, z + 172], [x - 210, y - 60, z + 184], [x - 900, y - 60, low + 4], [x - 900, y - 60, low - 8]], [[x - 210, y + 60, z + 172], [x - 210, y + 60, z + 184], [x - 900, y + 60, low + 4], [x - 900, y + 60, low - 8]]], 'boards');
    R.ramp([x - 210, y - 60, z + 184], [x - 210, y + 60, z + 184], [x - 900, y + 60, low], [x - 900, y - 60, low]); R.block([x - 210, y - 190, z + 160], [x + 210, y + 190, z + 184], 1); R.block([x - 130, y - 120, z + 184], [x + 110, y + 120, z + 440], 0);
    R.prop('lifebuoy', x - 60, y - 128, z + 250, -90, { solid: false }); R.cyl(P, [x - 200, y + 180, z + 400], 440, 3, 'paint_white', { n: 8 }); R.quads(P, [0, 1, 2, 3].map(k => [[x - 200 - k * 24, y + 180 + 7 * Math.sin(k * 1.5), z + 610], [x - 224 - k * 24, y + 180 + 7 * Math.sin(k * 1.5 + 1.5), z + 608 - k * 2], [x - 224 - k * 24, y + 180 + 7 * Math.sin(k * 1.5 + 1.5), z + 552 - k * 2], [x - 200 - k * 24, y + 180 + 7 * Math.sin(k * 1.5), z + 554]]), i === 1 ? 'cloth_red' : 'cloth_yellow');
    R.part(i % 2 ? 'surf_a' : 'surf_b', x - 260, y + 150, z - 14, 100, {}); R.part(i % 2 ? 'surf_b' : 'surf_a', x - 262, y + 215, z - 14, 80, {});
  });
  for (let i = 0; i < 7; i++) R.part(i % 2 ? 'surf_a' : 'surf_b', 900, -1900 + i * 95, -10, 6 * (i % 3), {});
  for (let i = 0; i < 9; i++) { const y = -12700 + i * 240, x = 5600 + 260 * noise(i, 3, 8); R.part(i % 2 ? 'stone_a' : 'stone_b', x, y, zAt(x, y) - 20, i * 61, { scale: 1 + 1.2 * R.rand(), solid: i % 2 ? [120, 90, 70] : [70, 60, 60] }); }

  // the pier: up a slope from the promenade, out over the water, a wide end with the big wheel
  const py = 4000, hw = 430, top = 270, x1 = 3300, x2 = 13200, x3 = 17400, H2 = 2300;
  R.quads('pier', [[[800, py - hw, K], [800, py + hw, K], [x1, py + hw, top], [x1, py - hw, top]], [[800, py - hw, K - 24], [800, py - hw, K], [x1, py - hw, top], [x1, py - hw, top - 24]], [[800, py + hw, K - 24], [800, py + hw, K], [x1, py + hw, top], [x1, py + hw, top - 24]], [[800, py - hw, K - 24], [800, py + hw, K - 24], [x1, py + hw, top - 24], [x1, py - hw, top - 24]]], 'boards');
  R.ramp([800, py - hw, K], [800, py + hw, K], [x1, py + hw, top], [x1, py - hw, top]); R.block([800, py - hw, -60], [1500, py + hw, K - 4], 1);
  R.box('pier', [x1, py - hw, top - 24], [x2, py + hw, top], 'boards'); R.block([x1, py - hw, top - 40], [x2, py + hw, top], 1);
  R.box('pier', [x2, py - H2, top - 24], [x3, py + H2, top], 'boards'); R.block([x2, py - H2, top - 40], [x3, py + H2, top], 1);
  for (let x = x1 + 200; x < x3; x += 780) { const wide = x > x2 ? H2 - 80 : hw - 60; for (const e of x > x2 ? [-1, -0.5, 0, 0.5, 1] : [-1, 0, 1]) R.cyl('piles', [x, py + e * wide, -330], 1160, 24, 'siding', { n: 12 }); R.box('piles', [x - 20, py - wide - 40, top - 62], [x + 20, py + wide + 40, top - 24], 'siding'); }
  const rail = (ax, ay, bx, by, zA = top, zB = top) => {
    const l = Math.hypot(bx - ax, by - ay), n = Math.round(l / 210); for (let i = 0; i <= n; i++) { const t = i / n, x = lerp(ax, bx, t), y = lerp(ay, by, t), z = lerp(zA, zB, t); R.box('rails', [x - 5, y - 5, z], [x + 5, y + 5, z + 108], 'paint_white'); }
    for (const h of [36, 70, 104]) R.bar('rails', [ax, ay, zA + h], [bx, by, zB + h], h > 100 ? 9 : 5, 'paint_white');
    for (let i = 0; i < Math.ceil(l / 900); i++) { const t0 = i / Math.ceil(l / 900), t1 = (i + 1) / Math.ceil(l / 900), z = Math.min(lerp(zA, zB, t0), lerp(zA, zB, t1)); R.block([Math.min(lerp(ax, bx, t0), lerp(ax, bx, t1)) - 6, Math.min(lerp(ay, by, t0), lerp(ay, by, t1)) - 6, z - 20], [Math.max(lerp(ax, bx, t0), lerp(ax, bx, t1)) + 6, Math.max(lerp(ay, by, t0), lerp(ay, by, t1)) + 6, Math.max(lerp(zA, zB, t0), lerp(zA, zB, t1)) + 112], 1); }
  };
  for (const e of [-1, 1]) { rail(820, py + e * (hw - 12), x1, py + e * (hw - 12), K, top); rail(x1, py + e * (hw - 12), x2, py + e * (hw - 12)); rail(x2, py + e * (hw - 12), x2, py + e * (H2 - 12)); rail(x2, py + e * (H2 - 12), x3 - 12, py + e * (H2 - 12)); }
  rail(x3 - 12, py - H2 + 12, x3 - 12, py + H2 - 12);
  for (let x = x1 + 400, i = 0; x < x2; x += 1500, i++) { const e = i % 2 ? 1 : -1; R.prop('street_lamp', x, py + e * (hw - 50), top, 0, { scale: 1.1 }); R.lamp({ type: 'point', at: [x, py + e * (hw - 50), top + 360], lm: 4200, k: 2800, reach: 1300 }); R.part('bench', x + 500, py - e * (hw - 60), top, e > 0 ? 90 : -90, { solid: [26, 92, 88] }); }
  // huts on the pier
  [[5200, 1, 'deco_pink', 'cloth_red', 'ICE CREAM'], [7400, -1, 'deco_lemon', 'cloth_blue', 'HOT DOGS'], [9600, 1, 'deco_mint', 'cloth_yellow', 'BAIT & TACKLE'], [11600, -1, 'deco_sky', 'cloth_red', 'SOUVENIRS']].forEach(([x, e, s, c, text], i) => {
    const y = py + e * (hw - 150), P = 'hut' + i, o = -e, b = (a, d, m) => R.box(P, [x + Math.min(a[0], d[0]), y + Math.min(a[1] * o, d[1] * o), top + a[2]], [x + Math.max(a[0], d[0]), y + Math.max(a[1] * o, d[1] * o), top + d[2]], m);
    b([-170, -110, 0], [170, 90, 100], s); b([-170, -110, 100], [170, -90, 265], s); for (const q of [-170, 158]) b([q, -90, 100], [q + 12, 90, 265], s); b([-180, 60, 100], [180, 112, 108], 'paint_white'); b([-158, -88, 100], [158, -86, 262], 'paint_dark'); b([-182, -120, 265], [182, 104, 276], 'paint_white');
    for (let k = 0; k < 12; k++) R.quads(P, [[[x - 180 + k * 30, y + 100 * o, top + 262], [x - 150 + k * 30, y + 100 * o, top + 262], [x - 150 + k * 30, y + 205 * o, top + 222], [x - 180 + k * 30, y + 205 * o, top + 222]], [[x - 180 + k * 30, y + 205 * o, top + 222], [x - 150 + k * 30, y + 205 * o, top + 222], [x - 150 + k * 30, y + 206 * o, top + 204], [x - 180 + k * 30, y + 206 * o, top + 204]]], k % 2 ? 'cloth_white' : c);
    b([-150, 92, 276], [150, 100, 334], 'paint_navy'); R.sign(text, [x, y + 101.5 * o, top + 305], o > 0 ? 90 : -90, 36, [255, 240, 210]); for (let k = 0; k < 5; k++) R.prop(['fizz', 'jug', 'can_beans', 'milk', 'bowl'][(k + i) % 5], x - 120 + k * 60, y + 84 * o, top + 108, k * 40, { solid: false });
    R.block([x - 180, y - 112, top], [x + 180, y + 112, top + 276], 1);
  });
  // the hall at the end (a diner, and a shop beside it), the wheel in front of it
  building(R, 'hall', F(15950, py - 900, 0, top), { w: 2300, d: 1000, floors: 0, g: 500, s: 'deco_lemon', trim: 'paint_white', accent: 'deco_coral', neon: 'neon_pink', fin: true, finUp: 300, finW: 110, finY: 60, door: [{ y: -520, half: 270, kind: 'diner' }, { y: 640, half: 235, kind: 'shop' }], shopWin: 180 });
  R.sign('PALMERA PIER', [15950 - 3, py - 900 + 640, top + 500 + 36], 180, 66, [30, 50, 80]);
  const wx = 14900, wy = py + 1150, hub = top + 1420;
  for (const x of [wx - 200, wx + 200]) for (const e of [-1, 1]) { R.bar('stand', [x + (x < wx ? -90 : 90), wy + e * 640, top], [x, wy, hub], 34, 'hull_white'); R.bar('stand', [x + (x < wx ? -45 : 45), wy + e * 330, top + 690], [x + (x < wx ? -45 : 45), wy, top + 690], 14, 'hull_white'); }
  R.cyl('stand', [wx, wy, hub], 440, 20, 'steel', { axis: 'x', n: 16 }); R.box('stand', [wx - 330, wy - 260, top], [wx + 330, wy + 260, top + 34], 'paint_teal'); R.block([wx - 330, wy - 260, top], [wx + 330, wy + 260, top + 34], 1);
  for (const e of [-1, 1]) for (const x of [wx - 290, wx + 290]) R.block([x - 40, wy + e * 640 - 60, top], [x + 40, wy + e * 640 + 60, top + 260], 1);
  R.spins.push({ parts: ['wheel', 'wheel_lights'], at: [wx, wy, hub], speed: 5, hang: ['tub_a', 'tub_b', 'tub_c'], count: 16, radius: 1150 });

  // boats, buoys, what is far off: low islands, a cargo ship
  R.bobs.push({ part: 'boat', at: [8200, 6900, SEA - 12], yaw: 70, scale: 1 }, { part: 'boat', at: [9300, 8300, SEA - 12], yaw: 95, scale: 1.15 }, { part: 'yacht', at: [15200, -5200, SEA - 10], yaw: 35, scale: 1.2 }, { part: 'yacht', at: [26000, 9000, SEA - 10], yaw: 110, scale: 1.4 }, { part: 'yacht', at: [41000, -16000, SEA - 10], yaw: 160, scale: 1.5 }, { part: 'boat', at: [-14600, 5200, SEA - 12], yaw: 0, scale: 1 }, { part: 'yacht', at: [-17400, -6200, SEA - 10], yaw: 200, scale: 1.1 });
  for (const y of [-9000, -4500, -500, 8800, 12000]) R.bobs.push({ prop: 'sea_buoy', at: [9800, y, SEA - 60], yaw: y, scale: 1 });
  for (const [x, y, a, b, h] of [[210000, 120000, 60000, 16000, 2600], [330000, -90000, 90000, 22000, 3400], [60000, 260000, 52000, 15000, 2200], [-40000, -210000, 45000, 14000, 2400]]) {
    const M = 40, ringAt = (k, z, seed) => Array.from({ length: M }, (_, j) => { const q = 2 * Math.PI * j / M, d = 1 + 0.25 * fbm(Math.cos(q) * 2 + x, Math.sin(q) * 2, seed, 3); return [x + Math.cos(q) * a * k * d, y + Math.sin(q) * b * k * d, z]; });
    R.loft('far', [ringAt(1.05, SEA - 300, 1), ringAt(1, SEA + 60, 1), ringAt(0.94, SEA + 260, 1)], 'sand_dry', { open: true }); R.loft('far', [ringAt(0.95, SEA + 200, 1), ringAt(0.9, SEA + h * 0.6, 2), ringAt(0.6, SEA + h, 3), ringAt(0.2, SEA + h * 1.15, 4), ringAt(0.01, SEA + h * 1.17, 4)], 'far_green', { open: true });
  }
  { const c = [180000, -42000], b = (a, d, s) => R.box('far', [c[0] + a[0], c[1] + a[1], SEA + a[2]], [c[0] + d[0], c[1] + d[1], SEA + d[2]], s); b([-1500, -13000, -200], [1500, 12000, 1300], 'paint_navy'); b([-1500, -13000, -200], [1500, 12000, 250], 'paint_red'); b([-1400, -12500, 1300], [1400, -10400, 3900], 'hull_white'); for (let i = 0; i < 13; i++) for (let k = 0; k < 3; k++) b([-1350, -9800 + i * 1600, 1300 + k * 520], [1350, -8300 + i * 1600, 1300 + (k + 1) * 520 - (i * 7 + k * 3) % 3 * 60], ['paint_red', 'metal_blue', 'paint_orange', 'paint_grey', 'paint_teal'][(i * 3 + k) % 5]); }

  // where people walk, where cars stand, where the taxi puts you down; what keeps you out of deep water
  const Z = K + 2;
  R.walks.push({ loop: true, at: [[330, -11500, Z], [360, -4000, Z], [340, 3300, Z], [560, 3300, Z], [600, -4000, Z], [580, -11500, Z]] }, { loop: true, at: [[560, 11500, Z], [600, 5200, Z], [380, 5200, Z], [350, 11500, Z]] },
    { loop: true, at: [[-2280, -11300, Z], [-2250, -900, Z], [-2195, -900, Z], [-2195, -11300, Z]] }, { loop: true, at: [[-2250, 1000, Z], [-2280, 11300, Z], [-2195, 11300, Z], [-2195, 1000, Z]] },
    { loop: true, at: [[600, 3750, Z], [x1, 3940, top + 2], [x2 + 400, 3940, top + 2], [x2 + 400, 4060, top + 2], [x1, 4060, top + 2], [600, 4200, Z]] },
    { loop: true, at: [[4300, -9000, G.at(4300, -9000) + 4], [4350, -2000, G.at(4350, -2000) + 4], [4300, 2600, G.at(4300, 2600) + 4], [4000, 2600, G.at(4000, 2600) + 4], [4050, -2000, G.at(4050, -2000) + 4], [4000, -9000, G.at(4000, -9000) + 4]] });
  for (const [x, y, yaw] of [[-1860, -9300, 90], [-1860, -3600, 90], [-1860, 3200, 90], [-1860, 9000, 90], [-7240, -6400, -90], [-7240, 6000, -90]]) R.cars.push({ at: [x, y, 0], yaw });
  R.spawn = { at: [-740, -900, K], yaw: 0 };
  for (const [a, b] of [[[7000, -19000], [7100, 3500]], [[7000, 4500], [7100, 19000]], [[-13400, -19000], [-13300, 19000]], [[-13400, -15900], [7100, -15800]], [[-13400, 15800], [7100, 15900]], [[7000, 3500], [7100, 4500]]]) R.block([a[0], a[1], -900], [b[0], b[1], a[1] === 3500 ? top - 60 : 500], 2);
  R.span = [-13300, -15800, 17400, 15800];
  R.shot('road', [-1250, -2600, 190], [-1600, 4000, 420], 72); R.shot('beach', [2300, -4300, 230], [6000, 4000, 160], 72); R.shot('front', [120, -3700, 260], [-2600, -6200, 700], 78); R.shot('pier', [3400, 1100, 420], [15000, 4600, 700], 60); R.shot('air', [9500, -9500, 4600], [-2500, 2200, 0], 62); R.shot('back', [-7650, -9000, 190], [-7900, 0, 200], 72); R.shot('head', [12700, 3300, 460], [15600, 4600, 800], 82);
  return R;
}

// ------------------------------------------------------------------------------------------------------------------ COYOTE WELLS

export function desert() {
  const R = new Area('area_desert', 'COYOTE WELLS', { kind: 'desert', blurb: 'the desert: a motel, a gas station, red rock all round' });
  const X0 = -30000, Y0 = -60000, hill = (x, y) => { const off = Math.max(Math.abs(x) - 5200, Math.abs(y) - 13000 > 0 ? Math.abs(x) - 1300 : -1e9); return smooth(off / 14000); };
  const high = (x, y) => { const k = hill(x, y), near = smooth((Math.abs(x) - 760) / 700); return -5 + near * 7 * fbm(x / 900, y / 900, 4) + k * (260 + 900 * Math.max(-0.15, fbm(x / 9000, y / 9000, 7, 5)) + 60 * fbm(x / 1500, y / 1500, 9)); };
  const G = new Ground(X0, Y0, 1000, 61, 121, high);
  R.grounds.push(G); R.raw('ground', G.shape('sand_red'));
  // farther off: plains and hills, no need to walk on them
  const far = new Ground(-600000, -600000, 20000, 61, 61, (x, y) => { const d = Math.max(Math.abs(x) - 30000, Math.abs(y) - 60000); return d < 10000 ? -260 : lerp(-60, 2600 * Math.max(0, 0.25 + fbm(x / 130000, y / 130000, 12)), smooth((d - 10000) / 90000)); });
  R.raw('far', far.shape('sand_red_far'));
  R.quads('far', [[[-3000000, -3000000, -400], [3000000, -3000000, -400], [3000000, 3000000, -400], [-3000000, 3000000, -400]]], 'sand_red_far');
  // the highway, dead straight, and two dirt side roads
  R.box('road', [-560, Y0, -30], [560, -Y0, 0], 'asphalt_old'); for (const e of [-1, 1]) R.box('road', [e * 545 - 7, Y0, 0], [e * 545 + 7, -Y0, 0.7], 'line_white');
  for (let y = Y0 + 300; y < -Y0; y += 1200) R.box('road', [-7, y, 0], [7, y + 420, 0.7], 'line_yellow');
  R.block([-560, Y0, -80], [560, -Y0, 0], 1);
  const Z = 6, pad = (x0, y0, x1, y1, s = 'pavement', z = Z) => { R.box('pads', [x0, y0, z - 60], [x1, y1, z], s); R.block([x0, y0, z - 80], [x1, y1, z], 1); };
  const text = (t, p, yaw, size, c = [255, 236, 214]) => R.sign(t, p, yaw, size, c);

  // the gas station: a roof on posts over the pumps, the shop behind, a tall sign
  pad(700, -9000, 4200, -5200, 'asphalt_old', 3); pad(2500, -8300, 2900, -5900, 'pavement', 12);
  building(R, 'gas', F(2900, -7100, 0, 12), { w: 2000, d: 1100, floors: 0, g: 440, s: 'hull_white', trim: 'paint_red', door: [{ y: 0, half: 235, kind: 'shop' }], parapet: 60 });
  for (const y of [-8100, -6100]) { R.box('canopy', [1580, y - 22, 3], [1640, y + 22, 520], 'hull_white'); R.block([1580, y - 22, 0], [1640, y + 22, 520], 0); R.box('canopy', [1500, y - 210, 3], [1720, y + 210, 18], 'pavement'); R.block([1500, y - 210, 0], [1720, y + 210, 18], 1); for (const o of [-125, 125]) R.part('pump', 1610, y + o, 18, 0, { solid: [30, 44, 175] }); R.prop('bin', 1610, y + 300, 3, 90); }
  R.box('canopy', [950, -8800, 520], [2270, -5400, 600], 'hull_white'); R.box('canopy', [944, -8806, 535], [2276, -5394, 562], 'paint_red'); R.box('canopy', [952, -8798, 517], [2268, -5402, 520.5], 'fridge_white'); R.block([950, -8800, 515], [2270, -5400, 600], 0);
  for (const y of [-8300, -7100, -5900]) for (const x of [1300, 1920]) { R.box('canopy_lights', [x - 60, y - 60, 514], [x + 60, y + 60, 517], 'lamp_white'); R.lamp({ type: 'rect', at: [x, y, 512], lm: 9000, k: 4300, reach: 1500, w: 110, h: 110 }); }
  R.cyl('signs', [800, -5350, 420], 860, 14, 'steel', { n: 12 }); R.box('signs', [785, -5560, 640], [815, -5140, 900], 'paint_red'); R.box('signs', [783, -5550, 650], [817, -5150, 740], 'hull_white'); for (const [x, yaw] of [[819, 0], [781, 180]]) { text('GAS', [x, -5350, 820], yaw, 110); text('REGULAR 3.89', [x, -5350, 694], yaw, 52, [30, 30, 34]); } R.block([786, -5364, 0], [814, -5336, 640], 1);
  // the diner, long and low, chrome and red, its name on the roof
  pad(700, -4400, 4200, -800, 'asphalt_old', 3); pad(1650, -3900, 2050, -1300, 'pavement', 12);
  building(R, 'diner', F(2050, -2600, 0, 12), { w: 2300, d: 1000, floors: 0, g: 430, s: 'hull_white', base: 'paint_red', trim: 'chrome', accent: 'paint_red', frame: 'chrome', neon: 'neon_pink', fin: true, finY: -760, finUp: 330, finW: 70, door: [{ y: 0, half: 270, kind: 'diner' }], shopWin: 240, parapet: 50 });
  text('EAT', [2050 - 62, -2600 - 760, 12 + 640], 180, 120); for (let i = 0; i < 4; i++) R.prop('picnic_table', 1250, -4050 + i * 420, 3, 90);
  // the bank, a small one, pale stone and adobe; the liquor store; the garage in rusty iron
  pad(1300, -500, 3000, 1700, 'pavement', 12); building(R, 'bank', F(1700, 600, 0, 12), { w: 1500, d: 1100, floors: 1, g: 440, s: 'adobe_pale', trim: 'stucco_warm', door: [{ y: 0, half: 290, kind: 'bank' }], win: 130 });
  pad(1300, 2100, 3000, 4000, 'pavement', 12); building(R, 'liquor', F(1700, 3050, 0, 12), { w: 1500, d: 1000, floors: 0, g: 420, s: 'adobe', trim: 'siding', accent: 'siding', frame: 'siding', door: [{ y: 0, half: 225, kind: 'liquor' }], shopWin: 180, parapet: 120 });
  for (let i = 0; i < 9; i++) R.cyl('vigas', [1664, 2370 + i * 170, 400], 90, 9, 'siding', { axis: 'x', n: 10 });
  pad(700, 4600, 4300, 8300, 'sand_red', 2); pad(1900, 5400, 2300, 7400, 'pavement', 12); building(R, 'garage', F(2300, 6400, 0, 12), { w: 1900, d: 1300, floors: 0, g: 500, s: 'iron', trim: 'iron_rust', accent: 'iron_rust', blank: true, door: [{ y: -280, half: 260, kind: 'garage' }], parapet: 30, bare: true });
  text('COYOTE MOTORS', [2300 - 4, 6400 + 470, 12 + 420], 180, 62, [255, 220, 170]);
  for (const [x, y, n] of [[1500, 7700, 5], [1580, 7770, 4], [1500, 7850, 3], [3900, 5300, 4]]) { for (let k = 0; k < n; k++) R.lathe('tyres', x + (k % 2) * 4, y, [[17, k * 21 + 4], [30, k * 21 + 3], [33, k * 21 + 8], [33, k * 21 + 18], [30, k * 21 + 23], [17, k * 21 + 22]], 18, 'rubber_black', { open: true }); R.block([x - 33, y - 33, 0], [x + 33, y + 33, n * 21], 1); }
  R.prop('car_covered', 1350, 5200, 2, 78); R.prop('car_covered', 3700, 8000, 2, 200); for (const [x, y] of [[1980, 7550], [2050, 7600], [2000, 7640]]) R.prop('barrel', x, y, 2, x); R.prop('propane', 2220, 7480, 12, 0); R.prop('tool_chest', 2220, 7330, 12, 180);

  // across the road: the motel round its pool
  pad(-4300, -9000, -700, -4200, 'asphalt_old', 3); pad(-3000, -8700, -2600, -4500, 'pavement', 12);
  building(R, 'motel', F(-3000, -6600, 180, 12), { w: 4000, d: 800, floors: 0, g: 360, s: 'adobe_pale', trim: 'paint_teal', accent: 'paint_teal', frame: 'paint_teal', blank: true, parapet: 40, bare: true, door: [{ y: -1500, half: 250, kind: 'office' }, { y: -620, half: 90, kind: 'home', front: 'narrow' }, { y: 60, half: 90, kind: 'home', front: 'narrow' }, { y: 740, half: 90, kind: 'home', front: 'narrow' }, { y: 1420, half: 90, kind: 'home', front: 'narrow' }] });
  for (const o of [-280, 400, 1080, 1760]) { const y = -6600 - o; R.box('motel_bits', [-3000, y - 80, 112], [-2996, y + 80, 232], 'glass_dark'); R.box('motel_bits', [-3000, y - 88, 104], [-2992, y + 88, 112], 'paint_teal'); R.box('motel_bits', [-3000, y - 88, 232], [-2992, y + 88, 240], 'paint_teal'); for (const e of [-88, 80]) R.box('motel_bits', [-3000, y + e, 104], [-2992, y + e + 8, 240], 'paint_teal'); R.box('motel_bits', [-2994, y - 62, 24], [-2950, y + 34, 74], 'fridge_white'); R.prop('plastic_chair', -2920, y + 120, 12, 0); }
  R.box('motel_bits', [-3000, -8640, 352], [-2660, -4560, 372], 'paint_teal'); for (let y = -8500; y < -4600; y += 640) { R.box('motel_bits', [-2690, y, 12], [-2674, y + 16, 352], 'paint_white'); R.block([-2690, y, 0], [-2674, y + 16, 352], 1); } R.block([-3000, -8640, 350], [-2660, -4560, 375], 1);
  R.box('pool', [-2300, -7300, 3], [-1300, -5700, 14], 'fridge_white'); R.box('pool', [-2220, -7220, 14], [-1380, -5780, 15], 'pool_water'); R.block([-2300, -7300, 0], [-1300, -5700, 14], 1);
  for (let i = 0; i < 5; i++) { R.part(i % 2 ? 'lounge_red' : 'lounge_blue', -2430, -7100 + i * 320, 3, 90, { solid: [95, 30, 40] }); if (i % 2 === 0) R.part('umb_yellow', -2430, -6960 + i * 320, -16, 0, {}); }
  R.cyl('signs', [-820, -4500, 480], 960, 16, 'paint_teal', { n: 12 }); R.box('signs', [-836, -4780, 560], [-804, -4220, 980], 'paint_navy'); R.box('signs', [-838, -4790, 470], [-802, -4210, 545], 'hull_white'); R.box('signs', [-839, -4790, 984], [-801, -4210, 996], 'neon_pink'); R.box('signs', [-839, -4790, 548], [-801, -4210, 558], 'neon_cyan');
  for (const [x, yaw] of [[-799, 0], [-841, 180]]) { text('COYOTE', [x, -4500, 880], yaw, 118, [255, 190, 120]); text('MOTEL', [x, -4500, 740], yaw, 118); text('POOL  TV  VACANCY', [x, -4500, 508], yaw, 40, [180, 20, 20]); } R.block([-836, -4516, 0], [-804, -4484, 480], 1);
  // the old gym and the trading post, wooden fronts on a boardwalk
  R.box('walk', [-2050, -2700, -20], [-1650, 3500, 24], 'boards'); R.block([-2050, -2700, -40], [-1650, 3500, 24], 1); R.ramp([-1650, -2700, 24], [-1650, 3500, 24], [-1560, 3500, -4], [-1560, -2700, -4]); R.quads('walk', [[[-1650, -2700, 24], [-1650, 3500, 24], [-1560, 3500, -6], [-1560, -2700, -6]]], 'boards');
  building(R, 'gym', F(-2050, -1600, 180, 24), { w: 1500, d: 1000, floors: 0, g: 430, s: 'siding', trim: 'paint_cream', accent: 'paint_red', door: [{ y: 0, half: 250, kind: 'gym' }], shopWin: 160, parapet: 190, bare: true });
  building(R, 'post', F(-2050, 400, 180, 24), { w: 1500, d: 1000, floors: 0, g: 430, s: 'siding', trim: 'paint_teal', accent: 'paint_teal', frame: 'paint_teal', door: [{ y: 0, half: 215, kind: 'jeweller' }], shopWin: 180, parapet: 130, bare: true });
  building(R, 'store', F(-2050, 2400, 180, 24), { w: 1500, d: 1000, floors: 1, g: 430, s: 'siding', trim: 'paint_cream', accent: 'paint_green', door: [{ y: 0, half: 235, kind: 'shop' }], shopWin: 160, parapet: 150, bare: true, win: 130 });
  text('TRADING POST', [-2050 + 5, 400, 24 + 500], 0, 74, [120, 225, 215]); text('GENERAL STORE', [-2050 + 5, 2400, 24 + 830], 0, 66, [245, 230, 190]); text('EST. 1931', [-2050 + 5, -1600, 24 + 520], 0, 60, [245, 225, 190]);
  for (let y = -2600; y <= 3400; y += 600) { R.box('walk', [-1690, y, 24], [-1676, y + 14, 350], 'siding'); R.block([-1690, y, 24], [-1676, y + 14, 350], 1); } R.obox('walk', [-1850, 400, 362], [215, 3080, 5], { pitch: -5 }, 'iron_rust'); for (const y of [-2350, -950, 1250, 1700, 3150]) R.part('bench', -1960, y, 24, 0, { solid: [26, 92, 88] });
  // houses, and a trailer
  [[4900, 'adobe', 'iron_rust'], [7100, 'siding', 'iron'], [9300, 'paint_cream', 'iron_rust']].forEach(([y, s, roof], i) => { house(R, 'h' + i, F(-2700, y, 180, 8), { w: 1250, d: 900, s, roof, up: 160, trim: i === 1 ? 'paint_white' : 'siding', door: { y: i % 2 ? 160 : -160, kind: 'house' } }); pad(-2700, y - (i % 2 ? 160 : -160) - 90, -1700, y - (i % 2 ? 160 : -160) + 90, 'pavement', 5); for (let q = y - 900; q <= y + 900; q += 200) if (Math.abs(q - y + (i % 2 ? 160 : -160)) > 180) R.part('fence', -1700, q, 0, 0, { solid: [8, 100, 100] }); });
  { const x = 2600, y = 9900, n = 20; R.loft('trailer', [-430, -420, -330, 330, 420, 430].map((q, i) => Array.from({ length: n }, (_, j) => { const a = 2 * Math.PI * j / n, k = [0.72, 0.86, 1, 1, 0.86, 0.72][i]; return [x + Math.sign(Math.cos(a)) * Math.abs(Math.cos(a)) ** 0.45 * 128 * k, y + q, 190 + Math.sign(Math.sin(a)) * Math.abs(Math.sin(a)) ** 0.45 * 132 * k]; })), 'chrome'); R.box('trailer', [x - 131, y - 60, 72], [x - 127, y + 30, 268], 'paint_white'); for (const o of [-300, 120, 240]) R.box('trailer', [x - 132, y + o, 180], [x - 127, y + o + 90, 245], 'glass_dark'); for (const e of [-1, 1]) R.cyl('trailer', [x + e * 104, y + 40, 34], 24, 34, 'rubber_black', { axis: 'x', n: 18 }); R.box('trailer', [x - 40, y - 430, 40], [x + 40, y + 420, 66], 'black_matte'); R.block([x - 130, y - 430, 0], [x + 130, y + 430, 320], 0); R.part('umb_red', x - 330, y - 40, -20, 0); for (const o of [-90, 70]) R.prop('plastic_chair', x - 330, y - 40 + o, -2, o > 0 ? -90 : 90); R.prop('propane', x - 170, y - 300, -2, 0); }

  // the water tower, the wind pump with its tank, the poles along the road, billboards
  const twX = -4900, twY = 1500; for (const [a, b] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) { R.bar('tower', [twX + a * 330, twY + b * 330, -30], [twX + a * 200, twY + b * 200, 1300], 26, 'siding'); R.block([twX + a * 330 - 30, twY + b * 330 - 30, 0], [twX + a * 330 + 30, twY + b * 330 + 30, 400], 1); }
  for (const z of [350, 800]) for (const [a, b, c, d] of [[-1, -1, 1, -1], [1, -1, 1, 1], [1, 1, -1, 1], [-1, 1, -1, -1]]) { const k = lerp(330, 200, z / 1300), k2 = lerp(330, 200, (z + 420) / 1300); R.bar('tower', [twX + a * k, twY + b * k, z], [twX + c * k, twY + d * k, z], 12, 'siding'); R.bar('tower', [twX + a * k, twY + b * k, z], [twX + c * k2, twY + d * k2, z + 420], 7, 'steel'); }
  R.box('tower', [twX - 300, twY - 300, 1300], [twX + 300, twY + 300, 1326], 'boards'); R.lathe('tower', twX, twY, [[1, 1326], [262, 1326], [268, 1500], [262, 1850], [1, 1850]], 30, 'siding'); for (const z of [1380, 1560, 1760]) R.lathe('tower', twX, twY, [[270, z], [272, z + 6], [270, z + 12]], 30, 'steel', { open: true }); R.lathe('tower', twX, twY, [[300, 1840], [292, 1856], [6, 2070]], 30, 'iron_rust'); text('COYOTE WELLS', [twX + 276, twY, 1620], 0, 84, [250, 235, 205]); text('COYOTE WELLS', [twX - 276, twY, 1620], 180, 84, [250, 235, 205]);
  const pmX = 5600, pmY = -400, pmZ = G.at(pmX, pmY); for (const [a, b] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) R.bar('pumphouse', [pmX + a * 120, pmY + b * 120, pmZ - 20], [pmX + a * 16, pmY + b * 16, pmZ + 900], 9, 'steel'); for (const z of [200, 450, 700]) { const k = lerp(120, 16, z / 900); for (const [a, b, c, d] of [[-1, -1, 1, -1], [1, -1, 1, 1], [1, 1, -1, 1], [-1, 1, -1, -1]]) R.bar('pumphouse', [pmX + a * k, pmY + b * k, pmZ + z], [pmX + c * k, pmY + d * k, pmZ + z], 5, 'steel'); } R.block([pmX - 125, pmY - 125, pmZ - 20], [pmX + 125, pmY + 125, pmZ + 400], 1);
  R.quads('pumphouse', [[[pmX + 60, pmY, pmZ + 900], [pmX + 230, pmY, pmZ + 860], [pmX + 250, pmY, pmZ + 960], [pmX + 60, pmY, pmZ + 910]]], 'iron_double'); R.spins.push({ parts: ['windpump'], at: [pmX - 50, pmY, pmZ + 905], speed: 70, hang: [], count: 0, radius: 0 });
  R.lathe('pumphouse', pmX - 420, pmY, [[180, pmZ - 30], [180, pmZ + 70], [172, pmZ + 70], [172, pmZ + 40], [1, pmZ + 40]], 26, 'iron_double', { open: true }); R.block([pmX - 600, pmY - 180, pmZ - 20], [pmX - 240, pmY + 180, pmZ + 70], 1);
  const poleX = -1180; for (let y = Y0 + 2000; y <= -Y0 - 2000; y += 4000) { const z = G.at(poleX, y); if (Math.abs(y + 4500) < 500) continue; R.part('pole', poleX, y, z, 90, { solid: [16, 16, 900] }); }
  { const wires = []; for (let y = Y0 + 2000; y < -Y0 - 2000; y += 4000) for (const [dx, h] of [[-108, 893], [-56, 893], [52, 893], [104, 893], [-108, 813], [104, 813]]) { const za = G.at(poleX, y), zb = G.at(poleX, y + 4000); for (let i = 0; i < 8; i++) { const p = t => [poleX + dx, y + 4000 * t, lerp(za, zb, t) + h - 330 * t * (1 - t)], a = p(i / 8), b = p((i + 1) / 8); wires.push([[a[0] - 1.6, a[1], a[2] - 1.6], [a[0] + 1.6, a[1], a[2] + 1.6], [b[0] + 1.6, b[1], b[2] + 1.6], [b[0] - 1.6, b[1], b[2] - 1.6]]); } } R.quads('wires', wires, 'wire'); }
  [[1500, -14500, -14, 'NEXT GAS', '140 MILES', 'paint_red'], [-1500, 13800, 194, 'WELCOME TO', 'COYOTE WELLS', 'paint_teal'], [1600, 24000, -8, 'HOTCAKES!', "ROSIE'S  2 MILES", 'paint_yellow'], [-1600, -26000, 188, 'SEE THE', 'RED TABLES', 'paint_orange']].forEach(([x, y, yaw, a, b, s], i) => {
    const z = G.at(x, y), P = 'board' + i, c = Math.cos(rad(yaw)), n = Math.sin(rad(yaw)), at = (l, w, h) => [x + l * c - w * n, y + l * n + w * c, z + h], face2 = y > 0 ? 1 : -1;
    for (const l of [-380, 0, 380]) R.bar(P, at(l, 0, -40), at(l, 0, 760), 22, 'siding'); R.obox(P, at(0, 0, 560), [620, 7, 230], { yaw }, s); R.obox(P, at(0, 9 * face2, 560), [600, 2, 212], { yaw }, 'paint_cream'); R.obox(P, at(0, 11.5 * face2, 455), [600, 1.5, 70], { yaw }, s);
    R.sign(a, at(0, 13.5 * face2, 650), yaw + 90 * face2, 110, [40, 30, 28]); R.sign(b, at(0, 14.5 * face2, 455), yaw + 90 * face2, 96, [255, 244, 222]); R.block([x - 400, y - 110, z - 20], [x + 400, y + 110, z + 760], 1);
  });
  for (const e of [-1, 1]) for (const x of [-400, -80, 240]) R.part('barrier', x + 80, e * 58600, 0, 90, { solid: [10, 150, 105] });

  // what grows and lies about: cacti, dry bushes, red stones; and the red tables on the skyline
  const clear = (x, y) => Math.abs(x) > 900 && !(Math.abs(x) < 5300 && y > -9600 && y < 11200);
  const scatter = (n, spread, fn) => { let i = 0, k = 0; while (i < n && k++ < n * 20) { const x = (R.rand() * 2 - 1) * spread[0], y = (R.rand() * 2 - 1) * spread[1]; if (!clear(x, y)) continue; fn(x, y, G.at(x, y), i++); } };
  scatter(90, [17000, 40000], (x, y, z, i) => R.part(['cactus_a', 'cactus_b', 'cactus_c'][i % 3], x, y, z - 6, R.rand() * 360, { scale: 0.8 + 0.5 * R.rand(), solid: [24, 24, 200] }));
  scatter(70, [21000, 46000], (x, y, z, i) => { const s = 0.7 + 1.6 * R.rand(); R.part(['rock_a', 'rock_b', 'rock_c'][i % 3], x, y, z - 14, R.rand() * 360, { scale: s, solid: [[120, 90, 80], [70, 70, 70], [220, 150, 100]][i % 3].map(v => v * s) }); });
  scatter(170, [9000, 24000], (x, y, z, i) => R.prop(i % 3 ? 'shrub_a' : 'shrub_b', x, y, z - 2, R.rand() * 360, { solid: false, scale: 1.1 + 1.2 * R.rand() }));
  scatter(620, [12000, 30000], (x, y, z, i) => R.part(['sage_a', 'sage_b', 'grass_dry'][i % 3], x, y, z, R.rand() * 360, { scale: 0.8 + 0.9 * R.rand() }));
  for (let i = 0; i < 150; i++) { const e = R.rand() < 0.5 ? -1 : 1, x = e * (640 + 260 * R.rand()), y = -20000 + 40000 * R.rand(); if (y > -9200 && y < 8500 && (e > 0 || y < -4000 || y > -2800)) continue; R.part(i % 3 ? 'grass_dry' : 'sage_b', x, y, G.at(x, y), R.rand() * 360, { scale: 0.7 + 0.6 * R.rand() }); }
  for (const [x, y, k] of [[950, -9700, 'a'], [-1000, -3500, 'b'], [980, -4800, 'c'], [-3600, 3900, 'a'], [4700, 2000, 'b'], [4500, -4900, 'a'], [-1400, 10900, 'b']]) R.part('cactus_' + k, x, y, G.at(x, y) - 6, x, { solid: [24, 24, 200] });
  for (const [k, x, y, s, yaw] of [['mesa_a', -95000, 60000, 1, 20], ['mesa_b', -60000, 105000, 1, 0], ['mesa_b', 78000, 90000, 1.15, 70], ['mesa_a', 130000, 10000, 1.2, 100], ['mesa_c', 90000, -95000, 1, 40], ['mesa_c', -150000, -50000, 1.3, 160], ['mesa_a', -70000, -120000, 0.9, 60], ['mesa_b', 20000, 170000, 1.3, 30], ['mesa_c', 210000, 120000, 1.6, 0], ['mesa_a', -210000, 130000, 1.7, 130]]) R.part(k, x, y, -200, yaw, { scale: s });

  // people, cars, where the taxi stops
  R.walks.push({ loop: true, at: [[-1760, -2500, 26], [-1760, 3300, 26], [-1860, 3300, 26], [-1860, -2500, 26]] }, { loop: true, at: [[1780, -3800, 14], [1780, -1400, 14], [1880, -1400, 14], [1880, -3800, 14]] }, { loop: true, at: [[-2560, -8500, 5], [-2560, -4700, 5], [-1250, -4700, 5], [-1250, -8500, 5]] }, { loop: true, at: [[1100, -8600, 5], [1100, -5600, 5], [2380, -5600, 5], [2380, -8600, 5]] });
  for (const [x, y, yaw] of [[1330, -7100, 90], [1250, -2200, 0], [-1450, -7600, 180], [1150, 6200, 90], [-1350, 800, 90]]) R.cars.push({ at: [x, y, 4], yaw });
  R.spawn = { at: [-1150, -600, -2], yaw: 180 };
  for (const e of [-1, 1]) { R.block([-30000, e > 0 ? 58900 : -59000, -400], [30000, e > 0 ? 59000 : -58900, 3000], 2); R.block([e > 0 ? 28900 : -29000, -60000, -400], [e > 0 ? 29000 : -28900, 60000, 3000], 2); }
  R.span = [-29000, -59000, 29000, 59000];
  R.shot('road', [200, -11500, 200], [-300, 4000, 330], 68); R.shot('gas', [-300, -9400, 230], [2200, -6800, 330], 78); R.shot('motel', [-700, -9000, 330], [-2700, -5600, 200], 80); R.shot('main', [-300, 4300, 200], [-2100, 0, 330], 75); R.shot('air', [9500, -13500, 3600], [-800, 0, 0], 62); R.shot('east', [300, 1500, 190], [2400, -2700, 330], 78);
  return R;
}

export const designAreas = () => [beach(), desert()];

// ------------------------------------------------------------------------------------------------------------------ for the game

const partToken = k => `SCR_area_parts_${k}_X`;

export function areaHeader(areas) {
  const L = ["// Sunset City's towns outside the city: where everything goes. Made by unreal/tools/interiors/rooms.mjs from areas.mjs (do not change it here).",
    '// cm, from the middle of the town (x east, y north to south as Unreal has it, z up). SunsetCityAreas.cpp builds them from it.', '#pragma once', '', '#include "SunsetCityInteriorData.h"', '', 'namespace SunsetAreaData', '{',
    '\tusing SunsetInteriorData::FProp;', '\tusing SunsetInteriorData::FBlock;          // (Kind 2: only stops you, not the camera or a bullet)', '\tusing SunsetInteriorData::FLamp;',
    '\tstruct FDoor { const char* Kind; const char* Front; float X, Y, Z, Yaw; };          // Kind: the room behind it; Front: what it looks like from the street; Yaw: the way in',
    '\tstruct FSign { const char* Text; float X, Y, Z, Yaw, Size; int R, G, B; };',
    '\tstruct FWalk { const float* At; int Num; };          // x, y, z of each corner; round and round',
    '\tstruct FCarSpot { float X, Y, Z, Yaw; };',
    '\tstruct FSpin { const char* const* Parts; int NumParts; const char* const* Hang; int NumHang; int Count; float X, Y, Z, Speed, Radius; };          // turns about its x (degrees a second); Hang: hung round it, kept upright',
    '\tstruct FBob { const char* Model; float X, Y, Z, Yaw, Scale; };          // floats',
    '\tstruct FRamp { float P[12]; };          // four corners, to be walked on',
    '\tstruct FGroundGrid { float X0, Y0, Step; int NX, NY; const short* H; };          // each square cut from its first corner to the one opposite',
    '\tstruct FArea', '\t{', '\t\tconst char* Name; const char* Title; const char* Kind; const char* Blurb;',
    '\t\tconst char* const* Pieces; int NumPieces; const FProp* Props; int NumProps; const FBlock* Blocks; int NumBlocks; const FLamp* Lamps; int NumLamps;',
    '\t\tconst FDoor* Doors; int NumDoors; const FSign* Signs; int NumSigns; const FWalk* Walks; int NumWalks; const FCarSpot* Cars; int NumCars;',
    '\t\tconst FSpin* Spins; int NumSpins; const FBob* Bobs; int NumBobs; const FRamp* Ramps; int NumRamps; FGroundGrid Ground;',
    '\t\tfloat SpawnX, SpawnY, SpawnZ, SpawnYaw, X0, Y0, X1, Y1, Sea;          // X0 to Y1: how far you may go; Sea: how high the water is (or -100000)', '\t};', ''];
  const T = { point: 0, spot: 1, rect: 2 }, nums = a => a.map(f1).join(', ');
  for (const R of areas) {
    const n = camel(R.name), list = (type, name, items, line) => { if (!items.length) return; L.push(`\tstatic const ${type} ${n}${name}[] = {`); for (const i of items) L.push(`\t\t{ ${line(i)} },`); L.push('\t};'); };
    L.push(`\tstatic const char* const ${n}Pieces[] = { ${Object.keys(R.pieces).sort().map(p => c(`SCR_${R.name}_${p}_X`)).join(', ')} };`);
    list('FProp', 'Props', R.props, p => `${c(p.part ? p.token : `SCM_${p.key}_X`)}, ${nums([...p.at, p.yaw, ...p.scale.map(v => Math.round(v * 100) / 100)])}, -1`);
    list('FBlock', 'Blocks', R.blocks, b => `${nums([...b.min, ...b.max])}, ${b.kind}`);
    list('FLamp', 'Lamps', R.lamps, l => `${T[l.type]}, ${nums([...l.at, l.pitch, l.yaw, l.lm, l.k, l.reach, l.cone, l.w, l.h, l.soft])}, ${l.shadow}, ${l.window}`);
    list('FDoor', 'Doors', R.doors, d => `${c(d.kind)}, ${c(d.front)}, ${nums([...d.at, d.yaw])}`);
    list('FSign', 'Signs', R.signs, s => `${c(s.text)}, ${nums([...s.at, s.yaw, s.size])}, ${s.color.join(', ')}`);
    R.walks.forEach((w, i) => L.push(`\tstatic const float ${n}Walk${i}[] = { ${nums(w.at.flat())} };`));
    if (R.walks.length) L.push(`\tstatic const FWalk ${n}Walks[] = { ${R.walks.map((w, i) => `{ ${n}Walk${i}, ${w.at.length} }`).join(', ')} };`);
    list('FCarSpot', 'Cars', R.cars, q => nums([...q.at, q.yaw]));
    R.spins.forEach((s, i) => { L.push(`\tstatic const char* const ${n}Spin${i}[] = { ${s.parts.map(k => c(partToken(k))).join(', ')} };`); if (s.hang.length) L.push(`\tstatic const char* const ${n}Hang${i}[] = { ${s.hang.map(k => c(partToken(k))).join(', ')} };`); });
    if (R.spins.length) L.push(`\tstatic const FSpin ${n}Spins[] = { ${R.spins.map((s, i) => `{ ${n}Spin${i}, ${s.parts.length}, ${s.hang.length ? `${n}Hang${i}` : 'nullptr'}, ${s.hang.length}, ${s.count}, ${nums([...s.at, s.speed, s.radius])} }`).join(', ')} };`);
    list('FBob', 'Bobs', R.bobs, b => `${c(b.prop ? `SCM_${b.prop}_X` : partToken(b.part))}, ${nums([...b.at, b.yaw, b.scale])}`);
    list('FRamp', 'Ramps', R.ramps, r => `{ ${nums(r.flat())} }`);
    const g = R.grounds[0]; L.push(`\tstatic const short ${n}Ground[] = {`); for (let j = 0; j < g.ny; j++) L.push('\t\t' + g.h.slice(j * g.nx, (j + 1) * g.nx).join(', ') + ','); L.push('\t};', '');
  }
  L.push('\tstatic const FArea Areas[] = {');
  for (const R of areas) {
    const n = camel(R.name), g = R.grounds[0], cnt = (a, len) => (len ? `${n}${a}, UE_ARRAY_COUNT(${n}${a})` : 'nullptr, 0');
    L.push(`\t\t{ ${[R.name, R.title, R.kind, R.blurb].map(c).join(', ')},`, `\t\t  ${cnt('Pieces', 1)}, ${cnt('Props', R.props.length)}, ${cnt('Blocks', R.blocks.length)}, ${cnt('Lamps', R.lamps.length)},`,
      `\t\t  ${cnt('Doors', R.doors.length)}, ${cnt('Signs', R.signs.length)}, ${cnt('Walks', R.walks.length)}, ${cnt('Cars', R.cars.length)},`, `\t\t  ${cnt('Spins', R.spins.length)}, ${cnt('Bobs', R.bobs.length)}, ${cnt('Ramps', R.ramps.length)}, { ${nums([g.x0, g.y0, g.d])}, ${g.nx}, ${g.ny}, ${n}Ground },`,
      `\t\t  ${nums([...R.spawn.at, R.spawn.yaw, ...R.span, R.sea ?? -100000])} },`);
  }
  L.push('\t};', '}');
  return L.join('\n') + '\n';
}

// What the browser preview draws: each town from its shots, by an afternoon sun, with the shop fronts on its buildings.
export function areaViews(areas, parts, fronts, made, builtDir, srcDir, w = 1280, h = 720) {
  const root = commonRoot(builtDir, srcDir), url = p => fileUrl(root, path.resolve(builtDir, p)), byToken = Object.fromEntries(made.map(m => [m.token, url(m.path)])), views = [];
  for (const R of areas) {
    const items = [], put = (t, o) => { if (!byToken[t]) throw new Error('not built: ' + t); items.push({ gltf: byToken[t], ...o }); };
    for (const p of Object.keys(R.pieces)) put(`SCR_${R.name}_${p}_X`, { at: [0, 0, 0], shadow: p !== 'far' && p !== 'sea', sea: p === 'sea' });
    for (const p of R.props) put(p.part ? p.token : `SCM_${p.key}_X`, { at: p.at, yaw: p.yaw, scale: p.scale });
    for (const b of R.bobs) put(b.prop ? `SCM_${b.prop}_X` : partToken(b.part), { at: b.at, yaw: b.yaw, scale: b.scale });
    for (const s of R.spins) { for (const k of s.parts) put(partToken(k), { at: s.at }); for (let i = 0; i < s.count; i++) { const q = 2 * Math.PI * i / s.count; put(partToken(s.hang[i % s.hang.length]), { at: [s.at[0], s.at[1] + Math.cos(q) * s.radius, s.at[2] + Math.sin(q) * s.radius] }); } }
    for (const d of R.doors) { const f = fronts.find(q => q.kind === d.front); if (!f) throw new Error('no front ' + d.front); const at = F(d.at[0], d.at[1], d.yaw, d.at[2]); for (const p of Object.keys(f.pieces)) put(`SCR_${f.name}_${p}_X`, { at: d.at, yaw: d.yaw }); for (const p of f.props) { const q = fpt(at, ...p.at); put(`SCM_${p.key}_X`, { at: q, yaw: p.yaw + d.yaw, scale: p.scale }); } }
    const g = R.grounds[0], sea = R.sea === undefined ? undefined : { z: R.sea, x0: g.x0, y0: g.y0, d: g.d, nx: g.nx, h: g.h };
    for (const s of R.shots) views.push({ name: `${R.name}-${s.name}`, w, h, ev: 14.2, fill: 2.6, camera: { at: s.at, look: s.look, fov: s.fov, far: 40000 }, items, lights: [], sun: { from: [6500, -4200, 5200], lux: 95000, reach: 6500 }, sky: true, signs: R.signs, sea });
  }
  return views;
}
