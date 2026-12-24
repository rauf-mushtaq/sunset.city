// The player on foot: a character you walk, run, sprint, crouch and jump with, who gets in and out of the car. This file has the
// movement (camera-relative, with collisions against buildings, poles, parked cars and traffic), the animation and the third-person
// camera. The figure itself is in person.js.
import * as THREE from 'three';
import { onRoof, clampRoof, toWorld } from './roofs.js';
import { blobTex } from './textures.js';
import { animate, buildRig, PERSON_H, exercisePose, getOutPose, drawWeight } from './person.js';
import { makeSmoothFigure } from './figure.js';
import { loadPerson, personKey, COPS, PEDS } from './people.js';
import { Mocap } from './mocap.js';
import { Moves } from './moves.js';
import { Body } from './body.js';
import { groundAt, isWater, coastX, WORLD_LIM, QUAYS, onQuay } from './world.js';
import { pushFromWater } from './rivercourse.js';
import { queryColliders, EDGE, padAt } from './city.js';
import { clamp, damp, lerp, wrapAngle } from './util.js';

// Everything that is seen from inside a building (camera layer 1) is also on the default layer: the character, the guns and the sparks are the same
// objects in the street and in a shop; the city is on layer 0 only and the rooms on layer 1 only (see interior.js).
export const lay1 = o => { o.traverse(c => c.layers.enable(1)); return o; };
export const SPEED = { walk: 1.9, jog: 3.9, sprint: 6.7, crouch: 1.45, gun: 3.1 };          // (gun: running with a gun up)
const RAD = 0.34, GRAV = 15, JUMP = 5.0, NOMOVE = { mx: 0, my: 0, sprint: false, jump: false, crouch: false };
// On a roof the solid things are its lift room (on a turned roof of the new city, a circle round it) and whatever stands on it (a helicopter: main.js
// puts its body in roof.things as circles).
const _rg = { y: 0, kind: 'tile', grass: false };
const _pg = { y: 0, kind: 'tile', grass: false, mu: 1, drag: 0 };          // (the ground on a step: stone)
function roofSolids(R, out) { out.length = 0; if (R.hut) { if (R.frame) { const [x, z] = toWorld(R, (R.hut.x0 + R.hut.x1) / 2, (R.hut.z0 + R.hut.z1) / 2); out.push({ type: 'circ', x, z, r: 2.0 }); } else out.push({ type: 'box', x0: R.hut.x0, x1: R.hut.x1, z0: R.hut.z0, z1: R.hut.z1 }); } if (R.things) for (const t of R.things) out.push(t); return out; }
const found = [], _fp = new THREE.Vector3(), _kv = new THREE.Vector3(), _kk = new THREE.Vector3();
const FISTS = /^(jab|cross|hook|body|haymaker|combo|guard|lead|uppercut|elbow|flurry)/, ROLL = /^(roll|dive)$/, LEAP = /^leap/;
// Something low right ahead that can be gone over: 'car', 'low' (a bin, a bench, a hydrant, a barrier) or null. (The officers use it too.)
export function climbable(x, z, ax, az, obstacles) {
  const px = x + ax * 0.9, pz = z + az * 0.9;
  if (obstacles) for (const o of obstacles(px, pz)) if (o.r >= 0.8 && Math.hypot(o.x - px, o.z - pz) < o.r + 0.6) return 'car';
  queryColliders(px, pz, 0.8, found);
  for (const c of found) {
    if (c.type !== 'circ' || Math.hypot(c.x - px, c.z - pz) > c.r + 0.6) continue;
    if (c.brk ? (c.brk.kind === 'bin' || c.brk.kind === 'bench' || c.brk.kind === 'hydrant') : (c.r >= 0.75 && c.r <= 1.05)) return 'low';
  }
  return null;
}

let blobMat = null, blobGeo = null, darkMap = null;
// Contact shadows: on (interior.js, indoors, where the light is mostly the room's soft all-round light and casts almost no shadow; and wherever there are
// no shadow maps at all, main.js) the soft patch under a person is darker, and each foot has its own small dark patch where it is on the floor.
export const CONTACT = { in: false, noMaps: false };
const _ft = new THREE.Vector3(), _tt = new THREE.Vector3();
export class Walker {
  // opts.lite: for the police officers: no made-up stand-in figure, just the bare stick skeleton that animates the real model.
  constructor(scene, outfit = 'street', opts = {}) {
    this.rig = opts.lite ? Object.assign(buildRig(null, null, false), { meshes: [] }) : makeSmoothFigure(outfit); this.mesh = this.rig.root; this.mesh.visible = false; scene.add(this.mesh);
    // A soft contact shadow, so the feet sit on the ground even with shadow maps off.
    if (!blobMat) { blobGeo = new THREE.PlaneGeometry(1.1, 1.1).rotateX(-Math.PI / 2); blobMat = new THREE.MeshBasicMaterial({ map: blobTex(), transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }); }
    this.blob = new THREE.Mesh(blobGeo, blobMat.clone()); this.blob.material.map = blobMat.map;
    this.blob.renderOrder = 3; this.blob.visible = false; scene.add(this.blob); this.lite = !!opts.lite;
    this.active = false;
    this.x = 0; this.z = 0; this.y = 0; this.h = 0; this.vx = 0; this.vz = 0; this.vy = 0; this.speed = 0; this.phase = 0; this.t = Math.random() * 10;
    this.crouch = 0; this.crouching = false; this.run = 0; this.air = 0; this.grounded = true; this.turn = 0; this.look = 0;
    this.down = 0; this.downT = 0; this.stepAcc = 0; this.jumpHeld = false; this.sight = 110; this.onFoot = true;
    this.kind = 'asphalt'; this.px = 0; this.pz = 0; this.onStep = null; this.person = null;
    this.noClip = false;                                              // (true while an officer vaults an obstacle)
    this.vault = null; this.ray = null;                               // (going over something: { t, vx, vz }; ray: how far it is to a wall (police.js raycastStatic), set for the player)
    this.sprintAgo = 9; this.gunW = 0; this.gunRun = 0; this.legsYaw = 0; this.backing = false;          // (moving with a gun up: how much, walking 0 or running 1, which way the legs go)
    this.arms = null; this.faceYaw = null; this.placeWeapon = null;      // (a weapon in hand: see weapons.js)
    this.melee = null; this.meleeYaw = null; this.mw = 0;               // (a blow being thrown: see melee.js)
    this.hands = 0;                                                      // (0..1: hands up, for someone being held up)
 this.gazeAt = null; this.gazeK = 0;          // (someone to look at: the head turns to them, person.headTurn)
    this.captor = 0; this.captive = 0;                                   // (0..1: holding a hostage in front of you; being held as one: heist.js, person.js captorPose)
    this.hold = false; this.treadmill = 0; this.lift = null; this.sprintK = 1; this.loadK = 1; this.ex = null;          // (ex: on a machine or a seat: person.js exercisePose)   // (in a gym, gym.js: held at a machine; running on a treadmill (m/s); curling dumbbells (the curl's phase); and stamina's quicker sprint)
    this.roof = null; this.climbY = null;                                // on a rooftop (roofs.js), or partway up a ladder
    this.interior = null;                                                // inside a building (interior.js): its own floor, walls and ceiling instead of the city's
    lay1(this.mesh); lay1(this.blob);
    this.setOutfit(outfit);
  }
  get bodyY() { return this.y + 0.9; }
  // (in a building: the floor, or the step or gallery under the feet; on a ladder: the rung; on a roof (roofs.js): the roof)
  gnd(x, z) {
    if (this.interior) return this.interior.ground(x, z, this.y);                             // (in a building: the floor, or the step or gallery under the feet)
    if (this.climbY != null) return (_rg.y = this.climbY, _rg);
    if (this.roof) return (_rg.y = this.roof.y, _rg);
    const g = groundAt(x, z), p = padAt(x, z, (Number.isFinite(this.y) ? this.y : g.y) + 0.5);          // (the steps up to a bank: one at a time, as they come)
    if (p != null && p > g.y) { _pg.y = p; return _pg; }
    return g;
  }          // (in a building: the floor, or the step or gallery under the feet)
  worldVel() { return [this.vx, this.vz]; }
  // The character: one of the real people (people.js). The stick figure animates; until the real model has loaded (or if it cannot be loaded)
  // the smooth made-up figure stands in.
  attachPerson(p) {
    if (this.person && this.person !== p) { this.rig.root.remove(this.person.root); if (!this.lite) for (const k in this.person.mats) { const m = this.person.mats[k]; for (const t of [m.map, m.normalMap, m.roughnessMap]) t && t.dispose(); } }
    this.person = p; this.rig.root.add(p.root); lay1(p.root); this.body = new Body(p);
    for (const m of this.rig.meshes) m.visible = false;
    this.pose(0); if (this.onPerson) this.onPerson(p);
  }
  async setOutfit(key) {
    key = this.lite && (COPS[key] || PEDS[key]) ? key : personKey(key); if (this.person && this.person.key === key) return; this.want = key;
    try { const p = await loadPerson(key); if (this.want === key) this.attachPerson(p); } catch (e) { console.warn('character model not loaded', e); }
  }

