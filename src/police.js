// The police chase: you are in the gadget grand tourer and the police want you. Cruisers (and, at higher heat, heavy pursuit
// trucks) chase you along the roads, search for you when they lose sight, ram you and call for more. You have machine guns,
// homing missiles, proximity bombs, an oil slick, a smoke screen, an armour shield and nitro. Get out of sight and stay hidden
// to lose them. Get wrecked, or boxed in and stopped, and you lose. (A port of the native version's escape mode.)
import * as THREE from 'three';
import { attachSSR } from './ssr.js';
import { AIRLAMPS } from './air.js';
import { TOD } from './tod.js';
import { SP, N, hw, EDGE, SIDEWALK, isPark } from './city.js';
import { groundAt, heightAt, ROADS, coastX } from './world.js';
import { pushFromWater, inWater } from './rivercourse.js';
import { DRAW, drawAt, leafEnd } from './drawbridges.js';
import { pushFromIsland } from './junctions.js';
import { wideSdf } from './avenues.js';
import { policeModels } from './carModel.js';
import { CarSet } from './fleet.js';
import { carShadowTex } from './textures.js';
import { carMaterials } from './cardetail.js';
import { applyImpulse, carCircles } from './collide.js';
import { Particles } from './particles.js';
import { NET, laneSpot, roadSdf, nearestRoad } from './roadnet.js';
import { netSolid, netPushOut, netRaycast, netIsland, netNavTarget, netSpawnSpot, netRoadblock, navTick, netRoadLine } from './netnav.js';
import { clamp, wrapAngle } from './util.js';

const SET = SIDEWALK + 1.2;           // buildings start a little inside the pavement
const GLOW = TOD.night ? 0.8 : TOD.lampsOn ? 0.55 : 0.3, AIR = TOD.night ? 0.13 : TOD.lampsOn ? 0.09 : 0.045;          // how strong the glow round their lights is, and the light in the air: less by day
const CAP = 32;                      // how many police vehicles can be out at once
const inCity = (x, z, m = 60) => Math.abs(x) < EDGE + m && Math.abs(z) < EDGE + m;

// --- The solid parts of the city, from the road grid alone (so cops can see and steer without the streamed colliders) ---------
export function blockRectAt(x, z, r) {
  if (Math.abs(x) > EDGE || Math.abs(z) > EDGE) return null;
  if (wideSdf(x, z) < r + 1) return null;                          // (a road across the grid, and its pavements, runs through the block)
  const bi = clamp(Math.floor(x / SP), -N, N - 1), bj = clamp(Math.floor(z / SP), -N, N - 1);
  if (isPark(bi, bj)) return null;
  const x0 = bi * SP + hw(bi) + SET, x1 = (bi + 1) * SP - hw(bi + 1) - SET, z0 = bj * SP + hw(bj) + SET, z1 = (bj + 1) * SP - hw(bj + 1) - SET;
  return x > x0 - r && x < x1 + r && z > z0 - r && z < z1 + r ? [x0, x1, z0, z1] : null;
}
const _push = { nx: 0, nz: 0, pen: 0 };
// How high a car thrown by an explosion has to be before you drive under it, not into it (about the height of a car's roof).
export const AIR_CLEAR = 1.05;
function pushOutStatic(x, z, r) {
  if (NET.on) return inCity(x, z, 0) ? netPushOut(x, z, r) : null;
  const b = blockRectAt(x, z, r); if (!b) return null;
  const cand = [[x - (b[0] - r), -1, 0], [(b[1] + r) - x, 1, 0], [z - (b[2] - r), 0, -1], [(b[3] + r) - z, 0, 1]];
  let best = cand[0]; for (const c of cand) if (c[0] < best[0]) best = c;
  _push.pen = best[0]; _push.nx = best[1]; _push.nz = best[2]; return _push;
}
// Distance along a ray (a direction, not necessarily a unit one) to the first building, or maxD.
export function raycastStatic(ax, az, dx, dz, maxD) {
  if (NET.on) return inCity(ax, az, 40) ? netRaycast(ax, az, dx, dz, maxD) : maxD;
  const l = Math.hypot(dx, dz) || 1; dx /= l; dz /= l;
  if (blockRectAt(ax, az, 0)) return 0;
  for (let t = 3; t < maxD; t += 3) if (blockRectAt(ax + dx * t, az + dz * t, 0)) return t - 1.5;
  return maxD;
}

// A building anywhere on the straight line between two points (sampled every metre, right up to both ends): what the police cannot see or shoot through.
// (The old test let a wall within 3 m of you, or anything at all within 6 m, count as not there: officers saw, and shot, through walls.)
export function wallBetween(ax, az, bx, bz) {
  const dx = bx - ax, dz = bz - az, d = Math.hypot(dx, dz); if (d < 1.2) return false;
  const ux = dx / d, uz = dz / d, net = NET.on;
  if (net && !inCity(ax, az, 40) && !inCity(bx, bz, 40)) return false;
  for (let t = 0.6; t < d - 0.6; t += 1) { const x = ax + ux * t, z = az + uz * t; if (net ? netSolid(x, z) : blockRectAt(x, z, 0)) return true; }
  return false;
}

const MISSILE_RELOAD = 7, BOMB_RELOAD = 11;
export const COOLDOWN = { oil: 7, smoke: 14, shield: 15 };

export class PoliceChase {
  // fleet: the real models (fleetmodels.js), or null for the built-in shapes.
  constructor(scene, fleet = null) {
    this.scene = scene; this.fx = new Particles(scene); this.rng = 99;
    this.models = fleet ? fleet.police : policeModels();
    this.active = false; this.result = 'running';
    this.cops = []; this.missiles = []; this.bombs = []; this.oils = []; this.smokes = []; this.messages = [];
    this.reset();
    // Meshes: instanced cruisers and trucks (with their light bars), pools of missiles, bombs and oil slicks.
    const mats = carMaterials();                                          // (the same physically based car materials as the traffic: see cardetail.js)
    this.kinds = [this.models.cruiser, this.models.truck].map(md => ({ set: new CarSet(scene, md.bar ? { ...md, barLit: true } : md, CAP, { ...mats, ...md.mats }), md }));
    const barGeo = new THREE.BoxGeometry(0.46, 0.11, 0.2), barMat = new THREE.MeshBasicMaterial({ color: 0xffffff });
    this.bars = [0, 1].map(k => [0, 1].map(i => { const md = this.kinds[k].md, m = new THREE.InstancedMesh(md.halves ? md.halves[i] : barGeo, md.halves ? new THREE.MeshBasicMaterial({ map: md.barMap }) : barMat, CAP); m.count = 0; m.frustumCulled = false; scene.add(m); return m; }));
    this.zero = new THREE.Matrix4().makeScale(0, 0, 0);
    this.blobs = new THREE.InstancedMesh(new THREE.PlaneGeometry(2.6, 5.6).rotateX(-Math.PI / 2), new THREE.MeshBasicMaterial({ map: carShadowTex(), transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }), CAP);
    this.blobs.count = 0; this.blobs.frustumCulled = false; this.blobs.renderOrder = 1; scene.add(this.blobs);
    // Weapons.
    const steel = new THREE.MeshStandardMaterial({ color: 0xc4c7cd, roughness: 0.3, metalness: 0.85 }), red = new THREE.MeshStandardMaterial({ color: 0xcc2210, roughness: 0.5, metalness: 0.3 });
    const missileGeo = () => {
      const g = new THREE.Group();
      g.add(new THREE.Mesh(new THREE.CylinderGeometry(0.1, 0.1, 1.5, 10).rotateX(Math.PI / 2), steel));
      g.add(new THREE.Mesh(new THREE.ConeGeometry(0.1, 0.42, 10).rotateX(Math.PI / 2).translate(0, 0, 0.96), red));
      for (let k = 0; k < 4; k++) { const f = new THREE.Mesh(new THREE.BoxGeometry(0.02, 0.3, 0.36), red); f.position.set(0, 0, -0.62); const o = new THREE.Group(); o.rotation.z = k * Math.PI / 2; o.add(f); f.position.y = 0.15; g.add(o); }
      return g;
    };
    this.missileMeshes = []; for (let i = 0; i < 8; i++) { const m = missileGeo(); m.visible = false; scene.add(m); this.missileMeshes.push(m); }
    const bombMat = new THREE.MeshStandardMaterial({ color: 0x101012, roughness: 0.4, metalness: 0.7 });
    this.bombMeshes = []; for (let i = 0; i < 8; i++) { const m = new THREE.Mesh(new THREE.SphereGeometry(0.34, 16, 8).scale(1, 0.55, 1), bombMat); m.visible = false; scene.add(m); this.bombMeshes.push(m); }
    const oilMat = new THREE.MeshStandardMaterial({ color: 0x050506, roughness: 0.05, metalness: 0.15, envMapIntensity: 1.6, polygonOffset: true, polygonOffsetFactor: -4, polygonOffsetUnits: -4 });
    this.oilMeshes = []; for (let i = 0; i < 6; i++) { const m = new THREE.Mesh(new THREE.CircleGeometry(1, 36).rotateX(-Math.PI / 2), oilMat); m.visible = false; m.renderOrder = 1; scene.add(m); this.oilMeshes.push(m); }
    // The armour bubble around the player's car.
    this.bubble = new THREE.Mesh(new THREE.SphereGeometry(1, 28, 16), new THREE.MeshBasicMaterial({ color: new THREE.Color(0.25, 0.65, 1.6), transparent: true, opacity: 0, blending: THREE.AdditiveBlending, depthWrite: false }));
    this.bubble.scale.set(1.25, 0.82, 2.75); this.bubble.visible = false; this.bubble.renderOrder = 5; scene.add(this.bubble);
    this.tmp = { m4: new THREE.Matrix4(), q: new THREE.Quaternion(), e: new THREE.Euler(), v: new THREE.Vector3(), one: new THREE.Vector3(1, 1, 1), col: new THREE.Color() };
  }
  rnd() { this.rng = (this.rng * 1664525 + 1013904223) >>> 0; return this.rng / 4294967296; }
  get stars() { return Math.max(1, Math.min(5, Math.floor(this.heat))); }
  // Far more police than before: a single star already sends a squad, and five stars is a small army.
  // After something small gone wrong (you drove off from a patrol car, or ran): only that one car comes after you (solo), until you do something worse.
  desiredCops() { return this.solo ? 1 : [0, 6, 10, 15, 20, 26][this.stars]; }
  // What a hit on you costs (main.js sets it: body armour on foot, armour plating on your own car; otherwise all of it).
  hurtK(d) { return this.hurtFilter ? this.hurtFilter(d) : d; }
  addHeat(a) { this.heat = Math.min(this.solo ? 1.95 : 5.99, this.heat + a); }
  // The one patrol car calls it in: every unit (a serious crime during a solo pursuit).
  callEveryone(near = 3) {
    if (!this.solo || !this.active) return; this.solo = false; const p = this.target || { x: this.lastSeenX, z: this.lastSeenZ, h: 0 };
    this.heat = Math.max(this.heat, 1.6); this.minHeat = 1; this.lastStars = this.maxStars = Math.max(this.maxStars, this.stars); this.messages.push('ALL UNITS');
    for (let i = 0; i < near; i++) this.spawnCop(p, 0, 'near');
  }
  // Lost them at once (you slipped into a police car with nobody watching): the chase is over as if you had stayed hidden.
  lose(msg = 'YOU LOST THEM') { if (!this.active || this.result !== 'running') return false; this.result = 'escaped'; this.endT = 0; this.messages.push(msg); return true; }
  // Can anyone in the chase see this spot (a car, an officer on foot, the helicopter's light)?
  seenAt(x, z, maxDist = 90) {
    if (this.heliSees) return true;
    for (const c of this.cops) if (!c.wreck && this.canSee(c.x, c.z, x, z, maxDist)) return true;
    if (this.officers && this.officers.list) for (const o of this.officers.list) if (!o.dead && !o.retreat && this.canSee(o.x, o.z, x, z, 60)) return true;
    return false;
  }
  // An officer's radio call: extra cars (and a pursuit truck if asked) come from 150 to 260 metres away.
  callBackup(p, n, truck) {
    for (let i = 0; i < n && this.cops.length < CAP; i++) this.spawnCop(p, truck && i === 0 ? 1 : 0, false);
    this.addHeat(0.1 * n); this.messages.push('BACKUP ON THE WAY');
  }
  // The weak guns on the cars: short bursts from the roof at a car or a person in sight and within about 45 metres. They are poor shots (worse
  // the further away and the faster you go), do little harm each (armour helps), and only a few cars shoot at once; the cars still ram you.
  carFire(c, dt, p) {
    if (c.wreck || c.air || c.slip > 0 || c.held || !c.sees || this.holdFire || this.careful) return;          // (a hostage in front of you: the cars do not shoot: main.js hostageStep)
    const dx = p.x - c.x, dz = p.z - c.z, dist = Math.hypot(dx, dz); if (dist < 5 || dist > 45) return;
    c.gunT = (c.gunT ?? 1 + this.rnd() * 2) - dt; if (c.gunT > 0) return;
    if (!(c.burst > 0)) { if (this._firers >= 2 + this.stars) { c.gunT = 0.4; return; } c.burst = c.kind ? 5 : 3; this._firers++; }
    const f = [Math.sin(c.h), Math.cos(c.h)], mx = c.x + f[0] * c.len * 0.15, mz = c.z + f[1] * c.len * 0.15, my = c.y + (c.kind ? 2.0 : 1.5);
    let tx = p.x, tz = p.z, ty = p.onFoot ? p.y + 1.2 : (p.bodyY ?? 0.6) + 0.3;
    let hit = this.rnd() < clamp(0.3 - dist / 160 - Math.min(0.12, (p.speed || 0) * 0.006), 0.04, 0.3);
    if (!hit) { const k = 1.2 + this.rnd() * 2.6; tx += (this.rnd() - 0.5) * 2 * k; tz += (this.rnd() - 0.5) * 2 * k; ty += (this.rnd() - 0.5) * 1.2; }
    // A building in the way: the bullet stops at its wall and does no harm.
    if (wallBetween(mx, mz, tx, tz)) { hit = false; const L = Math.hypot(tx - mx, tz - mz) || 1; let t = 0.6; while (t < L && !wallBetween(mx, mz, mx + (tx - mx) * t / L, mz + (tz - mz) * t / L)) t += 1; t = Math.min(L, t + 0.3); tx = mx + (tx - mx) * t / L; ty = my + (ty - my) * t / L; tz = mz + (tz - mz) * t / L; }
    this.fx.tracer(mx, my, mz, tx, ty, tz, 0.025, 0.05); this.fx.flash(mx, my, mz, 0.12, 0.04, 3);
    this.onCopGun && this.onCopGun(0.8, mx, my, mz);
    if (hit) {
      const dmg = (c.kind ? 2.0 : 1.2) * (this.shieldT > 0 ? 0.3 : 1); this.health -= this.hurtK(dmg); this.damageFlash = Math.min(1, this.damageFlash + 0.06); this.shake = Math.min(1, this.shake + 0.02);
      if (this.officers) this.officers.sinceHit = 0; for (let i = 0; i < 2; i++) this.fx.spark(tx, ty, tz, (this.rnd() - 0.5) * 5, this.rnd() * 3, (this.rnd() - 0.5) * 5, 0.25);
    }
    if (!this.shotAt) { this.shotAt = true; this.messages.push('THE POLICE ARE SHOOTING'); }
    if (--c.burst <= 0) c.gunT = 1.8 + this.rnd() * 2.6; else c.gunT = 0.14;
  }

