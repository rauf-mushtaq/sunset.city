// The conversations (src/talk.js), read without the game: every choice leads somewhere, nobody is left with nothing to say, every condition, act and
// thing for sale is one the game knows, everything that could be bought before there were conversations still can be, and walking through each talk at
// random always comes to an end. Then the Unreal version's copy of it (SunsetCityTalkData.h) is up to date.
import fs from 'node:fs';
import { build, OUT } from '../unreal/tools/talk.mjs';
import { TALKS, GOODS, JOBS, WAYS, FACTS, ACTS, CUSTOMERS, ORDERS, DOORSTEPS, PAYDAY, SHOUTS, line, when, holds, spokenHere } from '../src/talk.js';
let failed = 0;
const check = (name, ok, info = '') => { if (!ok) failed++; console.log((ok ? '  ok   ' : '  FAIL ') + name + (info && !ok ? '  -> ' + info : '')); };
const wrong = [], bad = m => wrong.push(m), done = name => { check(name, wrong.length === 0, wrong.slice(0, 12).join('\n         ')); wrong.length = 0; };

// ---- what is written ----
const DO = { buy: a => a in GOODS, in: a => +a >= 0, out: a => +a >= 0, open: a => +a > 0, loan: a => +a > 0, repay: a => +a >= 0, hire: a => a in JOBS, shift: a => a in JOBS, quit: a => a in JOBS, way: a => a in WAYS,
  sorry: a => +a > 0, tip: a => +a > 0, gift: a => +a > 0, lesson: a => +a > 0, trust: a => a === '1', checks: a => !a, balance: a => !a, fight: a => !a, flee: a => !a, join: a => !a, alarm: a => !a, serve: a => !a };
const okDo = (d, at) => { if (!d) return; const [k, a] = d.split(':'); if (!ACTS.includes(k) || !DO[k](a || '')) bad(`${at}: do "${d}"`); };
const okWhen = (w, at) => { try { when(w); } catch (e) { bad(at + ': ' + e.message); } };
const okLine = (l, at) => { const x = line(l); okWhen(x.when, at); if (!x.how) bad(`${at}: no direction for "${x.text}"`); if (!/^[A-Z0-9].*[.!?]$/.test(x.text)) bad(`${at}: "${x.text}"`); if (/[^\x20-\x7e]/.test(x.text)) bad(`${at}: a letter that is not plain in "${x.text}"`); if (x.text.length > 220) bad(`${at}: too long, "${x.text}"`); };
let parts = 0, choices = 0;
for (const [id, T] of Object.entries(TALKS)) {
  const seen = new Set(), lists = new Set(), queue = [];
  const list = (l, at) => {
    if (typeof l === 'string') { if (!T.asks[l]) return bad(`${at}: no list "${l}"`); if (!lists.has(l)) { lists.add(l); list(T.asks[l], `${id}.asks.${l}`); } return; }
    if (!l.length) bad(at + ': no choices');
    for (const c of l) {
      const here = `${at} "${c.t}"`; choices++;
      if (!/^[A-Z].*[.!?]$/.test(c.t)) bad(here + ': how it is written'); if (c.t.length > 60) bad(here + ': too long to click');
      okWhen(c.if, here); okDo(c.do, here); for (const r of c.re || []) okLine(r, here);
      if (!!c.ask + !!c.go + !!c.end !== 1) bad(here + ': leads to ' + (!!c.ask + !!c.go + !!c.end) + ' places');
      if (c.ask) list(c.ask, here); if (c.go) { if (!T.parts[c.go]) bad(here + `: no part "${c.go}"`); else queue.push(c.go); }
      if (c.do && c.do.startsWith('buy:') && !(c.re || []).length) bad(here + ': nothing said when it is bought');
    }
    // (whatever you have, there is a way out of it: a choice that is always offered, or a pair that are each other's opposite)
    const free = l.some(c => !c.if && !/^(buy|in|out|open|sorry|tip|loan|lesson|repay)/.test(c.do || '')) || l.some(c => c.if && l.some(o => o.if === '!' + c.if));
    if (!free) bad(at + ': no way out of it');
  };
  if (!T.open.length || T.open[T.open.length - 1][0] !== '') bad(id + ': nowhere to start when nothing else fits');
  for (const [w, p] of T.open) { okWhen(w, id + '.open'); if (!T.parts[p]) bad(`${id}.open: no part "${p}"`); else queue.push(p); }
  while (queue.length) {
    const p = queue.pop(); if (seen.has(p)) continue; seen.add(p); parts++;
    const P = T.parts[p], at = `${id}.${p}`;
    if (!P.say.length || !P.say.some(l => !line(l).when)) bad(at + ': nothing to say that always fits');
    for (const l of P.say) okLine(l, at); okDo(P.do, at);
    if (!!P.ask + !!P.go + !!P.end !== 1) bad(at + ': leads to ' + (!!P.ask + !!P.go + !!P.end) + ' places');
    if (P.ask) list(P.ask, at); if (P.go) queue.push(P.go);
  }
  for (const p of Object.keys(T.parts)) if (!seen.has(p)) bad(`${id}.${p}: never reached`);
  for (const l of Object.keys(T.asks)) if (!lists.has(l)) bad(`${id}.asks.${l}: never reached`);
  for (const k of ['short', 'full', 'gone']) { if (!T[k].length) bad(`${id}.${k}: empty`); for (const l of T[k]) okLine(l, `${id}.${k}`); }
}
done(`every talk hangs together (${Object.keys(TALKS).length} talks, ${parts} parts, ${choices} choices)`);

