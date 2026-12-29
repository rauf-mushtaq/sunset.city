// City traffic. Cars drive on the right in their lanes, follow the car ahead,
// slow for turns, wait for cars already crossing a junction, brake for you,
// and get knocked aside if you hit them. Traffic stays around the player:
// cars that fall far behind are moved to roads further ahead.
import * as THREE from 'three';
import { attachSSR } from './ssr.js';
import { N, SP, hw, isBlvd, laneCount, laneOffset, EDGE } from './city.js';
import { ROADS, groundAt } from './world.js';
import { isRound, RB } from './junctions.js';
import { AVENUES } from './avenues.js';
import { NET, EDGES as NE, NODES as NN } from './roadnet.js';
import { trafficModels } from './carModel.js';
import { CarSet } from './fleet.js';
import { DRAW, gateAhead } from './drawbridges.js';
import { carShadowTex } from './textures.js';
import { carMaterials } from './cardetail.js';
import { mulberry32, clamp, wrapAngle } from './util.js';

const COLORS = ['#e8e8e8', '#111214', '#9aa0a6', '#5b6066', '#1e2f55', '#8a1c1c', '#c8b89a', '#2f4a3a', '#d7d3cc', '#30343a', '#6b1f2e', '#2a5d8f'].map(c => new THREE.Color(c));
const COUNTS = { off: 0, light: 30, normal: 56, heavy: 96 };
const WRECK_COLOR = new THREE.Color(0.035, 0.033, 0.032), WHITE = new THREE.Color(1, 1, 1), ZERO = new THREE.Matrix4().makeScale(0, 0, 0);
const CAP = 140;

export class Traffic {
  // fleet: the real models (fleetmodels.js), or null for the built-in shapes.
  constructor(scene, city, shadows, fleet = null) {
    this.models = fleet ? fleet.models.slice() : trafficModels();
    this.rnd = mulberry32(77);
    this.cars = [];
    this.adopted = [];                            // parked cars that have been knocked about, so they move now
    this.nearParked = []; this._pk = 0;
    this.parkedWrap = { cars: this.nearParked, velocityOf: c => this.velocityOf(c), knock: (...a) => this.knock(...a) };       // (what collideTraffic needs)
    this.city = city;
    this.scene = scene;
    this.mats = carMaterials(); this.dt = 1 / 60;
    this.meshes = this.models.map(md => this.makeSet(md));
    // More cars of the same sorts: which ones can stand for each of the first six (a saloon: one of three, or a taxi...).
    this.sorts = this.models.map((_, i) => [i]);
    if (fleet) for (const md of fleet.more) { this.models.push(md); this.meshes.push(this.makeSet(md)); const s = this.models.findIndex(m => m.name === md.kind); this.sorts[s].push(this.models.length - 1); }
    // Soft contact shadows under every car (cheaper than shadow-mapping them).
    const st = carShadowTex();
    this.blobs = new THREE.InstancedMesh(new THREE.PlaneGeometry(2.6, 5.6).rotateX(-Math.PI / 2), new THREE.MeshBasicMaterial({ map: st, transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }), CAP * 2);
    this.blobs.frustumCulled = false; this.blobs.renderOrder = 1; this.blobs.count = 0; scene.add(this.blobs);
    this.sphere = new THREE.Sphere(new THREE.Vector3(), 3.5); this.eul = new THREE.Euler();
    this.m4 = new THREE.Matrix4(); this.q = new THREE.Quaternion(); this.v = new THREE.Vector3(); this.one = new THREE.Vector3(1, 1, 1); this.up = new THREE.Vector3(0, 1, 0);
  }

  makeSet(md, cap = CAP) { return { set: new CarSet(this.scene, md, cap, md.mats ? { ...this.mats, ...md.mats } : this.mats), list: [] }; }          // (a scanned car brings its own materials)
  // Police cars parked outside the police stations (city.js marks them with `police`: 0 a cruiser, 1 a 4x4); drawn with the police's own models.
  setPolice(models) { this.policeModels = [models.cruiser, models.truck]; this.policeSets = this.policeModels.map(md => this.makeSet(md, 24)); }
  modelOf(c) { return c.police !== undefined && this.policeModels ? this.policeModels[c.police] : this.models[c.type]; }
  vary(type, k) { const s = this.sorts[type]; return s ? s[Math.floor(k * s.length) % s.length] : type; }
  colorOf(c) { if (c.ci !== undefined && !c.sorted) { c.sorted = true; if (c.police === undefined) c.type = this.vary(c.type, Math.abs(Math.sin(c.x * 12.9 + c.z * 78.2) * 437.5) % 1); }          // (a parked car: which one of its sort stands there)
    return c.police !== undefined ? WHITE : c.color || (c.color = COLORS[(c.ci || 0) % COLORS.length]); }
  // A further kind of car (the detailed sports car), picked for about one car in ten.
  addModel(md, kind = 'sports') { this.models.push(md); this.meshes.push(this.makeSet(md)); this[kind] = this.models.length - 1; }
  pickType() { const r = this.rnd(); return this.vary(r < 0.07 ? 4 : r < 0.1 ? 5 : r < 0.2 ? 3 : this.sports && r < 0.3 ? this.sports : (this.rnd() * 3) | 0, this.rnd()); }
  isBig(type) { return !!this.models[type].big || type === 4 || type === 5; }
  setDensity(level, player) {
    const n = COUNTS[level] ?? COUNTS.normal;
    while (this.cars.length > n) this.cars.pop();
    while (this.cars.length < n) {
      const c = { active: true, type: (this.rnd() * 4) | 0, color: COLORS[(this.rnd() * COLORS.length) | 0], len: 4.7 };
      c.type = this.pickType();
      c.len = this.models[c.type].len; c.mass = this.models[c.type].mass; c.rad = this.models[c.type].rad; c.hp = c.maxHp = this.hpOf(c);
      this.cars.push(c);
      this.spawn(c, player, 30, 520, true);
    }
  }

