// The towns outside the city in the Unreal version (PALMERA KEY and COYOTE WELLS), checked without Unreal:
//   1. SunsetCityAreaData.h is what unreal/tools/interiors/areas.mjs makes, and it compiles when there is a C++ compiler.
//   2. A walker goes out from where the taxi stops, over the ground, the slopes and the steps, stopped by what the game is stopped by: it gets to
//      every door, and never out of the town.
//   3. The people's rounds go through nothing; the parked cars have room and stand on flat ground; every kind of place is in each town.
//   4. Every model and piece a town uses is one that is made or downloaded; the towns are inside what Unreal lets a player walk in.
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const SOURCE = path.join(ROOT, 'unreal/Plugins/SunsetCityGame/Source/SunsetCityGame/Private');
let failed = 0;
const check = (name, ok, info = '') => { if (!ok) failed++; console.log((ok ? '  ok   ' : '  FAIL ') + name + (info && !ok ? '  -> ' + info : '')); };
const has = cmd => spawnSync(cmd, ['--version'], { stdio: 'ignore' }).status === 0;

const { everything } = await import(path.join(ROOT, 'unreal/tools/interiors/rooms.mjs'));
const { areas, parts, json, areaHeader, rooms, street } = await everything();
const header = fs.readFileSync(path.join(SOURCE, 'SunsetCityAreaData.h'), 'utf8'), cpp = fs.readFileSync(path.join(SOURCE, 'SunsetCityAreas.cpp'), 'utf8');
const number = name => +(cpp.match(new RegExp(`\\b${name} = ([\\d.]+)f?\\b`)) || [])[1];

console.log('the data');
check('SunsetCityAreaData.h is what areas.mjs makes', header === areaHeader, 'run: node unreal/tools/interiors/rooms.mjs');
const FROM = number('FromCity'), WADE = number('Wade');
check('the towns are where Unreal lets a player be (10.4 km either way), and far from the city', FROM > 500000 && WADE > 50 && areas.every(R => R.span.every(v => FROM + Math.abs(v) < 1040000)), `${FROM}`);
const cxx = ['g++', 'clang++'].find(has);
if (cxx) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'towns-')), main = path.join(dir, 'main.cpp');
  fs.writeFileSync(main, `#define UE_ARRAY_COUNT(a) int(sizeof(a) / sizeof((a)[0]))\n#include "${path.join(SOURCE, 'SunsetCityAreaData.h').replace(/\\/g, '/')}"\n`
    + 'int main() { int bad = 0; for (const auto& A : SunsetAreaData::Areas) { if (A.NumDoors < 1 || A.NumPieces < 1 || A.Ground.NX < 2) ++bad; for (int i = 0; i < A.NumWalks; ++i) if (A.Walks[i].Num < 3) ++bad; } return bad; }\n');
  const r = spawnSync(cxx, ['-std=c++17', '-Wall', '-Werror', '-Wno-unused-variable', '-o', path.join(dir, 'a.out'), main], { encoding: 'utf8' });
  check(`the header compiles (${cxx})`, r.status === 0, (r.stderr || '').split('\n').slice(0, 4).join(' | '));
  if (r.status === 0) check('and every town has its doors, its ground and its walks', spawnSync(path.join(dir, 'a.out')).status === 0);
  fs.rmSync(dir, { recursive: true, force: true });
} else console.log('  skip  no C++ compiler here');

const madeParts = new Set(Object.keys(parts.pieces).filter(k => parts.pieces[k].length)), kinds = rooms.map(R => R.kind), frontKinds = street.map(F => F.kind);
const STEP = 45, TALL = 184, WIDE = 34, CELL = 40;          // (cm: how high a step the player takes, how tall and how wide they are, how finely the ground is walked)

