// The controls you can change (CONTROLS on the main menu): every action, the keys and the controller button that do it, and the names shown for
// them. What you change is kept in settings.binds (this browser's local storage) and only for the actions you changed, so a new action added to the
// game later still gets its default. The sticks are fixed: the left stick steers and walks, the right stick turns the camera.
// Controller buttons are numbered as browsers give them for a standard controller (a PS5 or PS4 controller, an Xbox one and most others):
//   0 Cross / A   1 Circle / B   2 Square / X   3 Triangle / Y   4 L1 / LB   5 R1 / RB   6 L2 / LT   7 R2 / RT
//   8 Create / View   9 Options / Menu   10 L3   11 R3   12-15 d-pad up, down, left, right   16 PS / Guide   17 touchpad
import { settings, save } from './store.js';

// ctx: 'car' (driving, and the boats and the helicopter), 'foot' (walking) or 'any'. A key or button can do one thing in the car and another on foot.
// ev: the event the game hears when it is pressed (held actions are read every frame instead).
export const ACTIONS = [
  // driving
  { id: 'gas', name: 'Throttle', ctx: 'car', keys: ['KeyW', 'ArrowUp'], pad: [7] },
  { id: 'brake', name: 'Brake / reverse', ctx: 'car', keys: ['KeyS', 'ArrowDown'], pad: [6] },
  { id: 'left', name: 'Steer left', ctx: 'car', keys: ['KeyA', 'ArrowLeft'], pad: [] },
  { id: 'right', name: 'Steer right', ctx: 'car', keys: ['KeyD', 'ArrowRight'], pad: [] },
  { id: 'handbrake', name: 'Handbrake (drift)', ctx: 'car', keys: ['Space'], pad: [0] },
  { id: 'nitro', name: 'Nitro', ctx: 'car', keys: ['ShiftLeft', 'ShiftRight'], pad: [2] },
  { id: 'shiftUp', name: 'Gear up (manual)', ctx: 'car', keys: ['KeyE'], pad: [5], ev: 'shiftUp' },
  { id: 'shiftDown', name: 'Gear down (manual)', ctx: 'car', keys: ['KeyQ'], pad: [4], ev: 'shiftDown' },
  { id: 'camera', name: 'Change camera', ctx: 'car', keys: ['KeyC'], pad: [11], ev: 'camera' },
  { id: 'lookBehind', name: 'Look behind', ctx: 'car', keys: ['KeyB'], pad: [] },
  { id: 'reset', name: 'Back on the road', ctx: 'car', keys: ['KeyR'], pad: [8], ev: 'reset' },
  { id: 'gFire', name: 'Chase: car guns', ctx: 'car', keys: ['KeyJ', 'Digit1'], pad: [1] },
  { id: 'gMissile', name: 'Chase: missile', ctx: 'car', keys: ['KeyK', 'Digit2'], pad: [12] },
  { id: 'gBomb', name: 'Chase: bomb', ctx: 'car', keys: ['KeyL', 'Digit3'], pad: [13] },
  { id: 'gOil', name: 'Chase: oil', ctx: 'car', keys: ['KeyO', 'Digit4'], pad: [14] },
  { id: 'gSmoke', name: 'Chase: smoke', ctx: 'car', keys: ['KeyI', 'Digit5'], pad: [15] },
  { id: 'gShield', name: 'Chase: armour', ctx: 'car', keys: ['KeyH', 'Digit6'], pad: [10] },
  // on foot
  { id: 'fwd', name: 'Walk forward', ctx: 'foot', keys: ['KeyW', 'ArrowUp'], pad: [] },
  { id: 'back', name: 'Walk back', ctx: 'foot', keys: ['KeyS', 'ArrowDown'], pad: [] },
  { id: 'wLeft', name: 'Walk left', ctx: 'foot', keys: ['KeyA', 'ArrowLeft'], pad: [] },
  { id: 'wRight', name: 'Walk right', ctx: 'foot', keys: ['KeyD', 'ArrowRight'], pad: [] },
  { id: 'sprint', name: 'Sprint', ctx: 'foot', keys: ['ShiftLeft', 'ShiftRight'], pad: [0] },
  { id: 'jump', name: 'Jump, climb over (aiming: roll)', ctx: 'foot', keys: ['Space'], pad: [2] },
  { id: 'crouch', name: 'Crouch', ctx: 'foot', keys: ['KeyZ', 'ControlLeft'], pad: [11] },
  { id: 'fire', name: 'Fire', ctx: 'foot', keys: ['KeyX'], pad: [7] },
  { id: 'aimHold', name: 'Aim', ctx: 'foot', keys: ['KeyV'], pad: [6] },
  { id: 'reload', name: 'Reload', ctx: 'foot', keys: ['KeyR'], pad: [1], ev: 'reload' },
  { id: 'grenade', name: 'Throw a grenade', ctx: 'foot', keys: ['KeyG'], pad: [4], ev: 'grenade' },
  { id: 'kick', name: 'Kick', ctx: 'foot', keys: ['KeyB', 'KeyZ'], pad: [5], ev: 'kick' },          // (Z crouches too, as it always has: a low kick)
  { id: 'weaponNext', name: 'Next gun', ctx: 'foot', keys: [], pad: [15], ev: 'weaponNext' },
  { id: 'weaponPrev', name: 'Previous gun', ctx: 'foot', keys: ['KeyQ'], pad: [14], ev: 'weaponPrev' },
  { id: 'holster', name: 'Put the gun away', ctx: 'foot', keys: ['Digit0'], pad: [13], ev: 'holster' },
  { id: 'shout', name: 'Shout (hold-up)', ctx: 'foot', keys: ['KeyT'], pad: [12], ev: 'shout' },
  { id: 'lookL', name: 'Camera left', ctx: 'foot', keys: ['KeyJ'], pad: [] },
  { id: 'lookR', name: 'Camera right', ctx: 'foot', keys: ['KeyL'], pad: [] },
  { id: 'lookU', name: 'Camera up', ctx: 'foot', keys: ['KeyI'], pad: [] },
  { id: 'lookD', name: 'Camera down', ctx: 'foot', keys: ['KeyK'], pad: [] },
  // both
  { id: 'use', name: 'Get in / out, use', ctx: 'any', keys: ['KeyF'], pad: [3], ev: 'use' },
  { id: 'pause', name: 'Pause', ctx: 'any', keys: ['Escape', 'KeyP'], pad: [9], ev: 'pause' },
  { id: 'map', name: 'City map', ctx: 'any', keys: ['KeyM', 'Tab'], pad: [17], ev: 'map' },
  { id: 'radio', name: 'Next radio station', ctx: 'any', keys: ['KeyN'], pad: [], ev: 'radio' },
  { id: 'buy', name: 'Buy (at a shop or a ride)', ctx: 'any', keys: ['KeyY'], pad: [], ev: 'buy' },
  { id: 'mute', name: 'Sound on / off', ctx: 'any', keys: ['KeyU'], pad: [], ev: 'mute' },
];
export const ACTION = Object.fromEntries(ACTIONS.map(a => [a.id, a]));
export const GROUPS = [['car', 'DRIVING'], ['foot', 'ON FOOT'], ['any', 'ANYWHERE']];

