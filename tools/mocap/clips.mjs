// Adds the moves cut from animation clips to assets/people/moves.json (the ones from the CMU motion capture in it are left as they are):
//   node tools/mocap/clips.mjs <folder with the clips> [<folder for previews>]
// A clip is a .glb with a rigged figure and one animation: here motion-captured clips of the animation library that comes with Higgsfield's 3D rigging, put on
// a plain figure made for this (the same clips unreal/tools/clip_to_move.py cuts for the Unreal version). Only how the body turns is kept, fitted to the
// game's own people (page.js: loadClip); nothing of the figure. With a folder for previews it also draws each move as a strip of poses.
//
// Each (they were made facing the other one, and stay turned that way): file, from / to (seconds in it), hit (seconds into the move at which a blow lands), hop (the times between
// which the game itself takes the body up: a real jump), gait (a walk or a run: it goes round, evenly), turn (radians to the left), side (how much of its way to the side is kept: 0 goes straight at whoever it is meant for).
import fs from 'node:fs';
import path from 'node:path';
import { open, ROOT } from './lib.mjs';

export const CLIPS = {
  // ---- fists
  leadjab:   { file: 'jab', from: 0.12, to: 1.25, turn: 0.175, hit: [0.405], use: 'a left jab, stepping into it from the guard' },
  leadhook:  { file: 'hook', from: 0.05, to: 0.95, hit: [0.235], use: 'a left hook across, the hips behind it' },
  uppercut:  { file: 'uppercut', from: 0.12, to: 1.0, turn: 0.175, hit: [0.55], use: 'a right uppercut, up from the hip' },
  elbow:     { file: 'elbow', from: 0.95, to: 2.0, hit: [0.324], use: 'a right elbow' },
  flurry:    { file: 'combo', from: 0.3, to: 2.05, hit: [0.3, 0.82, 1.0], use: 'several punches one after another' },
  // ---- feet
  pushkick:  { file: 'pushkick', from: 0.1, to: 1.15, hit: [0.44], use: 'a front kick with the sole, leaning back' },
  highkick:  { file: 'highkick', from: 0.45, to: 1.42, hit: [0.55], use: 'a high right kick, over the shoulder' },
  kneekick:  { file: 'knee', from: 0.4, to: 1.55, hit: [0.5], use: 'a step in and a right knee' },
  spinkick:  { file: 'roundhouse', from: 0.95, to: 1.95, side: 0, hit: [0.475], use: 'a jumping kick, spinning right round' },
  // ---- getting about
  leap:      { file: 'jump', from: 0.44, to: 1.36, hop: [0.5, 1.1], use: 'a jump straight up, and landing' },
  leap_run:  { file: 'vault', from: 0.04, to: 0.74, hop: [0.06, 0.6], use: 'a running jump, or over something low with a hand on it' },
  dive:      { file: 'runjump', from: 0.45, to: 2.2, use: 'a dive into a roll' },
  roll:      { file: 'roll', from: 0.42, to: 1.72, use: 'a roll along the floor' },
  // ---- with a gun
  quickdraw: { file: 'quickdraw', from: 1.95, to: 2.85, use: 'the pistol snatched from the hip and up' },
  gun_run:   { file: 'runshoot', from: 0, to: 0.7, loop: true, gait: true, use: 'running with a gun up (the legs)' },
  gun_walk:  { file: 'walkshoot', from: 0, to: 3.3, loop: true, gait: true, use: 'walking with a gun up (the legs)' },
};

if (process.argv[1] && import.meta.url === new URL('file://' + path.resolve(process.argv[1])).href) {
  const from = process.argv[2], prev = process.argv[3], file = path.join(ROOT, 'assets', 'people', 'moves.json');
  if (!from) { console.log('node tools/mocap/clips.mjs <folder with the clips> [<folder for previews>]'); process.exit(1); }
  if (prev) fs.mkdirSync(prev, { recursive: true });
  const out = JSON.parse(fs.readFileSync(file, 'utf8')), S = await open(), got = new Set();
  for (const [name, m] of Object.entries(CLIPS)) {
    if (!got.has(m.file)) { await S.page.evaluate(([n, t]) => window.loadClip(n, t), [m.file, fs.readFileSync(path.join(from, m.file + '.glb')).toString('base64')]); got.add(m.file); }
    const c = await S.page.evaluate(seg => window.cut({ face: 'clip', ...seg }), m);
    out.clips[name] = { frames: c.frames, dur: c.dur, q: c.q, pos: c.pos, root: c.root, hit: m.hit || [], loop: !!m.loop, travel: c.travel, lie: c.lie, end: c.end, ...(m.gait ? { stride: c.stride, tR: c.tR } : {}) };
    console.log(`${name.padEnd(10)} ${c.dur.toFixed(2)} s  travel ${c.travel.map(v => v.toFixed(2)).join(',')} m${m.gait ? `  stride ${c.stride} m, right foot forward at ${c.tR}` : ''}`);
    if (prev) {
      const N = 11, items = []; for (let k = 0; k < N; k++) items.push({ clip: c, t: c.dur * k / (N - 1), yaw: Math.PI / 2, keepTravel: false });
      if (m.hit) for (const h of m.hit) items.push({ clip: c, t: h, yaw: 0, keepTravel: false });
      await S.page.evaluate(([it]) => window.strip(it, 'side'), [items]); await S.page.screenshot({ path: path.join(prev, name + '.png') });
    }
  }
  out.clipsFrom = "tools/mocap/clips.mjs, motion-captured clips of the animation library of Higgsfield's 3D rigging";
  fs.writeFileSync(file, JSON.stringify(out));
  console.log(`wrote assets/people/moves.json: ${Object.keys(out.clips).length} moves, ${(fs.statSync(file).size / 1024).toFixed(0)} KB`);
  await S.close(); if (S.errors.length) { console.log('page errors: ' + S.errors.join(' | ')); process.exit(1); }
}
