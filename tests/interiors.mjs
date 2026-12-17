// The Unreal interiors (the corner shop, the flat, the boxing gym, the garage and the bank), checked here without Unreal:
//   1. The import script's geometry (plain Python: walls cut into pieces, faces pointing into the room, models moved to their room) passes its own
//      self-test. Skipped (and said so) when there is no python3.
//   2. What the editor imports and what the game builds from were made from the same design: interiors.json and SunsetCityInteriorData.h are what
//      unreal/tools/interiors/rooms.mjs makes now (someone changed one by hand, or changed rooms.mjs and did not run it, fails here).
//   3. Every model and texture the rooms use is in downloads.txt, which lists only Poly Haven files (CC0), each with its size and checksum.
//   4. Each room has a floor, a way out and somewhere to stand; every spot the rooms have is one the game handles.
//   5. The generated header is C++ (no "1f"), and compiles on its own when there is a C++ compiler.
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
const { design, interiorsJson, dataHeader } = await import(path.join(ROOT, 'unreal/tools/interiors/rooms.mjs'));
const rooms = design();
const json = JSON.parse(fs.readFileSync(path.join(PLUGIN, 'Interiors/interiors.json'), 'utf8'));
const header = fs.readFileSync(DATA_H, 'utf8');
check('interiors.json is what rooms.mjs makes', JSON.stringify(json) === JSON.stringify(interiorsJson(rooms)), 'run: node unreal/tools/interiors/rooms.mjs');
check('SunsetCityInteriorData.h is what rooms.mjs makes', header === dataHeader(rooms), 'run: node unreal/tools/interiors/rooms.mjs');
check('five rooms: the shop, the flat, the gym, the garage and the bank', rooms.map(R => R.kind).join() === 'shop,home,gym,garage,bank', rooms.map(R => R.kind).join());
const kindsCpp = fs.readFileSync(CPP, 'utf8').match(/PlaceKinds\[NumPlaces\] = \{([^}]*)\}/);
check('the game has a place for every room', !!kindsCpp && rooms.every(R => kindsCpp[1].includes(`"${R.kind}"`)), kindsCpp && kindsCpp[1]);
const tones = header.match(/static const FSurface Surfaces\[\] = \{([\s\S]*?)\n\t\};/);
check('every wall and floor has its own colour, for when its material is missing', !!tones && Object.keys(json.surfaces).every(k => tones[1].includes(`"SCS_${k}_X"`)));

console.log('the files to download');
const lines = fs.readFileSync(path.join(PLUGIN, 'Interiors/downloads.txt'), 'utf8').split('\n').filter(l => l && !l.startsWith('#'));
const list = lines.map(l => l.split('\t'));
const paths = new Set(list.map(p => p[0]));
const badLine = list.find(p => p.length !== 4 || !p[1].startsWith('https://dl.polyhaven.org/') || !(+p[2] > 0) || !/^[0-9a-f]{32}$/.test(p[3])
  || p[0].includes('..') || p[0].startsWith('/') || p[0].includes(':') || p[0].includes('\\'));
check('every line is a Poly Haven file with its size and checksum, in its own folder', !badLine, badLine && badLine.join(' '));
check('no file is listed twice', paths.size === list.length);
const mb = list.reduce((a, p) => a + +p[2], 0) / 1e6;
check('the download is a sensible size (100 to 400 MB)', mb > 100 && mb < 400, mb.toFixed(0) + ' MB');
const noModel = Object.entries(json.models).filter(([, m]) => ![...paths].some(p => p.startsWith(`models/${m.id}/`) && p.endsWith('.gltf'))).map(([k]) => k);
check('every model the rooms use is in it', !noModel.length, noModel.join(' '));
const noBin = Object.values(json.models).filter(m => ![...paths].some(p => p.startsWith(`models/${m.id}/`) && p.endsWith('.bin'))).map(m => m.id);
check('with its geometry', !noBin.length, noBin.join(' '));
const noMap = Object.entries(json.surfaces).flatMap(([k, s]) => Object.values(s.maps).filter(m => !paths.has(m)).map(m => k + ': ' + m));
check('and every texture of the walls and floors', !noMap.length, noMap.slice(0, 5).join(' '));
const used = new Set([...Object.values(json.models).map(m => `models/${m.id}/`), ...Object.values(json.surfaces).flatMap(s => Object.values(s.maps))]);
const extra = [...paths].filter(p => ![...used].some(u => p === u || (u.endsWith('/') && p.startsWith(u))));
check('and nothing the rooms do not use', !extra.length, extra.slice(0, 5).join(' '));