  reset() {
    Object.assign(this, {
      result: 'running', health: 100, heat: 2.0, time: 0, hidden: 0, hiddenNeeded: 60, spotAcc: 0, nearest: 1e9, shake: 0, damageFlash: 0, bustT: 0,
      ammoMissile: 6 + (this.bonusMissiles | 0), ammoBomb: 4 + (this.bonusBombs | 0),          // (bonus: a gun shop's missile racks and bomb bay on your own car) kills: 0, officersDown: 0, shotAt: false, civilians: 0, maxStars: 2, spotted: true,
      blockT: 25, gunHeat: 0, cdOil: 0, cdSmoke: 0, cdShield: 0, shieldT: 0, gunOut: 0, jammed: false,
      lastSeenX: 0, lastSeenZ: 0, spawnT: 0, fireT: 1 / 16, regenMissile: 0, regenBomb: 0, endT: 0, spotCool: 0, wasSpotted: true, lastStars: 2, alt: 0, pulse: 0, shieldK: 0,
      mode: 'chase', stopGoal: null, rammed: 0, bumpedT: 0, sirenOn: true, solo: false, target: null,
    });
    this.cops.length = this.missiles.length = this.bombs.length = this.oils.length = this.smokes.length = this.messages.length = 0;
  }
  // opts.heat: the wanted level to start at; opts.near: how many cruisers are right behind you; opts.hide: how long you must stay out of sight to get
  // away (s; a minute by default, as in the chase event). opts.stop: not a chase at all, but one patrol car sent to pull you over for something small
  // (stop.js drives it through stopGoal; escalate() turns it into a pursuit).
  start(p, traffic, opts = {}) {
    this.reset(); if (this.officers) this.officers.clear(); if (this.heli) this.heli.reset(); this.active = true; this.lastSeenX = p.x; this.lastSeenZ = p.z; this.fx.clear();
    this.target = p; if (opts.hide) this.hiddenNeeded = opts.hide;
    if (opts.stop) { this.mode = 'stop'; this.heat = this.minHeat = 1; this.lastStars = this.maxStars = 1; return this.patrolCar(p, opts.from); }
    this.heat = opts.heat ?? 2.0; this.minHeat = Math.floor(this.heat); this.lastStars = this.maxStars = this.stars;
    const join = opts.join || []; for (const t of join) this.fromPatrol(t, p);                     // (patrol cars in the traffic that were near: they come first)
    for (let i = join.length; i < (opts.near ?? 5); i++) this.spawnCop(p, 0, 'near');
    this.messages.push('THE POLICE ARE ON YOU');
  }
  // The car sent to pull someone over: an ordinary cruiser, driven briskly but not as a pursuit (it is answering a call).
  // (t: a patrol car in the traffic that saw it: it turns its lights on where it is.)
  patrolCar(p, t) { const c = t ? this.fromPatrol(t, p) : this.spawnCop(p, 0, false); c.follow = true; c.vmax = 30; this.stopCar = c; return c; }
  // A patrol car from the street traffic (traffic.js) becomes one of the police's cars, where it is, going the way it was going.
  fromPatrol(t, p) {
    const c = this.spawnCop(p, 0, false);
    c.x = t.x; c.z = t.z; c.y = t.y ?? groundAt(t.x, t.z).y; c.h = t.h; c.speed = Math.max(0, t.speed || 0); c.vx = c.vz = 0; c.patrolled = true;
    return c;
  }
  // A stop gone wrong. Something serious (you hit the officer, rammed the car, fired a gun): the patrol car calls it in and the whole force comes. You
  // only drove off, ran or hid (solo): that one car comes after you, and nobody else unless you make it worse. hide: as in start().
  escalate(p, heat = 1.3, near = 3, solo = false, hide = 0) {
    this.mode = 'chase'; this.stopGoal = null; this.sirenOn = true; this.solo = solo; this.target = p; if (hide) this.hiddenNeeded = hide;
    if (solo) { heat = Math.min(heat, 1.5); near = 0; }
    this.heat = Math.max(this.heat, heat); this.minHeat = Math.floor(this.heat); this.lastStars = this.maxStars = this.stars;
    this.time = 0; this.hidden = 0; this.spotted = this.wasSpotted = true; this.lastSeenX = p.x; this.lastSeenZ = p.z;
    for (const c of this.cops) { c.follow = false; c.dark = false; if (!c.officers) c.held = false; }
    for (let i = 0; i < near; i++) this.spawnCop(p, 0, 'near');
  }
  stop() {
    this.active = false; if (this.officers) this.officers.clear(); if (this.heli) this.heli.reset(); this.reset(); this.fx.clear(); this.render(0, null, 0);
    this.bubble.visible = false;
  }
  setVisible(v) { for (const k of this.kinds) k.set.setVisible(v); }

  // --- Seeing ----------------------------------------------------------------------------------------------------------
  smokeBlocks(ax, az, bx, bz) {
    for (const s of this.smokes) {
      const dx = bx - ax, dz = bz - az, l2 = dx * dx + dz * dz, t = l2 > 1e-6 ? clamp(((s.x - ax) * dx + (s.z - az) * dz) / l2, 0, 1) : 0, cx = ax + dx * t, cz = az + dz * t;
      const r = s.r * clamp(s.age < 1.5 ? s.age / 1.5 : (s.life - s.age) / 3.0, 0, 1);
      if ((s.x - cx) ** 2 + (s.z - cz) ** 2 < r * r) return true;
    }
    return false;
  }
  canSee(ax, az, bx, bz, maxDist) {
    if (this.hideout) return false;                                           // (the player is inside a building: see interior.js)
    const dx = bx - ax, dz = bz - az, d = Math.hypot(dx, dz); if (d > maxDist) return false;
    if (wallBetween(ax, az, bx, bz)) return false;
    if (d > 60) {
      const ya = groundAt(ax, az).y + 1.4, yb = groundAt(bx, bz).y + 1.4;
      for (let t = 20; t < d - 10; t += 20) { const px = ax + dx * t / d, pz = az + dz * t / d; if (heightAt(px, pz) > ya + (yb - ya) * t / d + 0.5) return false; }
    }
    return !this.smokeBlocks(ax, az, bx, bz);
  }