  // --- Road graph ------------------------------------------------------------
  edgeInfo(a, b) {
    const alongZ = a[0] === b[0];
    const k = alongZ ? a[0] : a[1];
    const dx = alongZ ? 0 : Math.sign(b[0] - a[0]), dz = alongZ ? Math.sign(b[1] - a[1]) : 0;
    const rx = -dz, rz = dx;
    const crossA = alongZ ? hw(a[1]) : hw(a[0]), crossB = alongZ ? hw(b[1]) : hw(b[0]);
    return { k, dx, dz, rx, rz, crossA, crossB };
  }
  lanePoints(a, b, lane) {
    const e = this.edgeInfo(a, b), off = laneOffset(e.k, lane);
    const ax = a[0] * SP, az = a[1] * SP, bx = b[0] * SP, bz = b[1] * SP;
    return [
      { x: ax + e.dx * (e.crossA + 7) + e.rx * off, z: az + e.dz * (e.crossA + 7) + e.rz * off },
      { x: bx - e.dx * (e.crossB + 7) + e.rx * off, z: bz - e.dz * (e.crossB + 7) + e.rz * off },
      e,
    ];
  }
  neighbours(n) {
    const out = [];
    for (const [di, dj] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const i = n[0] + di, j = n[1] + dj;
      if (Math.abs(i) <= N && Math.abs(j) <= N) out.push([i, j]);
    }
    return out;
  }
  pickNext(from, to) {
    const opts = this.neighbours(to).filter(n => n[0] !== from[0] || n[1] !== from[1]);
    const d0 = [to[0] - from[0], to[1] - from[1]];
    const straight = opts.find(n => n[0] - to[0] === d0[0] && n[1] - to[1] === d0[1]);
    if (straight && this.rnd() < 0.55) return straight;
    return opts[(this.rnd() * opts.length) | 0];
  }
  // Build the path for one edge plus the turn into the next.
  buildPath(c, from, to, lane) {
    const nl = laneCount(this.edgeInfo(from, to).k);
    lane = clamp(lane, 0, nl - 1);
    const next = this.pickNext(from, to);
    const [p0, p1, e1] = this.lanePoints(from, to, lane);
    const e2 = this.edgeInfo(to, next);
    const straight = e1.dx === e2.dx && e1.dz === e2.dz;
    const nl2 = laneCount(e2.k);
    // Right turns end in the outer lane, left turns in the inner one.
    const turnRight = !straight && (e1.rx * e2.dx + e1.rz * e2.dz) > 0;
    const lane2 = straight ? clamp(lane, 0, nl2 - 1) : turnRight ? nl2 - 1 : 0;
    const [q0] = this.lanePoints(to, next, lane2);
    const pts = [p0, p1], round = isRound(to[0], to[1]);
    if (round) this.roundPath(pts, p1, e1, e2, to, laneOffset(e1.k, lane), laneOffset(e2.k, lane2), q0);
    else {
      const ctrl = straight ? { x: (p1.x + q0.x) / 2, z: (p1.z + q0.z) / 2 } : (e1.dz !== 0 ? { x: p1.x, z: q0.z } : { x: q0.x, z: p1.z });
      for (let k = 1; k <= 10; k++) {
        const t = k / 10, u = 1 - t;
        pts.push({ x: u * u * p1.x + 2 * u * t * ctrl.x + t * t * q0.x, z: u * u * p1.z + 2 * u * t * ctrl.z + t * t * q0.z });
      }
    }
    const cum = [0];
    for (let k = 1; k < pts.length; k++) cum.push(cum[k - 1] + Math.hypot(pts[k].x - pts[k - 1].x, pts[k].z - pts[k - 1].z));
    Object.assign(c, { axis: e1.dz !== 0 ? 'Z' : 'X', from, to, next, lane: lane2, pts, cum, total: cum[cum.length - 1], straightLen: cum[1], turning: !straight || round, round, s: 0, blvd: isBlvd(e1.k) });
  }

