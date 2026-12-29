// The new city's streets drawn (roadnet.js has where they are). The city keeps its one big plane of asphalt under everything; what is not road is land,
// raised a kerb's height above it: here that land is traced from the roads themselves (the distance to the nearest road's edge, sampled every few metres
// and cut along where it is zero), so its kerb follows every curve and sweeps round every corner, and a roundabout's island is land too. Over the land:
// the pavement along each road, lawn beyond it (until buildings come). On the roads: their markings, the planted median of an arterial, the lamps and
// the trees along them, and a bridge wherever one crosses the river.
import * as THREE from 'three';
import { NET, EDGES, NODES, roadSdf, nearestRoad, nodeNear, onBridge } from './roadnet.js';
import { riverSdf, inRiverBox, WATER_Y, BRIDGE_HOOK } from './rivercourse.js';
import { quadToward, ccw, offsetPoly } from './geom.js';
import { lotsIn, zoneOf, netLots } from './netlots.js';
import { addCollider, removeColliders } from './city.js';
import { buildVenue, venueKindFor, VENUE_HOOK, placeVenue } from './venues.js';
import { heightBL } from './hills.js';
import { ROOF_HOOK, rekeyRoof } from './roofs.js';
import { KINDS as SCAN } from './scanlife.js';
import { hash3 } from './util.js';
import { DRAW, DRAWS, drawAt, leafSpan, LEAF, GATE } from './drawbridges.js';
import { DECKS, deckH, deckAt, pointAt } from './deck.js';

export const CURB = 0.15, MEDIAN_H = 0.18, PAVE = 4.5;
const WHITE = new THREE.Color(1, 1, 1), LINE_W = new THREE.Color(0.9, 0.9, 0.86), LINE_Y = new THREE.Color(0.92, 0.7, 0.2), DECK = new THREE.Color(0.62, 0.6, 0.57), RAIL = new THREE.Color(0.35, 0.37, 0.4);
const GRASS = new THREE.Color(0.95, 1, 0.9), PLAZA = new THREE.Color(0.84, 0.82, 0.78);
const UV4 = [[0, 0], [1, 0], [1, 1], [0, 1]];

// ---- The bridges answer for the river (rivercourse.js asks) ------------------------------------------------------------------------------------------------
const _b = { net: true, y: 0 }, _rail = [0, 0, 0];
export function hookBridges() {
  BRIDGE_HOOK.fn = (x, z) => { if (!inRiverBox(x, z, 40)) return null; const e = onBridge(x, z, 0); if (!e) return null; const r = nearestRoad(x, z); const k = deckAt(x, z); _b.y = (r && r.d > e.hw ? CURB : 0) + (k ? k.y : 0); return _b; };
  // The parapets: [inwards x, z, how far to push] for something of radius r (0 to push: it is on the deck), or null (not at a bridge).
  BRIDGE_HOOK.rail = (x, z, r, wet) => {
    const k = deckAt(x, z, 6);
    if (k && (k.y > 0.3 || wet < 0)) {
      // (inside: the parapet; outside, on the bank beside the slope: the slope's wall; outside over the water: back onto the bridge)
      const W = k.W - 0.25, out = k.d > k.W; if (out && wet >= 0) { _rail[0] = -k.nx; _rail[1] = -k.nz; _rail[2] = Math.max(0, k.W + r - k.d); return _rail[2] ? _rail : null; }
      _rail[0] = k.nx; _rail[1] = k.nz; _rail[2] = Math.max(0, k.d - (W - r)); return _rail;
    }
    if (wet >= r) return null;
    const q = nearestRoad(x, z); if (!q || !q.e.bridges.length || q.d > q.e.hw + PAVE + 6) return null; const e = q.e, W = e.hw + PAVE - 0.25, s = e.s[q.i] + (e.s[q.i + 1] - e.s[q.i]) * q.t;
    if (!e.bridges.some(b => s > b[0] && s < b[1]) || (q.d > W && wet >= 0)) return null; const px = e.x[q.i] + (e.x[q.i + 1] - e.x[q.i]) * q.t, pz = e.z[q.i] + (e.z[q.i + 1] - e.z[q.i]) * q.t, l = q.d || 1;
    _rail[0] = (px - x) / l; _rail[1] = (pz - z) / l; _rail[2] = Math.max(0, q.d - (W - r)); return _rail;
  };
}
// ---- The ground: road, median, pavement, lawn, water --------------------------------------------------------------------------------------------------
const _g = { y: 0, grass: false, water: false };
const set = (y, grass, water = false) => { _g.y = y; _g.grass = grass; _g.water = water; return _g; };
export function netSurface(x, z) {
  if (inRiverBox(x, z, 60)) {
    const rs = riverSdf(x, z);
    if (DRAW.n) { const w = drawAt(x, z); if (w) return set(w.y, false, w.gap); }
    const k = deckAt(x, z, 0.5); if (k) return set(k.y + (k.d > k.e.hw ? CURB : 0), false);          // (up on a bridge, and on the slopes to it)
    if (rs < 1.5) { const e = onBridge(x, z, 0.5); if (e) { const r = nearestRoad(x, z); return set(r && r.d > e.hw ? CURB : 0, false); } if (rs < 0) return set(WATER_Y, false, true); }
  }
  const f = roadSdf(x, z);
  if (f < 0) { const r = nearestRoad(x, z); if (r && r.e.median && r.d < r.e.median && medianHere(r)) return set(MEDIAN_H, true); return set(0, false); }
  return set(CURB, f > PAVE + 0.5 && zoneOf(x, z) !== 'down');
}
// Is the median of this road there at this point (it stops short of the junctions at either end)?
function medianHere(r) { const e = r.e, s = e.s[r.i] + (e.s[r.i + 1] - e.s[r.i]) * r.t, A = NODES[e.a], B = NODES[e.b]; return s > A.r + 8 && s < e.length - B.r - 8; }