  // Stand somewhere, facing a way.
  place(x, z, h) {
    const R = this.roof; if (R && !onRoof(R, x, z, 3)) this.roof = null;          // (put somewhere off the roof: back in the street)
    this.climbY = null; this.endVault(); if (this.out) { this.out = null; this.noClip = false; }          // (cut short: walls are solid again)
    this.x = this.px = x; this.z = this.pz = z; this.h = h; this.vx = this.vz = this.vy = 0; this.speed = 0; this.crouch = 0; this.crouching = false; this.down = 0; this.downT = 0;
    if (this.body) { this.body.ragOn = false; this.body.act = null; this.body.old = null; this.body.snapW = 0; this.body.dead = false; }
    this.y = this.gnd(x, z).y; this.grounded = true; this.air = 0; this.phase = 0;
    this.show(true); this.pose(0);
  }
  show(v) { this.active = v; this.mesh.visible = v; this.blob.visible = v; if (!v && this.out) { this.out = null; this.noClip = false; } }

  // ---- Getting out (main.js: leaveCar, leaveCraft) ---------------------------------------------------------------------------------------------
  // Seen doing it, not put down beside it: o: { kind ('car' | 'bike' | 'heli' | 'plane'), seat: { x, y, z } (the hips, seated, in the world), h (the way
  // the seat faces), side: { x, z } (out of the door, level), floor (the height the feet stand on to get up: the road, or the cabin floor), slide (how
  // far across the seat first, towards the door), fz (how far out the feet go down), drop: { v, vy } (from a cabin: the hop down to the ground) }.
  // A car: round to face the door with the legs swung out (0.5 s), up and out over the feet (0.6 s), a step away (0.4 s). The motorbike: the left foot
  // down, the right leg up and back over the seat, a step away. A helicopter or a plane: round, up in the doorway, and a hop down to the ground.
  getOut(o) {
    const bike = o.kind === 'bike', cabin = !!o.drop;
    this.place(o.seat.x, o.seat.z, o.h); this.out = Object.assign({ t: 0, turnT: bike ? 0.4 : 0.5, standT: bike ? 0.75 : 0.62, stepT: cabin ? 0 : 0.42, slide: 0, fz: 0.52 }, o);
    const O = this.out; O.hy = clamp(o.seat.y - o.floor, 0.3, 1.0); O.h1 = bike ? o.h : Math.atan2(o.side.x, o.side.z);
    O.P = { kind: o.kind, a: 0, u: 0, hy: O.hy, fz: O.fz, t: 0 }; O.w = 1;
    this.y = o.floor; this.grounded = true; this.noClip = true; this.outStep(0);
  }
  // Getting in: the same, backwards. A step or two up to the door (turning your back to the seat as you get there), down onto the seat, the legs
  // swung in and round to face ahead; then done() (main.js: the driver takes over).
  getIn(o, done) {
    const from = { x: this.x, z: this.z, h: this.h };
    this.getOut(o); const O = this.out; O.rev = true; O.done = done; O.stepT = 0; O.from = from;
    const tx = o.seat.x + o.side.x * (O.slide + O.fz), tz = o.seat.z + o.side.z * (O.slide + O.fz);
    O.appT = clamp(Math.hypot(tx - from.x, tz - from.z) / 1.3, 0.3, 0.9); O.t = 0; this.x = from.x; this.z = from.z; this.h = from.h; this.outStep(0);
  }
  get gettingOut() { return !!this.out; }
  get gettingIn() { return !!(this.out && this.out.rev); }
  outStep(dt) {
    const O = this.out, P = O.P; O.t += dt; this.t += dt; P.t = this.t; this.px = this.x; this.pz = this.z;
    const T1 = O.turnT, T2 = T1 + O.standT, bike = O.kind === 'bike';
    if (O.rev) {
      if (O.t < O.appT) {
        // Walking up to the door: the recorded walk, turning round at the end, the get-in pose taking over.
        const k = clamp(O.t / O.appT, 0, 1), ek = k * k * (3 - 2 * k), tx = O.seat.x + O.side.x * (O.slide + O.fz), tz = O.seat.z + O.side.z * (O.slide + O.fz);
        this.x = O.from.x + (tx - O.from.x) * ek; this.z = O.from.z + (tz - O.from.z) * ek; this.y = O.floor;
        const toward = Math.atan2(tx - O.from.x, tz - O.from.z), far = Math.hypot(tx - O.from.x, tz - O.from.z) > 0.3;
        this.h = k < 0.55 && far ? O.from.h + wrapAngle(toward - O.from.h) * clamp(k / 0.25, 0, 1) : (far ? toward : O.from.h) + wrapAngle(O.h1 - (far ? toward : O.from.h)) * clamp((k - (far ? 0.55 : 0)) / (far ? 0.45 : 1), 0, 1);
        this.speed = far ? 1.2 * Math.sin(Math.PI * Math.min(1, k * 1.05)) + 0.1 : 0; this.phase += this.speed * dt / (Mocap.ready ? Mocap.strideAt(Math.max(0.3, this.speed)) : 1.35) * Math.PI * 2;
        this.vs = this.speed; this.vx = this.vz = this.vy = 0; this.down = 0; this.crouch = 0; this.air = 0;
        P.a = 1; P.u = 1; O.w = clamp((k - 0.5) / 0.5, 0, 1);
        this.pose(dt); return;
      }
      const te = Math.max(0, T2 - (O.t - O.appT)), a = clamp(te / T1, 0, 1), u = clamp((te - T1) / O.standT, 0, 1), ea = a * a * (3 - 2 * a), eu = u * u * (3 - 2 * u);
      P.a = a; P.u = u; O.w = 1; this.speed = this.vs = 0; this.vx = this.vz = this.vy = 0;
      this.h = O.h + wrapAngle(O.h1 - O.h) * ea;
      const across = O.slide * ea + (bike ? 0.5 * eu : O.fz * eu);
      this.x = O.seat.x + O.side.x * across; this.z = O.seat.z + O.side.z * across; this.y = O.floor;
      if (te <= 0) { const d = O.done; this.out = null; this.noClip = false; this.pose(dt); if (d) d(); return; }
      this.pose(dt); return;
    }
    const a = clamp(O.t / T1, 0, 1), u = clamp((O.t - T1) / O.standT, 0, 1), s = O.stepT > 0 ? clamp((O.t - T2) / O.stepT, 0, 1) : 0;
    const ea = a * a * (3 - 2 * a), eu = u * u * (3 - 2 * u);
    P.a = a; P.u = u;
    // Turned round to the door (the bike: still facing ahead); slid across towards it; then the hips come out over the feet (and a step on).
    this.h = O.h + wrapAngle(O.h1 - O.h) * ea;
    const across = O.slide * ea + (bike ? 0.5 * eu : O.fz * eu) + (s > 0 ? 0.45 * s : 0);
    this.x = O.seat.x + O.side.x * across; this.z = O.seat.z + O.side.z * across; this.y = O.floor;
    if (s > 0) { this.speed = 1.1 * Math.sin(Math.PI * Math.min(1, s * 1.1)) + 0.15; this.phase += this.speed * dt / (Mocap.ready ? Mocap.strideAt(Math.max(0.3, this.speed)) : 1.35) * Math.PI * 2; }
    else this.speed = 0;
    this.vs = this.speed; this.vx = this.vz = this.vy = 0; this.down = 0; this.crouch = 0; this.air = 0;
    O.w = 1 - (s > 0 ? clamp(s / 0.45, 0, 1) : 0);                      // (the recorded walk takes over for the step away)
    if (O.t >= T2 + O.stepT) {
      this.out = null; this.noClip = false; this.speed = 0;
      if (O.drop) { const d = O.drop; this.vx = O.side.x * d.v; this.vz = O.side.z * d.v; this.vy = d.vy; this.grounded = false; this.hop = 0.9; }
      else { this.vx = O.side.x * 0.4; this.vz = O.side.z * 0.4; }
    }
    this.pose(dt);
  }