  // Through a roundabout: curve in off the approach onto the ring (a circle round the island, counter-clockwise), go round to the
  // exit and curve out onto the next road. `pts` already holds the approach; this adds the rest up to q0, the start of the next
  // road's lane. The curves in and out are quadratic Beziers that meet the ring along its tangent, so there are no kinks.
  roundPath(pts, p1, e1, e2, to, off1, off2, q0) {
    const cx = to[0] * SP, cz = to[1] * SP, R = RB.lane; off1 = Math.min(off1, R - 1.5); off2 = Math.min(off2, R - 1.5);       // (a boulevard's outer lanes are wider than the ring: they join it a little in)
    const s1 = Math.sqrt(R * R - off1 * off1), s2 = Math.sqrt(R * R - off2 * off2);
    const E = { x: cx - e1.dx * s1 + e1.rx * off1, z: cz - e1.dz * s1 + e1.rz * off1 }, X = { x: cx + e2.dx * s2 + e2.rx * off2, z: cz + e2.dz * s2 + e2.rz * off2 };
    const aE = Math.atan2(E.z - cz, E.x - cx), aX = Math.atan2(X.z - cz, X.x - cx), lead = 0.5;
    const aIn = aE - lead, aOut = aX + lead, onRing = a => ({ x: cx + Math.cos(a) * R, z: cz + Math.sin(a) * R }), tan = a => [Math.sin(a), -Math.cos(a)];
    const cross = (ux, uz, vx, vz) => ux * vz - uz * vx;
    // A quadratic Bezier from P0 (heading T0) to P2 (heading T2): the control point is where the two heading lines cross.
    const bez = (P0, T0, P2, T2, n) => {
      const den = cross(T0[0], T0[1], T2[0], T2[1]), dx = P2.x - P0.x, dz = P2.z - P0.z;
      let C = { x: (P0.x + P2.x) / 2, z: (P0.z + P2.z) / 2 };
      if (Math.abs(den) > 1e-3) { const a = cross(dx, dz, T2[0], T2[1]) / den, b = cross(T0[0], T0[1], dx, dz) / den; if (a > 0 && b > 0) C = { x: P0.x + T0[0] * a, z: P0.z + T0[1] * a }; }
      for (let k = 1; k <= n; k++) { const t = k / n, u = 1 - t; pts.push({ x: u * u * P0.x + 2 * u * t * C.x + t * t * P2.x, z: u * u * P0.z + 2 * u * t * C.z + t * t * P2.z }); }
    };
    const In = onRing(aIn), Out = onRing(aOut);
    bez(p1, [e1.dx, e1.dz], In, tan(aIn), 7);                                                                       // on to the ring
    let sweep = (aIn - aOut) % (Math.PI * 2); if (sweep < 0) sweep += Math.PI * 2;
    const n = Math.max(1, Math.ceil(sweep / (Math.PI / 12)));
    for (let k = 1; k <= n; k++) pts.push(onRing(aIn - sweep * k / n));                                             // round it
    bez(Out, tan(aOut), q0, [e2.dx, e2.dz], 7);                                                                     // and off
  }

  // Out on the motorways: cars follow a lane along the road, in both directions.
  spawnHwy(c, player, minD, maxD, initial) {
    const cands = [];
    for (const R of ROADS) {
      if (R.kind !== 'motorway') continue;
      for (let i = 0; i < R.x.length - 130; i += 6) { const d = Math.hypot(R.x[i] - player.x, R.z[i] - player.z); if (d > minD && d < maxD) cands.push([R, i]); }
      for (let i = 130; i < R.x.length; i += 6) { const d = Math.hypot(R.x[i] - player.x, R.z[i] - player.z); if (d > minD && d < maxD) cands.push([R, -i]); }
    }
    if (!cands.length) { c.mode = 'drive'; c.hwy = true; c.pts = [{ x: 1e5, z: 1e5, y: 0 }, { x: 1e5, z: 1e5 + 50, y: 0 }]; c.cum = [0, 50]; c.total = 50; c.straightLen = 50; c.s = 0; c.speed = 0; c.vmax = 0; this.place(c); return; }
    const [R, k] = cands[(this.rnd() * cands.length) | 0], dir = k >= 0 ? 1 : -1, i0 = Math.abs(k), lane = this.rnd() < 0.5 ? 0 : 1, off = (lane ? 7.0 : 3.4) * dir;
    const pts = [], n = 120;
    for (let q = 0; q < n; q++) {
      const i = clamp(i0 + q * dir, 1, R.x.length - 2);
      let tx = R.x[i + 1] - R.x[i - 1], tz = R.z[i + 1] - R.z[i - 1]; const l = Math.hypot(tx, tz) || 1; tx /= l; tz /= l;
      pts.push({ x: R.x[i] - tz * off, z: R.z[i] + tx * off, y: R.y[i] + R.lift });
    }
    const cum = [0]; for (let q = 1; q < n; q++) cum.push(cum[q - 1] + Math.hypot(pts[q].x - pts[q - 1].x, pts[q].z - pts[q - 1].z));
    const r = this.rnd(), type = r < 0.18 ? 4 : r < 0.22 ? 5 : r < 0.4 ? 3 : r < 0.6 ? 1 : (this.rnd() * 3) | 0;
    Object.assign(c, { type, len: this.models[type].len, mass: this.models[type].mass, rad: this.models[type].rad, hp: 0, hwy: true, axis: null, from: null, to: null, pts, cum, total: cum[n - 1], straightLen: cum[n - 1], turning: false, s: initial ? this.rnd() * 300 : 0, blvd: true, mode: 'drive', wait: 0, knockT: 0 });
    c.speed = 24; c.vmax = (this.isBig(type) ? 21 : 29 + this.rnd() * 8) * (0.9 + this.rnd() * 0.2);
    c.h = undefined; c.hp = c.maxHp = this.hpOf(c); c.burn = 0; this.place(c);
  }