for (const R of areas) {
  console.log(R.title);
  const g = R.grounds[0], low = R.sea === undefined ? -1e9 : R.sea - WADE;
  const floor = (x, y) => Math.max(g.at(x, y), low);
  // what is near a place: the boxes, by 5 m squares
  const B = 500, near = new Map();
  for (const b of R.blocks) for (let i = Math.floor((b.min[0] - 60) / B); i <= Math.floor((b.max[0] + 60) / B); i++) for (let j = Math.floor((b.min[1] - 60) / B); j <= Math.floor((b.max[1] + 60) / B); j++) {
    const k = i * 100000 + j; if (!near.has(k)) near.set(k, []); near.get(k).push(b);
  }
  const boxes = (x, y) => near.get(Math.floor(x / B) * 100000 + Math.floor(y / B)) || [];
  const slopes = R.ramps.flatMap(([a, b, c, d]) => [[a, b, c], [a, c, d]]);
  const slopeAt = (x, y, [a, b, c]) => {
    const D = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]), u = ((b[1] - c[1]) * (x - c[0]) + (c[0] - b[0]) * (y - c[1])) / D, v = ((c[1] - a[1]) * (x - c[0]) + (a[0] - c[0]) * (y - c[1])) / D, w = 1 - u - v;
    return Math.min(u, v, w) < -1e-6 ? null : u * a[2] + v * b[2] + w * c[2];
  };
  // the highest thing to stand on that can be stepped up to from height z
  const standOn = (x, y, z) => {
    let best = floor(x, y); if (best > z + STEP) best = null;
    for (const s of slopes) { const h = slopeAt(x, y, s); if (h !== null && h <= z + STEP && (best === null || h > best)) best = h; }
    for (const b of boxes(x, y)) if (x >= b.min[0] && x <= b.max[0] && y >= b.min[1] && y <= b.max[1] && b.max[2] <= z + STEP && (best === null || b.max[2] > best)) best = b.max[2];
    return best;
  };
  const blocked = (x, y, z, wide = WIDE, from = STEP + 2) => boxes(x, y).some(b => b.max[2] > z + from && b.min[2] < z + TALL && x > b.min[0] - wide && x < b.max[0] + wide && y > b.min[1] - wide && y < b.max[1] + wide);

  const [sx, sy, sz] = R.spawn.at, start = standOn(sx, sy, sz + 5);
  check('you get out of the taxi standing on the ground, with nothing in the way', start !== null && Math.abs(start - sz) < 30 && !blocked(sx, sy, start, 60), `${start} ${sz}`);

  // walk everywhere there is to walk (each square at each height once)
  const seen = new Map(), todo = [[Math.round(sx / CELL), Math.round(sy / CELL), start]], key = (i, j, z) => `${i},${j},${Math.round(z / 60)}`;
  seen.set(key(...todo[0]), start);
  let far = 0;
  while (todo.length) {
    const [i, j, z] = todo.pop();
    for (const [a, b] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const x = (i + a) * CELL, y = (j + b) * CELL, n = standOn(x, y, z);
      if (n === null || blocked(x, y, n) || slopes.some(s => { const h = slopeAt(x, y, s); return h !== null && h > n + 5 && h < n + TALL; })) continue;
      const k = key(i + a, j + b, n);
      if (seen.has(k)) continue;
      seen.set(k, n);
      if (x < R.span[0] - 200 || x > R.span[2] + 200 || y < R.span[1] - 200 || y > R.span[3] + 200) { far++; continue; }
      todo.push([i + a, j + b, n]);
    }
  }
  check('there is a lot of it to walk about in, and no way out of its edges', far === 0 && seen.size * CELL * CELL / 1e10 > 0.03, `${far} out, ${(seen.size * CELL * CELL / 1e10).toFixed(3)} km2`);
  const reached = (x, y, z, within = 60) => { for (let i = Math.round((x - within) / CELL); i <= Math.round((x + within) / CELL); i++) for (let j = Math.round((y - within) / CELL); j <= Math.round((y + within) / CELL); j++) for (const d of [-1, 0, 1]) { const h = seen.get(`${i},${j},${Math.round(z / 60) + d}`); if (h !== undefined && Math.abs(h - z) < 40) return true; } return false; };

  const cut = R.doors.filter(d => { const a = d.yaw * Math.PI / 180, x = d.at[0] - 130 * Math.cos(a), y = d.at[1] - 130 * Math.sin(a); return !reached(x, y, d.at[2]); });
  check(`all ${R.doors.length} doors can be walked up to`, !cut.length, cut.map(d => `${d.kind} ${d.at}`).join(' | '));
  const loose = R.doors.filter(d => { const a = d.yaw * Math.PI / 180, x = d.at[0] + 25 * Math.cos(a), y = d.at[1] + 25 * Math.sin(a); return !boxes(x, y).some(b => b.kind === 0 && x > b.min[0] - 1 && x < b.max[0] + 1 && y > b.min[1] - 1 && y < b.max[1] + 1 && b.max[2] > d.at[2] + 230); });
  check('each in the wall of a building', !loose.length, loose.map(d => `${d.kind} ${d.at}`).join(' | '));
  const crowd = R.doors.filter((d, i) => R.doors.some((e, k) => k > i && Math.hypot(d.at[0] - e.at[0], d.at[1] - e.at[1]) < 0.5 * (street.find(F => F.kind === d.front).w + street.find(F => F.kind === e.front).w)));
  check('no two of their fronts in each other', !crowd.length, crowd.map(d => `${d.kind} ${d.at}`).join(' | '));
  check('with a room behind each, and a front we have', R.doors.every(d => kinds.includes(d.kind) && frontKinds.includes(d.front)));
  check('every kind of place to go into is there', kinds.every(k => R.doors.some(d => d.kind === k)), kinds.filter(k => !R.doors.some(d => d.kind === k)).join(' '));

  const bumps = [];
  R.walks.forEach((w, n) => w.at.forEach((p, i) => {
    const q = w.at[(i + 1) % w.at.length], l = Math.hypot(q[0] - p[0], q[1] - p[1]);
    for (let s = 0; s <= l; s += 40) {
      const x = p[0] + (q[0] - p[0]) * s / l, y = p[1] + (q[1] - p[1]) * s / l, z = p[2] + (q[2] - p[2]) * s / l, h = standOn(x, y, z + 20);
      if (h === null || Math.abs(h - z) > 60 || blocked(x, y, h, 28)) { const by = h === null ? null : boxes(x, y).find(b => b.max[2] > h + STEP + 2 && b.min[2] < h + TALL && x > b.min[0] - 28 && x < b.max[0] + 28 && y > b.min[1] - 28 && y < b.max[1] + 28); bumps.push(`walk ${n} at ${x.toFixed(0)},${y.toFixed(0)} (ground ${h === null ? '-' : h.toFixed(0)}, walk ${z.toFixed(0)}${by ? `, box ${by.min.map(Math.round)} to ${by.max.map(Math.round)}` : ''})`); if (bumps.length > 40) break; }
    }
  }));
  check(`the ${R.walks.length} rounds people walk go through nothing`, R.walks.length > 2 && !bumps.length, bumps.slice(0, 12).join(' | '));

  const tight = R.cars.filter(c => {
    const a = c.yaw * Math.PI / 180, spots = [];
    for (let u = -250; u <= 250; u += 50) for (let v = -100; v <= 100; v += 50) spots.push([c.at[0] + u * Math.cos(a) - v * Math.sin(a), c.at[1] + u * Math.sin(a) + v * Math.cos(a)]);
    const hs = spots.map(([x, y]) => standOn(x, y, c.at[2] + 10));
    return hs.some(h => h === null) || Math.max(...hs) - Math.min(...hs) > 25 || Math.abs(hs[0] - c.at[2]) > 45 || spots.some(([x, y]) => blocked(x, y, c.at[2], 5, 30));
  });
  check(`the ${R.cars.length} parked cars have room, on flat ground`, !tight.length, tight.map(c => c.at.join(',')).join(' | '));

  const missing = [...R.props.filter(p => (p.part ? !madeParts.has(p.part) && !madeParts.has(String(p.token || '').replace(/^SCR_area_parts_|_X$/g, '')) : !json.models[p.key])).map(p => p.key || p.token || p.part),
    ...R.spins.flatMap(s => [...s.parts, ...s.hang]).filter(k => !madeParts.has(k)), ...R.bobs.filter(b => (b.prop ? !json.models[b.prop] : !madeParts.has(b.part))).map(b => b.prop || b.part)];
  check('everything that stands, turns or floats there is a model we have', !missing.length, [...new Set(missing)].join(' '));
}

console.log(failed ? `\n${failed} FAILED` : '\nall passed');
process.exit(failed ? 1 : 0);