console.log('the rooms');
const cpp = fs.readFileSync(CPP, 'utf8');
const handled = new Set([...cpp.matchAll(/Is\(S(?:pot)?\.Kind, "(\w+)"\)/g)].map(m => m[1]));
for (const R of rooms) {
  const kinds = R.spots.map(s => s.kind);
  const pieces = Object.keys(R.pieces).filter(k => R.pieces[k].length);
  check(`${R.name}: it has a floor, walls and a ceiling`, ['floor', 'ceiling'].every(p => pieces.includes(p)) && pieces.filter(p => p.startsWith('wall')).length >= 4, pieces.join(' '));
  check(`${R.name}: it has a way out, by the door`, kinds.includes('exit') && R.spots.find(s => s.kind === 'exit').at[0] < 200);
  const unknown = kinds.filter(k => !handled.has(k));
  check(`${R.name}: the game knows every spot in it`, !unknown.length, unknown.join(' '));
  const inside = (p, m = 0) => p[0] > m && p[0] < R.d - m && Math.abs(p[1]) < R.w / 2 - m;
  check(`${R.name}: you come in standing inside it, and every spot is inside it`, inside(R.spawn.at, 30) && R.spots.every(s => inside(s.at)), JSON.stringify(R.spawn.at));
  const inBlock = R.blocks.filter(b => b.kind === 1).some(b => R.spawn.at[0] > b.min[0] && R.spawn.at[0] < b.max[0] && R.spawn.at[1] > b.min[1] && R.spawn.at[1] < b.max[1]);
  check(`${R.name}: not inside the furniture`, !inBlock);
  check(`${R.name}: it has lights`, R.lamps.length >= 3 && R.lamps.every(l => l.lm > 0 && l.k >= 1500 && l.k <= 12000));
  check(`${R.name}: with sensible things in it`, R.props.length > 20 && R.props.every(p => p.at.every(Number.isFinite) && p.scale.every(s => s > 0) && json.models[p.key]), R.props.length);
}
const byKind = k => rooms.find(R => R.kind === k).spots.map(s => s.kind);
check('the shop has a counter and a clerk', byKind('shop').includes('counter') && byKind('shop').includes('clerk'));
check('the flat has a bed and a fridge', byKind('home').includes('bed') && byKind('home').includes('fridge'));
check('the gym has things to train on', ['bag', 'speedbag', 'weights'].every(k => byKind('gym').includes(k)));
check('the garage has a space for the car', byKind('garage').includes('park'));
check('the bank has a teller\'s window and a teller', byKind('bank').includes('teller') && byKind('bank').includes('clerk'));

console.log('the C++');
const bare = header.match(/[^\w.]\d+f\b/);
check('no number in the header is written as "1f"', !bare, bare && bare[0]);
const cxx = ['g++', 'clang++'].find(has);
if (cxx) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'interiors-'));
  const main = path.join(dir, 'main.cpp');
  fs.writeFileSync(main, `#define UE_ARRAY_COUNT(a) int(sizeof(a) / sizeof((a)[0]))\n#include "${DATA_H.replace(/\\/g, '/')}"\n`
    + 'int main() { int n = 0; for (const auto& R : SunsetInteriorData::Rooms) n += R.NumProps + R.NumSpots; return n > 0 ? 0 : 1; }\n');
  const r = spawnSync(cxx, ['-std=c++17', '-Wall', '-Werror', '-Wno-unused-variable', '-o', path.join(dir, 'a.out'), main], { encoding: 'utf8' });
  check(`the header compiles (${cxx})`, r.status === 0, (r.stderr || '').split('\n').slice(0, 4).join(' | '));
  if (r.status === 0) check('and every room has things and spots', spawnSync(path.join(dir, 'a.out')).status === 0);
  fs.rmSync(dir, { recursive: true, force: true });
} else console.log('  skip  no C++ compiler here');

console.log(failed ? `\n${failed} FAILED` : '\nall passed');
process.exit(failed ? 1 : 0);
