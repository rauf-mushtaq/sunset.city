// The Unreal interiors (the ten rooms: a corner shop, a flat, a boxing gym, a garage, a bank, a liquor store, a diner, a jeweller's, an office and a
// house) and the fronts put on the city's buildings (a shop's window and door, a bank's columns...), checked here without Unreal:
//   1. The import script's geometry (plain Python: walls cut into pieces, faces pointing into the room, models moved to their room) passes its own
//      self-test. Skipped (and said so) when there is no python3.
//   2. What the editor imports and what the game builds from were made from the same design: interiors.json and SunsetCityInteriorData.h are what
//      unreal/tools/interiors/rooms.mjs makes now (someone changed one by hand, or changed rooms.mjs and did not run it, fails here).
//   3. Every model and texture the rooms use is in downloads.txt, which lists only Poly Haven files (CC0) and our own (from one fixed point of this
//      repository's branch of them; unreal/CREDITS.md says whose they are), each with its size and checksum.
//   4. Each room has a floor, a way out and somewhere to stand; every spot the rooms have is one the game handles.
//   5. Each front has a door in the middle that opens (its leaf on its own), leaves the doorway clear once it is open, and has a sign or a reason not
//      to; what can be robbed in a room is there to be seen, and goes when it is taken.
//   6. The generated header is C++ (no "1f"), and compiles on its own when there is a C++ compiler.
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const PLUGIN = path.join(ROOT, 'unreal/Plugins/SunsetCityGame');
const DATA_H = path.join(PLUGIN, 'Source/SunsetCityGame/Private/SunsetCityInteriorData.h');
const CPP = path.join(PLUGIN, 'Source/SunsetCityGame/Private/SunsetCityInteriors.cpp');
let failed = 0;
const check = (name, ok, info = '') => { if (!ok) failed++; console.log((ok ? '  ok   ' : '  FAIL ') + name + (info && !ok ? '  -> ' + info : '')); };
const has = cmd => spawnSync(cmd, ['--version'], { stdio: 'ignore' }).status === 0;

console.log('the import script');
if (has('python3')) {
  const r = spawnSync('python3', ['-I', '-B', path.join(PLUGIN, 'Interiors/sunset_interiors.py'), 'selftest'], { encoding: 'utf8' });
  check('its self-test passes', r.status === 0, (r.stdout + r.stderr).trim().split('\n').slice(-5).join(' | '));
} else console.log('  skip  no python3 here');

console.log('the design');
const { everything, interiorsText } = await import(path.join(ROOT, 'unreal/tools/interiors/rooms.mjs'));
const { rooms, street: fronts, json: made, header: madeHeader } = await everything();          // (and the towns, which tests/towns.mjs checks)
const text = fs.readFileSync(path.join(PLUGIN, 'Interiors/interiors.json'), 'utf8'), json = JSON.parse(text);
const header = fs.readFileSync(DATA_H, 'utf8');
check('interiors.json is what rooms.mjs makes', text === interiorsText(made), 'run: node unreal/tools/interiors/rooms.mjs');
check('SunsetCityInteriorData.h is what rooms.mjs makes', header === madeHeader, 'run: node unreal/tools/interiors/rooms.mjs');
check('ten rooms', rooms.map(R => R.kind).join() === 'shop,home,gym,garage,bank,liquor,diner,jeweller,office,house', rooms.map(R => R.kind).join());
check('a front for every one of them, and a plain door for a narrow wall', [...rooms.map(R => R.kind), 'narrow'].every(k => fronts.some(F => F.kind === k)) && fronts.length === rooms.length + 1, fronts.map(F => F.kind).join());
const kindsCpp = fs.readFileSync(CPP, 'utf8').match(/PlaceKinds\[NumPlaces\] = \{([^}]*)\}/);
check('the game has a place for every room', !!kindsCpp && rooms.every(R => kindsCpp[1].includes(`"${R.kind}"`)), kindsCpp && kindsCpp[1]);
const tones = header.match(/static const FSurface Surfaces\[\] = \{([\s\S]*?)\n\t\};/);
check('every wall and floor has its own colour, for when its material is missing', !!tones && [...rooms, ...fronts].every(R => Object.values(R.pieces).every(all => all.every(s => tones[1].includes(`"SCS_${s.s}_X"`)))));