  // --- Spawning --------------------------------------------------------------------------------------------------------
  // mode: true = a long way off (a hot pursuit calling for backup), false = nearer, 'near' = right behind you at the start.
  spawnCop(p, kind, farAway) {
    const md = kind ? this.models.truck : this.models.cruiser, rnd = () => this.rnd();
    const c = { kind, x: 0, z: 0, y: 0, h: 0, speed: 12, vx: 0, vz: 0, vy: 0, pitch: 0, roll: 0, spin: 0, rollRate: 0, hp: kind ? 260 : 100, maxHp: kind ? 260 : 100, mass: kind ? 2700 : 1750, len: md.len, rad: md.rad,
      vmax: (kind ? 47 : 50 + this.stars * 2.2) * (0.94 + rnd() * 0.12), burn: 0, slip: 0, stuck: 0, flash: rnd(), roam: 0, rx: 0, rz: 0, wreck: false, air: false, sees: false, seeT: rnd() * 0.2, dirT: 0, direct: false };
    const fx = Math.sin(p.h), fz = Math.cos(p.h); let best = -1e9, bx = p.x, bz = p.z;
    for (let tries = 0; tries < 24; tries++) {
      let x, z; const near = farAway === 'near', minD = near ? 75 : farAway ? 260 : 150, maxD = near ? 140 : farAway ? 380 : 260;
      if (NET.on && inCity(p.x, p.z, 120)) {                                                          // the new city: a spot in a lane of one of its streets
        const sp = netSpawnSpot(p, minD, maxD, rnd, (x, z, d) => -Math.abs(d - (minD + 40)) - ((x - p.x) * fx + (z - p.z) * fz > 30 ? (near ? 280 : 120) : 0) + (this.canSee(x, z, p.x, p.z, 400) ? (near ? 60 : -150) : (near ? -60 : 0)));
        if (sp) { c.x = sp.x; c.z = sp.z; c.y = groundAt(sp.x, sp.z).y; c.h = Number.isFinite(sp.h) ? sp.h : Math.atan2(p.x - sp.x, p.z - sp.z); if (near && Math.sin(sp.h) * (p.x - sp.x) + Math.cos(sp.h) * (p.z - sp.z) < 0) c.h += Math.PI; this.cops.push(c); return c; }
        break;
      }
      if (inCity(p.x, p.z, 120)) {
        const pi = Math.round(p.x / SP), pj = Math.round(p.z / SP), ni = clamp(pi + Math.floor(rnd() * 11) - 5, -N, N), nj = clamp(pj + Math.floor(rnd() * 11) - 5, -N, N);
        x = ni * SP + (rnd() < 0.5 ? 0 : (rnd() - 0.5) * 2 * (hw(ni) - 4)); z = nj * SP;
        if (rnd() < 0.5) { x = ni * SP; z = nj * SP + (rnd() - 0.5) * SP * 0.7; }                 // on a road: a junction, or along a street
        if (Math.abs(x - ni * SP) > 1 && Math.abs(z - nj * SP) > 1) x = ni * SP;
      } else {
        const a = rnd() * 6.2832; x = p.x + Math.sin(a) * (minD + rnd() * 100); z = p.z + Math.cos(a) * (minD + rnd() * 100);
        let bd = 1e18, bi = -1, R = null;
        for (const r of ROADS) if (r.kind === 'motorway') for (let i = 0; i < r.x.length; i += 4) { const d = (r.x[i] - x) ** 2 + (r.z[i] - z) ** 2; if (d < bd) { bd = d; R = r; bi = i; } }
        if (R && bd < 150 * 150) { x = R.x[bi]; z = R.z[bi]; }
        if (x < coastX(z) + 90) continue;
      }
      const d = Math.hypot(x - p.x, z - p.z); if (d < minD || d > maxD + 60) continue;
      // Out of sight, and behind or beside the player.
      const score = -Math.abs(d - (minD + 40)) - ((x - p.x) * fx + (z - p.z) * fz > 30 ? (near ? 280 : 120) : 0) + (this.canSee(x, z, p.x, p.z, 400) ? (near ? 60 : -150) : (near ? -60 : 0));
      if (score > best) { best = score; bx = x; bz = z; }
    }
    if (best < -1e8) {                                                                               // nothing usable found: a spot on the road grid well away from the player
      const a = rnd() * 6.2832, d = (farAway ? 300 : 200); bx = p.x + Math.sin(a) * d; bz = p.z + Math.cos(a) * d;
      if (NET.on && inCity(bx, bz, 0)) { const s = laneSpot(bx, bz); if (s) { bx = s.x; bz = s.z; } }
      else if (inCity(bx, bz, 0)) { const ni = clamp(Math.round(bx / SP), -N, N), nj = clamp(Math.round(bz / SP), -N, N); if (Math.abs(bx - ni * SP) < Math.abs(bz - nj * SP)) bx = ni * SP; else bz = nj * SP; }
    }
    c.x = bx; c.z = bz; c.y = groundAt(bx, bz).y; c.h = Math.atan2(p.x - bx, p.z - bz); this.cops.push(c); return c;
  }

  // A roadblock: cruisers parked across the street ahead of a player who is driving fast along a street of the city, at three stars and up.
  makeRoadblock(p) {
    if (NET.on) {                                                                                     // the new city: across the road ahead, whichever way it curves
      const spots = netRoadblock(p); if (!spots) return false; let made = 0;
      const spare = this.cops.filter(q => !q.wreck && !q.block && !q.kind && !q.held && Math.hypot(q.x - p.x, q.z - p.z) > 90).sort((a, b) => Math.hypot(b.x - p.x, b.z - p.z) - Math.hypot(a.x - p.x, a.z - p.z));
      for (const sp of spots) {
        let c = spare.shift(); if (!c) { if (this.cops.length >= CAP) break; c = this.spawnCop(p, 0, false); }
        c.air = false; c.slip = 0; c.stuck = 0; c.x = sp.x; c.z = sp.z; c.h = sp.h + (this.rnd() - 0.5) * 0.3; c.y = groundAt(c.x, c.z).y; c.speed = 0; c.vx = c.vz = 0; c.block = true; c.blockT = 80; made++;
      }
      return made > 0;
    }
    const fx = Math.sin(p.h), fz = Math.cos(p.h), alongZ = Math.abs(fz) >= Math.abs(fx), sg = Math.sign(alongZ ? fz : fx) || 1;
    const k = clamp(Math.round((alongZ ? p.x : p.z) / SP), -N, N), w = hw(k), off = (alongZ ? p.x : p.z) - k * SP;
    if (Math.abs(off) > w + 2) return false;                                                         // (not on a street)
    let j = Math.floor(((alongZ ? p.z : p.x) + sg * 150) / SP); if (sg < 0) j++;
    let m = (j + 0.5 * (sg > 0 ? 1 : -1)) * SP; if ((m - (alongZ ? p.z : p.x)) * sg < 100) m += sg * SP;           // the middle of a block, 100 to 260 m ahead
    if (Math.abs(m) > EDGE - 30) return false;
    const n = Math.min(5, Math.ceil(2 * w / 4.8)), step = 2 * w / n; let made = 0;
    // The cars come from the pursuit that is furthest away (or are new, if there is room): the total never goes over the cap.
    const spare = this.cops.filter(q => !q.wreck && !q.block && !q.kind && !q.held && Math.hypot(q.x - p.x, q.z - p.z) > 90).sort((a, b) => Math.hypot(b.x - p.x, b.z - p.z) - Math.hypot(a.x - p.x, a.z - p.z));
    for (let i = 0; i < n; i++) {
      let c = spare.shift(); if (!c) { if (this.cops.length >= CAP) break; c = this.spawnCop(p, 0, false); }
      const a = -w + (i + 0.5) * step, jit = (this.rnd() - 0.5) * 0.3; c.air = false; c.slip = 0; c.stuck = 0;
      if (alongZ) { c.x = k * SP + a; c.z = m; c.h = (i % 2 ? Math.PI / 2 : -Math.PI / 2) + jit; } else { c.z = k * SP + a; c.x = m; c.h = (i % 2 ? 0 : Math.PI) + jit; }
      c.y = groundAt(c.x, c.z).y; c.speed = 0; c.vx = c.vz = 0; c.block = true; c.blockT = 80; made++;
    }
    return made > 0;
  }

  // --- Navigation: along the roads, one junction at a time ---------------------------------------------------------------
  navTarget(c, gx, gz, out) {
    if (!inCity(c.x, c.z, 20) || !inCity(gx, gz, 400)) { out[0] = gx; out[1] = gz; return; }
    if (NET.on) { netNavTarget(c, gx, gz, out); return; }
    const ci = clamp(Math.round(c.x / SP), -N, N), cj = clamp(Math.round(c.z / SP), -N, N), gi = clamp(Math.round(gx / SP), -N, N), gj = clamp(Math.round(gz / SP), -N, N);
    const offX = Math.abs(c.x - ci * SP), offZ = Math.abs(c.z - cj * SP), inJ = offX < hw(ci) + 4 && offZ < hw(cj) + 4;
    const fx = Math.sin(c.h), fz = Math.cos(c.h); let ni = ci, nj = cj;
    if (inJ) {                                                                                    // at a junction: turn towards the goal (the longer way first)
      const di = gi - ci, dj = gj - cj; if (di === 0 && dj === 0) { out[0] = gx; out[1] = gz; return; }
      const alongX = Math.abs(di) > Math.abs(dj) || (Math.abs(di) === Math.abs(dj) && Math.abs(fx) > Math.abs(fz));
      if (alongX && di !== 0) ni = ci + (di > 0 ? 1 : -1); else if (dj !== 0) nj = cj + (dj > 0 ? 1 : -1); else ni = ci + (di > 0 ? 1 : -1);
    } else if (offX <= offZ) {                                                                    // on a street along z: head for the next junction in the direction of travel
      nj = fz >= 0 ? Math.ceil(c.z / SP) : Math.floor(c.z / SP); if (nj === cj && Math.abs(c.z - cj * SP) < SP * 0.5) nj = cj + (fz >= 0 ? 1 : -1); ni = ci;
      if (gi === ci && (gz - c.z) * fz < 0 && Math.abs(gz - c.z) > 30) nj = fz >= 0 ? Math.floor(c.z / SP) : Math.ceil(c.z / SP);   // the goal is behind: turn round at the next junction anyway
    } else {
      ni = fx >= 0 ? Math.ceil(c.x / SP) : Math.floor(c.x / SP); if (ni === ci && Math.abs(c.x - ci * SP) < SP * 0.5) ni = ci + (fx >= 0 ? 1 : -1); nj = cj;
    }
    out[0] = clamp(ni, -N, N) * SP; out[1] = clamp(nj, -N, N) * SP;
  }

