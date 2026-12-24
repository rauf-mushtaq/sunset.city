// A hold-up. Walk into a shop, a jeweller, a bank or a museum (interior.js, rooms.js) and take what is worth taking. The people in there are real
// people with minds of their own: customers run or crouch; staff put their hands up when you pull a weapon, and press the alarm if you stop watching
// them (keep the gun on them, or knock them out); guards are armed and shoot; in the museum the guards patrol, the cameras sweep and the lasers
// guard the treasures. Every kind of place gets harder (see VENUES in venues.js): more people, more of them armed, quicker police, bigger takings,
// and a vault or a security system between you and the money.
//
// Things to take are the room's `items` (a till, a drawer, a safe, a glass case, a vault, a stack of cash, a treasure). Press the use button beside one
// to begin: it takes a few seconds, and goes on while you stay close (a jeweller's case is one press: the glass is smashed and the jewels taken at once).
// A bank's vault doors open to the manager's key card, to a long drill, or to a rocket or a grenade, which blows the door off.
// Loot goes in your bag; the bag is only banked when you are away from the police.
//
// What makes it a hold-up and not a shopping trip:
//   The people. Customers on the floor do not stay there by themselves: the longer you leave them (far off, not looking at them), the braver they get,
//     and one makes a run for the door. If anyone gets out, the police are told at once. SHOUT (T, or the SHOUT button) puts everyone near you back on
//     the floor and stops most runners, but the guards hear it. Staff with their hands up empty the till or the drawer for you, as long as you keep the
//     gun on them; look away and they stop, and creep to the alarm.
//   The safe. A dial to turn by hand (left and right, or the stick): a heavier click at each number of the combination; set it with the use button.
//     Three numbers open it; four wrong ones and it sets off its alarm.
//   The vault. The drill is put on the door and works by itself (you can leave it, and fight), but it jams: go back and free it.
//   The bag. It holds 40 kg. Cash is light, gold is heavy, and the heavier it is the slower you go: choose what to take.
//   The police. Once they are outside, they come in: a few at a time through the front door, armed.
import * as THREE from 'three';
import { Walker } from './walker.js';
import { makeGun, placeGun, WEAPONS } from './weapons.js';
import { STAGE_Y } from './interior.js';
import { clamp, damp, lerp, wrapAngle } from './util.js';
import { Nav } from './heistnav.js';

const NOINP = { mx: 0, my: 0, sprint: false, jump: false, crouch: false };
const OUTFITS = {
  clerk: ['ped_m2', 'ped_f1', 'ped_m3'], teller: ['ped_f2', 'ped_m1', 'ped_f3'], customer: ['ped_m4', 'ped_f4', 'ped_f1', 'ped_m1'], owner: ['agent'], manager: ['agent'], guard: ['cop_black', 'cop_vest'], cop: ['cop_vest', 'cop_black'],
};
// The bag: what it holds, and what things weigh (kg). Cash is light for its worth; gold and bronze are heavy.
export const BAG_KG = 40;
export function kgOf(it) {
  const gold = /GOLD/.test(it.label || '');
  if (it.type === 'stack') return gold ? it.value / 2500 : it.value / 9000;
  if (it.type === 'art') return gold ? it.value / 2500 : /BRONZE/.test(it.label || '') ? 14 : 5;
  if (it.type === 'case') return it.value / 25000 + 0.2;
  return it.value / 9000;                                                                                       // (a till, a drawer, a safe: notes)
}
const divisible = it => it.type !== 'art' || /GOLD/.test(it.label || '');
const _v = new THREE.Vector3(), _st = { x: 0, z: 0, d: 0 }, _mv = { x: 0, z: 0 }, _gl = { x: 0, z: 0 };
const LOOKERS = new Set(['idle', 'patrol', 'serve', 'hands', 'cower']);
const HOLD_AT = 0.36, _hp = { x: 0, z: 0 };                                                                                            // (how far in front of you a hostage is held, m)
const guns = {};
const gunClone = () => (guns.pistol || (guns.pistol = makeGun('pistol'))).clone(true);

