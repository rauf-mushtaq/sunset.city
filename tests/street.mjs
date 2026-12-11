// The street's life and sound: the car radio (radio.js: three stations made as they play, N or the RADIO button to change, quiet on foot), the
// sounds of the city (ambience.js), and the people on their phones (peds.js: filming you after a crime, on a call, texting as they walk).
import { check, open, step, finish } from './lib.mjs';

try {
  const { page: P, logs } = await open({ city: 'new' });
  await P.click('button[data-m="free"]');
  await P.waitForFunction(() => window.__game.game.state === 'free', null, { timeout: 120000 });
  await step(P, 200);
  await P.evaluate(() => { window.__freeze = true; });

  console.log('the radio');
  const rd = await P.evaluate(() => {
    const g = window.__game, R = g.radio, c = g.car, w = g.walker, A = g.audio; A.init();
    const names = R.stations.map(s => s.name);
    if (g.game.onFoot) { w.place(c.x - Math.cos(c.h) * 1.6, c.z + Math.sin(c.h) * 1.6, c.h); g.tick(1 / 60); g.enterCar(); }
    window.__noRender = true; R.tune(0); for (let i = 0; i < 30; i++) g.tick(1 / 60); const inCar = R.want, sched = R.step;
    g.input.emit('radio'); const second = R.name; for (let i = 0; i < 2; i++) g.input.emit('radio'); const off = R.name; g.input.emit('radio'); const back = R.name;          // (three stations, then off, then round again)
    g.leaveCar(true); for (let i = 0; i < 30; i++) g.tick(1 / 60); const onFoot = R.want; window.__noRender = false;
    return { names, inCar, sched, second, off, back, onFoot, saved: g.settings.radio };
  });
  check('three stations; playing in the car (its music scheduled as it plays)', rd.names.length === 3 && rd.inCar === 1 && rd.sched > 0, JSON.stringify(rd));
  check('N changes the station, round to OFF and back', rd.second === 'LOW TIDE' && rd.off === 'RADIO OFF' && rd.back === 'SUNSET FM', JSON.stringify(rd));
  check('quiet on foot', rd.onFoot === 0, JSON.stringify(rd));

  console.log('the city');
  const am = await P.evaluate(() => { const g = window.__game, Am = g.ambience; window.__noRender = true; for (let i = 0; i < 600; i++) g.tick(1 / 60); window.__noRender = false; return { out: !!Am.out, gain: +Am.out.gain.value.toFixed(2), timers: Object.values(Am.timers).some(t => t < 60) }; });
  check('the sounds of the city play on foot (birds, crowds, gulls, wind...)', am.out && am.gain > 0.3 && am.timers, JSON.stringify(am));

  console.log('people on their phones');
  // Texting: about one person in eight walks along looking at a phone (peds.js: Math.random, as each is put on the pavement). In a street of two dozen
  // that is now and then nobody at all (about one time in seventeen), so counting the street as it happened to be failed by chance (on the build server,
  // 11 December 2026). Instead the people are put on the pavement afresh twenty times, walked on for half a second each time, and counted. (Before the
  // filming below, which draws its frames: drawn by software on the build server they take a while, and anything after them waits for them.)
  const tx = await P.evaluate(() => {
    const g = window.__game, Pd = g.peds, w = g.walker; let seen = 0, texting = 0, walking = 0; window.__noRender = true;
    for (let k = 0; k < 20; k++) {
      for (const p of Pd.list) Pd.spawn(p, { x: w.x, z: w.z }, null, true);
      for (let i = 0; i < 30; i++) g.tick(1 / 60);
      for (const p of Pd.list) { seen++; if (p.phone === 2) { texting++; if (p.state === 'walk') walking++; } }
    }
    window.__noRender = false; return { seen, texting, walking, share: +(texting / seen).toFixed(3) };
  });
  check('some walk along texting (about one in eight, walking with the phone out)', tx.share > 0.05 && tx.share < 0.25 && tx.walking > tx.texting / 2, JSON.stringify(tx));
  const ph = await P.evaluate(() => {
    const g = window.__game, Pd = g.peds, w = g.walker; window.__noRender = false;
    const near = Pd.list.filter(p => p.state === 'walk' || p.state === 'idle').sort((a, b) => Math.hypot(a.x - w.x, a.z - w.z) - Math.hypot(b.x - w.x, b.z - w.z)).slice(0, 14);
    for (const c of near) { if (Pd.list.some(p => p.state === 'film')) break; Pd.scare(c.x + 12, c.z, 40, 6); }
    const f = Pd.list.find(p => p.state === 'film'); if (!f) return { none: true };
    window.__cam = () => [f.x + Math.sin(f.h) * 2.5, f.y + 1.7, f.z + Math.cos(f.h) * 2.5, f.x, f.y + 1.4, f.z, 45];
    for (let i = 0; i < 50; i++) g.tick(1 / 60);
    const out = { film: Pd.list.filter(p => p.state === 'film').length, phones: Pd.phones.count, texting: Pd.list.filter(p => p.phone === 2).length };
    w.place(f.x + 1, f.z, 0); for (let i = 0; i < 10; i++) g.tick(1 / 60); out.after = f.state; window.__cam = null; return out;
  });
  check('after a crime some people film you on their phones (a phone in their hands), and run if you come at them', !ph.none && ph.film >= 1 && ph.phones >= 1 && ph.after === 'panic', JSON.stringify(ph));
  check('no script errors', logs.length === 0, logs.slice(0, 3).join(' | '));
} catch (e) { console.error(e); const { check: c } = await import('./lib.mjs'); c('test ran to the end', false, String(e && e.message)); }
await finish();