  // --- A cop driving ---------------------------------------------------------------------------------------------------
  // byYou: your doing (your guns, missiles, bombs, or you driving into it), not its own crash: destroying the one patrol car after you calls every unit.
  damageCop(c, amount, byYou = true) {
    if (c.wreck) return; c.hp -= amount;
    if (c.hp <= 0) {
      c.wreck = true; c.burn = 0; c.speed *= 0.4; this.kills++; this.heat = Math.min(5.99, this.heat + 0.35); if (this.solo && byYou) this.callEveryone();      // (the patrol car after you destroyed: every unit)
      this.messages.push(c.kind ? 'PURSUIT TRUCK DOWN' : 'CRUISER DOWN'); this.fx.explosion(c.x, c.y, c.z, 0.7); this.onBoom && this.onBoom(c.x, c.z, 0.7);
      c.vy = Math.max(c.vy || 0, 8 + this.rnd() * 3); c.air = true; c.rollRate = (this.rnd() - 0.5) * 8;          // (blown up: it goes up in the air for a second, high enough to drive under)
    }
  }
  groundTilt(c, dt) {
    const f = Math.sin(c.h), g = Math.cos(c.h), hl = c.len * 0.4;
    const yf = groundAt(c.x + f * hl, c.z + g * hl).y, yb = groundAt(c.x - f * hl, c.z - g * hl).y, tp = Math.atan2(yf - yb, hl * 2);
    c.pitch += (tp - c.pitch) * Math.min(1, dt * 12);
  }
  updateCop(c, dt, p, traffic, gx, gz, chase) {
    this.driveCop(c, dt, p, traffic, gx, gz, chase); pushFromWater(c, 2.4);
    if (!NET.on) { pushFromIsland(c, 2.4); return; }
    netIsland(c, 2.4);
    // (the new city: a cruiser lost off the road among the buildings, well away from you and out of sight, is taken off and another comes in)
    c.offT = !c.wreck && !c.block && roadSdf(c.x, c.z) > 4 && Math.hypot(c.x - p.x, c.z - p.z) > 70 && !c.sees ? (c.offT || 0) + dt : 0;
  }        // (cruisers can't drive into the river either)
  driveCop(c, dt, p, traffic, gx, gz, chase) {
    const gy = groundAt(c.x, c.z).y, rnd = () => this.rnd();
    if (c.wreck) {                                                                                  // a burning heap that slides to a stop
      c.burn += dt; c.x += c.vx * dt; c.z += c.vz * dt; c.h += c.spin * dt; const k = Math.exp(-1.8 * dt); c.vx *= k; c.vz *= k; c.spin *= k; c.speed = 0;
      if (c.air) { c.vy -= 18 * dt; c.y += c.vy * dt; c.roll += c.rollRate * dt; if (c.y <= gy) { c.y = gy; c.air = false; c.roll = clamp(c.roll, -0.35, 0.35); c.vx *= 0.5; c.vz *= 0.5; } } else { c.y = gy; this.groundTilt(c, dt); }
      if (c.burn < 22) this.fx.burn(c.x, c.y, c.z, dt);
      return;
    }
    if (c.air && c.hop) {                                                                           // off the end of a drawbridge after you: over the gap and down on the other leaf, or into the river
      c.vy -= 15 * dt; c.y += c.vy * dt; c.x += Math.sin(c.h) * c.speed * dt; c.z += Math.cos(c.h) * c.speed * dt; c.pitch += (clamp(-Math.atan2(c.vy, Math.max(6, c.speed)) * 0.6, -0.4, 0.4) - c.pitch) * Math.min(1, dt * 3);
      const e = leafEnd(c.x + Math.sin(c.h) * 2, c.z + Math.cos(c.h) * 2, c.y); if (e) { c.x += e.nx * e.pen; c.z += e.nz * e.pen; if (c.speed > 3) { this.damageCop(c, c.speed * 1.5, false); if (this.onHop) this.onHop('end', c); } c.speed = 0; }
      const w = drawAt(c.x, c.z);
      if (w && c.y < -1.4 && (w.gap || w.y > c.y + 1)) { c.air = c.hop = false; this.cops.splice(this.cops.indexOf(c), 1); if (this.onHop) this.onHop('splash', c); return; }
      if (c.y <= gy && gy - c.y < 1.2) { c.y = gy; c.air = c.hop = false; if (c.vy < -9) this.damageCop(c, -c.vy * 1.5, false); if (this.onHop) this.onHop('land', c); c.vy = 0; c.speed *= 0.86; }
      return;
    }
    if (c.air) {                                                                                    // thrown by an explosion
      c.vy -= 18 * dt; c.y += c.vy * dt; c.x += c.vx * dt; c.z += c.vz * dt; c.h += c.spin * dt; c.roll += c.rollRate * dt;
      if (c.y <= gy) { c.y = gy; c.air = false; if (c.vy < -6) this.damageCop(c, -c.vy * 3.5, false); c.vy = 0; c.roll *= 0.2; c.speed *= 0.4; }
      return;
    }
    if (DRAW.n && !c.block && c.speed > 2) {
      if (c.y - gy > 0.45 && drawAt(c.x - Math.sin(c.h) * 3, c.z - Math.cos(c.h) * 3)) { c.air = c.hop = true; c.vy = clamp(c.rise || 0, 0, 16); c.vx = c.vz = 0; return; }
      const r = (gy - c.y) / Math.max(dt, 1e-3); if (Math.abs(r) < 30) c.rise = (c.rise || 0) + (r - (c.rise || 0)) * Math.min(1, dt * 14);
    } else c.rise = 0;
    c.y = gy; c.roll *= Math.exp(-4 * dt); this.groundTilt(c, dt);
    if (c.block) {                                                                                  // part of a roadblock: parked across the street until the player is through (or it is shoved or wrecked)
      c.speed = 0; c.x += c.vx * dt; c.z += c.vz * dt; const kb = Math.exp(-3 * dt); c.vx *= kb; c.vz *= kb; c.blockT -= dt;
      const past = (c.x - p.x) * Math.sin(p.h) + (c.z - p.z) * Math.cos(p.h) < -25;
      if (c.blockT <= 0 || (past && Math.hypot(c.x - p.x, c.z - p.z) > 60)) c.block = false;
      return;
    }
    // Where to drive: the goal, along the roads when something is in the way.
    const dx = gx - c.x, dz = gz - c.z, dist = Math.hypot(dx, dz), tgt = this._nav || (this._nav = [0, 0]); tgt[0] = gx; tgt[1] = gz;
    c.dirT -= dt; if (c.dirT <= 0) { c.dirT = 0.12 + rnd() * 0.06; c.direct = dist < 22 || (this.canSee(c.x, c.z, gx, gz, 150) && raycastStatic(c.x, c.z, dx, dz, dist) >= dist - 2 && (!NET.on || netRoadLine(c.x, c.z, gx, gz))); }
    if (!c.direct) this.navTarget(c, gx, gz, tgt);
    let desired = Math.atan2(tgt[0] - c.x, tgt[1] - c.z), speedT = c.vmax;
    if (!c.direct && NET.on && c.navCap < speedT) speedT = c.navCap;                                    // (the new city: slow for the corner ahead)
    // Whiskers: look ahead for buildings and steer into the gap.
    const look = 10 + c.speed * 0.55, fx = Math.sin(c.h), fz = Math.cos(c.h);
    const dC = raycastStatic(c.x, c.z, fx, fz, look);
    if (NET.on) {
      // (the new city: its plots come right up to the pavements, so there is nearly always a building in one whisker or another. A building only turns a
      // cruiser if the way it wants to go runs into it, and then to whichever side of that way is clearer. Steering away from the nearest wall whatever the
      // way, as on the grid, sent cruisers off the road onto the lawns, and on along the gaps between the buildings, the road left behind them.)
      const reach = Math.min(look, Math.hypot(tgt[0] - c.x, tgt[1] - c.z) + 2), dW = raycastStatic(c.x, c.z, Math.sin(desired), Math.cos(desired), reach);
      if (dW < reach) {
        const dl = raycastStatic(c.x, c.z, Math.sin(desired - 0.6), Math.cos(desired - 0.6), reach), dr = raycastStatic(c.x, c.z, Math.sin(desired + 0.6), Math.cos(desired + 0.6), reach);
        desired += (Math.abs(dr - dl) > 1 ? (dr > dl ? 1 : -1) : (wrapAngle(desired - c.h) > 0 ? -1 : 1)) * (0.4 + 0.6 * (1 - dW / reach));
      }
      if (dC < look) speedT = Math.min(speedT, 6 + dC * 1.6);
    } else {
      const dL = raycastStatic(c.x, c.z, Math.sin(c.h - 0.5), Math.cos(c.h - 0.5), look * 0.8), dR = raycastStatic(c.x, c.z, Math.sin(c.h + 0.5), Math.cos(c.h + 0.5), look * 0.8);
      if (dC < look) { const side = dR > dL ? 1 : -1; desired = c.h + side * (0.5 + 0.9 * (1 - dC / look)); speedT = Math.min(speedT, 6 + dC * 1.6); }
      else if (dL < look * 0.5) desired = c.h + 0.35; else if (dR < look * 0.5) desired = c.h - 0.35;
    }
    // Traffic and other cops: slow for what is directly ahead, and ease away from it.
    for (const t of traffic.cars) {
      if (!t.active || !t.pts) continue; const ox = t.x - c.x, oz = t.z - c.z; if (ox * ox + oz * oz > 900) continue;
      const df = ox * fx + oz * fz, dl = ox * fz - oz * fx; if (df > 0 && df < 24 && Math.abs(dl) < 2.6) { speedT = Math.min(speedT, Math.max(5, df * 1.4)); desired -= (dl >= 0 ? -1 : 1) * 0.35; }
    }
    if (c.follow && !p.onFoot) {                                                                   // (pulling someone over: don't drive into them)
      const ox = p.x - c.x, oz = p.z - c.z, df = ox * fx + oz * fz, dl = ox * fz - oz * fx;
      if (df > 0 && df < 18 && Math.abs(dl) < 2.9) { speedT = Math.min(speedT, Math.max(0, (df - 5.5) * 1.3)); desired -= (dl >= 0 ? -1 : 1) * 0.45; }
      // And from further back, no faster than it could stop from, braking gently, short of them if they stopped (going away from it, their own speed on
      // top). The cap above alone starts 18 m back: at full speed that was too late, and a patrol car coming up on a car that had pulled over ran into it
      // at 40 km/h, sent it rolling on, and then took that for failing to stop.
      if (df > 0 && df < 60 && Math.abs(dl) < 4) { const pv = p.worldVel ? p.worldVel() : [Math.sin(p.h || 0) * (p.speed || 0), Math.cos(p.h || 0) * (p.speed || 0)], away = Math.max(0, pv[0] * fx + pv[1] * fz); speedT = Math.min(speedT, away + Math.sqrt(2 * 9 * Math.max(0, df - 5.5))); }
    }
    for (const o of this.cops) {
      if (o === c) continue; const ox = o.x - c.x, oz = o.z - c.z; if (ox * ox + oz * oz > 196) continue;
      const dl = ox * fz - oz * fx, df = ox * fx + oz * fz; if (df > -3 && Math.abs(dl) < 3.2) desired += (dl >= 0 ? -1 : 1) * 0.25;
    }
    let err = wrapAngle(desired - c.h); speedT *= clamp(1.15 - Math.abs(err) / 1.5, 0.3, 1);
    if (NET.on) {
      // (the new city's streets are narrower than the grid's, and curve.) Turning right round: towards the middle of the road, so the turning circle is on
      // the road (the other way it went over the kerb onto the lawn), and slowly.
      if (Math.abs(err) > 2.2) {
        const R = nearestRoad(c.x, c.z);
        if (R && R.d < R.e.hw + 6) { const e = R.e, i = R.i, lat = (e.x[i] + (e.x[i + 1] - e.x[i]) * R.t - c.x) * fz - (e.z[i] + (e.z[i + 1] - e.z[i]) * R.t - c.z) * fx; if (Math.abs(lat) > 0.5 && lat * err < 0) err += err > 0 ? -Math.PI * 2 : Math.PI * 2; }
      }
      if ((!c.direct || dist > 25) && Math.abs(err) > 1.2) speedT = Math.min(speedT, Math.abs(err) > 2.2 ? 5 : 7);
      // No faster than it can turn onto the point it is steering for (at speed it ran wide of a bend, off the road). At speed v it turns on a circle of
      // radius v (1 + v / 16) / 2.3 (maxYaw, below); the circle that reaches a point L ahead, err off its heading, has radius L / (2 sin err).
      const L = Math.max(4, Math.hypot(tgt[0] - c.x, tgt[1] - c.z)), sn = Math.sin(Math.min(Math.abs(err), Math.PI / 2));
      if (sn > 0.02) speedT = Math.min(speedT, Math.max(5, 8 * (Math.sqrt(1 + 2.3 * L / (2 * sn) / 4) - 1)));
      // Coming up on you (or on where you were seen): braking in good time, to stop beside you rather than charging past at full speed. (A cruiser that
      // missed a car standing still went on across the lawns, far too fast to turn.) A car getting away is still chased and rammed (below).
      if (chase && !p.onFoot) { const pv = p.worldVel ? p.worldVel() : [Math.sin(p.h || 0) * (p.speed || 0), Math.cos(p.h || 0) * (p.speed || 0)], away = Math.max(0, (pv[0] * dx + pv[1] * dz) / (dist || 1)); speedT = Math.min(speedT, away + Math.sqrt(2 * 12 * Math.max(0, dist - 6))); }
    }
    if (chase && dist < 30 && p.speed > 3 && !p.onFoot) speedT = Math.max(speedT, p.speed * 1.08);   // close in on the player and ram
    if (c.follow) {                                                                                     // a patrol car pulling someone over: up behind them, matching their speed, stopping where it is told (stop.js)
      const G = this.stopGoal, v = G ? G.v || 0 : 0; speedT = Math.min(speedT, dist < 2.5 ? 0 : v + (dist - 2.5) * (G && G.park ? 0.7 : 1.1));
      if (c.held || (G && G.hold)) speedT = 0;
      if (G && G.park && Math.hypot(p.x - c.x, p.z - c.z) < 8) speedT = Math.min(speedT, 2.5);          // (pulling in behind a stopped car: creeping, so it does not shunt it)
    }
    if (this.officers && this.officers.holds(c, dist)) speedT = 0;                                      // an officer's car: pulled up while its officers are out (see officers.js)
    if (c.waitOff) speedT = 0;                                                                          // (its officer is running back to it: stop.js)
    else if (chase && p.onFoot && dist < 26) speedT = Math.min(speedT, Math.max(1.5, (dist - 3) * 0.5));   // a person on foot: slow right down beside them (and cut them off)
    if (!chase && !c.follow && dist < 40) speedT = Math.min(speedT, 14);                              // reached the last known position: ease off and look around
    if (c.slip > 0) { c.slip -= dt; speedT = Math.min(speedT, 4); err += Math.sin(this.time * 14 + c.flash * 9) * 1.4; c.spin = 3.6 * (c.flash > 0.5 ? 1 : -1); } else c.spin = 0;
    const maxYaw = 2.3 / (1 + c.speed / 16), turn = clamp(err * 4.0, -maxYaw, maxYaw); c.h += turn * dt + c.spin * dt; c.roll += turn * c.speed * 0.0016 * dt * 20;
    c.speed += clamp(speedT - c.speed, -26 * dt, (c.kind ? 9 : 12) * dt); if (c.speed < 0) c.speed = 0;
    const ox0 = c.x, oz0 = c.z;                                                                        // (where it was at the start of this step, to tell when it is stuck)
    const sx = Math.sin(c.h) * c.speed + c.vx, sz = Math.cos(c.h) * c.speed + c.vz; c.x += sx * dt; c.z += sz * dt; const k = Math.exp(-3 * dt); c.vx *= k; c.vz *= k;
    // The buildings: push out and scrub speed.
    for (const off of [1.4, 0, -1.4]) {
      const px = c.x + Math.sin(c.h) * off, pz = c.z + Math.cos(c.h) * off, hit = pushOutStatic(px, pz, 1.0);
      if (hit) {
        c.x += hit.nx * hit.pen; c.z += hit.nz * hit.pen; const into = Math.abs(hit.nx * Math.sin(c.h) + hit.nz * Math.cos(c.h));
        if (c.speed > 10) this.damageCop(c, (c.speed - 10) * into * 0.35 * dt * 6, false); c.speed *= 1 - 0.9 * into * Math.min(1, dt * 6);
      }
    }
    if (c.x < coastX(c.z) + 70) { c.x = coastX(c.z) + 70; c.speed *= 0.7; }
    c.stuck = (Math.hypot(c.x - ox0, c.z - oz0) < 0.25 * dt * 10 && dist > 40 && !c.held) ? c.stuck + dt : Math.max(0, c.stuck - dt);
    // Cars in the way get shoved aside (and the cop is slowed).
    for (const t of traffic.cars) {
      if (!t.active || !t.pts || t.mode === 'wreck') continue; if ((t.x - c.x) ** 2 + (t.z - c.z) ** 2 > 36) continue;
      const tf = [Math.sin(t.h), Math.cos(t.h)], tr = t.rad || 0.95, tm = t.mass || 1400;
      for (const co of [-1.2, 1.2]) for (const to of [-t.len * 0.28, t.len * 0.28]) {
        const cx = c.x + Math.sin(c.h) * co, cz = c.z + Math.cos(c.h) * co, qx = t.x + tf[0] * to, qz = t.z + tf[1] * to, ddx = cx - qx, ddz = cz - qz, d = Math.hypot(ddx, ddz), r = c.rad + tr; if (d >= r || d < 1e-5) continue;
        const nx = ddx / d, nz = ddz / d, pen = r - d, share = tm / (tm + c.mass); c.x += nx * pen * share; c.z += nz * pen * share; t.x -= nx * pen * (1 - share); t.z -= nz * pen * (1 - share);
        const tv = traffic.velocityOf(t), rel = Math.max(0, c.speed - (tv[0] * Math.sin(c.h) + tv[1] * Math.cos(c.h))); c.speed *= 0.85;
        traffic.knock(t, tv[0] - nx * rel * c.mass / (c.mass + tm) * 0.9, tv[1] - nz * rel * c.mass / (c.mass + tm) * 0.9, (rnd() - 0.5) * rel * 0.15);
        if (traffic.damage(t, rel * 0.6)) { this.civilians++; this.heat = Math.min(5.99, this.heat + 0.12); this.fx.explosion(t.x, (t.y || 0) + 0.5, t.z, 0.7); }
        this.damageCop(c, rel * 0.25 * tm / 2500, false);
      }
    }
    // Oil.
    for (const o of this.oils) { const ox = c.x - o.x, oz = c.z - o.z; if (ox * ox + oz * oz < o.r * o.r && c.speed > 7 && c.slip <= 0) { c.slip = 1.7; this.fx.puff(c.x, c.y + 0.3, c.z, 0, 0.5, 0, 1.2, 1.2, 0.4, 0.35); } }
  }