class Actor {
  constructor(H, spot, i) {
    this.H = H; this.spot = spot; this.role = spot.role; this.armed = !!spot.armed; this.i = i;
    const keys = OUTFITS[this.role] || OUTFITS.customer, key = this.key = keys[(H.seed + i) % keys.length];
    const w = this.walker = new Walker(H.env.scene, key, { lite: true }); w.interior = H.env.interior;
    w.place(spot.x, spot.z, spot.face); w.y = STAGE_Y; w.show(true);
    this.alive = true; this.state = spot.patrol ? 'patrol' : 'idle'; this.t = Math.random() * 5; this.hp = this.armed ? 70 : 34; this.pressT = null; this.hands = 0; this.remove = false;
    this.path = spot.patrol ? spot.patrol.map(p => [H.room.ox + p[0], H.room.oz + p[1]]) : null; this.pi = 0; this.seen = 0; this.fireT = 0.8; this.crouching = false; this.mag = 12; this.rel = 0;
    this.fleeT = 0; this.coverT = 0; this.strafe = Math.random() < 0.5 ? 1 : -1; this.strafeT = 1;
    this.nerve = 0; this.cop = this.role === 'cop'; if (this.cop) { this.hp = 90; this.state = 'search'; }       // (nerve: how near a hostage on the floor is to making a run for it)
    // (the police: where they are going to look (goal), how sure they are they have seen you (notice), where they last saw you (lx, lz), the sweep of the gun)
    this.goal = null; this.hurry = false; this.lookT = 0; this.notice = 0; this.lx = null; this.lz = null; this.lostT = 0; this.sweepT = Math.random() * 6; this.radioIn = -1; this.radioT = 0; this.found = null;
    if (this.armed) {
      this.gun = gunClone(); this.gun.visible = false; H.env.scene.add(this.gun); this.gun.traverse(o => o.layers.set(1));
      const W = this.W = { draw: 0, aimK: 0, twist: 0, pitch: 0, recoil: 0, reload: 0, radio: 0, kind: 'pistol', cfg: WEAPONS.pistol.cfg, out: { palm: new THREE.Vector3(), q: new THREE.Quaternion(), palmL: new THREE.Vector3() } };
      w.arms = W; w.placeWeapon = ww => placeGun(ww, this.gun, W, W.draw);
    }
  }
  get x() { return this.walker.x; } get z() { return this.walker.z; } get y() { return this.walker.y; }
  // Is the player in front of this one, close enough, and not behind a wall or a counter?
  sees(P, d, dx, dz, range = 22, cone = 1.9) {
    if (d > range) return false; const w = this.walker;
    if (d > 1.5 && Math.abs(wrapAngle(Math.atan2(dx, dz) - w.h)) > cone) return false;
    const I = this.H.env.interior, ey = w.y + 1.55, py = P.y + 1.3 - P.crouch * 0.4, r = I.trace(w.x, ey, w.z, dx / d, (py - ey) / d, dz / d, d);
    return r.t >= d - 0.35;
  }
  // A blow or a bullet. Staff and customers go down quickly; guards take more.
  hit(dmg, info = {}) {
    if (!this.alive) return;
    if (this.cop && this.state === 'search') dmg *= 4;                                                         // (an officer who has not seen you coming: a head shot or a knife is the end of him)
    this.hp -= dmg * (info.head ? 2 : 1); this.H.violence(this);
    const w = this.walker, dir = info.dir || { x: 0, z: 1 };
    if (this.hp <= 0) {
      const wasHeld = this.state === 'held'; this.alive = false; this.state = 'down'; this.hands = 0; w.hands = 0; w.captive = 0; w.crouching = false; w.knockDown(dir.x * 3.5, dir.z * 3.5); w.downT = 1e9; if (this.gun) this.gun.visible = false;
      if (wasHeld) this.H.lostHostage(); if (this.cop) { this.H.copDown(this); return; }
      this.H.toast(this.role === 'guard' ? 'GUARD DOWN' : 'DOWN', 0.9); return;
    }
    if (info.knock > 0.8) w.knockDown(dir.x * 3, dir.z * 3);
    if (this.cop) { const P = this.H.env.walker; this.lx = P.x; this.lz = P.z; this.lostT = 0; if (this.state !== 'fight') { this.state = 'fight'; this.H.contact(this, true); } return; }      // (shot at: he knows where from)
    this.react(true);
  }
  react(hurt = false) {
    if (this.state === 'down' || this.state === 'fight' || this.state === 'flee' || this.state === 'held' || this.cop) return;
    const r = this.role;
    if (r === 'customer') { this.nerve = 0; if (this.H.shoutT <= 0 && Math.random() < 0.45) this.run(); else this.state = 'cower'; }      // (shouted at first, they go down)
    else if (r === 'guard' || this.armed) { this.state = 'fight'; this.H.alarmNow(r === 'guard' ? 'GUARD' : 'ARMED CLERK', 0); }
    else { if (this.state !== 'hands' && this.state !== 'serve') { this.state = 'hands'; if (this.pressT == null) this.pressT = this.press0 = this.H.pressDelay(); } if (hurt) this.pressT = Math.max(this.pressT ?? 0, 2); }
  }
  run() { this.state = 'flee'; this.nerve = 0; this.H.runners++; }
  // How near to cracking (0 calm on the floor, 1 gone): a customer's nerve, or a member of staff's creep towards the alarm.
  get crack() { return this.state === 'cower' ? this.nerve : (this.state === 'hands' || this.state === 'serve') && this.pressT != null && this.press0 ? clamp(1 - this.pressT / this.press0, 0, 1) : 0; }
  update(dt, ctx) {
    const w = this.walker, P = ctx.P, H = this.H; this.t += dt;
    if (!this.alive) { w.downT = 1e9; w.update(dt, NOINP, 0, null); if (this.W) this.W.draw = Math.max(0, this.W.draw - dt * 4); return; }
    if (this.state === 'held') { w.gazeAt = null; this.led(dt, ctx); return; }
    const dx = P.x - w.x, dz = P.z - w.z, d = Math.hypot(dx, dz) || 1, yaw = Math.atan2(dx, dz);
    const sees = this.sees(P, d, dx, dz), calm = this.state === 'idle' || this.state === 'patrol';
    // Someone standing about, or with their hands up, or on the floor, watches you (the head turns to you: walker.gazeAt).
    w.gazeAt = d < 12 && LOOKERS.has(this.state) && (sees || d < 4) ? P : null;
    // What it takes to set one off: seeing you with a weapon out, hearing shots, seeing violence, or (a guard on patrol) catching you in the wrong place for long enough.
    if (calm) {
      if ((ctx.drawn && sees) || ctx.heard > 0 && d < 28 || (ctx.violence > 0 && sees)) this.react();
      else if (this.state === 'patrol' || this.spot.post) {
        if (sees && ctx.suspicious) { this.seen += dt * (d < 6 ? 2.2 : 1) * (P.crouching ? 0.6 : 1); H.suspect = Math.max(H.suspect, this.seen / 1.4); if (this.seen > 1.4) { this.react(); H.alarmNow('SPOTTED', 0); } }
        else this.seen = Math.max(0, this.seen - dt * 0.8);
      }
    }
    let mx = 0, mz = 0, crouch = false, face = null, hands = 0, sprint = false;
    switch (this.state) {
      case 'idle': face = this.spot.face; break;
      case 'patrol': {
        const p = this.path[this.pi], ex = p[0] - w.x, ez = p[1] - w.z, ed = Math.hypot(ex, ez);
        if (ed < 0.8) this.pi = (this.pi + 1) % this.path.length; else { mx = ex / ed * 0.55; mz = ez / ed * 0.55; }
        break;
      }
      case 'serve': case 'hands': {
        const serving = this.state === 'serve', aimed = ctx.aimedAt(this) || (serving && d < 2.2);
        hands = serving ? (aimed ? 0.15 : 1) : 1; face = serving && aimed ? Math.atan2(this.serveAt.x - w.x, this.serveAt.z - w.z) : yaw; this.mark = true;
        if (this.pressT != null) {                                                                              // creeping towards the button, unless you are watching
          if (aimed) this.pressT = Math.max(this.pressT, 1.5); else this.pressT -= dt * (ctx.threatNow ? 0.7 : 1);
          if (this.pressT <= 0 && !H.alarm) { this.pressT = null; H.alarmNow('A SILENT ALARM', H.type.delay); }
        }
        if (!serving && !ctx.drawn && !ctx.violence && this.t > 4 && !H.alarm && Math.random() < dt * 0.1) { this.state = 'idle'; }      // calms down once you put the weapon away
        break;
      }
      case 'cower': {
        crouch = true; hands = 0.5; face = yaw;
        if (ctx.drawn || H.alarm || ctx.violence > 0 || H.loot > 0) {
          // On the floor, getting braver: quicker far from you and unwatched, slower close by, and not at all with the gun on them.
          this.nerve = clamp(this.nerve + dt * H.nerveRate(this, d, ctx), 0, 1);
          if (this.nerve >= 1) { this.run(); H.toast('SOMEONE IS MAKING A RUN FOR IT', 1.4); }
        } else if (this.t > 6) this.state = 'idle';
        break;
      }
      case 'flee': {
        const ex = H.room.exit.x - w.x, ez = H.room.exit.z - w.z, ed = Math.hypot(ex, ez); sprint = true; mx = ex / (ed || 1); mz = ez / (ed || 1);
        if (ed < 1.3) { this.remove = true; w.show(false); H.escaped(this); } break;
      }
      case 'fight': this.fight(dt, ctx, d, dx, dz, yaw, sees); return;
      case 'search': this.search(dt, ctx, d, dx, dz); return;
    }
    // Idle staff who have been threatened and not been watched creep towards the button.
    if (this.state === 'idle' && this.pressT != null && !H.alarm) { this.pressT -= dt; if (this.pressT <= 0) { this.pressT = null; H.alarmNow('A SILENT ALARM', H.type.delay); } }
    w.hands = damp(w.hands, hands, 8, dt); w.faceYaw = null;
    if (face != null) { const dd = wrapAngle(face - w.h); w.h += dd * Math.min(1, dt * 6); }
    w.crouching = crouch;
    w.update(dt, { mx: -mx, my: mz, sprint, jump: false, crouch }, 0, null);
    if (this.W) this.W.draw = damp(this.W.draw, 0, 8, dt), this.gun.visible = this.W.draw > 0.35;
  }
  // Walking somewhere in the room the way the walking map says (round the counters, through the gate), at a pace (0.5 a walk, 0.9 a run).
  walkTo(tx, tz, pace, out) {
    const w = this.walker, N = this.H.nav; out.x = 0; out.z = 0;
    if (Math.hypot(tx - w.x, tz - w.z) < 0.4) return 0;
    // (stuck on a corner, trying to cut across: for a moment, square by square instead)
    this.stuckT = w.speed < 0.3 ? (this.stuckT || 0) + 1 / 60 : Math.max(0, (this.stuckT || 0) - 1 / 30); if (this.stuckT > 0.7) this.carefulT = 1.5; this.carefulT = Math.max(0, (this.carefulT || 0) - 1 / 60);
    if (N && N.steer(w.x, w.z, tx, tz, _st, this.carefulT > 0)) { out.x = _st.x * pace; out.z = _st.z * pace; return _st.d; }
    const d = Math.hypot(tx - w.x, tz - w.z) || 1; out.x = (tx - w.x) / d * pace; out.z = (tz - w.z) / d * pace; return d;
  }
  // A guard or a police officer in a fight: he has seen you. Keep 6 to 10 metres away, sidestep, fire a few shots at a time; out of sight, go to where
  // you were last seen, and if you are not there, search from there. With a hostage in front of you, hold fire (unless you have been shooting at them),
  // and keep back.
  fight(dt, ctx, d, dx, dz, yaw, sees) {
    const w = this.walker, P = ctx.P, W = this.W, H = this.H; let mx = 0, mz = 0;
    if (!W) { this.state = 'hands'; return; }
    if (sees) { this.lx = P.x; this.lz = P.z; this.lostT = 0; if (this.cop) H.sighted(this); } else this.lostT += dt;
    if (this.lx == null) { this.lx = P.x; this.lz = P.z; }
    this.strafeT -= dt; if (this.strafeT <= 0) { this.strafe = -this.strafe; this.strafeT = 0.8 + Math.random() * 1.8; }
    const shield = H.holding && sees, holdFire = shield && H.provokedT <= 0;
    if (this.radioT > 0) { this.radioT -= dt; W.radio = damp(W.radio, 1, 9, dt); } else W.radio = damp(W.radio, 0, 9, dt);
    const calling = this.radioT > 0;
    if (calling) { /* standing still to talk, and not firing */ }
    else if (!sees && d > 3) {
      // Out of sight: to where you were last seen; nothing there for a few seconds, and he searches round about.
      const ld = this.walkTo(this.lx, this.lz, 0.8, _mv); mx = _mv.x; mz = _mv.z;
      if (ld < 1.2 && this.lostT > 2.5 && this.cop) { this.state = 'search'; this.goal = { x: this.lx, z: this.lz }; this.lookT = 2.5 + Math.random() * 2; this.hurry = true; this.notice = 0; }
      else if (ld < 1.2 && this.lostT > 4) { this.lx = P.x; this.lz = P.z; }                    // (a guard knows his own building)
    }
    else if (shield) { if (d < 7) { mx = -dx / d * 0.6; mz = -dz / d * 0.6; } else if (d > 13) { this.walkTo(P.x, P.z, 0.5, _mv); mx = _mv.x; mz = _mv.z; } }     // (back off, and wait)
    else if (d > 9.5) { this.walkTo(P.x, P.z, 0.8, _mv); mx = _mv.x; mz = _mv.z; } else if (d < 5) { mx = -dx / d * 0.7; mz = -dz / d * 0.7; } else { mx = -dz / d * 0.4 * this.strafe; mz = dx / d * 0.4 * this.strafe; }
    const aim = sees && d < 26 && !calling;
    W.draw = damp(W.draw, 1, 8, dt); W.aimK = damp(W.aimK, aim ? 1 : 0.75, 7, dt); W.recoil = Math.max(0, W.recoil - dt * 7);
    const chestY = w.y + 1.35, tY = P.y + 1.25 - P.crouch * 0.45; W.pitch = clamp(Math.atan2(tY - chestY, Math.max(d, 2)), -0.8, 0.8);
    if (!sees && !calling) { this.sweepT += dt; W.twist = Math.sin(this.sweepT * 1.6) * 0.55; W.pitch = -0.06; w.faceYaw = null; }        // (gun up, looking left and right as he goes)
    else { W.twist = wrapAngle(yaw - w.h); w.faceYaw = W.draw > 0.5 ? yaw : null; }
    w.hands = damp(w.hands, 0, 8, dt); this.gun.visible = W.draw > 0.35;
    w.update(dt, { mx: -mx, my: mz, sprint: false, jump: false, crouch: false }, 0, null);
    this.fireT -= dt;
    if (this.rel > 0) { this.rel -= dt; W.reload = clamp(1 - this.rel / 1.5, 0, 1); if (this.rel <= 0) { this.mag = 12; W.reload = 0; } return; }
    if (holdFire) { if (!H.holdToldT) { H.holdToldT = 1; H.toast('THE POLICE HOLD THEIR FIRE: YOU HAVE A HOSTAGE', 2.2); } this.fireT = Math.max(this.fireT, 0.4); return; }
    if (aim && W.aimK > 0.85 && W.draw > 0.85 && this.fireT <= 0) {
      this.fireT = (0.5 + Math.random() * 0.45) * (shield ? 1.8 : 1); this.mag--; if (this.mag <= 0) { this.rel = 1.5; ctx.audio.reloadSound && ctx.audio.reloadSound(1.5, 'pistol'); return; }
      this.shoot(ctx, P, d, tY, shield ? 0.3 : 1);
    }
  }
  // A police officer looking for you: gun up at the shoulder, sweeping left and right, walking (to where you were seen or heard, or where a colleague
  // went quiet; with nothing to go on, round the room), stopping now and then to look round. He notices you when you are in front of the gun for a
  // moment (sooner close up, later crouched); then he radios it in, and the others come.
  search(dt, ctx, d, dx, dz) {
    const w = this.walker, P = ctx.P, W = this.W, H = this.H; let mx = 0, mz = 0;
    if (this.radioIn >= 0) { this.radioIn -= dt; if (this.radioIn < 0) { this.state = 'fight'; this.lx = H.intel ? H.intel.x : P.x; this.lz = H.intel ? H.intel.z : P.z; this.lostT = 0; return; } }      // (told over the radio where you are)
    // A colleague lying on the floor, in view: go to him.
    if (!this.found) for (const b of H.bodies) { if (b.found || Math.hypot(b.x - w.x, b.z - w.z) > 20) continue; if (this.looksAt(b.x, b.y + 0.3, b.z, 1.3)) { this.found = b; this.goal = { x: b.x, z: b.z }; this.hurry = true; this.lookT = 0; break; } }
    if (!this.goal) {
      const I = H.intel;
      if (I && !I.checked && I.age < 40) { I.checked = true; const a = Math.random() * 6.283, r = Math.random() * 2.5; this.goal = { x: I.x + Math.cos(a) * r, z: I.z + Math.sin(a) * r }; }
      else if (H.nav && H.nav.somewhere(w.x, w.z, 7, Math.random, _gl)) this.goal = { x: _gl.x, z: _gl.z };
      else this.goal = { x: w.x, z: w.z };
    }
    const gd = Math.hypot(this.goal.x - w.x, this.goal.z - w.z);
    this.glimpseT = Math.max(0, (this.glimpseT || 0) - dt); const glimpse = this.glimpseT > 0;
    if (glimpse) { /* something caught his eye: he stops, and the gun goes to it */ }
    else if (this.lookT > 0) { this.lookT -= dt; w.h += dt * 0.5 * this.strafe; if (this.lookT <= 0) { this.goal = null; this.hurry = false; } }
    else if (gd < 1.1) {
      this.lookT = 1.8 + Math.random() * 2.2;
      if (this.found && !this.found.found) { H.bodyFound(this.found, this); }
      this.found = null;
    }
    else { this.walkTo(this.goal.x, this.goal.z, this.hurry ? 0.5 : 0.42, _mv); mx = _mv.x; mz = _mv.z; }        // (a walk: about 1.5 m/s, 2 when they are in a hurry)
    // The gun: up at the shoulder, pointing where he looks, swept from side to side (wider when he stops to look).
    this.sweepT += dt; const wide = this.lookT > 0; let sweep = Math.sin(this.sweepT * (wide ? 0.9 : 1.35) + this.i) * (wide ? 0.95 : 0.62);
    if (glimpse) { const to = wrapAngle(Math.atan2(this.gx - w.x, this.gz - w.z) - w.h); if (Math.abs(to) > 0.9) w.h += clamp(to, -1, 1) * dt * 4; sweep = damp(W.twist, clamp(to, -0.9, 0.9), 8, dt); this.sweepT -= dt; }
    W.draw = damp(W.draw, 1, 6, dt); W.aimK = damp(W.aimK, 0.85, 5, dt); W.recoil = Math.max(0, W.recoil - dt * 7); W.radio = damp(W.radio, 0, 9, dt);
    W.twist = sweep; W.pitch = damp(W.pitch, -0.08, 4, dt); w.faceYaw = null; w.look = 0; w.hands = 0; this.gun.visible = W.draw > 0.35;
    // Noticing you.
    const looks = this.looksAt(P.x, P.y + 1.3 - P.crouch * 0.45, P.z, 0.95, w.h + sweep * W.aimK) || d < 1.4;
    if (looks && d < 30) {
      this.notice += dt * (d < 4 ? 4.5 : d < 10 ? 2.2 : 1.1) * (P.crouching ? 0.6 : 1) * (H.holding ? 1.6 : 1);
      if (this.notice > 0.2) { this.glimpseT = 1.4; this.gx = P.x; this.gz = P.z; }                            // (a glimpse: he stops and turns his gun to it)
      if (this.notice >= 1) { this.state = 'fight'; this.lx = P.x; this.lz = P.z; this.lostT = 0; this.notice = 0; H.contact(this); return; }
    } else this.notice = Math.max(0, this.notice - dt * (glimpse ? 0.25 : 0.6));
    H.suspect = Math.max(H.suspect, this.notice);
    if (glimpse) { mx = 0; mz = 0; }
    w.update(dt, { mx: -mx, my: mz, sprint: false, jump: false, crouch: false }, 0, null);
  }
  // Is a point in front of him (within `cone` radians of the way he faces, or of `dir`) and in clear view?
  looksAt(x, y, z, cone, dir = null) {
    const w = this.walker, dx = x - w.x, dz = z - w.z, d = Math.hypot(dx, dz) || 0.01;
    if (Math.abs(wrapAngle(Math.atan2(dx, dz) - (dir ?? w.h))) > cone && d > 1.2) return false;
    const ey = w.y + 1.55, r = this.H.env.interior.trace(w.x, ey, w.z, dx / d, (y - ey) / d, dz / d, d);
    return r.t >= d - 0.35;
  }
  // Held in front of you as a hostage: put where you have them (pulled there over the grab), hands up, walking as you walk.
  led(dt, ctx) {
    const w = this.walker, P = ctx.P, Hd = this.H.hold; if (!Hd || Hd.a !== this) { this.state = 'cower'; w.captive = 0; return; }
    const k = Hd.k, e = k * k * (3 - 2 * k), fx = Math.sin(P.h), fz = Math.cos(P.h), tx = P.x + fx * HOLD_AT, tz = P.z + fz * HOLD_AT;
    w.hands = damp(w.hands, 0, 8, dt); w.captive = damp(w.captive, 1, 6, dt); w.faceYaw = null;
    w.follow(lerp(Hd.x0, tx, e), lerp(Hd.z0, tz, e), Hd.h0 + wrapAngle(P.h - Hd.h0) * e, dt);
  }
  shoot(ctx, P, d, tY, care = 1) {
    const g = this.gun, W = this.W, H = this.H, fx = ctx.fx;
    g.updateMatrixWorld(true); _v.copy(g.userData.muzzle).applyMatrix4(g.matrixWorld); const mx = _v.x, my = _v.y, mz = _v.z;
    let p = 0.58 - d / 40 - (P.rolling ? 0.25 : P.crouching ? 0.12 : 0) - Math.min(0.2, (P.speed || 0) * 0.04); p = clamp(p, 0.08, 0.6) * (this.t < 1.5 ? 0.5 : 1) * H.type.aim * care;          // (care: with a hostage in front of you, they aim to miss them)
    const hit = Math.random() < p; let ex = P.x, ey = tY, ez = P.z;
    if (!hit) { const k = 0.6 + Math.random() * 1.0, a = Math.random() * 6.283; ex += Math.cos(a) * k; ez += Math.sin(a) * k; ey += (Math.random() - 0.5) * 1.0; }
    const L = Math.hypot(ex - mx, ey - my, ez - mz) || 1, tr = H.env.interior.trace(mx, my, mz, (ex - mx) / L, (ey - my) / L, (ez - mz) / L, L + 4), bt = Math.min(hit ? L : L + 4, tr.t);          // (a wall, a counter or a shut door in the way stops it: no harm through it)
    const bx = mx + (ex - mx) / L * bt, by = my + (ey - my) / L * bt, bz = mz + (ez - mz) / L * bt;
    fx.tracer(mx, my, mz, bx, by, bz, 0.035, 0.07); fx.flash(mx, my, mz, 0.16, 0.05, 3.5); W.recoil = Math.min(1.2, W.recoil + 0.45);
    for (let i = 0; i < 2; i++) fx.spark(bx, by, bz, (Math.random() - 0.5) * 6, Math.random() * 4, (Math.random() - 0.5) * 6, 0.3);
    ctx.audio.copShot && ctx.audio.copShot(1, mx, my, mz); H.env.shake && H.env.shake(0.04);
    if (hit && tr.t >= L - 0.4) H.env.hurt(H.type.dmg);
  }
  dispose() {
    const w = this.walker, sc = this.H.env.scene; w.show(false); sc.remove(w.mesh); sc.remove(w.blob); if (this.gun) { sc.remove(this.gun); }
    if (w.person) for (const k in w.person.mats) { const m = w.person.mats[k]; for (const t of [m.map, m.normalMap, m.roughnessMap]) t && t.dispose(); }
  }
}

