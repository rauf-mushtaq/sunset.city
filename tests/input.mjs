// Real input, not calls into the game: a mouse without pointer lock, finger touches on the on-screen buttons (several at once), and a gamepad.
// Run: node tests/input.mjs     (needs the game's debug hooks: it opens index.html?debug)
import { check, open, step, finish } from './lib.mjs';

const G = (page, fn, arg) => page.evaluate(fn, arg);
async function toFoot(page, viaUi = false) {
  await page.evaluate(() => { window.__noRender = true; });
  if (viaUi) await page.touchscreen.tap(60, 120).catch(() => {});
  await page.evaluate(() => document.querySelector('button[data-m="free"]').click());
  await page.waitForFunction(() => window.__game.game.state === 'free', null, { timeout: 60000 });
  await step(page, 30);
  await page.evaluate(() => { const g = window.__game; g.car.vx = 0; g.car.vz = 0; g.leaveCar(); });
  await step(page, 120);
}
const hud = page => G(page, () => { const g = window.__game, a = g.arsenal; return { key: a.key, mag: a.hud.mag, reserve: a.hud.reserve, reloading: a.hud.reloading, gren: a.gren, aimToggle: a.aimToggle, aimK: +a.aimK.toFixed(2), drawn: a.drawn, x: g.walker.x, z: g.walker.z, yaw: g.footCam.yaw, onFoot: !!g.game.onFoot, cursor: g.game.cursorAim ? [+g.game.cursorAim.x.toFixed(2), +g.game.cursorAim.y.toFixed(2)] : null }; });