  // --- The cops against the player --------------------------------------------------------------------------------------
  collidePlayer(car) {
    if (!this.active || this.result !== 'running') return;
    const f = car.fwd, { offs, r: RAD } = carCircles(car);
    const pv = this.mode === 'stop' || this.solo ? car.worldVel() : null;
    for (const c of this.cops) {
      const dx0 = c.x - car.x, dz0 = c.z - car.z; if (dx0 * dx0 + dz0 * dz0 > 100) continue; const cf = [Math.sin(c.h), Math.cos(c.h)];
      if (car.airT > 0.08 && car.baseY + car.hv - c.y > 1.35) continue;                               // (you, flying over it)
      if (c.air && c.y - groundAt(c.x, c.z).y > AIR_CLEAR) continue;                                  // (up in the air over you: you drive under it, untouched)
      // (pulled over, or one patrol car after you: whose fault is a knock? Whoever was closing on the other faster, before it.)
      let yours = false; if (pv) { const dl = Math.hypot(dx0, dz0) || 1, mine = (pv[0] * dx0 + pv[1] * dz0) / dl, its = -(cf[0] * dx0 + cf[1] * dz0) * c.speed / dl; yours = mine > 4 && mine > its + 2; }
      for (const off of offs) for (const co of [-c.len * 0.3, 0, c.len * 0.3]) {
        const px = car.x + f[0] * off, pz = car.z + f[1] * off, ox = c.x + cf[0] * co, oz = c.z + cf[1] * co, dx = px - ox, dz = pz - oz, dist = Math.hypot(dx, dz), r = RAD + c.rad; if (dist >= r || dist < 1e-5) continue;
        const nx = dx / dist, nz = dz / dist, pen = r - dist, mt = c.wreck ? c.mass * 1.8 : c.mass, share = mt / (mt + car.s.mass);
        car.x += nx * pen * share; car.z += nz * pen * share; c.x -= nx * pen * (1 - share); c.z -= nz * pen * (1 - share);
        const cv = [cf[0] * c.speed + c.vx, cf[1] * c.speed + c.vz], j = applyImpulse(car, ox + nx * c.rad, oz + nz * c.rad, nx, nz, 0.25, 0.2, null, 1 / mt, cv);
        if (j > 0) {
          const dv = j / car.s.mass; c.vx -= nx * j / mt; c.vz -= nz * j / mt; c.speed *= 0.75; c.spin += (this.rnd() - 0.5) * j / mt * 0.6; if (dv > 2) c.roll += (this.rnd() - 0.5) * 0.3;
          const dmg = Math.max(0, dv - 3) * 0.9 * (this.shieldT > 0 ? 0.2 : 1); this.health -= this.hurtK(dmg); this.damageFlash = Math.min(1, this.damageFlash + dmg * 0.04); this.shake = Math.min(1, this.shake + dv * 0.025);
          c.hp -= Math.max(0, j / mt - 1.5) * 5 + Math.max(0, j / car.s.mass - 1.5);
          if (c.hp <= 0 && !c.wreck) this.damageCop(c, 1, yours);
          if (yours) this.rammed = Math.max(this.rammed, dv);                                         // (driving into the patrol car that is pulling you over: stop.js calls everyone)
          else if (this.mode === 'stop') this.bumpedT = 1.5;                                          // (its fault, pulling in: the knock it gave your car is not you driving off: stop.js)
          if (this.onCrash) this.onCrash(j);
        }
      }
    }
  }
  // Police cars and a person on foot: a cruiser at speed knocks you flat.
  collideWalker(w) {
    if (!this.active || this.result !== 'running' || w.interior) return;
    for (const c of this.cops) {
      const dx = w.x - c.x, dz = w.z - c.z; if (dx * dx + dz * dz > 49 || c.speed < 4) continue;
      const fx = Math.sin(c.h), fz = Math.cos(c.h), a = clamp(dx * fx + dz * fz, -c.len / 2, c.len / 2), d = Math.hypot(dx - fx * a, dz - fz * a);
      if (d < c.rad + 0.35) { w.knockDown(fx * c.speed * 0.7 + (dx - fx * a) * 2, fz * c.speed * 0.7 + (dz - fz * a) * 2, { at: 'legs' }); c.speed *= 0.5; if (this.onCrash) this.onCrash(9000); }
    }
  }
  // Damage from walls and other cars (the physics' hit callback).
  playerHit(impulse, mass) {
    if (!this.active || this.result !== 'running') return;
    const dv = impulse / mass; if (dv < 6) return;
    const dmg = (dv - 6) * 0.55 * (this.shieldT > 0 ? 0.35 : 1); this.health -= this.hurtK(dmg); this.damageFlash = Math.min(1, this.damageFlash + dmg * 0.03); this.shake = Math.min(1, this.shake + dv * 0.02);
  }