// The keys and buttons an action has now (yours if you changed it, else the default).
export function bindOf(id) {
  const a = ACTION[id], b = settings.binds && settings.binds[id];
  return { keys: b && Array.isArray(b.keys) ? b.keys : a.keys, pad: b && Array.isArray(b.pad) ? b.pad : a.pad };
}
const clash = (a, b) => a.ctx === 'any' || b.ctx === 'any' || a.ctx === b.ctx;

// Sets the key (slot 0 or 1) or the controller button of an action; code null clears it. Whatever else did the same thing where this one works loses it,
// so one press never does two things at once. Returns the names of the actions that lost it.
export function setBind(id, kind, slot, code) {
  const a = ACTION[id]; if (!a) return [];
  const B = settings.binds = { ...(settings.binds || {}) };
  const took = [];
  if (code != null) for (const o of ACTIONS) {
    if (o.id === id || !clash(a, o)) continue;
    const ob = bindOf(o.id), list = kind === 'pad' ? ob.pad : ob.keys;
    if (list.includes(code)) { B[o.id] = { ...ob, [kind === 'pad' ? 'pad' : 'keys']: list.filter(c => c !== code) }; took.push(o.name); }
  }
  const cur = bindOf(id);
  if (kind === 'pad') cur.pad = code == null ? [] : [code];
  else { const k = [...cur.keys]; if (code == null) k.splice(slot, 1); else { const i = k.indexOf(code); if (i >= 0) k.splice(i, 1); if (slot < k.length) k[slot] = code; else k.push(code); } cur.keys = k.slice(0, 2); }
  B[id] = { keys: cur.keys, pad: cur.pad };
  save();
  return took;
}
export function resetBinds() { settings.binds = {}; save(); }

// --- names ---------------------------------------------------------------
const KEYNAME = { Space: 'Space', Escape: 'Esc', Enter: 'Enter', Tab: 'Tab', Backspace: 'Backspace', ShiftLeft: 'L-Shift', ShiftRight: 'R-Shift', ControlLeft: 'L-Ctrl', ControlRight: 'R-Ctrl',
  AltLeft: 'L-Alt', AltRight: 'R-Alt', ArrowUp: '↑', ArrowDown: '↓', ArrowLeft: '←', ArrowRight: '→', CapsLock: 'Caps', Backquote: '`', Minus: '-', Equal: '=', BracketLeft: '[', BracketRight: ']',
  Backslash: '\\', Semicolon: ';', Quote: "'", Comma: ',', Period: '.', Slash: '/' };
export function keyName(code) {
  if (!code) return '';
  if (KEYNAME[code]) return KEYNAME[code];
  if (/^Key[A-Z]$/.test(code)) return code.slice(3);
  if (/^Digit\d$/.test(code)) return code.slice(5);
  if (/^Numpad/.test(code)) return 'Num ' + code.slice(6);
  return code;
}
const PS = ['✕ Cross', '○ Circle', '□ Square', '△ Triangle', 'L1', 'R1', 'L2', 'R2', 'Create', 'Options', 'L3', 'R3', 'D-pad ↑', 'D-pad ↓', 'D-pad ←', 'D-pad →', 'PS', 'Touchpad'];
const XB = ['A', 'B', 'X', 'Y', 'LB', 'RB', 'LT', 'RT', 'View', 'Menu', 'LS click', 'RS click', 'D-pad ↑', 'D-pad ↓', 'D-pad ←', 'D-pad →', 'Guide', 'Share'];
export const PS_RE = /054c|dualsense|dualshock|playstation|wireless controller|ps5|ps4/i;
// PlayStation names unless the controller plugged in is another kind (with none plugged in, PlayStation).
export function padStyle() {
  const pads = navigator.getGamepads ? [...navigator.getGamepads()].filter(Boolean) : [];
  if (!pads.length) return 'ps';
  return pads.some(p => PS_RE.test(p.id)) ? 'ps' : 'xbox';
}
export function padName(b, style = padStyle()) { return b == null ? '' : ((style === 'xbox' ? XB : PS)[b] || 'Button ' + b); }
