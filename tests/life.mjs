// A life of your own (src/life.js, src/wear.js, people.js): you start as an ordinary person (casual clothes, about $4,200 saved); fourteen people to
// play as; the gym café's drinks (good ones build you up and speed training, bad ones set you back); things to wear from the jeweller and the clothing
// store, on the character (and fitted to whoever you play); houses to buy (empty for you once bought, a place to rest); and what an arrest costs: legal
// fees that grow with every arrest, a house sold when your money does not cover them.
import { check, open, step, finish } from './lib.mjs';

try {
  const { page: P, logs } = await open({ init: () => { try { localStorage.setItem('sunsetcity.v1', JSON.stringify({ quality: 'ultra', renderScale: 0.75 })); } catch (e) { /* private mode */ } } });          // (Ultra picked last time: it opens on Ultra)
  await P.evaluate(() => { window.__noRender = true; });
  const start = await P.evaluate(() => { const g = window.__game; return { cash: g.settings.cash, outfit: g.settings.outfit }; });
  check('a new game: an ordinary person in casual clothes, with an average saver\'s money (not poor, not rich)', start.cash === 4200 && start.outfit === 'tee', JSON.stringify(start));
  // The level chosen in SETTINGS is kept; before one is chosen the game picks the one that suits the device.
  const q = await P.evaluate(() => ({ now: window.__game.settings.quality, chosen: (() => { try { return sessionStorage.getItem('sunsetcity.v1.quality'); } catch (e) { return 'x'; } })() }));
  check('the graphics level: a save from before levels were kept starts again on Auto (what suits the device)', q.now === 'auto' && !q.chosen, JSON.stringify(q));
  await P.click('button[data-m="free"]');
  await P.waitForFunction(() => window.__game.game.state === 'free', null, { timeout: 120000 });
  await step(P, 60);
  await P.evaluate(() => { window.__freeze = true; const g = window.__game; g.brawl.clear(); g.brawl.enabled = false; });
  await P.waitForFunction(() => window.__game.walker.person, null, { timeout: 90000 });

  console.log('people to play as');
  const ppl = await P.evaluate(async () => { const g = window.__game, { PEOPLE } = await import('./src/people.js'); return { n: Object.keys(PEOPLE).length, names: Object.values(PEOPLE).map(p => p.name) }; });
  check('fourteen people to choose from (women and men)', ppl.n === 14 && ['Maya', 'Sofia', 'Jade', 'Nina', 'Marcus', 'Leon', 'Omar', 'Theo'].every(n => ppl.names.includes(n)), JSON.stringify(ppl));
  await P.evaluate(() => { const g = window.__game; g.walker.setOutfit('maya'); });
  await P.waitForFunction(() => window.__game.walker.person && window.__game.walker.person.key === 'maya', null, { timeout: 60000 });
  check('and you can play as one of the new ones', true);

  console.log('things to wear');
  const wr = await P.evaluate(() => {
    const g = window.__game, L = g.life, c0 = g.settings.cash, w = g.walker;
    const a = L.buyWear('cap_red'), b = L.buyWear('shades'); g.tick(1 / 60); w.mesh.updateMatrixWorld(true);
    const p = w.person, cap = p.worn.find(o => o.name === 'wear-cap_red'), sh = p.worn.find(o => o.name === 'wear-shades');
    const V = g.camera.position.constructor, hp = p.worldPos('Bip01_Head', new V()), cp = cap.getWorldPosition(new V()), sp = sh.getWorldPosition(new V()), eye = p.worldPos('Bip01_LEye', new V());
    return { a, b, spent: c0 - g.settings.cash, wear: g.settings.wear, n: p.worn.length, capUp: +(cp.y - hp.y).toFixed(3), capOff: +Math.hypot(cp.x - hp.x, cp.z - hp.z).toFixed(3), glassEye: +sp.distanceTo(eye).toFixed(3) };
  });
  check('a cap and sunglasses bought, and worn', wr.a && wr.b && wr.spent === 100 && wr.wear.head === 'cap_red' && wr.wear.eyes === 'shades' && wr.n === 2, JSON.stringify(wr));
  check('the cap sits on top of the head, the glasses in front of the eyes', wr.capUp > 0.06 && wr.capUp < 0.25 && wr.capOff < 0.08 && wr.glassEye < 0.07, JSON.stringify(wr));
  const off = await P.evaluate(() => { const g = window.__game, L = g.life, c0 = g.settings.cash; L.wear('cap_red'); L.wear('cap_red'); L.wear('shades'); return { head: g.settings.wear.head, eyes: g.settings.wear.eyes, n: g.walker.person.worn.length, spent: c0 - g.settings.cash }; });
  check('what you own you can take off and put on again for nothing', off.head === 'cap_red' && !off.eyes && off.n === 1 && off.spent === 0, JSON.stringify(off));
  const poor = await P.evaluate(() => { const g = window.__game, L = g.life, c0 = g.settings.cash; const ok = L.buyWear('watch_gold'); return { ok, cash: g.settings.cash, c0 }; });
  check('a gold watch costs more than an ordinary person has', !poor.ok && poor.cash === poor.c0, JSON.stringify(poor));

  console.log('changing clothes');
  const cl = await P.evaluate(() => {
    const g = window.__game, L = g.life, S = g.settings, w = g.walker; S.cash = 5000; S.wear = {}; L.env.dress();
    const starters = !!(S.owned.tee_white && S.owned.jeans_blue);
    const a = L.buyWear('leather_jacket'), b = L.buyWear('jeans_blue'); g.tick(1 / 60);
    const P0 = w.person, top = P0.worn.find(o => o.name === 'wear-leather_jacket'), legs = P0.worn.find(o => o.name === 'wear-jeans_blue');
    const body = P0.meshes.find(o => o.isSkinnedMesh && o.material.name === 'body');
    const r1 = { a, b, starters, top: !!(top && top.isSkinnedMesh && top.skeleton === body.skeleton), legs: !!(legs && legs.isSkinnedMesh && legs.skeleton === body.skeleton), tris: top ? top.geometry.index.count / 3 : 0 };
    L.wear('tee_white'); const swapped = S.wear.top === 'tee_white' && !!P0.worn.find(o => o.name === 'wear-tee_white') && !P0.worn.find(o => o.name === 'wear-leather_jacket');
    L.shop('wardrobe'); const rows = document.querySelectorAll('#shopmenu:not(.hidden) .sm-row').length; L.close();
    // Taking them off: the vest and boxer shorts (what you came in stays off); and what you came in can go back on.
    const bodyNow = () => P0.meshes.find(o => o.isSkinnedMesh && o.material.name === 'body'), full = P0.body0.index.count;
    L.wear('tee_white'); L.wear('jeans_blue'); g.tick(1 / 60);
    const bare = { top: S.wear.top, legs: S.wear.legs, vest: !!P0.worn.find(o => o.name === 'wear-vest'), boxers: !!P0.worn.find(o => o.name === 'wear-boxers'), skin: !!P0.worn.find(o => o.name === 'skin'), hidden: full - bodyNow().geometry.index.count };
    L.wear('own_top'); L.wear('own_legs'); g.tick(1 / 60);
    const own = !S.wear.top && !S.wear.legs && P0.worn.length === 0 && bodyNow().geometry === P0.body0;
    return { ...r1, swapped, rows, bare, own };
  });
  check('clothes to change into: a leather jacket and jeans, made to fit the body and moving with its skeleton', cl.a && cl.b && cl.top && cl.legs && cl.tris > 200, JSON.stringify(cl));
  check('a white T-shirt and blue jeans in the wardrobe from the start; one top swapped for another', cl.starters && cl.swapped, JSON.stringify(cl));
  check('the wardrobe lists what you own (and the clothes you came in)', cl.rows >= 5, JSON.stringify(cl));
  check('take your clothes off: what you came in comes off too, skin where it was, a vest and boxer shorts', cl.bare.top === 'bare' && cl.bare.legs === 'bare' && cl.bare.vest && cl.bare.boxers && cl.bare.skin && cl.bare.hidden > 1000, JSON.stringify(cl));
  check('and the clothes you came in can go back on', cl.own, JSON.stringify(cl));
  const sk = await P.evaluate(async () => {
    const g = window.__game, w = g.walker, L = g.life; w.setOutfit('sofia'); await new Promise(r => { const t = setInterval(() => { if (w.person && w.person.key === 'sofia') { clearInterval(t); r(); } }, 50); });
    const legs = L.wear('own_legs'), top = L.wear('own_top'), S = g.settings, out = { legs, top, wearTop: S.wear.top, wearLegs: S.wear.legs ?? null };
    L.wear('own_top'); w.setOutfit('maya'); await new Promise(r => { const t = setInterval(() => { if (w.person && w.person.key === 'maya') { clearInterval(t); r(); } }, 50); });
    return out;
  });
  check('a long skirt cannot come off (there are no legs under it in the model), but the top can', !sk.legs && sk.top && sk.wearTop === 'bare' && sk.wearLegs === null, JSON.stringify(sk));

  console.log('drinks');
  const dr = await P.evaluate(() => {
    const g = window.__game, L = g.life, S = g.settings; S.gymTier = 1; S.gymStr = 100; S.gymSta = 100;
    L.drink('protein'); const afterGood = { str: S.gymStr, k: +L.trainK.toFixed(2) };
    const x0 = S.gymStr; g.gym.gain('str', 1); const gainGood = S.gymStr - x0;
    L.buffs.length = 0; L.drink('beer'); const afterBad = { str: S.gymStr, sta: S.gymSta, k: +L.trainK.toFixed(2), sprint: +L.sprintK.toFixed(2) };
    const x1 = S.gymStr; g.gym.gain('str', 1); const gainBad = S.gymStr - x1;
    for (let i = 0; i < 60 * 5; i++) L.update(1); const later = +L.trainK.toFixed(2);
    return { afterGood, gainGood: +gainGood.toFixed(2), afterBad, gainBad: +gainBad.toFixed(2), later };
  });
  check('a good drink (a protein shake): stronger, and training quicker', dr.afterGood.str > 100 && dr.afterGood.k > 1.3 && dr.gainGood > 1.3, JSON.stringify(dr));
  check('a bad one (a beer): weaker, less stamina, training slower and a slower sprint', dr.afterBad.str < dr.afterGood.str && dr.afterBad.sta < 100 && dr.afterBad.k < 1 && dr.afterBad.sprint < 1 && dr.gainBad < 1, JSON.stringify(dr));
  check('and it wears off', dr.later === 1, JSON.stringify(dr));

  console.log('houses, and what an arrest costs');
  const hs = await P.evaluate(() => {
    const g = window.__game, L = g.life, S = g.settings, v = { kind: 'home', id: 'bldTEST', x: 1500, z: 1500, area: 160 };
    S.cash = 1000; const tooPoor = L.buyHouse(v);
    S.cash = 500000; const ok = L.buyHouse(v), price = S.homes[0] && S.homes[0].price, mine = L.ownsHouse(v);
    S.record = { arrests: 1, fines: 0, days: 0 }; S.cash = 20000; const a1 = L.arrested();
    S.record.arrests = 3; S.cash = 20000; const a3 = L.arrested();
    S.record.arrests = 4; S.cash = 1000; const a4 = L.arrested();
    return { tooPoor, ok, price, mine, a1, a3, a4, homes: S.homes.length, cash: S.cash };
  });
  check('a house is bought only with the money for it, and then it is yours', !hs.tooPoor && hs.ok && hs.mine && hs.price >= 95000, JSON.stringify(hs));
  check('every arrest costs legal fees, more each time', hs.a1.fee > 0 && hs.a3.fee > hs.a1.fee && hs.a1.paid === hs.a1.fee, JSON.stringify(hs));
  check('with not enough money for them, your house is sold to pay', hs.a4.sold.length === 1 && hs.homes === 0 && hs.cash > 0, JSON.stringify(hs));

  console.log('in a house');
  const hv = await P.evaluate(() => {
    const g = window.__game, w = g.walker, S = g.settings; S.cash = 2e6; S.homes = [];
    g.enterVenue({ kind: 'home', x: w.x, z: w.z, seed: 7, id: 'bldHOUSE', area: 150, visit: true }, true); for (let i = 0; i < 30; i++) g.tick(1 / 60); g.game.insideT = 5;
    const R = g.interior.room; w.place(R.exit.x + 3, R.exit.z + 3, 0); g.tick(1 / 60);
    const before = g.visit.people.length, p0 = g.visit.prompt; const r = g.visit.use(); g.tick(1 / 60);
    const after = g.visit.people.length, p1 = g.visit.prompt; g.game.hp = 40; g.visit.use(); const hp = g.game.hp;
    g.leaveVenue(true); return { before, p0, r, after, p1, hp, homes: S.homes.length };
  });
  check('in a house for sale: BUY THIS HOUSE; bought, the family moves out and you can rest there (back to full health)', /^BUY THIS HOUSE: \$/.test(hv.p0) && hv.r && hv.homes === 1 && hv.after === 0 && hv.p1 === 'REST AND CHANGE CLOTHES' && hv.hp === 100, JSON.stringify(hv));

  console.log('the shops');
  const shops = await P.evaluate(() => {
    const g = window.__game, w = g.walker, out = {};
    for (const kind of ['clothes', 'jeweller']) {
      g.enterVenue({ kind, x: w.x, z: w.z, seed: 11 }, true); for (let i = 0; i < 40; i++) g.tick(1 / 60); g.game.insideT = 5;
      const H = g.heist, a = H.actors.find(x => /clerk|owner/.test(x.role)); w.place(a.x, a.z - 2.2, 0); for (let i = 0; i < 5; i++) g.tick(1 / 60);
      const pr = H.prompt; H.use(); out[kind] = { pr, open: g.life.open, cur: g.life.cur }; g.life.close(); g.leaveVenue(true); for (let i = 0; i < 5; i++) g.tick(1 / 60);
    }
    g.enterVenue({ kind: 'gym', x: w.x, z: w.z, seed: 11 }, true); for (let i = 0; i < 40; i++) g.tick(1 / 60); g.game.insideT = 5;
    const it = g.interior.room.items.find(i => i.type === 'cafe'); w.place(it.x, it.z - 1, 0); for (let i = 0; i < 5; i++) g.tick(1 / 60);
    const gpr = g.gym.prompt; g.gym.use(); out.cafe = { pr: gpr, open: g.life.open, cur: g.life.cur, card: !!document.querySelector('#shopmenu:not(.hidden) .sm-row') }; g.life.close(); g.leaveVenue(true);
    return out;
  });
  check('the clothing store: buy clothes at the counter', shops.clothes.pr === 'BUY CLOTHES' && shops.clothes.cur === 'clothes', JSON.stringify(shops));
  check('the jeweller: buy jewellery at the counter', shops.jeweller.pr === 'BUY JEWELLERY' && shops.jeweller.cur === 'jewellery', JSON.stringify(shops));
  check('the gym café: buy a drink (the shop card opens)', /CAFÉ/.test(shops.cafe.pr) && shops.cafe.cur === 'cafe' && shops.cafe.card, JSON.stringify(shops));

  console.log('starting again from scratch');
  await P.evaluate(() => { const g = window.__game, S = g.settings; S.cash = 987654; S.homes = [{ id: 'x', x: 0, z: 0, price: 100000 }]; S.garage = { x: { paint: 'red' } }; S.gymStr = 900; S.record = { arrests: 5 }; S.owned.fedora = true; S.wear = { head: 'fedora' }; S.quality = 'low'; S.volume = 0.42; g.save ? g.save() : localStorage.setItem('sunsetcity.v1', JSON.stringify(S)); window.__freeze = false; g.toMenu(); });
  await P.click('button[data-m="settings"]');
  await P.evaluate(() => addEventListener('beforeunload', () => sessionStorage.setItem('afterReset', localStorage.getItem('sunsetcity.v1'))));          // (what was saved as the page reloads: the test's own start-up script rewrites the save on every load)
  await P.click('#reset-game'); const asked = await P.evaluate(() => document.getElementById('reset-game').textContent);
  await Promise.all([P.waitForNavigation({ timeout: 120000 }), P.click('#reset-game')]);
  await P.waitForSelector('button[data-m="free"]', { state: 'visible', timeout: 240000 });
  const fresh = await P.evaluate(() => JSON.parse(sessionStorage.getItem('afterReset') || '{}'));
  check('RESET GAME (pressed twice: the first asks) starts again: $4,200, no houses, no cars bought, no gym, no record, only the starting clothes', /again/i.test(asked) && fresh.cash === 4200 && !fresh.homes && !fresh.garage && !fresh.gymStr && !fresh.record && !fresh.owned.fedora && fresh.owned.tee_white && !fresh.wear.head, JSON.stringify({ asked, fresh: { cash: fresh.cash, homes: fresh.homes, garage: fresh.garage, gym: fresh.gymStr, record: fresh.record, owned: fresh.owned, wear: fresh.wear } }));
  check('and your settings stay as they were', fresh.quality === 'auto' && fresh.volume === 0.42, JSON.stringify({ q: fresh.quality, v: fresh.volume }));
  check('no script errors', logs.length === 0, logs.slice(0, 3).join(' | '));
} catch (e) { console.error(e); const { check: c } = await import('./lib.mjs'); c('test ran to the end', false, String(e && e.message)); }
await finish();
