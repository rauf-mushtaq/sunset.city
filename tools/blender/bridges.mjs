// The line and the height of the new city's arch bridges, from the game's own road network (src/deck.js), for archbridge.py:   node tools/blender/bridges.mjs
import fs from 'node:fs';
import { DECKS, deckH, pointAt } from '../../src/deck.js';
const LOOK = { 'Palmetto Avenue': ['palmetto', 'green', 16], 'Basin Bridge Road': ['basin', 'orange', 12.5] };          // (file, paint, how far the arch rises over the road)
const out = [];
for (const d of DECKS.filter(q => !q.draw)) {
  const [file, paint, rise] = LOOK[d.e.name], r = v => Math.round(v * 1000) / 1000, a = pointAt(d.e, d.s0), b = pointAt(d.e, d.s1), l = Math.hypot(b[0] - a[0], b[1] - a[1]), tx = (b[0] - a[0]) / l, tz = (b[1] - a[1]) / l, cx = (a[0] + b[0]) / 2, cz = (a[1] + b[1]) / 2;
  const o = { file, paint, rise, x0: r(cx), z0: r(cz), yaw: r(Math.atan2(tx, tz) * 1000) / 1000, s0: r(d.s0), s1: r(d.s1), w0: d.w0, w1: d.w1, s: [], x: [], z: [], a: [], h: [] };
  for (let s = d.s0 - 4; s <= d.s1 + 4; s += 1.5) { const p = pointAt(d.e, s), dx = p[0] - cx, dz = p[1] - cz; o.s.push(r(s)); o.x.push(r(dx * tz - dz * tx)); o.z.push(r(dx * tx + dz * tz)); o.a.push(r(Math.atan2(p[2], p[3]) - Math.atan2(tx, tz))); o.h.push(r(deckH(d.e, s))); }
  out.push(o);
}
fs.writeFileSync(new URL('./bridges.json', import.meta.url), JSON.stringify(out)); console.log(out.map(o => `${o.file} ${o.s.length} points`).join(', '));