  // --- Explosions and the guns --------------------------------------------------------------------------------------------
  explode(x, z, y, power, radius, dmg, p, traffic) {
    this.fx.explosion(x, y, z, power); this.onBoom && this.onBoom(x, z, power);
    for (const c of this.cops) {
      const dx = c.x - x, dz = c.z - z, d = Math.hypot(dx, dz); if (d > radius) continue; const fall = 1 - d / radius, nx = d > 0.1 ? dx / d : 0, nz = d > 0.1 ? dz / d : 1;
      this.damageCop(c, dmg * fall); c.vx += nx * 30 * fall * power; c.vz += nz * 30 * fall * power; c.vy = (c.air ? c.vy : 0) + 5 + 9 * fall * power; c.air = true; c.spin = (this.rnd() - 0.5) * 6; c.rollRate = (this.rnd() - 0.5) * 9 * fall; c.speed *= 0.5;
    }
    for (const t of traffic.cars) {
      if (!t.active || !t.pts) continue; const dx = t.x - x, dz = t.z - z, d = Math.hypot(dx, dz); if (d > radius) continue; const fall = 1 - d / radius, nx = d > 0.1 ? dx / d : 0, nz = d > 0.1 ? dz / d : 1;
      traffic.knock(t, nx * 26 * fall * power, nz * 26 * fall * power, (this.rnd() - 0.5) * 6 * fall);
      if (traffic.damage(t, dmg * fall * 0.9)) { this.civilians++; this.heat = Math.min(5.99, this.heat + 0.12); }
    }
    const dx = p.x - x, dz = p.z - z, d = Math.hypot(dx, dz);
    if (d < radius * 0.8) { const fall = 1 - d / (radius * 0.8); this.health -= this.hurtK(dmg * fall * 0.15 * (this.shieldT > 0 ? 0.3 : 1)); this.damageFlash = Math.min(1, this.damageFlash + fall * 0.4); }
    this.shake = Math.min(1, Math.max(this.shake, power * 0.9 / (1 + d * 0.04)));
    if (this.officers) this.officers.blast(x, z, y, radius, dmg);
    if (this.brawl) this.brawl.blast(x, z, y, radius, dmg);
    if (this.heli) this.heli.blast(x, y, z, radius, dmg);
  }
  muzzle(p, side) {
    const f = Math.sin(p.h), g = Math.cos(p.h), lx = Math.cos(p.h), lz = -Math.sin(p.h), d = p.muzzleZ ?? 2.5;   // (d: from the centre of mass to the nose, set for each car in main.js)
    return [p.x + f * d + lx * side * 0.42, p.bodyY + 0.5, p.z + g * d + lz * side * 0.42];
  }
  fireGuns(dt, p, traffic) {
    this.fireT += dt; const RATE = 1 / 16, rnd = () => this.rnd();
    while (this.fireT >= RATE) {
      this.fireT -= RATE; this.alt ^= 1; const side = this.alt ? 1 : -1, m = this.muzzle(p, side), spread = 0.012, a = p.h + (rnd() - 0.5) * 2 * spread, dx = Math.sin(a), dz = Math.cos(a), maxD = 150;
      let bestT = Math.min(maxD, raycastStatic(m[0], m[2], dx, dz, maxD)), hitCop = -1, hitCar = null;
      const circleHit = (cx, cz, r) => { const ox = cx - m[0], oz = cz - m[2], t = ox * dx + oz * dz; if (t < 0 || t > bestT) return -1; const d2 = ox * ox + oz * oz - t * t; if (d2 > r * r) return -1; return t - Math.sqrt(Math.max(0, r * r - d2)); };
      for (let i = 0; i < this.cops.length; i++) { const c = this.cops[i]; if (c.wreck) continue; const cf = [Math.sin(c.h), Math.cos(c.h)]; for (const co of [-c.len * 0.3, 0, c.len * 0.3]) { const t = circleHit(c.x + cf[0] * co, c.z + cf[1] * co, c.rad + 0.15); if (t >= 0 && t < bestT) { bestT = t; hitCop = i; hitCar = null; } } }
      for (const t of traffic.cars) { if (!t.active || !t.pts || t.mode === 'wreck') continue; const tf = [Math.sin(t.h), Math.cos(t.h)]; for (const to of [-t.len * 0.28, t.len * 0.28]) { const tt = circleHit(t.x + tf[0] * to, t.z + tf[1] * to, (t.rad || 0.95) + 0.15); if (tt >= 0 && tt < bestT) { bestT = tt; hitCop = -1; hitCar = t; } } }
      const ex = m[0] + dx * bestT, ez = m[2] + dz * bestT, ey = m[1] - 0.15;
      this.fx.tracer(m[0], m[1], m[2], ex, ey, ez, 0.045, 0.07); this.fx.muzzle(m[0], m[1], m[2], dx, dz); this.onGun && this.onGun();
      const sparks = n => { for (let s = 0; s < n; s++) this.fx.spark(ex, ey, ez, (rnd() - 0.5) * 8, rnd() * 6, (rnd() - 0.5) * 8, 0.35); };
      if (hitCop >= 0) { this.damageCop(this.cops[hitCop], 7.5); sparks(3); }
      else if (hitCar) { if (traffic.damage(hitCar, 7.5)) { this.civilians++; this.heat = Math.min(5.99, this.heat + 0.12); this.fx.explosion(hitCar.x, 0.5, hitCar.z, 0.7); this.onBoom && this.onBoom(hitCar.x, hitCar.z, 0.7); } sparks(3); }
      else if (bestT < maxD) { sparks(2); this.fx.puff(ex, ey, ez, 0, 0.5, 0, 0.4, 0.7, 0.5, 0.3, 1.0); }
    }
  }

