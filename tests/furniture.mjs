// The furniture of the rooms you walk into (furniture.js, fittings.js, furnkit.js): every kind of room is built several ways, and in each the pieces it asks
// for exist and are on the list that is fetched at its door, whoever sits has a seat under them, nobody stands inside anything, and the light, the mirror
// and the street in the windows are there.
import { check, open, step, finish } from './lib.mjs';
import fs from 'fs';

try {
  const { page: P, logs } = await open({ city: 'new', w: 480, h: 270 });
  await P.evaluate(() => { window.__noRender = true; });
  await P.click('button[data-m="free"]', { timeout: 240000 });
  await P.waitForFunction(() => window.__game.game.state === 'free', null, { timeout: 240000 });
  await step(P, 60);
  const all = await P.evaluate(async () => {
    const { PLANS } = await import('./src/rooms.js'), { NEEDS, SIZE } = await import('./src/furnkit.js'), { Nav } = await import('./src/heistnav.js'), g = window.__game, I = g.interior, out = {}; if (g.leaveCar) g.leaveCar();
    for (const kind of Object.keys(PLANS)) {
      const o = out[kind] = { err: null, pieces: 0, kinds: 0, unlisted: [], unsized: [], stuck: [], unseated: [], shut: [] };
      for (const seed of [2, 5, 9]) {
        try { let a = seed * 7919; const rnd = () => (a = a * 16807 % 2147483647) / 2147483647; I.build({ kind, x: 0, z: 0, seed, key: kind + seed }, (R, v) => PLANS[kind](R, v, rnd)); } catch (e) { o.err = String(e && e.message); break; }
        // (a walk from the door, with the strong rooms' own doors open: is there a way to within reach of everything that can be taken?)
        { const R = I.room; if (kind !== 'police' && kind !== 'gym') {          // (locked cells; a boxing ring and machines you climb onto)
          const was = R.items.filter(it => it.box && !it.box.dead).map(it => it.box); for (const b of was) b.dead = true;
          const N = new Nav(R, 0.3), F = N.field(N.open(R.ox, R.oz + 1.2));
          for (const it of R.items) { let b = 1e9; for (let j = 0; j < N.nz; j++) for (let i = 0; i < N.nx; i++) if (F[j * N.nx + i] < 1e9) b = Math.min(b, Math.hypot(N.x0 + (i + 0.5) * 0.3 - it.x, N.z0 + (j + 0.5) * 0.3 - it.z)); if (b > (it.r || 1.5) && !o.shut.some(q => q[0] === it.id)) o.shut.push([it.id, +b.toFixed(1)]); }
          for (const b of was) b.dead = false;
        } }
        const R = I.room, seats = []; for (const [n, l] of Object.entries(R.kit)) { o.kinds++; o.pieces += l.length; if (!(NEEDS[kind] || []).includes(n) && !o.unlisted.includes(n)) o.unlisted.push(n); if (!SIZE[n]) o.unsized.push(n); if (/chair|sofa|stool|bench/i.test(n)) seats.push(...l); }
        for (const s of R.spots) {
          if (!s.sit) { if (!s.ex && !s.item && !s.route && !s.patrol) for (const b of R.boxes) if (!b.dead && b.y0 < R.oy + 1.2 && b.y1 > R.oy + (s.y || 0) + 0.5 && s.x > b.x0 && s.x < b.x1 && s.z > b.z0 && s.z < b.z1) o.stuck.push([s.role, +(s.x - R.ox).toFixed(1), +(s.z - R.oz).toFixed(1)]); continue; }
          if (seats.length && !['cinema', 'church', 'warehouse', 'diner', 'cafe'].includes(kind)) { const near = Math.min(...seats.map(q => Math.hypot(q.x - s.x, q.z - s.z))); if (near > 0.75) o.unseated.push([s.role, +near.toFixed(2)]); }          // (pews, cinema seats, booths and cabs are not pieces of the kit)
        }
      }
    }
    return { out, needs: Object.fromEntries(Object.entries(NEEDS)) };
  });
  const E = Object.entries(all.out), bad = f => E.filter(([, o]) => f(o)).map(([k, o]) => k + ' ' + JSON.stringify(o)).slice(0, 3).join(' | ');
  check(`every kind of room can be built (${E.length} kinds, three ways each)`, E.length >= 30 && E.every(([, o]) => !o.err), bad(o => o.err));
  check('each has real furniture in it', E.every(([, o]) => o.pieces >= 9), bad(o => o.pieces < 9));
  check('every piece a room uses is on the list fetched at its door, and its size is known', E.every(([, o]) => !o.unlisted.length && !o.unsized.length), bad(o => o.unlisted.length || o.unsized.length));
  const files = [...new Set(Object.values(all.needs).flat())], gone = files.filter(n => !fs.existsSync(new URL(`../assets/rooms/${n}.glb`, import.meta.url)));
  check(`and every one of them is there (${files.length} models)`, files.length > 90 && !gone.length, gone.join(', '));
  check('everything that can be taken can be walked to from the door (the safes, the vaults, the gold)', E.every(([, o]) => !o.shut.length), E.filter(([, o]) => o.shut.length).map(([k, o]) => k + ' ' + JSON.stringify(o.shut.slice(0, 5))).join(' | '));
  check('nobody stands inside the furniture', E.every(([, o]) => !o.stuck.length), bad(o => o.stuck.length));
  check('whoever sits has a seat there', E.every(([, o]) => !o.unseated.length), bad(o => o.unseated.length));

  // Going in: the pieces arrive, the people who sit stay on their seats, and the room has its own light.
  const cafe = await P.evaluate(async () => {
    const g = window.__game, w = g.walker, I = g.interior; if (I.active) g.leaveVenue(true); g.enterVenue({ kind: 'office', key: 'office5', x: w.x, z: w.z, seed: 5, visit: true }, true); g.game.insideT = 5; g.game.noWanted = 1e9;
    const R = I.room; if (I.full) await I.full; for (let i = 0; i < 90; i++) g.tick(1 / 60);
    let off = 0, sit = 0; for (const p of g.visit.people) if (p.spot.sit) { sit++; off = Math.max(off, Math.hypot(p.w.x - p.spot.x, p.w.z - p.spot.z)); }
    let inst = 0, normal = 0; I.group.traverse(o => { if (o.isInstancedMesh) { inst++; if (o.material.normalMap) normal++; } });
    return { sit, off, inst, normal, env: !!g.interior.env.scene.environment, sun: !!I.sun };
  });
  check('people who sit stay on their seats', cafe.sit >= 5 && cafe.off < 0.05, JSON.stringify(cafe));
  check('the furniture is instanced, with normal maps, in the room\'s own light', cafe.inst >= 12 && cafe.normal >= 10 && cafe.env, JSON.stringify(cafe));
  await P.evaluate(() => window.__game.leaveVenue(true));
  const err = logs.filter(l => !/GPU stall|GL Driver/.test(l)); check('no script errors', err.length === 0, err.slice(0, 3).join(' | '));
} catch (e) { console.error(e); const { check: c } = await import('./lib.mjs'); c('test ran to the end', false, String(e && e.message)); }
await finish();
