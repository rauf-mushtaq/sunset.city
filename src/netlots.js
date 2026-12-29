// The new city's plots (newcity.js builds on them): a row of them down each side of every road, each a rectangle facing the road across the pavement,
// wider and deeper downtown (towers), smaller further out (flats, shops), and narrow house plots in the suburbs, with gaps between them. A plot that would
// reach onto another road or its pavement, into the river or a landmark's ground, or onto a plot already placed is made shallower, then given up.
// Worked out once, the first time the new city is built, the same every time (it depends only on the roads).
import { EDGES, NODES, roadSdf, KEEP_OUT } from './roadnet.js';
import { riverSdf, inRiverBox } from './rivercourse.js';
import { deckAt } from './deck.js';
import { hash3 } from './util.js';

const PAVE = 4.5;
export const zoneOf = (x, z) => { const d = Math.max(Math.abs(x), Math.abs(z)); return d < 520 ? 'down' : d < 1000 ? 'mid' : d < 1500 ? 'low' : 'sub'; };
const GAP = { down: [1, 1.5], mid: [1.5, 3], low: [3, 4], sub: [3, 5] };                                                  // between neighbouring plots (m, and up to this much more)
const SIZES = { down: [30, 46, 28, 44], mid: [20, 34, 20, 34], low: [15, 26, 16, 28], sub: [13, 17, 16, 22] };          // width min/max, depth min/max
let LOTS = null;
// Occupancy: 4 m cells already taken by a plot.
const OC = 4, occ = new Set(), ok = (x, z) => Math.floor(x / OC) * 100003 + Math.floor(z / OC);
// (whether a new plot overlaps one already placed is worked out exactly, quad against quad, so plots can stand a metre apart downtown)
const LG = new Map(), LC = 64, lk = (cx, cz) => cx * 65536 + cz;
function sepAxis(A, B, gap) {
  for (const Q of [A, B]) for (let k = 0; k < 4; k++) {
    const a = Q[k], b = Q[(k + 1) % 4], ax = -(b[1] - a[1]), az = b[0] - a[0], l = Math.hypot(ax, az) || 1;
    let a0 = 1e18, a1 = -1e18, b0 = 1e18, b1 = -1e18;
    for (const p of A) { const d = (p[0] * ax + p[1] * az) / l; a0 = Math.min(a0, d); a1 = Math.max(a1, d); }
    for (const p of B) { const d = (p[0] * ax + p[1] * az) / l; b0 = Math.min(b0, d); b1 = Math.max(b1, d); }
    if (a1 + gap <= b0 || b1 + gap <= a0) return true;
  }
  return false;
}
function quadCells(P, fn) { let x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9; for (const [x, z] of P) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); z0 = Math.min(z0, z); z1 = Math.max(z1, z); } for (let cx = Math.floor(x0 / LC); cx <= Math.floor(x1 / LC); cx++) for (let cz = Math.floor(z0 / LC); cz <= Math.floor(z1 / LC); cz++) fn(lk(cx, cz)); }
function free(poly, gap = 0.8) { let ok2 = true; quadCells(poly, k => { if (ok2) for (const Q of LG.get(k) || []) if (!sepAxis(poly, Q, gap)) { ok2 = false; break; } }); return ok2; }
function take(poly) { for (const [x, z] of sample(poly, 2)) occ.add(ok(x, z)); quadCells(poly, k => { let a = LG.get(k); if (!a) LG.set(k, a = []); a.push(poly); }); }
function sample(P, st = 3) {                                          // points over a convex quad (corners, edges, inside)
  const out = [], [a, b, c, d] = P;
  for (let u = 0; u <= 1.0001; u += st / Math.max(4, Math.hypot(b[0] - a[0], b[1] - a[1]))) for (let v = 0; v <= 1.0001; v += st / Math.max(4, Math.hypot(d[0] - a[0], d[1] - a[1]))) {
    const x0 = a[0] + (b[0] - a[0]) * u, z0 = a[1] + (b[1] - a[1]) * u, x1 = d[0] + (c[0] - d[0]) * u, z1 = d[1] + (c[1] - d[1]) * u; out.push([x0 + (x1 - x0) * v, z0 + (z1 - z0) * v]);
  }
  return out;
}
function rim(P, st = 4.5) { const out = []; for (let k = 0; k < 4; k++) { const a = P[k], b = P[(k + 1) % 4], n = Math.max(1, Math.ceil(Math.hypot(b[0] - a[0], b[1] - a[1]) / st)); for (let j = 0; j < n; j++) out.push([a[0] + (b[0] - a[0]) * j / n, a[1] + (b[1] - a[1]) * j / n]); } out.push([(P[0][0] + P[2][0]) / 2, (P[0][1] + P[2][1]) / 2]); return out; }
// (a convex plot is clear of the roads if its edge and its middle are: a road cannot pass through without crossing the edge)
// (not up against the slope of a bridge: its front door would be behind the wall of it)
const byRamp = (x, z) => { const k = deckAt(x, z, 5); return !!k && k.y > 0.3; };
const clear = poly => rim(poly).every(([x, z]) => !byRamp(x, z) && roadSdf(x, z) > PAVE - 0.3 && !(inRiverBox(x, z, 20) && riverSdf(x, z) < 5) && !KEEP_OUT.some(([cx, cz, r]) => Math.hypot(x - cx, z - cz) < r + 10) && Math.abs(x) < 2140 && Math.abs(z) < 2140);
export function netLots() {
  if (LOTS) return LOTS; LOTS = [];
  const order = EDGES.slice().sort((p, q) => (q.hw - p.hw) || (q.length - p.length));                      // (the main roads get their plots first)
  for (const e of order) {
    const A = NODES[e.a], B = NODES[e.b];
    for (const side of [1, -1]) {
      let s = A.r + 10 + hash3(e.id, side, 3) * 6;
      while (s < e.length - B.r - 10) {
        let i = 0; while (i < e.n - 2 && e.s[i + 1] < s) i++;
        const f = (s - e.s[i]) / ((e.s[i + 1] - e.s[i]) || 1), cx = e.x[i] + (e.x[i + 1] - e.x[i]) * f, cz = e.z[i] + (e.z[i + 1] - e.z[i]) * f;
        const zone = zoneOf(cx, cz), [w0, w1, d0, d1] = SIZES[zone], r = hash3(Math.round(cx), Math.round(cz), 11);
        const big = zone !== 'down' && !e.bridges.length && hash3(Math.round(cx), Math.round(cz), 14) < 0.06;           // (now and then a plot big enough for a petrol station's forecourt)
        const w = big ? 32 + r * 4 : w0 + (w1 - w0) * r, tx = e.tx[i], tz = e.tz[i], nx = -tz * side, nz = tx * side, off = e.hw + PAVE + 0.6;
        let placed = null;
        for (const k of [1, 0.75, 0.55]) {
          const D = (big ? 28 : d0 + (d1 - d0) * hash3(Math.round(cx), Math.round(cz), 12)) * k; if (D < 10 || (big && k < 1)) break;
          const fx = cx + nx * off, fz = cz + nz * off, P = [[fx - tx * w / 2, fz - tz * w / 2], [fx + tx * w / 2, fz + tz * w / 2], [fx + tx * w / 2 + nx * D, fz + tz * w / 2 + nz * D], [fx - tx * w / 2 + nx * D, fz - tz * w / 2 + nz * D]];
          if (clear(P) && free(P)) { placed = { P, zone, w, D, big, cx: fx + nx * D / 2, cz: fz + nz * D / 2, h: Math.atan2(-nx, -nz), edge: e.id, seed: (Math.round(cx * 7) * 73856093) ^ (Math.round(cz * 5) * 19349663) }; break; }
        }
        if (placed) {
          take(placed.P); LOTS.push(placed);
          // Downtown and in the middle city the blocks are full: a second row of buildings behind the first, across a service alley (and a third downtown).
          let back = off + placed.D + 3.5;
          for (let row = 1; row <= (zone === 'down' ? 2 : zone === 'mid' ? 1 : 0); row++) {
            const D2 = d0 + (d1 - d0) * hash3(Math.round(cx), Math.round(cz), 20 + row), fx = cx + nx * back, fz = cz + nz * back;
            const Q = [[fx - tx * w / 2, fz - tz * w / 2], [fx + tx * w / 2, fz + tz * w / 2], [fx + tx * w / 2 + nx * D2, fz + tz * w / 2 + nz * D2], [fx - tx * w / 2 + nx * D2, fz - tz * w / 2 + nz * D2]];
            if (!(clear(Q) && free(Q))) break;
            take(Q); LOTS.push({ P: Q, zone, w, D: D2, cx: fx + nx * D2 / 2, cz: fz + nz * D2 / 2, h: Math.atan2(-nx, -nz), edge: e.id, back: row, seed: (Math.round(fx * 7) * 73856093) ^ (Math.round(fz * 5) * 19349663) });
            back += D2 + 3.5;
          }
          s += w + GAP[zone][0] + hash3(Math.round(cx), Math.round(cz), 13) * GAP[zone][1];
        }
        else s += 6;
      }
    }
  }
  // The car dealership: the big enough plot nearest where the old city had it.
  let best = null, bd = 1e18; for (const L of LOTS) { if (L.w < 30 || L.D < 24) continue; const d = (L.cx - 60) ** 2 + (L.cz - 470) ** 2; if (d < bd) { bd = d; best = L; } }
  if (best) best.dealer = true;
  // The museums: the two biggest plots downtown and in the middle city, well apart.
  const bigOnes = LOTS.filter(L => !L.back && !L.dealer && (L.zone === 'down' || L.zone === 'mid') && L.w >= 30 && L.D >= 28).sort((a, b) => b.w * b.D - a.w * a.D);
  const mus = []; for (const L of bigOnes) { if (mus.every(M => Math.hypot(M.cx - L.cx, M.cz - L.cz) > 600)) { L.museum = true; mus.push(L); } if (mus.length >= 2) break; }
  return LOTS;
}
// Is there a building at (x, z)? (The 4 m cells the plots cover: what the police see and steer round without the streamed colliders.)
export function builtAt(x, z) { netLots(); return occ.has(ok(x, z)); }
// Plots whose middle is in a rectangle (a region of the city).
export function lotsIn(x0, z0, x1, z1) { return netLots().filter(L => L.cx >= x0 && L.cx < x1 && L.cz >= z0 && L.cz < z1); }