  // --- The mission -------------------------------------------------------------------------------------------------------
  update(dt, p, traffic, inp) {
    const rnd = () => this.rnd();
    if (!this.active) return;
    this.pulse += dt; navTick(dt);
    if (this.mode === 'stop') { this.updateStop(dt, p, traffic); return; }
    if (this.result !== 'running') {
      this.endT += dt; this.shake *= Math.exp(-3 * dt); this.damageFlash *= Math.exp(-2 * dt);
      for (const c of this.cops) { this.updateCop(c, dt, p, traffic, p.x, p.z, false); c.speed *= Math.exp(-2 * dt); }
      return;
    }
    this.target = p; this.time += dt; this.shake *= Math.exp(-4 * dt); this.damageFlash *= Math.exp(-2.5 * dt); const pspeed = p.speed;
    // Who can see you?
    let any = false; this.nearest = 1e9;
    for (const c of this.cops) {
      c.seeT -= dt; if (c.seeT <= 0) { c.seeT = 0.1 + rnd() * 0.05; c.sees = !c.wreck && this.canSee(c.x, c.z, p.x, p.z, p.sight || 200); }     // (on foot you are seen from less far, and less still crouching)
      if (c.wreck) c.sees = false;
      if (c.sees) any = true; if (!c.wreck) this.nearest = Math.min(this.nearest, Math.hypot(c.x - p.x, c.z - p.z));
    }
    if (this.time < 6) any = true;                                                   // the first few seconds: the radio has told them just where you are
    if (this.heliSees) any = true;                                                   // the helicopter has the searchlight on you
    this.spotted = any; if (any) { this.lastSeenX = p.x; this.lastSeenZ = p.z; }
    this.spotCool -= dt;
    if (this.spotted !== this.wasSpotted) { if (this.spotCool <= 0 && this.time > 4) { this.messages.push(this.spotted ? 'SPOTTED' : 'OUT OF SIGHT - STAY HIDDEN'); this.spotCool = 3; } this.wasSpotted = this.spotted; }
    if (this.spotted) this.heat = Math.min(5.99, this.heat + dt / 42); else this.heat = Math.max(this.minHeat || 1, this.heat - dt / 70);
    if (this.solo) this.heat = Math.min(this.heat, 1.95);                     // (one patrol car after you stays one star, whatever else is knocked over)
    if (this.stars !== this.lastStars) { if (this.stars > this.lastStars) this.messages.push('HEAT ' + this.stars); this.lastStars = this.stars; this.maxStars = Math.max(this.maxStars, this.stars); }
    // To get away you must stay out of sight for a while (hiddenNeeded: a minute in the chase event, 15 s when you are wanted in the city). Being seen for
    // more than half a second starts the count again.
    if (this.spotted) { this.spotAcc += dt; if (this.spotAcc > 0.5) this.hidden = 0; } else { this.spotAcc = Math.max(0, this.spotAcc - dt * 2); this.hidden += dt; }
    if (this.hideout) this.hidden = Math.min(this.hidden, 0);                 // (waiting outside a building you are in does not make them give up)
    if (this.hidden >= this.hiddenNeeded) { this.result = 'escaped'; this.messages.push('YOU LOST THEM'); return; }
    // Cops: spawn up to the wanted level, drive, retire the wrecks.
    this._firers = 0; for (const c of this.cops) if (c.burst > 0 && !c.wreck) this._firers++;
    this.blockT -= dt;
    if (this.blockT <= 0 && this.stars >= 3 && !p.onFoot && pspeed > 10 && inCity(p.x, p.z, -60) && !this.cops.some(c => c.block && !c.wreck)) {
      if (this.makeRoadblock(p)) { this.messages.push('ROADBLOCK AHEAD'); this.blockT = 45; } else this.blockT = 4;
    }
    this.spawnT -= dt; let alive = 0, trucks = 0; for (const c of this.cops) if (!c.wreck) { alive++; if (c.kind) trucks++; }
    if (this.spawnT <= 0 && alive < this.desiredCops() && this.cops.length < CAP) { this.spawnCop(p, (this.stars >= 4 && trucks < this.stars - 1) ? 1 : 0, this.spotted); this.spawnT = this.spotted ? 0.7 : 2.0; }
    for (let i = 0; i < this.cops.length;) {
      const c = this.cops[i]; let gx = this.spotted ? p.x + Math.sin(p.h) * pspeed * 0.6 : this.lastSeenX, gz = this.spotted ? p.z + Math.cos(p.h) * pspeed * 0.6 : this.lastSeenZ;
      if (!this.spotted) {
        c.roam -= dt;
        if (Math.hypot(c.x - this.lastSeenX, c.z - this.lastSeenZ) < 35 && c.roam <= 0) { c.roam = 6 + rnd() * 5; const a = rnd() * 6.2832, r = 80 + rnd() * 140; c.rx = this.lastSeenX + Math.sin(a) * r; c.rz = this.lastSeenZ + Math.cos(a) * r; }
        if (c.roam > 0 && c.rx !== 0) { gx = c.rx; gz = c.rz; }
      }
      this.updateCop(c, dt, p, traffic, gx, gz, this.spotted);
      if (this.spotted && !this.solo) this.carFire(c, dt, p);          // (one patrol car after a driver who would not stop does not open fire)
      const farAway = Math.hypot(c.x - p.x, c.z - p.z) > 480, dead = c.wreck && c.burn > 24;
      if (dead || (!c.wreck && (farAway || c.stuck > 3 || c.offT > 2.5))) {
        if (c.wreck) { this.cops[i] = this.cops[this.cops.length - 1]; this.cops.pop(); continue; }
        const kind = c.kind, hp = c.hp, n = this.spawnCop(p, kind, this.spotted); n.hp = hp; this.cops.pop(); this.cops[i] = n;
      }
      i++;
    }
    for (let a = 0; a < this.cops.length; a++) for (let b = a + 1; b < this.cops.length; b++) {          // cops don't drive through each other
      const A = this.cops[a], B = this.cops[b], dx = B.x - A.x, dz = B.z - A.z, d = Math.hypot(dx, dz), r = 2.1; if (d >= r || d < 1e-4) continue;
      const nx = dx / d, nz = dz / d, pen = (r - d) * 0.5; A.x -= nx * pen; A.z -= nz * pen; B.x += nx * pen; B.z += nz * pen; if (!A.wreck && !B.wreck) { A.speed *= 0.97; B.speed *= 0.97; }
    }
    // Gadgets.
    this.gunHeat = Math.max(0, this.gunHeat - dt * (this.jammed ? 0.35 : 0.22)); if (this.jammed && this.gunHeat < 0.35) this.jammed = false;
    const firing = inp.fire && !this.jammed; this.gunOut += ((firing ? 1 : 0) - this.gunOut) * Math.min(1, dt * (firing ? 14 : 3));
    if (firing) { this.fireGuns(dt, p, traffic); this.gunHeat += dt * 0.26; if (this.gunHeat >= 1) { this.jammed = true; this.messages.push('GUNS OVERHEATED'); } } else this.fireT = 1 / 16;
    this.regenMissile += dt; if (this.ammoMissile < 6 && this.regenMissile > MISSILE_RELOAD) { this.ammoMissile++; this.regenMissile = 0; }
    this.regenBomb += dt; if (this.ammoBomb < 4 && this.regenBomb > BOMB_RELOAD) { this.ammoBomb++; this.regenBomb = 0; }
    this.cdOil = Math.max(0, this.cdOil - dt); this.cdSmoke = Math.max(0, this.cdSmoke - dt); this.cdShield = Math.max(0, this.cdShield - dt); this.shieldT = Math.max(0, this.shieldT - dt);
    const fx = Math.sin(p.h), fz = Math.cos(p.h), vel = p.worldVel(), y0 = p.bodyY;
    if (inp.missile && this.ammoMissile > 0) {                                                                // a homing missile from the grille
      this.ammoMissile--; const m = this.muzzle(p, 0), ms = { x: m[0], z: m[2], y: m[1], h: p.h, speed: Math.max(pspeed, 25), age: 0, target: -1 };
      let bestA = 0.6, bestD = 1e9;
      for (let i = 0; i < this.cops.length; i++) { const c = this.cops[i]; if (c.wreck) continue; const dx = c.x - p.x, dz = c.z - p.z, d = Math.hypot(dx, dz); if (d > 260 || d < 8) continue; const ang = Math.abs(wrapAngle(Math.atan2(dx, dz) - p.h)); if (ang < bestA && d < bestD + 80) { bestA = ang; bestD = d; ms.target = i; } }
      if (ms.target >= 0) ms.tc = this.cops[ms.target];
      this.missiles.push(ms); this.fx.flash(m[0], m[1], m[2], 1.6, 0.15, 6, 1, 0.8, 0.4); this.messages.push(ms.target >= 0 ? 'MISSILE - LOCKED' : 'MISSILE'); this.onMissile && this.onMissile();
    }
    if (inp.bomb && this.ammoBomb > 0) { this.ammoBomb--; this.bombs.push({ x: p.x - fx * 2.6, z: p.z - fz * 2.6, y: y0 + 0.2, vx: vel[0] * 0.25, vz: vel[1] * 0.25, age: 0 }); this.messages.push('BOMB DROPPED'); this.onBeep && this.onBeep(520); }
    if (inp.oil && this.cdOil <= 0) { this.cdOil = COOLDOWN.oil; this.oils.push({ x: p.x - fx * 5.5, z: p.z - fz * 5.5, r: 6.5, age: 0, life: 16 }); this.messages.push('OIL SLICK'); this.onBeep && this.onBeep(300); }
    if (inp.smoke && this.cdSmoke <= 0) {
      this.cdSmoke = COOLDOWN.smoke; this.smokes.push({ x: p.x - fx * 6, z: p.z - fz * 6, r: 11, age: 0, life: 14 }, { x: p.x - fx * 18, z: p.z - fz * 18, r: 11, age: 0, life: 14 }); this.messages.push('SMOKE SCREEN'); this.onBeep && this.onBeep(210);
      for (let i = 0; i < 46; i++) { const t = rnd(), a = rnd() * 6.2832, r = rnd() * 9; this.fx.puff(p.x - fx * (3 + t * 24) + Math.sin(a) * r, 0.8 + rnd() * 3, p.z - fz * (3 + t * 24) + Math.cos(a) * r, rnd() - 0.5, 0.4, rnd() - 0.5, 4 + rnd() * 4, 9 + rnd() * 4, 0.62, 0.75, 0.25); }
    }
    if (inp.shield && this.cdShield <= 0) { this.shieldT = 6; this.cdShield = COOLDOWN.shield; this.messages.push('ARMOUR UP'); this.onBeep && this.onBeep(760); }
    for (let i = 0; i < this.missiles.length;) {                                                                // missiles
      const m = this.missiles[i]; m.age += dt; m.speed = Math.min(105, m.speed + 70 * dt);
      if (m.tc && !m.tc.wreck) { const want = Math.atan2(m.tc.x - m.x, m.tc.z - m.z); m.h += clamp(wrapAngle(want - m.h), -2.6 * dt, 2.6 * dt); }
      const step = m.speed * dt, dx = Math.sin(m.h), dz = Math.cos(m.h); let boom = m.age > 5;
      if (raycastStatic(m.x, m.z, dx, dz, step + 1) < step + 0.9) boom = true;
      m.x += dx * step; m.z += dz * step; const gy = groundAt(m.x, m.z).y; m.y = Math.max(m.y + (gy + 0.9 - m.y) * Math.min(1, dt * 6), gy + 0.5);
      for (const c of this.cops) if (!c.wreck && Math.hypot(c.x - m.x, c.z - m.z) < 2.6) boom = true;
      for (const t of traffic.cars) if (t.active && t.pts && t.mode !== 'wreck' && Math.hypot(t.x - m.x, t.z - m.z) < 2.6) boom = true;
      this.fx.puff(m.x - dx * 1.2, m.y, m.z - dz * 1.2, 0, 0.3, 0, 0.5, 1.4, 0.55, 0.5, 1.3); this.fx.fire(m.x - dx * 1.0, m.y, m.z - dz * 1.0, 0, 0, 0, 0.45, 0.18);
      if (boom) { this.explode(m.x, m.z, m.y, 1.0, 10, 170, p, traffic); this.missiles[i] = this.missiles[this.missiles.length - 1]; this.missiles.pop(); continue; }
      i++;
    }
    for (let i = 0; i < this.bombs.length;) {                                                                   // bombs go off when something drives close
      const b = this.bombs[i]; b.age += dt; const k = Math.exp(-2 * dt); b.vx *= k; b.vz *= k; b.x += b.vx * dt; b.z += b.vz * dt; b.y = groundAt(b.x, b.z).y + 0.3; let boom = b.age > 40;
      if (b.age > 0.8) { for (const c of this.cops) if (!c.wreck && Math.hypot(c.x - b.x, c.z - b.z) < 6) boom = true; for (const t of traffic.cars) if (t.active && t.pts && t.mode !== 'wreck' && Math.hypot(t.x - b.x, t.z - b.z) < 4) boom = true; }
      if (boom) { this.explode(b.x, b.z, b.y, 1.6, 15, 260, p, traffic); this.bombs[i] = this.bombs[this.bombs.length - 1]; this.bombs.pop(); continue; }
      i++;
    }
    for (let i = 0; i < this.oils.length;) {
      const o = this.oils[i]; o.age += dt;
      for (const t of traffic.cars) { if (!t.active || !t.pts || t.mode !== 'drive') continue; const ox = t.x - o.x, oz = t.z - o.z; if (ox * ox + oz * oz < o.r * o.r && t.speed > 6) traffic.knock(t, Math.sin(t.h) * t.speed * 0.8, Math.cos(t.h) * t.speed * 0.8, (rnd() - 0.5) * 5); }
      if (o.age > o.life) { this.oils[i] = this.oils[this.oils.length - 1]; this.oils.pop(); } else i++;
    }
    for (let i = 0; i < this.smokes.length;) { const s = this.smokes[i]; s.age += dt; if (s.age > s.life) { this.smokes[i] = this.smokes[this.smokes.length - 1]; this.smokes.pop(); } else i++; }
    // Wrecks of civilian cars burn too.
    for (const t of traffic.cars) if (t.mode === 'wreck' && t.burn < 20 && (t.x - p.x) ** 2 + (t.z - p.z) ** 2 < 260 * 260) this.fx.burn(t.x, t.y || 0, t.z, dt * 0.7);
    // Win or lose.
    let close = 0, grab = 0; const gr = p.onFoot ? 4.5 : 6.5; for (const c of this.cops) if (!c.wreck) { const d = Math.hypot(c.x - p.x, c.z - p.z); if (d < 9) close++; if (d < gr) grab++; }
    if (this.officers) { const n = this.officers.nearCount(p, 2.8); grab += n; close += n; }        // an officer right beside you arrests you too
    // In a car you are caught when boxed in and stopped; on foot, when a cop is right beside you for a couple of seconds.
    // Walking or standing still beside them lets them cuff you; a jog (about 4 m/s) or a sprint breaks away, and the progress drains twice as fast as it fills.
    if (this.hideout) { grab = 0; close = 0; }
    this.bustMax = p.onFoot ? 3.4 : 4;
    if (p.onFoot ? grab >= 1 && pspeed < 3.0 : pspeed < 2.5 && close >= 2) { if (this.bustT <= 0.001) this.messages.push(p.onFoot ? 'POLICE: STOP! HANDS WHERE WE CAN SEE THEM' : 'BOXED IN: BREAK OUT'); this.bustT += dt; } else this.bustT = Math.max(0, this.bustT - dt * 2);
    this.bustFrac = clamp(this.bustT / this.bustMax, 0, 1);
    if (this.bustT > this.bustMax) { this.result = 'busted'; this.messages.push('BUSTED'); }
    if (this.health <= 0) { this.health = 0; this.result = 'wrecked'; this.messages.push('WRECKED'); this.fx.explosion(p.x, y0, p.z, 1.2); this.onBoom && this.onBoom(p.x, p.z, 1.2); }
    if (this.health < 35 && rnd() < dt * 18) this.fx.puff(p.x + fx * 1.6, y0 + 0.9, p.z + fz * 1.6, 0, 1.0, 0, 0.6, 1.6, this.health < 15 ? 0.1 : 0.35, 0.6, 1.6);
    if (this.health < 15 && rnd() < dt * 14) this.fx.fire(p.x + fx * 1.7, y0 + 0.8, p.z + fz * 1.7, 0, 1.0, 0, 0.35, 0.4);
  }

