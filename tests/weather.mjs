// Weather that lingers (main.js weatherStep, city.js puddles, paintfx.js GRIME, fx.js tracks): the streets get wet within half a minute of rain and dry
// slowly after it (the puddles shrinking from their edges); cars get dusty in dry weather and the rain washes them; driving on grass throws mud up the
// sides of your car and presses tyre tracks into the ground.
import { check, open, step, finish } from './lib.mjs';

try {
  const { page: P, logs } = await open({ init: () => { try { localStorage.setItem('sunsetcity.v1', JSON.stringify({ quality: 'low', renderScale: 0.75, streets: 'dry' })); } catch (e) { /* private mode */ } } });
  await P.click('button[data-m="free"]');
  await P.waitForFunction(() => window.__game.game.state === 'free', null, { timeout: 60000 });
  await step(P, 30);
  const tick = (n) => P.evaluate(n => { const g = window.__game, nr = window.__noRender; window.__noRender = true; for (let i = 0; i < n; i++) g.tick(1 / 30); window.__noRender = nr; }, n);
  const state = () => P.evaluate(async () => { const g = window.__game, C = await import('./src/city.js'); return { wet: +C.WETNESS.wet.value.toFixed(3), dust: +g.GRIME.dust.value.toFixed(3), mud: +g.GRIME.mud.value.toFixed(3), rough: +g.city.mat.asphalt.roughness.toFixed(3) }; });

  console.log('rain, and drying out');
  const d0 = await state();
  await P.evaluate(() => { const g = window.__game; g.settings.rain = true; g.applyWeather(); });
  await tick(30 * 30); const r1 = await state();
  await P.evaluate(() => { const g = window.__game; g.settings.rain = false; g.applyWeather(); });
  await tick(30 * 60); const r2 = await state();
  await tick(30 * 200); const r3 = await state();
  check('rain wets the streets within half a minute (the tarmac glossy) and washes the dust off the cars', d0.wet === 0 && r1.wet > 0.95 && r1.rough < 0.5 && r1.dust < d0.dust, JSON.stringify({ d0, r1 }));
  check('after the rain the streets dry slowly: still wet a minute later, dry a few minutes after that', r2.wet > 0.6 && r2.wet < 0.95 && r3.wet < 0.05 && r3.rough > 0.75, JSON.stringify({ r2, r3 }));

  // Settings > Roads: wet (how the game comes) keeps them wet without any rain.
  await P.evaluate(() => { const g = window.__game; g.settings.streets = 'wet'; g.applyWeather(); }); await tick(30 * 60); const r4 = await state();
  await P.evaluate(() => { const g = window.__game; g.settings.streets = 'dry'; g.applyWeather(); }); await tick(30 * 200); const r5 = await state();
  check('with Roads set to Wet the streets stay wet without rain, and Dry dries them again', r4.wet > 0.8 && r5.wet < 0.05, JSON.stringify({ r4, r5 }));

  console.log('mud and tyre tracks');
  const m0 = await P.evaluate(async () => {
    const g = window.__game, W = await import('./src/world.js');
    if (g.game.onFoot) { g.car.reset(g.walker.x, g.walker.z, g.car.h); g.tick(1 / 30); g.walker.place(g.car.x + Math.cos(g.car.h) * 1.9, g.car.z - Math.sin(g.car.h) * 1.9, g.car.h); g.tick(1 / 30); g.enterCar(); }
    // Out of town, on the grass: drive round in a wide circle for twenty seconds.
    let x = 3400, z = 600; for (let k = 0; k < 40 && W.groundAt(x, z).kind !== 'grass'; k++) { x += 60; }
    g.car.reset(x, z, 0); g.terrain && g.terrain.loadNow(x, z, 1); const before = g.fx.tracks.count;
    window.__noRender = true; for (let t = 0; t < 600; t++) { g.simulate(1 / 30, { gas: g.car.speed < 14 ? 1 : 0.2, steer: 0.25 }, true); g.tick(1 / 30); }
    let mine = 0; g.carMesh.traverse(o => { for (const m of [].concat(o.material || [])) if (m.userData.mine && m.userData.mine.value === 1) mine++; });
    return { kind: W.groundAt(g.car.x, g.car.z).kind, kmh: Math.round(g.car.speed * 3.6), tracks: g.fx.tracks.count - before, mud: +g.GRIME.mud.value.toFixed(3), mine };
  });
  check('driving on grass presses tyre tracks into it and throws mud up your car (and only your car is marked for the mud)', m0.tracks > 40 && m0.mud > 0.15 && m0.mine > 0, JSON.stringify(m0));
  await P.evaluate(() => { const g = window.__game; g.settings.rain = true; g.applyWeather(); });
  await tick(30 * 40); const m1 = await state();
  check('rain washes the mud off', m1.mud < m0.mud * 0.6, JSON.stringify({ before: m0.mud, after: m1.mud }));
  await P.evaluate(() => { const g = window.__game; g.settings.rain = false; g.applyWeather(); window.__noRender = false; });
  await step(P, 3);
  const errs = logs.filter(l => /pageerror|TypeError|ReferenceError|ERROR: 0:|shader/i.test(l));
  check('no errors (the paint shaders compile)', errs.length === 0, errs.slice(0, 4).join(' | '));
} catch (e) { check('the weather test ran', false, e.stack || String(e)); }
await finish();
