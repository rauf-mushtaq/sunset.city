// The police in a hold-up looking for you (heist.js search; heistnav.js): they come in not knowing where you are, guns up and swept from side to side,
// and find their way round (through the gate to the vaults at the back of the bank). Kill one where nobody sees and the others do not know; a shot is
// heard (the silenced pistol only close by) and they come over to look, still sweeping, not firing; when one sees you he radios it, they all come,
// they shoot, and backup is called. A colleague left lying is found (or does not answer his radio) and they come to him.
import { check, open, step, finish } from './lib.mjs';
import fs from 'fs';

const SHOTS = process.env.SHOTS || '';
try {
  const { page: P, logs } = await open();
  await P.evaluate(() => { window.__noRender = true; });
  await P.click('button[data-m="free"]');
  await P.waitForFunction(() => window.__game.game.state === 'free', null, { timeout: 60000 });
  await step(P, 60);
  await P.evaluate(() => { const g = window.__game; g.car.vx = 0; g.car.vz = 0; if (!g.game.onFoot) g.leaveCar(); window.__freeze = true; window.__toasts = []; const h = g.hud, o = h.toast.bind(h); h.toast = (t, s) => { window.__toasts.push(t); return o(t, s); }; g.brawl.clear(); g.brawl.enabled = false; });
  await step(P, 90);
  const ev = (f, ...a) => P.evaluate(f, ...a);
  const shot = async name => {
    if (!SHOTS) return;
    await ev(() => { window.__noRender = false; for (const e of document.body.children) if (e.tagName !== 'CANVAS') { e.dataset.vis = e.style.visibility; e.style.visibility = 'hidden'; } for (let i = 0; i < 3; i++) window.__game.tick(1 / 60); });
    fs.writeFileSync(`${SHOTS}/${name}.png`, await P.screenshot());
    await ev(() => { window.__noRender = true; for (const e of document.body.children) if (e.tagName !== 'CANVAS') e.style.visibility = e.dataset.vis || ''; });
  };
  // A bank with nobody in it but the police: you at the back, in the corridor of the vaults (behind the steel wall), the police coming in at the front.
  const setup = () => ev(async () => {
    const g = window.__game, w = g.walker; if (g.interior.active) g.leaveVenue(true);
    g.enterVenue({ kind: 'bank', x: w.x, z: w.z, seed: 5 }, true); g.game.insideT = 5; g.game.noWanted = 0; g.game.hp = 100; window.__toasts = [];
    for (let i = 0; i < 20; i++) g.tick(1 / 60);
    const H = g.heist, R = H.room; for (const a of H.actors) { a.alive = false; a.remove = true; } g.tick(1 / 60);
    w.place(R.ox - 9, R.oz + 34, Math.PI / 2); for (let i = 0; i < 5; i++) g.tick(1 / 60);
    H.alarm = true; H.dispatched = true; H.dispatchT = 0; H.intel = null; H.copT = 0; H.copWave = 0; H.copsIn = 0; H.spawnCops(2);
    const C = H.actors.filter(a => a.cop); await Promise.all(C.map(a => new Promise(r => { const t0 = performance.now(); const f = () => a.walker.person || performance.now() - t0 > 20000 ? r() : setTimeout(f, 50); f(); })));
    return { n: C.length, R: { ox: R.ox, oz: R.oz } };
  });
  console.log('coming in, looking');
  await setup();
  const s1 = await ev(() => {
    const g = window.__game, H = g.heist, C = H.actors.filter(a => a.cop), w = g.walker, tw = C.map(() => [9, -9]); let fired = 0, sp = 0, n = 0; const mag0 = C.map(c => c.mag);
    for (let i = 0; i < 60 * 6; i++) { g.tick(1 / 60); C.forEach((c, k) => { tw[k][0] = Math.min(tw[k][0], c.W.twist); tw[k][1] = Math.max(tw[k][1], c.W.twist); if (c.walker.speed > 0.2) { sp += c.walker.speed; n++; } }); }
    fired = C.reduce((s, c, k) => s + mag0[k] - c.mag, 0);
    return { states: C.map(c => c.state), sweep: tw.map(t => +(t[1] - t[0]).toFixed(2)), aim: C.map(c => +c.W.aimK.toFixed(2)), draw: C.map(c => +c.W.draw.toFixed(2)), speed: +(sp / Math.max(1, n)).toFixed(2), fired, hp: g.game.hp, toast: window.__toasts.join(' / ') };
  });
  check('they come in not knowing where you are (looking, not fighting)', s1.states.every(s => s === 'search') && /DO NOT KNOW WHERE YOU ARE/.test(s1.toast), JSON.stringify(s1));
  check('guns up at the shoulder, swept left and right as they walk', s1.sweep.every(r => r > 0.8) && s1.aim.every(k => k > 0.7) && s1.draw.every(k => k > 0.9) && s1.speed > 0.8 && s1.speed < 2.3, JSON.stringify(s1));
  check('and nobody fires at you out of sight', s1.fired === 0 && s1.hp === 100, JSON.stringify(s1));
  await ev(() => { const g = window.__game, H = g.heist, c = H.actors.find(a => a.cop); window.__cam = () => { const w = c.walker, s = Math.sin(w.h), co = Math.cos(w.h); return [w.x + s * 3.5 + co * 1.5, w.y + 1.8, w.z + co * 3.5 - s * 1.5, w.x, w.y + 1.3, w.z, 50]; }; });
  await shot('police_sweeping');

  console.log('finding the way to the back');
  const nav = await ev(() => {
    const g = window.__game, H = g.heist, R = H.room, c = H.actors.find(a => a.cop); g.walker.place(R.ox - 22.75, R.oz + 44, 0);          // (you shut in a vault, out of the way)
    // Sent there the way the game sends him (as when a shot is heard): not left in the middle of stopping to look round, which ends by dropping his goal.
    // (These were once inside the comment above and so never ran: then about one run in four he wandered off instead, and the check failed by chance.)
    c.goal = { x: R.ox + 9, z: R.oz + 34 }; c.lookT = 0; c.hurry = true; c.found = null;
    const z0 = c.z; let best = 1e9, t = 0;
    for (let i = 0; i < 60 * 30 && best > 1.5; i++) { g.tick(1 / 60); t += 1 / 60; best = Math.min(best, Math.hypot(c.x - (R.ox + 9), c.z - (R.oz + 34))); if (c.state !== 'search') break; c.notice = 0; }
    return { best: +best.toFixed(2), t: +t.toFixed(1), z0: +(z0 - R.oz).toFixed(1), z: +(c.z - R.oz).toFixed(1), state: c.state };
  });
  check('from the front of the bank they find the way through the gate and down the corridor of the vaults', nav.best < 1.6 && nav.z > 30, JSON.stringify(nav));

  console.log('one killed where nobody sees');
  await setup();
  const k1 = await ev(() => {
    const g = window.__game, H = g.heist, R = H.room, w = g.walker, [A, B] = H.actors.filter(a => a.cop); window.__toasts = [];
    // A is in the corridor with his back to you; B is out in the hall, on the far side of the steel wall.
    A.walker.place(w.x + 2.5, w.z, Math.PI / 2); A.goal = { x: w.x + 12, z: w.z }; A.lookT = 0; B.walker.place(R.ox + 10, R.oz + 8, 0); B.goal = { x: R.ox + 14, z: R.oz + 6 }; B.lookT = 0; B.hurry = false;
    for (let i = 0; i < 3; i++) g.tick(1 / 60);
    A.hit(20, { head: true, dir: { x: 1, z: 0 } });                                                          // (the silenced pistol, in the back of his head)
    const mag0 = B.mag; for (let i = 0; i < 60 * 4; i++) g.tick(1 / 60);
    return { aDead: !A.alive, bState: B.state, bGoal: B.goal && +Math.hypot(B.goal.x - w.x, B.goal.z - w.z).toFixed(1), bFired: mag0 - B.mag, toast: window.__toasts.join(' / '), hp: g.game.hp };
  });
  check('an officer who has not seen you coming goes down to one shot to the head', k1.aDead, JSON.stringify(k1));
  check('the others do not know: nobody saw it, nobody comes for you, nobody shoots', /NOBODY SAW IT/.test(k1.toast) && k1.bState === 'search' && k1.bFired === 0 && k1.hp === 100 && !(k1.bGoal < 6), JSON.stringify(k1));

  console.log('a shot is heard: they come to look, sweeping');
  const h1 = await ev(() => {
    const g = window.__game, H = g.heist, w = g.walker, B = H.actors.find(a => a.cop && a.alive); window.__toasts = [];
    H.gunshot('smg');                                                                                       // (a loud gun: heard all over the building)
    const d0 = Math.hypot(B.x - w.x, B.z - w.z), tw = [9, -9]; let fired = 0, i = 0, d = d0; const mag0 = B.mag;
    for (; i < 60 * 40 && B.state === 'search' && d > 9; i++) { g.tick(1 / 60); tw[0] = Math.min(tw[0], B.W.twist); tw[1] = Math.max(tw[1], B.W.twist); d = Math.hypot(B.x - w.x, B.z - w.z); }
    fired = mag0 - B.mag;
    return { d0: +d0.toFixed(1), d: +d.toFixed(1), t: +(i / 60).toFixed(1), state: B.state, hurry: B.hurry, sweep: +(tw[1] - tw[0]).toFixed(2), fired, toast: window.__toasts.join(' / ') };
  });
  check('a loud shot is heard: they come over to where it was, walking, gun up and sweeping, not firing', h1.d < h1.d0 - 8 && h1.sweep > 0.8 && h1.fired === 0 && /HEARD/.test(h1.toast), JSON.stringify(h1));
  await ev(() => { const g = window.__game, H = g.heist, c = H.actors.find(a => a.cop && a.alive); window.__cam = () => { const w = c.walker, s = Math.sin(w.h), co = Math.cos(w.h); return [w.x + s * 3.0 - co * 1.8, w.y + 1.9, w.z + co * 3.0 + s * 1.8, w.x, w.y + 1.3, w.z, 50]; }; });
  await shot('police_investigating');

  console.log('seen: they shoot, and call backup');
  const f1 = await ev(() => {
    const g = window.__game, H = g.heist, w = g.walker, B = H.actors.find(a => a.cop && a.alive); window.__toasts = []; g.game.hp = 100;
    // Right in front of his gun, in the open.
    B.state = 'search'; B.notice = 0; B.radioIn = -1; H.contactT = 0; B.W.twist = 0;
    const R = H.room, sx = B.x < R.ox ? 1 : -1; B.walker.place(R.ox - 6 * sx, R.oz + 34, sx > 0 ? Math.PI / 2 : -Math.PI / 2); w.place(R.ox + sx, R.oz + 34, -B.walker.h); B.goal = { x: B.x, z: B.z }; B.lookT = 3;
    const mag0 = B.mag, n0 = H.backupN; let tSeen = -1, i = 0;
    const dbg = []; for (; i < 60 * 6; i++) { g.tick(1 / 60); if (tSeen < 0 && B.state === 'fight') tSeen = i / 60; if (i % 15 === 0 && tSeen < 0) dbg.push([+B.notice.toFixed(2), +B.walker.h.toFixed(2), +B.W.twist.toFixed(2), +(B.x - w.x).toFixed(1), +(B.z - w.z).toFixed(1), B.looksAt(w.x, w.y + 1.3, w.z, 0.95, B.walker.h + B.W.twist * B.W.aimK), +B.lookT.toFixed(1)]); }
    window.__dbg = dbg;
    return { dbg: window.__dbg, state: B.state, tSeen: +tSeen.toFixed(2), fired: mag0 - B.mag + (B.rel > 0 ? 12 : 0), backup: H.backupN - n0, toast: window.__toasts.join(' / '), hp: +g.game.hp.toFixed(0), copT: +H.copT.toFixed(1) };
  });
  check('in front of his gun, he notices you in a moment, and then it is a fight', f1.state === 'fight' && f1.tSeen > 0.1 && f1.tSeen < 1.5, JSON.stringify(f1));
  check('he radios it in (backup called: the next lot come in sooner) and he shoots', f1.backup >= 1 && /BACKUP/.test(f1.toast) && f1.fired > 0, JSON.stringify(f1));

  console.log('a colleague who went quiet');
  await setup();
  const q1 = await ev(() => {
    const g = window.__game, H = g.heist, R = H.room, w = g.walker, [A, B] = H.actors.filter(a => a.cop); window.__toasts = [];
    A.walker.place(w.x + 2.5, w.z, Math.PI / 2); A.goal = { x: w.x + 12, z: w.z }; B.walker.place(R.ox + 10, R.oz + 8, 0); B.goal = { x: R.ox + 14, z: R.oz + 6 };
    for (let i = 0; i < 3; i++) g.tick(1 / 60); A.hit(30, { head: true, dir: { x: 1, z: 0 } });
    w.place(R.ox - 22.75, R.oz + 44, 0);                                                                 // (and you go somewhere else: shut in a vault)
    let t = 0; for (; t < 20 && !/NOT ANSWERING|FOUND THE BODY/.test(window.__toasts.join(' ')); t += 1 / 60) g.tick(1 / 60);
    const told = +t.toFixed(1); let best = 1e9; for (let i = 0; i < 60 * 35 && best > 2; i++) { g.tick(1 / 60); for (const c of H.actors) if (c.cop && c.alive && c !== A) { if (c.state === 'search') c.notice = 0; best = Math.min(best, Math.hypot(c.x - A.x, c.z - A.z)); } }
    return { told, best: +best.toFixed(1), toast: window.__toasts.join(' / ') };
  });
  check('left lying where nobody saw, he does not answer his radio after a while, and they come to look for him', q1.told > 10 && q1.told < 19 && q1.best < 5 && /NOT ANSWERING/.test(q1.toast), JSON.stringify(q1));
  await ev(() => { window.__cam = null; });
  check('no script errors', logs.length === 0, logs.slice(0, 4).join(' | '));
} catch (e) { console.error(e); const { check: c } = await import('./lib.mjs'); c('test ran to the end', false, String(e && e.message)); }
await finish();
