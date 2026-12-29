// The bridges over the river (src/deck.js, src/drawbridges.js) and the car's suspension on them (src/vehicle.js): every bridge climbs over the water and
// comes down again, two are steel arches and two open in the middle; the car's wheels stay on the road up hill and down; and a drawbridge can be jumped:
// the barrier snaps, you fly, you are paid for the distance, the police fly after you, and too slow is the river.
import { check, open, finish } from './lib.mjs';
import { DECKS, deckH, pointAt, LEAF } from '../src/deck.js';
import { netLots } from '../src/netlots.js';
import { nearestRoad } from '../src/roadnet.js';

try {
  console.log('their shape');
  const S = DECKS.map(d => { let g = 0, top = 0; for (let s = d.s0 - 2; s < d.s1 + 2; s += 0.5) { g = Math.max(g, Math.abs(deckH(d.e, s + 0.5) - deckH(d.e, s)) / 0.5); top = Math.max(top, deckH(d.e, s)); } return { name: d.e.name, draw: d.draw, H: d.H, top, g, ends: deckH(d.e, d.s0) + deckH(d.e, d.s1), over: deckH(d.e, (d.w0 + d.w1) / 2) }; });
  check('four bridges, two that open and two arches, and not one of them flat', S.length === 4 && S.filter(d => d.draw).length === 2 && S.every(d => d.over > 1.2 && d.over > d.top * 0.9), JSON.stringify(S));
  check('the arches climb six metres and more over the river', S.filter(d => !d.draw).every(d => d.top > 6), JSON.stringify(S.map(d => d.top)));
  check('each starts and ends level with the street, and none is steeper than one in six', S.every(d => d.ends === 0 && d.g < 1 / 6), JSON.stringify(S.map(d => d.g.toFixed(3))));
  let behind = 0; for (const P of netLots()) for (const [x, z] of P.P) { const r = nearestRoad(x, z); if (r && r.e.deck && r.d < r.e.hw + 9) { const s = r.e.s[r.i] + (r.e.s[r.i + 1] - r.e.s[r.i]) * r.t; if (deckH(r.e, s) > 0.35) behind++; } }
  check('no building has its front door behind the slope of a bridge', behind === 0, String(behind));

  const { page: P, logs } = await open({ city: 'new' }); await P.evaluate(() => { window.__noRender = true; });
  await P.click('button[data-m="free"]'); await P.waitForFunction(() => window.__game.game.state === 'free', null, { timeout: 120000 });
  await P.waitForFunction(() => window.__game.draws.DRAW.on && window.__game.draws.set.arches.length === 2, null, { timeout: 90000 });
  await P.evaluate(async () => {
    window.__freeze = true; const g = window.__game, c = g.car, w = g.walker, D = g.draws; g.game.noWanted = 1e9; g.brawl.clear(); g.brawl.enabled = false;
    const K = window.K = await import('./src/deck.js'), R = window.R = await import('./src/roadnet.js');
    w.place(c.x - Math.cos(c.h) * 1.6, c.z + Math.sin(c.h) * 1.6, c.h); g.tick(1 / 60); g.enterCar(); for (let i = 0; i < 240 && g.game.onFoot; i++) g.tick(1 / 60);
    window.shut = () => D.DRAWS.forEach(d => D.setDraw(d, 'closed'));
    window.clearRoad = () => g.traffic.cars.forEach(q => { if (Math.hypot(q.x - c.x, q.z - c.z) < 30) { q.x += 4000; q.active = false; } });
    // The most that the lowest wheel is off the road (0: on it).
    window.gap = () => Math.min(...c.wheels.map((q, i) => { const [lz, lx] = c.s.wheelPos[i]; return c.baseY + c.hv - c.pitch * lz - c.roll * lx - q.ground; }));
    window.along = (e, s, V, lane = 5.5) => { const p = K.pointAt(e, s); c.reset(p[0] - p[3] * lane, p[1] + p[2] * lane, Math.atan2(p[2], p[3])); c.baseY = null; c.vx = V; g.city.loadNow(p[0], p[1], 1); };
    // Over a drawbridge standing open, in your own lanes, at V m/s: what happened.
    window.leap = (i, V, secs = 9) => {
      const d = D.DRAWS[i], h0 = Math.atan2(d.tx, d.tz), o = { shove: 0, top: 0, air: 0, on: false, broke: false, sunk: false, gap: 0 }, cash = g.settings.cash; shut(); clearRoad(); g.game.hp = 100;
      const u0 = -(K.LEAF + 16); c.reset(d.x + d.tx * u0 - d.tz * 5.5, d.z + d.tz * u0 + d.tx * 5.5, h0); c.baseY = null; g.city.loadNow(d.x, d.z, 1); D.setDraw(d, 'open');
      for (let k = 0; k < 60 * secs; k++) {
        d.t = Math.min(d.t, 3); const u = (c.x - d.x) * d.tx + (c.z - d.z) * d.tz; if (u < 45 && !g.game.sunk) { c.h = h0; if (c.airT < 0.02) c.vx = V; } else if (!g.game.sunk) { c.vx *= 0.97; } clearRoad();
        const x = c.x, z = c.z; g.tick(1 / 60); if (g.game.sunk) { o.sunk = true; break; } o.shove = Math.max(o.shove, Math.hypot(c.x - x, c.z - z) * 60 - Math.max(V, c.speed)); o.top = Math.max(o.top, c.baseY + c.hv); o.air = Math.max(o.air, c.airT || 0); if (!c.airborne) o.gap = Math.max(o.gap, gap()); o.broke = o.broke || !!d.broke.some(Boolean);
      }
      o.on = (c.x - d.x) * d.tx + (c.z - d.z) * d.tz > K.LEAF; o.cash = (g.settings.cash || 0) - cash; o.float = gap(); for (const k in o) if (typeof o[k] === 'number') o[k] = +o[k].toFixed(2); return o;
    };
  });

  console.log('driving over them');
  const over = await P.evaluate(() => { const g = window.__game, c = g.car, out = []; for (const d of K.DECKS) {
    shut(); const from = Math.max(d.s0 - 6, 3); along(d.e, from, 20); let top = 0, off = 0, sink = 0, air = 0, s = from;
    for (let k = 0; k < 60 * 14; k++) { const r = R.nearestRoad(c.x, c.z); if (!r || r.e !== d.e) break; s = r.e.s[r.i] + (r.e.s[r.i + 1] - r.e.s[r.i]) * r.t; if (s > d.s1 - 3) break; const q = K.pointAt(d.e, Math.min(s + 10, d.e.length)); let dh = Math.atan2(q[0] - q[3] * 5.5 - c.x, q[1] + q[2] * 5.5 - c.z) - c.h; dh = Math.atan2(Math.sin(dh), Math.cos(dh)); c.h += Math.max(-0.02, Math.min(0.02, dh)); c.vx = 20; c.vy *= 0.8; clearRoad(); g.tick(1 / 60); top = Math.max(top, c.baseY + c.hv); off = Math.max(off, gap()); sink = Math.min(sink, gap()); if (c.airborne) air += 1 / 60; }
    out.push({ name: d.e.name, H: d.H, top: +top.toFixed(2), off: +off.toFixed(2), sink: +sink.toFixed(2), air: +air.toFixed(2), done: s > d.s1 - 12 }); } return out; });
  check('the car climbs each one to the top and comes down the other side', over.every(o => o.done && Math.abs(o.top - o.H) < 0.4), JSON.stringify(over));
  check('with its wheels on the road the whole way (no floating, no sinking in)', over.every(o => o.off < 0.12 && o.sink > -0.25 && o.air < 0.1), JSON.stringify(over));
  const drop = await P.evaluate(() => { const g = window.__game, c = g.car, spots = g.traffic.cars.filter(q => q.mode === 'drive' && Math.abs(q.x) < 3000).slice(0, 10), out = []; for (const t of spots) { c.vx = c.vz = 0; c.x = t.x + Math.sin(t.h) * 30; c.z = t.z + Math.cos(t.h) * 30; c.h = t.h; for (let i = 0; i < 150; i++) { clearRoad(); g.tick(1 / 60); } out.push([+gap().toFixed(2), +c.hvV.toFixed(2)]); } return out; });
  check('put down on ground higher or lower than it was, it settles on the road: it neither hangs over it nor falls through', drop.length > 4 && drop.every(([o, v]) => o < 0.1 && o > -0.3 && Math.abs(v) < 1), JSON.stringify(drop));
  const under = await P.evaluate(() => { const g = window.__game, c = g.car; along(K.DECKS[0].e, 6, 0); g.tick(1 / 60); c.baseY -= 9; for (let i = 0; i < 60; i++) g.tick(1 / 60); return { gap: +gap().toFixed(2), y: +(c.baseY + c.hv).toFixed(2) }; });
  check('and from under the road it comes back up onto it', Math.abs(under.gap) < 0.15 && under.y > -0.3, JSON.stringify(under));

  console.log('a drawbridge');
  const opens = await P.evaluate(() => { const g = window.__game, c = g.car, D = g.draws, d = D.DRAWS[0], seen = []; shut(); d.rest = 0; d.far = undefined; along(d.e, Math.max(3, d.s - 58), 0); let t = 0, up = 0;
    for (let i = 0; i < 60 * 14 && d.state !== 'open'; i++) { c.vx = 0; g.tick(1 / 60); t += 1 / 60; if (seen[seen.length - 1] !== d.state) seen.push(d.state); up = Math.max(up, d.a); } const y = D.drawAt(d.x - d.tx * 4, d.z - d.tz * 4), tip = y ? +y.y.toFixed(1) : 0;
    let ran = 0; for (let i = 0; i < 60 * 12; i++) { c.vx = 0; d.t = 1; g.tick(1 / 60); for (const q of g.traffic.cars) if (q.active && q.mode === 'drive' && Math.hypot(q.x - d.x, q.z - d.z) < K.LEAF - 2) ran++; } return { seen, t: +t.toFixed(1), up: +(up * 57.3).toFixed(0), tip, ran }; });
  check('it opens as you come: bells and barriers first, then both halves up, over twenty degrees', opens.seen.join() === 'warn,up,open' && opens.up > 20 && opens.tip > 7, JSON.stringify(opens));
  check('the traffic waits at the barriers', opens.ran < 30, JSON.stringify(opens));
  const j = await P.evaluate(() => leap(0, 28));
  check('at speed you go through the barrier (it snaps), up, over the gap and down on the other side', j.broke && j.on && !j.sunk && j.air > 1 && j.top > 11 && j.top < 20, JSON.stringify(j));
  check('and are paid for the jump', j.cash > 0, JSON.stringify(j));
  const slow = await P.evaluate(() => leap(0, 6, 14));
  check('slowly, it goes up the half you are on with its wheels on it, and nothing shoves it at the end', slow.shove < 1.5 && slow.gap < 0.2 && slow.top < 12.4, JSON.stringify(slow));
  const riv = await P.evaluate(async () => {
    const g = window.__game, c = g.car, D = g.draws, d = D.DRAWS[0]; shut(); D.setDraw(d, 'open'); c.reset(d.x + d.tz * 5.5, d.z - d.tx * 5.5, Math.atan2(d.tx, d.tz) + Math.PI / 2); c.baseY = 4; const cash = g.settings.cash = 5000; let sunk = false;
    for (let i = 0; i < 240 && !sunk; i++) { d.t = 1; g.tick(1 / 60); sunk = !!g.game.sunk; } for (let i = 0; i < 100 && g.game.sunk; i++) { await new Promise(r => setTimeout(r, 60)); g.tick(1 / 60); } for (let i = 0; i < 40; i++) g.tick(1 / 60);
    const u = (c.x - d.x) * d.tx + (c.z - d.z) * d.tz; return { sunk, back: !g.game.sunk, u: +u.toFixed(0), y: +(c.baseY + c.hv).toFixed(1), paid: cash - g.settings.cash };
  });
  check('fall short and it is the river: you are towed out, back in front of the barrier, for $120', riv.sunk && riv.back && Math.abs(riv.u) > LEAF + 8 && Math.abs(riv.u) < 60 && riv.y > -0.3 && riv.paid === 120, JSON.stringify(riv));
  const cops = await P.evaluate(() => {
    const g = window.__game, c = g.car, D = g.draws, d = D.DRAWS[0], h0 = Math.atan2(d.tx, d.tz); shut(); along(d.e, 8, 0, -5.5); for (let i = 0; i < 10; i++) g.tick(1 / 60); D.setDraw(d, 'open'); g.game.noWanted = 0; g.game.hp = 100; g.startWanted('gun');
    g.police.cops.slice(0, 3).forEach((k, i) => { const u = -(K.LEAF + 44 + i * 9); k.x = d.x + d.tx * u + d.tz * 5.5; k.z = d.z + d.tz * u - d.tx * 5.5; k.h = h0; k.speed = 24; }); c.x = d.x - d.tx * 40 + d.tz * 5.5; c.z = d.z - d.tz * 40 - d.tx * 5.5; c.h = h0; c.baseY = null; c.hv = 0; let flew = 0, top = 0, far = 0;
    for (let i = 0; i < 60 * 9; i++) { d.t = 1; g.game.hp = 100; const u = (c.x - d.x) * d.tx + (c.z - d.z) * d.tz; if (u < 90) { c.h = h0; if (c.airT < 0.02) c.vx = 26; } clearRoad(); g.tick(1 / 60); for (const k of g.police.cops) { if (k.hop) flew = Math.max(flew, 1); top = Math.max(top, k.rise || 0); if (k.rise > 3) far = Math.max(far, (k.x - d.x) * d.tx + (k.z - d.z) * d.tz); } }
    g.endChase(); g.game.noWanted = 1e9; return { flew, top: +top.toFixed(1), far: +far.toFixed(0) };
  });
  check('the police come over it after you, in the air', cops.flew && cops.top > 5 && cops.far > 0, JSON.stringify(cops));
  const map = await P.evaluate(() => ({ n: window.__game.draws.DRAWS.length, names: window.__game.draws.DRAWS.map(d => d.name) }));
  check('two of them open', map.n === 2, JSON.stringify(map));
  const bad = logs.filter(l => /error/i.test(l) && !/favicon|404/.test(l)); check('no script errors', bad.length === 0, bad.slice(0, 3).join(' | '));
} catch (e) { check('the test ran to the end', false, String(e && e.stack || e).slice(0, 600)); }
await finish();