  // On the diagonal boulevards (avenues.js): cars follow a lane along the road in either direction, like the motorways, and wrap round when they reach the end.
  spawnAve(c, player, minD, maxD, initial) {
    const cands = [];
    for (const A of AVENUES) { if (A.kind !== 'diag') continue; for (let i = 30; i < A.n - 30; i += 4) { const d = Math.hypot(A.x[i] - player.x, A.z[i] - player.z); if (d > minD && d < maxD) cands.push([A, i]); } }
    if (!cands.length) return false;
    const [A, i0] = cands[(this.rnd() * cands.length) | 0], dir = this.rnd() < 0.5 ? 1 : -1, lane = A.hw > 7 && this.rnd() < 0.5 ? 1 : 0, off = (lane ? 0.49 : A.hw > 7 ? 0.17 : 0.45) * A.hw * dir, pts = [], n = 90;
    for (let q = 0; q < n; q++) { const i = clamp(i0 + q * dir, 1, A.n - 2); pts.push({ x: A.x[i] - A.tz[i] * off, z: A.z[i] + A.tx[i] * off }); }
    const cum = [0]; for (let q = 1; q < n; q++) cum.push(cum[q - 1] + Math.hypot(pts[q].x - pts[q - 1].x, pts[q].z - pts[q - 1].z));
    Object.assign(c, { ave: true, hwy: false, axis: null, from: null, to: null, next: null, pts, cum, total: cum[n - 1], straightLen: cum[n - 1], turning: false, round: false, s: initial ? this.rnd() * 300 : 0, blvd: true, mode: 'drive', wait: 0, knockT: 0, settled: null });
    c.speed = 13; c.vmax = (12.5 + this.rnd() * 4) * (this.isBig(c.type) ? 0.8 : 1); c.h = undefined; this.place(c);
    return true;
  }
  // ---- The new city (roadnet.js): cars drive a lane of one street after another, round the roundabouts, slowing to give way out of a side street --------
  spawnNet(c, player, minD, maxD, initial) {
    const cands = [];
    for (const e of NE) for (let i = 2; i < e.n - 2; i += 5) { const d = Math.hypot(e.x[i] - player.x, e.z[i] - player.z); if (d > minD && d < maxD) cands.push([e, i]); }
    if (!cands.length) { c.mode = 'drive'; c.net = true; c.pts = [{ x: 1e5, z: 1e5 }, { x: 1e5, z: 1e5 + 50 }]; c.cum = [0, 50]; c.total = 50; c.straightLen = 50; c.s = 0; c.speed = 0; c.vmax = 0; c.h = undefined; this.place(c); return; }
    for (let tries = 0; tries < 12; tries++) {
      const [e, i] = cands[(this.rnd() * cands.length) | 0], dir = this.rnd() < 0.5 ? 1 : -1;
      c.lane = e.lanes > 1 && this.rnd() < 0.5 ? 1 : 0; this.netPath(c, e, dir, e.s[i]); c.s = 0; c.h = undefined; this.place(c);
      if (this.cars.some(o => o !== c && o.pts && Math.hypot(o.x - c.x, o.z - c.z) < 12)) continue;
      if (!initial) { const f = [Math.sin(player.h), Math.cos(player.h)]; if ((c.x - player.x) * f[0] + (c.z - player.z) * f[1] < 40 && Math.hypot(c.x - player.x, c.z - player.z) < 260) continue; }
      break;
    }
    c.settled = null; c.mode = 'drive'; c.wait = 0; c.knockT = 0; c.speed = c.vmax * 0.6;
  }
  // The path from distance s0 along edge e (travelled in direction dir) to its far end, and on through the next junction into the street chosen there.
  netPath(c, e, dir, s0) {
    const pts = [], lanePt = (E, i, d, lane) => { const off = E.median + (E.hw - E.median) * (E.lanes > 1 ? (lane ? 0.74 : 0.3) : 0.5), tx = E.tx[i] * d, tz = E.tz[i] * d; return { x: E.x[i] - tz * off, z: E.z[i] + tx * off }; };
    const endN = NN[dir > 0 ? e.b : e.a], startN = NN[dir > 0 ? e.a : e.b];
    const idx = []; for (let i = 0; i < e.n; i++) idx.push(dir > 0 ? i : e.n - 1 - i);
    for (const i of idx) { const s = dir > 0 ? e.s[i] : e.length - e.s[i]; if (s < (dir > 0 ? s0 : e.length - s0)) continue; if (Math.hypot(e.x[i] - endN.x, e.z[i] - endN.z) < endN.r * 0.85 || Math.hypot(e.x[i] - startN.x, e.z[i] - startN.z) < startN.r * 0.85) continue; pts.push(lanePt(e, i, dir, c.lane)); }
    if (pts.length < 2) pts.push(lanePt(e, dir > 0 ? e.n - 1 : 0, dir, c.lane));
    if (pts.length < 2) pts.unshift(lanePt(e, dir > 0 ? 0 : e.n - 1, dir, c.lane));
    // Which street next: any but the one it came along (a U-turn only at a dead end).
    const opts = endN.edges.map(id => NE[id]).filter(E => E !== e); const nx = opts.length ? opts[(this.rnd() * opts.length) | 0] : e, ndir = nx.a === endN.id ? 1 : -1;
    const nl = nx.lanes > 1 ? c.lane : 0;
    if (endN.kind === 'round') {                                                   // round the island, keeping it on the left
      const R = endN.island + 3.2, a0 = Math.atan2(pts[pts.length - 1].z - endN.z, pts[pts.length - 1].x - endN.x);
      const k0 = ndir > 0 ? 0 : nx.n - 1, ex = nx.x[ndir > 0 ? Math.min(nx.n - 1, 4) : Math.max(0, nx.n - 5)], ez = nx.z[ndir > 0 ? Math.min(nx.n - 1, 4) : Math.max(0, nx.n - 5)]; void k0;
      let a1 = Math.atan2(ez - endN.z, ex - endN.x), sweep = a0 - a1; while (sweep <= 0.2) sweep += Math.PI * 2;
      const n = Math.max(2, Math.ceil(sweep / 0.25)); for (let k = 0; k <= n; k++) { const a = a0 - sweep * k / n; pts.push({ x: endN.x + Math.cos(a) * R, z: endN.z + Math.sin(a) * R }); }
    }
    c.tailE = nx; c.tailDir = ndir; c.tailLane = nl; c.endNode = endN;
    // How fast here: the arterials faster, a street slower; slow for a roundabout, and out of a side street onto a bigger road.
    c.vmax = (e.hw > 8 ? 17.5 : e.cls === 'lane' ? 9 : 12.5) * (0.85 + this.rnd() * 0.3) * (this.isBig(c.type) ? 0.85 : 1);
    c.giveWay = endN.kind === 'round' || (endN.kind !== 'bend' && endN.edges.some(id => NE[id].hw > e.hw + 1)) || endN.kind === 'end';
    const cum = [0]; for (let q = 1; q < pts.length; q++) cum.push(cum[q - 1] + Math.hypot(pts[q].x - pts[q - 1].x, pts[q].z - pts[q - 1].z));
    Object.assign(c, { net: true, hwy: false, ave: false, axis: null, round: false, pts, cum, total: cum[cum.length - 1], straightLen: cum[cum.length - 1], turning: false, blvd: e.hw > 8, netE: e, netDir: dir });
  }
  // ---- Patrol cars ---------------------------------------------------------------------------------------------------------------------------
  // Now and then a car in the traffic is a police cruiser on its rounds (no lights, no siren), a few at a time round the player (patrolMax: main.js sets
  // it, and none while the police are already after you). Whoever does something in front of one is seen (main.js: crime): that car turns its lights on
  // and comes after them from where it is (police.js takes it over; release() puts a new car in the traffic in its place).
  patrolCount(skip) { let n = 0; for (const o of this.cars) if (o.patrol && o !== skip) n++; return n; }
  setPatrol(c, on) {
    if (on && this.policeModels) { const md = this.policeModels[0]; c.patrol = true; c.police = 0; c.type = this.isBig(c.type) ? 0 : c.type; c.len = md.len; c.mass = md.mass || 1750; c.rad = md.rad; }
    else if (c.patrol) { c.patrol = false; delete c.police; c.len = this.models[c.type].len; c.mass = this.models[c.type].mass; c.rad = this.models[c.type].rad; }
  }
  // The patrol cars within r of (x, z), nearest first.
  patrolsNear(x, z, r) { return this.cars.filter(c => c.patrol && c.mode === 'drive' && (c.x - x) ** 2 + (c.z - z) ** 2 < r * r).sort((a, b) => ((a.x - x) ** 2 + (a.z - z) ** 2) - ((b.x - x) ** 2 + (b.z - z) ** 2)); }
  release(c, player) { this.setPatrol(c, false); this.spawn(c, player, 180, 460); }
  spawn(c, player, minD, maxD, initial = false) {
    c.lift = 0; c.vy = 0; c.airRoll = 0; c.rollRate = 0;                                              // (a wreck thrown into the air comes back down as a new car)
    {
      const prnd = this.prnd || (this.prnd = mulberry32(4711)), np = this.patrolCount(c), town = Math.abs(player.x) < EDGE + 150 && Math.abs(player.z) < EDGE + 150;   // (its own random numbers: the traffic's are left as they were)
      if (c.patrol && (np >= (this.patrolMax ?? 0) || !town)) this.setPatrol(c, false);
      else if (!c.patrol && town && np < (this.patrolMax ?? 0) && !this.isBig(c.type) && prnd() < 0.18) this.setPatrol(c, true);
    }
    if (NET.on && Math.abs(player.x) < EDGE + 150 && Math.abs(player.z) < EDGE + 150) { if (c.hwy) { c.hwy = false; c.type = this.pickType(); c.len = this.models[c.type].len; c.mass = this.models[c.type].mass; c.rad = this.models[c.type].rad; } c.hp = c.maxHp = this.hpOf(c); c.burn = 0; return this.spawnNet(c, player, minD, maxD, initial); }
    if (Math.abs(player.x) > EDGE + 150 || Math.abs(player.z) > EDGE + 150) return this.spawnHwy(c, player, minD, maxD, initial);
    c.ave = false;
    if (c.hwy) { c.hwy = false; c.type = this.pickType(); c.len = this.models[c.type].len; c.mass = this.models[c.type].mass; c.rad = this.models[c.type].rad; c.h = undefined; }
    c.hp = c.maxHp = this.hpOf(c); c.burn = 0;
    if (this.rnd() < 0.25 && this.spawnAve(c, player, minD, maxD, initial)) return;
    for (let tries = 0; tries < 40; tries++) {
      // Pick a junction near the player (the map is far bigger than the traffic's reach).
      const i = clamp(Math.round(player.x / SP) + Math.floor(this.rnd() * 9) - 4, -N, N), j = clamp(Math.round(player.z / SP) + Math.floor(this.rnd() * 9) - 4, -N, N);
      const nb = this.neighbours([i, j]); const to = nb[(this.rnd() * nb.length) | 0];
      const lane = (this.rnd() * 3) | 0;
      this.buildPath(c, [i, j], to, lane);
      c.s = this.rnd() * c.straightLen * 0.9;
      this.place(c);
      const d = Math.hypot(c.x - player.x, c.z - player.z);
      if (d < minD || d > maxD) continue;
      // Don't drop a car on top of another one.
      if (this.cars.some(o => o !== c && o.pts && Math.hypot(o.x - c.x, o.z - c.z) < 12)) continue;
      // Respawns go out of sight, ahead of the player.
      if (!initial) { const f = [Math.sin(player.h), Math.cos(player.h)]; if ((c.x - player.x) * f[0] + (c.z - player.z) * f[1] < 60) continue; }
      break;
    }
    c.settled = null; c.mode = 'drive'; c.speed = c.blvd ? 15 : 10; c.vmax = (c.blvd ? 19 : 13.5) * (0.85 + this.rnd() * 0.3); c.wait = 0; c.knockT = 0;
  }

