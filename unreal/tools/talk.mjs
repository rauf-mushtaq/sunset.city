// The conversations for the Unreal version: src/talk.js (what everyone says, shared with the web version) made into a table the game reads,
// SunsetCityTalkData.h. Run it after changing src/talk.js:   node unreal/tools/talk.mjs   (--check: only say whether the table is up to date)
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { TALKS, GOODS, JOBS, WAYS, FACTS, ACTS, CUSTOMERS, ORDERS, DOORSTEPS, PAYDAY, SHOUTS, line, when } from '../../src/talk.js';

const here = path.dirname(fileURLToPath(import.meta.url));
export const OUT = path.join(here, '../Plugins/SunsetCityGame/Source/SunsetCityGame/Private/SunsetCityTalkData.h');
// (a line's recording is called <voice>_<this>: made from the words alone, so that any voice can be put in front of it)
export const lineId = text => crypto.createHash('sha1').update(text).digest('hex').slice(0, 8);

// how a face looks as it says a line, from the direction it was given: 0 as it is, 1 pleased, 2 cross, 3 frightened or worried, 4 sad
const MOODS = [
  [2, /angry|cold|furious|cross|icy|icily|stern|hostile|aggressive|growling|sneer|dangerous|bitter|annoyed|irritated|offended|unimpressed|mocking|trouble|yelling|grim|outrage|nerve|stiff|sharp|squaring|suspicious/],
  [3, /terrified|scared|frighten|shaking|shaky|shaken|nervous|panick|alarmed|horrified|worried|concerned|begging|screaming|scream|on edge|desperate|appalled|startled|clutching|lost|stepping back|trembling|white|hissing|pain/],
  [4, /hurt|sad|sadly|breaking|deflated|quietly|tired|sleepy|sleepily|sigh|sorry|weak|guilty|guarded/],
  [1, /friendly|cheer|bright|warm|pleased|delighted|happy|laugh|thrilled|amused|fond|beaming|grin|smile|kind|relieved|proud|touched|moved|grateful|sweet|welcoming|glad|excited|easy|teasing|enjoying|overjoyed|blissful|impressed|genuinely|approving|helpful|gracious|flattered/],
];
const mood = how => (MOODS.find(([, re]) => re.test(how)) || [0])[0];