// ---- A region of the new city (city.js genRegion calls this instead of laying out blocks) ------------------------------------------------------------------
// city: the City (for its tree() and its colliders); x0..x1, z0..z1: the region; addCollider(c, list); brk(x, z): a breakable prop's key.
export function* netRegion(city, ctx, x0, z0, x1, z1, addCollider, brkKey) {
  const G = ctx.gb, L = ctx.L, over = () => performance.now() > city.deadline;
  // -- The land: the field sampled on a grid of 3 m, each cell cut into two triangles, each triangle clipped to the pavement band and to the lawn.
  const C = 3, nx = Math.round((x1 - x0) / C), nz = Math.round((z1 - z0) / C), F = new Float32Array((nx + 1) * (nz + 1));
  const field = (x, z) => { let f = roadSdf(x, z); if (inRiverBox(x, z, 20)) { const rs = riverSdf(x, z) - 1.2; if (rs < f && !onBridge(x, z, 2)) f = rs; } return f; };
  for (let j = 0; j <= nz; j++) { for (let i = 0; i <= nx; i++) F[j * (nx + 1) + i] = field(x0 + i * C, z0 + j * C); if (j % 10 === 9 && over()) yield; }
  for (let j = 0; j < nz; j++) {
    for (let i = 0; i < nx; i++) {
      const v = [F[j * (nx + 1) + i], F[j * (nx + 1) + i + 1], F[(j + 1) * (nx + 1) + i + 1], F[(j + 1) * (nx + 1) + i]];
      if (v[0] < 0 && v[1] < 0 && v[2] < 0 && v[3] < 0) continue;                                  // (all road)
      for (let t = 0; t < 2; t++) {
        const idx = t ? [0, 2, 3] : [0, 1, 2], P = idx.map(k => [x0 + (i + (k === 1 || k === 2 ? 1 : 0)) * C, z0 + (j + (k >= 2 ? 1 : 0)) * C, v[k], 0]);
        const walk = clipBand(P, 0, PAVE), lawn = clipBand(P, PAVE, 1e9);
        if (walk.length >= 3) { G.walk.cap(ccw(walk.map(p => [p[0], p[1]])), CURB, 6, WHITE); kerbs(G, walk); }
        if (lawn.length >= 3) { if (zoneOf(P[0][0], P[0][1]) === 'down') G.walk.cap(ccw(lawn.map(p => [p[0], p[1]])), CURB, 6, PLAZA); else G.park.cap(ccw(lawn.map(p => [p[0], p[1]])), CURB + 0.01, 18, GRASS); kerbs(G, lawn); }      // (downtown: paved squares between the towers, not lawn)
      }
    }
    if (over()) yield;
  }
  // -- Along the roads: markings, the median, lamps and trees, bridges. Each edge's pieces go to the region its points are in.
  const inside = (x, z) => x >= x0 && x < x1 && z >= z0 && z < z1;
  for (const e of EDGES) {
    if (!e.n) continue;
    let any = false; for (let i = 0; i < e.n; i += 4) if (inside(e.x[i], e.z[i])) { any = true; break; } if (!any && !inside(e.x[e.n - 1], e.z[e.n - 1])) continue;
    const A = NODES[e.a], B = NODES[e.b], sA = A.r + 4, sB = e.length - B.r - 4, hole = leafSpan(e);          // (hole: the opening leaves of a drawbridge, which are drawn on their own: drawbridges.js)
    for (let i = 0; i < e.n - 1; i++) {
      const ax = e.x[i], az = e.z[i], bx = e.x[i + 1], bz = e.z[i + 1], mx = (ax + bx) / 2, mz = (az + bz) / 2; if (!inside(mx, mz)) continue;
      const s0 = e.s[i], s1 = e.s[i + 1], len = s1 - s0, tx0 = e.tx[i], tz0 = e.tz[i], tx1 = e.tx[i + 1], tz1 = e.tz[i + 1];
      const deck = e.deck && s1 > e.deck.s0 && s0 < e.deck.s1 ? e.deck : null;          // (on a bridge that rises: everything on the road goes up with it, in pieces of 2 m)
      const P = (o, f, y) => { if (deck) y += deckH(e, s0 + f * len); const tx = tx0 + (tx1 - tx0) * f, tz = tz0 + (tz1 - tz0) * f, l = Math.hypot(tx, tz) || 1; return [ax + (bx - ax) * f - tz / l * o, y, az + (bz - az) * f + tx / l * o]; };
      // (the bit of this piece clear of the junctions, as fractions of it)
      const f0 = Math.max(0, (sA - s0) / len), f1 = Math.min(1, (sB - s0) / len); const clear = f1 > f0;
      const h0 = hole ? (hole[0] - s0) / len : 2, h1 = hole ? (hole[1] - s0) / len : 2;
      const strip = (o0, o1, col, g0 = f0, g1 = f1) => { if (h1 > g0 && h0 < g1) { strip(o0, o1, col, g0, Math.min(g1, h0)); strip(o0, o1, col, Math.max(g0, h1), g1); return; } if (deck && g1 - g0 > 2.4 / len) { const n = Math.ceil((g1 - g0) * len / 2); for (let k = 0; k < n; k++) strip(o0, o1, col, g0 + (g1 - g0) * k / n, g0 + (g1 - g0) * (k + 1) / n); return; } if (g1 > g0) quadToward(G.amark, P(o0, g0, 0.012), P(o0, g1, 0.012), P(o1, g1, 0.012), P(o1, g0, 0.012), UV4, col, [0, 1, 0]); };
      const dashes = (o, w, col, on = 3, period = 9) => { for (let d = Math.floor(s0 / period) * period; d < s1; d += period) { const g0 = Math.max(f0, (d - s0) / len), g1 = Math.min(f1, (d + on - s0) / len); if (g1 > g0) strip(o - w, o + w, col, g0, g1); } };
      const bridge = e.bridges.find(b => s1 > b[0] && s0 < b[1]);
      if (clear) {
        if (e.median) {
          for (const sd of [-1, 1]) { strip(sd * (e.median + 0.15), sd * (e.median + 0.3), LINE_Y); strip(sd * (e.hw - 0.75), sd * (e.hw - 0.6), LINE_W); dashes(sd * (e.median + (e.hw - e.median) / 2), 0.07, LINE_W); }
          // The median: a raised planted strip with a kerb, and palms down it (not on a bridge).
          if (!bridge) {
            const m = e.median, top = [P(-m, f0, MEDIAN_H), P(-m, f1, MEDIAN_H), P(m, f1, MEDIAN_H), P(m, f0, MEDIAN_H)];
            quadToward(G.park, ...top, UV4, WHITE, [0, 1, 0]);
            for (const sd of [-1, 1]) { const a = P(sd * m, f0, 0), b = P(sd * m, f1, 0); quadToward(G.curb, a, b, [b[0], MEDIAN_H, b[2]], [a[0], MEDIAN_H, a[2]], UV4, WHITE, [-tz0 * sd, 0, tx0 * sd]); }
            if (Math.floor(Math.max(s0, sA) / 22) !== Math.floor(Math.min(s1, sB) / 22) || (s0 < sA + 1 && s1 > sA)) { const p = P(0, (f0 + f1) / 2, 0); L.palms.push([p[0], p[2], 0.95 + ((i * 7) % 5) * 0.08, MEDIAN_H]); }
          }
        } else if (e.cls === 'street') { strip(-0.22, -0.08, LINE_Y); strip(0.08, 0.22, LINE_Y); }
        else dashes(0, 0.07, LINE_W, 3, 8);
      }
      // A give-way line across a street where it meets a bigger road (at its end of the edge).
      for (const [N, at] of [[A, 0], [B, 1]]) {
        if (N.kind !== 'tee' && N.kind !== 'cross') continue; const big = N.edges.some(id => EDGES[id].hw > e.hw + 1); if (!big) continue;
        const sLine = at ? sB : sA; if (sLine < s0 || sLine > s1) continue; const g = (sLine - s0) / len;
        for (let o = 0.3; o < e.hw - 0.3; o += 1.2) { const sd = at ? 1 : -1; strip(sd * o, sd * (o + 0.6), LINE_W, Math.max(0, g - 0.02), Math.min(1, g + 0.02)); }
      }
      // Lamps every 40 m, on alternate sides (not by the junctions, not in the river); a tree half way between (palms by the arterials).
      if (clear && !bridge && Math.floor(s1 / 40) > Math.floor(s0 / 40)) {
        const sd = Math.floor(s0 / 40) % 2 ? 1 : -1, p = P(sd * (e.hw + 0.9), 0.5, 0), x = p[0], z = p[2], yaw = Math.atan2(tz0 * sd, -tx0 * sd);
        if (roadSdf(x, z) > 0.4 && !(inRiverBox(x, z, 10) && riverSdf(x, z) < 3)) { L.lamps.push([x, z, yaw, CURB]); addCollider({ type: 'circ', x, z, r: 0.25, brk: { kind: 'lamp', i: L.lamps.length - 1, yaw, key: brkKey(x, z) } }, ctx.colliders); }
      }
      if (clear && !bridge && Math.floor((s1 + 20) / 40) > Math.floor((s0 + 20) / 40)) for (const sd of [-1, 1]) {
        const p = P(sd * (e.hw + PAVE * 0.62), 0.5, 0); if (roadSdf(p[0], p[2]) < 2 || (inRiverBox(p[0], p[2], 10) && riverSdf(p[0], p[2]) < 4)) continue;
        if (e.median) L.palms.push([p[0], p[2], 0.9 + ((i * 3) % 5) * 0.07, CURB]); else city.tree(ctx, p[0], p[2], 0.85 + ((i * 5) % 7) * 0.06, CURB, false);
      }
      // Street furniture on the pavements (as the grid city had): every 10 m, half way between the lamps and the trees, a bin or a fire hydrant by
      // the kerb, or (on the bigger roads) a bench at the back of the pavement facing the street. Chosen by a hash of the place, not random numbers.
      if (clear && !bridge) for (let sl = Math.ceil((s0 - 5) / 10) * 10 + 5; sl < s1; sl += 10) {
        const g = (sl - s0) / len; if (g < f0 || g > f1) continue;
        for (const sd of [-1, 1]) {
          // At the back of the pavement or by the kerb, less often: a utility cabinet; an old bin with bags left beside it; on the bigger roads, a planter.
          const h2 = hash3(e.a * 131 + e.b, Math.round(sl) + 5, sd > 0 ? 419 : 421);
          if (h2 < (e.cls === 'street' ? 0.13 : 0.22)) {
            const kerb = h2 >= 0.13, g2 = Math.min(f1, g + 3 / len), p = P(sd * (e.hw + (kerb ? 0.8 : PAVE - 0.55)), g2, 0), x = p[0], z = p[2], yaw = Math.atan2(tz0 * sd, -tx0 * sd), B = ctx.L.bits, put = (k, along, out, turn, s = 1) => B.push({ k, x: x + tx0 * along - tz0 * out * sd, z: z + tz0 * along + tx0 * out * sd, y: CURB, yaw: yaw + turn, s });
            if (roadSdf(x, z) > 0.3 && !(inRiverBox(x, z, 10) && riverSdf(x, z) < 4)) {
              if (kerb) { put('planter', 0, 0, 0, 1.35); L.bushes.push([x, z, 0.34, CURB + 0.5]); }
              else if (h2 < 0.06) put(h2 < 0.03 ? 'cabinet' : 'cabinet2', 0, 0, 0);
              else { put('binrust', 0, 0, h2 * 90); put('trashbag', 0.62, 0.05, h2 * 300, 1); put('trashbag', -0.6, 0.1, h2 * 170, 0.85); if (h2 > 0.1) put('trashbag', 0.35, -0.5, h2 * 230, 0.9); }
              addCollider({ type: 'circ', x, z, r: kerb ? 0.75 : 0.5 }, ctx.colliders);
            }
          }
          if (sd > 0 && hash3(e.a * 131 + e.b, Math.round(sl), 431) < 0.2) { const p = P((e.a + e.b) % 2 ? e.hw * 0.5 : -e.hw * 0.5, g, 0); ctx.L.bits.push({ k: 'manhole', x: p[0], z: p[2], y: -0.052, yaw: sl }); }          // (a manhole cover in a lane)
          const hq = hash3(e.a * 131 + e.b, Math.round(sl), sd > 0 ? 401 : 409); if (hq > 0.42) continue;
          const bench = hq < 0.09 && e.cls !== 'street', o = sd * (e.hw + (bench ? PAVE * 0.8 : 0.7)), p = P(o, g, 0), x = p[0], z = p[2];
          if (roadSdf(x, z) < 0.3 || (inRiverBox(x, z, 10) && riverSdf(x, z) < 4)) continue;
          const yaw = Math.atan2(tz0 * sd, -tx0 * sd);
          if (bench) { L.benches.push([x, z, yaw + Math.PI, CURB]); addCollider({ type: 'circ', x, z, r: 0.55, brk: { kind: 'bench', i: L.benches.length - 1, yaw: yaw + Math.PI, key: brkKey(x, z) } }, ctx.colliders); }
          else if (hq < 0.16) { L.hydrants.push([x, z, 0, CURB]); addCollider({ type: 'circ', x, z, r: 0.3, brk: { kind: 'hydrant', i: L.hydrants.length - 1, yaw: 0, key: brkKey(x, z) } }, ctx.colliders); }
          else { const by = hq * 40; L.bins.push([x, z, by, CURB]); addCollider({ type: 'circ', x, z, r: 0.3, brk: { kind: 'bin', i: L.bins.length - 1, yaw: by, key: brkKey(x, z) } }, ctx.colliders); }
        }
      }
      // A bridge: the deck (road and pavements), its edge and parapet, and piers down into the water.
      if (bridge) {
        const W = e.hw + PAVE, D0 = Math.max(0, (bridge[0] - s0) / len), D1 = Math.min(1, (bridge[1] - s0) / len);
        const parts = []; for (const [a, b] of h1 > D0 && h0 < D1 ? [[D0, Math.min(D1, h0)], [Math.max(D0, h1), D1]] : [[D0, D1]]) { if (b <= a) continue; const n = deck ? Math.ceil((b - a) * len / 2) : 1; for (let k = 0; k < n; k++) parts.push([a + (b - a) * k / n, a + (b - a) * (k + 1) / n]); }
        for (const [d0, d1] of parts) {
          // (on the bank the slope is solid down to the ground; over the water the deck is a slab, on its girders)
          const bank = g => { const q = P(0, g, 0); return !!deck && riverSdf(q[0], q[2]) > -1.2; }, land = bank((d0 + d1) / 2), LO = land ? -deckH(e, s0 + (d0 + d1) / 2 * len) - 0.3 : deck && !deck.draw ? -1.05 : -1.3;
          const run = (d1 - d0) * len, v0 = (s0 + d0 * len) / 10; if (deck && land !== bank((d0 + d1) / 2 - (d1 - d0))) { const at = P(0, d0, 0)[1]; if (at > 0.3) quadToward(G.props, P(-W, d0, LO), P(W, d0, LO), [P(W, d0, 0)[0], -0.3, P(W, d0, 0)[2]], [P(-W, d0, 0)[0], -0.3, P(-W, d0, 0)[2]], UV4, DECK, [land ? -tx0 : tx0, 0, land ? -tz0 : tz0]); }          // (the abutment's face)
        quadToward(G.nroad, P(-e.hw, d0, 0), P(-e.hw, d1, 0), P(e.hw, d1, 0), P(e.hw, d0, 0), UV4.map(([u, v]) => [v0 + u * run / 10, v * e.hw / 5]), WHITE, [0, 1, 0]);
        for (const sd of [-1, 1]) {
          const a = P(sd * e.hw, d0, 0), b = P(sd * e.hw, d1, 0), c = P(sd * W, d1, 0), d = P(sd * W, d0, 0), up = (p, y) => [p[0], p[1] + y, p[2]];
          quadToward(G.nwalk, up(a, CURB), up(b, CURB), up(c, CURB), up(d, CURB), [a, b, c, d].map(p => [p[0] / 6, p[2] / 6]), WHITE, [0, 1, 0]);          // (its own paving: the streets' is cut away over the river)
          quadToward(G.acurb, a, b, up(b, CURB), up(a, CURB), UV4, WHITE, [tz0 * sd, 0, -tx0 * sd]);
          quadToward(G.props, up(d, LO), up(c, LO), up(c, CURB), up(d, CURB), UV4, DECK, [-tz0 * sd, 0, tx0 * sd]);          // (the deck's edge)
          if (deck && !deck.draw) continue;                                                                                                                 // (its railing is part of the arch's model)
          quadToward(G.props, up(d, CURB), up(c, CURB), up(c, 1.15), up(d, 1.15), UV4, RAIL, [tz0 * sd, 0, -tx0 * sd]);           // (the parapet, both faces)
          quadToward(G.props, up(d, CURB), up(c, CURB), up(c, 1.15), up(d, 1.15), UV4, RAIL, [-tz0 * sd, 0, tx0 * sd]);
          quadToward(G.props, up(d, 1.15), up(c, 1.15), P(sd * (W - 0.3), d1, 1.15), P(sd * (W - 0.3), d0, 1.15), UV4, RAIL, [0, 1, 0]);
        }
        if (!land) quadToward(G.props, P(-W, d0, LO), P(-W, d1, LO), P(W, d1, LO), P(W, d0, LO), UV4, DECK, [0, -1, 0]);                                         // (the underside)
        }
        if (Math.floor(s1 / 30) > Math.floor(s0 / 30) && riverSdf(mx, mz) < 0 && !deck) for (const sd of [-0.6, 0.6]) { const p = P(sd * e.hw, 0.5, 0); G.props.box(p[0] - 0.8, p[2] - 0.8, p[0] + 0.8, p[2] + 0.8, WATER_Y - 3, -1.3, 4, DECK); }
      }
    }
    if (over()) yield;
  }
  // Lamps along both sides of the arch bridges, and the blocks the arches spring from.
  for (const k of DECKS) if (!k.draw) {
    for (let s = k.s0 + 12, n = 0; s < k.s1 - 8; s += 21, n++) for (const sd of [-1, 1]) {
      const q = pointAt(k.e, s), x = q[0] - q[3] * sd * (k.e.hw + PAVE - 0.7), z = q[1] + q[2] * sd * (k.e.hw + PAVE - 0.7), yaw = Math.atan2(q[3] * sd, -q[2] * sd); if (!inside(x, z)) continue;
      L.lamps.push([x, z, yaw, CURB + deckH(k.e, s)]); addCollider({ type: 'circ', x, z, r: 0.25, brk: { kind: 'lamp', i: L.lamps.length - 1, yaw, key: brkKey(x, z) } }, ctx.colliders);
    }
    for (const s of [k.w0 - 2.5, k.w1 + 2.5]) for (const sd of [-1, 1]) { const q = pointAt(k.e, s), o = sd * (k.e.hw + PAVE + 1.1), x = q[0] - q[3] * o, z = q[1] + q[2] * o; if (inside(x, z)) addCollider({ type: 'circ', x, z, r: 1.7 }, ctx.colliders); }
  }
  // The drawbridges' towers and barrier posts stand in the way of whatever hits them.
  for (const d of DRAWS) for (const sg of [-1, 1]) for (const [u, o, r] of [[LEAF + 3.6, 18.4, 2.3], [LEAF + 3.6, -18.4, 2.3], [LEAF + GATE, -sg * 11.8, 0.42]]) {
    const x = d.x + d.tx * u * sg - d.tz * o, z = d.z + d.tz * u * sg + d.tx * o; if (inside(x, z)) addCollider({ type: 'circ', x, z, r }, ctx.colliders);
  }
  // -- The buildings: on each plot whose middle is in this region (netlots.js), the old city's own buildings, places and houses (the same detail: the
  // shop fronts, the doors you walk in at, the balconies and the roofs), each built square-on and turned to face its street (rotBuild).
  for (const P of lotsIn(x0, z0, x1, z1)) {
    let a = P.seed >>> 0; const rnd = () => { a = (a + 0x6D2B79F5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
    let bx0 = 1e9, bx1 = -1e9, bz0 = 1e9, bz1 = -1e9; for (const [x, z] of P.P) { bx0 = Math.min(bx0, x); bx1 = Math.max(bx1, x); bz0 = Math.min(bz0, z); bz1 = Math.max(bz1, z); }
    ctx.setLot({ x0: bx0, x1: bx1, z0: bz0, z1: bz1 });
    const d = Math.max(Math.abs(P.cx), Math.abs(P.cz)), e = EDGES[P.edge];
    rotBuild(city, ctx, P, e, (lot, faces) => {
      const what = netKindOf(P, lot, faces);
      if (what.venue) return buildVenue(city, ctx, lot, faces, P.zone, what.venue, rnd);
      if (what.civic) return city.civic(ctx, lot, faces, P.zone, what.civic, rnd);
      if (what.scan) return scanFront(city, ctx, lot, faces, what.scan, rnd);
      if (what.house) return city.addHouse(ctx, lot, faces, rnd);
      city.addBuilding(ctx, lot, faces, P.zone, d, e.cls === 'arterial', rnd);
    });
    // People about: now and then someone standing on the pavement in front (a scanned person), and here and there one walking up and down it.
    const hp = hash3(Math.round(P.cx), Math.round(P.cz), 63), fx = Math.sin(P.h), fz = Math.cos(P.h), tx = fz, tz = -fx, gy = (x, z) => CURB + (ctx.hilly ? heightBL(x, z) : 0);
    if (!P.back && (P.zone === 'down' || P.zone === 'mid') && hp < 0.16) {
      const o = (hash3(Math.round(P.cx), Math.round(P.cz), 64) - 0.5) * P.w * 0.6, x = P.cx + fx * (P.D / 2 + 2.2) + tx * o, z = P.cz + fz * (P.D / 2 + 2.2) + tz * o;
      if (hp < 0.035) { const a = [P.cx + fx * (P.D / 2 + 2.8) - tx * P.w * 0.45, P.cz + fz * (P.D / 2 + 2.8) - tz * P.w * 0.45], b = [P.cx + fx * (P.D / 2 + 2.8) + tx * P.w * 0.45, P.cz + fz * (P.D / 2 + 2.8) + tz * P.w * 0.45]; L.scans.push({ kind: 'man_walk', x: a[0], z: a[1], y: gy(a[0], a[1]), h: 0, a, b }); }
      else L.scans.push({ kind: hp < 0.075 ? 'man_stand' : hp < 0.115 ? 'woman_stand' : 'woman_idle', x, z, y: gy(x, z), h: P.h + (hash3(Math.round(P.cx), Math.round(P.cz), 65) - 0.5) * 2.4 });
    }
    // And once in a while out in the suburbs, a wrecked car left in front of a house.
    if ((P.zone === 'low' || P.zone === 'sub') && !P.back && hash3(Math.round(P.cx), Math.round(P.cz), 66) < 0.018) {
      const x = P.cx + fx * (P.D / 2 - 3.2), z = P.cz + fz * (P.D / 2 - 3.2), h = P.h + Math.PI / 2 + (hash3(Math.round(P.cx), Math.round(P.cz), 67) - 0.5) * 0.6;
      L.scans.push({ kind: 'wreck', x, z, y: gy(x, z), h });
      for (const off of [-1.3, 1.3]) addCollider({ type: 'circ', x: x + Math.sin(h) * off, z: z + Math.cos(h) * off, r: 1.05 }, ctx.colliders);
    }
    if (over()) yield;
  }
  // -- The roundabouts: a ring of dashes round the island, and the island planted (a palm in the middle, bushes round it); a cul-de-sac's turning circle.
  for (const N of NODES) {
    if (!inside(N.x, N.z)) continue;
    if (N.kind === 'round') {
      const ri = N.island + 0.6, n = Math.max(24, Math.round(ri * 2.2));
      for (let k = 0; k < n; k += 2) { const a0 = k / n * Math.PI * 2, a1 = (k + 1) / n * Math.PI * 2, p = (a, r) => [N.x + Math.cos(a) * r, 0.012, N.z + Math.sin(a) * r]; quadToward(G.amark, p(a0, ri), p(a1, ri), p(a1, ri + 0.15), p(a0, ri + 0.15), UV4, LINE_W, [0, 1, 0]); }
      L.palms.push([N.x, N.z, 1.25, CURB + 0.01]);
      for (let k = 0; k < 8; k++) { const a = k / 8 * Math.PI * 2, r = N.island * 0.6; L.bushes.push([N.x + Math.cos(a) * r, N.z + Math.sin(a) * r, 0.9 + (k % 3) * 0.2, CURB + 0.01]); }
      addCollider({ type: 'circ', x: N.x, z: N.z, r: Math.max(1, N.island - 1.5) }, ctx.colliders);
    }
  }
}
// Clip a triangle (points [x, z, f]) to the band lo <= f <= hi of the field (linear across it), keeping which new points lie on the lower edge (the kerb).
function clipBand(P, lo, hi) { return clipAt(clipAt(P, lo, 1), hi, -1); }
function clipAt(P, c, sgn) {
  if (!P.length) return P; const out = [];
  for (let k = 0; k < P.length; k++) {
    const a = P[k], b = P[(k + 1) % P.length], da = (a[2] - c) * sgn, db = (b[2] - c) * sgn;
    if (da >= 0) out.push(a);
    if ((da >= 0) !== (db >= 0)) { const t = da / (da - db); out.push([a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, c, sgn > 0 && c === 0 ? 1 : 0]); }
  }
  return out;
}
// The kerb: wherever two points in a row of a clipped piece lie on the road's edge (f = 0), a face from the road up to the pavement, facing the road.
function kerbs(G, poly) {
  let cx = 0, cz = 0; for (const p of poly) { cx += p[0]; cz += p[1]; } cx /= poly.length; cz /= poly.length;
  for (let k = 0; k < poly.length; k++) {
    const a = poly[k], b = poly[(k + 1) % poly.length]; if (!(a[3] && b[3])) continue;
    const mx = (a[0] + b[0]) / 2 - cx, mz = (a[1] + b[1]) / 2 - cz, len = Math.hypot(b[0] - a[0], b[1] - a[1]); if (len < 0.01) continue;
    if (inRiverBox(a[0], a[1], 4) && riverSdf((a[0] + b[0]) / 2, (a[1] + b[1]) / 2) < 0.5) continue;          // (over the river beside a bridge there is no pavement for it to edge)
    quadToward(G.acurb, [a[0], 0, a[1]], [b[0], 0, b[1]], [b[0], CURB, b[1]], [a[0], CURB, a[1]], [[0, 0], [len / 4, 0], [len / 4, 0.04], [0, 0.04]], WHITE, [mx, 0, mz]);
  }
}
export { NET, nodeNear };

// ---- Building square-on, then turning it to face the street ---------------------------------------------------------------------------------------------
// The old city's builders (city.js, venues.js) build on rectangles that line up with the axes, facing one way. A plot of the new city is a rectangle at
// any angle, its front to the road. So: build on the same rectangle turned square (centred where the plot is, its front facing -z), then turn everything
// that was made (the vertices and normals of every mesh, the colliders, the hedges, signs and bushes, the places' doors and what they know of their front)
// about the plot's middle to the plot's own angle. A box collider at an angle is cut into strips 1.5 m wide that line up with the axes (as polyBuilding's).
const GROUND_KEYS = new Set(['nroad', 'nwalk', 'walk', 'curb', 'park', 'mark', 'amark', 'acurb', 'lot']);
function rotBuild(city, ctx, P, e, fn) {
  const fx = Math.sin(P.h), fz = Math.cos(P.h), c = -fz, s = fx, cx = P.cx, cz = P.cz, phi = Math.atan2(s, c);
  const R = (x, z) => [cx + (x - cx) * c - (z - cz) * s, cz + (x - cx) * s + (z - cz) * c];
  const lot = { x0: cx - P.w / 2, x1: cx + P.w / 2, z0: cz - P.D / 2, z1: cz + P.D / 2 };
  // (from the lot's front edge to the middle of the near lane of the road in front: where a car bought at a dealer is left)
  const toLane = 0.6 + PAVE + e.hw - (e.median + (e.hw - e.median) * (e.lanes > 1 ? 0.74 : 0.5));
  const faces = [{ dir: [0, -1], line: null, axis: 'z', net: true, toLane }];
  const keys = Object.keys(ctx.gb), mark = keys.map(k => ctx.gb[k].p.length), nCol = ctx.colliders.length, Ls = {};
  for (const k in ctx.L) Ls[k] = ctx.L[k].length;
  const lifts = [];
  if (ctx.hilly) for (const k of keys) if (GROUND_KEYS.has(k)) { const g = ctx.gb[k], old = g.lift; lifts.push([g, old]); g.lift = (x, y, z) => { const [X, Z] = R(x, z); return heightBL(X, Z); }; }
  const venues = VENUE_HOOK.list = [], roofs = ROOF_HOOK.list = [];
  try { fn(lot, faces); } finally { VENUE_HOOK.list = null; ROOF_HOOK.list = null; for (const [g, old] of lifts) g.lift = old; }
  // The meshes.
  keys.forEach((k, i) => {
    const g = ctx.gb[k], p = g.p, n = g.n;
    for (let j = mark[i]; j < p.length; j += 3) { const x = p[j] - cx, z = p[j + 2] - cz; p[j] = cx + x * c - z * s; p[j + 2] = cz + x * s + z * c; const nx = n[j], nz = n[j + 2]; n[j] = nx * c - nz * s; n[j + 2] = nx * s + nz * c; }
  });
  // The colliders.
  const made = ctx.colliders.splice(nCol); removeColliders(made);
  for (const C of made) {
    if (C.type === 'circ') { [C.x, C.z] = R(C.x, C.z); addCollider(C, ctx.colliders); continue; }
    const Q = [R(C.x0, C.z0), R(C.x1, C.z0), R(C.x1, C.z1), R(C.x0, C.z1)];
    let zmin = 1e9, zmax = -1e9; for (const q of Q) { zmin = Math.min(zmin, q[1]); zmax = Math.max(zmax, q[1]); }
    const span = z => { let lo = 1e9, hi = -1e9; for (let k = 0; k < 4; k++) { const a = Q[k], b = Q[(k + 1) % 4]; if ((a[1] <= z && b[1] >= z) || (b[1] <= z && a[1] >= z)) { const x = Math.abs(b[1] - a[1]) < 1e-6 ? a[0] : a[0] + (z - a[1]) / (b[1] - a[1]) * (b[0] - a[0]); lo = Math.min(lo, x); hi = Math.max(hi, x); } } return [lo, hi]; };
    const st = Math.max(0.5, Math.min(1.5, (zmax - zmin) / 2)), bc = R((C.x0 + C.x1) / 2, (C.z0 + C.z1) / 2), size = Math.min(C.x1 - C.x0, C.z1 - C.z0), blocal = { x0: C.x0, x1: C.x1, z0: C.z0, z1: C.z1 }, frame = { cx, cz, c, s }; let first = true;      // (bc, size: the whole building's middle and its narrower side, for walking in: main.js buildingNear)
    for (let z = zmin; z < zmax - 0.05; z += st) {
      const za = z, zb = Math.min(zmax, z + st), [l0, h0] = span(Math.min(zmax, za + 0.001)), [l1, h1] = span(Math.max(zmin, zb - 0.001)), lo = Math.min(l0, l1), hi = Math.max(h0, h1);
      if (!(hi - lo > 0.05)) continue;
      const B = first ? C : { ...C }; first = false; B.x0 = lo; B.x1 = hi; B.z0 = za; B.z1 = zb; B.bc = bc; B.size = size; if (C.bld) { B.blocal = blocal; B.frame = frame; } addCollider(B, ctx.colliders);
    }
  }
  // The things set out as instances (hedges, bushes, billboards, parked cars...).
  for (const k in ctx.L) for (let j = Ls[k]; j < ctx.L[k].length; j++) {
    const it = ctx.L[k][j];
    if (Array.isArray(it)) { [it[0], it[1]] = R(it[0], it[1]); if (k === 'hedges') it[4] = -phi; }
    else if (it && typeof it.x === 'number') { [it.x, it.z] = R(it.x, it.z); if (typeof it.yaw === 'number') it.yaw -= phi; if (typeof it.h === 'number') it.h -= phi; }
  }
  // The roofs with a helipad (roofs.js): their rectangles stay square in the building's own frame; the pad, the lift room's door and the ladder are turned.
  for (const r of roofs) {
    if (r.frame) continue; r.frame = { cx, cz, c, s };
    [r.pad.x, r.pad.z] = R(r.pad.x, r.pad.z); r.pad.h -= phi;
    if (r.hut) [r.hut.door.x, r.hut.door.z] = R(r.hut.door.x, r.hut.door.z);
    if (r.ladder) { const L = r.ladder; [L.x, L.z] = R(L.x, L.z); [L.tx, L.tz] = R(L.tx, L.tz); [L.lx, L.lz] = R(L.lx, L.lz); L.h -= phi; }
    rekeyRoof(r);
  }
  // The places: their doors, and the dealer's cars on show and the spot where a car you buy is left.
  const turn = (dx, dz) => [dx * c - dz * s, dx * s + dz * c];
  for (const v of venues) {
    if (v.turned) continue; v.turned = true; const [x, z] = R(v.x, v.z), [dx, dz] = turn(v.dx, v.dz); placeVenue(v, x, z, dx, dz);
    if (v.show) for (const o of v.show) { [o.x, o.z] = R(o.x, o.z); o.h -= phi; }
    if (v.handover) { [v.handover.x, v.handover.z] = R(v.handover.x, v.handover.z); v.handover.h -= phi; }
    if (v.front) { [v.front.ax, v.front.az] = turn(v.front.ax, v.front.az); [v.front.nx, v.front.nz] = turn(v.front.nx, v.front.nz); }
  }
}

// What goes on a plot (the same every time: it depends only on the plot): { venue } a place to rob, train in or buy from, { civic } a bank, hotel,
// cinema or museum, { house }, or {} an ordinary building. (The map asks too, for every plot in the city at once: netPlaces.)
const squareLot = P => ({ x0: P.cx - P.w / 2, x1: P.cx + P.w / 2, z0: P.cz - P.D / 2, z1: P.cz + P.D / 2 }), FRONT = [{ dir: [0, -1], line: null, axis: 'z', net: true }];
export function netKindOf(P, lot = squareLot(P), faces = FRONT) {
  const zone = P.zone, hz = hash3(Math.round(P.cx), Math.round(P.cz), 61);
  if (P.dealer) return { venue: 'dealer' };
  if (P.museum) return { civic: 'museum' };
  if (P.big && !P.back) return { venue: 'petrol' };
  const big = P.w > 22 && P.D > 22, house = (zone === 'sub' ? hz < 0.9 : zone === 'low' ? hz < 0.45 : false) && P.w < 20;
  if (house) return { house: true };
  if (P.back) return {};                                                                         // (no shop, bank or gym behind another building: their doors are on a street)
  // (a scanned front: a real building's facade from Brno on a plot wide enough for it, in the middle city and further out; a scanned shop front on a small one)
  const hs = hash3(Math.round(P.cx), Math.round(P.cz), 62);
  if ((zone === 'mid' || zone === 'low') && hs < 0.07 && P.w >= 16.2) return { scan: P.w >= 17 && hs < 0.035 ? 'facade_a' : 'facade_b' };
  if ((zone === 'low' || zone === 'sub') && hs > 0.95 && P.w >= 9) return { scan: 'storefront' };
  const civic = big ? (zone === 'down' || zone === 'mid' ? (hz < 0.07 ? 'bank' : hz < 0.09 ? 'hotel' : hz < 0.105 ? 'cinema' : null) : zone === 'low' && hz < 0.04 ? 'bank' : null) : null;
  if (civic) return { civic };
  const vk = venueKindFor(zone, lot, faces);
  if (vk === 'museum') return { civic: 'museum' };
  return vk ? { venue: vk } : {};
}
let PLACES = null;
// Every place in the new city with a door on a street (where its front is): { kind, x, z }.
export function netPlaces() {
  if (PLACES) return PLACES; PLACES = [];
  for (const P of netLots()) { const w = netKindOf(P), kind = w.venue || (w.civic === 'bank' || w.civic === 'museum' ? w.civic : null); if (!kind) continue; PLACES.push({ kind, x: P.cx + Math.sin(P.h) * (P.D / 2 + 1.5), z: P.cz + Math.cos(P.h) * (P.D / 2 + 1.5) }); }
  return PLACES;
}

// A building with a scanned front (scanlife.js): a plain block of the scan's width and height behind, and the scan itself standing at its street face.
function scanFront(city, ctx, lot, faces, kind, rnd) {
  const K = SCAN[kind], cx = (lot.x0 + lot.x1) / 2, depth = Math.min(lot.z1 - lot.z0 - 1.5, kind === 'storefront' ? 9 : 16), z0 = lot.z0 + 1.6;
  const b = { x0: cx - K.w / 2 + 0.2, x1: cx + K.w / 2 - 0.2, z0, z1: z0 + depth };
  city.buildMass(ctx, b, kind === 'storefront' ? 'shop' : 'brick', Math.max(3.5, K.h - 0.6), faces, rnd, { rect: true });      // (its own street front is behind the scan)
  const y = CURB + (ctx.hilly ? ctx.base : ctx.baseY || 0);
  ctx.L.scans.push({ kind, x: cx, z: z0 - 0.5, y, h: Math.PI });
}