for (const [i, c] of CUSTOMERS.entries()) { okLine(c.say, 'customer ' + i); for (const a of c.asks) { if (!/^[A-Z].*[.!?]$/.test(a.t)) bad(`customer ${i} "${a.t}"`); okLine(a.re, 'customer ' + i); } if (c.asks.filter(a => a.right).length !== 1) bad(`customer ${i}: not one right answer`); }
for (const [i, o] of ORDERS.entries()) { okLine(o.say, 'order ' + i); okLine(o.good, 'order ' + i); okLine(o.bad, 'order ' + i); if (!GOODS[o.want]) bad(`order ${i}: "${o.want}"`); }
for (const l of [...DOORSTEPS, ...Object.values(SHOUTS).flat()]) okLine(l, 'shouts');
for (const [j, p] of Object.entries(PAYDAY)) { if (!JOBS[j]) bad('payday ' + j); for (const l of [...p.good, ...p.poor]) okLine(l, 'payday'); }
for (const [j, J] of Object.entries(JOBS)) { if (!TALKS[J.place]) bad(`job ${j}: nobody to talk to`); if (!PAYDAY[j]) bad(`job ${j}: no payday`); }
done('the customers, the orders, the doorsteps, payday and what is shouted');

const sold = new Set(); for (const T of Object.values(TALKS)) { const walk = l => { for (const c of l) { if (c.do && c.do.startsWith('buy:')) sold.add(c.do.slice(4)); if (Array.isArray(c.ask)) walk(c.ask); } }; Object.values(T.asks).forEach(walk); Object.values(T.parts).forEach(p => Array.isArray(p.ask) && walk(p.ask)); }
for (const g of ['rounds', 'shells', 'rockets', 'grenades', 'vest', 'aid', 'eggs']) if (!sold.has(g)) bad(`"${g}" cannot be bought any more`);
for (const g of Object.keys(GOODS)) if (!sold.has(g)) bad(`"${g}" is never for sale`);
if (GOODS.rounds.price !== 300 || GOODS.shells.price !== 250 || GOODS.rockets.price !== 1500 || GOODS.grenades.price !== 600 || GOODS.vest.price !== 800 || GOODS.aid.price !== 250 || GOODS.eggs.price !== 15) bad('a price is not what it was');
done('everything is for sale somewhere, what was before at the price it was');

