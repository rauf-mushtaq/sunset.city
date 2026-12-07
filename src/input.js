// Controls: keyboard, gamepads, steering wheels with pedals (with a set-up step
// that learns which axis is which), on-screen touch controls and tilt steering.
import { clamp } from './util.js';
import { settings, save } from './store.js';
import { ACTIONS, bindOf, PS_RE } from './binds.js';
import * as nav from './padnav.js';

// A controller as a standard one. Chrome, Edge and Safari give a PS5 or PS4 controller in the standard layout already; Firefox on Windows does not
// (Square, Cross, Circle, Triangle come first and the d-pad is one axis), so that one is put into the standard layout here.
function standardPad(p) {
  if (p.mapping === 'standard' || !PS_RE.test(p.id) || p.buttons.length < 14) return p;
  const B = p.buttons, A = p.axes, off = { pressed: false, value: 0 }, on = { pressed: true, value: 1 };
  const trig = (btn, ax) => { const v = A[ax] != null ? (A[ax] + 1) / 2 : 0; return btn && btn.pressed ? { pressed: true, value: Math.max(v, 0.99) } : { pressed: v > 0.5, value: v > 0.04 ? v : 0 }; };
  const hat = A[9], d = hat != null && hat >= -1.05 && hat <= 1.05 ? Math.round((hat + 1) * 3.5) % 8 : -1;   // 0 up, 2 right, 4 down, 6 left (and between)
  const dir = (...w) => (w.includes(d) ? on : off);
  return { index: p.index, id: p.id, mapping: 'standard', vibrationActuator: p.vibrationActuator,
    axes: [A[0] || 0, A[1] || 0, A[2] || 0, A[5] || 0],
    buttons: [B[1], B[2], B[0], B[3], B[4], B[5], trig(B[6], 3), trig(B[7], 4), B[8], B[9], B[10], B[11], dir(7, 0, 1), dir(3, 4, 5), dir(5, 6, 7), dir(1, 2, 3), B[12] || off, B[13] || off].map(b => b || off) };
}

const WHEEL_RE = /wheel|racing|g29|g920|g923|g27|g25|t300|t150|t248|t128|tmx|t500|t-gt|thrustmaster|fanatec|moza|simagic|driving force|dfgt/i;