  // One patrol car pulling someone over: it sees, it drives to stopGoal (or straight to you), and nothing else happens: no heat, no guns, no backup.
  updateStop(dt, p, traffic) {
    const rnd = () => this.rnd();
    this.time += dt; this.shake *= Math.exp(-4 * dt); this.damageFlash *= Math.exp(-2.5 * dt);
    let any = false; this.nearest = 1e9;
    for (const c of this.cops) {
      c.seeT -= dt; if (c.seeT <= 0) { c.seeT = 0.1 + rnd() * 0.05; c.sees = !c.wreck && this.canSee(c.x, c.z, p.x, p.z, p.sight || 200); }
      if (c.sees) any = true; if (!c.wreck) this.nearest = Math.min(this.nearest, Math.hypot(c.x - p.x, c.z - p.z));
    }
    this.spotted = any; if (any) { this.lastSeenX = p.x; this.lastSeenZ = p.z; }
    const G = this.stopGoal;
    for (let i = this.cops.length - 1; i >= 0; i--) if (this.cops[i].wreck && this.cops[i].burn > 24) this.cops.splice(i, 1);
    for (const c of [...this.cops]) {
      this.updateCop(c, dt, p, traffic, G ? G.x : p.x, G ? G.z : p.z, false);
      if (c.wreck) { if (c === this.stopCar && !c.held) { c.follow = false; this.patrolCar(p); } continue; }       // (crashed on the way: another is sent)
      // Lost (gone the wrong way, or stuck) before it has reached you: it comes round again from somewhere nearer, out of sight.
      if (!c.held && (!G || G.respawn) && (c.stuck > 3 || Math.hypot(c.x - p.x, c.z - p.z) > 420)) { const n = this.spawnCop(p, 0, false); this.cops.pop(); c.x = n.x; c.z = n.z; c.y = n.y; c.h = n.h; c.speed = 10; c.vx = c.vz = 0; c.stuck = 0; }
    }
  }

  // --- Drawing ---------------------------------------------------------------------------------------------------------
  // Positions the meshes for this frame. `clock` drives the flashing; `p` is the player's car (for the armour bubble).
  render(clock, p, dt, gt) {
    const { m4, q, e, v, one, col } = this.tmp;
    const show = this.active;
    let nb = 0; const counts = [0, 0];
    for (const k of this.kinds) k.set.begin();
    for (const c of this.cops) {
      if (!show) break;
      const k = this.kinds[c.kind], i = counts[c.kind]++; if (i >= CAP) continue;
      e.set(-c.pitch, c.h, c.roll, 'YXZ'); q.setFromEuler(e); v.set(c.x, c.y, c.z); m4.compose(v, q, one);
      k.set.add(m4, c.wreck ? col.setRGB(0.12, 0.11, 0.1) : col.setRGB(1, 1, 1), (c.x - p.x) ** 2 + (c.z - p.z) ** 2, c, c.speed || 0, c.h, dt, !!c.wreck);
      if (nb < CAP) { v.y += 0.03; e.set(0, c.h, 0, 'YXZ'); q.setFromEuler(e); m4.compose(v, q, one); this.blobs.setMatrixAt(nb++, m4); }
      // The light bar: red on one side, blue on the other, swapping about three times a second.
      const phase = ((clock * 3.4 + c.flash) % 1) < 0.5, at = k.md.barAt, bz = at ? at[1] : c.kind ? -0.55 : -0.2, by = at ? at[0] : c.kind ? 1.84 : 1.5, sn = Math.sin(c.h), cs = Math.cos(c.h);
      for (const s of [-1, 1]) {
        const mesh = this.bars[c.kind][s < 0 ? 0 : 1], on = !c.wreck && !c.dark && (s < 0 ? phase : !phase);
        const lx = s * (at ? at[2] * 0.55 : 0.26), wx = c.x + cs * lx + sn * bz, wz = c.z - sn * lx + cs * bz;
        if (at) v.set(c.x, c.y, c.z); else v.set(wx, c.y + by, wz); e.set(-c.pitch, c.h, c.roll, 'YXZ'); q.setFromEuler(e); m4.compose(v, q, one); mesh.setMatrixAt(i, m4);
        const base = s < 0 ? [1, 0.06, 0.04] : [0.1, 0.25, 1], br = on ? 7 : 0.25; col.setRGB(base[0] * br, base[1] * br, base[2] * br);
        mesh.setColorAt(i, col);
        if (on) this.fx.glow(wx, c.y + by + 0.25, wz, c.kind ? 1.3 : 1.1, base[0] * 3 * GLOW, base[1] * 3 * GLOW, base[2] * 3 * GLOW, 0.9);
        if (on) AIRLAMPS.add(wx, c.y + by + 0.2, wz, base[0] * AIR, base[1] * AIR, base[2] * AIR, 13);          // (the air round it flashes too)
      }
      if (!c.wreck && this.beams) this.beams.add(c.x + Math.sin(c.h) * (c.len / 2 + 0.2), c.y + 0.05, c.z + Math.cos(c.h) * (c.len / 2 + 0.2), c.h, 16, 6);
      if (!c.wreck && (TOD.lampsOn || !at)) { const hd = k.md.driver.head, hs = at ? hd[1] : c.kind ? 1.0 : 0.72, hx = at ? hd[0] : 0.55, hz = at ? hd[2] + 0.06 : c.len / 2 + 0.3; for (const s of [-1, 1]) this.fx.glow(c.x + Math.sin(c.h) * hz + Math.cos(c.h) * s * hx, c.y + hs, c.z + Math.cos(c.h) * hz - Math.sin(c.h) * s * hx, 0.36, 2.2 * GLOW, 2.0 * GLOW, 1.7 * GLOW, 0.55); }
    }
    for (let ki = 0; ki < 2; ki++) {
      const k = this.kinds[ki], n = Math.min(CAP, counts[ki]);
      k.set.end();
      for (const m of this.bars[ki]) { m.count = n; m.instanceMatrix.needsUpdate = true; if (m.instanceColor) m.instanceColor.needsUpdate = true; }
    }
    this.blobs.count = nb; this.blobs.instanceMatrix.needsUpdate = true;
    // Missiles, bombs, oil.
    for (let i = 0; i < this.missileMeshes.length; i++) {
      const m = this.missiles[i], mesh = this.missileMeshes[i]; mesh.visible = !!m && show;
      if (m) { mesh.position.set(m.x, m.y, m.z); mesh.rotation.set(0, m.h, 0); }
    }
    for (let i = 0; i < this.bombMeshes.length; i++) {
      const b = this.bombs[i], mesh = this.bombMeshes[i]; mesh.visible = !!b && show;
      if (b) { mesh.position.set(b.x, b.y - 0.15, b.z); const on = ((clock * (b.age > 0.8 ? 3 : 8)) % 1) < 0.5; this.fx.glow(b.x, b.y + 0.2, b.z, on ? 0.7 : 0.25, 6 * (on ? 1 : 0.1), 0.5 * (on ? 1 : 0.1), 0.25 * (on ? 1 : 0.1), 1); }
    }
    for (let i = 0; i < this.oilMeshes.length; i++) {
      const o = this.oils[i], mesh = this.oilMeshes[i]; mesh.visible = !!o && show;
      if (o) { const kk = clamp(o.age / 0.5, 0, 1) * clamp((o.life - o.age) / 2, 0, 1); mesh.position.set(o.x, groundAt(o.x, o.z).y + 0.03, o.z); mesh.scale.set(o.r * kk + 0.01, 1, o.r * kk * 0.75 + 0.01); }
    }
    // The player's gadgets: guns sliding out, armour rising, the bubble.
    if (gt && p && show) {
      const ud = gt.userData;
      if (ud.guns) ud.guns.position.z = this.gunOut * 0.3;
      this.shieldK += ((this.shieldT > 0 ? 1 : 0) - this.shieldK) * Math.min(1, dt * 8);
      if (ud.shield) ud.shield.position.y = 0.5 + 0.38 * this.shieldK;
      this.bubble.visible = this.shieldT > 0;
      if (this.bubble.visible) {
        const k = clamp(this.shieldT / 0.4, 0, 1) * (0.7 + 0.3 * Math.sin(clock * 9)) * (this.shieldT < 1.2 ? (Math.sin(clock * 30) > 0 ? 1 : 0.3) : 1);
        this.bubble.material.opacity = 0.2 * k; this.bubble.position.copy(gt.position); this.bubble.position.y += 0.78; this.bubble.rotation.y = gt.rotation.y;
      }
    } else this.bubble.visible = false;
  }
  // Once a frame after the camera is placed: pose the meshes (which also emits this frame's glows), then step the particles.
  draw(clock, p, dt, gt, camera, renderer) { this.render(clock, p, dt, gt); this.fx.update(dt, camera, renderer); }
  consumeMessages() { return this.messages.splice(0); }
}
