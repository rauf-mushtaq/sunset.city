// A controller in the menus: the d-pad or the left stick moves between the buttons on screen, Cross (A) presses the one picked, Circle (B) closes a
// shop or goes back, left and right change a slider or a list. Used whenever a menu, the pause screen, the end of a race or a shop is on screen.
const PICK = 'button, a[href], select, input:not([type=hidden]), [data-nav]';
const SKIP = '#hud, #touch, #map-btn';
// The shops and cards that open while you play (the game keeps running behind them).
const MODALS = ['#carmenu', '#gymmenu', '#shopmenu', '#booking', '#sc-choice', '#bindcap'];

const shown = el => { const r = el.getBoundingClientRect(); return r.width > 0 && r.height > 0 && getComputedStyle(el).visibility !== 'hidden'; };

export function modalOpen() {
  for (const s of MODALS) { const el = document.querySelector(s); if (el && !el.classList.contains('hidden') && shown(el)) return el; }
  return null;
}

function candidates() {
  const root = modalOpen() || document;
  return [...root.querySelectorAll(PICK)].filter(e => !e.disabled && !e.closest(SKIP) && shown(e));
}
const mid = e => { const r = e.getBoundingClientRect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2, r }; };

export function focusNext(dir) {                // dir: 'up' | 'down' | 'left' | 'right'
  const all = candidates(); if (!all.length) return null;
  const cur = document.activeElement;
  if (!cur || !all.includes(cur)) { const first = all.find(e => e.classList.contains('sel')) || all[0]; pick(first); return first; }
  // left and right change a slider or a list in place
  if ((dir === 'left' || dir === 'right') && cur.matches('input[type=range], select')) {
    const s = dir === 'right' ? 1 : -1;
    if (cur.tagName === 'SELECT') cur.selectedIndex = Math.max(0, Math.min(cur.options.length - 1, cur.selectedIndex + s));
    else cur.value = String(+cur.value + s * (+cur.step || (+cur.max - +cur.min) / 20 || 1));
    cur.dispatchEvent(new Event('input', { bubbles: true })); cur.dispatchEvent(new Event('change', { bubbles: true }));
    return cur;
  }
  const c = mid(cur), dx = { left: -1, right: 1 }[dir] || 0, dy = { up: -1, down: 1 }[dir] || 0;
  let best = null, bestS = Infinity;
  for (const e of all) {
    if (e === cur) continue;
    const m = mid(e), along = (m.x - c.x) * dx + (m.y - c.y) * dy;
    if (along <= 2) continue;
    const across = Math.abs((m.x - c.x) * dy) + Math.abs((m.y - c.y) * dx);
    const s = along + across * 2.5;
    if (s < bestS) { bestS = s; best = e; }
  }
  if (!best && (dir === 'up' || dir === 'down')) {           // at the top or the bottom: go round to the other end
    const i = all.indexOf(cur); best = dir === 'down' ? (i === all.length - 1 ? all[0] : null) : (i === 0 ? all[all.length - 1] : null);
  }
  if (best) pick(best);
  return best;
}
function pick(el) {
  document.querySelectorAll('.padfocus').forEach(e => e.classList.remove('padfocus'));
  el.classList.add('padfocus');
  try { el.focus({ preventScroll: true }); } catch (e) { el.focus(); }
  el.scrollIntoView({ block: 'nearest', inline: 'nearest' });
}
export function press() {
  const all = candidates(), cur = document.activeElement;
  if (!cur || !all.includes(cur)) { focusNext('down'); return; }
  if (cur.matches('select, input[type=range]')) return;
  cur.click();
}
// Circle: a shop's CLOSE button if there is one, else the game's own "back".
export function back(emit) {
  const root = modalOpen() || document;
  const close = [...root.querySelectorAll('[data-close], [data-back]')].find(shown);
  if (close) { close.click(); return; }
  emit();
}
export function clearFocus() { document.querySelectorAll('.padfocus').forEach(e => e.classList.remove('padfocus')); }