  // Led somewhere (a hostage, held in front of someone: heist.js): put at (x, z) facing h, walking (or backing) as fast as that took them.
  follow(x, z, h, dt) {
    if (!this.active) return;
    if (this.body && this.body.ragOn) { this.ragUpdate(dt); return; }
    this.t += dt; this.px = this.x; this.pz = this.z; this.x = x; this.z = z; this.h = h;
    const mx = x - this.px, mz = z - this.pz, sp = Math.hypot(mx, mz) / Math.max(dt, 1e-4); this.speed = sp < 0.08 ? 0 : Math.min(sp, 4);
    this.vs = damp(this.vs || 0, this.speed, 9, dt); this.vx = this.vz = this.vy = 0; this.down = damp(this.down, 0, 5, dt);
    this.crouching = false; this.crouch = damp(this.crouch, 0, 7, dt); this.run = 0; this.turn = 0; this.air = 0; this.grounded = true;
    const back = mx * Math.sin(h) + mz * Math.cos(h) < -1e-4 ? -1 : 1, stride = Mocap.ready ? Mocap.strideAt(Math.max(0.3, this.vs)) : 1.35;
    this.phase += back * this.speed * dt / stride * Math.PI * 2;
    if (this.body) this.body.tick(dt, this);
    this.y = this.gnd(this.x, this.z).y; this.pose(dt);
  }
  // Knocked flat: flung along (vx, vz) (m/s) and down for a moment (downT; the callers set it very long for someone who is dead). A real person goes limp
  // (the ragdoll: body.js) and gets up with a recorded get-up; o: { vy (upwards), at: where the push lands ('legs' for a car, 'head' for a punch, 'chest',
  // 'pelvis'), hurt (gets up slowly) }. Knocking someone already down pushes the body along the ground.
  knockDown(vx, vz, o = {}) {
    this.endVault();
    if (this.out) { this.out = null; this.noClip = false; }                         // (knocked over getting in or out: that is the end of it)
    const b = this.body;
    if (b && Moves.ready && this.active && b.rag !== false) {
      const sp = Math.hypot(vx, vz), at = o.at || 'chest', vy = o.vy ?? (at === 'legs' ? 1.0 + Math.min(2.2, sp * 0.1) : 1.1);
      const share = at === 'legs' ? 0.42 : 0.4;
      _kv.set(vx * share + this.vx * 0.5, vy, vz * share + this.vz * 0.5); _kk.set(vx * (1 - share) * 1.25, at === 'legs' ? vy * 0.5 : 0.6, vz * (1 - share) * 1.25);
      if (b.ragOn) { if (this.t - (this.pushT ?? -9) > 0.35) { this.pushT = this.t; b.push(_kv, { at, v: _kk }); this.downT = Math.max(this.downT, 1.2); } return; }
      this.mesh.updateMatrixWorld(true);
      if (b.knock(_kv, { at, v: _kk })) { this.downT = 2.4; this.hurtUp = !!o.hurt; this.vx = this.vz = this.vy = 0; this.melee = null; this.meleeYaw = null; this.faceYaw = null; return; }
    }
    if (this.down > 0.3) return;
    this.downT = 2.4; this.vx = vx; this.vz = vz; this.vy = 2.5; this.grounded = false;
  }
  // A recorded move (moves.js): see Body.play. Returns false if there is no real person (or the moves are not loaded).
  play(name, o) { return !!(this.body && this.active && !this.body.ragOn && this.body.play(name, o)); }
  // Rolling along the floor, or diving into it (harder to hit until you are nearly up again).
  get rolling() { const a = this.body && this.body.act; return !!(a && ROLL.test(a.name) && a.t < a.c.dur * 0.8); }
  endVault() { if (this.vault) { this.vault = null; this.noClip = false; } }
  // The jump button: a roll if you are aiming or crouching on the move (a dive into one, if you were sprinting a moment ago); over something low right ahead;
  // else a jump, on the spot or on the run. (wx, wz): the way asked for; mag: how much.
  jumpKey(aiming, wx, wz, mag, obstacles) {
    const b = this.body, real = !!(b && this.person && b.ready('leap')) && !this.captor, sp = Math.hypot(this.vx, this.vz), going = sp > 0.6 || mag > 0.2;
    const ax = mag > 0.2 ? wx : sp > 0.6 ? this.vx / sp : Math.sin(this.h), az = mag > 0.2 ? wz : sp > 0.6 ? this.vz / sp : Math.cos(this.h);
    if (real && going && (aiming || this.crouching)) {
      const dive = this.sprintAgo < 0.45;
      if (b.play(dive ? 'dive' : 'roll', { rate: dive ? 1.15 : 1.2, fade: 0.1, out: 0.25 })) { this.h = Math.atan2(ax, az); this.vx = this.vz = 0; if (this.onStep) this.onStep(0.7, this.kind); return; }
    }
    if (this.crouching) return;
    if (real && going && this.startVault(ax, az, obstacles)) return;
    this.vy = JUMP; this.grounded = false;
    const run = sp > 2.6; if (real) b.play(run ? 'leap_run' : 'leap', { rate: run ? 0.84 : 0.99, fade: 0.07, out: 0.22, lock: false, root: false, under: !!this.arms && this.arms.draw > 0.5 });          // (as long in the air as the jump is)
  }
  // Over a car, a bin, a bench, a barrier: a jump straight ahead that nothing stops, if there is room to land on the other side.
  startVault(ax, az, obstacles) {
    if (!this.ray || this.interior || this.roof || this.climbY != null) return false;
    const what = climbable(this.x, this.z, ax, az, obstacles); if (!what) return false;
    const v = what === 'car' ? 4.3 : 3.7, vy = what === 'car' ? 6.9 : 5.6, T = 2 * vy / GRAV, far = v * T;
    if (this.ray(this.x, this.z, ax, az, far + 0.4) < far + 0.4) return false;
    const lx = this.x + ax * far, lz = this.z + az * far, up = this.gnd(lx, lz).y - this.y;
    if (Math.abs(up) > 0.8 || isWater(lx, lz)) return false;
    if (obstacles) for (const o of obstacles(lx, lz)) if (Math.hypot(o.x - lx, o.z - lz) < o.r + RAD) return false;
    this.vault = { t: 0, vx: ax * v, vz: az * v }; this.noClip = true; this.vy = vy; this.grounded = false; this.h = Math.atan2(ax, az);
    this.body.play('leap_run', { rate: 0.56 / T, fade: 0.08, out: 0.2, lock: false, root: false }); return true;
  }
  get acting() { return !!(this.body && this.body.act); }
  get ragdoll() { return !!(this.body && this.body.ragOn); }
  // Hit, but still standing: a flinch ((dx, dz) the way the blow travels; k how hard).
  flinch(dx, dz, k = 1, head = false) { if (this.body) this.body.flinch(dx, dz, k, this.h, head); }
  // Pushed out of walls, poles and cars (for a body in a ragdoll: a point p and its radius). Returns true if it moved.
  pushOut(p, r) {
    if (this.interior) this.interior.solids(p.x, p.z, r + 1.2, found); else if (this.roof) roofSolids(this.roof, found); else queryColliders(p.x, p.z, r + 1.2, found);
    let moved = false;
    for (const c of found) {
      if (c.pad != null) continue;                                                                  // (steps: the ground's height, not a wall)
      if (c.type === 'box') { const qx = clamp(p.x, c.x0, c.x1), qz = clamp(p.z, c.z0, c.z1), dx = p.x - qx, dz = p.z - qz, d = Math.hypot(dx, dz); if (d >= r || d < 1e-4) continue; p.x += dx / d * (r - d); p.z += dz / d * (r - d); moved = true; }
      else { const dx = p.x - c.x, dz = p.z - c.z, d = Math.hypot(dx, dz), rr = r + c.r; if (d >= rr || d < 1e-5) continue; p.x += dx / d * (rr - d); p.z += dz / d * (rr - d); moved = true; }
    }
    return moved;
  }
  // Knocked over (a ragdoll): the body falls where it falls; the walker follows its hips, and when it has come to rest (and the time down is over) it gets up.
  ragUpdate(dt) {
    const b = this.body; this.t += dt; this.px = this.x; this.pz = this.z;
    if (this.downT < 1e8) this.downT -= dt;
    const asleep = b.settled && this.downT > 1e8;                                   // (dead and still: nothing more to work out)
    if (!asleep) b.ragStep(dt, (x, z) => this.gnd(x, z).y, this._push || (this._push = (p, r) => this.pushOut(p, r)));
    else if (this.slept) { this.blobAt(); return; }
    this.slept = asleep;
    b.pelvis(_fp); this.x = _fp.x; this.z = _fp.z; this.y = this.gnd(this.x, this.z).y;
    this.speed = 0; this.vs = 0; this.down = 1; this.air = 0; this.grounded = true; this.vx = this.vz = this.vy = 0; this.crouching = false; this.crouch = 0;
    if (b.settled && this.downT <= 0) {
      const r = b.getUp(this.hurtUp);
      if (r) { this.h = r.h; this.x = r.x; this.z = r.z; this.y = this.gnd(this.x, this.z).y; }
    }
    this.pose(dt);
  }