console.log('the files to download');
const lines = fs.readFileSync(path.join(PLUGIN, 'Interiors/downloads.txt'), 'utf8').split('\n').filter(l => l && !l.startsWith('#'));
const list = lines.map(l => l.split('\t'));
const paths = new Set(list.map(p => p[0]));
const badLine = list.find(p => p.length !== 4 || !/^https:\/\/(dl\.polyhaven\.org|raw\.githubusercontent\.com\/rauf-mushtaq\/sunset\.city\/[0-9a-f]{40})\//.test(p[1]) || !(+p[2] > 0) || !/^[0-9a-f]{32}$/.test(p[3])
  || p[0].includes('..') || p[0].startsWith('/') || p[0].includes(':') || p[0].includes('\\'));
check('every line is a Poly Haven file or one of our own, with its size and checksum, in its own folder', !badLine, badLine && badLine.join(' '));
check('no file is listed twice', paths.size === list.length);
const mb = list.reduce((a, p) => a + +p[2], 0) / 1e6;
check('the download is a sensible size (100 MB to 1 GB)', mb > 100 && mb < 1000, mb.toFixed(0) + ' MB');
const glb = m => paths.has(`models/${m.id}/${m.id}.glb`);          // (one of ours: all of it in one file)
const noModel = Object.entries(json.models).filter(([, m]) => !glb(m) && ![...paths].some(p => p.startsWith(`models/${m.id}/`) && p.endsWith('.gltf'))).map(([k]) => k);
check('every model the rooms use is in it', !noModel.length, noModel.join(' '));
const noBin = Object.values(json.models).filter(m => !glb(m) && ![...paths].some(p => p.startsWith(`models/${m.id}/`) && p.endsWith('.bin'))).map(m => m.id);
check('with its geometry', !noBin.length, noBin.join(' '));
const noMap = Object.entries(json.surfaces).flatMap(([k, s]) => Object.values(s.maps).filter(m => !paths.has(m)).map(m => k + ': ' + m));
check('and every texture of the walls and floors', !noMap.length, noMap.slice(0, 5).join(' '));
const marks = Object.values(json.marks).map(m => m.pic), noMark = marks.filter(m => !paths.has(m));
check('and every mark on them', !noMark.length, noMark.join(' '));
const noPicture = Object.values(json.pictures || {}).filter(p => !paths.has(p));
check('and the pictures the game asks for itself', !noPicture.length, noPicture.join(' '));
const WEAR = 'surfaces/sc_marks/sc_marks_1k.jpg';          // (the hands, scratches and dust that every paint has on it: sunset_interiors.py)
check('and the wear every one of them has', paths.has(WEAR) && fs.readFileSync(path.join(PLUGIN, 'Interiors/sunset_interiors.py'), 'utf8').includes(`"${WEAR}"`));
const used = new Set([...Object.values(json.models).map(m => `models/${m.id}/`), ...Object.values(json.surfaces).flatMap(s => Object.values(s.maps)), ...marks, ...Object.values(json.pictures || {}), WEAR]);          // (the pictures: what the game itself asks for by name, the fireballs')
const extra = [...paths].filter(p => ![...used].some(u => p === u || (u.endsWith('/') && p.startsWith(u))));
check('and nothing nobody uses', !extra.length, extra.slice(0, 5).join(' '));