export function build() {
  const whens = [], lines = [], choices = [], asks = [], parts = [], opens = [], talks = [], goods = [], jobs = [], ways = [], customers = [], orders = [], shouts = [];
  const goodsAt = Object.keys(GOODS), jobAt = Object.keys(JOBS), wayAt = Object.keys(WAYS);
  const addWhen = w => { const l = when(w), at = whens.length; for (const c of l) whens.push([FACTS.indexOf(c.fact), "'" + ({ '>=': 'g', '<=': 'l', '>': '>', '<': '<', '=': '=' })[c.op] + "'", c.n]); return [l.length ? at : 0, l.length]; };
  const addLine = l => { const x = line(l); lines.push([...addWhen(x.when), mood(x.how), x.text, lineId(x.text)]); return lines.length - 1; };
  const addLines = l => { const at = lines.length; for (const x of l || []) addLine(x); return [l && l.length ? at : 0, (l || []).length]; };
  const act = d => { if (!d) return [0, 0]; const [k, a] = d.split(':'); return [ACTS.indexOf(k) + 1, k === 'buy' ? goodsAt.indexOf(a) : ['hire', 'shift', 'quit'].includes(k) ? JOBS[a].n : k === 'way' ? wayAt.indexOf(a) : +(a || 0)]; };

  for (const g of Object.values(GOODS)) goods.push([g.name, g.price, g.heal || 0, g.ammo ? g.ammo[0] : 0, g.ammo ? g.ammo[1] : 0, g.grenades || 0, g.vest || 0, g.drunk || 0, g.own === 'watch' ? 1 : g.own === 'ring' ? 2 : 0, g.worth || 0, g.prop || '']);
  for (const [id, T] of Object.entries(TALKS)) {
    // the lists have to be known by their numbers before what leads to them is written: first every list gets a place, then what is in it
    const partAt = {}, listAt = new Map(), todo = [], first = parts.length;
    Object.keys(T.parts).forEach((p, i) => { partAt[p] = first + i; });
    const askOf = l => { const key = typeof l === 'string' ? T.asks[l] : l; if (!listAt.has(key)) { listAt.set(key, asks.length); asks.push(null); todo.push(key); } return listAt.get(key); };
    for (const [name, P] of Object.entries(T.parts)) parts.push([name, ...addLines(P.say), ...act(P.do), P.go ? partAt[P.go] : -1, P.ask ? askOf(P.ask) : -1]);
    while (todo.length) {
      const list = todo.shift(), at = choices.length;
      asks[listAt.get(list)] = [at, list.length];
      for (const c of list) choices.push(null);
      list.forEach((c, i) => { choices[at + i] = [...addWhen(c.if), c.t, lineId(c.you || c.t), ...act(c.do), ...addLines(c.re), c.go ? partAt[c.go] : -1, c.ask ? askOf(c.ask) : -1]; });
    }
    const o = opens.length; for (const [w, p] of T.open) opens.push([...addWhen(w), partAt[p]]);
    talks.push([id, T.name, T.role, o, T.open.length, ...addLines(T.short), ...addLines(T.full), ...addLines(T.gone)]);
  }
  for (const [j, J] of Object.entries(JOBS)) jobs[J.n - 1] = [j, J.title, J.place, J.pay, ...addLines(PAYDAY[j].good), ...addLines(PAYDAY[j].poor)];
  for (const [w, n] of Object.entries(WAYS)) ways.push([w, n]);
  for (const c of CUSTOMERS) { const r = c.asks.findIndex(a => a.right); customers.push([addLine(c.say), c.asks[r].t, lineId(c.asks[r].t), addLine(c.asks[r].re), c.asks[1 - r].t, lineId(c.asks[1 - r].t), addLine(c.asks[1 - r].re)]); }
  for (const o of ORDERS) orders.push([addLine(o.say), goodsAt.indexOf(o.want), addLine(o.good), addLine(o.bad)]);
  shouts.push(['doorstep', ...addLines(DOORSTEPS)]); for (const [k, l] of Object.entries(SHOUTS)) shouts.push([k, ...addLines(l)]);

  const cap = s => s[0].toUpperCase() + s.slice(1), str = v => typeof v === 'string' && !/^'.'$/.test(v) ? JSON.stringify(v) : String(v);
  const L = [];
  L.push('// Sunset City\'s conversations: what everyone says, what you can answer and what comes of it. Made by unreal/tools/talk.mjs from src/talk.js (do not', '// change it here: change that and run it). Plain C++: SunsetCityTalkLogic.h reads it, and unreal/Tests/cpp/talk_test.cpp tries it without Unreal.', '#pragma once', '', 'namespace SunsetTalkData', '{');
  L.push(`\tenum EFact : int { ${FACTS.map(f => 'Fact' + cap(f)).join(', ')}, NumFacts };`);
  L.push(`\tenum EAct : int { NoAct, ${ACTS.map(a => 'Act' + cap(a)).join(', ')}, NumActs };`, '');
  L.push('\tstruct FWhen { int Fact; char Op; int N; };          // Op: g at least, l at most, > < =', '\tstruct FLine { int When, Whens, Mood; const char* Text; const char* Id; };          // Mood: 0 as it is, 1 pleased, 2 cross, 3 frightened, 4 sad; Id: its recording is <voice>_<Id>',
    '\tstruct FChoice { int When, Whens; const char* Text; const char* Id; int Act, Arg, Reply, Replies, Part, Ask; };          // then on to Part, or to Ask, or (both -1) it is over', '\tstruct FAsk { int Choice, Choices; };',
    '\tstruct FPart { const char* Name; int Say, Says, Act, Arg, Part, Ask; };', '\tstruct FOpen { int When, Whens, Part; };', '\tstruct FTalk { const char* Id; const char* Name; const char* Role; int Open, Opens, Short, Shorts, Full, Fulls, Gone, Gones; };',
    '\tstruct FGoods { const char* Name; int Price, Heal, Gun, Rounds, Grenades, Vest, Drunk, Own, Worth; const char* Prop; };          // Own: 1 a watch, 2 a ring; Prop: what is put on the counter',
    '\tstruct FJob { const char* Id; const char* Title; const char* Place; int Pay, Good, Goods, Poor, Poors; };', '\tstruct FWay { const char* Place; const char* Name; };',
    '\tstruct FCustomer { int Say; const char* Right; const char* RightId; int RightReply; const char* Wrong; const char* WrongId; int WrongReply; };', '\tstruct FOrder { int Say, Want, Good, Bad; };', '\tstruct FShout { const char* Id; int Say, Says; };', '');
  const table = (type, name, rows) => { L.push(`\tstatic const ${type} ${name}[] = {`); for (const r of rows) L.push('\t\t{ ' + r.map(str).join(', ') + ' },'); L.push('\t};', `\tstatic const int Num${name} = int(sizeof(${name}) / sizeof(${name}[0]));`); };
  table('FWhen', 'AllWhens', whens); table('FLine', 'Lines', lines); table('FChoice', 'Choices', choices); table('FAsk', 'Asks', asks); table('FPart', 'Parts', parts); table('FOpen', 'AllOpens', opens); table('FTalk', 'Talks', talks);
  table('FGoods', 'Goods', goods); table('FJob', 'Jobs', jobs); table('FWay', 'Ways', ways); table('FCustomer', 'Customers', customers); table('FOrder', 'Orders', orders); table('FShout', 'Shouts', shouts);
  L.push('}', '');
  return L.join('\n');
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const text = build(), was = fs.existsSync(OUT) ? fs.readFileSync(OUT, 'utf8').replace(/\r\n/g, '\n') : '';
  if (process.argv.includes('--check')) { console.log(was === text ? 'SunsetCityTalkData.h is up to date' : 'SunsetCityTalkData.h is OLD: run node unreal/tools/talk.mjs'); process.exit(was === text ? 0 : 1); }
  if (was !== text) fs.writeFileSync(OUT, text);
  console.log(`${path.basename(OUT)}: ${text.split('\n').length} lines${was === text ? ' (as it was)' : ''}`);
}