  // f: { mx, my (right and forward, -1..1, relative to the camera), sprint, jump, crouch (held) }; camYaw: where the camera looks.
  // obstacles(x, z, out): fills `out` with circles { x, z, r } of cars near a point.
  update(dt, f, camYaw, obstacles) {
    if (!this.active) return;
    if (this.body && this.body.ragOn) { this.ragUpdate(dt); return; }
    if (this.out) { this.outStep(dt); return; }
    if (!Number.isFinite(this.y) || !Number.isFinite(this.vy)) { this.y = this.gnd(this.x, this.z).y; this.vy = 0; this.grounded = true; }          // (never left at a height that is not a number)
    this.t += dt; this.px = this.x; this.pz = this.z; const jumpKey = !!f.jump;
    if (this.vault) { this.vault.t += dt; f = NOMOVE; }
    if (this.hop > 0) { this.hop -= dt; if (this.grounded) this.hop = 0; else f = NOMOVE; }         // (hopping down out of a cabin: no steering in the air)
    const knocked = this.downT > 0; if (knocked) this.downT -= dt;
    // A recorded move that takes over (a blow, getting up): no walking, and the body goes where the move takes it.
    const act = this.body && this.body.act, held = !!(act && act.lock);
    if (held || this.hold) { f = NOMOVE; this.vx *= Math.exp(-12 * dt); this.vz *= Math.exp(-12 * dt); }
    if (act && /^getup/.test(act.name)) this.down = clamp(1 - act.t / act.c.dur * 1.35, 0, 1);
    if (!(act && /^getup/.test(act.name))) this.down = damp(this.down, knocked ? 1 : 0, knocked ? 14 : 5, dt);
    let mx = knocked ? 0 : f.mx, my = knocked ? 0 : f.my; const mag = Math.min(1, Math.hypot(mx, my));
    // Crouch toggles on while held. (Landing from a drop: the knees take it, a dip for a moment.)
    this.crouching = !!f.crouch && !knocked; this.crouch = damp(this.crouch, this.crouching ? 1 : 0, 10, dt);
    if (this.landK > 0) { this.landK = Math.max(0, this.landK - dt * 3); this.crouch = Math.max(this.crouch, Math.sin(Math.PI * (1 - this.landK)) * 0.55 * this.landA); }
    const armed = !!this.arms && this.arms.draw > 0.5, aiming = armed && this.faceYaw != null && !this.vault && !(act && ROLL.test(act.name)), striking = (!!this.melee || held) && this.meleeYaw != null && !aiming;      // (with a gun up you face where it points, and you cannot sprint)
    const sprint = !!f.sprint && !this.crouching && mag > 0.1 && !aiming && !striking;
    this.sprintAgo = sprint || (aiming && f.sprint && this.speed > 2.4) ? 0 : this.sprintAgo + dt;
    // The speed asked for: an analogue stick walks gently and runs fully; the keyboard is a jog; Shift sprints.
    let want = sprint ? SPEED.sprint * this.sprintK : this.crouching ? SPEED.crouch : lerp(SPEED.walk, SPEED.jog, clamp((mag - 0.35) / 0.55, 0, 1));
    want *= (mag > 0.05 ? Math.min(1, mag * 1.6) : 0) * this.loadK;                // (loadK: a heavy bag slows you: heist.js)
    if (striking) want *= this.melee ? (this.melee.kind === 'kick' ? 0.2 : 0.4) : 0; if (aiming) want = Math.min(want, this.crouching ? SPEED.crouch : f.sprint ? SPEED.gun : SPEED.walk * 1.1);
    const sn = Math.sin(camYaw), cs = Math.cos(camYaw);
    let dx = sn * my - cs * mx, dz = cs * my + sn * mx;                  // forward is (sin, cos); right is (-cos, sin)
    const dl = Math.hypot(dx, dz) || 1; dx /= dl; dz /= dl;
    const accel = this.grounded ? 11 : 2.2;
    if (!knocked && this.grounded) { this.vx = damp(this.vx, dx * want, accel, dt); this.vz = damp(this.vz, dz * want, accel, dt); }
    else if (!this.grounded && !knocked) { this.vx = damp(this.vx, dx * want, accel, dt); this.vz = damp(this.vz, dz * want, accel, dt); }
    else { const k = Math.exp(-3.2 * dt); this.vx *= k; this.vz *= k; }
    if (this.vault) { this.vx = this.vault.vx; this.vz = this.vault.vz; }
    // Face the way we are going.
    const sp = Math.hypot(this.vx, this.vz);
    if ((aiming || striking) && !knocked) { const d = wrapAngle((aiming ? this.faceYaw : this.meleeYaw) - this.h); this.h += d * Math.min(1, dt * (aiming ? 13 : 18)); this.turn = damp(this.turn, clamp(d * 0.8, -1, 1), 8, dt); }
    else if (sp > 0.4 && !knocked) { const target = Math.atan2(this.vx, this.vz), d = wrapAngle(target - this.h); this.h += d * Math.min(1, dt * (sprint ? 9 : 12)); this.turn = damp(this.turn, clamp(d * 1.2, -1, 1), 8, dt); }
    else this.turn = damp(this.turn, 0, 8, dt);
    // Jump.
    if (f.jump && !this.jumpHeld && this.grounded && !knocked) this.jumpKey(aiming, dx, dz, mag, obstacles);
    this.jumpHeld = jumpKey;
    // Move in small steps so nothing is skipped over.
    const n = Math.max(1, Math.ceil(sp * dt / 0.12));
    for (let i = 0; i < n; i++) { this.x += this.vx * dt / n; this.z += this.vz * dt / n; if (!this.noClip) this.collide(obstacles); }
    if (this.body) { this.body.tick(dt, this); if (this.body.act && !this.noClip) this.collide(obstacles); }
    this.speed = Math.hypot((this.x - this.px) / dt, (this.z - this.pz) / dt) || 0; if (this.speed < 0.05 || (this.body && this.body.act && this.body.act.lock)) this.speed = 0;
    if (this.treadmill > 0) { this.speed = this.treadmill; this.x = this.px; this.z = this.pz; }          // (running on the spot)
    // Vertical: step onto kerbs, fall off ledges, land.
    const gy = this.gnd(this.x, this.z);
    this.kind = gy.kind || (gy.grass ? 'grass' : 'asphalt');
    if (this.grounded) {
      const dy = gy.y - this.y; this.y = Math.abs(dy) < 0.5 ? this.y + dy * Math.min(1, dt * 22) : gy.y;
      if (this.y > gy.y + 0.35) { this.grounded = false; this.vy = 0; }
    } else {
      this.vy -= GRAV * dt; this.y += this.vy * dt;
      if (this.y <= gy.y && this.vy <= 0) { if (this.vy < -4.5) { this.landK = 1; this.landA = clamp((-this.vy - 4.5) / 5, 0.3, 1); } this.y = gy.y; this.vy = 0; this.grounded = true; if (this.onStep) this.onStep(0.9, this.kind); if (knocked) this.vx *= 0.5; }
    }
    if (this.vault && ((this.grounded && this.vault.t > 0.3) || this.vault.t > 1.6 || knocked)) { this.endVault(); this.collide(obstacles); }
    { const a = this.body && this.body.act; if (a && LEAP.test(a.name) && this.grounded && a.age > 0.25 && Math.hypot(this.vx, this.vz) > 1) this.body.stop(0.2); }          // (landed on the run: running on)
    if (this.grounded) this.air = damp(this.air, 0, 18, dt); else { const a = clamp(Math.abs(this.vy) / 5, 0.45, 1); this.air = this.vy > 0 ? -a : a; }
    // Animation.
    this.run = clamp((this.speed - 1.6) / 4.8, 0, 1);
    this.vs = damp(this.vs || 0, this.speed, 9, dt);                                          // (the speed the recorded cycles are chosen by: smoothed)
    let stride = Mocap.ready ? Mocap.strideAt(this.vs) : lerp(1.35, 2.55, this.run);
    let back = aiming && (this.vx * Math.sin(this.h) + this.vz * Math.cos(this.h)) < -0.2 ? -1 : 1;       // backing away: the stride runs the other way
    // With a gun up, the legs of someone walking or running with one, turned the way you go (backwards, if that is mostly behind you).
    const gw = Moves.get('gun_walk'), gr = Moves.get('gun_run'), gun = aiming && this.grounded && !this.crouching && this.speed > 0.3 && !!gw && !!gr && !!this.person;
    this.gunW = damp(this.gunW, gun ? 1 : 0, 9, dt); if (this.gunW < 0.004 && !gun) this.gunW = 0;
    if (gun) {
      const a = wrapAngle(Math.atan2(this.vx, this.vz) - this.h); this.backing = Math.abs(a) > (this.backing ? 1.35 : 1.8); back = this.backing ? -1 : 1;
      this.legsYaw = damp(this.legsYaw, clamp(this.backing ? wrapAngle(a + Math.PI) : a, -1.1, 1.1), 8, dt);
    } else this.legsYaw = damp(this.legsYaw, 0, 8, dt);
    if (this.gunW > 0) { this.gunRun = clamp((this.vs - 0.9) / 0.5, 0, 1); stride = lerp(stride, lerp(gw.stride, gr.stride, this.gunRun), this.gunW); }
    const before = this.phase; this.phase += back * this.speed * dt / stride * Math.PI * 2 * (this.grounded ? 1 : 0.35);
    if (this.grounded && this.speed > 0.6 && Math.floor((before - Math.PI / 2) / Math.PI) !== Math.floor((this.phase - Math.PI / 2) / Math.PI) && this.onStep) this.onStep(clamp(0.25 + this.speed * 0.1, 0.2, 0.9) * (this.crouching ? 0.45 : 1), this.kind);
    this.pose(dt);
  }

