// Pedestrians: people strolling round the pavements of the city blocks, standing about, getting out of the way (and running when
// something loud happens). They are drawn as instanced meshes (one per body part, so about a dozen draw calls for the whole crowd)
// on the same skeleton and animation as the player's character. A car that hits one knocks it over; that is a crime.
import * as THREE from 'three';
import { blobTex } from './textures.js';
import { bodyParts, buildRig, animate, SKINS, HAIRS, phonePose } from './person.js';
import { figureMaterials } from './figure.js';
import { N, SP, blockRect } from './city.js';
import { NET, EDGES as NE, NODES as NN, nearestRoad } from './roadnet.js';
import { groundAt } from './world.js';
import { DRAW, drawAt } from './drawbridges.js';
import { inWater } from './rivercourse.js';
import { carCircles } from './collide.js';
import { mulberry32, clamp, damp, wrapAngle } from './util.js';
import { PEDS, loadPerson } from './people.js';
import { Mocap } from './mocap.js';
import { Moves } from './moves.js';
import { Body } from './body.js';
import { Q } from './quality.js';

const SHIRTS = [0xd9d4cc, 0x2c3e55, 0x8a2b2b, 0x2f5d44, 0xe0b23c, 0x3a3a3f, 0xf0f0f0, 0x7a4b8a, 0x2a7aa8, 0xc7632b, 0xb8a58a, 0x1e1e22, 0xc44d6b, 0x587a3a, 0x9bb7d4, 0xe8c9b0];
const PANTS = [0x2a3550, 0x1c1c20, 0x4a4036, 0x6b6b70, 0x3a2f28, 0x2d4660, 0x8a7d62, 0x22303a, 0x59606b];
const SHOES = [0xf2f2f2, 0x1c1c1c, 0x6b4a32, 0xc9c0b0, 0x7a2a2a];
const OFFSETS = [1.8, 2.4, 3.0];
// A few of the people are armed (a pistol under the jacket) and a few are big muscular men; leave them alone and they are just pedestrians, hit one and he fights back (brawl.js).
export const ARCH = { bruiser: 0.06, armed: 0.09 };
const BRUISER_SHIRTS = [0x1e1e22, 0xf0f0f0, 0x8a2b2b, 0x3a3a3f, 0x2a7aa8, 0x2f5d44];
const BRUISER = { w: 1.2, h: 1.07 };            // (the crowd figures of a big man are drawn wider and taller; the real people have muscle bones instead: people.js setBulk)
const SHOW_R = 125;
const _pv = new THREE.Vector3(), _pk = new THREE.Vector3(), _up = new THREE.Vector3(0, 1, 0);
// The people close to the camera are real people (Rocketbox models with recorded walking, see people.js and mocap.js): a small pool of them is
// handed to whoever is nearest, and given back as they walk away (the rest of the crowd is the instanced figures below).
const REAL = { ultra: 16, high: 13, medium: 10, low: 4 }[Q.name] ?? 6, REAL_IN = 56, REAL_OUT = 68;          // (most people you can make out are real ones; the jointed figures are the crowd further off)

// Walking loops round a block's pavement (corners cut), cached per block and distance from the kerb.
const rings = new Map();
function ringOf(i, j, d) {
  const key = i + ',' + j + ',' + d; let r = rings.get(key); if (r) return r;
  const b = blockRect(i, j), X0 = b.x0 + d, X1 = b.x1 - d, Z0 = b.z0 + d, Z1 = b.z1 - d, c = 2.2;
  const pts = [[X0 + c, Z0], [X1 - c, Z0], [X1, Z0 + c], [X1, Z1 - c], [X1 - c, Z1], [X0 + c, Z1], [X0, Z1 - c], [X0, Z0 + c]];
  const cum = [0]; for (let k = 1; k <= pts.length; k++) { const a = pts[k - 1], q = pts[k % pts.length]; cum.push(cum[k - 1] + Math.hypot(q[0] - a[0], q[1] - a[1])); }
  r = { pts, cum, L: cum[pts.length] }; rings.set(key, r); return r;
}
// The new city (roadnet.js): a walk along one side of a street's pavement, `d` from the kerb, to the corner and back a little further from the kerb.
function netRing(e, side, d) {
  const key = 'n' + e.id + ',' + side + ',' + d; let r = rings.get(key); if (r) return r;
  const A = NN[e.a], B = NN[e.b], out = [], back = [];
  for (let i = 0; i < e.n; i++) { if (Math.hypot(e.x[i] - A.x, e.z[i] - A.z) < A.r + 6 || Math.hypot(e.x[i] - B.x, e.z[i] - B.z) < B.r + 6) continue; const nx = -e.tz[i] * side, nz = e.tx[i] * side; out.push([e.x[i] + nx * (e.hw + d), e.z[i] + nz * (e.hw + d)]); back.push([e.x[i] + nx * (e.hw + d + 1.1), e.z[i] + nz * (e.hw + d + 1.1)]); }
  if (out.length < 2) { r = null; rings.set(key, r); return r; }
  const pts = [...out, ...back.reverse()], cum = [0]; for (let k = 1; k <= pts.length; k++) { const a = pts[k - 1], q = pts[k % pts.length]; cum.push(cum[k - 1] + Math.hypot(q[0] - a[0], q[1] - a[1])); }
  r = { pts, cum, L: cum[pts.length] }; rings.set(key, r); return r;
}
function ringAt(r, s) {
  s = ((s % r.L) + r.L) % r.L; let k = 1; while (k < r.cum.length - 1 && r.cum[k] < s) k++;
  const a = r.pts[k - 1], b = r.pts[k % r.pts.length], t = (s - r.cum[k - 1]) / (r.cum[k] - r.cum[k - 1] || 1);
  return [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, b[0] - a[0], b[1] - a[1]];
}