try {
  // ---------------------------------------------------------------- mouse / trackpad without pointer lock
  console.log('mouse and trackpad (no pointer lock: an iPad with a trackpad has touch points, so the game does not ask for the lock)');
  {
    const { page, ctx, logs } = await open({ hasTouch: true });
    await toFoot(page);
    await page.keyboard.press('Digit1'); await step(page, 40);
    check('on foot with the pistol drawn', (await hud(page)).drawn);
    await page.mouse.move(520, 150); await page.mouse.move(540, 160); await step(page, 6);
    const c1 = await hud(page);
    check('the cursor is the crosshair (aim follows it, off centre)', !!c1.cursor && Math.abs(c1.cursor[0] - (540 / 844 * 2 - 1)) < 0.02, JSON.stringify(c1.cursor));
    const xh = await G(page, () => { const s = document.getElementById('xhair').style; return [s.left, s.top, document.body.classList.contains('cursoraim')]; });
    check('the on-screen crosshair sits under the cursor and the system cursor is hidden', xh[0].endsWith('%') && xh[2], JSON.stringify(xh));
    const m0 = c1.mag;
    await page.mouse.down(); await step(page, 8); await page.mouse.up(); await step(page, 4);
    const c2 = await hud(page);
    check('left button fires without pointer lock', c2.mag < m0, `${m0} -> ${c2.mag}`);
    await page.mouse.down({ button: 'right' }); await step(page, 40);
    const c3 = await hud(page);
    check('right button aims', c3.aimK > 0.8, 'aimK ' + c3.aimK);
    await page.mouse.up({ button: 'right' }); await step(page, 40);
    const y0 = (await hud(page)).yaw;
    await page.mouse.move(838, 200); await step(page, 40);
    const y1 = (await hud(page)).yaw;
    check('the cursor at the edge of the screen turns the camera', Math.abs(y1 - y0) > 0.15, `yaw ${y0.toFixed(2)} -> ${y1.toFixed(2)}`);
    await page.mouse.move(420, 195); await step(page, 5);
    const y2 = (await hud(page)).yaw; await step(page, 30); const y3 = (await hud(page)).yaw;
    check('and it stops turning when the cursor comes back', Math.abs(y3 - y2) < 0.02, `yaw ${y2.toFixed(3)} -> ${y3.toFixed(3)}`);
    await page.mouse.wheel(120, 0); await page.waitForTimeout(150); await step(page, 3);
    const y4 = (await hud(page)).yaw;
    check('a sideways two-finger swipe turns the camera', Math.abs(y4 - y3) > 0.1, `yaw ${y3.toFixed(2)} -> ${y4.toFixed(2)}`);
    check('no script errors with the mouse', logs.length === 0, logs.slice(0, 3).join(' | '));
    await ctx.close();
  }

  // ---------------------------------------------------------------- finger touches on the on-screen controls
  console.log('touch (844 x 390, like a phone; the same layout is used on a tablet)');
  {
    const { page, ctx, logs } = await open({ touch: true });
    const cdp = await ctx.newCDPSession(page);
    const touch = (type, pts) => cdp.send('Input.dispatchTouchEvent', { type, touchPoints: pts.map(([x, y, id]) => ({ x, y, id, radiusX: 8, radiusY: 8, force: 1 })) });
    const centre = sel => page.evaluate(sel => { const r = document.querySelector(sel).getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2, r.width, r.height]; }, sel);
    await toFoot(page);
    await page.evaluate(() => window.__game.input.emit('any'));
    check('touch buttons are shown on foot', await page.evaluate(() => { const t = document.getElementById('touch'); return !t.classList.contains('hidden') && getComputedStyle(document.getElementById('t-fire')).display !== 'none'; }));
    const overlaps = await page.evaluate(() => { const ids = ['t-fire', 't-kick', 't-aim', 't-swap', 't-reload', 't-nade', 't-jump', 't-sprint', 't-crouch']; const r = ids.map(i => [i, document.getElementById(i).getBoundingClientRect()]); const out = []; for (let i = 0; i < r.length; i++) for (let j = i + 1; j < r.length; j++) { const a = r[i][1], b = r[j][1]; if (a.width && b.width && a.left < b.right - 2 && b.left < a.right - 2 && a.top < b.bottom - 2 && b.top < a.bottom - 2) out.push(r[i][0] + '/' + r[j][0]); } const off = r.filter(([, a]) => a.left < 0 || a.top < 0 || a.right > innerWidth || a.bottom > innerHeight).map(x => x[0]); return { out, off }; });
    check('no touch buttons overlap each other or hang off the screen', overlaps.out.length === 0 && overlaps.off.length === 0, JSON.stringify(overlaps));
    // GUN button: a tap draws the first gun
    let [x, y] = await centre('#t-swap'); await touch('touchStart', [[x, y, 0]]); await touch('touchEnd', []); await step(page, 40);
    check('tap GUN draws a weapon', (await hud(page)).drawn);
    // FIRE: a finger held on the button
    [x, y] = await centre('#t-fire'); const m0 = (await hud(page)).mag;
    await touch('touchStart', [[x, y, 0]]); await step(page, 10);
    check('FIRE button shows pressed while held', await page.evaluate(() => document.getElementById('t-fire').classList.contains('on')));
    await touch('touchEnd', []); await step(page, 3);
    const m1 = (await hud(page)).mag;
    check('holding FIRE shoots', m1 < m0, `${m0} -> ${m1}`);
    // Walk with the floating stick on the left while another finger holds FIRE (two fingers at once)
    const h0 = await hud(page); const mm0 = h0.mag;
    await touch('touchStart', [[120, 250, 1]]);
    await touch('touchMove', [[190, 250, 1]]); await step(page, 5);
    await touch('touchStart', [[190, 250, 1], [x, y, 2]]); await step(page, 30);
    const h1 = await hud(page);
    check('the stick walks while another finger fires', Math.hypot(h1.x - h0.x, h1.z - h0.z) > 1 && h1.mag < mm0, `moved ${Math.hypot(h1.x - h0.x, h1.z - h0.z).toFixed(1)} m, ammo ${mm0} -> ${h1.mag}`);
    await touch('touchEnd', []); await step(page, 5);
    const stopped = await hud(page); await step(page, 30); const stopped2 = await hud(page);
    check('lifting the fingers stops the walk', Math.hypot(stopped2.x - stopped.x, stopped2.z - stopped.z) < 0.4);
    // Look: a drag on the right half turns the camera
    const yaw0 = (await hud(page)).yaw;
    await touch('touchStart', [[560, 120, 3]]); for (let i = 1; i <= 6; i++) { await touch('touchMove', [[560 + i * 25, 120, 3]]); await step(page, 2); } await touch('touchEnd', []);
    const yaw1 = (await hud(page)).yaw;
    check('a drag on the right half turns the camera', Math.abs(yaw1 - yaw0) > 0.3, `yaw ${yaw0.toFixed(2)} -> ${yaw1.toFixed(2)}`);
    // RELOAD, AIM, NADE taps
    [x, y] = await centre('#t-reload'); await touch('touchStart', [[x, y, 0]]); await touch('touchEnd', []); await step(page, 3);
    check('tap RELOAD starts a reload', (await hud(page)).reloading);
    await step(page, 200);
    [x, y] = await centre('#t-aim'); await touch('touchStart', [[x, y, 0]]); await touch('touchEnd', []); await step(page, 40);
    const ha = await hud(page); check('tap AIM aims (and shows it is on)', ha.aimToggle && ha.aimK > 0.8, JSON.stringify([ha.aimToggle, ha.aimK]));
    [x, y] = await centre('#t-aim'); await touch('touchStart', [[x, y, 0]]); await touch('touchEnd', []); await step(page, 30);
    const g0 = (await hud(page)).gren;
    [x, y] = await centre('#t-nade'); await touch('touchStart', [[x, y, 0]]); await touch('touchEnd', []); await step(page, 5);
    const g1 = (await hud(page)).gren; check('tap NADE throws a grenade', g1 === g0 - 1, `${g0} -> ${g1}`);
    await page.evaluate(() => { const m = window.__game.melee; m.cool = 0; m.queued = null; window.__game.arsenal.holster(); }); await step(page, 40);
    const k0 = await page.evaluate(() => window.__game.melee.swung); [x, y] = await centre('#t-kick'); await touch('touchStart', [[x, y, 0]]); await touch('touchEnd', []); await step(page, 5);
    check('tap KICK throws a kick', await page.evaluate(k0 => window.__game.melee.swung > k0 && window.__game.melee.kind === 'kick', k0));
    // GET OUT, in the car with the police after you: on the left, clear of every other button, and a tap gets you out
    await page.evaluate(() => { const g = window.__game; g.game.onFoot = false; g.walker.show(false); g.setState('free'); g.car.vx = 0; g.car.vz = 0; g.startWanted('gun'); window.__game.input.lastDevice = 'touch'; g.setState('free'); });
    await step(page, 30);
    const use = await page.evaluate(() => {
      const u = document.getElementById('t-use'), r = u.getBoundingClientRect(), shown = u.classList.contains('show') && getComputedStyle(u).display !== 'none', hit = [];
      for (const b of document.querySelectorAll('#touch .tb, #t-gad .tb, #dial, #cam-btn, #map-btn')) { if (b === u || b.contains(u)) continue; const q = b.getBoundingClientRect(); if (q.width && q.height && getComputedStyle(b).display !== 'none' && r.left < q.right - 1 && q.left < r.right - 1 && r.top < q.bottom - 1 && q.top < r.bottom - 1) hit.push(b.id || b.className); }
      const at = document.elementFromPoint(r.x + r.width / 2, r.y + r.height / 2);
      return { shown, left: r.left, right: r.right, top: r.top, bottom: r.bottom, vw: innerWidth, vh: innerHeight, hit, topmost: at && (at.id || at.className), text: u.textContent };
    });
    check('GET OUT shows in the car, on the left half, inside the screen', use.shown && use.right < use.vw * 0.5 && use.left >= 0 && use.bottom <= use.vh && use.top >= 0, JSON.stringify(use));
    check('and overlaps no other button (the gadget buttons are on the right)', use.hit.length === 0, JSON.stringify(use.hit));
    check('and is the thing under the finger there (clickable)', use.topmost === 't-use', String(use.topmost));
    [x, y] = await centre('#t-use'); await touch('touchStart', [[x, y, 0]]); await touch('touchEnd', []); await step(page, 20);
    check('tapping GET OUT gets you out of the car', await page.evaluate(() => !!window.__game.game.onFoot));
    check('no script errors with touch', logs.length === 0, logs.slice(0, 3).join(' | '));
    await ctx.close();
  }

  // The same GET OUT layout on an iPad-sized screen (with the police after you, so the gadget buttons are up)
  {
    const { page, ctx } = await open({ touch: true, w: 1180, h: 820 });
    await toFoot(page);
    await page.evaluate(() => { const g = window.__game; g.game.onFoot = false; g.walker.show(false); g.setState('free'); g.car.vx = 0; g.car.vz = 0; g.startWanted('gun'); g.input.lastDevice = 'touch'; g.setState('free'); });
    await step(page, 30);
    const use = await page.evaluate(() => {
      const u = document.getElementById('t-use'), r = u.getBoundingClientRect(), hit = [];
      for (const b of document.querySelectorAll('#touch .tb, #t-gad .tb, #dial, #cam-btn, #map-btn')) { if (b === u || b.contains(u)) continue; const q = b.getBoundingClientRect(); if (q.width && q.height && getComputedStyle(b).display !== 'none' && r.left < q.right - 1 && q.left < r.right - 1 && r.top < q.bottom - 1 && q.top < r.bottom - 1) hit.push(b.id || b.className); }
      const at = document.elementFromPoint(r.x + r.width / 2, r.y + r.height / 2);
      return { shown: u.classList.contains('show'), right: r.right, vw: innerWidth, hit, topmost: at && at.id };
    });
    check('GET OUT on an iPad-sized screen: shown, on the left, overlapping nothing, on top', use.shown && use.right < use.vw * 0.5 && use.hit.length === 0 && use.topmost === 't-use', JSON.stringify(use));
    await ctx.close();
  }

  // ---------------------------------------------------------------- gamepad (a fake PS5 controller, the way Chrome reports one)
  console.log('gamepad (a PS5 controller)');
  const padInit = (mapping = 'standard', id = 'DualSense Wireless Controller (STANDARD GAMEPAD Vendor: 054c Product: 0ce6)') => `(() => {
    const pad = { index: 0, id: ${JSON.stringify(id)}, connected: true, mapping: ${JSON.stringify(mapping)}, timestamp: 0, axes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 1.2857], buttons: Array.from({ length: 18 }, () => ({ pressed: false, touched: false, value: 0 })), vibrationActuator: { playEffect: (t, o) => { (window.__rumble ||= []).push(o.strongMagnitude); return Promise.resolve('complete'); } } };
    window.__pad = pad; navigator.getGamepads = () => [pad, null, null, null];
    window.__press = (i, v = true) => { pad.buttons[i].pressed = !!v; pad.buttons[i].value = v ? 1 : 0; };
  })()`;
  {
    const { page, ctx, logs } = await open({ init: padInit() });
    const tap = async i => { await page.evaluate(i => window.__press(i, true), i); await step(page, 3); await page.evaluate(i => window.__press(i, false), i); await step(page, 3); };
    // the main menu with the controller: the d-pad picks a button, Cross presses it
    await step(page, 3);
    for (let n = 0; n < 12; n++) { if (await page.evaluate(() => document.activeElement && document.activeElement.dataset.m === 'controls')) break; await tap(13); }
    check('the d-pad moves through the main menu', await page.evaluate(() => document.activeElement.dataset.m === 'controls' && document.activeElement.classList.contains('padfocus')));
    await tap(0);
    check('Cross presses the button picked (CONTROLS opens)', await page.evaluate(() => /CONTROLS/.test(document.getElementById('panel').textContent) && !!document.querySelector('[data-bind="fire"][data-kind="pad"]')));
    check('CONTROLS shows the PS5 names', await page.evaluate(() => document.querySelector('[data-bind="fire"][data-kind="pad"]').textContent === 'R2' && document.querySelector('[data-bind="use"][data-kind="pad"]').textContent.includes('Triangle')));
    // change Fire to R1 with the controller (R1 was Kick: Kick loses it)
    await page.evaluate(() => document.querySelector('[data-bind="fire"][data-kind="pad"]').click()); await page.waitForTimeout(260);
    await tap(5);
    const fb = await page.evaluate(() => ({ fire: document.querySelector('[data-bind="fire"][data-kind="pad"]').textContent, kick: document.querySelector('[data-bind="kick"][data-kind="pad"]').textContent, msg: document.getElementById('bind-msg').textContent, saved: JSON.parse(localStorage.getItem('sunsetcity.v1')).binds }));
    check('a new button for Fire is taken and shown', fb.fire === 'R1', JSON.stringify(fb));
    check('the action that had it loses it, and it says so', fb.kick === '—' && /Kick/.test(fb.msg), JSON.stringify(fb));
    check('and it is saved', fb.saved && fb.saved.fire && fb.saved.fire.pad[0] === 5 && fb.saved.kick && fb.saved.kick.pad.length === 0, JSON.stringify(fb.saved));
    // a key too: Reload on H (Esc cancels a change first)
    await page.evaluate(() => document.querySelector('[data-bind="reload"][data-kind="key"][data-slot="0"]').click());
    await page.keyboard.press('Escape'); await step(page, 2);
    check('Esc cancels a change', await page.evaluate(() => document.querySelector('[data-bind="reload"][data-kind="key"][data-slot="0"]').textContent === 'R' && window.__game.game.state === 'menu'));
    await page.evaluate(() => document.querySelector('[data-bind="reload"][data-kind="key"][data-slot="0"]').click());
    await page.keyboard.press('KeyH'); await step(page, 2);
    check('a key for Reload is taken', await page.evaluate(() => document.querySelector('[data-bind="reload"][data-kind="key"][data-slot="0"]').textContent === 'H'));

    // the same controls after reopening the game (from this browser's storage), on foot
    // (the test set-up writes fresh settings into storage on every load: carry the controls over, the way they stay in a real browser)
    await page.evaluate(() => sessionStorage.setItem('__binds', JSON.stringify(JSON.parse(localStorage.getItem('sunsetcity.v1')).binds)));
    await ctx.addInitScript(() => { const b = sessionStorage.getItem('__binds'); if (b) { const d = JSON.parse(localStorage.getItem('sunsetcity.v1') || '{}'); d.binds = JSON.parse(b); localStorage.setItem('sunsetcity.v1', JSON.stringify(d)); } });
    await page.reload(); await page.waitForSelector('button[data-m="free"]', { state: 'visible', timeout: 240000 });
    await toFoot(page); await step(page, 3);
    await tap(15);       // d-pad right: next gun
    await step(page, 40);
    check('d-pad right draws a gun', (await hud(page)).drawn);
    let m0 = (await hud(page)).mag;
    await page.evaluate(() => window.__press(7, true)); await step(page, 8); await page.evaluate(() => window.__press(7, false)); await step(page, 3);
    check('R2 no longer fires (it was moved to R1)', (await hud(page)).mag === m0);
    await page.evaluate(() => { window.__rumble = []; window.__press(5, true); }); await step(page, 8); await page.evaluate(() => window.__press(5, false)); await step(page, 3);
    check('R1 fires, as chosen, after reopening the game', (await hud(page)).mag < m0);
    check('the controller buzzes with the shot', await page.evaluate(() => (window.__rumble || []).length > 0));
    await page.evaluate(() => window.__press(6, true)); await step(page, 40);
    check('L2 aims', (await hud(page)).aimK > 0.8);
    await page.evaluate(() => window.__press(6, false)); await step(page, 40);
    await page.keyboard.press('KeyH'); await step(page, 3);
    check('H reloads, as chosen', (await hud(page)).reloading);
    await step(page, 200);
    m0 = (await hud(page)).mag; await page.evaluate(() => window.__press(5, true)); await step(page, 8); await page.evaluate(() => window.__press(5, false)); await step(page, 3);
    await tap(1);
    check('Circle reloads', (await hud(page)).reloading);
    await step(page, 200);
    const g0 = (await hud(page)).gren; await tap(4);
    check('L1 throws a grenade', (await hud(page)).gren === g0 - 1);
    const p0 = await hud(page);
    await page.evaluate(() => { window.__pad.axes[1] = -1; }); await step(page, 60); await page.evaluate(() => { window.__pad.axes[1] = 0; });
    const p1 = await hud(page);
    check('left stick walks', Math.hypot(p1.x - p0.x, p1.z - p0.z) > 1.5, `moved ${Math.hypot(p1.x - p0.x, p1.z - p0.z).toFixed(1)} m`);
    const yaw0 = (await hud(page)).yaw; await page.evaluate(() => { window.__pad.axes[2] = 1; }); await step(page, 30); await page.evaluate(() => { window.__pad.axes[2] = 0; });
    check('right stick turns the camera', Math.abs((await hud(page)).yaw - yaw0) > 0.3);
    // Options pauses; in the pause menu the d-pad and Cross work, Circle goes back to the game
    await tap(9);
    check('Options pauses', await page.evaluate(() => window.__game.game.state === 'paused'));
    await tap(13);
    check('the d-pad picks a button on the pause screen', await page.evaluate(() => !!document.activeElement.closest('#pause') && document.activeElement.classList.contains('padfocus')));
    await tap(1);
    check('Circle goes back to the game', await page.evaluate(() => window.__game.game.state === 'free'));
    // Triangle gets in the car (it is beside you)
    await page.evaluate(() => { const g = window.__game, c = g.car; g.arsenal.holster(); g.walker.place(c.x + Math.cos(c.h) * 2.2, c.z - Math.sin(c.h) * 2.2, c.h); }); await step(page, 5);
    await tap(3); await step(page, 300);          // (getting in is a walk up to the door, the door, sitting down: up to 4 s)
    check('Triangle gets in the car', await page.evaluate(() => !window.__game.game.onFoot));
    // driving: R2 throttle (analog), Square nitro
    await page.evaluate(() => { window.__pad.buttons[7].pressed = true; window.__pad.buttons[7].value = 0.5; });
    const r = await page.evaluate(() => window.__game.input.read(1 / 60));
    check('R2 is the throttle, as far as it is pressed', Math.abs(r.gas - 0.5) < 0.01, JSON.stringify(r.gas));
    await page.evaluate(() => window.__press(7, false));
    check('no script errors with the controller', logs.length === 0, logs.slice(0, 3).join(' | '));
    await ctx.close();
  }
  // A PS5 controller in Firefox on Windows (not in the standard layout: Square, Cross, Circle, Triangle come first and the d-pad is one axis)
  {
    const { page, ctx, logs } = await open({ init: padInit('', '054c-0ce6-Wireless Controller') });
    const tap = async i => { await page.evaluate(i => window.__press(i, true), i); await step(page, 3); await page.evaluate(i => window.__press(i, false), i); await step(page, 3); };
    await step(page, 3);
    const dpad = async v => { await page.evaluate(v => { window.__pad.axes[9] = v; }, v); await step(page, 3); await page.evaluate(() => { window.__pad.axes[9] = 1.2857; }); await step(page, 3); };
    for (let n = 0; n < 12; n++) { if (await page.evaluate(() => document.activeElement && document.activeElement.dataset.m === 'controls')) break; await dpad(0.1428); }
    check('Firefox layout: the d-pad (one axis) moves through the menu', await page.evaluate(() => document.activeElement.dataset.m === 'controls'));
    await tap(1);         // (Cross is button 1 in this layout)
    check('Firefox layout: Cross presses the button', await page.evaluate(() => /CONTROLS/.test(document.getElementById('panel').textContent)));
    check('no script errors (Firefox layout)', logs.length === 0, logs.slice(0, 3).join(' | '));
    await ctx.close();
  }
} catch (e) {
  check('suite ran to the end', false, e.stack || String(e));
}
await finish();