  pose(dt) {
    const B = this.rig, armed = this.arms && this.arms.draw > 0.001, body = this.body && this.person ? this.body : null, dn = body ? 0 : this.down;
    // The figure first (a real person's moves and ragdoll work in the world).
    this.mesh.position.set(this.x, this.y + dn * 0.13, this.z); this.mesh.rotation.set(0, this.h, 0);
    if (body && (body.ragOn || body.snapW > 0)) this.mesh.updateMatrixWorld(true);
    if (body && body.ragOn) { body.ragApply(); this.person.updateFace(dt); this.footLift = 0; this.blobAt(); return; }
    const out = this.out, under = body ? body.underW : 0;
    if (out) getOutPose(B, out.P);
    else animate(B, { phase: this.phase, speed: this.speed, run: this.run, crouch: this.crouch, air: this.air * (1 - under), t: this.t, turn: this.turn, down: dn, look: this.look, weapon: armed ? this.arms : null, melee: this.melee, hands: this.hands, captor: this.captor, captive: this.captive });
    if (this.person) {
      const lnch = armed && this.arms.cfg.launcher;                                                  // (a pistol grip has a trigger finger lying along the guard; a launcher's grip is fully closed)
      const act = body && body.act, punching = !!(act && FISTS.test(act.name));
      this.fists = damp(this.fists || 0, punching ? 1 : 0, 14, dt || 1 / 60);
      const fist = Math.max(this.melee && !this.melee.blade && this.melee.kind !== 'kick' ? this.mw : 0, this.fists);
      this.person.grip('R', Math.max(armed ? 1 : 0, fist), armed && !lnch ? 0.38 : 1); this.person.grip('L', Math.max(armed && !this.arms.cfg.one ? 1 : 0, fist));
      if (this.captor > 0.3) this.person.grip('L', 0.55); if (this.captive > 0.3) { this.person.grip('L', 0.1); this.person.grip('R', 0.1); }
      // Recorded walking, running and standing; the stick skeleton takes over the legs when crouching, in the air or knocked down, and the arms and spine with a gun up.
      const air = Math.abs(this.air) * (1 - under), wk = armed ? drawWeight(this.arms) * (1 - air * 0.85) * (1 - dn) : 0;
      this.mw = damp(this.mw, this.melee ? 1 : 0, this.melee ? 22 : 12, dt || 1 / 60); const kick = this.melee && this.melee.kind === 'kick' ? this.mw : 0;
      if (this.ex) {                                                                               // on a machine, a bench, a bike, a seat: the whole figure set by the exercise
        exercisePose(B, this.ex); this.person.grip('L', this.ex.kind === 'sit' || this.ex.kind === 'sofa' ? 0.2 : 1); this.person.grip('R', this.ex.kind === 'sit' || this.ex.kind === 'sofa' ? 0.2 : 1);
        const e = this.ex, fx = Math.sin(this.h), fz = Math.cos(this.h);
        this.mesh.position.x += fx * e.dz; this.mesh.position.z += fz * e.dz; this.mesh.position.y += e.dy;
        this.mesh.rotation.order = 'YXZ'; this.mesh.rotation.set(e.pitch, this.h, 0);
        const o = { speed: this.vs || 0, phase: this.phase / (Math.PI * 2), t: this.t, pLegs: e.legs, pUpper: 1 };
        if (body) body.pose(B, o, dt); else this.person.poseMocap(B, o);
        this.person.updateFace(dt); this.footLift = 0; this.blobAt(); return;
      }
      if (this.lift != null) {                                                                     // curling dumbbells: one arm, then the other
        const cl = Math.max(0, Math.sin(this.lift)), cr = Math.max(0, Math.sin(this.lift + Math.PI));
        for (const [side, c] of [['L', cl], ['R', cr]]) { const sh = B['shoulder' + side], el = B['elbow' + side]; sh.rotation.set(-0.12 - 0.15 * c, 0, side === 'L' ? -0.12 : 0.12); el.rotation.set(-(0.25 + 2.15 * c), 0, 0); B['wrist' + side].rotation.set(-0.2 * c, 0, 0); }
        this.person.grip('L', 1); this.person.grip('R', 1);
      }
      let pLegs = clamp(this.crouch * 1.3 + air * 1.3 + dn * 3 + kick, 0, 1), pUpper = clamp(wk + air * 1.3 + dn * 3 + this.crouch * 0.9 + this.mw + this.hands * 1.5 + (this.captor + this.captive) * 1.5 + (this.lift != null ? 1 : 0), 0, 1);
      if (out) { pLegs = pUpper = out.w; this.person.grip('L', 0.25); this.person.grip('R', 0.25); }
      const o = { speed: this.vs || 0, phase: this.phase / (Math.PI * 2), t: this.t, pLegs, pUpper };
      if (this.gunW > 0 && !out) {
        const at = c => { const p = o.phase + c.tR - 0.25; return (p - Math.floor(p)) * c.dur; }, gw = Moves.get('gun_walk'), gr = Moves.get('gun_run');
        o.under = [{ c: gw, t: at(gw), w: this.gunW }]; if (this.gunRun > 0) o.under.push({ c: gr, t: at(gr), w: this.gunW * this.gunRun }); o.legsYaw = this.legsYaw * this.gunW * (1 - Math.min(1, pLegs));
      }
      if (body) body.pose(B, o, dt); else this.person.poseMocap(B, o);
      // Looking at someone (their head, within about 65 degrees either side of the way the body faces), turned to smoothly.
      let want = 0; const G = this.gazeAt;
      if (G && !out && dn < 0.2 && !(armed && this.arms.aimK > 0.5)) { const a = wrapAngle(Math.atan2(G.x - this.x, G.z - this.z) - this.h); if (Math.abs(a) < 2.1) want = clamp(a, -1.15, 1.15); }
      this.gazeK = damp(this.gazeK, want, 5, dt || 1 / 60); this.person.headTurn(this.gazeK);
      this.person.updateFace(dt);
    }
    // Feet on a slope or a kerb: if either ankle would sink into the ground, the whole body is lifted by that much (smoothed).
    const lying = body && body.act && /^(getup|roll|dive)/.test(body.act.name);
    if (this.person && this.grounded && this.down < 0.1 && dt > 0 && !lying && !(out && out.w > 0.5)) {
      this.mesh.updateMatrixWorld(true); let lift = 0;
      for (const n of ['Bip01_L_Foot', 'Bip01_R_Foot']) { this.person.worldPos(n, _fp); lift = Math.max(lift, this.gnd(_fp.x, _fp.z).y + this.person.ankleH - 0.025 - _fp.y); }
      this.footLift = damp(this.footLift || 0, clamp(lift, 0, 0.35), lift > (this.footLift || 0) ? 28 : 7, dt);
      this.mesh.position.y += this.footLift;
    } else this.footLift = damp(this.footLift || 0, 0, 10, dt || 1 / 60);
    if (armed && this.placeWeapon) { this.mesh.updateMatrixWorld(true); this.placeWeapon(this); }      // the gun goes where the hand is
    this.blobAt();
  }
  blobAt() {
    const lying = this.body && (this.body.ragOn || (this.body.act && /^(getup|roll|dive)/.test(this.body.act.name)));
    let bx = this.x, bz = this.z;
    if (lying && this.person) { this.person.worldPos('Bip01_Spine2', _fp); bx = (bx + _fp.x) / 2; bz = (bz + _fp.z) / 2; }
    const sc = 1 + this.down * 1.2, op = this.grounded ? 1 : clamp(1 - (this.y - this.gnd(this.x, this.z).y) * 0.5, 0.3, 1), on = CONTACT.in || CONTACT.noMaps;
    this.blob.position.set(bx, this.y + 0.04, bz); this.blob.scale.setScalar(sc); this.blob.material.opacity = op;
    const want = on ? (darkMap || (darkMap = blobTex(0.95, 0.6))) : blobMat.map; if (this.blob.material.map !== want) { this.blob.material.map = want; this.blob.material.needsUpdate = true; }
    // The feet: a small dark patch under each (the middle of the foot, between the ankle and the toes), fading as the foot lifts.
    const P = this.person;
    if (on && P && P.bones.Bip01_L_Toe0 && !lying) {
      if (!this.feet) {
        this.feet = [0, 1].map(() => { const m = new THREE.Mesh(blobGeo, new THREE.MeshBasicMaterial({ map: darkMap, transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -3, polygonOffsetUnits: -3 })); m.renderOrder = 4; m.layers.enable(1); this.blob.add(m); return m; });
      }
      ['L', 'R'].forEach((s, i) => {
        const f = this.feet[i]; P.worldPos('Bip01_' + s + '_Foot', _ft); P.worldPos('Bip01_' + s + '_Toe0', _tt); _ft.lerp(_tt, 0.45);
        const gy = this.gnd(_ft.x, _ft.z, this.y).y, lift = _ft.y - gy - (P.ankleH || 0.08) * 0.55;
        f.visible = true; f.material.opacity = clamp(1 - lift / 0.22, 0, 1) * 0.85 * op;
        f.position.set((_ft.x - bx) / sc, (gy - this.y) / sc + 0.004, (_ft.z - bz) / sc); f.scale.set(0.3 / sc, 1, 0.42 / sc); f.rotation.y = Math.atan2(_tt.x - _ft.x, _tt.z - _ft.z);
      });
    } else if (this.feet) for (const f of this.feet) f.visible = false;
  }