// Hands in front of the chest, clapping.
function clapArms(B, t) {
  const c = Math.sin(t * 15) * 0.22;
  B.shoulderL.rotation.x = -(0.95 + c); B.shoulderR.rotation.x = -(0.95 - c); B.shoulderL.rotation.z = -0.2 + c * 0.4; B.shoulderR.rotation.z = 0.2 - c * 0.4; B.elbowL.rotation.x = -1.75; B.elbowR.rotation.x = -1.75;
}

const _pa = new THREE.Vector3(), _pb = new THREE.Vector3(), _pq = new THREE.Quaternion(), _pe = new THREE.Euler(), _ps = new THREE.Vector3(1, 1, 1);
function phoneMode(p) { return p.state === 'film' ? 3 : p.phone === 1 && p.state === 'idle' ? 1 : p.phone === 2 && p.state === 'walk' ? 2 : 0; }
export class Peds {
  constructor(scene, count, shadows) {
    this.scene = scene; this.count = count; this.rnd = mulberry32(2025); this.list = []; this.onHit = null; this.onProvoke = null;
    // Geometry for every part, with white clothes (dyed per instance) and white skin (tinted per instance).
    const parts = bodyParts({ skin: 0xffffff, hairStyle: 'short' }, true), mats = figureMaterials();
    this.B = buildRig(null, null);                              // just the joints
    this.kinds = [];
    const dye = { torso: 'shirt', uArm: 'shirt', fArm: 'shirt', pelvis: 'pants', thigh: 'pants', shin: 'pants', shoe: 'shoes', head: 'skin', hand: 'skin', hair: 'hair' };
    for (const [k, geo] of Object.entries(parts)) {
      if (!geo || !dye[k]) continue;
      const bones = this.B.parts[k], n = count * bones.length;
      const mesh = new THREE.InstancedMesh(geo, k === 'head' || k === 'hand' ? mats.skin : k === 'hair' ? mats.hair : k === 'shoe' ? mats.shoe : mats.cloth, n);
      mesh.count = 0; mesh.frustumCulled = false; mesh.castShadow = shadows; mesh.setColorAt(0, new THREE.Color(1, 1, 1));
      scene.add(mesh); this.kinds.push({ k, bones, mesh, dye: dye[k] });
    }
    // A soft contact shadow under everyone (the real people and the crowd), so their feet sit on the pavement: the only shadow they have where shadow
    // maps are off, and the darkening right under the feet (which a shadow map is too coarse to give) where they are on.
    { const k = shadows ? 0.75 : 1;
      this.blobs = new THREE.InstancedMesh(new THREE.PlaneGeometry(1, 1).rotateX(-Math.PI / 2), new THREE.MeshBasicMaterial({ map: blobTex(0.66 * k, 0.32 * k), transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }), count);
      this.blobs.count = 0; this.blobs.frustumCulled = false; this.blobs.renderOrder = 1; scene.add(this.blobs); this.bm = new THREE.Matrix4(); this.bq = new THREE.Quaternion(); this.bs = new THREE.Vector3(); this.bv = new THREE.Vector3(); }
    this.vis = []; this.slotOwner = new Array(count).fill(-1); this.tmpC = new THREE.Color(); this.m = new THREE.Matrix4(); this.mir = new THREE.Matrix4().makeScale(-1, 1, 1);
    this.zero = new THREE.Matrix4().makeScale(0, 0, 0);
    // Phones in people's hands (filming you, on a call, texting): one instanced mesh, a dark slab with a lit screen on one side.
    { const g = new THREE.BoxGeometry(0.072, 0.15, 0.009), sc = new THREE.Color(0.55, 0.75, 1.3), cols = []; const n = g.attributes.position.count;
      for (let i = 0; i < n; i++) { const z = g.attributes.normal.getZ(i); const c = z < -0.5 ? sc : new THREE.Color(0.03, 0.03, 0.035); cols.push(c.r, c.g, c.b); } g.setAttribute('color', new THREE.Float32BufferAttribute(cols, 3));
      this.phones = new THREE.InstancedMesh(g, new THREE.MeshBasicMaterial({ vertexColors: true }), 48); this.phones.count = 0; this.phones.frustumCulled = false; scene.add(this.phones); this.nPhone = 0; this.pm = new THREE.Matrix4(); }
    this.real = { slots: [], started: false }; this.realScale = 1; this.shadows = shadows; this.frame = 0;
  }
  // Real people, one at a time (each costs a model to clone and some textures to upload, so they are spread out in time).
  startReal() {
    const R = this.real; if (R.started || !REAL) return; R.started = true;
    const keys = Object.keys(PEDS); let n = 0;
    const next = async () => {
      if (n >= REAL) return;
      const key = keys[n % keys.length];
      try {
        const person = await loadPerson(key), rig = Object.assign(buildRig(null, null, false), { meshes: [] });
        rig.root.add(person.root); person.setShadows(this.shadows); rig.root.visible = false; this.scene.add(rig.root);
        R.slots.push({ idx: R.slots.length, key, person, rig, ped: null });
      } catch (e) { console.warn('pedestrian model not loaded', key, e); R.failed = true; return; }
      n++; setTimeout(next, 600);
    };
    next();
  }
  // Give the nearest people to the pool, and take them back when they are far away.
  bindReal(camera) {
    const R = this.real, n = Math.min(R.slots.length, Math.round(R.slots.length * this.realScale)); const cx = camera.position.x, cz = camera.position.z;
    for (const p of this.vis) p.seen = this.frame;
    for (const sl of R.slots) {
      const p = sl.ped; if (!p) continue;
      const d2 = (p.x - cx) ** 2 + (p.z - cz) ** 2;
      const busy = (p.rag || p.state === 'getup' || p.state === 'cower') && p.seen === this.frame && d2 < (REAL_OUT * 1.5) ** 2;          // (someone lying or getting up near you keeps his body)
      if (!busy && (p.state === 'away' || p.seen !== this.frame || d2 > REAL_OUT * REAL_OUT || sl.idx >= n)) { sl.ped = null; p.real = null; sl.rig.root.visible = false; if (sl.body) { sl.body.ragOn = false; sl.body.act = null; sl.body.old = null; sl.body.snapW = 0; } }
    }
    if (!n) return;
    const cand = this.vis.filter(p => !p.real && p.state !== 'away' && (p.x - cx) ** 2 + (p.z - cz) ** 2 < REAL_IN * REAL_IN);
    if (!cand.length) return;
    cand.sort((a, b) => ((a.x - cx) ** 2 + (a.z - cz) ** 2) - ((b.x - cx) ** 2 + (b.z - cz) ** 2));
    for (const p of cand) {
      const big = p.kind !== 'civ', fits = sl => sl.idx < n && (!big || /^ped_m/.test(sl.key));              // (the armed and the big are men, so they are given a man's model)
      let free = R.slots.find(sl => !sl.ped && fits(sl));
      if (!free) {
        // All in use: take the real body from whoever has one and is well further off than this person (and is only walking about), so the people
        // nearest you are always the real ones, never the jointed figures.
        const dp = (p.x - cx) ** 2 + (p.z - cz) ** 2; let worst = null, wd = (Math.sqrt(dp) + 6) ** 2;
        for (const sl of R.slots) { const q = sl.ped; if (!q || !fits(sl) || q.rag || q.state === 'down' || q.state === 'getup' || q.state === 'cower' || (sl.body && sl.body.act)) continue; const d2 = (q.x - cx) ** 2 + (q.z - cz) ** 2; if (d2 > wd) { wd = d2; worst = sl; } }
        if (worst) { worst.ped.real = null; worst.ped = null; free = worst; if (worst.body) { worst.body.ragOn = false; worst.body.act = null; worst.body.old = null; worst.body.snapW = 0; } }
      }
      if (!free) { if (big) continue; break; }
      free.ped = p; p.real = free; free.rig.root.visible = true; p.hs = p.hs || 0.95 + (((this.list.indexOf(p) + 1) * 0.618034) % 1) * 0.1;          // (not this.rnd(): more real people must not change the crowd's random numbers)
      const bk = p.kind === 'bruiser' ? 1 : 0; free.person.setBulk(bk); free.person.root.scale.set(0.01 * p.hs, 0.01 * p.hs * (1 + (BRUISER.h - 1) * bk), 0.01 * p.hs);
    }
  }
  // A phone where the hands are (after the pose): held up facing what is being filmed, at the ear, or low in front.
  putPhone(B, p, mode) {
    if (!mode || this.nPhone >= 48) return; B.root.updateMatrixWorld(true);
    B.wristL.getWorldPosition(_pa); if (mode !== 1) { B.wristR.getWorldPosition(_pb); _pa.lerp(_pb, 0.5); }
    const f = mode === 3 ? 0.09 : mode === 1 ? 0.0 : 0.07; _pa.x += Math.sin(p.h) * f; _pa.z += Math.cos(p.h) * f; _pa.y += mode === 3 ? 0.085 : mode === 2 ? 0.04 : 0.03;          // (the real hands sit a little above the stick figure's wrists)
    _pe.set(mode === 2 ? -1.0 : mode === 1 ? 0 : -0.15, p.h + (mode === 1 ? Math.PI / 2 : 0), 0, 'YXZ'); _pq.setFromEuler(_pe);
    this.phones.setMatrixAt(this.nPhone++, this.pm.compose(_pa, _pq, _ps));
  }
  poseReal(camera, dt) {
    const cx = camera.position.x, cz = camera.position.z;
    for (const sl of this.real.slots) {
      const p = sl.ped; if (!p) continue;
      const B = sl.rig, body = sl.body || (sl.body = new Body(sl.person));
      // Knocked over: the ragdoll (body.js), then the recorded get-up that matches how he lies.
      if (p.state === 'down' && !p.rag && Moves.ready) {
        B.root.position.set(p.x, p.y, p.z); B.root.rotation.set(0, p.h, 0); B.root.updateMatrixWorld(true);
        const car = (p.vy || 0) > 2.9, at = p.at || (car ? 'legs' : 'chest'); p.at = null;
        _pv.set((p.vx || 0) * (car ? 0.55 : 0.45), car ? (p.vy || 0) * 0.75 : 1.0, (p.vz || 0) * (car ? 0.55 : 0.45)); _pk.set((p.vx || 0) * 0.8, car ? 1.2 : 0.5, (p.vz || 0) * 0.8);
        if (body.knock(_pv, { at, v: _pk })) { p.rag = true; p.vx = p.vz = p.vy = 0; p.cowering = false; }
      }
      if (p.rag && body.ragOn) {
        body.ragStep(dt, (x, z) => groundAt(x, z).y, null);
        body.pelvis(_pv); p.x = _pv.x; p.z = _pv.z; p.y = groundAt(p.x, p.z).y; p.lie = 1;
        B.root.position.set(p.x, p.y, p.z); B.root.rotation.set(0, p.h, 0); B.root.updateMatrixWorld(true); body.ragApply();
        sl.person.updateFace(dt);
        if (p.downT <= 0 && body.settled && !p.dead) { const r = body.getUp(false); if (r) { p.h = r.h; p.x = r.x; p.z = r.z; p.state = 'getup'; p.rag = false; p.speed = 0; } else { p.rag = false; } }
        continue;
      }
      if (p.state === 'cower') {                                                      // ducking at a gunshot (moves.js 'duck'), then off at a run
        if (!p.cowering) { p.cowering = true; if (!body.play('duck', { fade: 0.15, out: 0.35, rate: 1.15 })) p.state = 'panic'; }
        if (p.state === 'cower' && !body.act) { p.state = 'panic'; p.cowering = false; }
        if (p.state === 'cower') {
          body.tick(dt, p); p.y = groundAt(p.x, p.z).y; p.lie = 0;
          B.root.position.set(p.x, p.y, p.z); B.root.rotation.set(0, p.h, 0); B.root.updateMatrixWorld(true);
          animate(B, { t: p.t, speed: 0 }); body.pose(B, { speed: 0, phase: 0, t: p.t, pLegs: 0, pUpper: 0 }, dt); sl.person.updateFace(dt);
          continue;
        }
      }
      if (p.state === 'getup') {
        if (!body.act) { p.state = 'panic'; p.panic = 4; p.lie = 0; this.relink(p); }
        else {
          body.tick(dt, p); p.y = groundAt(p.x, p.z).y; p.lie = 0;
          B.root.position.set(p.x, p.y, p.z); B.root.rotation.set(0, p.h, 0); B.root.updateMatrixWorld(true);
          animate(B, { t: p.t, speed: 0 }); body.pose(B, { speed: 0, phase: 0, t: p.t, pLegs: 0, pUpper: 0 }, dt); sl.person.updateFace(dt);
          continue;
        }
      }
      const sp = Math.min(p.speed, 5.5), lie = p.lie || 0, d2 = (p.x - cx) ** 2 + (p.z - cz) ** 2;
      p.mphase = (p.mphase ?? p.phase / 6.283) + sp * dt / Mocap.strideAt(Math.max(sp, 0.7));
      const pm = lie > 0.01 ? 0 : phoneMode(p); p.pk = damp(p.pk || 0, pm ? 1 : 0, 6, dt); if (pm) p.pmode = pm;
      if (lie > 0.01 || p.clap || p.pk > 0.01) { animate(B, { down: lie, t: p.t, speed: 0 }); if (p.clap) clapArms(B, p.t); if (p.pk > 0.01) phonePose(B, p.pmode, p.pk); } else B.root.rotation.x = 0;
      sl.person.faceOn = d2 < 450;
      sl.person.poseMocap(B, { speed: sp, phase: p.mphase, t: p.t, pLegs: Math.min(1, lie * 3), pUpper: p.clap ? 1 : Math.max(Math.min(1, lie * 3), p.pk || 0) });
      // Close to you, and you in front of them: a glance (the head turns to you, and back when you have gone by).
      let want = 0; if (lie < 0.01 && d2 < 50 && !(p.pk > 0.1) && !(p.panic > 0)) { const a = wrapAngle(Math.atan2(cx - p.x, cz - p.z) - p.h); if (Math.abs(a) < 1.8) want = clamp(a, -1.05, 1.05); }
      p.gk = damp(p.gk || 0, want, 4, dt); sl.person.headTurn(p.gk);
      if (p.pk > 0.5) { B.root.position.set(p.x, p.y + lie * 0.13, p.z); B.root.rotation.y = p.h; this.putPhone(B, p, p.pmode); }
      sl.person.updateFace(dt);
      B.root.position.set(p.x, p.y + lie * 0.13, p.z); B.root.rotation.y = p.h;
    }
  }