console.log('the rooms');
// where a wall, a strip or a pipe is: its lowest corner and its highest
const spanOf = s => {
  if (s.t === 'box') return [s.min, s.max];
  if (s.t !== 'cyl') return null;
  const along = 'xyz'.indexOf(s.axis || 'z'), half = [0, 1, 2].map(i => i === along ? s.len / 2 : s.r);
  return [s.c.map((v, i) => v - half[i]), s.c.map((v, i) => v + half[i])];
};
const cpp = fs.readFileSync(CPP, 'utf8');
const handled = new Set([...cpp.matchAll(/Is\(S(?:pot)?\.Kind, "(\w+)"\)/g)].map(m => m[1]));
for (const R of rooms) {
  const kinds = R.spots.map(s => s.kind);
  const pieces = Object.keys(R.pieces).filter(k => R.pieces[k].length);
  // (one strip put down outside it, and the game takes the whole room for a bad import: plain walls instead of all of them)
  const out = pieces.filter(k => R.pieces[k].some(s => { const b = spanOf(s); return b && (b[0][0] < -60 || b[1][0] > R.d + 60 || b[0][1] < -R.w / 2 - 60 || b[1][1] > R.w / 2 + 60 || b[0][2] < -60 || b[1][2] > R.h + 60); }));
  check(`${R.name}: all of it is inside its walls`, !out.length, out.join(' '));
  check(`${R.name}: it has a floor, walls and a ceiling`, ['floor', 'ceiling'].every(p => pieces.includes(p)) && pieces.filter(p => p.startsWith('wall')).length >= 4, pieces.join(' '));
  check(`${R.name}: it has a way out, by the door`, kinds.includes('exit') && R.spots.find(s => s.kind === 'exit').at[0] < 200);
  const unknown = kinds.filter(k => !handled.has(k));
  check(`${R.name}: the game knows every spot in it`, !unknown.length, unknown.join(' '));
  const inside = (p, m = 0) => p[0] > m && p[0] < R.d - m && Math.abs(p[1]) < R.w / 2 - m;
  check(`${R.name}: you come in standing inside it, and every spot is inside it`, inside(R.spawn.at, 30) && R.spots.every(s => inside(s.at)), JSON.stringify(R.spawn.at));
  const inBlock = R.blocks.filter(b => b.kind === 1).some(b => R.spawn.at[0] > b.min[0] && R.spawn.at[0] < b.max[0] && R.spawn.at[1] > b.min[1] && R.spawn.at[1] < b.max[1]);
  check(`${R.name}: not inside the furniture`, !inBlock);
  check(`${R.name}: it has lights`, R.lamps.length >= 3 && R.lamps.every(l => l.lm > 0 && l.k >= 1500 && l.k <= 12000));
  const moves = (R.folk || []).map(f => f.move).filter(m => !fs.existsSync(path.join(PLUGIN, 'Moves', m + '.txt')));
  if ((R.folk || []).length) check(`${R.name}: the people in it do moves there are, inside it`, !moves.length && R.folk.every(f => inside(f.at, 15)), moves.join(' '));
  check(`${R.name}: with sensible things in it`, R.props.length > 20 && R.props.every(p => p.at.every(Number.isFinite) && p.scale.every(s => s > 0) && json.models[p.key]), R.props.length);
}
const byKind = k => rooms.find(R => R.kind === k).spots.map(s => s.kind);
check('the shop has a counter and a clerk', byKind('shop').includes('counter') && byKind('shop').includes('clerk'));
check('the flat has a bed and a fridge', byKind('home').includes('bed') && byKind('home').includes('fridge'));
check('the gym has things to train on', ['bag', 'speedbag', 'weights'].every(k => byKind('gym').includes(k)));
check('the garage has a space for the car', byKind('garage').includes('park'));
check('the bank has a teller\'s window and a teller', byKind('bank').includes('teller') && byKind('bank').includes('clerk'));