  // Push out of buildings, poles, trees, cars and the sea.
  collide(obstacles) {
    if (this.interior) { this.interior.solids(this.x, this.z, RAD + 1.2, found, this.y); }
    else if (this.roof) roofSolids(this.roof, found);                    // (up on a roof: only what is on it, not the building under your feet)
    else if (this.climbY != null) found.length = 0;
    else queryColliders(this.x, this.z, RAD + 1.2, found);
    for (const c of found) {
      if (c.pad != null) continue;                                                          // (a step: the ground's height under the feet (gnd), one at a time, not a wall)
      if (c.type === 'box') {
        const qx = clamp(this.x, c.x0, c.x1), qz = clamp(this.z, c.z0, c.z1); let dx = this.x - qx, dz = this.z - qz, d = Math.hypot(dx, dz);
        if (d >= RAD) continue;
        if (d > 1e-4) { this.x += dx / d * (RAD - d); this.z += dz / d * (RAD - d); }
        else { const o = [[this.x - c.x0, -1, 0], [c.x1 - this.x, 1, 0], [this.z - c.z0, 0, -1], [c.z1 - this.z, 0, 1]].sort((a, b) => a[0] - b[0])[0]; this.x += o[1] * (o[0] + RAD); this.z += o[2] * (o[0] + RAD); }
      } else {
        const dx = this.x - c.x, dz = this.z - c.z, d = Math.hypot(dx, dz), r = RAD + c.r; if (d >= r || d < 1e-5) continue;
        this.x += dx / d * (r - d); this.z += dz / d * (r - d);
      }
    }
    if (obstacles) {
      const list = obstacles(this.x, this.z);
      for (const o of list) { const dx = this.x - o.x, dz = this.z - o.z, d = Math.hypot(dx, dz), r = RAD + o.r; if (d >= r || d < 1e-5) continue; this.x += dx / d * (r - d); this.z += dz / d * (r - d); }
    }
    if (this.interior) { this.interior.keepIn(this, RAD); return; }
    if (this.roof) { [this.x, this.z] = clampRoof(this.roof, this.x, this.z, RAD); return; }          // (the parapet keeps you on the roof)
    if (this.climbY != null) return;
    pushFromWater(this, 0.7);                                               // the river is a wall (the bridges are fine)
    // The sea, steep slopes and the edge of the world.
    if (Math.abs(this.x) > EDGE - 40 || Math.abs(this.z) > EDGE - 40) {
      const lim = coastX(this.z) + 74; if (this.x < lim) this.x = lim;
      if (onQuay(this.x, this.z)) this.x = Math.max(this.x, QUAYS[0].x0); else this.x = clamp(this.x, WORLD_LIM.x0, WORLD_LIM.x1);          // (out along the harbour quay, to the boats)
      this.z = clamp(this.z, WORLD_LIM.z0, WORLD_LIM.z1);
      const stepLen = Math.hypot(this.vx, this.vz) * 0.12;                  // a slope steeper than about 45 degrees ahead is a wall
      if (stepLen > 0.05) { const gx = groundAt(this.x + this.vx * 0.12, this.z + this.vz * 0.12).y - groundAt(this.x, this.z).y; if (gx / stepLen > 1.1) { this.x = this.px; this.z = this.pz; this.vx *= 0.3; this.vz *= 0.3; } }
    }
  }
}

