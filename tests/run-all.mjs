// Runs every test file, one after another, and says at the end which of them failed.
// (They used to be chained with &&, which stops at the first failure: one check that failed only on the build server hid the three files after it,
// which were then never run there.)   npm test                                 every file
//                                     node tests/run-all.mjs melee brawl       just those
//                                     node tests/run-all.mjs --group 2/7       the second of the seven groups below (what the build server runs)
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const FILES = ['walls', 'hostage', 'search', 'steps', 'doors', 'robbery', 'shops', 'perf', 'map', 'sites', 'bigmap', 'bench', 'audio', 'smoke', 'cars', 'graphics', 'bridges', 'water', 'rooms', 'furniture', 'melee', 'moves', 'gym', 'buildings', 'dealer', 'stop', 'police', 'rides', 'roofs', 'anycar', 'brawl', 'heist', 'story', 'wrecks', 'newcity', 'weather', 'patrols', 'life', 'gunshop', 'street', 'input', 'launcher', 'unrealcode', 'interiors', 'towns', 'talk'];
// Not run by npm test, only when named (they take a long while):   node tests/run-all.mjs soak
const ALONE = ['soak'];
// The build server (.github/workflows/web-tests.yml) runs the files in these groups side by side, one job for each. All of them in one job took longer
// than its 45 minutes: from the 4th of December every run there was cancelled part way through, and the last 28 files were never run there at all.
// The numbers are how many seconds each file took on the build server (11 December 2026); keep the groups about even (each is nine to eleven minutes,
// and robbery on its own is the longest). A file in FILES that is in no group is run by the last group, so a new test file is never left out (but put
// it in a group, to keep them even).
const GROUPS = [
  ['robbery'],                                                                       // 674
  ['smoke', 'melee', 'walls', 'stop', 'rides', 'rooms', 'roofs', 'perf', 'furniture'],            // 348, 44, 41, 35, 33, 29, 39, 0, 45
  ['input', 'bench', 'heist', 'brawl', 'wrecks', 'interiors', 'towns', 'talk'],      // 408, 62, 56, 38, 36, 1, 15, 1
  ['bigmap', 'street', 'sites', 'doors', 'search', 'police', 'unrealcode'],          // 264, 122, 112, 65, 42, 38, 2
  ['graphics', 'weather', 'life', 'gunshop', 'anycar'],                              // 241, 174, 79, 68, 47
  ['steps', 'dealer', 'newcity', 'patrols', 'map', 'buildings', 'moves', 'water'],   // 178, 94, 81, 64, 59, 39, 36, 32
  ['shops', 'launcher', 'audio', 'gym', 'hostage', 'story', 'cars', 'bridges'],      // 178, 116, 66, 58, 40, 37, 39, 60
];

// Every test file here is run by npm test (or named in ALONE), and every name in a group is a test file, in that one group only.
const onDisk = fs.readdirSync(here).filter(f => f.endsWith('.mjs') && f !== 'lib.mjs' && f !== 'run-all.mjs').map(f => f.slice(0, -4)), grouped = GROUPS.flat();
const wrong = [
  ...onDisk.filter(n => !FILES.includes(n) && !ALONE.includes(n)).map(n => `tests/${n}.mjs is in neither FILES nor ALONE in tests/run-all.mjs, so nothing would ever run it`),
  ...[...FILES, ...ALONE].filter(n => !onDisk.includes(n)).map(n => `${n} is in tests/run-all.mjs but there is no tests/${n}.mjs`),
  ...grouped.filter(n => !FILES.includes(n)).map(n => `${n} is in GROUPS but not in FILES`),
  ...grouped.filter((n, i) => grouped.indexOf(n) !== i).map(n => `${n} is in more than one group`),
];
if (wrong.length) { console.error(wrong.join('\n')); process.exit(2); }

let want = process.argv.slice(2), label = '';
const gi = want.indexOf('--group');
if (gi >= 0) {
  // --group i/n: the i-th group of n (n is the number of jobs the workflow runs, so a group added here and not there, or there and not here, is noticed).
  const [i, n] = String(want[gi + 1]).split('/').map(Number);
  if (n !== GROUPS.length || !(i >= 1 && i <= n)) { console.error(`--group ${want[gi + 1]}: there are ${GROUPS.length} groups in tests/run-all.mjs (the workflow's matrix must have one job for each)`); process.exit(2); }
  const rest = FILES.filter(f => !grouped.includes(f));
  want = i === n ? [...GROUPS[i - 1], ...rest] : GROUPS[i - 1]; label = ` (group ${i} of ${n})`;
  if (i === n && rest.length) console.log(`(in no group, so run in this last one: ${rest.join(', ')})`);
}
const unknown = want.filter(n => !FILES.includes(n) && !ALONE.includes(n));
if (unknown.length) { console.error('no such test file: ' + unknown.join(', ') + '   (there are: ' + FILES.join(', ') + '; and on their own: ' + ALONE.join(', ') + ')'); process.exit(2); }

// One file. One still running after half an hour is stopped (as by Ctrl-C, which Playwright answers by closing its browser) and counts as failed: one
// that hung on the build server would otherwise run on to the job's time limit, and the files after it would get no result at all.
const LIMIT = 30 * 60e3;
const run = file => new Promise(done => {
  const c = spawn(process.execPath, [file], { stdio: 'inherit' }); let late = false, over = false;
  const end = ok => { if (over) return; over = true; clearTimeout(timer); done({ ok: ok && !late, late }); };
  const timer = setTimeout(() => { late = true; c.kill('SIGINT'); setTimeout(() => c.kill('SIGKILL'), 30e3).unref(); }, LIMIT);
  c.on('error', () => end(false));                                    // (could not start: not a pass)
  c.on('close', code => end(code === 0));                             // (killed by a signal: code is null, not a pass)
});

const failed = [], rows = [], t0 = Date.now();
for (const name of want.length ? want : FILES) {
  const t = Date.now();
  console.log(`\n===== ${name} =====`);
  const r = await run(path.join(here, name + '.mjs')), s = Math.round((Date.now() - t) / 1000);
  console.log(`===== ${name}: ${r.ok ? 'passed' : 'FAILED'} in ${s} s${r.late ? ` (stopped: still running after ${LIMIT / 60e3} minutes)` : ''} =====`);
  if (!r.ok) failed.push(name);
  rows.push(`| ${name} | ${r.ok ? 'passed' : r.late ? '**FAILED** (stopped after ' + LIMIT / 60e3 + ' min)' : '**FAILED**'} | ${s} s |`);
}
const mins = ((Date.now() - t0) / 60000).toFixed(1);
console.log(failed.length ? `\n${failed.length} TEST FILE${failed.length > 1 ? 'S' : ''} FAILED: ${failed.join(', ')}   (${mins} min)` : `\nevery test file passed   (${mins} min)`);
// On the build server, every file's result in a table on the run's page as well.
if (process.env.GITHUB_STEP_SUMMARY) fs.appendFileSync(process.env.GITHUB_STEP_SUMMARY, `### Test files${label}: ${failed.length ? failed.length + ' failed' : 'all passed'} (${mins} min)\n\n| file | result | time |\n|---|---|---|\n${rows.join('\n')}\n\n`);
process.exit(failed.length ? 1 : 0);