check('a condition is read right', holds('cash>=50&!debt', { cash: 50 }) && !holds('cash>=50&!debt', { cash: 50, debt: 1 }) && holds('been>2', { been: 3 }) && !holds('been>2', { been: 2 }) && holds('', {}) && !holds('account', {}) && holds('mood=2', { mood: 2 }) && holds('hp<40', { hp: 39 }));

// ---- walked through at random, with a wallet ----
{
  let seed = 7; const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647, pick = l => l[Math.floor(rnd() * l.length)];
  let longest = 0, talks = 0, bought = 0; const heard = new Set();
  for (let n = 0; n < 6000; n++) {
    const id = pick(Object.keys(TALKS)), T = TALKS[id], f = { cash: pick([0, 3, 60, 700, 20000]), hp: pick([20, 60, 100]), wanted: rnd() < .05 ? 2 : 0, robbed: rnd() < .15 ? pick([1, 2]) : 0, been: pick([0, 1, 5]), account: rnd() < .5 ? 1 : 0, checks: rnd() < .3 ? 2 : 0, here: rnd() < .3 ? 1 : 0, shift: rnd() < .5 ? 1 : 0, shifts: pick([0, 6]), fired: rnd() < .05 ? 1 : 0, mood: pick([0, 1, 2, 3]), strength: pick([0, 5, 10]), watch: pick([0, 0, 2]), late: pick([0, 1]) };
    if (f.account) f.bank = pick([0, 800, 90000]);
    const say = l => { const fit = l.filter(x => holds(line(x).when, f)), own = fit.filter(x => line(x).when), x = pick(own.length ? own : fit); if (!x) { bad(id + ': nothing to say'); return; } heard.add(T.role + '|' + line(x).text); };
    const cost = d => { const [k, a] = (d || '').split(':'); return k === 'buy' ? GOODS[a].price : ['open', 'in', 'sorry', 'tip', 'lesson'].includes(k) ? +a : 0; };
    let at = { go: T.open.find(o => holds(o[0], f))[1] }, steps = 0, list = null;
    while (!at.end && steps < 400) {
      steps++;
      if (at.go) { const P = T.parts[at.go]; say(P.say); at = P; continue; }
      list = typeof at.ask === 'string' ? T.asks[at.ask] : at.ask;
      const open = list.filter(c => holds(c.if, f)); if (!open.length) { bad(id + ': no choices, with ' + JSON.stringify(f)); break; } if (open.length > 8) bad(`${id}: ${open.length} choices at once, the first "${open[0].t}"`);
      const free = open.filter(o => cost(o.do) <= f.cash), c = steps > 60 ? (free.find(o => o.end) || free.find(o => o.go && T.parts[o.go].end) || free.find(o => typeof o.ask === 'string' && T.asks[o.ask] !== list) || pick(free)) : pick(open), price = cost(c.do);
      if (price > f.cash) { say(T.short); at = { ask: at.ask }; continue; }
      f.cash -= price; if (c.do && c.do.startsWith('buy:')) { f.bought = 1; bought++; }
      if (c.do && c.do.startsWith('open:')) { f.account = 1; f.bank = price; } if (c.do && c.do.startsWith('trust')) f.trust = 1; if (c.do === 'checks') f.checks = 0;
      if (c.re) say(c.re); at = c;
    }
    if (!at.end) bad(id + ': never ended'); longest = Math.max(longest, steps); talks++;
  }
  done(`${talks} talks at random all came to an end (${bought} things bought, the longest ${longest} turns, ${heard.size} different lines heard)`);
}
const L = spokenHere(), you = L.filter(l => l.role === 'you').length, st = L.filter(l => l.role === 'street').length;
check(`the recorder's list has them all (${L.length} lines: ${you} yours, ${st} in the street, ${L.length - you - st} behind a counter)`, L.length > 500 && L.every(l => l.text && (l.role === 'you' || l.how)));

check('the Unreal version\'s table is made of these (node unreal/tools/talk.mjs)', fs.existsSync(OUT) && fs.readFileSync(OUT, 'utf8').replace(/\r\n/g, '\n') === build());

console.log(failed ? `\n${failed} FAILED` : '\nall passed');
process.exit(failed ? 1 : 0);
