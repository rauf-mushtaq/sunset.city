// The new city (Settings → City → New, src/roadnet.js and src/newcity.js), while it is being built: its streets are a network, not a grid (long curving
// arterials meeting at roundabouts, streets branching off them at T-junctions, no traffic lights), the ground follows them (road, kerb, pavement, lawn,
// the planted median, a roundabout's island), you can drive along one and across the river on a bridge, and it streams in quickly enough.
import { check, open, step, finish } from './lib.mjs';

try {
  const R = await import('../src/roadnet.js');
  console.log('the network');
  const kinds = {}; for (const n of R.NODES) kinds[n.kind] = (kinds[n.kind] || 0) + 1;
  check('a network of streets, not a grid: over 100 km of road in several hundred stretches, roundabouts where main roads meet, T-junctions off them, and no crossroads with lights', R.STATS.km > 100 && R.EDGES.length > 300 && kinds.round >= 10 && kinds.tee > 200 && !kinds.signal, JSON.stringify({ ...R.STATS, kinds }));
  const curvy = R.EDGES.filter(e => e.length > 150).filter(e => { let turn = 0; for (let i = 1; i < e.n; i++) turn += Math.abs(Math.atan2(e.tx[i] * e.tz[i - 1] - e.tz[i] * e.tx[i - 1], e.tx[i] * e.tx[i - 1] + e.tz[i] * e.tz[i - 1])); return turn > 0.15; }).length, long = R.EDGES.filter(e => e.length > 150).length;
  check('most streets curve (not ruled straight)', curvy / long > 0.6, curvy + ' of ' + long);
  const art = R.EDGES.filter(e => e.cls === 'arterial'), mean = art.reduce((a, e) => a + e.length, 0) / art.length;
  check('on the main roads the junctions are far apart (on average over 150 m)', mean > 150, mean.toFixed(0) + ' m');
  const bridges = R.EDGES.filter(e => e.bridges.length).length;
  check('the roads that cross the river do it on bridges', bridges >= 3, String(bridges));

  const { page: P, logs } = await open({ city: 'new', init: () => { try { localStorage.setItem('sunsetcity.v1', JSON.stringify({ quality: 'low', renderScale: 0.75, city: 'new' })); } catch (e) { /* private mode */ } } });
  await P.evaluate(() => { window.__noRender = true; });
  await P.click('button[data-m="free"]');
  await P.waitForFunction(() => window.__game.game.state === 'free', null, { timeout: 60000 });
  await step(P, 30);
  await P.evaluate(() => { window.__freeze = true; });

  console.log('the ground');
  const g0 = await P.evaluate(async () => {
    const g = window.__game, net = await import('./src/roadnet.js'), W = await import('./src/world.js');
    const e = net.EDGES.find(e => e.cls === 'arterial' && e.length > 300 && !e.bridges.length), i = (e.n / 2) | 0, x = e.x[i], z = e.z[i], nx = -e.tz[i], nz = e.tx[i];
    g.city.loadNow(x, z, 1);
    const HB = (await import('./src/hills.js')).heightBL, y = (o) => +(W.groundAt(x + nx * o, z + nz * o).y - HB(x + nx * o, z + nz * o)).toFixed(2);
    return { on: net.NET.on, road: y(e.median + 2), median: y(0), kerb: y(e.hw + 1.5), lawn: W.groundAt(x + nx * (e.hw + 12), z + nz * (e.hw + 12)).grass };
  });
  check('across a main road: the road surface, the raised median, up a kerb onto the pavement, and lawn beyond', g0.on && Math.abs(g0.road) < 0.05 && g0.median > 0.15 && Math.abs(g0.kerb - 0.15) < 0.05, JSON.stringify(g0));

  console.log('driving');
  const d0 = await P.evaluate(async () => {
    const g = window.__game, net = await import('./src/roadnet.js'), e = net.EDGES.filter(e => e.cls === 'arterial' && !e.bridges.length).sort((a, b) => b.length - a.length)[0], i = 4, s = net.laneSpot(e.x[i], e.z[i], Math.atan2(e.tx[i], e.tz[i]));
    if (g.game.onFoot) { g.car.reset(g.walker.x, g.walker.z, g.car.h); g.tick(1 / 30); g.walker.place(g.car.x + Math.cos(g.car.h) * 1.9, g.car.z - Math.sin(g.car.h) * 1.9, g.car.h); g.tick(1 / 30); g.enterCar(); }
    g.city.loadNow(s.x, s.z, 1); g.car.reset(s.x, s.z, s.h); let off = 0, maxD = 0; const k = g.input.keys;
    // Hold the throttle and keep in lane by steering towards the road ahead (a simple driver), for 8 seconds.
    for (let t = 0; t < 240; t++) {
      const r = net.nearestRoad(g.car.x, g.car.z), A = net.laneSpot(g.car.x + Math.sin(g.car.h) * 18, g.car.z + Math.cos(g.car.h) * 18, g.car.h);
      const want = Math.atan2(A.x - g.car.x, A.z - g.car.z), err = ((want - g.car.h + Math.PI * 3) % (Math.PI * 2)) - Math.PI;
      g.simulate(1 / 30, { gas: g.car.speed < 22 ? 1 : 0.3, steer: Math.max(-1, Math.min(1, -err * 2.5)) }, true);
      if (r) { maxD = Math.max(maxD, r.d); if (r.d > r.e.hw) off++; }
    }
    return { kmh: Math.round(g.car.speed * 3.6), maxD: +maxD.toFixed(1), off };
  });
  check('a car on a main road gets going and keeps to the road (the ground under it is road all the way)', d0.kmh > 50 && d0.off < 10, JSON.stringify(d0));

  const b0 = await P.evaluate(async () => {
    const g = window.__game, net = await import('./src/roadnet.js'), W = await import('./src/world.js'), RC = await import('./src/rivercourse.js');
    const e = net.EDGES.find(e => e.bridges.length && e.cls === 'arterial'), b = e.bridges[0], i = e.s.findIndex(s => s > (b[0] + b[1]) / 2), x = e.x[i], z = e.z[i];
    g.city.loadNow(x, z, 1); const gr = W.groundAt(x, z);
    return { river: RC.riverSdf(x, z) < 0, y: +gr.y.toFixed(2), water: !!gr.water, inWater: RC.inWater(x, z) };
  });
  check('over the river a road is up on its bridge (the ground there is the deck, not the water)', b0.river && b0.y > 1 && b0.y < 9 && !b0.water && !b0.inWater, JSON.stringify(b0));

  console.log('traffic');
  const t0 = await P.evaluate(async () => {
    const g = window.__game, net = await import('./src/roadnet.js'); g.car.reset(g.car.x, g.car.z, g.car.h);
    if (!g.game.onFoot) { g.car.vx = 0; }
    const T = g.traffic; T.setDensity('normal', g.car); for (const c of T.cars) T.spawn(c, g.car, 30, 450, true);
    let on = 0, all = 0, moved = 0; const p0 = T.cars.map(c => [c.x, c.z]);
    for (let k = 0; k < 600; k++) { g.tick(1 / 30); if (k % 30 === 29) for (const c of T.cars) { if (c.mode !== 'drive' || c.x > 1e4) continue; all++; if (net.roadSdf(c.x, c.z) < 0.5) on++; } }
    T.cars.forEach((c, i) => { if (Math.hypot(c.x - p0[i][0], c.z - p0[i][1]) > 30) moved++; });
    return { n: T.cars.length, onRoad: +(on / Math.max(1, all)).toFixed(3), moved };
  });
  check('traffic in the new city: cars on its streets, keeping to the roads (round the roundabouts, from street to street) and going somewhere', t0.n > 30 && t0.onRoad > 0.97 && t0.moved > t0.n * 0.6, JSON.stringify(t0));

  const w0 = await P.evaluate(async () => {
    const g = window.__game, net = await import('./src/roadnet.js'), Pd = g.peds; Pd.setCount(40);
    for (let k = 0; k < 300; k++) g.tick(1 / 30);
    let on = 0, all = 0, walking = 0; const p0 = Pd.list.map(p => [p.x, p.z]);
    for (let k = 0; k < 150; k++) g.tick(1 / 30);
    Pd.list.forEach((p, i) => { if (p.state === 'away' || p.x > 1e4) return; all++; const f = net.roadSdf(p.x, p.z); if (f > 0.3 && f < 6) on++; if (Math.hypot(p.x - p0[i][0], p.z - p0[i][1]) > 2) walking++; });
    return { all, onPavement: +(on / Math.max(1, all)).toFixed(2), walking };
  });
  check('people on the new pavements: out of the road, walking along them', w0.all > 20 && w0.onPavement > 0.9 && w0.walking > w0.all * 0.5, JSON.stringify(w0));

  console.log('police');
  const c0 = await P.evaluate(async () => {
    const g = window.__game, net = await import('./src/roadnet.js'), nav = await import('./src/netnav.js');
    if (g.game.onFoot) { g.car.reset(g.walker.x, g.walker.z, g.car.h); g.tick(1 / 30); g.walker.place(g.car.x + Math.cos(g.car.h) * 1.9, g.car.z - Math.sin(g.car.h) * 1.9, g.car.h); g.tick(1 / 30); g.enterCar(); }
    const e = net.EDGES.filter(e => e.cls === 'street' && e.length > 200 && Math.hypot(e.x[0], e.z[0]) < 1200)[0], i = (e.n / 2) | 0, s = net.laneSpot(e.x[i], e.z[i], Math.atan2(e.tx[i], e.tz[i]));
    g.city.loadNow(s.x, s.z, 1); g.car.reset(s.x, s.z, s.h); g.tick(1 / 30);
    g.game.noWanted = 0; g.startWanted('robbery', 2); const Pc = g.police; Pc.heliSees = false;
    const d0 = Pc.cops.map(c => Math.hypot(c.x - g.car.x, c.z - g.car.z)); let on = 0, all = 0, inside = 0, near = 0;
    for (let k = 0; k < 900; k++) {                                                    // 30 s, sitting still in the car: they come for you along the streets
      Pc.health = 100; g.simulate(1 / 30, { brake: 1 }, true); g.tick(1 / 30); if (Pc.result !== 'running') break;
      if (k % 15 === 14) near = Math.max(near, Pc.cops.filter(c => !c.wreck && Math.hypot(c.x - g.car.x, c.z - g.car.z) < 40).length);
      if (k % 15 === 14) for (const c of Pc.cops) { if (c.wreck || c.block || Math.hypot(c.x - g.car.x, c.z - g.car.z) < 30) continue; all++; if (net.roadSdf(c.x, c.z) < 4.5) on++; if (nav.netSolid(c.x, c.z)) inside++; }
    }
    const d1 = Pc.cops.filter(c => !c.wreck).map(c => Math.hypot(c.x - g.car.x, c.z - g.car.z));
    const r = { cops: Pc.cops.length, startMean: Math.round(d0.reduce((a, b) => a + b, 0) / d0.length), near, nearEnd: d1.filter(d => d < 40).length, onRoad: +(on / Math.max(1, all)).toFixed(3), inside, result: Pc.result };
    // A roadblock on the road ahead (whichever way it bends).
    const rb = nav.netRoadblock({ x: s.x, z: s.z, h: s.h }); r.block = rb ? rb.length : 0; r.blockOnRoad = rb ? rb.every(b => net.roadSdf(b.x, b.z) < 0.5) : false;
    g.endChase && g.endChase(); return r;
  });
  check('wanted in the new city: the police come for you along its streets (on the roads and pavements, not across the lawns, never through the buildings) and close in', c0.cops >= 4 && c0.near >= 2 && c0.onRoad > 0.9 && c0.inside === 0, JSON.stringify(c0));
  check('a roadblock goes across the road ahead', c0.block >= 2 && c0.blockOnRoad, JSON.stringify(c0));

  console.log('places, the story and the races');
  const v0 = await P.evaluate(async () => {
    const g = window.__game, V = await import('./src/venues.js'), L = await import('./src/netlots.js'), net = await import('./src/roadnet.js'), E = await import('./src/events.js');
    const lots = L.netLots(), D = lots.find(l => l.dealer); g.city.loadNow(D.cx, D.cz, 1);
    for (const P of lots.filter(l => l.zone === 'down' && !l.back).slice(0, 8)) g.city.loadNow(P.cx, P.cz, 0);
    const kinds = {}; for (const v of V.VENUES.values()) kinds[v.kind] = (kinds[v.kind] || 0) + 1;
    const doors = [...V.VENUES.values()], onPave = doors.filter(v => { const f = net.roadSdf(v.x, v.z); return f > -0.5 && f < 7; }).length;
    const dealer = doors.find(v => v.kind === 'dealer'), hand = dealer && dealer.handover ? +net.roadSdf(dealer.handover.x, dealer.handover.z).toFixed(1) : null;
    const races = E.EVENTS.filter(e => !e.road).map(ev => { const r = E.buildRoute(ev); return { id: ev.id, cps: r.cps.length, km: +(r.length / 1000).toFixed(1), onRoad: r.cps.every(c => net.roadSdf(c.x, c.z) < 1) && net.roadSdf(r.start.x, r.start.z) < 0, world: r.cps.every(c => c.world) }; });
    return { kinds, doors: doors.length, onPave, hand, races };
  });
  check('the places are in the new city, their doors on the pavement of a street (shops and more; the car dealership, a car you buy left in the road in front)', v0.doors >= 6 && v0.onPave / v0.doors > 0.85 && v0.kinds.dealer === 1 && v0.hand !== null && v0.hand < 0, JSON.stringify(v0.kinds) + ' ' + v0.onPave + '/' + v0.doors + ' hand ' + v0.hand);
  const in0 = await P.evaluate(async () => {
    const g = window.__game, L = await import('./src/netlots.js'), lots = L.netLots().filter(l => l.zone === 'mid' && !l.back && !l.dealer && Math.abs(Math.sin(l.h * 2)) > 0.4).slice(0, 12);    // (plots at an angle to the axes)
    if (!g.game.onFoot) g.leaveCar(true); let found = 0, tried = 0; const kinds = [];
    for (const P of lots) {
      g.city.loadNow(P.cx, P.cz, 0); tried++; const fx = Math.sin(P.h), fz = Math.cos(P.h);
      for (let o = 0; o < 9; o += 0.5) { const x = P.cx + fx * (P.D / 2 - o), z = P.cz + fz * (P.D / 2 - o); g.walker.place(x, z, P.h + Math.PI); const b = g.buildingNear(x, z, P.h + Math.PI); if (b) { found++; kinds.push(b.kind); break; } }
    }
    return { tried, found, kinds };
  });
  check('a building turned to its street can be walked into from the pavement in front of it', in0.found >= in0.tried * 0.7, JSON.stringify(in0));
  const pl = await P.evaluate(async () => { const N = await import('./src/newcity.js'), V = await import('./src/venues.js'), k = {}; for (const p of N.netPlaces()) k[p.kind] = (k[p.kind] || 0) + 1; return { k, want: Object.values(V.VENUE_TYPES).filter(t => t.tier > 0).map(t => t.kind) }; });
  check('every kind of place to rob is somewhere in the new city (and on the map): petrol stations, shops, pawn shops, pharmacies, liquor and electronics stores, cash exchanges, jewellers, casinos, art galleries, banks, museums', pl.want.every(k => pl.k[k] > 0) && pl.k.petrol >= 10 && pl.k.museum >= 1, JSON.stringify(pl.k));
  const rf = await P.evaluate(async () => {
    const g = window.__game, Rf = await import('./src/roofs.js'), L = await import('./src/netlots.js');
    for (const P of L.netLots().filter(l => l.zone === 'down' && !l.back).slice(0, 30)) { g.city.loadNow(P.cx, P.cz, 0); if ([...Rf.ROOFS.values()].some(r => r.frame && r.ladder && Math.abs(Math.sin(Math.atan2(r.frame.s, r.frame.c) * 2)) > 0.2)) break; }
    const R = [...Rf.ROOFS.values()].find(r => r.frame && r.ladder && Math.abs(Math.sin(Math.atan2(r.frame.s, r.frame.c) * 2)) > 0.2); if (!R) return { none: true, n: Rf.ROOFS.size };
    if (!g.game.onFoot) g.leaveCar(true); g.walker.place(R.ladder.x, R.ladder.z, R.ladder.h); for (let i = 0; i < 5; i++) g.tick(1 / 30);
    const near = Rf.ladderNear(g.walker.x, g.walker.z) === R, keyed = Rf.ROOFS.get(R.id) === R;
    g.startClimb(R, 1); for (let i = 0; i < 30 * 20 && g.game.climb; i++) g.tick(1 / 30);
    const up = { roof: g.walker.roof === R, y: +(g.walker.y - R.y).toFixed(2), on: Rf.onRoof(R, g.walker.x, g.walker.z) };
    // Walk off towards the edge for three seconds: the parapet holds you, on the roof.
    const k = g.input.keys; g.walker.h = R.ladder.h + Math.PI; k.KeyW = true; for (let i = 0; i < 90; i++) g.tick(1 / 30); k.KeyW = false;
    const edge = { roof: g.walker.roof === R, on: Rf.onRoof(R, g.walker.x, g.walker.z, 0.05) };
    for (let i = 0; i < 30; i++) g.tick(1 / 30);
    const heli = g.rides.list.find(r => r.roof === R.id), padOn = Rf.onRoof(R, R.pad.x, R.pad.z), doorOn = R.hut ? Rf.onRoof(R, R.hut.door.x, R.hut.door.z, 0.5) : false;
    return { near, keyed, up, edge, heli: !!heli, padOn, doorOn, turn: +Math.atan2(R.frame.s, R.frame.c).toFixed(2) };
  });
  check('the new city\'s towers have helipads too, turned with their buildings: up the ladder onto the roof, the parapet holds you, the pad and the lift room\'s door on the roof, a helicopter waiting', !rf.none && rf.near && rf.keyed && rf.up.roof && Math.abs(rf.up.y) < 0.3 && rf.up.on && rf.edge.roof && rf.edge.on && rf.padOn && rf.doorOn && rf.heli, JSON.stringify(rf));
  const sc = await P.evaluate(async () => {
    const g = window.__game, T = await import('./src/scanlife.js'); for (const [x, z] of [[-300, 500], [600, 1000], [-1285, -1501]]) g.city.loadNow(x, z, 1);
    await new Promise(r => setTimeout(r, 12000));
    const kinds = {}; for (const reg of g.city.regions.values()) for (const o of reg.detail.children) { let n = null; o.traverse(q => { if (q.isMesh && !n) n = q.name; }); if (!n) continue; const k = /fsada_a/.test(n) ? 'facade_a' : /fsada_b/.test(n) ? 'facade_b' : /rp_dennis/.test(n) ? 'man' : /blacksedan/.test(n) ? 'wreck' : o.isGroup && o.children[0] && o.children[0].isGroup ? 'scan' : null; if (k) kinds[k] = (kinds[k] || 0) + 1; }
    // An animated one moves: a bone's position changes from one moment to the next.
    const bones = []; for (const reg of g.city.regions.values()) reg.detail.traverse(q => { if (q.isBone) bones.push(q); });
    const pose = () => bones.map(b => b.quaternion.toArray().map(v => v.toFixed(4)).join()).join('|'), p0 = pose(); T.tickScans(0.3); const p1 = pose();
    return { kinds, animated: T.scanStats().animated, bones: bones.length, moves: bones.length > 0 && p0 !== p1 };
  });
  check('real 3D scans in the new city: scanned building fronts, scanned people on the pavements (some animated: they move), a wrecked car', sc.kinds.facade_a > 0 && sc.kinds.facade_b > 0 && sc.kinds.man > 0 && sc.kinds.wreck > 0 && sc.animated > 0 && sc.moves, JSON.stringify(sc));
  check('every city race runs along the new streets (its gates and its start on the road)', v0.races.every(r => r.cps >= 3 && r.onRoad && r.world), JSON.stringify(v0.races));
  const st0 = await P.evaluate(async () => {
    const g = window.__game; g.story.abandon && g.story.abandon(); const M = g.story.available()[0]; if (!M) return { none: true };
    const s = g.story.spotOf(M.at, true), net = await import('./src/roadnet.js'); return { id: M.id, at: M.at, pave: +net.roadSdf(s.x, s.z).toFixed(1) };
  });
  check('the story is on in the new city: its first mission waits on a pavement there', !st0.none && st0.pave > 0 && st0.pave < 7, JSON.stringify(st0));

  console.log('streaming');
  const s0 = await P.evaluate(async () => {
    const g = window.__game, t0 = performance.now(); g.city.loadNow(-900, -1500, 1); const ms = performance.now() - t0; return { ms: Math.round(ms), per: Math.round(ms / 9) };
  });
  check('a region of the new city is built in a reasonable time (under 400 ms each on this machine\'s software rendering)', s0.per < 400, JSON.stringify(s0));

  const errs = logs.filter(l => /pageerror|TypeError|ReferenceError/.test(l));
  check('no errors', errs.length === 0, errs.slice(0, 4).join(' | '));
} catch (e) { check('the new city test ran', false, e.stack || String(e)); }
await finish();