  place(c) {
    let k = 1; while (k < c.cum.length - 1 && c.cum[k] < c.s) k++;
    const a = c.pts[k - 1], b = c.pts[k], seg = c.cum[k] - c.cum[k - 1] || 1, t = clamp((c.s - c.cum[k - 1]) / seg, 0, 1);
    c.x = a.x + (b.x - a.x) * t; c.z = a.z + (b.z - a.z) * t;
    const h = Math.atan2(b.x - a.x, b.z - a.z);
    c.h = c.h == null ? h : c.h + wrapAngle(h - c.h) * 0.5;
    if (c.hwy) { c.y = (a.y ?? 0) + ((b.y ?? 0) - (a.y ?? 0)) * t; c.pitch = Math.atan2((b.y ?? 0) - (a.y ?? 0), Math.max(0.5, seg)); c.roll = 0; }
    else { const f = Math.sin(c.h) * 2.2, g = Math.cos(c.h) * 2.2, yf = groundAt(c.x + f, c.z + g).y, yb = groundAt(c.x - f, c.z - g).y; c.y = (yf + yb) / 2; c.pitch = Math.atan2(yf - yb, 4.4); c.roll = 0; }   // (up a hill, over a bridge's hump and down again)
  }

  // The parked cars near a point, dressed like traffic cars so the same collision code can hit them.
  parkedWorld(player) {
    if (this._pk++ % 24 === 0) {
      this.nearParked.length = 0;
      for (const p of this.city.parkedList()) {
        if (Math.abs(p.x - player.x) > 20 || Math.abs(p.z - player.z) > 20) continue;
        if (p.len === undefined) { const md = this.modelOf(p); Object.assign(p, { len: md.len, mass: md.mass, rad: md.rad, active: true, parked: true, mode: 'parked', speed: 0, burn: 0, knockT: 0 }); p.hp = p.maxHp = this.hpOf(p); }
        this.nearParked.push(p);
      }
      if (this.mine) for (const p of this.mine) if (Math.abs(p.x - player.x) < 20 && Math.abs(p.z - player.z) < 20) this.nearParked.push(p);     // (the cars you got out of: main.js)
    }
    return this.parkedWrap;
  }
  velocityOf(c) { return c.mode === 'knocked' ? [c.vx, c.vz] : [Math.sin(c.h) * c.speed, Math.cos(c.h) * c.speed]; }
  knock(c, vx, vz, spin) {
    if (c.parked && !c.adopted) { c.adopted = true; this.adopted.push(c); }
    if (c.mode !== 'knocked' && c.mode !== 'wreck') { c.mode = 'knocked'; c.knockT = 0; c.spin = 0; }
    c.vx = vx; c.vz = vz; c.spin = (c.spin || 0) + spin;
  }
  hpOf(c) { return Math.min(320, 70 + (c.mass || 1400) / 25); }
  // Weapons hurt cars: when the last of a car's hit points goes it is a burning wreck until it is cleared away. Returns true
  // at the moment it is wrecked.
  damage(c, amount) {
    if (c.mode === 'wreck' || !(amount > 0)) return false;
    c.hp -= amount;
    if (c.hp > 0) return false;
    this.knock(c, c.mode === 'knocked' ? c.vx : Math.sin(c.h) * (c.speed || 0) * 0.5, c.mode === 'knocked' ? c.vz : Math.cos(c.h) * (c.speed || 0) * 0.5, 0);
    c.mode = 'wreck'; c.burn = 0; c.knockT = 0; c.speed = 0;
    c.vy = 9 + Math.random() * 2.2; c.lift = c.lift || 0; c.rollRate = (Math.random() - 0.5) * 5;        // (it blows up into the air for a second: over 2 m even at the slowest (v²/36, a little less in 1/30 s steps), high enough to drive under)
    return true;
  }

