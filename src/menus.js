// Menus: the main menu panels (events, police chase, garage, settings, controls) and the way back to the menu.
// main.js owns the game; it passes what these panels need in C (things that are created later are read through C when used).
import { $, fmtTime } from './util.js';
import { settings, save, resetProgress, chooseQualityForSession } from './store.js';
import { Q, GPU } from './quality.js';
import { EVENTS, buildRoute } from './events.js';
import { setPaint, PAINTS } from './carModel.js';
import { PEOPLE, personKey } from './people.js';
import { TOD_NAME } from './tod.js';
import { SPEC } from './vehicle.js';
import { CAR_BY_ID, MPAINTS, STARTER } from './marque-specs.js';
import { setMarquePaint, specFor, paintsFor } from './marques.js';
import { toText } from './bench.js';
import { ACTIONS, GROUPS, bindOf, setBind, resetBinds, keyName, padName, padStyle } from './binds.js';

export function initMenus(C) {
  const { bench, startBench, game, chaseMusic, car, input, START, quality, startEvent, startChase, setState, resumeFreeRoam, togglePause, toggleFullscreen, startFree, respawnOnRoad, resetCar, medalFor, exitSpot, endChase, applyWeather, applyVolume, applyAids } = C;
  // ---------------------------------------------------------------------------
  // Menus
  // ---------------------------------------------------------------------------
  const panel = $('panel');
  function showPanel(html) { panel.innerHTML = html; panel.classList.remove('hidden'); }
  function hidePanel() { panel.classList.add('hidden'); }

  for (const b of document.querySelectorAll('[data-m]')) b.addEventListener('click', () => {
    document.querySelectorAll('[data-m]').forEach(x => x.classList.toggle('sel', x === b));
    game.garage = false; if (game.state === 'menu' && C.walker) C.walker.show(false);
    input.capture = null;                                                       // (a control left waiting for a key on the CONTROLS screen)
    const m = b.dataset.m;
    if (m === 'free') { hidePanel(); startFree(); }
    else if (m === 'events') eventsPanel();
    else if (m === 'chase') chasePanel();
    else if (m === 'garage') garagePanel();
    else if (m === 'settings') settingsPanel(panel);
    else if (m === 'controls') controlsPanel();
  });

  function eventsPanel() {
    let group = '';
    const html = EVENTS.map((ev, i) => {
      const r = buildRoute(ev), best = settings.bests[ev.id];
      const head = ev.group !== group ? `<h3 style="margin:16px 0 2px;font:800 15px 'Barlow Condensed',sans-serif;letter-spacing:3px;color:var(--accent)">${(group = ev.group).toUpperCase()}</h3>` : '';
      return `${head}<button class="card" data-ev="${i}"><div><div class="t">${ev.name}</div><div class="d">${ev.desc}</div></div>
        <div class="r">${(r.length / 1000).toFixed(1)} km<br>${best != null ? fmtTime(best) : '—'}<span class="medal m-${medalFor(ev.id, r)}"></span></div></button>`;
    }).join('');
    showPanel(`<h2>EVENTS</h2><p class="hint">Drive through every checkpoint gate. Follow the yellow arrow and the blue line on the map. Traffic is on the roads, so watch out.</p>${html}`);
    panel.querySelectorAll('[data-ev]').forEach(b => b.addEventListener('click', () => { hidePanel(); startEvent(EVENTS[+b.dataset.ev]); }));
  }

  // The chase music row: the song's name, and buttons to pick a file from the device or forget it (shown in the chase panel and in the settings).
  function musicRowHtml() {
    return `<div class="row"><label>Your chase song<br><span class="hint" id="cm-state"></span></label><div class="seg"><button id="cm-pick">Choose a song</button><button id="cm-clear">Remove</button></div>
      <input type="file" id="cm-file" accept="audio/*,.mp3,.m4a,.aac,.wav,.ogg,.flac" style="display:none"></div>`;
  }
  function musicRowInit() {
    const state = $('cm-state'); if (!state) return;
    const show = (msg) => {
      state.textContent = msg || (chaseMusic.failed ? 'This browser cannot play that file' : chaseMusic.has ? chaseMusic.name + (chaseMusic.kept ? '' : ' (this session only)') : 'None chosen: pick the song file you own (the James Bond theme, for example)');
      $('cm-clear').style.display = chaseMusic.has ? '' : 'none';
    };
    chaseMusic.onChange = () => show();
    show();
    $('cm-pick').addEventListener('click', () => $('cm-file').click());
    $('cm-file').addEventListener('change', async (e) => {
      const f = e.target.files && e.target.files[0]; e.target.value = ''; if (!f) return;
      show('Loading…'); const err = await chaseMusic.choose(f); show(err || undefined);
      if (!err) C.hud.toast('Chase music set: ' + chaseMusic.name, 2.2);
    });
    $('cm-clear').addEventListener('click', async () => { await chaseMusic.remove(); show(); });
  }
  function chasePanel() {
    const best = settings.chaseBest != null ? `Your fastest escape: <b>${fmtTime(settings.chaseBest)}</b>` : 'You have not got away yet.';
    showPanel(`<h2>POLICE CHASE</h2>
      <p class="hint">The police want you, and there are a lot of them. You are driving a silver 1960s-style grand tourer with a few extras from the workshop. To get away you must stay out of sight for a whole minute: being seen starts the minute again. The longer they see you the hotter it gets: more cruisers, then heavy pursuit trucks. You can even jump out and hide on foot (F; crouch with Z). Get wrecked, or boxed in and stopped, and it is over. ${best}</p>
      <div class="keys">
        <kbd>J / 1</kbd><span>Machine guns (hold; they overheat)</span><kbd>K / 2</kbd><span>Homing missile (locks on ahead)</span>
        <kbd>L / 3</kbd><span>Drop a proximity bomb</span><kbd>O / 4</kbd><span>Oil slick</span>
        <kbd>I / 5</kbd><span>Smoke screen (cops can't see through it)</span><kbd>H / 6</kbd><span>Armour shield</span>
      </div>
      <p class="hint" style="margin-top:12px">On a tablet the gadget buttons appear on the right. Ammo slowly refills. Nitro (NOS) and the handbrake work as always.</p>
      ${musicRowHtml()}
      <p class="hint" style="margin:6px 0 12px">Your song plays during the chase. It stays on this device: the game does not include or upload it.</p>
      <button class="big" id="chase-go">START THE CHASE</button>`);
    musicRowInit();
    $('chase-go').addEventListener('click', () => { hidePanel(); startChase(); });
  }

  function garagePanel() {
    game.garage = true;
    // Which of your cars you drive: the Vento, and any you have bought at the dealership (dealer.js).
    const mine = settings.myCar && CAR_BY_ID[settings.myCar] && settings.garage && settings.garage[settings.myCar] ? settings.myCar : STARTER;
    const owned = [STARTER, ...Object.keys(settings.garage || {}).filter(k => CAR_BY_ID[k])];
    const cars = owned.length > 1 ? `<div class="swatches">${owned.map(k => `<button class="sw ${k === mine ? 'on' : ''}" data-car="${k}">${k === STARTER ? 'VENTO SV' : CAR_BY_ID[k].make + ' ' + CAR_BY_ID[k].model}</button>`).join('')}</div>` : '';
    const M = mine !== STARTER ? CAR_BY_ID[mine] : null, S = M ? specFor(mine) : SPEC;
    const sw = M ? paintsFor(mine).map(k => { const p = MPAINTS[k]; return `<button class="sw ${settings.garage[mine].paint === k ? 'on' : ''}" data-mp="${k}"><i style="background:#${p.color.toString(16).padStart(6, '0')}"></i>${p.name}</button>`; }).join('')
      : Object.entries(PAINTS).map(([k, p]) => `<button class="sw ${settings.color === k ? 'on' : ''}" data-c="${k}"><i style="background:#${p.color.toString(16).padStart(6, '0')}"></i>${p.name}</button>`).join('');
    const about = M ? `<p class="hint">${M.type}: ${M.engine}, ${M.hp.toLocaleString('en')} horsepower. ${M.blurb} Bought at Sunset Motors (a made-up make and model, like the city).</p>`
      : `<p class="hint">A mid-engined, all-wheel-drive supercar with a six-speed gearbox. Its body is a 3D model of a real V8 sports coupe (credited in the README); the engine, grip and handling are the game's own, so these numbers are the game's.${owned.length > 1 ? '' : ' More cars are for sale at Sunset Motors, the showroom on the boulevard by where you start.'}</p>`;
    showPanel(`${owned.length > 1 ? '<h2>YOUR CARS</h2>' + cars : ''}<h2>${M ? M.make + ' ' + M.model : 'VENTO SV'}</h2>${about}
      <div class="spec"><div><b>${S.mass.toLocaleString('en')} kg</b>weight</div><div><b>${S.Tmax} Nm</b>peak torque</div><div><b>${M ? M.drive : 'AWD'}</b>drive</div><div><b>${S.redline.toLocaleString('en')} rpm</b>red line</div></div>
      <div class="swatches">${sw}</div>
      <h2 style="margin-top:20px">YOUR CHARACTER</h2><p class="hint">Who you play: fourteen people. What you buy to wear (caps, glasses, jewellery) goes on whoever you choose. Press F beside the car to get in or out.</p><p><button class="mbtn" data-wardrobe="1">CHANGE CLOTHES</button></p>
      <div class="swatches">${Object.entries(PEOPLE).map(([k, o]) => `<button class="sw ${personKey(settings.outfit) === k ? 'on' : ''}" data-o="${k}"><i style="background:linear-gradient(180deg,#${o.sw[0].toString(16).padStart(6, '0')} 0 55%,#${o.sw[1].toString(16).padStart(6, '0')} 55% 100%)"></i>${o.name}</button>`).join('')}</div>`);
    panel.querySelectorAll('[data-car]').forEach(b => b.addEventListener('click', () => { const k = b.dataset.car; C.chooseCar(k, k === STARTER ? null : settings.garage[k].paint); garagePanel(); }));
    panel.querySelectorAll('[data-mp]').forEach(b => b.addEventListener('click', () => {
      settings.garage[mine].paint = b.dataset.mp; save(); setMarquePaint(C.heroMesh, b.dataset.mp);
      panel.querySelectorAll('[data-mp]').forEach(x => x.classList.toggle('on', x === b));
    }));
    panel.querySelectorAll('[data-c]').forEach(b => b.addEventListener('click', () => {
      settings.color = b.dataset.c; save(); setPaint(C.heroMesh, settings.color);
      panel.querySelectorAll('[data-c]').forEach(x => x.classList.toggle('on', x === b));
    }));
    panel.querySelectorAll('[data-wardrobe]').forEach(b => b.addEventListener('click', () => C.wardrobe()));
    panel.querySelectorAll('[data-o]').forEach(b => b.addEventListener('click', () => {
      settings.outfit = b.dataset.o; save(); C.setOutfitAll(settings.outfit);
      panel.querySelectorAll('[data-o]').forEach(x => x.classList.toggle('on', x === b));
    }));
    // The character stands beside the car while you choose.
    const hx = Math.cos(car.h), hz = -Math.sin(car.h);
    C.walker.place(car.x + 1.45, car.z + 3.1, 1.15);             // (in front of the car as the Garage camera sees it, a little to the left, looking at the camera)
  }

  const SETTINGS = [
    { key: 'tod', label: 'Time of day', opts: [['golden', 'Golden hour'], ['day', 'Midday'], ['sunset', 'Sunset'], ['night', 'Night']], reload: true },
    { key: 'quality', label: 'Graphics', opts: [['auto', 'Auto'], ['ultra', 'Ultra'], ['high', 'High'], ['medium', 'Medium'], ['low', 'Low']], reload: true },
    { key: 'renderScale', label: 'Render scale', opts: [[0.75, '75%'], [1, '100%'], [1.25, '125%'], [1.5, '150%']], reload: true },
    { key: 'rt2', label: 'Ray tracing (reflections, bounced light)', opts: [['auto', 'Auto'], ['full', 'Full'], ['refl', 'Reflections'], ['off', 'Off']], reload: true },
    { key: 'fpsTarget', label: 'Frame rate target<br><span class="hint">Above 60 the game lowers the resolution and effects to get there; capped at your screen\'s refresh rate</span>', opts: [[60, '60'], [120, '120'], [144, '144'], [200, '200'], [240, '240']] },
    { key: 'fps', label: 'FPS counter', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'units', label: 'Speed', opts: [['kmh', 'km/h'], ['mph', 'mph']] },
    { key: 'handling', label: 'Driving', opts: [['arcade', 'Easy (arcade)'], ['sim', 'Realistic']] },
    { key: 'auto', label: 'Gearbox', opts: [[true, 'Automatic'], [false, 'Manual']] },
    { key: 'abs', label: 'ABS', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'tcs', label: 'Traction control', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'esp', label: 'Stability control', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'steerAssist', label: 'Steering assist', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'sens', label: 'Wheel / stick sensitivity', opts: [[0.6, '60%'], [0.8, '80%'], [1, '100%'], [1.25, '125%'], [1.5, '150%']] },
    { key: 'traffic', label: 'Traffic', opts: [['off', 'Off'], ['light', 'Light'], ['normal', 'Normal'], ['heavy', 'Heavy']] },
    { key: 'touchSteer', label: 'Touch steering', opts: [['buttons', 'Buttons'], ['tilt', 'Tilt']] },
    { key: 'rumble', label: 'Controller vibration', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'rain', label: 'Rain', opts: [[false, 'Off'], [true, 'On']] },
    { key: 'streets', label: 'Roads', opts: [['wet', 'Wet (mirror)'], ['dry', 'Dry']] },
    { key: 'motion', label: 'Motion blur', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'crowd', label: 'People on the streets', opts: [[0, 'None'], [0.5, 'Few'], [1, 'Normal']] },
    { key: 'sound', label: 'Sound', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'music', label: 'Chase music', opts: [[true, 'On'], [false, 'Off']] },
    { key: 'volume', label: 'Volume', opts: [[0.3, '30%'], [0.55, '55%'], [0.8, '80%'], [1, '100%']] },
  ];
  function settingsPanel(el) {
    const cur = k => (k === 'quality' ? (['ultra', 'high', 'medium', 'low'].includes(settings.quality) ? settings.quality : 'auto') : k === 'tod' ? TOD_NAME : k === 'renderScale' ? Q.renderScale : k === 'rt2' ? (settings.rt2 || 'auto') : settings[k]);
    const rows = SETTINGS.map(s => `<div class="row"><label>${s.label}</label><div class="seg">${s.opts.map(([v, t]) =>
      `<button data-s="${s.key}" data-v='${JSON.stringify(v)}' class="${cur(s.key) === v ? 'on' : ''}">${t}</button>`).join('')}</div></div>`).join('');
    const w = settings.wheel || {};
    el.innerHTML = `<h2>SETTINGS</h2>${rows}
      <div class="row"><label>Steering wheel & pedals<br><span class="hint" id="wheel-state">${w.gas ? 'Set up' : 'Not set up'}</span></label><div class="seg"><button id="wheel-setup">Set up</button><button id="wheel-clear">Clear</button></div></div>
      ${musicRowHtml()}
      <div class="row"><label>Performance test<br><span class="hint">A drive of about a minute through the busiest places; shows the frame rate and any stutter, place by place${settings.benchLast ? '. Last time: ' + settings.benchLast.fps + ' fps (' + settings.benchLast.quality + ')' : ''}.</span></label><div class="seg"><button id="bench-run">Run</button>${settings.benchLast ? '<button id="bench-last">Last result</button>' : ''}</div></div>
      <p class="hint" style="margin:10px 0 0">Graphics: ${quality}, ${GPU.renderer || 'unknown graphics chip'}, multisampling ${Q.msaa}×, ray tracing ${Q.rtMode}${Q.gi ? '' : ' (no bounced light)'}${Q.ssr ? '' : ' (no reflections)'}. If you see coloured speckle, try Ray tracing: Off.</p>
      <div class="row"><label>Fullscreen <span class="hint">(Shift+F)</span></label><div class="seg"><button id="fs-toggle">Toggle</button></div></div>
      <div class="row"><label>Start again from scratch<br><span class="hint" id="reset-hint">Back to $4,200 and nothing else: your cars, houses, clothes, gym, story, record and best times all go. Your settings stay.</span></label><div class="seg"><button id="reset-game">Reset game</button></div></div>`;
    el.classList.remove('hidden');
    musicRowInit();
    el.querySelectorAll('[data-s]').forEach(b => b.addEventListener('click', async () => {
      const key = b.dataset.s, v = JSON.parse(b.dataset.v), spec = SETTINGS.find(s => s.key === key);
      if (key === 'touchSteer' && v === 'tilt') { const ok = await input.enableTilt(); if (!ok) { C.hud.toast('Tilt is not available', 2); return; } }
      settings[key] = v; save(); if (key === 'quality') chooseQualityForSession(v);
      el.querySelectorAll(`[data-s="${key}"]`).forEach(x => x.classList.toggle('on', x === b));
      if (spec.reload) { location.reload(); return; }
      applyAids(); applyVolume(); applyWeather(); if (key === 'crowd') C.peds.setCount(C.crowdCount()); $('fps').classList.toggle('hidden', !settings.fps);
      if (key === 'traffic') C.traffic.setDensity(settings.traffic, car);
      document.body.classList.toggle('tilt', settings.touchSteer === 'tilt');
    }));
    $('fs-toggle').addEventListener('click', toggleFullscreen);
    // (two presses: the first asks, the second, within six seconds, does it; then the game starts again)
    let armed = 0;
    $('reset-game').addEventListener('click', () => {
      const b = $('reset-game');
      if (Date.now() - armed > 6000) { armed = Date.now(); b.textContent = 'Press again to reset'; b.classList.add('on'); $('reset-hint').textContent = 'Are you sure? Everything you have done and own will be gone. Press again to reset.'; setTimeout(() => { if (Date.now() - armed >= 6000 && $('reset-game')) { $('reset-game').textContent = 'Reset game'; $('reset-game').classList.remove('on'); } }, 6100); return; }
      resetProgress(); b.textContent = 'Starting again…'; setTimeout(() => location.reload(), 150);
    });
    $('bench-run').addEventListener('click', () => startBench());
    if ($('bench-last')) $('bench-last').addEventListener('click', () => { el.classList.add('hidden'); showPanel(`<h2>LAST PERFORMANCE TEST</h2>${benchPres(settings.benchLast.text)}`); });
    $('wheel-clear').addEventListener('click', () => { settings.wheel = null; save(); $('wheel-state').textContent = 'Not set up'; });
    $('wheel-setup').addEventListener('click', () => wheelSetup());
  }
  // The performance test's result: the numbers, the same as text that can be copied.
  const esc = t => t.replace(/&/g, '&amp;').replace(/</g, '&lt;');
  // The numbers as text in two blocks: the header lines (they wrap) and the table (it scrolls sideways if the screen is narrow).
  const benchPres = text => { const [head, ...rest] = text.split('\n\n'); return `<pre id="bench-text" style="white-space:pre-wrap;word-break:break-word;font:600 12px/1.5 Barlow,sans-serif;background:rgba(0,0,0,.35);padding:10px 12px 0;border-radius:8px 8px 0 0;margin:0;user-select:text;-webkit-user-select:text">${esc(head)}</pre><pre style="white-space:pre;overflow-x:auto;font:600 11.5px/1.5 ui-monospace,Menlo,Consolas,monospace;background:rgba(0,0,0,.35);padding:8px 12px 10px;border-radius:0 0 8px 8px;margin:0 0 12px;user-select:text;-webkit-user-select:text">${esc(rest.join('\n\n'))}</pre>`; };
  function benchPanel(r) {
    const text = toText(r), tint = r.all.fps >= 55 && r.all.low >= 40 ? '#7be08a' : r.all.fps >= 40 && r.all.low >= 25 ? '#ffd166' : '#ff8a6a';
    showPanel(`<h2>PERFORMANCE TEST</h2>
      <p class="hint" style="font-size:20px;color:${tint};margin:6px 0 2px"><b>${Math.round(r.all.fps)} fps</b> on average, ${Math.round(r.all.low)} fps in the slowest 1% of frames</p>
      <p class="hint" style="margin:0 0 10px">${r.verdict} Worst frame ${Math.round(r.all.worst)} ms; ${r.all.hitches} frames took over 50 ms. ${r.easeGpu || r.easeCpu ? 'The game eased some effects by itself while it ran. ' : ''}Resolution scale ${r.res0.toFixed(2)} → ${r.res1.toFixed(2)}.</p>
      ${benchPres(text)}
      <div class="row"><label>Send me these numbers<br><span class="hint" id="bench-copied">Copy them, then paste them into the chat.</span></label><div class="seg"><button id="bench-copy">Copy</button><button id="bench-again">Run again</button></div></div>`);
    $('bench-copy').addEventListener('click', async () => {
      let ok = false;
      try { await navigator.clipboard.writeText(text); ok = true; } catch (e) { /* not allowed here */ }
      if (!ok) { const sel = getSelection(), rg = document.createRange(); rg.setStartBefore($('bench-text')); rg.setEndAfter($('bench-text').nextElementSibling); sel.removeAllRanges(); sel.addRange(rg); try { ok = document.execCommand('copy'); } catch (e) { /* no */ } }
      $('bench-copied').textContent = ok ? 'Copied.' : 'Could not copy: touch and hold the numbers above to select and copy them.';
    });
    $('bench-again').addEventListener('click', () => startBench());
  }
  bench.onDone = r => { settings.benchLast = { when: r.when, fps: Math.round(r.all.fps), low: Math.round(r.all.low), quality, text: toText(r) }; save(); toMenu(); benchPanel(r); };
  function wheelSetup() {
    const steps = [['steer', 'Turn the wheel to the RIGHT'], ['gas', 'Press the THROTTLE pedal'], ['brake', 'Press the BRAKE pedal'], ['shiftUp', 'Pull the UPSHIFT paddle'], ['shiftDown', 'Pull the DOWNSHIFT paddle'], ['hand', 'Press a button for the HANDBRAKE'], ['nitro', 'Press a button for NITRO']];
    let i = 0;
    const label = $('wheel-state');
    const next = () => {
      if (i >= steps.length) { label.textContent = 'Set up'; C.hud.toast('Wheel set up', 1.5); return; }
      const [k, text] = steps[i];
      label.innerHTML = `${text}… <a href="#" id="wheel-skip" style="color:#ffb27a">skip</a>`;
      $('wheel-skip').onclick = e => { e.preventDefault(); input.learn = null; i++; next(); };
      // Let go of everything first, then learn.
      setTimeout(() => input.startLearn(k, () => { i++; setTimeout(next, 400); }), 350);
    };
    next();
  }
  // CONTROLS: every action with its two keys and its controller button. Click one (or pick it with the controller and press Cross), then press the new
  // key or button: Esc cancels, Backspace clears it. Saved at once (in this browser).
  function controlsPanel(msg = '') {
    const style = padStyle();
    const slot = (id, kind, i, code) => `<button class="bind${code == null ? ' none' : ''}" data-bind="${id}" data-kind="${kind}" data-slot="${i}">${code == null ? '—' : kind === 'pad' ? padName(code, style) : keyName(code)}</button>`;
    const rows = ctx => ACTIONS.filter(a => a.ctx === ctx).map(a => { const b = bindOf(a.id); return `<div class="brow"><span>${a.name}</span>${slot(a.id, 'key', 0, b.keys[0])}${slot(a.id, 'key', 1, b.keys[1])}${slot(a.id, 'pad', 0, b.pad[0])}</div>`; }).join('');
    showPanel(`<h2>CONTROLS</h2>
    <p class="hint">Click a key or button, then press the new one (<b>Esc</b> cancels, <b>Backspace</b> clears it). With a controller: pick it with the d-pad, press ${style === 'xbox' ? 'A' : '✕'}, then press the new button. Saved straight away.</p>
    <p class="hint" id="bind-msg" style="color:#ffb27a;min-height:1em">${msg}</p>
    <div class="bhead"><span></span><b>KEY</b><b>KEY 2</b><b>${style === 'xbox' ? 'CONTROLLER' : 'PS5 CONTROLLER'}</b></div>
    ${GROUPS.map(([ctx, title]) => `<h3 class="bgroup">${title}</h3>${rows(ctx)}`).join('')}
    <div class="row" style="margin-top:14px"><label>Back to how they came<br><span class="hint">Every key and button goes back to the default.</span></label><div class="seg"><button id="bind-reset">Reset controls</button></div></div>
    <p class="hint" style="margin-top:12px"><b>Always:</b> the left stick steers and walks, the right stick turns the camera (in the car it looks around). The mouse looks and aims on foot (left button fires, right aims), <kbd>1</kbd>–<kbd>8</kbd> choose a gun on foot, <kbd>Shift+F</kbd> fullscreen. A PS5 controller works in Chrome, Edge, Firefox and Safari: plug it in with a USB cable or pair it over Bluetooth, then press any button.</p>
    <p class="hint"><b>Steering wheel:</b> plug it in, press a pedal, then go to Settings → Set up, and follow the prompts (turn right, throttle, brake, paddles). Turn the steering assist off for the purest feel.</p>
    <p class="hint"><b>Touch:</b> ◀ ▶ steer (or tilt, in Settings), GAS and BRAKE on the right, DRIFT and NOS above them. On foot: drag on the left half of the screen to walk, drag on the right half to look, and use JUMP, RUN, CROUCH and GET IN / GET OUT. FIRE (it draws a gun if you have none out), AIM, GUN (next gun), RELOAD and NADE are beside them.</p>`);
    panel.querySelectorAll('[data-bind]').forEach(b => b.addEventListener('click', () => {
      if (input.capture) return;
      const { bind: id, kind } = b.dataset, i = +b.dataset.slot;
      panel.querySelectorAll('.bind.wait').forEach(x => x.classList.remove('wait'));
      b.classList.add('wait'); b.textContent = kind === 'pad' ? 'press a button…' : 'press a key…';
      input.captureNext(kind, r => {
        let note = '';
        if (r !== 'cancel') {
          const code = r === 'clear' ? null : kind === 'pad' ? r.pad : r.key;
          const took = setBind(id, kind, i, code);
          if (took.length) note = `${kind === 'pad' ? padName(code, style) : keyName(code)} was taken from: ${took.join(', ')}`;
        }
        controlsPanel(note);
        const again = panel.querySelector(`[data-bind="${id}"][data-kind="${kind}"][data-slot="${i}"]`);
        if (again && input.lastDevice === 'pad') { again.classList.add('padfocus'); again.focus({ preventScroll: true }); }
      });
    }));
    $('bind-reset').addEventListener('click', () => { resetBinds(); controlsPanel('Controls reset to the defaults.'); });
  }

  document.querySelectorAll('[data-p]').forEach(b => b.addEventListener('click', () => {
    const p = b.dataset.p;
    if (p === 'resume') togglePause();
    else if (p === 'restart') { $('pause-panel').classList.add('hidden'); if (game.route) startEvent(game.route.ev); else if (game.wanted) resumeFreeRoam(); else if (game.chaseOn) startChase(); else if (game.onFoot) { const sp = exitSpot(); C.walker.place(sp.x, sp.z, car.h); C.footCam.reset(car.h); setState('free'); } else { respawnOnRoad(); setState('free'); } }
    else if (p === 'settings') settingsPanel($('pause-panel'));
    else if (p === 'quit') { $('pause-panel').classList.add('hidden'); toMenu(); }
  }));
  document.querySelectorAll('[data-f]').forEach(b => b.addEventListener('click', () => {
    const f = b.dataset.f, i = EVENTS.indexOf(game.route.ev);
    if (f === 'retry') startEvent(game.route.ev);
    else if (f === 'next') startEvent(EVENTS[(i + 1) % EVENTS.length]);
    else toMenu();
  }));
  document.querySelectorAll('[data-ce]').forEach(b => b.addEventListener('click', () => { if (b.dataset.ce === 'retry') { if (game.wanted) resumeFreeRoam(); else startChase(); } else toMenu(); }));
  function toMenu() {
    if (game.craft && C.leaveCraft) C.leaveCraft(true);                          // (off a boat or out of the helicopter first: rides.js)
    bench.stop(); endChase(); if (C.swapCar) C.swapCar('hero'); game.route = null; C.gates.clear(); game.onFoot = false; if (C.walker) C.walker.show(false); if (C.arsenal) C.arsenal.clear();
    resetCar(START.x, START.z, START.h);
    setState('menu'); hidePanel();
    document.querySelectorAll('[data-m]').forEach(x => x.classList.remove('sel'));
  }

  return { toMenu, showPanel, hidePanel };
}