export class Input {
  constructor() {
    this.keys = new Set();
    this.touch = { left: false, right: false, gas: false, brake: false, hand: false, nitro: false, fire: false, missile: false, bomb: false, oil: false, smoke: false, shield: false, jump: false, sprint: false, crouch: false, afire: false };
    this.mouse = { left: false, right: false };       // the mouse buttons (on foot: left fires, right aims)
    this.stick = { x: 0, y: 0 };            // the on-screen walking stick (-1..1)
    this.orbit = { dyaw: 0, dpitch: 0 };    // camera turning since the last read, for the camera on foot
    this.footMode = false; this.footZoom = 1;
    this.handlers = {};
    this.padPrev = {};
    this.tilt = { on: false, angle: 0, flip: 1, zero: 0 };
    this.learn = null;
    this.lastDevice = 'keyboard';
    this.wheelSeen = false;
    // Mouse: drag (either button) on the game to look around the car, wheel to zoom.
    this.look = { yaw: 0, pitch: 0, zoom: 1, idle: 0 }; this.dragging = false; this.dragButton = 0;
    // The mouse or trackpad without pointer lock (iPadOS has none, and on a PC it is the state before the first click): on foot with a gun in
    // hand the cursor IS the crosshair, the left button fires, the right button aims, the cursor at the edge of the screen turns the camera, and
    // a two-finger swipe (or the keys J / L) turns it too. With the pointer captured (a click on the game, on a PC) it is the usual mouse look.
    this.cursor = { x: 0, y: 0, inside: false, t: -9 }; this.weaponDrawn = false; this.mouseSeen = false;
    addEventListener('pointermove', e => { if (e.pointerType === 'mouse' || e.pointerType === 'pen') { this.cursor.x = e.clientX / innerWidth * 2 - 1; this.cursor.y = -(e.clientY / innerHeight * 2 - 1); this.cursor.inside = true; this.cursor.t = performance.now(); this.mouseSeen = true; } }, { passive: true });
    document.addEventListener('mouseleave', () => { this.cursor.inside = false; });
    document.addEventListener('mouseenter', () => { this.cursor.inside = true; });
    const onGame = t => !!t && (t.id === 'c' || t.id === 'touch');          // (the touch layer lies over the game; a mouse over it still means the game)
    addEventListener('mousedown', e => { if (onGame(e.target)) { this.dragging = true; this.dragButton = e.button; this.lastDevice = 'keyboard'; this.mouseSeen = true; if (e.button === 0) this.mouse.left = true; if (e.button === 2) this.mouse.right = true; } });
    addEventListener('mouseup', e => { this.dragging = false; if (e.button === 0) this.mouse.left = false; if (e.button === 2) this.mouse.right = false; });
    addEventListener('mousemove', e => {
      const locked = !!document.pointerLockElement;
      // (left button turns the camera too, unless it is firing a gun)
      const turns = locked || (this.dragging && (this.dragButton !== 0 || !this.weaponDrawn) && !(this.dragButton === 2 && this.weaponDrawn));
      if (this.footMode && turns) { this.orbit.dyaw += e.movementX * 0.0045; this.orbit.dpitch += e.movementY * 0.0035; }
      if (!this.dragging) return;
      this.look.yaw = Math.max(-3.2, Math.min(3.2, this.look.yaw - e.movementX * 0.006));
      this.look.pitch = Math.max(-0.4, Math.min(1.1, this.look.pitch + e.movementY * 0.004)); this.look.idle = 0;
    });
    addEventListener('wheel', e => { if (this.footMode && onGame(e.target) && Math.abs(e.deltaX) > Math.abs(e.deltaY)) { this.orbit.dyaw += e.deltaX * 0.004; return; }   // (a two-finger swipe sideways turns the camera)
      if (onGame(e.target)) this.footZoom = Math.max(0.55, Math.min(2.2, this.footZoom * Math.exp(e.deltaY * 0.001))); if (onGame(e.target)) this.look.zoom = Math.max(0.6, Math.min(1.9, this.look.zoom * Math.exp(e.deltaY * 0.001))); }, { passive: true });
    addEventListener('contextmenu', e => { if (onGame(e.target)) e.preventDefault(); });
    addEventListener('keydown', e => {
      if (this.capture) { e.preventDefault(); e.stopImmediatePropagation(); if (!e.repeat) this.captured(e.code === 'Escape' ? 'cancel' : e.code === 'Backspace' || e.code === 'Delete' ? 'clear' : { key: e.code }); return; }
      if (e.target && /input|textarea/i.test(e.target.tagName) && !/range|checkbox|radio/i.test(e.target.type || '')) return;
      if (!this.keys.has(e.code)) this.edgeKey(e.code, e);
      this.keys.add(e.code); this.lastDevice = 'keyboard';
      if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space', 'Tab'].includes(e.code)) e.preventDefault();
      this.emit('any');
    });
    addEventListener('keyup', e => this.keys.delete(e.code));
    addEventListener('blur', () => { this.keys.clear(); this.mouse.left = this.mouse.right = false; });
    this.capture = null; this.padNow = []; this.navRep = { dir: null, t: 0 }; this.isUi = () => false; this.lookBehind = false; this.padLookT = 0;
  }
  on(name, fn) { (this.handlers[name] ||= []).push(fn); }
  emit(name, ...a) { for (const f of this.handlers[name] || []) f(...a); }
  // An action works in the car, on foot or anywhere (see binds.js).
  active(a) { return a.ctx === 'any' || (a.ctx === 'foot') === !!this.footMode; }
  fireAction(a) {
    if (a.ev === 'holster') this.emit('weapon', 0); else this.emit(a.ev);
  }
  edgeKey(code, e) {
    if (code === 'KeyF' && e && e.shiftKey) { this.emit('fullscreen'); return; }       // (Shift+F: fullscreen, always)
    if (code === 'Enter') this.emit('confirm');
    let used = false;
    for (const a of ACTIONS) if (this.active(a) && bindOf(a.id).keys.includes(code)) { used = true; if (a.ev) this.fireAction(a); }
    // On foot 1 to 8 choose a gun (6 to 8: the ones bought at a gun shop), unless you gave the key to something else; in the car 1 to 6 are the chase gadgets.
    if (!used && this.footMode && /^Digit[1-8]$/.test(code)) this.emit('weapon', +code.slice(5));
  }
  // Is the action held now: by a key (src 'key'), a controller button (src 'pad') or either?
  held(id, src) {
    const b = bindOf(id);
    if (src !== 'pad' && b.keys.some(k => this.keys.has(k))) return true;
    if (src !== 'key') for (const p of this.padNow) if (b.pad.some(i => p.buttons[i] && p.buttons[i].pressed)) return true;
    return false;
  }
  padValue(p, id) { let v = 0; for (const i of bindOf(id).pad) { const B = p.buttons[i]; if (B) v = Math.max(v, B.value || (B.pressed ? 1 : 0)); } return v; }
  // Changing a control (CONTROLS): the next key or controller button pressed is the new one; Esc (or the PS / Guide button) cancels, Backspace clears.
  captureNext(kind, done) { this.capture = { kind, done, t0: performance.now() }; }
  captured(r) {
    const C = this.capture; if (!C) return;
    if (r && r.key && C.kind === 'pad') return;                 // (waiting for a button: a key does nothing but Esc / Backspace)
    if (r && r.pad != null && C.kind !== 'pad') return;
    this.capture = null; C.done(r);
  }
  // A short buzz in the controller's handles (Settings: Controller vibration). strong / weak 0..1.
  rumble(strong, weak = strong, ms = 120) {
    if (settings.rumble === false || this.lastDevice !== 'pad') return;
    for (const p of this.pads()) { const v = p.vibrationActuator; if (v && v.playEffect) { try { const r = v.playEffect('dual-rumble', { duration: ms, strongMagnitude: clamp(strong, 0, 1), weakMagnitude: clamp(weak, 0, 1) }); if (r && r.catch) r.catch(() => {}); } catch (e) { /* not supported */ } } }
  }