  // Put a person on a pavement somewhere around `focus`, not too close and (when we can manage it) out of sight.
  spawn(p, focus, camera, initial) {
    const rnd = () => this.rnd();
    for (let tries = 0; tries < 14; tries++) {
      const fi = Math.floor(focus.x / SP), fj = Math.floor(focus.z / SP), i = clamp(fi + Math.floor(rnd() * 5) - 2, -N, N - 1), j = clamp(fj + Math.floor(rnd() * 5) - 2, -N, N - 1);
      const d = OFFSETS[(rnd() * OFFSETS.length) | 0]; let ring;
      if (NET.on) { const r0 = nearestRoad(focus.x + (rnd() - 0.5) * 280, focus.z + (rnd() - 0.5) * 280); if (!r0) continue; ring = netRing(r0.e, rnd() < 0.5 ? 1 : -1, Math.min(d, 2.4)); if (!ring) continue; }
      else ring = ringOf(i, j, d);
      const s = rnd() * ring.L, [x, z, tx, tz] = ringAt(ring, s);
      const dist = Math.hypot(x - focus.x, z - focus.z); if (dist < (initial ? 12 : 55) || dist > 150) continue;
      if (!initial && camera) { const dx = x - camera.position.x, dz = z - camera.position.z; const f = camera.getWorldDirection(this.tmpV || (this.tmpV = new THREE.Vector3())); if ((dx * f.x + dz * f.z) / (Math.hypot(dx, dz) || 1) > 0.6 && dist < 110) continue; }
      Object.assign(p, { dead: false, rag: false, cowering: false, i, j, d, s, dir: rnd() < 0.5 ? 1 : -1, x, z, h: Math.atan2(tx, tz), state: 'walk', idleT: 0, panic: 0, downT: 0, vx: 0, vz: 0, vy: 0, y: groundAt(x, z).y, phase: rnd() * 6.28, speedBase: 1.0 + rnd() * 0.55, speed: 0, t: rnd() * 20, look: 0, hit: false, lie: 0, ring });
      p.phone = Math.random() < 0.12 ? 2 : 0; p.pk = 0;                                       // (some walk along looking at their phones: Math.random, so the street's own numbers are left as they were)
      p.colors = [SHIRTS[(rnd() * SHIRTS.length) | 0], PANTS[(rnd() * PANTS.length) | 0], SHOES[(rnd() * SHOES.length) | 0], SKINS[(rnd() * SKINS.length) | 0], HAIRS[(rnd() * HAIRS.length) | 0]];
      const ra = rnd(); p.kind = ra < ARCH.bruiser ? 'bruiser' : ra < ARCH.bruiser + ARCH.armed ? 'armed' : 'civ'; p.grudge = false;
      if (p.kind === 'bruiser') p.colors[0] = BRUISER_SHIRTS[(rnd() * BRUISER_SHIRTS.length) | 0];
      return p;
    }
    // Nowhere good: park it far away (it is tried again next frame).
    p.x = 1e5; p.z = 1e5; p.state = 'away'; p.ring = null; p.colors = p.colors || [SHIRTS[0], PANTS[0], SHOES[0], SKINS[0], HAIRS[0]]; p.kind = p.kind || 'civ'; return p;
  }
  setCount(n) { for (const p of this.list.slice(n)) if (p.real) { p.real.ped = null; p.real.rig.root.visible = false; p.real = null; } n = Math.min(n, this.count); while (this.list.length > n) this.list.pop(); while (this.list.length < n) this.list.push({}); }