  // A car that has been knocked off its path sits on whatever ground it ended up on: its height follows the
  // terrain, and it tilts to the slope (so it doesn't sink into a hill or hover over a dip).
  settle(c) {
    const f = Math.sin(c.h), g = Math.cos(c.h), hl = (c.len || 4.7) * 0.4, hw2 = 0.8;
    const yc = groundAt(c.x, c.z).y;
    const yf = groundAt(c.x + f * hl, c.z + g * hl).y, yb = groundAt(c.x - f * hl, c.z - g * hl).y;
    const yl = groundAt(c.x + g * hw2, c.z - f * hw2).y, yr = groundAt(c.x - g * hw2, c.z + f * hw2).y;
    const ty = (yf + yb + yl + yr + yc * 2) / 6, tp = Math.atan2(yf - yb, hl * 2), tr = Math.atan2(yl - yr, hw2 * 2);
    if (c.y == null || c.settled == null) { c.y = ty; c.pitch = tp; c.roll = tr; c.settled = true; }
    const k = 0.35; c.y += (ty - c.y) * k; c.pitch = (c.pitch || 0) + (tp - (c.pitch || 0)) * k; c.roll = (c.roll || 0) + (tr - (c.roll || 0)) * k;
  }

  // A car that has been knocked off its path (or wrecked): slides to a halt on the ground, and is cleared away after a while.
  stepKnocked(c, dt, player, respawn) {
    c.x += c.vx * dt; c.z += c.vz * dt; c.h += c.spin * dt;
    // (thrown up by an explosion: the height and the tumble above the ground it settles on, taken off before settling and put back after)
    if (c.y != null) { c.y -= c.lift || 0; c.roll = (c.roll || 0) - (c.airRoll || 0); }
    this.settle(c);
    if (c.vy || c.lift > 0) { c.vy -= 18 * dt; c.lift = (c.lift || 0) + c.vy * dt; c.airRoll = (c.airRoll || 0) + (c.rollRate || 0) * dt; if (c.lift <= 0) { c.lift = 0; c.vy = 0; c.rollRate = 0; } }
    else if (c.airRoll) c.airRoll *= Math.exp(-6 * dt);
    c.y += c.lift || 0; c.roll += c.airRoll || 0;
    const wreck = c.mode === 'wreck';
    const sp = Math.hypot(c.vx, c.vz), dec = Math.max(0, sp - (wreck ? 11 : 7) * dt) / (sp || 1);
    c.vx *= dec; c.vz *= dec; c.spin *= Math.exp(-2 * dt);
    if (wreck) c.burn += dt; else if (sp < 0.3) c.knockT += dt;
    if (!respawn) return;
    const far = Math.hypot(c.x - player.x, c.z - player.z);
    if (wreck ? (c.burn > 26 && far > 40) || far > 520 : c.knockT > 6 && far > 60) this.spawn(c, player, 160, 420);
  }