export class Heist {
  // env: { scene, interior, walker, arsenal, melee, audio, hud, fx, police, toast(text, secs), startWanted(), hurt(dmg), shake(v), cash }
  constructor(env) { this.env = env; this.active = false; this.actors = []; this.loot = 0; this.task = null; this.room = null; this.type = null; this.alarm = false; }
  get prompt() { return this._prompt || ''; }
  toast(t, s = 1.4) { this.env.toast && this.env.toast(t, s); }
  pressDelay() { const t = this.type; return t.press[0] + Math.random() * (t.press[1] - t.press[0]); }
  begin(venue, type) {
    this.end(); const I = this.env.interior, R = this.room = I.room; this.venue = venue; this.type = type; this.seed = (venue.seed ?? 1) >>> 0;
    this.active = true; this.loot = 0; this.task = null; this.alarm = false; this.alarmT = 0; this.dispatched = false; this.dispatchT = -1; this.suspect = 0; this.disabledT = 0; this.keycard = false; this.violenceT = 0; this.heardT = 0; this.doneItems = 0; this.value = 0;
    this.camSeen = 0; this.pulse = 0; this.lastBeep = 0; this.stats = { taken: 0, kills: 0 };
    this.shoutT = 0; this.shoutCD = 0; this.runners = 0; this.escapedN = 0; this.kg = 0; this.drill = null; this.copT = 0; this.copsIn = 0; this.copWave = 0; this.left = 0;
    this.hold = null; this.holdK = 0; this.provokedT = 0; this.holdToldT = 0; this.waitTold = false; this.intel = null; this.bodies = []; this.backupN = 0; this.contactT = 0; this.heardTold = 0;
    this.nav = new Nav(R);
    this.actors = R.spots.map((s, i) => new Actor(this, s, i));
    for (const it of R.items) { it.hit = (dmg, info) => { if (it.type === 'case' && it.state === 'ready') this.smash(it); }; it.alive = false; it.kind = 'case'; if (it.type === 'case') it.alive = true; }
  }
  end() {
    if (this.drill) { this.env.scene.remove(this.drill.obj); this.drill = null; }
    this.hold = null; this.holdK = 0; if (this.env.walker) { this.env.walker.captor = 0; this.env.walker.hold = false; } this.nav = null;
    for (const a of this.actors) a.dispose(); this.actors.length = 0; this.active = false; this.task = null; this._prompt = ''; this.room = null;
    if (this.env.interior.room) for (const L of this.env.interior.lights) L.color.set(0xfff1d8);
  }
  // Melee targets: the people (and the glass cases): see melee.js.
  targets() { if (!this.active) return null; const out = []; for (const a of this.actors) if (a.alive && !a.remove && a.state !== 'held') out.push(a); for (const it of this.room.items) if (it.type === 'case' && it.state === 'ready') out.push(it); return out; }
  // A ray against the people and the cases: the nearest one in front of it.
  rayActors(ox, oy, oz, dx, dy, dz, maxT) {
    if (!this.active) return null; let best = maxT, ref = null; const hl = Math.hypot(dx, dz);
    for (const a of this.actors) {
      if (!a.alive || a.remove || a.state === 'held') continue; const ex = a.x - ox, ez = a.z - oz, s = (ex * dx + ez * dz) / (hl || 1); if (hl < 1e-6 || s < 0) continue; const d2 = ex * ex + ez * ez - s * s, r = 0.42; if (d2 > r * r) continue;          // (your own hostage: your shots go past them)
      const t = (s - Math.sqrt(r * r - d2)) / hl, y = oy + dy * t, top = a.walker.crouch > 0.5 ? 1.25 : 1.85; if (t >= 0 && t < best && y > a.y - 0.1 && y < a.y + top) { best = t; ref = a; }
    }
    for (const it of this.room.items) {
      if (it.type !== 'case' || it.state !== 'ready') continue; const x0 = it.x - it.sx, x1 = it.x + it.sx, z0 = it.z - it.sz, z1 = it.z + it.sz, y0 = this.room.oy + 0.9, y1 = this.room.oy + it.h;
      let tmin = 0, tmax = best; const o = [ox, oy, oz], d = [dx, dy, dz], lo = [x0, y0, z0], hi = [x1, y1, z1]; let ok = true;
      for (let i = 0; i < 3 && ok; i++) { if (Math.abs(d[i]) < 1e-9) { if (o[i] < lo[i] || o[i] > hi[i]) ok = false; continue; } let a1 = (lo[i] - o[i]) / d[i], a2 = (hi[i] - o[i]) / d[i]; if (a1 > a2) [a1, a2] = [a2, a1]; tmin = Math.max(tmin, a1); tmax = Math.min(tmax, a2); if (tmin > tmax) ok = false; }
      if (ok && tmin < best) { best = tmin; ref = it; }
    }
    return ref ? { t: best, ref } : null;
  }
  // ---- The people on the floor ---------------------------------------------------------------------------------------------------------------------
  // How fast a hostage's nerve comes back (per second; 1 is a run for the door): about 20 s left alone, slower close to you, none with the gun on them,
  // quicker in the bigger places and once the alarm is going.
  nerveRate(a, d, ctx) {
    if (ctx.aimedAt(a)) return -0.25;
    const near = d < 4 ? 0.25 : d < 9 ? 0.7 : d < 16 ? 1.1 : 1.5;
    return near * (1 + 0.08 * (this.type.tier || 1)) * (this.alarm ? 1.25 : 1) / 20;
  }
  // Somebody got out of the door: the police are told now, not when the alarm would have told them.
  escaped(a) {
    this.escapedN++; this.toast(a.role === 'customer' ? 'SOMEONE GOT OUT: THE POLICE ARE ON THEIR WAY' : 'THEY GOT OUT: THE POLICE ARE ON THEIR WAY', 2);
    const soon = Math.max(2, (this.type.delay || 6) * 0.5);
    if (!this.alarm) this.alarmNow('A HOSTAGE GOT OUT', soon); else if (!this.dispatched && this.dispatchT > soon) this.dispatchT = soon;
  }
  // "Everybody down!" Everyone near enough to hear goes to the floor (most of those running for it too), and staff keep their hands up longer. The
  // guards hear it as well. (A hook for a voice line: env.say('shout').)
  shout() {
    if (!this.active) return false; if (this.shoutCD > 0) return true;
    const P = this.env.walker, R = this.room; let n = 0; this.shoutCD = 2.2; this.shoutT = 3;
    for (const a of this.actors) {
      if (!a.alive || a.remove || a.armed || a.cop) continue; const d = Math.hypot(a.x - P.x, a.z - P.z); if (d > 18) continue;
      if (a.role === 'customer') {
        if (a.state === 'flee') { if (Math.hypot(R.exit.x - a.x, R.exit.z - a.z) > 2.4 && Math.random() < 0.85) { a.state = 'cower'; a.nerve = 0; n++; } }
        else { a.state = 'cower'; a.nerve = Math.min(a.nerve, 0.05); a.t = 0; n++; }
      } else {
        if (a.state === 'idle') a.react(); if (a.pressT != null && a.press0) a.pressT = Math.min(a.press0, a.pressT + a.press0 * 0.5); n++;
      }
    }
    this.heardT = Math.max(this.heardT, 1.5);
    this.toast(n ? 'EVERYBODY DOWN!' : 'NOBODY HEARD YOU', 1.1); this.env.say && this.env.say('shout'); this.env.shake && this.env.shake(0.05);
    return true;
  }
  get hostages() { let n = 0; for (const a of this.actors) if (a.alive && !a.remove && !a.armed && !a.cop && (a.state === 'cower' || a.state === 'hands' || a.state === 'serve')) n++; return n; }
  get crowd() { let m = 0; for (const a of this.actors) if (a.alive && !a.remove) m = Math.max(m, a.crack); return m; }
  // ---- The police come in ---------------------------------------------------------------------------------------------------------------------------
  // Twelve seconds after they arrive outside, then every fifteen: two at a time through the front door (more in the bigger places), armed.
  spawnCops(n) {
    const R = this.room, P = this.env.walker;
    for (let k = 0; k < n; k++) {
      const spot = { role: 'cop', armed: true, x: R.exit.x + (k % 2 ? 0.9 : -0.9), z: R.exit.z + 1.4 + k * 0.6, face: Math.atan2(P.x - R.exit.x, P.z - R.exit.z) };
      const a = new Actor(this, spot, 100 + this.copsIn); a.t = 0; this.actors.push(a); this.copsIn++;
      // They come in looking, not knowing where you are: to where the alarm or the shots were (roughly), unless someone has you in sight already,
      // in which case the radio has told them.
      if (this.contactT > 0 && this.intel) { a.state = 'fight'; a.lx = this.intel.x; a.lz = this.intel.z; } else { a.state = 'search'; a.hurry = true; if (this.intel) { const r = 2 + Math.random() * 3, an = Math.random() * 6.283; a.goal = { x: this.intel.x + Math.cos(an) * r, z: this.intel.z + Math.sin(an) * r }; } }
    }
    this.toast(this.copWave++ ? 'MORE POLICE COMING IN' : 'THE POLICE ARE COMING IN: THEY DO NOT KNOW WHERE YOU ARE', 2.2); this.env.audio.clang && this.env.audio.clang(4);
  }
  // ---- The police looking for you ------------------------------------------------------------------------------------------------------------------
  // Where they think you are (intel: { x, z, age, checked }): set when the alarm goes (where you were), when a shot is heard (near enough), and
  // exactly when one of them sees you.
  tell(x, z, sure = false) { this.intel = { x, z, age: 0, checked: false, sure }; }
  // One of them has seen you: he radios it (a moment with his hand at his shoulder, not firing), the others come to where you are, and backup is called
  // (another wave sooner, and more of them in all). hurt: he was shot (no time for a call: the others heard it).
  contact(a, hurt = false) {
    const P = this.env.walker; this.tell(P.x, P.z, true); const fresh = this.contactT <= 0; this.contactT = 8;
    if (!hurt && a.W && fresh) a.radioT = 1.3;
    for (const c of this.actors) if (c.cop && c.alive && !c.remove && c !== a && c.state === 'search' && c.radioIn < 0) c.radioIn = 0.7 + Math.random() * 0.9;
    if (fresh) this.callBackup(hurt ? 'POLICE: SHOTS FIRED, BACKUP CALLED' : 'THE POLICE HAVE SEEN YOU: BACKUP CALLED');
  }
  sighted(a) { const P = this.env.walker; this.contactT = 8; if (this.intel) { this.intel.x = P.x; this.intel.z = P.z; this.intel.age = 0; } else this.tell(P.x, P.z, true); }
  callBackup(msg) {
    this.toast(msg, 2.2); this.backupN++; this.env.audio.beep && (this.env.audio.beep(1700, 0.04, 0.12), setTimeout(() => this.env.audio.beep(1300, 0.05, 0.12), 80));
    if (this.dispatched) { const at = 12 + this.copWave * 15; this.copT = Math.max(this.copT, at - 4); }          // (the next lot through the door in four seconds)
  }
  // An officer is down. Anyone who saw it happen comes to him; if nobody did, nobody knows, until one of them finds him or he does not answer his radio.
  copDown(a) {
    this.stats.kills++; const P = this.env.walker, b = { x: a.x, y: a.y, z: a.z, found: false, t: 0, a }; this.bodies.push(b);
    let seen = false;
    for (const c of this.actors) {
      if (!c.cop || !c.alive || c.remove || c === a) continue;
      if (Math.hypot(c.x - a.x, c.z - a.z) < 24 && c.looksAt(a.x, a.y + 1.0, a.z, 1.4)) { seen = true; if (c.state === 'search') { c.found = b; c.goal = { x: a.x, z: a.z }; c.hurry = true; c.lookT = 0; } }
      if (c.state === 'search' && c.looksAt(P.x, P.y + 1.3, P.z, 1.4) && Math.hypot(c.x - P.x, c.z - P.z) < 26) c.notice = Math.max(c.notice, 0.75);
    }
    this.toast(seen ? 'OFFICER DOWN: THEY SAW IT' : 'OFFICER DOWN: NOBODY SAW IT', 1.6);
  }
  // A body found (or a colleague not answering): the alarm on the radio, everyone to where he lies, and backup.
  bodyFound(b, by) {
    if (b.found) return; b.found = true; this.tell(b.x, b.z);
    for (const c of this.actors) if (c.cop && c.alive && !c.remove && c !== by && c.state === 'search') { const r = 1.5 + Math.random() * 3, an = Math.random() * 6.283; c.goal = { x: b.x + Math.cos(an) * r, z: b.z + Math.sin(an) * r }; c.hurry = true; c.lookT = 0; }
    if (by && by.W) by.radioT = 0;
    this.callBackup(by ? 'THEY FOUND THE BODY: BACKUP CALLED' : 'AN OFFICER IS NOT ANSWERING: THEY ARE COMING TO LOOK');
  }
  // A shot: who hears it depends on the gun (the silenced pistol only close by, anything else the whole building). They do not know where you are
  // from it, only about where: they come and look.
  noise(key) {
    const P = this.env.walker, quiet = key === 'pistol' || key === 'knife', far = quiet ? 9 : 80; let n = 0;
    for (const c of this.actors) {
      if (!c.cop || !c.alive || c.remove || c.state !== 'search') continue; const d = Math.hypot(c.x - P.x, c.z - P.z); if (d > far) continue;
      const err = Math.min(5, d * 0.12), an = Math.random() * 6.283; c.goal = { x: P.x + Math.cos(an) * err, z: P.z + Math.sin(an) * err }; c.hurry = true; c.lookT = 0; n++;
      if (d < 6) c.notice = Math.max(c.notice, 0.6);
    }
    if (n && this.heardTold <= 0) { this.heardTold = 6; this.toast('THE POLICE HEARD THAT: THEY ARE COMING TO LOOK', 1.6); }
  }
  // ---- A hostage -----------------------------------------------------------------------------------------------------------------------------------------
  // With a weapon out, next to someone who is not fighting you: take them, and hold them in front of you. While you have them the police do not shoot
  // (unless you shoot at them, and then they are careful), keep back, and wait outside: no more of them come in. You go slowly. Let them go with the
  // use button (they run for it); if they are shot, they are gone.
  get holding() { return !!(this.hold && this.hold.a.alive); }
  canHold(a) { return a.alive && !a.remove && !a.armed && !a.cop && a.state !== 'flee' && a.state !== 'down' && a.state !== 'held'; }
  grab(a) {
    const P = this.env.walker;
    if (a.state === 'serve' && this.task && this.task.actor === a) this.task = null;
    this.hold = { a, k: 0, x0: a.x, z0: a.z, h0: a.walker.h }; a.state = 'held'; a.nerve = 0; a.pressT = null; a.walker.crouching = false;
    P.hold = true; this.toast('YOU HAVE A HOSTAGE: THE POLICE WILL NOT SHOOT', 2.2); this.env.say && this.env.say('hostage');
    this.violence(); if (!this.alarm) this.alarmNow('A HOSTAGE TAKEN', this.type.delay);
  }
  release() {
    const H = this.hold; if (!H) return; this.hold = null; const a = H.a; a.walker.captive = 0;
    if (a.alive) { if (a.role === 'customer' || Math.random() < 0.5) a.run(); else { a.state = 'cower'; a.t = 0; } }
    this.env.walker.hold = false; this.toast('YOU LET THEM GO', 1.2);
  }
  lostHostage() { if (!this.hold) return; this.hold = null; this.env.walker.hold = false; this.toast('YOUR HOSTAGE IS DOWN', 1.6); }
  // ---- Events ------------------------------------------------------------------------------------------------------------------------------------
  violence(who) { this.violenceT = 8; this.heardT = Math.max(this.heardT, 3); }
  gunshot(key) { this.heardT = 5; this.violenceT = 8; if (this.holding) this.provokedT = 4; this.noise(key); }
  alarmNow(reason, delay = 0) {
    if (this.alarm && this.dispatched) return;
    if (!this.alarm) { this.alarm = true; this.alarmT = 0; this.toast('ALARM: ' + reason, 2.4); const P = this.env.walker; if (P) this.tell(P.x, P.z); }
    if (this.dispatchT < 0) this.dispatchT = Math.max(0, delay);
  }
  smash(it) {
    if (it.state !== 'ready') return; it.state = 'open'; it.label = it.grab || 'GRAB THE JEWELS'; it.dur = 0; it.alive = false;
    if (it.glass) it.glass.visible = false; this.env.audio.clang && this.env.audio.clang(6); this.env.audio.beep && this.env.audio.beep(2400, 0.05, 0.2);
    for (let k = 0; k < 8; k++) this.env.fx.spark(it.x + (Math.random() - 0.5) * it.sx, this.room.oy + 1.2, it.z + (Math.random() - 0.5) * it.sz, (Math.random() - 0.5) * 4, 1 + Math.random() * 2, (Math.random() - 0.5) * 4, 0.7);
    this.violence(); if (this.disabledT <= 0) this.alarmNow('GLASS BROKEN', this.type.delay);
  }
  // ---- The things to do --------------------------------------------------------------------------------------------------------------------------------
  // Which thing is the player at (within its reach and not behind a wall)? And what stops it being done?
  nearest() {
    const P = this.env.walker, R = this.room; let best = null, bd = 1e9;
    for (const it of R.items) {
      if (it.state === 'done' || it.state === 'taken') continue; const d = Math.hypot(it.x - P.x, it.z - P.z); if (!(d < it.r && d < bd && Math.abs(P.y - (R.oy)) < 3)) continue;
      if (it.state === 'drilling') { const D = this.drill; if (D && D.it === it && D.jammed) { bd = d; best = { id: 'fixdrill', type: 'fixdrill', label: 'FREE THE DRILL', dur: 1.3, r: it.r, x: it.x, z: it.z, y: it.y, state: 'ready', vault: it }; } continue; }
      bd = d; best = it;
    }
    // A shop that sells things (the jeweller, the clothing store): at the counter, while nobody is being robbed (no alarm, no violence, no gun out) and
    // someone is there to serve you, the use button opens what is for sale (life.js): that comes first (robbing the till starts with a gun out).
    const SELLS = { jeweller: 'jewellery', clothes: 'clothes', guns: 'guns' }[this.type && this.type.kind];
    if (SELLS && !this.alarm && !(this.violenceT > 0) && !(this.env.arsenal && this.env.arsenal.drawn)) for (const a of this.actors) {
      if (!a.alive || a.remove || a.state !== 'idle' || !/clerk|owner/.test(a.role)) continue; const d = Math.hypot(a.x - P.x, a.z - P.z);
      if (d < 3.2) { bd = 0; best = { id: 'buy', type: 'buy', x: a.x, z: a.z, r: 3, label: SELLS === 'jewellery' ? 'BUY JEWELLERY' : SELLS === 'guns' ? 'BUY GUNS AND MORE' : 'BUY CLOTHES', shop: SELLS }; }
    }
    // Someone to take as a hostage (a weapon in hand, right beside them), or the one you have, to let go.
    if (this.hold) { bd = 0; best = { id: 'release', type: 'release', label: 'LET THE HOSTAGE GO', x: P.x, z: P.z, r: 9 }; return best; }
    const ars = this.env.arsenal, armed = ars && ars.cur >= 0 && ars.draw > 0.6 && !(ars.key === 'launcher');
    if (armed) for (const a of this.actors) { if (!this.canHold(a)) continue; const d = Math.hypot(a.x - P.x, a.z - P.z); if (d < 1.7 && d < bd + 0.6) { bd = d; best = { id: 'grab', type: 'grab', label: 'TAKE A HOSTAGE', x: a.x, z: a.z, r: 1.7, actor: a }; } }
    // The manager (when he has his hands up): his key card.
    if (!this.keycard) for (const a of this.actors) if (a.role === 'manager' && a.alive && a.state === 'hands') { const d = Math.hypot(a.x - P.x, a.z - P.z); if (d < 1.9) { bd = d; best = { id: 'keycard', type: 'keycard', label: 'TAKE THE KEY CARD', dur: 1.2, r: 1.9, x: a.x, z: a.z, y: R.oy + 1, state: 'ready', actor: a }; } }
    return best;
  }
  blocker(it) {                                                                                                // why not yet?
    const P = this.env.walker;
    if (it.type === 'buy') return null;
    if (it.staff || it.type === 'keycard') { for (const a of this.actors) if (a.alive && !a.remove && (a.role === 'clerk' || a.role === 'teller' || a.role === 'owner') && (a.state === 'idle') && Math.hypot(a.x - it.x, a.z - it.z) < 6) return 'THE ' + a.role.toUpperCase() + ' IS WATCHING: THREATEN OR KNOCK THEM OUT'; }
    if (it.type === 'case' && it.state === 'ready') return null;
    if (it.type === 'stack' && it.locked) return 'THE VAULT IS SHUT';
    if (it.type === 'art' && it.laser && this.disabledT <= 0) { if (this.insideLasers(it)) return null; }
    return null;
  }
  insideLasers(it) { return true; }
  use() {
    if (!this.active) return false; const P = this.env.walker, R = this.room;
    if (this.dialing) { this.setNumber(); return true; }
    if (Math.hypot(R.exit.x - P.x, R.exit.z - P.z) < 1.7) return 'exit';
    if (this.task) { if (this.task.kind === 'serve' && this.task.actor.state === 'serve') this.task.actor.state = 'hands'; this.task = null; return true; }
    const it = this.nearest(); if (!it) return false;
    if (it.type === 'grab') { this.grab(it.actor); return true; }
    if (it.type === 'release') { this.release(); return true; }
    if (it.type === 'buy') { this.env.shop && this.env.shop(it.shop); return true; }
    const why = this.blocker(it); if (why) { this.toast(why, 1.6); return true; }
    if (it.type === 'case') { if (it.state === 'ready') this.smash(it); this.finish(it); return true; }          // (one press: smash and grab)
    if (this.kg >= BAG_KG - 0.05 && it.value > 0) { this.toast('THE BAG IS FULL (' + BAG_KG + ' KG)', 1.6); return true; }
    if (it.type === 'safe') { this.startDial(it); return true; }
    if (it.type === 'vault' && !this.keycard) { this.placeDrill(it); return true; }
    // A till or a drawer with somebody behind it, hands up: they empty it for you, while the gun stays on them.
    if (it.staff) { const a = this.server(it); if (a) { a.state = 'serve'; a.serveAt = { x: it.x, z: it.z }; this.task = { it, kind: 'serve', actor: a, t: 0, dur: it.dur * 0.8, hold: false }; this.toast('EMPTY IT. NOW.', 1); return true; } }
    const dur = it.type === 'vault' ? 3 : it.dur;
    this.task = { it, t: 0, dur }; if (it.type === 'vault') this.env.audio.clang && this.env.audio.clang(3);
    return true;
  }
  server(it) { let best = null, bd = 6; for (const a of this.actors) { if (!a.alive || a.remove || a.armed || a.cop || a.role === 'customer' || a.state !== 'hands') continue; const d = Math.hypot(a.x - it.x, a.z - it.z); if (d < bd) { bd = d; best = a; } } return best; }
  // ---- The safe's dial ---------------------------------------------------------------------------------------------------------------------------
  get dialing() { return !!(this.task && this.task.kind === 'dial'); }
  startDial(it) {
    const r = () => (Math.random() * 100) | 0, a = r(); let b = r(), c = r(); if (Math.abs(b - a) < 12) b = (b + 40) % 100; if (Math.abs(c - b) < 12) c = (c + 40) % 100;
    this.task = { it, kind: 'dial', combo: [a, b, c], idx: 0, pos: (a + 50) % 100, set: [], held: 0, dir: 0, lastN: -1, wrong: 0, feel: 0, t: 0, dur: 1 };
    this.env.audio.clang && this.env.audio.clang(2);
    if (!this.dialTip) { this.dialTip = 1; this.toast('TURN THE DIAL: LISTEN FOR THE HEAVY CLICK, THEN SET IT', 2.6); }
  }
  dialOn(T) { const c = T.combo[T.idx], d = Math.abs(((T.pos - c) % 100 + 150) % 100 - 50); return d <= 1.25; }
  // Turned by the left and right keys or the stick (a tap moves it a number or two; held, it speeds up); forward or back walks away from it.
  turn(mx, my, dt) {
    const T = this.task; if (!T || T.kind !== 'dial') return;
    T.feel = Math.max(0, T.feel - dt * 3);
    if (Math.abs(my) > 0.6) { this.task = null; return; }
    if (Math.abs(mx) < 0.08) { T.held = 0; return; }
    const s = Math.sign(mx); T.held = s === T.dir ? T.held + dt : 0; T.dir = s;
    const speed = Math.abs(mx) < 0.95 ? Math.abs(mx) * 20 : 2.5 + Math.min(1, T.held / 1.1) ** 2 * 24;
    T.pos = ((T.pos + s * speed * dt) % 100 + 100) % 100;
    const n = Math.round(T.pos) % 100, A = this.env.audio;
    if (n !== T.lastN) { T.lastN = n; const on = this.dialOn(T); if (on) T.feel = 1; A.beep && A.beep(on ? 420 : 3000 + Math.random() * 300, on ? 0.06 : 0.012, on ? 0.4 : 0.05); }
  }
  setNumber() {
    const T = this.task, A = this.env.audio;
    if (this.dialOn(T)) {
      T.set.push(T.combo[T.idx]); T.idx++; A.clang && A.clang(2.5);
      if (T.idx >= 3) { this.toast('THE SAFE IS OPEN', 1.2); this.finish(T.it); } else this.toast('NUMBER ' + T.idx + ' OF 3', 0.8);
    } else {
      T.wrong++; T.pos = (T.pos + 25 + Math.random() * 50) % 100; A.beep && A.beep(140, 0.25, 0.3);
      if (T.wrong >= 4 && this.disabledT <= 0) { this.alarmNow('THE SAFE\'S ALARM', this.type.delay); this.toast('TOO MANY WRONG NUMBERS: THE SAFE\'S ALARM', 1.8); T.wrong = 0; }
      else this.toast('WRONG NUMBER: THE DIAL SLIPS', 1);
    }
  }
  // ---- The vault drill -------------------------------------------------------------------------------------------------------------------------
  placeDrill(it) {
    const D0 = this.drill; if (D0 && D0.it.state === 'drilling') { this.toast('THE DRILL IS ON ANOTHER VAULT', 1.6); return; }
    if (D0) this.env.scene.remove(D0.obj);
    it.state = 'drilling'; const obj = drillMesh(), dr = it.door;
    if (dr) obj.position.set(dr.x, dr.y, dr.z - dr.out * 0.14), obj.rotation.y = dr.out > 0 ? 0 : Math.PI; else obj.position.set(it.x, this.room.oy + 1.1, it.z);
    this.env.scene.add(obj);
    this.drill = { it, t: 0, dur: it.dur + 4, jamAt: 6 + Math.random() * 5, jammed: false, obj, beepT: 0 };
    if (this.disabledT <= 0) this.alarmNow('DRILLING', this.type.delay);
    this.toast(this.drillTip ? 'THE DRILL IS ON' : 'THE DRILL IS ON: 30 S. IT WILL JAM: COME BACK AND FREE IT', 2.4); this.drillTip = 1;
    this.env.audio.clang && this.env.audio.clang(3);
  }
  updateDrill(dt, P) {
    const D = this.drill; if (!D) return;
    if (D.it.state !== 'drilling') { if (!D.removed) { D.removed = true; this.env.scene.remove(D.obj); } return; }
    const A = this.env.audio, near = Math.hypot(D.it.x - P.x, D.it.z - P.z) < 14, bit = D.obj.userData.bit;
    D.beepT -= dt;
    if (D.jammed) { if (D.beepT <= 0) { D.beepT = 0.4; D.hi = !D.hi; if (near) A.beep && A.beep(D.hi ? 1650 : 1240, 0.12, 0.18); } return; }
    D.t += dt; if (bit) bit.rotation.z += dt * 40;
    if (D.beepT <= 0) { D.beepT = 0.25; if (near) A.beep && A.beep(170 + Math.random() * 60, 0.05, 0.12); if (Math.random() < 0.5) { const p = D.obj.position; this.env.fx.spark(p.x, p.y, p.z + (D.it.door ? D.it.door.out * 0.3 : 0), (Math.random() - 0.5) * 3, Math.random() * 2, (Math.random() - 0.5) * 3, 0.4); } }
    if (D.t >= D.jamAt && D.t < D.dur - 2) { D.jammed = true; D.jamAt = D.t + 7 + Math.random() * 6; this.toast('THE DRILL HAS JAMMED', 1.6); A.clang && A.clang(2); }
    if (D.t >= D.dur) { this.finish(D.it); this.env.scene.remove(D.obj); D.removed = true; }
  }
  get drillK() { const D = this.drill; return D && D.it.state === 'drilling' ? clamp(D.t / D.dur, 0, 1) : -1; }
  finish(it) {
    if (this.task && this.task.kind === 'serve' && this.task.actor.state === 'serve') this.task.actor.state = 'hands';
    this.task = null;
    switch (it.type) {
      case 'fixdrill': { const D = this.drill; if (D) { D.jammed = false; this.toast('THE DRILL IS GOING AGAIN', 1); this.env.audio.clang && this.env.audio.clang(3); } break; }
      case 'till': case 'drawer': case 'safe': case 'stack': this.take(it); break;
      case 'case': if (this.take(it) && it.state === 'taken' && it.gems) it.gems.visible = false; break;
      case 'art': if (this.take(it) && it.loud && this.disabledT <= 0) this.alarmNow('PRESSURE PLATE', this.type.delay); break;
      case 'vault': { this.openVault(it); if (it.obj) it.obj.visible = false; this.toast('THE VAULT IS OPEN', 1.6); this.env.audio.clang && this.env.audio.clang(8); break; }
      case 'panel': { it.state = 'done'; this.disabledT = 55; for (const l of this.room.lasers) l.on = false; this.toast('SECURITY OFF FOR 55 SECONDS', 2.2); break; }
      case 'keycard': { this.keycard = true; this.toast('KEY CARD: THE VAULT WILL OPEN FASTER', 2); break; }
    }
  }
  // Into the bag, if it fits: cash and gold can be taken in part (the rest left behind), a painting or a bronze only whole.
  take(it) {
    const kg = kgOf(it), room = BAG_KG - this.kg; let k = 1;
    if (kg > room + 1e-6) {
      if (!divisible(it) || room < 0.3) { this.toast(room < 0.3 ? 'THE BAG IS FULL (' + BAG_KG + ' KG)' : 'TOO HEAVY: ' + Math.round(kg) + ' KG, ' + Math.round(room) + ' KG LEFT IN THE BAG', 1.8); return false; }
      k = room / kg;
    }
    const v = Math.round(it.value * k); this.loot += v; this.value += v; this.kg = Math.min(BAG_KG, this.kg + kg * k); this.stats.taken++;
    if (k < 1) { it.value -= v; this.left += it.value; this.toast('+ $' + v.toLocaleString('en-US') + ': THE BAG IS FULL, $' + it.value.toLocaleString('en-US') + ' LEFT', 2); }
    else { it.state = 'taken'; if (it.obj) it.obj.visible = false; if (it.gems) it.gems.visible = false; this.toast('+ $' + v.toLocaleString('en-US'), 1.2); }
    this.env.audio.beep && (this.env.audio.beep(1400, 0.05, 0.2), setTimeout(() => this.env.audio.beep(2100, 0.07, 0.2), 70));
    return true;
  }
  // The bag slows you: nothing at all empty, about a third off your pace when full.
  get loadK() { return (1 - 0.38 * Math.pow(clamp(this.kg / BAG_KG, 0, 1), 1.3)) * (this.hold ? 0.5 : 1); }          // (a hostage: a slow walk)
  // A vault door is open (drilled, key card, or blown off): the way in is clear and the money in that vault (only that one) can be taken.
  openVault(it) { it.state = 'done'; if (it.box) it.box.dead = true; for (const s of this.room.items) if (s.type === 'stack' && (it.vid === undefined || s.vault === it.vid)) s.locked = false; if (this.task && this.task.it === it) this.task = null; }
  // A rocket or a grenade went off in here (weapons.js): a vault door near it is blown off its hinges and falls, glass cases near it shatter, and the people
  // near it are thrown down. The alarm goes, of course. (Inside, an explosion stops at the room: nothing in the street below is touched.)
  blast(x, y, z, radius, dmg) {
    if (!this.active) return; const R = this.room; let doors = 0;
    for (const it of R.items) {
      if (it.type === 'vault' && it.state !== 'done' && it.door) {
        const d = Math.hypot(it.door.x - x, it.door.y - y, it.door.z - z); if (d > 3.6) continue;
        this.openVault(it); doors++;
        if (it.obj) it.fly = { t: 0, x0: it.obj.position.x, y0: it.obj.position.y, z0: it.obj.position.z, out: it.door.out, spin: (Math.random() - 0.5) * 0.8 };
        const fx = this.env.fx; for (let k = 0; k < 14; k++) fx.spark(it.door.x, it.door.y, it.door.z, (Math.random() - 0.5) * 9, Math.random() * 6, -it.door.out * (3 + Math.random() * 6), 0.9);
        for (let k = 0; k < 6; k++) fx.puff(it.door.x + (Math.random() - 0.5) * 2, it.door.y + Math.random(), it.door.z - it.door.out * Math.random() * 2, 0, 0.6, -it.door.out * 0.8, 0.9, 2.2, 0.32, 0.3, 3);
      } else if (it.type === 'case' && it.state === 'ready' && Math.hypot(it.x - x, it.z - z) < 4) this.smash(it);
    }
    for (const a of this.actors) { if (!a.alive || a.remove) continue; const d = Math.hypot(a.x - x, a.z - z); if (d < radius * 0.6) { const f = 1 - d / (radius * 0.6), n = d > 0.1 ? d : 1; a.hit(dmg * f, { dir: { x: (a.x - x) / n, z: (a.z - z) / n }, knock: 1 }); } }
    const P = this.env.walker, dp = Math.hypot(P.x - x, P.z - z); if (dp < radius * 0.5 && this.env.hurt) this.env.hurt(dmg * 0.1 * (1 - dp / (radius * 0.5)));
    this.violence(); this.heardT = 6;
    if (doors) { this.toast(doors > 1 ? doors + ' VAULTS BLOWN OPEN' : 'VAULT BLOWN OPEN', 1.8); this.env.audio.clang && this.env.audio.clang(10); }
    if (this.disabledT <= 0 || doors) this.alarmNow(doors ? 'VAULT DOOR BLOWN' : 'EXPLOSION', this.type.delay);
  }
  // ---- Every frame -------------------------------------------------------------------------------------------------------------------------------------
  update(dt) {
    if (!this.active) return; const { walker: P, arsenal, interior: I } = this.env, R = this.room;
    this.violenceT = Math.max(0, this.violenceT - dt); this.heardT = Math.max(0, this.heardT - dt); this.disabledT = Math.max(0, this.disabledT - dt); this.suspect = Math.max(0, this.suspect - dt * 0.5);
    this.shoutT = Math.max(0, this.shoutT - dt); this.shoutCD = Math.max(0, this.shoutCD - dt);
    this.provokedT = Math.max(0, this.provokedT - dt); this.contactT = Math.max(0, this.contactT - dt); this.heardTold = Math.max(0, this.heardTold - dt); if (this.intel) this.intel.age += dt;
    if (this.holdToldT > 0 && !this.holding) this.holdToldT = 0;
    // The hostage: the grab (0.55 s, you stand still for it), then held in front of you; kept out of the walls (if they would go into one, so do you not).
    const Hd = this.hold;
    if (Hd && !Hd.a.alive) this.lostHostage();
    else if (Hd) {
      Hd.k = Math.min(1, Hd.k + dt / 0.55); if (Hd.k >= 1) P.hold = false;
      const fx = Math.sin(P.h), fz = Math.cos(P.h), hx = P.x + fx * HOLD_AT, hz = P.z + fz * HOLD_AT; _hp.x = hx; _hp.z = hz;
      if (Hd.k >= 1 && Hd.a.walker.pushOut(_hp, 0.24)) { P.x += _hp.x - hx; P.z += _hp.z - hz; }
      if (P.down > 0.3) this.release();                                                                       // (knocked down: they get away)
    }
    this.holdK = damp(this.holdK, this.hold ? 1 : 0, this.hold ? 7 : 5, dt); P.captor = this.holdK > 0.01 ? this.holdK : 0;
    // A colleague who went down where nobody saw: after a while he does not answer his radio, and they come to look.
    for (const b of this.bodies) { if (b.found) continue; b.t += dt; if (b.t > 14 && this.actors.some(c => c.cop && c.alive && c.state === 'search')) this.bodyFound(b, null); }
    if (this.disabledT <= 0 && R.lasers.length && !R.lasers[0].on) for (const l of R.lasers) l.on = true;
    const carrying = this.loot > 0, near = it => Math.hypot(it.x - P.x, it.z - P.z) < 2.6;
    const drawn = arsenal.cur >= 0 && arsenal.draw > 0.6, aimK = arsenal.aimK;
    const suspicious = drawn || carrying || (R.items.some(it => it.laser && it.state !== 'taken' && near(it))) || (this.task && this.task.it.loud);
    const ctx = {
      P, drawn, suspicious, heard: this.heardT, violence: this.violenceT, threatNow: drawn, audio: this.env.audio, fx: this.env.fx,
      aimedAt: a => {                                                                                         // is the gun (or knife) on this one?
        if (!drawn) return false; const dx = a.x - P.x, dz = a.z - P.z, d = Math.hypot(dx, dz); if (d < 0.01) return true; const ap = arsenal.aimPoint, adx = ap.x - P.x, adz = ap.z - P.z;
        if (arsenal.hud.melee) return d < 2.4 && Math.abs(wrapAngle(Math.atan2(dx, dz) - P.h)) < 0.7;
        return d < 16 && Math.abs(wrapAngle(Math.atan2(dx, dz) - Math.atan2(adx, adz))) < 0.3 && aimK > 0.3;
      },
    };
    for (const a of this.actors) { a.update(dt, ctx); if (!this.active) return; }                          // (knocked out in here: you are carried out, and it is over)
    this.actors = this.actors.filter(a => { if (a.remove) { a.dispose(); return false; } return true; });
    // Cameras: they see only what they would call a crime, and only while the security is on.
    if (this.disabledT <= 0 && R.cams.length) {
      let seen = false;
      for (const c of R.cams) {
        const yaw = c.yaw + Math.sin(I.t * 0.45 + c.x) * c.sweep, dx = P.x - c.x, dz = P.z - c.z, d = Math.hypot(dx, dz);
        c.cur = yaw; if (d > c.range) continue; if (Math.abs(wrapAngle(Math.atan2(dx, dz) - yaw)) > c.fov) continue;
        const dy = P.y + 1.3 - c.y, r = I.trace(c.x, c.y, c.z, dx / d, dy / d, dz / d, d + 0.2); if (r.t < d - 0.4) continue;
        seen = true;
      }
      if (seen && suspicious) { this.camSeen += dt; this.suspect = Math.max(this.suspect, this.camSeen / 2.2); if (this.camSeen > 2.2) this.alarmNow('CAMERAS', this.type.delay); } else this.camSeen = Math.max(0, this.camSeen - dt);
    }
    // Lasers.
    if (this.disabledT <= 0) for (const l of R.lasers) {
      if (!l.on) continue; const ax = l.a[0], az = l.a[1], bx = l.b[0], bz = l.b[1], vx = bx - ax, vz = bz - az, L2 = vx * vx + vz * vz || 1, t = clamp(((P.x - ax) * vx + (P.z - az) * vz) / L2, 0, 1), d = Math.hypot(P.x - (ax + vx * t), P.z - (az + vz * t));
      const top = P.y + (P.crouching ? 1.15 : 1.78); if (d < 0.32 && l.y > P.y + 0.05 && l.y < top) { this.alarmNow('LASER TRIPPED', this.type.delay); break; }
    }
    // The task in hand.
    const T = this.task;
    if (T && T.kind === 'dial') { if (P.down > 0.3 || Math.hypot(T.it.x - P.x, T.it.z - P.z) > T.it.r * 1.6) this.task = null; }               // (knocked off it, or walked away)
    else if (T && T.kind === 'serve') {
      // Somebody emptying it for you: only while the gun is on them (or you are right beside them), and only while they are still there.
      const a = T.actor, d = Math.hypot(T.it.x - P.x, T.it.z - P.z);
      if (!a.alive || a.remove || a.state !== 'serve' || d > 12) { if (a.state === 'serve') a.state = 'hands'; this.task = null; }
      else { T.hold = !(ctx.aimedAt(a) || Math.hypot(a.x - P.x, a.z - P.z) < 2.2); if (!T.hold) { T.t += dt; if (T.t >= T.dur) this.finish(T.it); } }
    } else if (T) {
      const it = T.it, d = Math.hypot(it.x - P.x, it.z - P.z);
      if (d <= it.r * 1.25 && P.down < 0.3) { T.t += dt; if (T.t >= T.dur) this.finish(it); } else if (d > it.r * 2) this.task = null;
    }
    this.updateDrill(dt, P);
    // The police, once they are outside, come in.
    if (this.dispatched) {
      // (with a hostage they wait outside: nobody else comes in until you let them go)
      if (!this.holding) this.copT += dt; else if (!this.waitTold && this.copsIn < 2 + (this.type.tier || 1) * 2) { this.waitTold = true; this.toast('YOU HAVE A HOSTAGE: THE POLICE ARE WAITING OUTSIDE', 2.2); }
      const max = 2 + (this.type.tier || 1) * 2 + this.backupN * 2, at = 12 + this.copWave * 15;
      if (this.copT >= at && this.copsIn < max) this.spawnCops(Math.min(2 + ((this.type.tier || 1) >= 4 ? 1 : 0), max - this.copsIn));
    }
    // Vault doors blown off: thrown out into the corridor, tipping over, and down flat on the floor.
    for (const it of R.items) {
      const F = it.fly; if (!F || F.t >= 1) continue; F.t = Math.min(1, F.t + dt / 0.7); const s = F.t, o = it.obj;
      o.position.set(F.x0 + F.spin * s * 1.5, R.oy + 0.2 + (F.y0 - R.oy - 0.2) * (1 - s * s) + Math.sin(s * Math.PI) * 0.8, F.z0 - F.out * s * 2.6);
      o.rotation.set(-F.out * s * Math.PI / 2, 0, F.spin * s * 2);
      if (F.t >= 1) this.env.audio.clang && this.env.audio.clang(6);
    }
    // The alarm: a bell, red lights, and the police on the way.
    if (this.alarm) {
      this.alarmT += dt; this.pulse = (Math.sin(this.alarmT * 7) + 1) / 2;
      for (const L of I.lights) L.color.setRGB(1, 0.3 + 0.7 * (1 - this.pulse), 0.25 + 0.7 * (1 - this.pulse));
      if (this.alarmT - this.lastBeep > 0.42) { this.lastBeep = this.alarmT; this.env.audio.beep && this.env.audio.beep(this.alarmT % 0.84 < 0.42 ? 1180 : 880, 0.2, 0.12); }
      if (this.dispatchT >= 0 && !this.dispatched) { this.dispatchT -= dt; if (this.dispatchT <= 0) { this.dispatched = true; this.env.startWanted(this.type.stars); } }
    }
    if (!this.active) return;
    // The prompt: what the use button will do here.
    const exitD = Math.hypot(R.exit.x - P.x, R.exit.z - P.z), it = this.task ? this.task.it : this.nearest();
    this._prompt = this.dialing ? 'SET THE NUMBER' : this.task ? 'STOP' : exitD < 1.7 ? (this.hold ? 'LEAVE WITH THE HOSTAGE' : 'LEAVE') : it ? it.label : '';
    this._blocked = it && !this.task ? this.blocker(it) : this.task && this.task.kind === 'serve' && this.task.hold ? 'KEEP THE GUN ON THEM' : null;
  }
  get progress() { const T = this.task; return !T ? -1 : T.kind === 'dial' ? T.idx / 3 : clamp(T.t / Math.max(0.01, T.dur), 0, 1); }
}
// The drill on a vault door: a yellow case with a handle, and the bit (which turns while it works).
let drillParts = null;
function drillMesh() {
  if (!drillParts) drillParts = { body: new THREE.MeshStandardMaterial({ color: 0xd9a21b, roughness: 0.5, metalness: 0.1 }), dark: new THREE.MeshStandardMaterial({ color: 0x23252a, roughness: 0.6, metalness: 0.4 }), steel: new THREE.MeshStandardMaterial({ color: 0xb8bcc4, roughness: 0.3, metalness: 0.9 }) };
  const M = drillParts, g = new THREE.Group(), add = (geo, m, x, y, z) => { const o = new THREE.Mesh(geo, m); o.position.set(x, y, z); o.castShadow = true; g.add(o); return o; };
  add(new THREE.BoxGeometry(0.34, 0.3, 0.46), M.body, 0, 0, -0.32); add(new THREE.BoxGeometry(0.08, 0.2, 0.22), M.dark, 0, 0.24, -0.34);
  add(new THREE.BoxGeometry(0.5, 0.06, 0.06), M.dark, 0, -0.18, -0.2); add(new THREE.CylinderGeometry(0.03, 0.03, 0.9, 6), M.dark, 0, -0.62, -0.2);       // (the bracket and the stand)
  const bit = new THREE.Group(); bit.position.set(0, 0, -0.08); g.add(bit);
  const b = new THREE.Mesh(new THREE.CylinderGeometry(0.035, 0.05, 0.22, 8), M.steel); b.rotation.x = Math.PI / 2; bit.add(b);
  const f = new THREE.Mesh(new THREE.BoxGeometry(0.012, 0.09, 0.2), M.steel); bit.add(f);
  g.userData.bit = bit; g.traverse(o => o.layers && o.layers.enable(1));
  return g;
}
// The bag on your back while it has anything in it (in the building and out in the street until it is banked): a black holdall across the
// shoulder blades, fuller the heavier it is. Placed every frame from the character's upper spine (so it leans and turns with them, whatever the pose).
const _b0 = new THREE.Vector3(), _b1 = new THREE.Vector3(), _bx = new THREE.Vector3(), _by = new THREE.Vector3(), _bz = new THREE.Vector3(), _bm = new THREE.Matrix4();
export function wearBag(walker, kg) {
  const P = walker.person, bones = P && P.bones, spine = bones && (bones.Bip01_Spine2 || bones.Bip01_Spine1), neck = bones && (bones.Bip01_Neck || bones.Bip01_Head);
  const show = kg > 0.05 && !!spine && !!neck && walker.active && walker.mesh.visible;
  let B = walker._bag;
  if (!B && !show) return null;
  if (!B) {
    B = new THREE.Group();
    const fab = new THREE.MeshStandardMaterial({ color: 0x17181c, roughness: 0.85 }), trim = new THREE.MeshStandardMaterial({ color: 0x3a3d45, roughness: 0.7 });
    const body = new THREE.Mesh(new THREE.CylinderGeometry(0.125, 0.125, 0.46, 12), fab); body.rotation.z = Math.PI / 2; body.scale.set(1, 1, 0.78); body.castShadow = true;
    const ends = [-0.235, 0.235].map(x => { const e = new THREE.Mesh(new THREE.CylinderGeometry(0.127, 0.127, 0.02, 12), trim); e.rotation.z = Math.PI / 2; e.position.x = x; e.scale.set(1, 1, 0.78); return e; });
    const zip = new THREE.Mesh(new THREE.BoxGeometry(0.4, 0.012, 0.03), trim); zip.position.y = 0.123;
    const inner = new THREE.Group(); inner.add(body, ...ends, zip); B.add(inner); B.userData.inner = inner;
    const strap = new THREE.Mesh(new THREE.BoxGeometry(0.045, 0.6, 0.012), trim); strap.position.set(0.02, 0.05, 0.27); strap.rotation.z = 0.72; B.add(strap);          // (across the chest)
    B.traverse(o => o.layers && o.layers.enable(1));
    walker._bag = B;
  }
  if (!show) { B.visible = false; return B; }
  if (B.parent !== walker.mesh.parent && walker.mesh.parent) walker.mesh.parent.add(B);
  B.visible = true;
  spine.updateWorldMatrix(true, false); spine.getWorldPosition(_b0); neck.getWorldPosition(_b1);
  _by.subVectors(_b1, _b0); const len = _by.length() || 1; _by.multiplyScalar(1 / len);
  _bz.set(Math.sin(walker.h), 0, Math.cos(walker.h)); _bx.crossVectors(_by, _bz).normalize(); _bz.crossVectors(_bx, _by).normalize();
  _bm.makeBasis(_bx, _by, _bz); B.quaternion.setFromRotationMatrix(_bm);
  B.position.copy(_b0).addScaledVector(_by, len * 0.45).addScaledVector(_bz, -0.17);
  const f = 0.6 + 0.4 * clamp(kg / 25, 0, 1), inner = B.userData.inner; inner.scale.set(1, f, f); inner.position.z = -0.12 * (f - 1);
  return B;
}