// ---- The camera on foot -----------------------------------------------------------------------------------------------
// Orbits the character: the mouse, the right stick or a drag turns it; moving forward turns it round behind you. It is pulled
// in when a building is in the way.
const _t = new THREE.Vector3(), _p = new THREE.Vector3();
export class FootCamera {
  constructor() { this.yaw = 0; this.pitch = 0.16; this.dist = 3.5; this.height = 1.5; this.init = false; this.idle = 9; this.shoulder = 0.3; this.fov = 62; this.cur = 3.5; }
  reset(yaw) { this.yaw = yaw; this.pitch = 0.2; this.init = false; this.idle = 9; }
  // o: { dyaw, dpitch, zoom } from the input; w: the walker; move: { my } forward amount.
  update(dt, camera, w, o, move) {
    if (o.dyaw || o.dpitch) this.idle = 0; else this.idle += dt;
    this.yaw -= o.dyaw; this.pitch = clamp(this.pitch + o.dpitch, -0.5, 1.15);
    // Behind you when you run forward and are not looking about.
    // (Not while aiming: then you face what the camera is on, and the two would chase each other round.)
    if (this.idle > 1.2 && move.my > 0.2 && w.speed > 1 && !(o.aim > 0.1)) this.yaw += wrapAngle(w.h - this.yaw) * Math.min(1, dt * 1.7 * move.my);
    const crouchK = w.crouch * 0.45, zoom = clamp(o.zoom, 0.55, 2.2);
    const aim = this.aimK = damp(this.aimK || 0, o.aim || 0, 9, dt);                       // aiming: in close over the right shoulder, looking where the crosshair points
    const dist = (this.dist + w.run * 0.5) * zoom * (1 - 0.52 * aim), hy = (this.height - crouchK) + (w.down * -0.8);
    const shoulder = lerp(this.shoulder, 0.62, aim);
    _t.set(w.x, w.y + hy, w.z);
    const cp = Math.cos(this.pitch), sp = Math.sin(this.pitch), sn = Math.sin(this.yaw), cs = Math.cos(this.yaw);
    // The point behind and above, a little to the right (over the shoulder).
    const bx = -sn * cp * dist, bz = -cs * cp * dist;
    const rx = -cs * shoulder, rz = sn * shoulder;
    let k = 1;
    for (let i = 0; i <= 8; i++) {                                          // walk out along the line, stopping short of anything solid
      const t = i / 8, px = _t.x + (bx + rx) * t, pz = _t.z + (bz + rz) * t, py = _t.y + sp * dist * t;
      if (w.interior) w.interior.solids(px, pz, 0.7, found, py - 0.9); else if (w.roof) roofSolids(w.roof, found); else queryColliders(px, pz, 0.7, found);          // (indoors, only what reaches up to the camera: not a bench or a counter below it)
      let hit = w.interior ? !w.interior.inside(px, pz, 0.25) || py > w.interior.ceil() - 0.2 : false;
      for (const c of found) { if (c.type === 'box' && c.pad == null && px > c.x0 - 0.35 && px < c.x1 + 0.35 && pz > c.z0 - 0.35 && pz < c.z1 + 0.35) hit = true; else if (c.type === 'circ' && Math.hypot(px - c.x, pz - c.z) < c.r + 0.2 && c.r > 0.9) hit = true; }
      if (hit || py < w.gnd(px, pz).y + 0.25) { k = Math.max(w.interior ? 0.07 : 0.12, (i - 1) / 8); break; }
    }
    this.cur = this.init ? damp(this.cur, k, k < this.cur ? 18 : 3, dt) : k; this.init = true;
    const c = this.cur;
    _p.set(_t.x + (bx + rx) * c, Math.max(_t.y + sp * dist * c, w.gnd(_t.x + (bx + rx) * c, _t.z + (bz + rz) * c).y + 0.3), _t.z + (bz + rz) * c);
    if (w.interior) { _p.y = Math.min(_p.y, w.interior.ceil() - 0.25); const b = w.interior.room.bounds; _p.x = clamp(_p.x, b.x0 + 0.25, b.x1 - 0.25); _p.z = clamp(_p.z, b.z0 + 0.25, b.z1 - 0.25); }
    camera.position.copy(_p);
    // Look at the character's shoulders, a bit ahead of where they are going.
    let lx = _t.x + sn * 0.0 + (rx * -0.5) + Math.sin(this.yaw) * 2.2, ly = w.y + 1.28 - crouchK - Math.sin(this.pitch) * 0.2 + w.down * -0.8, lz = _t.z + (rz * -0.5) + Math.cos(this.yaw) * 2.2;
    if (aim > 0.001) {                                                                      // aimed: look straight along the line that runs through the character's head
      lx = lerp(lx, _p.x + sn * cp * 14, aim); ly = lerp(ly, _p.y - sp * 14, aim); lz = lerp(lz, _p.z + cs * cp * 14, aim);
    }
    camera.lookAt(lx, ly, lz);
    if (w.active) w.mesh.visible = Math.hypot(_p.x - w.x, _p.y - (w.y + 1.4), _p.z - w.z) > 0.6;            // (a camera pressed up against the character, by a wall or a counter, looks through them: they fade out)
    camera.fov = damp(camera.fov, lerp(60 + w.run * 6 + (w.speed > 5.5 ? 2 : 0), o.scope ? 14 : 47, aim), o.scope ? 9 : 5, dt);          // (a sniper's scope: right in) camera.updateProjectionMatrix();
  }
}