  update(dt, player, signals) {
    this.dt = Math.min(dt, 0.1);
    for (let i = this.adopted.length - 1; i >= 0; i--) {
      const c = this.adopted[i]; this.stepKnocked(c, dt, player, false);
      if ((c.x - player.x) ** 2 + (c.z - player.z) ** 2 > 700 * 700) this.adopted.splice(i, 1);
    }
    const pf = [Math.sin(player.h), Math.cos(player.h)];
    for (const c of this.cars) {
      if (c.mode === 'knocked' || c.mode === 'wreck') { this.stepKnocked(c, dt, player, true); continue; }
      const f = [Math.sin(c.h), Math.cos(c.h)], r = [-f[1], f[0]];
      let target = c.vmax;
      const toTurn = c.straightLen - c.s;
      if (c.turning) target = Math.min(target, toTurn > 0 ? 7 + toTurn * 0.45 : 7);
      if (c.net && c.giveWay) target = Math.min(target, 5.5 + Math.max(0, c.total - c.s) * 0.35);          // (the new city: easing up for a roundabout, or to come out of a side street)
      // Follow whoever is ahead in the lane, the player included.
      const look = (ox, oz, gap) => {
        const dx = ox - c.x, dz = oz - c.z, df = dx * f[0] + dz * f[1], dl = dx * r[0] + dz * r[1];
        if (df > 0 && df < 40 && Math.abs(dl) < 2.3) target = Math.min(target, Math.max(0, (df - gap) * 0.8));
      };
      look(player.x, player.z, 7.5);
      if (this.extra) for (const e of this.extra) look(e.x, e.z, 7.5);          // your parked car, when you are on foot
      // Wait at the junction for cars already crossing it.
      const approaching = !c.net && toTurn > 0 && toTurn < 11;
      let blocked = false;
      for (const o of this.cars) {
        if (o === c) continue;
        const dx = o.x - c.x, dz = o.z - c.z; if (dx * dx + dz * dz > 1600) continue;
        look(o.x, o.z, 7);
        if (approaching && o.mode === 'drive' && o.s > o.straightLen && Math.abs(wrapAngle(o.h - c.h)) > 0.4 && dx * dx + dz * dz < 900) blocked = true;
      }
      // Stop for red lights (and amber, if there's room to).
      if (signals && toTurn > 0 && toTurn < 40 && !c.round) {
        const sg = signals[c.axis];
        if (sg === 'R' || (sg === 'A' && toTurn > 6)) target = Math.min(target, Math.max(0, toTurn - 1) * 0.55);
      }
      if (DRAW.n && c.net) { const g = gateAhead(c.x, c.z, f[0], f[1]); if (g < 80) target = Math.min(target, g * 0.6); }          // (a drawbridge going up: wait at its barrier)
      if (blocked && c.wait < 4) { target = Math.min(target, Math.max(0, toTurn - 2) * 0.6); c.wait += dt; }
      else if (!approaching) c.wait = 0;
      c.speed += clamp(target - c.speed, -8 * dt, 3 * dt);
      c.speed = Math.max(0, c.speed);
      c.s += c.speed * dt;
      if (c.s >= c.total) {
        if (c.hwy || c.ave) { this.spawn(c, player, 150, 480); continue; }
        if (c.net) { const over = c.s - c.total; c.lane = c.tailLane; this.netPath(c, c.tailE, c.tailDir, c.tailDir > 0 ? 0 : c.tailE.length); c.s = Math.min(over, c.total * 0.5); this.place(c); continue; }
        const over = c.s - c.total;
        this.buildPath(c, c.to, c.next, c.lane);
        c.s = over;
      }
      this.place(c);
      // Keep traffic near the player.
      const dx = c.x - player.x, dz = c.z - player.z, d2 = dx * dx + dz * dz;
      if (d2 > 520 * 520 || (d2 > 260 * 260 && dx * pf[0] + dz * pf[1] < -200)) this.spawn(c, player, 180, 460);
    }
  }