for (const [kind, n] of [['jeweller', 5], ['office', 4], ['house', 4]]) check(`the ${kind} has ${n} things to rob`, byKind(kind).filter(k => ['case', 'loot', 'safe'].includes(k)).length === n, byKind(kind).join(' '));
check('the diner has a till and someone at it, and so has the liquor store', byKind('diner').includes('till') && byKind('diner').includes('clerk') && byKind('liquor').includes('counter') && byKind('liquor').includes('clerk'));
check('the office and the house have a safe', byKind('office').includes('safe') && byKind('house').includes('safe'));
for (const R of rooms) {
  const takes = R.spots.filter(s => ['case', 'loot', 'safe'].includes(s.kind)).length;
  const gone = new Set([...Object.keys(R.pieces).filter(k => R.pieces[k].length).map(k => (k.match(/^take(\d+)$/) || [])[1]), ...R.props.map(p => p.take)].filter(t => t !== undefined && t !== null && +t >= 0).map(Number));
  // (100 and up: what lies on the glass of a case, and goes with it; 200 and up: the glass broken, which is not there until then)
  const taken = [...gone].filter(t => t < 100), glass = [...gone].filter(t => t >= 100);
  if (takes || gone.size) check(`${R.name}: each thing that can be taken is there to be seen, and nothing else goes`, takes <= 16 && taken.length === takes && taken.every(t => t < takes), `${takes} spots, goes: ${taken.join(' ')}`);
  if (glass.length) check(`${R.name}: glass that breaks is the glass of a case there is`, glass.every(t => t < 300 && t % 100 < takes), glass.join(' '));
}

console.log('the fronts');
for (const F of fronts) {
  const pieces = Object.keys(F.pieces).filter(k => F.pieces[k].length);
  check(`${F.name}: a front, and a leaf of its own`, pieces.includes('front') && pieces.includes('leaf'), pieces.join(' '));
  // (door space: x 0 the building's wall, + into it; the doorway y -48 to 48)
  const across = F.blocks.filter(b => b.kind === 1 && b.min[2] < 180 && b.min[1] < 44 && b.max[1] > -44);
  check(`${F.name}: one thing across the doorway, which goes while you walk through`, across.length === 1 && across[0].min[1] > -60 && across[0].max[1] < 60 && across[0].min[2] < 100, JSON.stringify(across));
  check(`${F.name}: nothing stands far out into the street`, F.blocks.every(b => b.min[0] >= -80) && F.props.every(p => p.at[0] > -130), F.blocks.map(b => b.min[0]).join(' '));
  check(`${F.name}: ${['house', 'home', 'narrow'].includes(F.kind) ? 'its things are models we have' : 'a board for its name'}`, F.props.every(p => json.models[p.key]) && (['house', 'home', 'narrow'].includes(F.kind) || F.spots.some(s => s.kind === 'sign')));
}

console.log('the C++');
const bare = header.match(/[^\w.]\d+f\b/);
check('no number in the header is written as "1f"', !bare, bare && bare[0]);
const cxx = ['g++', 'clang++'].find(has);
if (cxx) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'interiors-'));
  const main = path.join(dir, 'main.cpp');
  fs.writeFileSync(main, `#define UE_ARRAY_COUNT(a) int(sizeof(a) / sizeof((a)[0]))\n#include "${DATA_H.replace(/\\/g, '/')}"\n`
    + 'int main() { int n = 0; for (const auto& R : SunsetInteriorData::Rooms) n += R.NumProps + R.NumSpots; for (const auto& F : SunsetInteriorData::Fronts) n += F.NumPieces; return n > 0 ? 0 : 1; }\n');
  const r = spawnSync(cxx, ['-std=c++17', '-Wall', '-Werror', '-Wno-unused-variable', '-o', path.join(dir, 'a.out'), main], { encoding: 'utf8' });
  check(`the header compiles (${cxx})`, r.status === 0, (r.stderr || '').split('\n').slice(0, 4).join(' | '));
  if (r.status === 0) check('and every room has things and spots', spawnSync(path.join(dir, 'a.out')).status === 0);
  fs.rmSync(dir, { recursive: true, force: true });
} else console.log('  skip  no C++ compiler here');

console.log(failed ? `\n${failed} FAILED` : '\nall passed');
process.exit(failed ? 1 : 0);