  // Someone attacked him: an armed man or a big one fights back (brawl.js takes him over and hands back the fighter, or null); a citizen just runs.
  provoke(p, info = {}) {
    if (!p || p.kind === 'civ' || p.state === 'away' || !this.onProvoke) return null;
    const b = this.onProvoke(p, info); if (!b) return null;
    if (p.real) { p.real.ped = null; p.real.rig.root.visible = false; p.real = null; }
    p.state = 'away'; p.x = p.z = 1e5; p.grudge = false;                      // (he is a fighter now; this person is used again for a new citizen somewhere else)
    return b;
  }

  // Everyone within r metres of a point is frightened and runs (and with `fight`, as for a gunshot, the armed ones near it go for their guns).
  scare(x, z, r, secs = 4, fight = false) {
    for (const p of this.list) {
      if (p.state === 'down' || p.state === 'away' || p.state === 'getup' || p.state === 'cower') continue; const dx = p.x - x, dz = p.z - z; if (dx * dx + dz * dz > r * r) continue;
      if (fight && p.kind === 'armed' && p.state !== 'watch' && dx * dx + dz * dz < 18 * 18 && Math.random() < 0.5 && this.provoke(p, {})) continue;
      if (p.state === 'watch') { this.relink(p); p.spot = null; p.clap = 0; p.state = 'panic'; p.panic = secs * (0.7 + this.rnd() * 0.6); p.dir = 1; continue; }     // (the audience scatters)
      if (!p.ring) continue;
      // (not everyone runs: some way off get their phones out and film it, as people do; not for gunfire, unless they are far off)
      { const d = Math.sqrt(dx * dx + dz * dz); if (d > 8 && d < 35 && Math.random() < (fight ? (d > 26 ? 0.15 : 0) : 0.42)) { p.state = 'film'; p.filmT = 4 + Math.random() * 5; p.fx = x; p.fz = z; continue; } }
      p.state = 'panic'; p.panic = secs * (0.7 + this.rnd() * 0.6); const [, , tx, tz] = ringAt(p.ring, p.s); p.dir = (tx * dx + tz * dz) >= 0 ? 1 : -1;
      if (fight && p.real && Moves.ready && this.rnd() < 0.6) { p.state = 'cower'; p.cowering = false; }          // (a shot nearby: a real person near you ducks, arms over the head, before running)
    }
  }