  render(player, frustum) {
    for (const m of this.meshes) { m.list.length = 0; }
    if (this.policeSets) for (const m of this.policeSets) m.list.length = 0;
    // Only cars near enough and on screen (the reflection probe sees the close ones anyway).
    const near = (c, r) => {
      const d2 = (c.x - player.x) ** 2 + (c.z - player.z) ** 2;
      if (d2 > r * r) return false;
      if (!frustum || d2 < 30 * 30) return true;
      this.sphere.center.set(c.x, (c.y ?? 0) + 1, c.z); return frustum.intersectsSphere(this.sphere);
    };
    for (const c of this.cars) if (near(c, 450)) (c.police !== undefined && this.policeSets ? this.policeSets[c.police] : this.meshes[c.type]).list.push(c);
    if (this.beams) for (const c of this.cars) {                                   // headlights (at dusk and at night)
      if (c.mode === 'wreck' || (c.x - player.x) ** 2 + (c.z - player.z) ** 2 > 170 * 170) continue;
      if (frustum) { this.sphere.center.set(c.x, (c.y ?? 0) + 1, c.z); this.sphere.radius = 16; const ok = frustum.intersectsSphere(this.sphere); this.sphere.radius = 3.5; if (!ok) continue; }
      const f = c.len * 0.5 + 0.2; this.beams.add(c.x + Math.sin(c.h) * f, (c.y ?? 0) + 0.05, c.z + Math.cos(c.h) * f, c.h, 15, 5.5);
    }
    // Parked cars never move; they live in the city regions and use the same meshes.
    for (const p of this.city.parkedList()) { if (!near(p, 200)) continue; this.colorOf(p); if (p.police !== undefined && this.policeSets) this.policeSets[p.police].list.push(p); else this.meshes[p.type].list.push(p); }
    const { m4, q, v, one, up } = this;
    let nb = 0;
    for (const m of this.policeSets ? this.meshes.concat(this.policeSets) : this.meshes) {
      let i = 0; m.set.begin();
      for (const c of m.list) {
        this.eul.set(-(c.pitch || 0), c.h, c.roll || 0, 'YXZ'); q.setFromEuler(this.eul); v.set(c.x, c.y ?? 0, c.z); m4.compose(v, q, one);
        const wr = c.mode === 'wreck'; m.set.add(m4, m.set.model.textured ? null : wr ? WRECK_COLOR : c.police !== undefined || m.set.model.livery ? WHITE : c.color, (c.x - player.x) ** 2 + (c.z - player.z) ** 2, c, c.speed || 0, c.h, this.dt, wr);
        v.y += 0.03 - (c.lift || 0); m4.compose(v, q, one); if (nb < CAP * 2) this.blobs.setMatrixAt(nb++, m4);
        if (++i >= CAP) break;
      }
      m.set.end();
    }
    this.blobs.count = nb; this.blobs.instanceMatrix.needsUpdate = true;
  }
}
