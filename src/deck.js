// How high the new city's bridges stand over the water: plain numbers, asked by the ground (newcity.js), the drawing, the drawbridges and the tests.
// Two of them open in the middle (drawbridges.js): their road climbs to the hinges, where it is level. The others are arches: the road climbs all the way
// to the middle and down again, and the steel of the arch goes over it (assets/bridge/, tools/blender/archbridge.py).
import { EDGES, NODES, nearestRoad } from './roadnet.js';
import { riverSdf, inRiverBox } from './rivercourse.js';

export const LEAF = 19, OPENING = ['Harbour Parkway', 'Riverside Avenue'];             // (a leaf's length)
export const pointAt = (e, s) => { let i = 0; while (i < e.n - 2 && e.s[i + 1] < s) i++; const f = (s - e.s[i]) / (e.s[i + 1] - e.s[i]); return [e.x[i] + (e.x[i + 1] - e.x[i]) * f, e.z[i] + (e.z[i + 1] - e.z[i]) * f, e.tx[i] + (e.tx[i + 1] - e.tx[i]) * f, e.tz[i] + (e.tz[i + 1] - e.tz[i]) * f]; };
// Each: { e, s0, s1 (where it leaves the ground and comes back to it), w0, w1 (the water), H (how high), draw (it opens), h0, h1 (its hinges) }
export const DECKS = [];
for (const e of EDGES) for (const b of e.bridges || []) {
  let w0 = null, w1 = null; for (let s = b[0]; s <= b[1]; s += 0.5) { const [x, z] = pointAt(e, s); if (riverSdf(x, z) < 0) { if (w0 === null) w0 = s; w1 = s; } }
  const s0 = Math.max(b[0], NODES[e.a].r + 5), s1 = Math.min(b[1], e.length - NODES[e.b].r - 5); if (w0 === null || s1 - s0 < 40) continue;
  const d = { e, s0, s1, w0, w1, H: 0, draw: OPENING.includes(e.name) && w1 - w0 >= LEAF * 2, h0: 0, h1: 0 };
  if (d.draw) { const m = (w0 + w1) / 2, c = Math.max(m - 4, Math.min(m + 4, (s0 + s1) / 2)); d.h0 = c - LEAF; d.h1 = c + LEAF; d.H = Math.min(3.4, 0.086 * Math.min(d.h0 - s0, s1 - d.h1)); }
  else d.H = Math.min(8, 0.05 * (s1 - s0));
  DECKS.push(d); e.deck = d;
}
const sm = t => t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t);
// The height of the road on edge e at distance s along it (0 off the bridge, and on every other road).
export function deckH(e, s) {
  const d = e.deck; if (!d || s <= d.s0 || s >= d.s1) return 0;
  if (d.draw) return d.H * (s < d.h0 ? sm((s - d.s0) / (d.h0 - d.s0)) : s > d.h1 ? sm((d.s1 - s) / (d.s1 - d.h1)) : 1);
  const q = Math.sin(Math.PI * (s - d.s0) / (d.s1 - d.s0)); return d.H * q * q;
}
// The deck at (x, z): { e, d (from the middle of the road), s, y, side, in (within its pavements' edges), nx, nz (towards the middle) }, or null when it is not by a bridge.
const _d = { e: null, d: 0, s: 0, y: 0, in: false, nx: 0, nz: 0, W: 0 };
export function deckAt(x, z, more = 0) {
  if (!inRiverBox(x, z, 60)) return null; const r = nearestRoad(x, z); if (!r || !r.e.deck) return null; const e = r.e, s = e.s[r.i] + (e.s[r.i + 1] - e.s[r.i]) * r.t, W = e.hw + 4.5;
  if (s <= e.deck.s0 || s >= e.deck.s1 || r.d > W + more) return null; const px = e.x[r.i] + (e.x[r.i + 1] - e.x[r.i]) * r.t, pz = e.z[r.i] + (e.z[r.i + 1] - e.z[r.i]) * r.t, l = r.d || 1;
  _d.e = e; _d.d = r.d; _d.s = s; _d.y = deckH(e, s); _d.in = r.d <= W; _d.nx = (px - x) / l; _d.nz = (pz - z) / l; _d.W = W; return _d;
}