  // Someone pulled out of a car (main.js, when you take one that is not empty): a new person, put down on the road at x, z and pushed
  // (vx, vz), who gets up and runs off; one of the big ones or the armed ones comes back at you instead (provoke, as when a car knocks them over).
  eject(x, z, h, vx, vz, focus) {
    let p = this.list.find(q => q.state === 'away' && !q.real), far = -1;
    if (!p) for (const q of this.list) { if (q.real || q.state === 'watch') continue; const d = (q.x - focus.x) ** 2 + (q.z - focus.z) ** 2; if (d > far) { far = d; p = q; } }
    if (!p) return null;
    this.spawn(p, { x, z }, null, true);
    Object.assign(p, { x, z, y: groundAt(x, z).y, h, state: 'down', downT: 1.5, vx, vz, vy: 1.4, lie: 0, rag: false, dead: false, panic: 0, speed: 0, grudge: p.kind !== 'civ' });
    return p;
  }
  // Calls add(x, z, r) for each person near a point (for the walker to bump into).
  near(x, z, add) {
    for (const p of this.list) { if (p.state === 'away' || p.state === 'down') continue; const dx = p.x - x, dz = p.z - z; if (dx * dx + dz * dz < 6) add(p.x, p.z, 0.3); }
  }

  // A car hitting people. Returns how many were hit this call.
  hitByCar(car) {
    let n = 0; const f = [Math.sin(car.h), Math.cos(car.h)], sp = car.speed, { offs, r: R } = carCircles(car), reach = (Math.max(4.6, car.s.len || 4.6) / 2 + 2.7) ** 2;
    for (const p of this.list) {
      if (p.state === 'down' || p.state === 'away') continue; const dx = p.x - car.x, dz = p.z - car.z; if (dx * dx + dz * dz > reach) continue;
      for (const off of offs) {
        const cx = car.x + f[0] * off, cz = car.z + f[1] * off; if (Math.hypot(p.x - cx, p.z - cz) > R + 0.3) continue;
        if (sp < 1.5) break;
        const v = car.worldVel(), nx = p.x - cx, nz = p.z - cz, l = Math.hypot(nx, nz) || 1;
        p.state = 'down'; p.downT = 2.8; p.vx = v[0] * 0.85 + nx / l * 2.5; p.vz = v[1] * 0.85 + nz / l * 2.5; p.vy = 3.2 + Math.min(4, sp * 0.15); p.lie = 0; n++; if (p.kind !== 'civ') p.grudge = true; if (this.onHit) this.onHit(p, sp); break;
      }
    }
    return n;
  }