  // --- Touch ----------------------------------------------------------------
  bindTouch(el) {
    const pointers = new Map();
    const refresh = () => {
      const held = new Set();
      for (const [, p] of pointers) {
        const t = document.elementFromPoint(p.x, p.y), b = t && t.closest && t.closest('[data-k]');
        if (b && el.contains(b)) held.add(b.dataset.k);
      }
      for (const b of el.querySelectorAll('[data-k]')) { const k = b.dataset.k; this.touch[k] = held.has(k); b.classList.toggle('on', held.has(k)); }
    };
    // On foot: a touch on the left half makes a floating walking stick (shown by #t-stick), a touch on the right half turns the camera.
    const stickEl = el.querySelector('#t-stick'), knob = el.querySelector('#t-knob'); let stickId = null, stickC = null, lookId = null, lookLast = null;
    const moveStick = (x, y) => {
      const dx = x - stickC.x, dy = y - stickC.y, r = 56, d = Math.hypot(dx, dy), k = d > r ? r / d : 1;
      this.stick.x = clamp(dx * k / r, -1, 1); this.stick.y = clamp(-dy * k / r, -1, 1);
      if (knob) knob.style.transform = `translate(${dx * k}px, ${dy * k}px)`;
    };
    const endStick = () => { stickId = null; this.stick.x = this.stick.y = 0; if (stickEl) stickEl.classList.remove('on'); if (knob) knob.style.transform = ''; };
    el.addEventListener('pointerdown', e => {
      const tap = e.target.closest('[data-tap]');
      if (tap) { this.emit(tap.dataset.tap); this.emit('any'); return; }
      if (e.pointerType === 'mouse' && !e.target.closest('[data-k]')) return;        // a mouse or trackpad over the touch layer is the mouse (see above), not a finger
      e.preventDefault(); this.lastDevice = 'touch'; this.emit('any');
      try { el.setPointerCapture(e.pointerId); } catch (err) { /* not supported */ }
      const onButton = e.target.closest('[data-k]');
      if (this.footMode && !onButton) {
        if (e.clientX < innerWidth * 0.5 && stickId === null) { stickId = e.pointerId; stickC = { x: e.clientX, y: e.clientY }; if (stickEl) { stickEl.style.left = e.clientX + 'px'; stickEl.style.top = e.clientY + 'px'; stickEl.classList.add('on'); } moveStick(e.clientX, e.clientY); }
        else if (lookId === null) { lookId = e.pointerId; lookLast = { x: e.clientX, y: e.clientY }; }
        return;
      }
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY }); refresh();
    });
    el.addEventListener('pointermove', e => {
      if (e.pointerId === stickId) { e.preventDefault(); moveStick(e.clientX, e.clientY); return; }
      if (e.pointerId === lookId) { e.preventDefault(); this.orbit.dyaw += (e.clientX - lookLast.x) * 0.0055; this.orbit.dpitch += (e.clientY - lookLast.y) * 0.004; lookLast = { x: e.clientX, y: e.clientY }; return; }
      if (!pointers.has(e.pointerId)) return; e.preventDefault(); pointers.set(e.pointerId, { x: e.clientX, y: e.clientY }); refresh();
    });
    for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) el.addEventListener(ev, e => {
      if (e.pointerId === stickId) endStick(); if (e.pointerId === lookId) lookId = null;
      if (pointers.delete(e.pointerId)) refresh();
    });
    this.endStick = endStick;
    el.addEventListener('contextmenu', e => e.preventDefault());
    el.addEventListener('touchstart', e => { if (!e.target.closest('[data-tap]')) e.preventDefault(); }, { passive: false });
    for (const ev of ['gesturestart', 'gesturechange', 'gestureend']) document.addEventListener(ev, e => e.preventDefault(), { passive: false });
  }

  // --- Tilt -------------------------------------------------------------------
  async enableTilt() {
    try {
      if (typeof DeviceMotionEvent !== 'undefined' && DeviceMotionEvent.requestPermission) {
        const r = await DeviceMotionEvent.requestPermission(); if (r !== 'granted') return false;
      }
    } catch (e) { return false; }
    if (!this.tiltBound) {
      this.tiltBound = true;
      addEventListener('devicemotion', e => {
        const g = e.accelerationIncludingGravity; if (!g || g.x == null) return;
        const a = ((screen.orientation && screen.orientation.angle) ?? window.orientation ?? 0) * Math.PI / 180;
        const sx = g.x * Math.cos(a) - g.y * Math.sin(a), sy = g.x * Math.sin(a) + g.y * Math.cos(a);
        // Browsers disagree on the sign; whichever way is "up" while held level wins.
        if (!this.tilt.calibrated) { this.tilt.flip = sy < 0 ? -1 : 1; this.tilt.calibrated = true; }
        this.tilt.angle = Math.atan2(-sx * this.tilt.flip, sy * this.tilt.flip);
      });
    }
    this.tilt.on = true; this.tilt.calibrated = false;
    return true;
  }

  // --- Gamepads and wheels ----------------------------------------------------
  pads() { return navigator.getGamepads ? [...navigator.getGamepads()].filter(Boolean) : []; }
  padEdge(p, b, name) {
    const k = p.index + ':' + b, now = !!(p.buttons[b] && p.buttons[b].pressed);
    if (now && !this.padPrev[k]) this.emit(name);
    this.padPrev[k] = now;
  }
  startLearn(kind, done) {
    const snap = this.pads().map(p => ({ id: p.id, axes: [...p.axes], buttons: p.buttons.map(b => b.pressed) }));
    this.learn = { kind, snap, done, t0: performance.now() };
  }
  pollLearn() {
    const L = this.learn; if (!L) return;
    for (const p of this.pads()) {
      const s = L.snap.find(q => q.id === p.id); if (!s) continue;
      for (let i = 0; i < p.axes.length; i++) {
        const d = p.axes[i] - s.axes[i];
        if (Math.abs(d) > 0.5) {
          const rest = s.axes[i];
          const full = L.kind === 'steer' ? Math.sign(d) : (rest > 0.5 ? -1 : rest < -0.5 ? 1 : Math.sign(d));
          return this.finishLearn({ type: 'axis', index: i, rest, full, id: p.id });
        }
      }
      for (let i = 0; i < p.buttons.length; i++) if (p.buttons[i].pressed && !s.buttons[i]) return this.finishLearn({ type: 'button', index: i, id: p.id });
    }
  }
  finishLearn(m) {
    const L = this.learn; this.learn = null;
    settings.wheel = { ...(settings.wheel || {}), [L.kind]: m }; save();
    L.done(m);
  }
  axisVal(p, m) {
    if (!m) return 0;
    if (m.type === 'button') return p.buttons[m.index] ? p.buttons[m.index].value || (p.buttons[m.index].pressed ? 1 : 0) : 0;
    const v = p.axes[m.index]; if (v == null) return 0;
    return clamp((v - m.rest) / (m.full - m.rest || 1), 0, 1);
  }

  // The controllers this frame (not the wheels), in the standard layout; buttons pressed since the last frame go to the game, to the menus (when
  // one is on screen) or to the CONTROLS screen when it is waiting for a button.
  pollPads(dt) {
    const W = settings.wheel || {}, ui = this.isUi();
    this.padNow = [];
    for (const raw of this.pads()) {
      if (WHEEL_RE.test(raw.id) || (W.gas && W.gas.id === raw.id)) continue;
      const p = standardPad(raw); this.padNow.push(p);
      const prev = this.padPrev[p.index] || [], now = p.buttons.map(b => !!(b && b.pressed));
      this.padPrev[p.index] = now;
      for (let b = 0; b < now.length; b++) {
        if (!now[b] || prev[b]) continue;
        this.lastDevice = 'pad'; this.emit('any');
        if (this.capture) { if (performance.now() - this.capture.t0 > 200) this.captured(b === 16 ? 'cancel' : { pad: b }); continue; }
        const acts = ACTIONS.filter(a => a.ev && bindOf(a.id).pad.includes(b));
        this.emit('padButton', b, ui);
        if (ui) {
          const sys = acts.find(a => a.id === 'pause' || a.id === 'map');
          if (sys) this.fireAction(sys);
          else if (b === 0) nav.press();
          else if (b === 1) nav.back(() => this.emit('back'));
          continue;
        }
        for (const a of acts) if (this.active(a)) this.fireAction(a);
      }
      // the left stick or a held d-pad moves through a menu, repeating while held
      if (ui && !this.capture) {
        const x = p.axes[0] || 0, y = p.axes[1] || 0, bt = i => !!(p.buttons[i] && p.buttons[i].pressed);
        const dir = bt(12) || y < -0.6 ? 'up' : bt(13) || y > 0.6 ? 'down' : bt(14) || x < -0.6 ? 'left' : bt(15) || x > 0.6 ? 'right' : null;
        if (!dir) { if (this.navRep.pad === p.index) this.navRep = { dir: null, t: 0 }; }
        else if (dir !== this.navRep.dir) { this.navMove(dir); this.navRep = { dir, t: -0.35, pad: p.index }; }
        else if ((this.navRep.t += dt) > 0.12) { this.navRep.t = 0; this.navMove(dir); }
      }
    }
    if (!ui && this.wasUi) nav.clearFocus();
    this.wasUi = ui;
  }
  navMove(dir) { nav.focusNext(dir); }

  read(dt) {
    const k = c => this.keys.has(c), K = id => this.held(id, 'key');
    if (!this.dragging) { this.look.idle += dt; if (this.look.idle > 1.2) { const f = Math.exp(-dt * 3); this.look.yaw *= f; this.look.pitch *= f; } }
    this.pollPads(dt);
    const ui = this.isUi();
    let steer = (K('right') || this.touch.right ? 1 : 0) - (K('left') || this.touch.left ? 1 : 0);
    let gas = K('gas') || this.touch.gas ? 1 : 0;
    let brake = K('brake') || this.touch.brake ? 1 : 0;
    let handbrake = K('handbrake') || this.touch.hand;
    let nitro = K('nitro') || this.touch.nitro;
    // The gadgets of the police chase: held states (the chase itself takes the edges).
    const gadgets = {
      fire: K('gFire') || this.touch.fire, missile: K('gMissile') || this.touch.missile, bomb: K('gBomb') || this.touch.bomb,
      oil: K('gOil') || this.touch.oil, smoke: K('gSmoke') || this.touch.smoke, shield: K('gShield') || this.touch.shield,
    };
    let analog = false; const digital = { steer: true, gas: true, brake: true };
    if (this.tilt.on && settings.touchSteer === 'tilt' && this.lastDevice === 'touch') {
      steer = clamp((this.tilt.angle - this.tilt.zero) / 0.45, -1, 1); analog = true; digital.steer = false;
    }
    // On foot: walk with WASD, the arrows, the left stick or the on-screen stick; Shift sprints, Space jumps, Z or Ctrl crouches (or whatever was chosen).
    const foot = {
      mx: (K('wRight') ? 1 : 0) - (K('wLeft') ? 1 : 0), my: (K('fwd') ? 1 : 0) - (K('back') ? 1 : 0),
      sprint: K('sprint') || this.touch.sprint, jump: K('jump') || this.touch.jump, crouch: K('crouch') || this.touch.crouch,
    };
    if (Math.hypot(this.stick.x, this.stick.y) > 0.05) { foot.mx = this.stick.x; foot.my = this.stick.y; }
    const dyaw = this.orbit.dyaw, dpitch = this.orbit.dpitch; this.orbit.dyaw = this.orbit.dpitch = 0; let kyaw = 0, kpitch = 0;
    if (this.footMode) { if (K('lookL')) kyaw -= 1.7 * dt; if (K('lookR')) kyaw += 1.7 * dt; if (K('lookU')) kpitch -= 1.2 * dt; if (K('lookD')) kpitch += 1.2 * dt; }
    foot.dyaw = dyaw - kyaw; foot.dpitch = dpitch + kpitch; foot.zoom = this.footZoom;
    // On foot with a gun: X or the left mouse button fires (the mouse needs the pointer captured, which the first click does); V or the right mouse button aims.
    const locked = !!document.pointerLockElement;
    // Cursor aiming: a mouse in use (moved in the last 6 s, nothing touched since) and the pointer not captured.
    const cursorAim = this.footMode && !locked && this.weaponDrawn && this.mouseSeen && this.lastDevice !== 'touch' && this.lastDevice !== 'pad' && this.cursor.inside && performance.now() - this.cursor.t < 6000;
    if (cursorAim) {                                                        // the cursor near a side of the screen turns the camera that way
      const ex = Math.abs(this.cursor.x), ey = Math.abs(this.cursor.y);
      if (ex > 0.78) foot.dyaw += Math.sign(this.cursor.x) * (ex - 0.78) / 0.22 * 1.9 * dt;
      if (ey > 0.82) foot.dpitch -= Math.sign(this.cursor.y) * (ey - 0.82) / 0.18 * 1.1 * dt;
    }
    const arms = { fire: K('fire') || (this.mouse.left && (locked || cursorAim)) || this.touch.afire, aim: K('aimHold') || (this.mouse.right && (locked || cursorAim)), sprint: foot.sprint, cursor: cursorAim ? this.cursor : null };
    let behind = K('lookBehind');
    this.pollLearn();
    const W = settings.wheel || {};
    for (const p of this.pads()) {
      const isWheel = WHEEL_RE.test(p.id) || (W.gas && W.gas.id === p.id);
      if (isWheel && !this.wheelSeen) { this.wheelSeen = true; this.emit('wheel', p.id); }
      if (this.learn || !isWheel) continue;
      let used = false;
      const sm = W.steer && W.steer.id === p.id ? W.steer : { index: 0, full: 1 };
      const sv = p.axes[sm.index] || 0;
      if (Math.abs(sv) > 0.01) { steer = clamp(sv * (sm.full || 1), -1, 1); analog = true; used = true; digital.steer = false; }
      if (W.gas && W.gas.id === p.id) { const g = this.axisVal(p, W.gas); if (g > 0.03) { gas = Math.max(gas, g); used = true; digital.gas = false; } }
      if (W.brake && W.brake.id === p.id) { const b = this.axisVal(p, W.brake); if (b > 0.03) { brake = Math.max(brake, b); used = true; digital.brake = false; } }
      if (W.shiftUp && W.shiftUp.id === p.id) this.padEdge(p, W.shiftUp.index, 'shiftUp'); else this.padEdge(p, 5, 'shiftUp');
      if (W.shiftDown && W.shiftDown.id === p.id) this.padEdge(p, W.shiftDown.index, 'shiftDown'); else this.padEdge(p, 4, 'shiftDown');
      if (W.hand && W.hand.id === p.id && p.buttons[W.hand.index] && p.buttons[W.hand.index].pressed) handbrake = true;
      if (W.nitro && W.nitro.id === p.id && p.buttons[W.nitro.index] && p.buttons[W.nitro.index].pressed) nitro = true;
      this.padEdge(p, 9, 'pause'); this.padEdge(p, 8, 'camera');
      if (used) { this.lastDevice = 'wheel'; this.emit('any'); }
    }
    // Controllers (a PS5 controller, or any other): the sticks are fixed, the buttons are the ones in CONTROLS.
    if (!this.learn && !ui && !this.capture) for (const p of this.padNow) {
      let used = false;
      const pb = id => bindOf(id).pad.some(i => p.buttons[i] && p.buttons[i].pressed), pv = id => this.padValue(p, id);
      const ax = p.axes[0] || 0;
      if (Math.abs(ax) > 0.12) { steer = clamp((ax - Math.sign(ax) * 0.12) / 0.88, -1, 1); analog = true; used = true; digital.steer = false; }
      if (pb('left')) { steer = -1; used = true; } if (pb('right')) { steer = 1; used = true; }
      const g = pv('gas'), b = pv('brake');
      if (g > 0.04) { gas = Math.max(gas, g); used = true; digital.gas = false; }
      if (b > 0.04) { brake = Math.max(brake, b); used = true; digital.brake = false; }
      if (pb('handbrake')) { handbrake = true; used = true; }
      if (pb('nitro')) { nitro = true; used = true; }
      const dz = v => (Math.abs(v) > 0.16 ? (v - Math.sign(v) * 0.16) / 0.84 : 0), lx = dz(p.axes[0] || 0), ly = dz(p.axes[1] || 0), rx = dz(p.axes[2] || 0), ry = dz(p.axes[3] || 0);
      if (lx || ly) { foot.mx = lx; foot.my = -ly; used = true; }
      if (pb('wRight')) foot.mx = 1; if (pb('wLeft')) foot.mx = -1; if (pb('fwd')) foot.my = 1; if (pb('back')) foot.my = -1;
      foot.dyaw += rx * 2.6 * dt; foot.dpitch += ry * 1.8 * dt;
      if (this.footMode) { if (pb('lookL')) foot.dyaw -= 1.7 * dt; if (pb('lookR')) foot.dyaw += 1.7 * dt; if (pb('lookU')) foot.dpitch -= 1.2 * dt; if (pb('lookD')) foot.dpitch += 1.2 * dt; }
      if (pb('jump')) foot.jump = true; if (pb('crouch')) foot.crouch = true; if (pb('sprint')) { foot.sprint = true; arms.sprint = true; }
      if (this.footMode) { if (pb('fire')) { arms.fire = true; used = true; } if (pb('aimHold')) arms.aim = true; }
      if (pb('gFire')) { gadgets.fire = true; used = true; } if (pb('gMissile')) gadgets.missile = true; if (pb('gBomb')) gadgets.bomb = true;
      if (pb('gOil')) gadgets.oil = true; if (pb('gSmoke')) gadgets.smoke = true; if (pb('gShield')) gadgets.shield = true;
      if (pb('lookBehind')) behind = true;
      // in the car the right stick looks around (let go and the view comes back behind the car)
      if (!this.footMode && (rx || ry)) { this.look.yaw += (clamp(-rx * 3.1, -3.1, 3.1) - this.look.yaw) * Math.min(1, dt * 12); this.look.pitch += (clamp(ry * 0.6, -0.4, 0.9) - this.look.pitch) * Math.min(1, dt * 12); this.look.idle = 0; this.padLookT = 0.4; used = true; }
      else if (!this.footMode && this.padLookT > 0) { this.padLookT -= dt; const f = Math.min(1, dt * 10); this.look.yaw -= this.look.yaw * f; this.look.pitch -= this.look.pitch * f; }
      if (used) { this.lastDevice = 'pad'; this.emit('any'); }
    }
    this.lookBehind = behind;
    return { steer, gas, brake, handbrake, nitro, analog, sens: settings.sens, digital, gadgets, foot, arms, device: this.lastDevice === 'touch' && !(digital.steer === false) ? 'touch' : this.lastDevice };
  }
}