  update(dt, focus, camera, signals) {
    const rnd = () => this.rnd(), N0 = this.list.length;
    for (let idx = 0; idx < N0; idx++) {
      const p = this.list[idx];
      if (p.state === 'watch') {                                                 // standing round a street performer (see buskers.js)
        p.t += dt; p.speed = damp(p.speed, 0, 5, dt); p.lie = damp(p.lie || 0, 0, 8, dt); p.look = Math.sin(p.t * 0.5 + idx) * 0.3;
        if (!p.spot || !p.spot.live) { p.state = 'away'; p.spot = null; p.clap = 0; }
        continue;
      }
      if (!p.colors || p.state === 'away' || Math.hypot(p.x - focus.x, p.z - focus.z) > 230) { this.spawn(p, focus, camera, !this._started); if (p.state === 'away') continue; }
      p.t += dt;
      if (p.state === 'down' && p.rag && !p.real) { p.rag = false; p.lie = 1; }          // (lost his real body while lying there: the crowd figure lies instead)
      if (p.state === 'getup') { if (!p.real) { p.state = 'panic'; p.panic = 4; p.lie = 0; this.relink(p); } p.speed = 0; continue; }
      if (p.state === 'cower') { if (!p.real) { p.state = 'panic'; p.cowering = false; } p.t += dt; p.speed = damp(p.speed, 0, 10, dt); continue; }
      if (p.state === 'down' && p.rag) { p.downT -= dt; p.speed = 0; if (inWater(p.x, p.z) || (p.dead && p.downT <= 0)) { p.state = 'away'; p.rag = false; p.dead = false; } continue; }
      if (p.state === 'down') {
        p.downT -= dt; p.vy -= 16 * dt; p.x += p.vx * dt; p.z += p.vz * dt; p.y += p.vy * dt; const g = groundAt(p.x, p.z).y;
        if (p.y <= g) { p.y = g; p.vy = 0; const k = Math.exp(-5 * dt); p.vx *= k; p.vz *= k; }
        if (inWater(p.x, p.z)) { p.state = 'away'; continue; }                                         // (knocked into the river: gone; someone else turns up)
        p.lie = damp(p.lie, 1, 14, dt); p.speed = 0;
        if (p.downT <= 0 && p.dead) { p.state = 'away'; p.dead = false; continue; }
        if (p.downT <= 0) { p.state = 'panic'; p.panic = 4; p.lie = 0; this.relink(p); if (p.grudge) { p.grudge = false; if (this.provoke(p, { car: true })) continue; } }
      } else {
        let spd = 0;
        if (p.state === 'walk') { spd = p.speedBase * (p.phone === 2 ? 0.75 : 1); p.idleT -= dt; if (rnd() < dt * 0.025) { p.state = 'idle'; p.idleT = 2 + rnd() * 6; if (p.phone !== 2) p.phone = Math.random() < 0.35 ? 1 : 0; if (p.phone === 1) p.idleT += 4; } }
        else if (p.state === 'idle') { p.idleT -= dt; if (p.idleT <= 0) { p.state = 'walk'; if (p.phone === 1) p.phone = 0; } }
        else if (p.state === 'film') {                                                 // filming you on a phone: turned to it, still; off when it is over (or you come at them)
          p.filmT -= dt; const th = Math.atan2(p.fx - p.x, p.fz - p.z); p.h += wrapAngle(th - p.h) * Math.min(1, dt * 5);
          if (focus.onFoot && (focus.x - p.x) ** 2 + (focus.z - p.z) ** 2 < 16) { p.state = 'panic'; p.panic = 4; } else if (p.filmT <= 0) p.state = 'walk';
          p.speed = damp(p.speed, 0, 8, dt); p.t += 0; p.look = 0; continue;
        }
        else if (p.state === 'panic') { spd = 3.9; p.panic -= dt; if (p.panic <= 0) p.state = 'walk'; }
        // Someone (you) in the way: wait.
        if (spd > 0 && focus.onFoot) { const dx = focus.x - p.x, dz = focus.z - p.z; if (dx * dx + dz * dz < 2.4) spd *= 0.15; }
        p.speed = damp(p.speed, spd, 5, dt);
        if (p.ring && p.speed > 0.01) p.s += p.dir * p.speed * dt;
        if (p.ring) {
          let [x, z, tx, tz] = ringAt(p.ring, p.s);
          if (DRAW.n) { const w = drawAt(x, z); if (w && (w.gap || !drawAt(p.x, p.z))) { p.s -= p.dir * 0.3; p.dir *= -1; [x, z, tx, tz] = ringAt(p.ring, p.s); } }          // (a drawbridge that is up: turn back)
          p.x = x; p.z = z; const th = Math.atan2(tx * p.dir, tz * p.dir);
          p.h += wrapAngle(th - p.h) * Math.min(1, dt * (p.speed > 0.1 ? 7 : 2)); p.y = groundAt(p.x, p.z).y;       // (on a bridge, the deck)
        }
        p.lie = damp(p.lie, 0, 8, dt);
        p.look = Math.sin(p.t * 0.5 + idx) * 0.4 * (p.state === 'idle' ? 1 : 0.3);
      }
    }
    if (!this._started) { setTimeout(() => this.startReal(), 2500); }
    this._started = true;
  }
  // After being knocked down, rejoin the nearest pavement loop.
  relink(p) {
    if (NET.on) { const r0 = nearestRoad(p.x, p.z), ring = r0 && netRing(r0.e, r0.side, OFFSETS[1]); if (ring) { let best = 0, bd = 1e9; for (let s = 0; s < ring.L; s += 3) { const [x, z] = ringAt(ring, s); const dd = (x - p.x) ** 2 + (z - p.z) ** 2; if (dd < bd) { bd = dd; best = s; } } p.ring = ring; p.s = best; p.y = groundAt(p.x, p.z).y; return; } }
    const i = clamp(Math.floor(p.x / SP), -N, N - 1), j = clamp(Math.floor(p.z / SP), -N, N - 1), d = OFFSETS[1], ring = ringOf(i, j, d);
    let best = 0, bd = 1e9; for (let s = 0; s < ring.L; s += 3) { const [x, z] = ringAt(ring, s); const dd = (x - p.x) ** 2 + (z - p.z) ** 2; if (dd < bd) { bd = dd; best = s; } }
    p.i = i; p.j = j; p.d = d; p.ring = ring; p.s = best; p.y = groundAt(p.x, p.z).y;
  }

  render(camera, dt) {
    this.vis.length = 0;
    const cx = camera.position.x, cz = camera.position.z, f = camera.getWorldDirection(this.tmpV || (this.tmpV = new THREE.Vector3()));
    for (const p of this.list) {
      if (p.state === 'away' || !p.colors) continue; const dx = p.x - cx, dz = p.z - cz, d2 = dx * dx + dz * dz; if (d2 > SHOW_R * SHOW_R) continue;
      if (d2 > 36 && (dx * f.x + dz * f.z) < -0.25 * Math.sqrt(d2) - 2) continue;         // behind the camera
      this.vis.push(p);
    }
    this.frame++; this.nPhone = 0;
    if (this.real.slots.length) { this.bindReal(camera); this.poseReal(camera, dt); }
    { let nb = 0; const UP = _up;
      for (const p of this.vis) { if (nb >= this.count) break; const lie = p.lie || 0; this.bq.setFromAxisAngle(UP, p.h || 0); this.bs.set(0.8 + lie * 0.35, 1, 0.8 + lie * 1.2); this.bv.set(p.x, (p.y || 0) + 0.03, p.z); this.bm.compose(this.bv, this.bq, this.bs); this.blobs.setMatrixAt(nb++, this.bm); }
      this.blobs.count = nb; this.blobs.instanceMatrix.needsUpdate = true; }
    const inst = this.inst || (this.inst = []); inst.length = 0; for (const p of this.vis) { if (!p.real) inst.push(p); else p.phase += p.speed * dt / (p.state === 'panic' ? 2.2 : 1.4) * 6.283; }
    const B = this.B, n = inst.length;
    for (let s = 0; s < n; s++) {
      const p = inst[s];
      animate(B, { phase: p.phase += p.speed * dt / (p.state === 'panic' ? 2.2 : 1.4) * 6.283, speed: p.speed, run: p.state === 'panic' ? 0.55 : 0.0, t: p.t, down: p.lie, look: p.look });
      if (p.clap) clapArms(B, p.t);
      const pm = (p.lie || 0) > 0.01 ? 0 : phoneMode(p); if (pm) phonePose(B, pm, 1);
      const bk = p.kind === 'bruiser'; B.root.scale.set(bk ? BRUISER.w : 1, bk ? BRUISER.h : 1, bk ? BRUISER.w : 1);
      B.root.position.set(p.x, p.y + p.lie * 0.13, p.z); B.root.rotation.y = p.h; B.root.updateMatrixWorld(true);
      for (const K of this.kinds) {
        const nb = K.bones.length;
        for (let b = 0; b < nb; b++) K.mesh.setMatrixAt(s * nb + b, K.bones[b].matrixWorld);
      }
      if (this.slotOwner[s] !== p) { this.slotOwner[s] = p; this.dye(s, p); }
      if (pm && (p.x - camera.position.x) ** 2 + (p.z - camera.position.z) ** 2 < 60 * 60) this.putPhone(B, p, pm);
    }
    this.phones.count = this.nPhone; this.phones.instanceMatrix.needsUpdate = true;
    for (const K of this.kinds) { K.mesh.count = n * K.bones.length; K.mesh.instanceMatrix.needsUpdate = true; if (this.recolor && K.mesh.instanceColor) K.mesh.instanceColor.needsUpdate = true; }
    if (this.recolor) this.recolor = false;
  }
  dye(slot, p) {
    const c = this.tmpC, col = p.colors; this.recolor = true;
    for (const K of this.kinds) {
      const hex = K.dye === 'shirt' ? col[0] : K.dye === 'pants' ? col[1] : K.dye === 'shoes' ? col[2] : K.dye === 'skin' ? col[3] : col[4];
      c.setHex(hex); const nb = K.bones.length; for (let b = 0; b < nb; b++) K.mesh.setColorAt(slot * nb + b, c);
    }
  }
}
