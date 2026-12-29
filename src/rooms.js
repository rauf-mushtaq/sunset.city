// The plans of the rooms (see interior.js): a petrol station's shop, a convenience store, a jeweller, a bank and a museum. Each fills in a Room with
// walls, furniture, the things to steal (`item`s), where the staff and customers stand (`spot`s), and, for the harder places, cameras and laser beams.
// The harder the place, the more there is to get past: see VENUES in venues.js for what each is worth.
import * as THREE from 'three';
import { RoundedBoxGeometry } from 'three/addons/geometries/RoundedBoxGeometry.js';
import { C, leafGeom, plant, plantMesh, LEAF_GREENS } from './interior.js';
export { leafGeom, plant, plantMesh, LEAF_GREENS };
import { mergeGeoms, mergeGeomsUV } from './geom.js';
import { VISIT_PLANS, sofa, rug, pendant, tree } from './rooms-visit.js';
import { SHOP_PLANS } from './rooms-shops.js';
import { gondola, shelves, fridge as realFridge, till, safe, posters, chair, stool, table, roundTable, lowTable, desk, clutter, plant as pot, painting, paintingWide, copies, crown, crate, rack, stores, espresso, rail, dummy, slots, sign, at } from './fittings.js';
import { single } from './furniture.js';
import { jewels, notes, bars } from './jewels.js';
import { GUN_MODELS } from './weapons.js';
import { screen } from './rooms-visit.js';

export const glassBox = (R, x0, z0, x1, z1, y0, y1) => {
  const m = new THREE.Mesh(new THREE.BoxGeometry(x1 - x0, y1 - y0, z1 - z0), R.mats.glass); m.position.set(R.ox + (x0 + x1) / 2, R.oy + (y0 + y1) / 2, R.oz + (z0 + z1) / 2); m.renderOrder = 3; R.loose.push(m); return m;
};
const fridge = (R, x0, x1, z, depth) => realFridge(R, x0, x1, z, depth, glassBox);
const cash = (R, x, y, z, rnd, n = 1) => [notes(R, [...Array(n).keys()].flatMap(i => [[x + (i % 2) * 0.01, y + i * 0.03, z - 0.04, i * 0.05], [x + (i % 2) * 0.008, y + i * 0.03, z + 0.035, -i * 0.04]]))];
// What is on a strong room's stand: bundles of notes, or gold bars laid across each other.
const pile = (R, x, y, z, gold) => {
  const list = [];
  if (gold) { for (let l = 0; l < 5; l++) for (let i = 0; i < 6 - (l >> 1); i++) if (l % 2) list.push([x, y + l * 0.038, z - 0.2 + i * 0.09, Math.PI / 2]); else for (const j of [-0.115, 0.115]) list.push([x - 0.22 + i * 0.085 + (l >> 1) * 0.04, y + l * 0.038, z + j, 0]); return bars(R, list); }
  for (let l = 0; l < 9; l++) for (let i = 0; i < 3; i++) for (let j = 0; j < 4; j++) if (l < 8 || (i + j) % 2) list.push([x - 0.17 + i * 0.165 + (l % 2) * 0.004, y + l * 0.03, z - 0.11 + j * 0.073, ((i * 7 + j * 3 + l) % 5 - 2) * 0.012]); return notes(R, list);
};
// A way through a wall for the staff: the piece over it, its frame, and the door standing open. (x0, z0)-(x1, z1) is the hole in the wall; the leaf is hung at its
// first corner and stands open to side `to` (+1 or -1 across the wall). The hole itself is left by the wall's own pieces.
const staffDoor = (R, x0, z0, x1, z1, to, wall, wood = C(0x5a4030), top = R.H) => {
  const along = x1 - x0 > z1 - z0, f = 0.05, steel = C(0x8a8f94), h = 2.1; if (top > h) R.box('wall', x0, z0, x1, z1, h, top, wall);
  if (along) { for (const x of [x0, x1 - f]) R.box('metal', x, z0 - 0.02, x + f, z1 + 0.02, 0, h, steel); R.box('metal', x0, z0 - 0.02, x1, z1 + 0.02, h - f, h, steel); const w = x1 - x0 - 0.12, z = to > 0 ? z1 : z0 - w; R.box('wood', x0 + 0.05, z, x0 + 0.095, z + w, 0.01, h - f, wood); R.box('metal', x0 + 0.095, to > 0 ? z + w - 0.12 : z + 0.04, x0 + 0.13, to > 0 ? z + w - 0.04 : z + 0.12, 0.98, 1.06, steel); }
  else { for (const z of [z0, z1 - f]) R.box('metal', x0 - 0.02, z, x1 + 0.02, z + f, 0, h, steel); R.box('metal', x0 - 0.02, z0, x1 + 0.02, z1, h - f, h, steel); const w = z1 - z0 - 0.12, x = to > 0 ? x1 : x0 - w; R.box('wood', x, z0 + 0.05, x + w, z0 + 0.095, 0.01, h - f, wood); R.box('metal', to > 0 ? x + w - 0.12 : x + 0.04, z0 + 0.095, to > 0 ? x + w - 0.04 : x + 0.12, z0 + 0.13, 0.98, 1.06, steel); }
};
const ceilLights = (R, xs, zs, w = 1.4, d = 0.25, k = 3) => { for (const x of xs) for (const z of zs) R.panel(x, z, w, d, R.H, C(0xfff3dc), k); };

export const PLANS = {
  // ---- 1. Petrol station: a small kiosk, one clerk, a till ----------------------------------------------------------------------------------------------
  petrol(R, v, rnd) {
    R.shell(9, 7, 3.0, { floor: C(0xffffff), wall: C(0xe6e8e4), trim: C(0xb02a2a) });
    R.slab('prop', 1.0, 1.6, 4.5, 2.5, 0, 1.08, C(0xc23a32), C(0x3a3d42));                                       // the counter
    till(R, 3.2, 2.15, 1.08); R.item({ id: 'till', type: 'till', x: 3.2, z: 2.15, y: 1.1, r: 2.0, label: 'EMPTY THE TILL', dur: 2.4, value: 300 + Math.round(rnd() * 600), staff: true });
    for (const o of cash(R, 3.2, 1.08, 2.55, rnd, 1)) o.visible = true;
    shelves(R, 1.0, 3.66, 4.5, 3.98, 2.3, 0, -1, 'pharm');                                                               // the wall of packets behind the counter
    gondola(R, -3.4, 2.4, -2.8, 5.8, 1.72); gondola(R, -1.4, 2.4, -0.8, 5.8, 1.72, 'parts');
    fridge(R, -4.4, -0.2, 6.35, 0.6); R.slab('prop', 3.6, 4.7, 4.4, 6.9, 0, 1.0, C(0x5a4636), C(0xe8e2d6));  // coffee and hot food
    espresso(R, 4.05, 6.1, 1.0, -Math.PI / 2); R.put('vintage_microwave', 4.05, 5.2, -Math.PI / 2, { y: 1.0, s: 0.52 });
    for (let k = 0; k < 3; k++) R.put('metal_jerrycan', -4.25, 1.3 + k * 0.3, Math.PI / 2 + 0.1 * k, { s: 1 }); for (const z of [2.6, 3.0]) R.put('propane_tank', -4.2, z, z, { solid: true }); R.put('WetFloorSign_01', 0.9, 4.9, 0.4); crate(R, -2.1, 1.3, 0, 'apple'); crate(R, -1.5, 1.3, 0, 'bread');
    ceilLights(R, [-2.3, 2.3], [2, 5]); R.light(-2.3, 2.7, 3.2, 1); R.light(2.3, 2.7, 3.2, 1); R.light(0, 2.7, 6, 0.8); R.light(2.5, 2.7, 1, 0.6);
    R.spot('clerk', 2.8, 3.2, Math.PI); R.spot('customer', -2.1, 4.2, 0, { aisle: true });
  },
  // ---- 2. Convenience store: aisles, a counter, a back room with a safe ---------------------------------------------------------------------------------
  shop(R, v, rnd) {
    R.shell(12, 9, 3.2, { floor: C(0xffffff), wall: C(0xe9e6dc), trim: C(0x2a7a46) });
    R.slab('prop', 2.4, 1.6, 6.8, 2.6, 0, 1.08, C(0x2a7a46), C(0x33363a)); R.slab('prop', 2.4, 2.6, 3.4, 4.6, 0, 1.08, C(0x2a7a46), C(0x33363a));
    till(R, 4.6, 2.1, 1.08); R.item({ id: 'till', type: 'till', x: 4.6, z: 2.1, y: 1.1, r: 2.0, label: 'EMPTY THE TILL', dur: 2.8, value: 600 + Math.round(rnd() * 900), staff: true });
    shelves(R, 2.4, 4.72, 5.98, 5.05, 2.3, 0, -1, 'pharm');
    for (const x of [-4.6, -2.8, -1.0]) gondola(R, x, 2.4, x + 0.6, 7.2, 1.72, x < -2 ? 'goods' : x < -0.5 ? 'goods' : 'wines');
    fridge(R, -5.8, 0.4, 8.2, 0.7); fridge(R, 0.5, 3.0, 8.2, 0.7);
    ['apple', 'lemon', 'bananas', 'onion', 'bread'].forEach((k, i) => { R.box('wood', -5.95, 1.35 + i * 0.6, -5.35, 1.93 + i * 0.6, 0, 0.5, C(0x9a7a5a), true); crate(R, -5.65, 1.64 + i * 0.6, 0.5, k, Math.PI / 2); });          // (fruit and bread along the wall)
    for (let k = 0; k < 4; k++) R.put('wicker_basket_01', 1.75, 1.3, 0, { y: k * 0.06, s: 1.15 }); R.put('WetFloorSign_01', 0.6, 6.4, 0.5); stores(R, 5.4, 7.4, 2, ['cardboard_box_01'], 0.25);
    // The back room: a partition with a door gap in the right back corner, and the safe.
    R.box('wall', 3.5, 6.6, 4.3, 6.8, 0, 3.2, C(0xd6d2c6), true); R.box('wall', 5.3, 6.6, 6.0, 6.8, 0, 3.2, C(0xd6d2c6), true); R.box('wall', 4.3, 6.6, 5.3, 6.8, 2.2, 3.2, C(0xd6d2c6)); R.box('wall', 3.4, 6.6, 3.6, 9, 0, 3.2, C(0xd6d2c6), true);
    safe(R, 4.7, 8.1, 5.6, 8.9, 0.9);
    R.item({ id: 'safe', type: 'safe', x: 5.15, z: 7.7, y: 0.6, r: 1.6, label: 'CRACK THE SAFE', dur: 7, value: 1800 + Math.round(rnd() * 1500), loud: false, obj: null });
    ceilLights(R, [-3, 0, 3], [2.4, 5.2, 7.6]); R.light(-3, 2.9, 3, 1); R.light(3, 2.9, 3, 1); R.light(-3, 2.9, 7, 0.9); R.light(3, 2.9, 7.5, 0.5);
    R.spot('clerk', 4.6, 3.3, Math.PI); R.spot('customer', -3.4, 4.6, 0, { aisle: true }); R.spot('customer', -1.6, 3.4, 0, { aisle: true });
  },
  // ---- 3. Jeweller: a showroom as big as an office tower's lobby (56 m by 40), rows of lit glass cases, a great diamond in the middle, three guards, cameras ---
  jeweller(R, v, rnd) {
    const W = 56, D = 40, H = 7.5, gold = C(0xc9a24a), wood = C(0x2a1a12), top = C(0x0e0d10);
    R.shell(W, D, H, { floor: C(0xffffff), floorS: 3, wall: C(0xe6dccb), trim: gold, ceil: C(0xeee4d2) });
    for (const z of [0.3, D - 0.3]) R.box('prop', -W / 2, z - 0.02, W / 2, z + 0.02, H - 1.0, H - 0.92, gold);                 // a gilded band round the walls
    for (const x of [-W / 2 + 0.3, W / 2 - 0.3]) R.box('prop', x - 0.02, 0, x + 0.02, D, H - 1.0, H - 0.92, gold);
    // Columns of pale stone with gilded rings, down both sides of the middle aisle and out towards the walls.
    for (const x of [-17.5, -3.5, 3.5, 17.5]) for (const z of [10, 22]) { R.drum('prop', x, z, 0.45, 0, H, C(0xf0e8da), true, 16); for (const y of [0, H - 0.5]) R.drum('prop', x, z, 0.56, y, y + 0.5, gold, false, 16); }
    const cols = [0xf5f5ff, 0xff3a6a, 0x3a8cff, 0x3affb0, 0xffd34a];
    let k = 0;
    const kase = (x, z, island, value, big = false) => {
      const sx = big ? 0.9 : island ? 0.85 : 0.5, sz = big ? 0.9 : island ? 0.45 : 0.9, ht = big ? 1.75 : 1.45;
      R.slab('prop', x - sx, z - sz, x + sx, z + sz, 0, 0.92, wood, top, true);
      R.box('prop', x - sx + 0.06, z - sz + 0.06, x + sx - 0.06, z + sz - 0.06, 0.92, 0.95, C(0x5a1020));                        // the velvet
      const gm = glassBox(R, x - sx, z - sz, x + sx, z + sz, 0.95, ht);
      const stones = jewels(R, x, z, sx * 2 - 0.2, sz * 2 - 0.16, 0.95, k, { big, both: island && !big });
      R.box('emit', x - sx, z - sz, x + sx, z + sz, ht, ht + 0.02, C(0xfff5e0).multiplyScalar(2.4));
      R.item({ id: 'case' + k, type: 'case', x, z, y: 1.1, r: big ? 2.0 : 1.7, label: 'SMASH AND GRAB', dur: 0, value, glass: gm, gems: stones, hp: 1, loud: true, sx, sz, h: ht });
      k++;
    };
    // Islands: four rows of six, either side of a wide aisle; cases along both side walls; and the great diamond in the middle of the aisle.
    for (const z of [7, 13, 19, 25]) for (const x of [-21, -14, -7, 7, 14, 21]) kase(x, z, true, 1500 + Math.round(rnd() * 2000));
    for (const s of [-1, 1]) for (const z of [5, 10.5, 16, 21.5, 27, 32]) kase(s * (W / 2 - 0.62), z, false, 1500 + Math.round(rnd() * 2000));
    kase(0, 16, false, 14000 + Math.round(rnd() * 6000), true);
    // The counter across the back, two tills on it, the lit wall of the house behind it.
    R.slab('prop', -10, 34, 10, 35, 0, 1.1, wood, C(0x151317), true);
    for (const x of [-4, 4]) { till(R, x, 34.5, 1.1); R.item({ id: 'till' + x, type: 'till', x, z: 35.4, y: 1.15, r: 2.0, label: 'EMPTY THE TILL', dur: 2.0, value: 1500 + Math.round(rnd() * 1500), staff: true }); }
    R.box('prop', -12, D - 0.12, 12, D, 0.9, 5.2, C(0x151317)); sign(R, 'FINE JEWELLERY', 0, 2.3, D - 0.12, 15, 2.0, 0, -1, { serif: true, bg: '#151317' }); for (const y of [2.2, 4.4]) R.box('emit', -8, D - 0.14, 8, D - 0.12, y, y + 0.05, C(0xf2d27a).multiplyScalar(1.8));
    // A lounge in each back corner: a rug, two sofas facing, a low table, a tree.
    for (const s of [-1, 1]) { const x = s * 19; rug(R, x - 3.2, 30.6, x + 3.2, 36.4, C(0x3a1420)); sofa(R, x, 31.6, 0, 3.0, C(0x2a1a22)); sofa(R, x, 35.4, Math.PI, 3.0, C(0x2a1a22)); R.put('brass_vase_01', x, 33.5, 0, { y: lowTable(R, x, 33.5, 1.6, 1.0, 'carved'), s: 0.8 }); R.put('vintage_grandfather_clock_01', s * 27.7, 34, -s * Math.PI / 2, { solid: true }); tree(R, s * 25.5, 37.5, 4.2); }
    for (const x of [-3, 3]) { R.drum('prop', x, 1.6, 0.16, 0, 0.04, gold, false, 20); R.drum('prop', x, 1.6, 0.03, 0, 1.0, gold, true, 12); R.drum('prop', x, 1.6, 0.05, 0.96, 1.02, gold, false, 12); }                    // stanchions at the door
    [[-1, 8, 7], [1, 8, 10], [-1, 19, 9], [1, 19, 0]].forEach(([s, z, k]) => painting(R, k, s * (W / 2 - 0.02), 3.6, z + 5.2, -s, 0, 1.7)); for (const x of [-9, 9]) R.put('marble_bust_01', x, D - 3.2, Math.PI, { y: 1.12, s: 1.5 }), R.drum('prop', x, D - 3.2, 0.3, 0, 1.12, C(0xe8e0d2), true, 20);
    // Light: rows of chandeliers down the aisle and over the cases, light lines in the ceiling.
    for (const z of [7, 13, 19, 25, 31]) pendant(R, 0, z, H - 2.2, 0.9, C(0xfff2dc).multiplyScalar(2.6), H);
    for (const x of [-17.5, 17.5]) for (const z of [7, 19, 31]) pendant(R, x, z, H - 1.8, 0.7, C(0xfff2dc).multiplyScalar(2.4), H);
    for (const z of [4, 10, 16, 22, 28]) R.panel(0, z, 48, 0.12, H, C(0xfff7ec), 3.6);
    R.light(-13, H - 0.6, 11, 1.4); R.light(13, H - 0.6, 11, 1.4); R.light(-13, H - 0.6, 28, 1.3); R.light(13, H - 0.6, 28, 1.3);
    for (const [x, z, yaw] of [[-W / 2 + 0.6, 0.7, 0.7], [W / 2 - 0.6, 0.7, -0.7], [-W / 2 + 0.6, D - 0.6, 2.4], [W / 2 - 0.6, D - 0.6, -2.4], [0, D - 0.6, Math.PI], [0, 0.7, 0]]) R.cams.push({ x: R.ox + x, y: R.oy + H - 0.4, z: R.oz + z, yaw, sweep: 0.7, range: 24, fov: 0.6 });
    // The house: the owner and two assistants at the counter, three guards (one at the door, one at the back, one walking the floor), and customers at the cases.
    R.spot('owner', 0, 36.0, Math.PI); R.spot('clerk', -4, 36.0, Math.PI); R.spot('clerk', 4, 36.0, Math.PI);
    R.spot('guard', 3.3, 2.0, Math.PI, { armed: true, post: true }); R.spot('guard', -24, 30, 1.2, { armed: true, post: true });
    R.spot('guard', 0, 9, 0, { armed: true, patrol: [[-10.5, 4], [10.5, 4], [10.5, 28], [-10.5, 28]] });
    for (const [x, z] of [[-7, 11.8], [14, 17.8], [-21, 23.8], [21, 5.8], [-14, 5.8], [5, 16]]) R.spot('customer', x, z, 0);
  },
  // ---- 4. Bank: a banking hall (tellers behind glass, a manager with a key card, guards) and behind it the vaults: fourteen strong rooms on a corridor, each
  // shut by a round steel door. A key card opens a door in seconds, a drill in 26; a rocket (or a grenade) blows it off its hinges. -----------------------------
  bank(R, v, rnd) {
    const W = 56, D = 48, H = 9, steel = C(0x6e7378), green = C(0x2d6a4a), stone = C(0xeee6d6), gold = C(0xc9a24a);
    R.shell(W, D, H, { floor: C(0xffffff), floorS: 3, wall: C(0xe4ddd0), trim: green, ceil: C(0xeee8dc) });
    // The hall: marble columns, benches, queue posts, and the teller counter across it with armoured glass over it, a window for each of six tellers.
    for (const x of [-24, -12, 12, 24]) { R.drum('prop', x, 7, 0.6, 0, H, stone, true, 18); for (const y of [0, H - 0.6]) R.drum('prop', x, 7, 0.75, y, y + 0.6, C(0xd8cfbe), false, 18); }
    R.slab('prop', -18, 13.5, 18, 14.5, 0, 1.1, C(0x3a2a1c), C(0x1e2a24), true);
    R.box('prop', -18, 13.9, 18, 14.5, 2.6, 2.9, green);                                                                        // the lintel over the glass
    for (const x of [-15, -9, -3, 3, 9, 15]) {
      glassBox(R, x - 2.9, 13.9, x - 0.4, 14.1, 1.1, 2.6); glassBox(R, x + 0.4, 13.9, x + 2.9, 14.1, 1.1, 2.6);
      till(R, x, 14.1, 1.1, true); R.item({ id: 'drawer' + x, type: 'drawer', x, z: 15.1, y: 1.0, r: 1.6, label: 'EMPTY THE DRAWER', dur: 2.0, value: 3000 + Math.round(rnd() * 2600), staff: true });
    }
    R.box('prop', -6, 14.45, 6, 14.55, 3.0, 3.9, C(0x0f3b2a)); sign(R, 'SUNSET CITY BANK', 0, 3.05, 14.45, 11.8, 0.8, 0, -1, { serif: true, bg: '#0f3b2a' });
    for (let q = 0; q < 6; q++) R.drum('prop', -5 + q * 2, 10.5, 0.07, 0, 0.95, gold, false, 8);
    for (let q = 0; q < 5; q++) R.box('prop', -5 + q * 2, 10.49, -3 + q * 2, 10.51, 0.84, 0.9, C(0x6a1420)); for (let q = 0; q < 6; q++) R.drum('prop', -5 + q * 2, 10.5, 0.17, 0, 0.03, gold, false, 20);          // (belts between the posts)
    for (const x of [-21, 21]) { const s = Math.sign(x); rug(R, x - 2.6, 2.6, x + 2.6, 10.4, C(0x2a4a3a)); sofa(R, x, 4.0, 0, 3.4, C(0x2a1a12)); sofa(R, x, 9.0, Math.PI, 3.4, C(0x2a1a12)); lowTable(R, x, 6.5, 1.6, 0.8, 'black'); painting(R, x < 0 ? 7 : 2, s * (W / 2 - 0.02), 3.2, 9.5, -s, 0, 1.6); }
    for (const x of [-26.8, 26.8]) tree(R, x, 5.5, 4.5);
    // Behind the counter: desks, and the manager's glass office in the left corner (the key card is in the manager's pocket).
    for (const x of [-12, -4, 4, 12]) { desk(R, x, 19, 0, screen); chair(R, x, 20.1, Math.PI); }
    for (const x of [-8, 8]) shelves(R, x - 1.6, 23.6, x + 1.6, 23.98, 2.2, 0, -1, 'books'); for (const x of [-16, 16]) R.put('drawer_cabinet', x, 23.7, Math.PI, { solid: true });
    R.box('prop', -28, 15.5, -20, 15.6, 0, 0.9, C(0x5a4636), true); glassBox(R, -28, 15.5, -20, 15.6, 0.9, 2.8); R.box('prop', -20.1, 15.5, -20, 21.5, 0, 0.9, C(0x5a4636), true); glassBox(R, -20.1, 15.5, -20, 21.5, 0.9, 2.8);
    desk(R, -24.2, 20.0, Math.PI, screen); for (const x of [-25, -23.4]) chair(R, x, 18.0, 0, null, 'easy'); shelves(R, -27.95, 16.2, -27.6, 21, 2.2, 1, 0, 'books'); painting(R, 4, -24, 3.6, 23.98, 0, -1, 1.2);
    // The wall between the hall and the vaults (24 m back), with a barred gate standing open in the middle.
    R.box('wall', -W / 2, 24, -2, 24.5, 0, H, steel, true); R.box('wall', 2, 24, W / 2, 24.5, 0, H, steel, true); R.box('wall', -2, 24, 2, 24.5, 3.0, H, steel);
    for (let q = 0; q < 6; q++) R.box('metal', -2 - 0.5 * q - 0.05, 23.7, -2 - 0.5 * q + 0.05, 23.8, 0, 3.0, C(0x30343a));   // the gate, folded back against the wall
    R.box('emit', -1.2, 23.9, 1.2, 23.95, 3.2, 3.5, C(0xff3a2a).multiplyScalar(1.6));
    // The vaults: six in front of the corridor (either side of the way in) and eight behind it, each 6.5 m wide with a round door onto the corridor (31 to 37 m back).
    const doorMat = new THREE.MeshStandardMaterial({ color: 0x9aa2aa, metalness: 0.95, roughness: 0.3, envMapIntensity: 1.4 }), wheelMat = new THREE.MeshStandardMaterial({ color: 0xc9a24a, metalness: 0.9, roughness: 0.3 });
    const vault = (vid, cx, front, back) => {
      const out = front < back ? 1 : -1;                                                                                     // (+1: the door faces -z, the strong room runs back into +z)
      const fz0 = out > 0 ? front : front - 0.6, fz1 = out > 0 ? front + 0.6 : front, z0 = Math.min(front, back), z1 = Math.max(front, back);
      R.box('wall', cx - 3.25, fz0, cx - 1.1, fz1, 0, H, steel, true); R.box('wall', cx + 1.1, fz0, cx + 3.25, fz1, 0, H, steel, true); R.box('wall', cx - 1.1, fz0, cx + 1.1, fz1, 2.6, H, steel);
      R.box('metal', cx - 3.2, z0 + 0.6, cx + 3.2, z1 - 0.1, 0, 0.02, C(0x5a5e64));                                         // a steel floor
      R.box('emit', cx - 1.4, (z0 + z1) / 2 - 0.4, cx + 1.4, (z0 + z1) / 2 + 0.4, H - 0.02, H, C(0xf4f8ff).multiplyScalar(2.2));
      // Safe-deposit boxes from floor to head height along the back wall.
      const bz = out > 0 ? z1 - 0.08 : z0 + 0.08; for (let r = 0; r < 6; r++) for (let c = 0; c < 10; c++) { const x = cx - 2.9 + c * 0.58; R.box('metal', x, Math.min(bz, bz - out * 0.04), x + 0.54, Math.max(bz, bz - out * 0.04), 0.2 + r * 0.36, 0.52 + r * 0.36, C(0x9ea4aa)); }
      // The door: a drum of steel with a gold wheel and its bolts, pivoted at its own middle (so it can be blown off and fall).
      const door = new THREE.Group(), dz = front - out * 0.15; door.position.set(R.ox + cx, R.oy + 1.3, R.oz + dz);
      const disc = new THREE.Mesh(new THREE.CylinderGeometry(1.15, 1.15, 0.35, 28).rotateX(Math.PI / 2), doorMat); disc.castShadow = true; door.add(disc);
      const wheel = new THREE.Mesh(new THREE.TorusGeometry(0.42, 0.05, 8, 20), wheelMat); wheel.position.z = -out * 0.22; door.add(wheel);
      for (let q = 0; q < 3; q++) { const spoke = new THREE.Mesh(new THREE.BoxGeometry(0.9, 0.05, 0.05), wheelMat); spoke.rotation.z = q * Math.PI / 3; spoke.position.z = -out * 0.22; door.add(spoke); }
      R.loose.push(door);
      const box = { x0: R.ox + cx - 1.1, x1: R.ox + cx + 1.1, z0: R.oz + Math.min(dz - 0.2, fz0), z1: R.oz + Math.max(dz + 0.2, fz1), y0: R.oy, y1: R.oy + 2.6 }; R.boxes.push(box);
      R.box('emit', cx - 1.3, out > 0 ? front - 0.05 : front, cx + 1.3, out > 0 ? front : front + 0.05, 2.75, 2.9, C(0xff3a2a).multiplyScalar(1.4));
      R.item({ id: 'vault' + vid, type: 'vault', vid, x: cx, z: front - out * 1.6, y: 1.3, r: 2.2, label: 'DRILL THE VAULT', dur: 26, value: 0, loud: true, obj: door, box, door: { x: R.ox + cx, y: R.oy + 1.3, z: R.oz + dz, out }, needs: 'keycard' });
      // Inside: three pallets of cash or gold bars.
      const sz = out > 0 ? z1 - 2.6 : z0 + 2.6;
      for (let q = 0; q < 3; q++) {
        const x = cx - 1.8 + q * 1.8, g = (vid + q) % 3 === 2;
        R.slab('prop', x - 0.4, sz - 0.3, x + 0.4, sz + 0.3, 0, 0.3, C(0x484c52), C(0x33363a), true);
        R.item({ id: 'stack' + vid + '_' + q, type: 'stack', vault: vid, x, z: sz - out * 0.9, y: 0.7, r: 1.3, label: g ? 'TAKE THE GOLD' : 'TAKE THE CASH', dur: 1.2, value: 3000 + Math.round(rnd() * 4000), obj: pile(R, x, 0.3, sz, g), locked: true });
      }
    };
    let vid = 0;
    for (const cx of [-22.75, -16.25, -9.75, 9.75, 16.25, 22.75]) vault(vid++, cx, 31, 24.5);
    for (let q = 0; q < 8; q++) vault(vid++, -22.75 + q * 6.5, 37, 48);
    for (const x of [-26, -19.5, -13, -6.5, 6.5, 13, 19.5, 26]) R.box('wall', x - 0.25, 24.5, x + 0.25, 31, 0, H, steel, true);          // the side walls of the vaults
    for (let q = 0; q <= 8; q++) { const x = -26 + q * 6.5; R.box('wall', x - 0.25, 37, x + 0.25, 48, 0, H, steel, true); }
    for (const s of [-1, 1]) { R.box('wall', s > 0 ? 26.25 : -W / 2, 24.5, s > 0 ? W / 2 : -26.25, 31, 0, H, steel, true); R.box('wall', s > 0 ? 26.25 : -W / 2, 37, s > 0 ? W / 2 : -26.25, 48, 0, H, steel, true); }
    for (const z of [5, 11, 18, 34]) R.panel(0, z, 50, 0.14, H, C(0xfff7ec), 3.8);
    R.light(-12, H - 0.6, 8, 1.4); R.light(12, H - 0.6, 8, 1.4); R.light(-14, H - 0.8, 34, 1.2); R.light(14, H - 0.8, 34, 1.2);
    for (const [x, z, yaw] of [[-27.4, 0.7, 0.6], [27.4, 0.7, -0.6], [0, 23.6, Math.PI], [-27.4, 34, Math.PI / 2], [27.4, 34, -Math.PI / 2], [0, 31.2, 0]]) R.cams.push({ x: R.ox + x, y: R.oy + H - 0.4, z: R.oz + z, yaw, sweep: 0.8, range: 26, fov: 0.6 });
    // The staff and the guards: four tellers, the manager, a guard at the door, one by the counter, one at the gate to the vaults and one walking the corridor.
    for (const x of [-9, -3, 3, 9]) R.spot('teller', x, 15.8, Math.PI);
    R.spot('manager', -24, 18.5, Math.PI, { key: true });
    R.spot('guard', -3.6, 2.4, Math.PI, { armed: true, post: true }); R.spot('guard', 20, 12.5, -2.4, { armed: true, post: true }); R.spot('guard', 3, 23, Math.PI, { armed: true, post: true });
    R.spot('guard', -20, 34, 0, { armed: true, patrol: [[-24, 34], [24, 34]] });
    for (const [x, z] of [[-1.5, 9.5], [3.2, 11.5], [-20, 4.6], [15, 6]]) R.spot('customer', x, z, 0);
  },
  // ---- 5. Museum: a grand hall, four treasures, laser beams, cameras, patrolling guards, and a security room ------------------------------------------------
  museum(R, v, rnd) {
    R.shell(22, 18, 6.5, { floor: C(0xffffff), floorS: 2.6, wall: C(0xe8e0d2), trim: C(0x6a4a2a), ceil: C(0xf0e8da) });
    for (const [x, z] of [[-4.5, 5], [4.5, 5], [-4.5, 11], [4.5, 11]]) { R.drum('prop', x, z, 0.5, 0, 6.5, C(0xeee6d6), true, 16); R.drum('prop', x, z, 0.62, 0, 0.35, C(0xcbbfa6), false, 16); R.drum('prop', x, z, 0.62, 6.15, 6.5, C(0xcbbfa6), false, 16); }
    // Pictures down both side walls.
    for (let k = 0; k < 4; k++) for (const s of [-1, 1]) {
      if (s < 0 && k === 0) continue; painting(R, k + (s > 0 ? 4 : 8), s * 10.98, 2.8, 2.2 + k * 4.2, -s, 0, 1.6);
    }
    // A great bronze whale in the middle of the hall, on a plinth; arms and armour, a cannon, busts and vases round it.
    R.slab('prop', -2.4, 7.0, 2.4, 9.4, 0, 0.5, C(0x7a6a52), C(0x5a4c3a)); R.put('bronze_whale_statue', 0, 8.2, Math.PI / 2 + 0.3, { y: 0.5, s: 2.3 });
    R.put('cannon_01', -7.6, 8.2, 1.2, { solid: true }); R.slab('prop', 6.6, 7.2, 9.0, 9.2, 0, 0.3, C(0xb8ac98), C(0xd8ccb8)); R.put('gothic_statue', 7.8, 8.2, -Math.PI / 2, { y: 0.3, s: 1.2 });
    for (const [n, x, z, f, s] of [['marble_bust_01', -9.6, 6.2, 1.2, 1.35], ['lion_head', -9.6, 11.4, 1.6, 1.3], ['antique_ceramic_vase_01', 9.6, 5.2, 0, 1.5], ['horse_head', 9.6, 11.4, -1.6, 1.4], ['bull_head', 4.4, 16.9, Math.PI, 1.4], ['brass_vase_02', -4.4, 16.9, Math.PI, 1.2]]) { R.drum('prop', x, z, 0.3, 0, 1.05, C(0xe8e0d2), true, 24); R.drum('prop', x, z, 0.34, 1.05, 1.1, C(0xd0c4ac), false, 24); R.put(n, x, z, f, { y: 1.1, s }); }
    R.put('kite_shield', -3.2, 17.93, Math.PI, { y: 2.0, s: 1.1 }); R.put('antique_estoc', 3.2, 17.93, Math.PI, { y: 2.0, s: 1.2 }); R.put('treasure_chest', 10.2, 14.4, -Math.PI / 2, { s: 1.2, solid: true }); R.put('painted_wooden_bench', -2.5, 4.4, 0, { solid: true }); R.put('painted_wooden_bench', 2.5, 4.4, 0, { solid: true });
    R.boxes.push({ x0: R.ox - 2.4, x1: R.ox + 2.4, z0: R.oz + 7.0, z1: R.oz + 9.4, y0: R.oy, y1: R.oy + 1.7 });
    // The security room, front left (a door in its right side): the panel that switches the cameras and the beams off.
    R.box('wall', -10.9, 3.9, -6.6, 4.2, 0, 6.5, C(0xd6d0c2), true); R.box('wall', -6.9, 0.1, -6.6, 2.4, 0, 6.5, C(0xd6d0c2), true); R.box('wall', -6.9, 3.4, -6.6, 4.2, 0, 6.5, C(0xd6d0c2), true); R.box('wall', -6.9, 2.4, -6.6, 3.4, 2.4, 6.5, C(0xd6d0c2));
    R.box('prop', -9.6, 0.3, -8.4, 0.9, 0, 1.6, C(0x24272c), true); R.box('emit', -9.5, 0.9, -8.5, 0.95, 0.9, 1.5, C(0x7fe3a8).multiplyScalar(1.6));
    R.item({ id: 'panel', type: 'panel', x: -9.0, z: 1.5, y: 1.2, r: 1.6, label: 'SWITCH OFF THE SECURITY', dur: 6, value: 0, loud: false });
    // The treasures: three alcoves with laser beams round them (and a pressure plate), and one gem on a stand in the middle of the far wall.
    const T = [{ id: 'mask', x: -7.5, z: 15.2, name: 'THE GOLDEN LION', value: 45000, col: 0xffc83a }, { id: 'crown', x: 7.5, z: 15.2, name: 'THE JEWELLED CROWN', value: 80000, col: 0xff3a6a }, { id: 'star', x: 0, z: 16.2, name: 'THE STAR DIAMOND', value: 190000, col: 0xcfeaff }];
    for (const t of T) {
      R.drum('prop', t.x, t.z, 0.5, 0, 1.15, C(0x2a2a30), true, 14); R.drum('prop', t.x, t.z, 0.56, 1.15, 1.2, C(0xc9a24a), false, 14); R.box('emit', t.x - 0.6, t.z - 0.6, t.x + 0.6, t.z + 0.6, 6.45, 6.48, C(0xfff0d0).multiplyScalar(2.2));
      const obj = t.id === 'star' ? new THREE.Mesh(new THREE.OctahedronGeometry(0.2, 1).scale(1, 1.1, 1), new THREE.MeshPhysicalMaterial({ color: t.col, roughness: 0.01, metalness: 0.1, clearcoat: 1, flatShading: true, emissive: t.col, emissiveIntensity: 0.25, envMapIntensity: 3 })) : t.id === 'crown' ? crown() : single(R, 'lion_head', { s: 1.05, f: Math.PI, col: C(0xffc83a), metal: true, rough: 0.28 });
      obj.position.set(R.ox + t.x, R.oy + (t.id === 'star' ? 1.5 : 1.2), R.oz + t.z); if (t.id === 'crown') obj.scale.setScalar(1.5); R.loose.push(obj);
      R.item({ id: t.id, type: 'art', x: t.x, z: t.z, y: 1.4, r: 1.05, label: 'LIFT ' + t.name, dur: 3.2, value: t.value, obj, loud: true, laser: true });
      // A fence of beams round the plinth: across the front and down both sides, at knee, waist and chest height. You cannot get at it without crossing one.
      const fx0 = t.x - 1.3, fx1 = t.x + 1.3, fz = t.z - 1.3;
      for (const y of [0.4, 0.9, 1.4]) for (const seg of [[[fx0, fz], [fx1, fz]], [[fx0, fz], [fx0, t.z + 1.2]], [[fx1, fz], [fx1, t.z + 1.2]]]) R.lasers.push({ a: [R.ox + seg[0][0], R.oz + seg[0][1]], b: [R.ox + seg[1][0], R.oz + seg[1][1]], y: R.oy + y, on: true });
      for (const [px, pz] of [[fx0, fz], [fx1, fz]]) R.box('metal', px - 0.05, pz - 0.05, px + 0.05, pz + 0.05, 0, 1.6, C(0x30343a));
    }
    for (const [x, z, yaw] of [[-10.3, 1.2, 0.8], [10.3, 1.2, -0.8], [0, 17.4, Math.PI]]) R.cams.push({ x: R.ox + x, y: R.oy + 6.0, z: R.oz + z, yaw, sweep: 0.9, range: 18, fov: 0.55 });
    ceilLights(R, [-7, 0, 7], [2.5, 6, 9.5, 13], 2.2, 0.35, 2.2); R.light(-6, 5.8, 3, 1.3); R.light(6, 5.8, 3, 1.3); R.light(-6, 5.8, 12, 1.2); R.light(6, 5.8, 12, 1.2);
    R.spot('guard', 0, 3, 0, { armed: true, patrol: [[-6, 3], [6, 3], [6, 12], [0, 14], [-6, 12]] }); R.spot('guard', 8, 14, 0, { armed: true, patrol: [[8, 14], [8, 5], [-3, 5], [-8, 13], [0, 11]] }); R.spot('guard', -9, 9, 0, { armed: true, patrol: [[-9, 9], [-9, 15], [3, 15], [3, 9]] });
    R.spot('customer', -2, 3.5, 0); R.spot('customer', 5, 8, 0);
  },
  // ---- 6. Pawn shop: glass counters of watches, rings and gold, guitars and a television on the walls, the broker (who keeps a pistol under the
  // counter), and the safe in the back office where the good pieces are kept --------------------------------------------------------------------------
  pawn(R, v, rnd) {
    const W = 14, D = 11, H = 3.4, wood = C(0x3a2618), top = C(0x121114), gold = C(0xc9a24a);
    R.shell(W, D, H, { floor: C(0xffffff), wall: C(0xd9cfbd), trim: C(0x6a4a20) });
    // An L of glass counters: watches and rings under the glass, a till at the corner.
    const cols = [0xffd34a, 0xf5f5ff, 0xffd34a, 0xff5a3a, 0xffd34a];
    let k = 0;
    const counter = (x, z, sx, sz) => {
      R.slab('prop', x - sx, z - sz, x + sx, z + sz, 0, 0.92, wood, top, true); R.box('prop', x - sx + 0.05, z - sz + 0.05, x + sx - 0.05, z + sz - 0.05, 0.92, 0.95, C(0x1a1a22));
      const gm = glassBox(R, x - sx, z - sz, x + sx, z + sz, 0.95, 1.25), stones = jewels(R, x, z, sx * 2 - 0.16, sz * 2 - 0.14, 0.95, k, { tall: false });
      R.item({ id: 'pcase' + k, type: 'case', x, z, y: 1.05, r: 1.6, label: 'SMASH AND GRAB', dur: 0, value: 500 + Math.round(rnd() * 900), glass: gm, gems: stones, hp: 1, loud: true, sx, sz, h: 1.25 }); k++;
    };
    for (const x of [-4.2, -2.2, -0.2, 1.8]) counter(x, 4.2, 0.95, 0.42);
    for (const z of [5.6, 7.4]) counter(3.4, z, 0.42, 0.85);
    till(R, 3.4, 4.2, 0.95); R.item({ id: 'till', type: 'till', x: 3.4, z: 3.4, y: 1.0, r: 1.8, label: 'EMPTY THE TILL', dur: 2.4, value: 700 + Math.round(rnd() * 900), staff: true });
    // Walls of things people sold: guitars, a television, tools, a rack of bikes.
    for (let q = 0; q < 6; q++) R.put('Ukulele_01', -6.2 + q * 0.75, D - 0.09, Math.PI, { y: 1.35 + (q % 2) * 0.1, s: [1.75, 1.75, 1.5], col: C([0xffffff, 0x8a4a2a, 0xd8a868, 0x6a3a2a][q % 4]) });
    R.put('kite_shield', -1.4, D - 0.1, Math.PI, { y: 1.3 }); R.put('antique_estoc', -0.6, D - 0.1, Math.PI, { y: 1.3 }); R.put('antique_katana_01', -0.1, D - 0.1, Math.PI, { y: 1.5, s: 1.1 }); R.put('baseball_bat', 0.25, D - 0.1, 0, { y: 1.5 });
    R.box('prop', 1.2, D - 0.12, 3.4, D - 0.04, 1.4, 2.66, C(0x0b0c0e)); screen(R, 1.25, D - 0.125, 3.35, D - 0.125, 1.44, 2.62, 0, -1, 0.9);
    rack(R, 'steel_frame_shelves_01', -W / 2 + 0.3, 2.0, Math.PI / 2, [['boombox'], ['television_02', ['Megaphone_01', 1, 0.6]], ['vintage_radio_transceiver', ['cassette_player', 1.2, 0.3]], ['gaming_console', ['brass_goblets', 0.9]], ['suitcase_a']]);
    rack(R, 'steel_frame_shelves_01', -W / 2 + 0.3, 3.3, Math.PI / 2, [['metal_toolbox', 'metal_toolbox'], ['Television_01'], ['brass_pot_01', 'brass_vase_02', 'ceramic_vase_02'], ['Drill_01', 'Drill_01', ['bench_vice_01', 0.8]], ['suitcase_b']]);
    rack(R, 'worn_metal_rack', -W / 2 + 0.35, 4.6, Math.PI / 2, [['ammo_box', 'ammo_box', 'metal_toolbox'], [['classic_laptop', 0.7], 'gamepad'], ['antique_ceramic_vase_01', 'horse_head'], ['chess_set']]);
    rack(R, 'steel_frame_shelves_01', -6.1, 7.0, Math.PI / 2, [['boombox'], ['suitcase_a'], ['television_02', 'brass_vase_01'], ['marble_bust_01', 'lion_head'], []]); R.put('GothicCommode_01', -6.6, 9.4, Math.PI / 2, { solid: true }); R.put('Television_01', -6.6, 9.2, Math.PI / 2, { y: 1.22 }); R.put('vintage_grandfather_clock_01', -5.3, D - 0.35, Math.PI, { solid: true });
    R.put('ArmChair_01', 6.2, 1.8, -2.4, { solid: true }); R.put('treasure_chest', 6.3, 3.4, -Math.PI / 2, { solid: true }); R.put('Barrel_02', 6.5, 4.6, 0, { solid: true }); painting(R, 1, W / 2 - 0.02, 2.0, 5.8, -1, 0, 0.8); painting(R, 9, W / 2 - 0.02, 2.1, 7.4, -1, 0, 0.7); R.put('standing_picture_frame_01', 1.0, 4.3, 0.3, { y: 0.96 });
    // The back office behind a wall with a door, and in it the broker's safe.
    R.box('wall', 4.4, 8.4, 4.6, D, 0, H, C(0xc9bfae), true); R.box('wall', 4.6, 8.4, 5.6, 8.6, 0, H, C(0xc9bfae), true); R.box('wall', 5.6, 8.4, 6.6, 8.6, 2.2, H, C(0xc9bfae));
    R.box('metal', 5.6, 9.9, 6.8, 10.9, 0, 1.2, C(0x2b2e33), true); R.box('metal', 5.9, 9.86, 6.5, 9.9, 0.5, 0.9, gold);
    R.item({ id: 'safe', type: 'safe', x: 6.2, z: 9.4, y: 0.6, r: 1.5, label: 'CRACK THE SAFE', dur: 7, value: 3500 + Math.round(rnd() * 3000), loud: false, obj: null });
    ceilLights(R, [-4, 0, 4], [2.5, 6], 1.6, 0.3, 2.8); R.light(-3, 3.0, 3.5, 1.0); R.light(3, 3.0, 5.5, 1.0); R.light(-3, 3.0, 8.5, 0.8); R.light(6, 3.0, 9.6, 0.5);
    R.cams.push({ x: R.ox - W / 2 + 0.5, y: R.oy + H - 0.3, z: R.oz + 0.5, yaw: 0.7, sweep: 0.6, range: 14, fov: 0.6 });
    // The broker behind the counter (armed), a nephew stacking shelves, and someone selling a ring.
    R.spot('owner', 0.6, 5.4, Math.PI, { armed: true }); R.spot('clerk', -5, 8.6, -Math.PI / 2); R.spot('customer', -1.4, 3.2, 0);
  },
  // ---- 7. Pharmacy: bright aisles, the dispensary at the back behind a counter, and its locked drug safe (worth far more than the till) ---------------------
  pharmacy(R, v, rnd) {
    const W = 16, D = 13, H = 3.4, green = C(0x1f8a4c);
    R.shell(W, D, H, { floor: C(0xffffff), wall: C(0xf2f4f2), trim: green });
    for (const x of [-6, -3.6, -1.2]) gondola(R, x, 2.6, x + 0.6, 8.4, 1.72, 'pharm');
    fridge(R, -7.6, -3.4, D - 0.75, 0.7); shelves(R, -W / 2 + 0.02, 2.4, -W / 2 + 0.38, 9.6, 2.2, 1, 0, 'goods'); for (let k = 0; k < 3; k++) R.put('medical_box', 2.2, 2.45, 0.1 * k, { y: 1.05 + k * 0.1, s: 0.9 }); for (let k = 0; k < 3; k++) chair(R, W / 2 - 0.45, 4.4 + k * 0.75, -Math.PI / 2, C(0x3aa870), 'plastic');
    R.slab('prop', 1.6, 2.0, 6.6, 2.9, 0, 1.05, C(0xe8ece8), C(0x2a2e32), true);                                             // the front counter
    till(R, 4.2, 2.45, 1.05, true); R.item({ id: 'till', type: 'till', x: 4.2, z: 1.5, y: 1.0, r: 1.8, label: 'EMPTY THE TILL', dur: 2.4, value: 800 + Math.round(rnd() * 900), staff: true });
    // The dispensary: a raised counter with glass over it, shelves of boxes behind, and the safe.
    R.slab('prop', 0.8, 8.2, 7.6, 9.0, 0, 1.15, C(0xf2f4f2), C(0x2a2e32), true); glassBox(R, 0.8, 8.5, 7.6, 8.6, 1.15, 2.2);
    R.box('prop', 0.8, 8.0, 7.6, 8.2, 2.2, 2.6, green); sign(R, 'PRESCRIPTIONS', 4.2, 2.23, 8.0, 3.2, 0.34, 0, -1, { fg: '#ffffff', bg: '#14713c' });
    shelves(R, 0.85, D - 0.4, 6.5, D - 0.02, 2.5, 0, -1, 'pharm'); shelves(R, W / 2 - 0.4, 9.2, W / 2 - 0.02, 10.6, 2.5, -1, 0, 'pharm');
    safe(R, 6.6, 10.8, 7.7, 11.9, 1.4);
    R.item({ id: 'safe', type: 'safe', x: 7.0, z: 10.2, y: 0.7, r: 1.6, label: 'OPEN THE DRUG SAFE', dur: 8, value: 5000 + Math.round(rnd() * 4000), loud: false, obj: null });
    R.box('wall', 0.6, 8.2, 0.8, 10.5, 0, 1.15, C(0xe0e4e0), true);                                                               // (the end of the dispensary counter; the way behind is round it)
    ceilLights(R, [-5, -1.5, 2, 5.5], [2.4, 5.4, 8.6, 11.4], 1.8, 0.3, 3.4); R.light(-4, 3.0, 4, 1.1); R.light(4, 3.0, 4, 1.1); R.light(-4, 3.0, 10, 1.0); R.light(4, 3.0, 10.5, 1.0);
    for (const [x, z, yaw] of [[-W / 2 + 0.5, 0.5, 0.7], [W / 2 - 0.5, D - 0.5, -2.4]]) R.cams.push({ x: R.ox + x, y: R.oy + H - 0.3, z: R.oz + z, yaw, sweep: 0.7, range: 16, fov: 0.6 });
    // The pharmacist at the dispensary, a cashier, a security guard by the door, two customers.
    R.spot('clerk', 4.2, 3.6, Math.PI); R.spot('teller', 4.6, 10.2, Math.PI);
    R.spot('guard', -2.2, 1.2, 0.4, { armed: true, post: true });
    R.spot('customer', -4.8, 5.0, 0, { aisle: true }); R.spot('customer', -2.4, 7.0, 0, { aisle: true });
  },
  // ---- 9. Liquor store: walls of bottles, a chilled room of beer, the counter (the clerk keeps a shotgun under it), and the safe in the back office -----------
  liquor(R, v, rnd) {
    const W = 13, D = 10, H = 3.2, wine = C(0x6a1420);
    R.shell(W, D, H, { floor: C(0xffffff), wall: C(0xe8e0d0), trim: wine });
    const dark = C(0x6a4a30); shelves(R, -W / 2 + 0.02, 1.0, -W / 2 + 0.42, D - 1.2, 2.55, 1, 0, 'wines', dark); for (const x of [-3.4, -1.4]) gondola(R, x, 2.6, x + 0.7, 7.4, 1.38, 'wines', dark);
    fridge(R, 0.6, 3.4, D - 0.75, 0.7); for (const [x, z] of [[-5.9, 9.3], [-5.1, 9.45], [6.0, 0.6]]) R.put('wine_barrel_01', x, z, x, { solid: true }); ['wine_bordeaux', 'wine_burgundy', 'wine_champagne', 'wine_alsace'].forEach((n, k) => R.put(n, 5.86 + (k % 2) * 0.28, 0.48 + (k >> 1) * 0.24, 0, { y: 0.89 })); stores(R, -4.4, 8.9, 2, ['wooden_crate_01'], 0.3);
    for (const [x, k] of [[-3.05, 0], [-1.05, 1]]) for (let i = 0; i < 9; i++) R.put(['wine_bordeaux', 'wine_burgundy', 'wine_alsace', 'wine_champagne'][(i + k) % 4], x + (i % 2 ? 0.12 : -0.12), 3.0 + i * 0.5, 0, { y: 1.41 });
    R.slab('prop', 2.0, 1.6, 6.2, 2.6, 0, 1.05, wine, C(0x2a2622), true); till(R, 4.4, 2.1, 1.05);
    R.item({ id: 'till', type: 'till', x: 4.4, z: 1.4, y: 1.05, r: 1.9, label: 'EMPTY THE TILL', dur: 2.6, value: 700 + Math.round(rnd() * 1000), staff: true });
    shelves(R, 2.0, 3.96, 6.2, 4.3, 2.55, 0, -1, 'wines', dark);                     // the spirits behind the counter
    R.box('wall', 3.8, 6.4, 4.2, 6.6, 0, H, C(0xd8d0c0), true); R.box('wall', 5.3, 6.4, 6.5, 6.6, 0, H, C(0xd8d0c0), true); staffDoor(R, 4.2, 6.4, 5.3, 6.6, 1, C(0xd8d0c0)); R.box('wall', 3.6, 6.4, 3.8, D, 0, H, C(0xd8d0c0), true);            // the back office, and its door
    safe(R, 4.6, 8.4, 5.6, 9.4, 1.1);
    R.item({ id: 'safe', type: 'safe', x: 5.1, z: 7.9, y: 0.6, r: 1.6, label: 'CRACK THE SAFE', dur: 7, value: 2500 + Math.round(rnd() * 2500), loud: false, obj: null });
    ceilLights(R, [-3.5, 0, 3.5], [2.4, 5.5, 8.2]); R.light(-3, 2.9, 3, 1); R.light(3, 2.9, 3, 1); R.light(-3, 2.9, 7.5, 0.9); R.light(5, 2.9, 8, 0.5);
    R.cams.push({ x: R.ox + W / 2 - 0.5, y: R.oy + H - 0.3, z: R.oz + 0.5, yaw: -0.7, sweep: 0.6, range: 13, fov: 0.6 });
    R.spot('clerk', 4.4, 3.2, Math.PI, { armed: true }); R.spot('customer', -2.4, 4.0, 0, { aisle: true }); R.spot('customer', 1.6, 8.0, 0, { aisle: true });
  },
  // ---- A gun shop: rifles and shotguns on racks up the back wall, pistols under the glass of the long counter, boxes of ammunition on shelves, targets
  // on a board, a door to the range behind. The owner behind the counter is armed. You buy at the counter (heist.js, life.js), or rob the till and the safe.
  guns(R, v, rnd) {
    const W = 14, D = 11, H = 3.4, dark = C(0x1c1d20), steel = C(0x3a3d42), wood = C(0x5a3a22), olive = C(0x4b5438), board = C(0x7a5a3a);
    R.shell(W, D, H, { floor: C(0xffffff), wall: C(0xd9d4c8), trim: C(0x8a1a14) });
    // The back wall: a pegboard, and the long guns on it in rows (each a barrel, a body and a stock).
    R.box('wood', -W / 2 + 0.6, D - 0.12, W / 2 - 0.6, D - 0.05, 0.9, 3.0, board);
    const wall = [['rifle', 'sniper', 'shotgun'], ['smg', 'rifle', 'launcher'], ['sniper', 'shotgun', 'rifle']];
    { const put = {}; wall.forEach((row, r) => { for (let k = 0; k < 9; k++) { const n = row[k % 3], x = -W / 2 + 1.55 + k * 1.2, y = 2.6 - r * 0.6; if (x > W / 2 - 1.2) continue; (put[n] = put[n] || []).push([x, y, D - 0.2, 0, -Math.PI / 2, 0]); for (const u of [-0.22, 0.22]) R.box('metal', x + u - 0.008, D - 0.22, x + u + 0.008, D - 0.12, y - 0.075, y - 0.06, steel); R.box('prop', x - 0.09, D - 0.125, x + 0.09, D - 0.118, y - 0.22, y - 0.15, C(0xf2efe6)); } }); for (const [n, list] of Object.entries(put)) copies(R, GUN_MODELS[n](), list); }          // (the game's own guns, on hooks with their price cards)
    // The counter: glass on top, pistols on velvet inside; the till.
    R.slab('prop', -5, 6.6, 4, 7.4, 0, 0.95, dark, C(0x2a2622), true);
    glassBox(R, -5, 6.6, 4, 7.4, 0.95, 1.12);
    R.box('prop', -4.9, 6.7, 3.9, 7.3, 0.95, 0.96, C(0x5a1418));
    { const p = [], r = [], k = []; for (let i = 0; i < 15; i++) { const x = -4.6 + i * 0.48; if (i < 6) p.push([x, 0.985, 7.0, 0, 0.5, Math.PI / 2]); else if (i < 11) r.push([x, 0.985, 7.0, 0, 0.5, Math.PI / 2]); else k.push([x, 0.975, 7.0, 0, 0.6, Math.PI / 2]); } copies(R, GUN_MODELS.pistol(), p); copies(R, GUN_MODELS.revolver(), r); copies(R, GUN_MODELS.knife(), k); }
    till(R, 3.0, 7.0, 1.12);
    R.item({ id: 'till', type: 'till', x: 3.0, z: 6.0, y: 1.1, r: 1.9, label: 'EMPTY THE TILL', dur: 2.6, value: 1400 + Math.round(rnd() * 1800), staff: true });
    // Ammunition: shelves of boxes down the left wall; targets on a board on the right.
    rack(R, 'worn_metal_rack', -W / 2 + 0.38, 2.0, Math.PI / 2, [['ammo_box', 'ammo_box', 'ammo_box'], ['ammo_box', 'ammo_box', 'ammo_box'], ['ammo_box', 'metal_toolbox'], ['ammo_box', 'ammo_box']]); rack(R, 'worn_metal_rack', -W / 2 + 0.38, 3.5, Math.PI / 2, [['metal_toolbox', 'ammo_box'], ['ammo_box', 'ammo_box', 'ammo_box'], ['ammo_box', 'ammo_box', 'ammo_box'], ['Megaphone_01', 'ammo_box']]); shelves(R, -W / 2 + 0.02, 4.4, -W / 2 + 0.42, 7.4, 2.2, 1, 0, 'parts', olive);
    stores(R, 5.9, 5.6, 4, ['wooden_crate_01', 'ammo_box'], 0.55); chair(R, 5.9, 2.0, -Math.PI / 2, null, 'easy');
    R.box('wood', W / 2 - 0.08, 2.0, W / 2 - 0.04, 5.6, 1.0, 2.6, board);
    for (let i = 0; i < 4; i++) { const z = 2.4 + i * 0.85; R.box('prop', W / 2 - 0.1, z - 0.3, W / 2 - 0.08, z + 0.3, 1.25, 2.3, C(0xf0ece2)); for (let q = 0; q < 5; q++) { const m = new THREE.Mesh(new THREE.CircleGeometry(0.27 - q * 0.05, 36), new THREE.MeshStandardMaterial({ color: q % 2 ? 0xf0ece2 : q === 4 ? 0xb01a14 : 0x1a1a1c, roughness: 0.9 })); m.rotation.y = -Math.PI / 2; m.position.set(R.ox + W / 2 - 0.103 - q * 0.002, R.oy + 1.78, R.oz + z); m.castShadow = false; R.loose.push(m); } }
    // The door to the range, and the back office with the safe.
    R.box('metal', -1.0, D - 0.06, 0.4, D, 0, 2.2, C(0x4a4d52));
    R.box('wall', 4.6, 7.6, 4.8, D, 0, H, C(0xcfc9bc), true); R.box('wall', 4.8, 7.6, 6.0, 7.8, 0, H, C(0xcfc9bc), true);
    safe(R, 5.6, D - 1.2, 6.6, D - 0.2, 1.1);
    R.item({ id: 'safe', type: 'safe', x: 6.1, z: D - 1.9, y: 0.6, r: 1.6, label: 'CRACK THE SAFE', dur: 8, value: 3200 + Math.round(rnd() * 3200), loud: false, obj: null });
    ceilLights(R, [-4, -0.5, 3], [2.5, 5.5, 8.5], 1.2, 0.22, 3.0); R.light(-3, 3.1, 3, 1); R.light(3, 3.1, 3, 1); R.light(-1, 3.1, 8.5, 1); R.light(5.6, 3.1, 9.6, 0.4);
    R.cams.push({ x: R.ox + W / 2 - 0.5, y: R.oy + H - 0.3, z: R.oz + 0.5, yaw: -0.7, sweep: 0.6, range: 14, fov: 0.6 });
    R.spot('owner', -0.5, 8.1, Math.PI, { armed: true }); R.spot('clerk', 2.4, 8.1, Math.PI); R.spot('customer', -3.5, 4.0, 0, { aisle: true }); R.spot('customer', 2.5, 3.2, Math.PI, { aisle: true });
  },
  // ---- A clothing store: rails of shirts, jackets and dresses on the floor, folded jeans and jumpers on the shelves, a wall of caps and hats, a long
  // mirror, two fitting rooms at the back; the counter by the door with its till, and the back office's safe. You can buy things here (heist.js, life.js),
  // or rob it.
  clothes(R, v, rnd) {
    const W = 16, D = 12, H = 3.4, black = C(0x141416), oak = C(0xb48a5a), steel = C(0xb9bec4);
    R.shell(W, D, H, { floor: C(0xffffff), wall: C(0xf1eee8), trim: black });
    const COLS = [0x1f2a44, 0xe8e2d4, 0x7a1e22, 0x2f4a32, 0x9a8a70, 0x1a1a1c, 0xc7b39a, 0x4a6a8a, 0xb24a2a, 0x6a6e74, 0xd8c7a2, 0x2b3a5c];
    const garment = () => C(COLS[(rnd() * COLS.length) | 0]);
    // Rails: a steel bar on two posts, garments hanging from it (each a jacket, a shirt or a dress, side on), their hems at different heights.
    for (const z of [4.2, 6.6, 9.0]) { if (z < 8) rail(R, -6.2, -2.2, z, COLS, rnd); rail(R, 0.0, 4.0, z, COLS, rnd); }          // (none in front of the office door)
    // The shelves along the left wall: folded jeans and jumpers in stacks.
    shelves(R, -W / 2 + 0.02, 2.0, -W / 2 + 0.42, D - 3.4, 2.5, 1, 0, 'folded', oak);
    // The wall of caps and hats on the right, above a low cabinet.
    R.box('wood', W / 2 - 0.5, 4.5, W / 2 - 0.05, 8.6, 0, 0.9, oak, true);
    for (const y of [1.3, 1.65, 2.0]) for (let z = 4.7; z < 8.5; z += 0.36) { const c = garment(); R.drum('prop', W / 2 - 0.18, z, 0.1, y, y + 0.08, c, true, 12); R.box('prop', W / 2 - 0.32, z - 0.06, W / 2 - 0.2, z + 0.06, y, y + 0.012, c); }
    // A long mirror, and two fitting rooms at the back (curtains drawn across them).
    R.box('metal', -1.2, D - 0.12, 0.6, D - 0.05, 0.1, 2.3, C(0xe8eef2));
    for (const x of [3.2, 5.4]) { R.box('wall', x - 0.05, D - 2.0, x + 0.05, D, 0, 2.4, C(0xe2ddd4), true); R.box('prop', x + 0.05, D - 2.0, x + 2.15, D - 1.95, 0.15, 2.3, C(0x7a1e22)); }
    R.box('wall', 7.55, D - 2.0, 7.65, D, 0, 2.4, C(0xe2ddd4), true);
    // Two shop dummies in the window.
    for (const [x, f] of [[-5.9, 0.4], [-5.0, -0.3], [5.0, 0.2], [5.9, -0.5]]) dummy(R, x, 0.75, Math.PI + f, garment());
    R.put('Ottoman_01', -1.1, 5.4, 0, { solid: true }); rug(R, -2.0, 2.0, 1.4, 3.4, C(0x6a5a4a)); painting(R, 10, W / 2 - 0.02, 2.0, 3.4, -1, 0, 0.8);
    // The counter by the door, the till; the bags and the tissue paper.
    R.slab('prop', 3.0, 1.6, 7.0, 2.5, 0, 1.0, black, oak, true); till(R, 5.6, 2.05, 1.0);
    R.item({ id: 'till', type: 'till', x: 5.6, z: 1.3, y: 1.0, r: 1.9, label: 'EMPTY THE TILL', dur: 2.4, value: 900 + Math.round(rnd() * 1400), staff: true });
    for (let i = 0; i < 4; i++) R.box('prop', 3.3 + i * 0.25, 2.1, 3.5 + i * 0.25, 2.35, 1.0, 1.32, C(i % 2 ? 0xf2efe8 : 0x141416));
    // The back office (its door on the left), and the safe.
    R.box('wall', -7.9, D - 3.2, -4.4, D - 3.0, 0, H, C(0xe2ddd4), true); R.box('wall', -3.4, D - 3.2, -3.2, D, 0, H, C(0xe2ddd4), true); R.box('wall', -4.4, D - 3.2, -3.4, D - 3.0, 2.2, H, C(0xe2ddd4));
    safe(R, -7.5, D - 1.2, -6.5, D - 0.2, 1.1);
    R.item({ id: 'safe', type: 'safe', x: -7.0, z: D - 1.9, y: 0.6, r: 1.6, label: 'CRACK THE SAFE', dur: 7, value: 2600 + Math.round(rnd() * 2600), loud: false, obj: null });
    ceilLights(R, [-5, -1.5, 2, 5.5], [2.6, 5.6, 8.6], 1.2, 0.22, 3.2); R.light(-4, 3.1, 3, 1); R.light(3, 3.1, 3, 1); R.light(-4, 3.1, 8, 0.9); R.light(4, 3.1, 8, 0.9); R.light(-6, 3.1, D - 1.5, 0.45);
    R.cams.push({ x: R.ox + W / 2 - 0.5, y: R.oy + H - 0.3, z: R.oz + 0.5, yaw: -0.7, sweep: 0.6, range: 14, fov: 0.6 });
    R.spot('clerk', 5.0, 3.1, Math.PI); R.spot('customer', -4.2, 5.4, 0, { aisle: true }); R.spot('customer', 2.0, 7.8, Math.PI, { aisle: true }); R.spot('customer', -0.4, 10.6, 0, { aisle: true });
  },
  // ---- 10. Electronics store: a bright white hall, tables of phones, laptops and watches under glass (smash and grab), a wall of televisions, two tills, a
  // guard at the door, and the stockroom at the back with its safe ---------------------------------------------------------------------------------------
  electronics(R, v, rnd) {
    const W = 26, D = 18, H = 4.2, blue = C(0x1a5aa8), white = C(0xf4f6f8);
    R.shell(W, D, H, { floor: C(0xffffff), floorS: 2.4, wall: white, trim: blue, ceil: C(0xf6f8fa) });
    const SCREEN = new THREE.MeshStandardMaterial({ color: 0x0a0c10, emissive: 0x6ab4ff, emissiveIntensity: 0.9, roughness: 0.15, metalness: 0.3 });
    SCREEN.emissiveMap = R.art[1]; const CASEM = new THREE.MeshStandardMaterial({ color: 0x9aa0a6, metalness: 0.8, roughness: 0.35 }); let k = 0;
    const table = (x, z, value, grab) => {
      R.slab('prop', x - 1.1, z - 0.55, x + 1.1, z + 0.55, 0, 0.85, white, C(0xe6e8ea), true);
      const gm = glassBox(R, x - 1.1, z - 0.55, x + 1.1, z + 0.55, 0.88, 1.28);
      const list = [], solid = []; for (let i = 0; i < 4; i++) {
        const px = R.ox + x - 0.75 + i * 0.5, oy = R.oy + 0.895, oz = R.oz + z;
        if (grab === 'laptops') { const lid = g => g.rotateX(-0.3).translate(px, oy + 0.118, oz - 0.09); list.push(lid(new THREE.PlaneGeometry(0.315, 0.195).translate(0, 0, 0.0045))); solid.push(lid(new THREE.BoxGeometry(0.33, 0.215, 0.006)), new THREE.BoxGeometry(0.33, 0.014, 0.23).translate(px, oy, oz + 0.055)); list.push(new THREE.PlaneGeometry(0.29, 0.1).rotateX(-Math.PI / 2).translate(px, oy + 0.0078, oz + 0.02)); list[list.length - 1].attributes.uv.array.fill(0.002); }
        else { const up = g => g.rotateX(-0.6).translate(px, oy + 0.085, oz); list.push(up(new THREE.PlaneGeometry(0.071, 0.152).translate(0, 0, 0.0048))); solid.push(up(new RoundedBoxGeometry(0.076, 0.158, 0.008, 2, 0.004)), new THREE.CylinderGeometry(0.03, 0.036, 0.012, 24).translate(px, oy, oz - 0.02), new THREE.CylinderGeometry(0.006, 0.006, 0.07, 10).translate(px, oy + 0.035, oz - 0.02)); }
      }
      for (const g of list) { g.translate(-(R.ox + x), 0, -(R.oz + z)); g.rotateY(Math.PI); g.translate(R.ox + x, 0, R.oz + z); } for (const g of solid) { g.translate(-(R.ox + x), 0, -(R.oz + z)); g.rotateY(Math.PI); g.translate(R.ox + x, 0, R.oz + z); }          // (they face the door)
      const cases = new THREE.Mesh(mergeGeoms(solid.map(g => g.index ? g.toNonIndexed() : g)), CASEM); cases.castShadow = true;
      const dev = new THREE.Mesh(mergeGeomsUV(list), SCREEN); dev.add(cases); R.loose.push(dev);
      R.item({ id: 'case' + k++, type: 'case', x, z, y: 1.0, r: 1.7, label: 'SMASH AND GRAB', grab: 'GRAB THE ' + grab.toUpperCase(), dur: 0, value, glass: gm, gems: dev, hp: 1, loud: true, sx: 1.1, sz: 0.55, h: 1.28 });
    };
    for (const z of [4.5, 8, 11.5]) for (const x of [-8, -3, 3, 8]) table(x, z, 1200 + Math.round(rnd() * 1800), (x + z) % 2 ? 'laptops' : 'phones');
    for (let i = 0; i < 6; i++) { const x = -W / 2 + 2 + i * 2.2; R.box('prop', x - 1.0, 0.05, x + 1.0, 0.12, 1.4, 2.6, C(0x0c0c0e)); screen(R, x - 0.96, 0.125, x + 0.96, 0.125, 1.44, 2.56, 0, 1, 1.0); }   // a wall of televisions by the door
    R.slab('prop', 4, 14, 11, 15, 0, 1.05, blue, C(0x1a1c20), true);
    for (const x of [5.5, 9.5]) { till(R, x, 14.5, 1.05, true); R.item({ id: 'till' + x, type: 'till', x, z: 13.5, y: 1.05, r: 1.9, label: 'EMPTY THE TILL', dur: 2.2, value: 1200 + Math.round(rnd() * 1200), staff: true }); }
    R.box('wall', -W / 2, 15.6, -2, 15.8, 0, H, C(0xe2e6ea), true); R.box('wall', -2, 15.6, -0.6, 15.8, 2.4, H, C(0xe2e6ea));                  // the stockroom (a door in its wall)
    for (const x of [-8.6, -7.0, -5.4]) rack(R, 'steel_frame_shelves_01', x, D - 0.35, Math.PI, [['cardboard_box_01'], ['television_02', 'gaming_console'], ['cardboard_box_01'], ['classic_laptop', 'boombox'], ['cardboard_box_01']]); stores(R, -3.1, 17.45, 3, ['cardboard_box_01'], 0.3);          // the stock
    shelves(R, W / 2 - 0.42, 3, W / 2 - 0.02, 12.6, 2.2, -1, 0, 'parts', white); for (const z of [4.4, 6.2, 8.0, 9.8, 11.6]) R.put(['boombox', 'television_02', 'Television_01', 'boombox', 'vintage_radio_transceiver'][(z * 5 | 0) % 5], W / 2 - 0.24, z, -Math.PI / 2, { y: 2.24, s: 0.9 }); for (const x of [-5.5, 0, 5.5]) { R.box('prop', x - 1.1, 12.6, x + 1.1, 13.2, 0, 0.42, white, true); R.put('gamepad', x - 0.4, 12.9, 0.3, { y: 0.42 }); R.put('gaming_console', x + 0.4, 12.9, 0, { y: 0.42 }); }
    safe(R, -11.6, 16.6, -10.4, 17.8, 1.3);
    R.item({ id: 'safe', type: 'safe', x: -11.0, z: 16.1, y: 0.7, r: 1.4, label: 'CRACK THE STOCKROOM SAFE', dur: 8, value: 6000 + Math.round(rnd() * 4000), loud: false, obj: null });
    ceilLights(R, [-9, -3, 3, 9], [3, 7, 11, 14.5], 2.0, 0.3, 3.4); R.light(-7, H - 0.3, 5, 1.2); R.light(7, H - 0.3, 5, 1.2); R.light(-7, H - 0.3, 12, 1.1); R.light(7, H - 0.3, 12, 1.1);
    for (const [x, z, yaw] of [[-W / 2 + 0.5, 0.5, 0.7], [W / 2 - 0.5, 0.5, -0.7], [W / 2 - 0.5, D - 0.5, -2.4]]) R.cams.push({ x: R.ox + x, y: R.oy + H - 0.3, z: R.oz + z, yaw, sweep: 0.7, range: 18, fov: 0.6 });
    R.spot('guard', 2.6, 1.6, 0.3, { armed: true, post: true }); R.spot('clerk', 5.5, 15.4, Math.PI); R.spot('clerk', 9.5, 15.4, Math.PI);
    for (const [x, z] of [[-8, 6.2], [3, 9.8], [8, 2.8], [-3, 13.2]]) R.spot('customer', x, z, 0, { aisle: true });
  },
  // ---- 11. Cash exchange: a small waiting room, three tellers behind a counter of bulletproof glass (each with a drawer of cash), the gold buyer's back room
  // with a safe of bullion and cash, two guards ------------------------------------------------------------------------------------------------------------
  exchange(R, v, rnd) {
    const W = 16, D = 13, H = 3.4, gold = C(0xc9a24a), green = C(0x1e5a3a);
    R.shell(W, D, H, { floor: C(0xffffff), wall: C(0xe6e2d6), trim: green });
    for (const x of [-5.6, -3.9]) R.put('painted_wooden_bench', x, 0.75, 0, { solid: true }); R.put('metal_trash_can', -6.9, 0.7, 0, { solid: true }); painting(R, 8, -W / 2 + 0.02, 2.0, 2.8, 1, 0, 0.9); painting(R, 0, W / 2 - 0.02, 2.0, 2.8, -1, 0, 0.9); for (const x of [-2, 2]) desk(R, x, 7.9, 0, screen); shelves(R, -7.96, 6.6, -7.6, 8.8, 2.2, 1, 0, 'books'); R.put('drawer_cabinet', 7.3, 8.6, Math.PI, { solid: true });                                           // benches to wait on
    R.slab('prop', -W / 2, 5.2, W / 2 - 1.5, 6.0, 0, 1.1, green, C(0x2a2a26), true); glassBox(R, -W / 2 + 0.1, 5.5, W / 2 - 1.5, 5.6, 1.1, H - 0.2);     // the counter and its glass
    for (const x of [W / 2 - 1.5, W / 2 - 0.06]) R.box('metal', x, 5.5, x + 0.06, 5.6, 0, H - 0.2, gold); R.box('metal', W / 2 - 1.5, 5.5, W / 2, 5.6, 2.15, 2.21, gold); glassBox(R, W / 2 - 1.44, 5.52, W / 2 - 0.06, 5.58, 2.21, H - 0.2);
    glassBox(R, W / 2 - 0.12, 5.62, W / 2 - 0.08, 6.95, 0.04, 2.12); for (const y of [0.04, 1.05, 2.09]) R.box('metal', W / 2 - 0.13, 5.62, W / 2 - 0.07, 6.95, y, y + 0.05, gold);          // the staff's glass door at the end of it, folded back against the wall
    for (const x of [-4, 0, 4]) { till(R, x, 5.82, 1.1, true); R.item({ id: 'drawer' + x, type: 'drawer', x, z: 4.4, y: 1.1, r: 1.8, label: 'TELLER: EMPTY THE DRAWER', dur: 3, value: 2500 + Math.round(rnd() * 2500), staff: true }); R.box('prop', x - 0.4, 5.15, x + 0.4, 5.2, 0.9, 1.0, gold); }
    R.box('wall', -W / 2, 9.0, 3.4, 9.2, 0, H, C(0xd6d2c6), true); R.box('wall', 4.8, 9.0, W / 2, 9.2, 0, H, C(0xd6d2c6), true); R.box('wall', 3.4, 9.0, 4.8, 9.2, 2.3, H, C(0xd6d2c6));     // the back room
    R.slab('prop', -6, 11.2, -1, 12.2, 0, 0.95, C(0x2a2a2e), C(0x1a1a1c), true);
    const heap = pile(R, -3.5, 0.95, 11.7, true);
    R.item({ id: 'gold', type: 'art', x: -3.5, z: 10.6, y: 1.0, r: 1.6, label: 'TAKE THE GOLD', dur: 3, value: 9000 + Math.round(rnd() * 6000), obj: heap, loud: false });
    safe(R, 5.4, 11.4, 6.8, 12.8, 1.6);
    R.item({ id: 'safe', type: 'safe', x: 6.1, z: 10.8, y: 0.8, r: 1.6, label: 'CRACK THE SAFE', dur: 9, value: 8000 + Math.round(rnd() * 6000), loud: false, obj: null });
    ceilLights(R, [-5, 0, 5], [2.5, 7.5, 11]); R.light(-4, 3.0, 2.5, 1.0); R.light(4, 3.0, 2.5, 1.0); R.light(0, 3.0, 7.5, 1.0); R.light(-3, 3.0, 11, 0.9); R.light(5, 3.0, 11, 0.7);
    for (const [x, z, yaw] of [[-W / 2 + 0.5, 0.5, 0.7], [W / 2 - 0.5, 8.6, -2.2], [-W / 2 + 0.5, D - 0.5, 2.4]]) R.cams.push({ x: R.ox + x, y: R.oy + H - 0.3, z: R.oz + z, yaw, sweep: 0.6, range: 14, fov: 0.6 });
    for (const x of [-4, 0, 4]) R.spot('teller', x, 6.6, Math.PI);
    R.spot('guard', 5.6, 2.0, -0.4, { armed: true, post: true }); R.spot('guard', 0, 10.4, 0, { armed: true, patrol: [[-5, 10.4], [6, 10.4]] });
    R.spot('customer', -5.2, 1.4, 0); R.spot('customer', 0, 3.6, 0);
  },
  // ---- 12. Art gallery: two long white rooms, paintings on every wall (each worth tens of thousands, lifted off its hooks), sculptures on plinths, a
  // security room to switch the cameras off, guards walking the rooms ------------------------------------------------------------------------------------
  gallery(R, v, rnd) {
    const W = 30, D = 22, H = 6, oak = C(0x6a4a2a);
    R.shell(W, D, H, { floor: C(0xffffff), floorS: 2.6, wall: C(0xf4f2ee), trim: oak, ceil: C(0xf6f4f0) });
    R.box('wall', -W / 2, 11, -3, 11.3, 0, H, C(0xf0eee8), true); R.box('wall', 3, 11, W / 2, 11.3, 0, H, C(0xf0eee8), true);              // the two rooms, an arch between
    const names = ['CLIFF WALK AT POURVILLE', 'GRAPES, LEMONS, PEARS AND APPLES', 'THE BAY OF MARSEILLE', 'WATER LILIES', 'THE HERRING NET', 'SELF-PORTRAIT', 'PARIS STREET; RAINY DAY', 'THE BEDROOM'];
    const spots = [[-W / 2 + 0.06, 4, 1], [-W / 2 + 0.06, 8, 1], [W / 2 - 0.06, 4, -1], [W / 2 - 0.06, 8, -1], [-W / 2 + 0.06, 15, 1], [-W / 2 + 0.06, 19, 1], [W / 2 - 0.06, 15, -1], [W / 2 - 0.06, 19, -1]];
    spots.forEach(([x, z, s], i) => {
      const m = painting(R, i, s > 0 ? -W / 2 + 0.01 : W / 2 - 0.01, 2.35, z, s, 0, [1.7, 1.6, 1.8, 2.0, 1.7, 1.5, 2.0, 1.7][i]), side = 0.55 + paintingWide(i, 1.7) / 2; R.box('prop', s > 0 ? -W / 2 : W / 2 - 0.012, z + side - 0.12, s > 0 ? -W / 2 + 0.012 : W / 2, z + side + 0.12, 1.35, 1.52, C(0xfafaf6));          // (and its label)
      R.box('emit', x + s * 0.6 - 0.05, z - 0.3, x + s * 0.6 + 0.05, z + 0.3, H - 0.2, H - 0.15, C(0xfff0d0).multiplyScalar(2));
      R.item({ id: 'art' + i, type: 'art', x: x + s * 0.9, z, y: 2.0, r: 1.5, label: 'LIFT ' + names[i], dur: 2.6, value: 12000 + Math.round(rnd() * 22000), obj: m, loud: true });
    });
    // Sculptures on plinths down the middle of each room.
    for (const [x, z] of [[-5, 5.5], [5, 5.5], [-5, 16.5], [5, 16.5]]) { R.drum('prop', x, z, 0.42, 0, 1.1, C(0xf0ece4), true, 32); const [n, sc] = [['horse_head', 1.5], ['bronze_shark_statue', 1.1], ['bull_head', 1.6], ['lion_head', 1.5]][(x > 0 ? 1 : 0) + (z > 10 ? 2 : 0)], g = single(R, n, { s: sc, f: Math.PI, col: C(0x9a6a3a), metal: true, rough: 0.38 }); g.position.set(R.ox + x, R.oy + 1.1, R.oz + z); R.loose.push(g);
      R.item({ id: 'sc' + x + z, type: 'art', x, z, y: 1.4, r: 1.2, label: 'TAKE THE BRONZE', dur: 2.4, value: 6000 + Math.round(rnd() * 6000), obj: g, loud: true }); }
    for (const [k, x, z, f] of [[8, -8, 10.98, -1], [9, 8, 10.98, -1], [10, -9, 11.32, 1], [11, 9, 11.32, 1], [2, -9, D - 0.02, -1], [6, 9, D - 0.02, -1]]) painting(R, k, x, 2.4, z, 0, f, 1.7); for (const [x, z] of [[0, 5.5], [0, 16.5]]) { R.put('Ottoman_01', x - 0.55, z, 0, { solid: true }); R.put('Ottoman_01', x + 0.55, z, 0, { solid: true }); } R.put('marble_bust_01', -2.2, D - 0.9, Math.PI, { y: 1.1, s: 1.4 }); R.put('marble_bust_01', 2.2, D - 0.9, Math.PI, { y: 1.1, s: 1.4 }); for (const x of [-2.2, 2.2]) R.drum('prop', x, D - 0.9, 0.32, 0, 1.1, C(0xf0ece4), true, 32);          // (more pictures on the walls that face you, and somewhere to sit)
    R.box('wall', 9, 0.1, 9.3, 1.7, 0, H, C(0xe6e2da), true); R.box('wall', 9, 2.8, 9.3, 3.2, 0, H, C(0xe6e2da), true); staffDoor(R, 9, 1.7, 9.3, 2.8, 1, C(0xe6e2da)); R.box('wall', 9, 3.2, W / 2, 3.5, 0, H, C(0xe6e2da), true);                    // the security room, front right
    R.box('prop', 12.4, 0.3, 13.6, 0.9, 0, 1.6, C(0x24272c), true); R.box('emit', 12.5, 0.9, 13.5, 0.95, 0.9, 1.5, C(0x7fe3a8).multiplyScalar(1.6));
    R.item({ id: 'panel', type: 'panel', x: 13.0, z: 1.6, y: 1.2, r: 1.5, label: 'SWITCH OFF THE SECURITY', dur: 6, value: 0, loud: false });
    ceilLights(R, [-9, -3, 3, 9], [3, 8, 14, 19], 2.4, 0.3, 2.6); R.light(-8, H - 0.4, 6, 1.3); R.light(8, H - 0.4, 6, 1.3); R.light(-8, H - 0.4, 17, 1.3); R.light(8, H - 0.4, 17, 1.3);
    for (const [x, z, yaw] of [[-W / 2 + 0.5, 0.5, 0.7], [W / 2 - 0.5, 4, -0.8], [-W / 2 + 0.5, D - 0.5, 2.4], [W / 2 - 0.5, D - 0.5, -2.4]]) R.cams.push({ x: R.ox + x, y: R.oy + H - 0.4, z: R.oz + z, yaw, sweep: 0.8, range: 18, fov: 0.6 });
    R.spot('guard', 0, 3, 0, { armed: true, patrol: [[-10, 3], [10, 6], [0, 9]] }); R.spot('guard', 0, 15, 0, { armed: true, patrol: [[-10, 14], [10, 14], [10, 20], [-10, 20]] }); R.spot('guard', 6, 1.5, 0, { armed: true, post: true });
    R.spot('owner', -2, 9.5, 0); for (const [x, z] of [[-9, 6], [8, 17], [-8, 18]]) R.spot('customer', x, z, 0);
  },
  // ---- 8. Casino: a gaming floor (rows of lit slot machines, card tables with the chips on them), the cashier's cage, and the count room behind it with its
  // vault. The pit boss carries the key card; the guards are many and they shoot. ---------------------------------------------------------------------------
  casino(R, v, rnd) {
    const W = 50, D = 42, H = 8, red = C(0x6a0d18), gold = C(0xc9a24a), felt = C(0x0e5a34), steel = C(0x6e7378);
    R.shell(W, D, H, { floor: C(0xffffff), floorS: 3, wall: C(0x2a0e14), trim: gold, ceil: C(0x1a0a0e) });
    rug(R, -20, 3, 20, 26, C(0x4a0c1a));
    // Slot machines: four rows down each side, their screens glowing.
    { const list = []; for (const s of [-1, 1]) for (let r = 0; r < 4; r++) for (let q = 0; q < 7; q++) { const x = s * (14 + r * 2.4), z = 4 + q * 2.6; list.push([x, z, Math.PI, r + q]); stool(R, x, z - 0.95, 0, 'metal', C(0x8a1c28)); } slots(R, list); }
    // Card tables down the middle: green felt, a dealer's tray of chips (taken like a till, once the dealer has their hands up).
    let t = 0;
    for (const z of [6, 12, 18]) for (const x of [-6, 0, 6]) {
      R.drum('prop', x, z, 1.0, 0.74, 0.8, C(0x3a1a10), false, 40); R.drum('prop', x, z, 0.93, 0.8, 0.806, felt, false, 40); R.drum('wood', x, z, 0.16, 0.05, 0.74, C(0x3a1a10), false, 16); R.drum('wood', x, z, 0.42, 0, 0.06, C(0x3a1a10), false, 24); R.block(x - 0.85, z - 0.85, x + 0.85, z + 0.85, 0, 0.8);          // (a round table with a padded edge)
      for (const a of [-0.95, 0, 0.95]) chair(R, x + Math.sin(a) * 1.28, z - Math.cos(a) * 1.28, -a, C(0x7a1c22)); for (let q = 0; q < 7; q++) { const a = -1.1 + q * 0.37; R.box('prop', x + Math.sin(a) * 0.55 - 0.032, z - Math.cos(a) * 0.55 - 0.045, x + Math.sin(a) * 0.55 + 0.032, z - Math.cos(a) * 0.55 + 0.045, 0.806, 0.809, C(q % 3 ? 0xf6f4ee : 0xa01424)); }
      for (let c = 0; c < 8; c++) R.drum('prop', x - 0.32 + c * 0.09, z + 0.55, 0.036, 0.806, 0.84 + (c % 4) * 0.018, C([0xd23a3a, 0x2a5ad2, 0xf0f0ec][c % 3]), false, 16);
      R.item({ id: 'chips' + t, type: 'till', x, z: z - 0.4, y: 1.0, r: 1.7, label: 'GRAB THE CHIPS', dur: 1.6, value: 1800 + Math.round(rnd() * 2400), staff: true });
      if (t % 3 !== 1) R.spot('clerk', x, z + 1.25, Math.PI);
      t++;
    }
    // The bar, front right.
    R.slab('prop', 6, 26, 14, 27, 0, 1.1, C(0x2a1408), C(0x101014), true); for (let k = 0; k < 6; k++) stool(R, 6.7 + k * 1.3, 25.4, 0, 'wood'); shelves(R, 6, 28.4, 14, 28.8, 2.6, 0, -1, 'wines', C(0x5a3420)); R.box('emit', 6, 28.36, 14, 28.38, 2.62, 2.66, C(0xffb060).multiplyScalar(2)); for (let k = 0; k < 9; k++) R.put(['wine_bordeaux', 'wine_burgundy', 'wine_alsace', 'wine_champagne'][k % 4], 6.4 + k * 0.9, 26.75, 0, { y: 1.1 });
    // The cashier's cage across the back: armoured glass over a counter, three windows; the count room and its vault behind it.
    R.slab('prop', -14, 29, 4, 30, 0, 1.1, C(0x2a1408), C(0x14141a), true); glassBox(R, -14, 29.4, 4, 29.6, 1.1, 2.8); R.box('prop', -14, 29.3, 4, 29.7, 2.8, 3.1, gold);
    for (const x of [-10, -5, 0]) { till(R, x, 29.8, 1.1, true); R.item({ id: 'cage' + x, type: 'drawer', x, z: 30.6, y: 1.0, r: 1.6, label: 'EMPTY THE CAGE', dur: 2.2, value: 5000 + Math.round(rnd() * 4000), staff: true }); R.spot('teller', x, 31.0, Math.PI); }
    R.box('wall', -W / 2, 33, -2, 33.5, 0, H, steel, true); R.box('wall', 2, 33, W / 2, 33.5, 0, H, steel, true); R.box('wall', -2, 33, 2, 33.5, 3.0, H, steel);
    R.box('wall', -14.2, 29, -14, 33, 0, H, C(0x2a0e14), true); R.box('wall', 4, 29, 4.2, 31.4, 0, H, C(0x2a0e14), true); R.box('wall', 4, 32.5, 4.2, 33, 0, H, C(0x2a0e14), true); staffDoor(R, 4, 31.4, 4.2, 32.5, -1, C(0x2a0e14), C(0x3a1c14));
    // The vault: a round steel door into the strong room at the very back, cash and gold on pallets inside.
    const doorMat = new THREE.MeshStandardMaterial({ color: 0x9aa2aa, metalness: 0.95, roughness: 0.3, envMapIntensity: 1.4 }), wheelMat = new THREE.MeshStandardMaterial({ color: 0xc9a24a, metalness: 0.9, roughness: 0.3 });
    const front = 36.5, cx = 0;
    R.box('wall', -W / 2, front, cx - 1.1, front + 0.6, 0, H, steel, true); R.box('wall', cx + 1.1, front, W / 2, front + 0.6, 0, H, steel, true); R.box('wall', cx - 1.1, front, cx + 1.1, front + 0.6, 2.6, H, steel);
    const door = new THREE.Group(), dz = front - 0.15; door.position.set(R.ox + cx, R.oy + 1.3, R.oz + dz);
    { const disc = new THREE.Mesh(new THREE.CylinderGeometry(1.15, 1.15, 0.35, 28).rotateX(Math.PI / 2), doorMat); disc.castShadow = true; door.add(disc); const wheel = new THREE.Mesh(new THREE.TorusGeometry(0.42, 0.05, 8, 20), wheelMat); wheel.position.z = -0.22; door.add(wheel); for (let q = 0; q < 3; q++) { const sp = new THREE.Mesh(new THREE.BoxGeometry(0.9, 0.05, 0.05), wheelMat); sp.rotation.z = q * Math.PI / 3; sp.position.z = -0.22; door.add(sp); } }
    R.loose.push(door);
    const box = { x0: R.ox + cx - 1.1, x1: R.ox + cx + 1.1, z0: R.oz + dz - 0.2, z1: R.oz + front + 0.6, y0: R.oy, y1: R.oy + 2.6 }; R.boxes.push(box);
    R.box('emit', cx - 1.3, front - 0.05, cx + 1.3, front, 2.75, 2.9, C(0xff3a2a).multiplyScalar(1.4));
    R.item({ id: 'vault0', type: 'vault', vid: 0, x: cx, z: front - 1.6, y: 1.3, r: 2.2, label: 'DRILL THE VAULT', dur: 26, value: 0, loud: true, obj: door, box, door: { x: R.ox + cx, y: R.oy + 1.3, z: R.oz + dz, out: 1 }, needs: 'keycard' });
    R.box('metal', -8, front + 0.6, 8, D - 0.1, 0, 0.02, C(0x5a5e64)); R.box('emit', -2, 39, 2, 40, H - 0.02, H, C(0xf4f8ff).multiplyScalar(2.2));
    for (let q = 0; q < 5; q++) {
      const x = -6 + q * 3, g = q % 2 === 1;
      R.slab('prop', x - 0.4, 39.6, x + 0.4, 40.2, 0, 0.3, C(0x484c52), C(0x33363a), true);
      R.item({ id: 'stack0_' + q, type: 'stack', vault: 0, x, z: 38.8, y: 0.7, r: 1.3, label: g ? 'TAKE THE GOLD' : 'TAKE THE CASH', dur: 1.2, value: 9000 + Math.round(rnd() * 7000), obj: pile(R, x, 0.3, 39.9, g), locked: true });
    }
    // Light: chandeliers over the tables, a warm glow over the slots.
    for (const z of [6, 12, 18]) for (const x of [-6, 0, 6]) pendant(R, x, z, H - 2.6, 0.8, C(0xfff2dc).multiplyScalar(2.6), H);
    for (const z of [8, 16, 24]) R.panel(0, z, 46, 0.12, H, C(0xffe8c8), 3.2);
    R.light(-16, H - 0.6, 10, 1.4); R.light(16, H - 0.6, 10, 1.4); R.light(0, H - 0.6, 12, 1.4); R.light(-6, H - 0.6, 30, 1.1); R.light(0, H - 0.6, 39, 1.0);
    for (const [x, z, yaw] of [[-W / 2 + 0.6, 0.7, 0.7], [W / 2 - 0.6, 0.7, -0.7], [0, 28.6, Math.PI], [-W / 2 + 0.6, 26, 2.2], [W / 2 - 0.6, 26, -2.2]]) R.cams.push({ x: R.ox + x, y: R.oy + H - 0.4, z: R.oz + z, yaw, sweep: 0.8, range: 26, fov: 0.6 });
    // The pit boss (with the key card), the guards, and the gamblers.
    R.spot('manager', -12, 31.2, Math.PI, { key: true });
    R.spot('guard', -3.4, 2.2, Math.PI, { armed: true, post: true }); R.spot('guard', 3.4, 2.2, Math.PI, { armed: true, post: true }); R.spot('guard', 0, 34.8, Math.PI, { armed: true, post: true });
    R.spot('guard', 0, 22, 0, { armed: true, patrol: [[-10, 22], [10, 22], [10, 3], [-10, 3]] }); R.spot('guard', -18, 24, 0, { armed: true, patrol: [[-18, 24], [-18, 3]] });
    for (const [x, z] of [[-6, 4.6], [0, 10.6], [6, 16.6], [-14, 8], [15.2, 12], [9, 25.2], [-1, 15.2]]) R.spot('customer', x, z, 0);
  },
};
// The gym's equipment (see PLANS.gym below).
const bagMat = c => new THREE.MeshStandardMaterial({ color: c, roughness: 0.62, metalness: 0.0, envMapIntensity: 0.8 });
function heavyBag(R, x, z, o = {}) {
  const len = o.len ?? 1.15, r = o.r ?? 0.19, top = o.top ?? 2.75, col = o.col ?? 0x1c1c1e, g = new THREE.Group(); g.position.set(R.ox + x, R.oy + top, R.oz + z);
  const ch = top - (o.bottom ?? 0.62) - len;                                       // (the chain: from the beam down to a bag whose foot is at knee height)
  const chain = new THREE.Mesh(new THREE.CylinderGeometry(0.008, 0.008, ch, 6), new THREE.MeshStandardMaterial({ color: 0x9aa0a6, metalness: 1, roughness: 0.3 })); chain.position.y = -ch / 2; g.add(chain);
  for (const s of [-1, 1]) { const st = new THREE.Mesh(new THREE.CylinderGeometry(0.006, 0.006, 0.36, 5), chain.material); st.position.set(s * r * 0.55, -ch - 0.12, 0); st.rotation.z = s * 0.45; g.add(st); }
  const body = new THREE.Mesh(new THREE.CapsuleGeometry(r, len - 2 * r, 6, 20), bagMat(col)); body.position.y = -ch - 0.22 - len / 2 + 0.22; g.add(body);
  const y0 = -ch - len;                                                                // (the bag's foot, from the pivot)
  for (const t of [0.12, 0.88]) { const band = new THREE.Mesh(new THREE.CylinderGeometry(r * 1.01, r * 1.01, 0.05, 20), bagMat(o.band ?? 0xb0121a)); band.position.y = y0 + len * (1 - t); g.add(band); }
  const logo = new THREE.Mesh(new THREE.CylinderGeometry(r * 1.012, r * 1.012, 0.16, 20, 1, true, -0.6, 1.2), bagMat(0xe8e2d0)); logo.position.y = y0 + len * 0.55; g.add(logo);
  g.traverse(m => { m.castShadow = true; });
  R.loose.push(g); const bag = { g, x: R.ox + x, z: R.oz + z, ax: 0, az: 0, vx: 0, vz: 0, k: o.stiff ?? 4.5 }; R.bags.push(bag);
  R.circs.push({ x: R.ox + x, z: R.oz + z, r: r + 0.05, y0: R.oy + top + y0, y1: R.oy + top - ch });
  return bag;
}
function standingBag(R, x, z) {                                       // a free-standing kick bag on a weighted base, rocking about its foot
  const g = new THREE.Group(); g.position.set(R.ox + x, R.oy + 0.0, R.oz + z);
  const base = new THREE.Mesh(new THREE.CylinderGeometry(0.34, 0.38, 0.32, 24), bagMat(0x151517)); base.position.y = 0.16; g.add(base);
  const body = new THREE.Mesh(new THREE.CapsuleGeometry(0.2, 1.15, 6, 20), bagMat(0x7a1010)); body.position.y = 0.32 + 0.78; g.add(body);
  const band = new THREE.Mesh(new THREE.CylinderGeometry(0.205, 0.205, 0.08, 20), bagMat(0x111111)); band.position.y = 1.2; g.add(band);
  g.traverse(m => { m.castShadow = true; }); R.loose.push(g); const bag = { g, x: R.ox + x, z: R.oz + z, ax: 0, az: 0, vx: 0, vz: 0, k: 22, foot: true }; R.bags.push(bag);
  R.circs.push({ x: R.ox + x, z: R.oz + z, r: 0.38, y0: R.oy, y1: R.oy + 1.9 });
  return bag;
}
const dumbbell = (R, x, y, z, along, len = 0.34, r = 0.055, col = C(0x1e1f22)) => {
  const ax = along === 'x'; R.box('metal', ax ? x - len / 2 : x - 0.013, ax ? z - 0.013 : z - len / 2, ax ? x + len / 2 : x + 0.013, ax ? z + 0.013 : z + len / 2, y - 0.013, y + 0.013, C(0xa8adb3));
  for (const s of [-1, 1]) { const cx = ax ? x + s * (len / 2 - 0.05) : x, cz = ax ? z : z + s * (len / 2 - 0.05); R.drum('prop', cx, cz, r, y - r, y + r, col, false, 10); }
};
// Round things for the weights (a barbell or a dumbbell bar with its plates, a plate on its own), as loose meshes: the box builder only makes boxes and upright drums.
const ironMat = new THREE.MeshStandardMaterial({ color: 0x1b1c1f, roughness: 0.55, metalness: 0.35 }), chromeMat = new THREE.MeshStandardMaterial({ color: 0xb8bec4, roughness: 0.25, metalness: 1 }), bumperMats = [0xb0121a, 0x1c4fb0, 0xe2b923, 0x2f8a3c].map(c => new THREE.MeshStandardMaterial({ color: c, roughness: 0.7 }));
export function barbell(R, x, y, z, along = 'x', len = 2.2, plates = [0.225, 0.2], col = null) {
  const g = new THREE.Group(); g.position.set(R.ox + x, R.oy + y, R.oz + z); if (along === 'z') g.rotation.y = Math.PI / 2;
  const bar = new THREE.Mesh(new THREE.CylinderGeometry(0.014, 0.014, len, 8).rotateZ(Math.PI / 2), chromeMat); g.add(bar);
  for (const s of [-1, 1]) {
    let o = len / 2 - 0.42;
    plates.forEach((r, k) => { const th = r > 0.2 ? 0.055 : 0.035, m = new THREE.Mesh(new THREE.CylinderGeometry(r, r, th, 24).rotateZ(Math.PI / 2), col != null ? bumperMats[(col + k) % 4] : ironMat); m.position.x = s * (o + th / 2); g.add(m); o += th + 0.004; });
    const collar = new THREE.Mesh(new THREE.CylinderGeometry(0.03, 0.03, 0.05, 10).rotateZ(Math.PI / 2), chromeMat); collar.position.x = s * (o + 0.03); g.add(collar);
  }
  g.traverse(m => { m.castShadow = true; }); R.loose.push(g); return g;
}
function plate(R, x, y, z, r, yaw = 0, col = null) { const m = new THREE.Mesh(new THREE.CylinderGeometry(r, r, 0.05, 24).rotateZ(Math.PI / 2), col != null ? bumperMats[col % 4] : ironMat); m.position.set(R.ox + x, R.oy + y, R.oz + z); m.rotation.y = yaw; m.castShadow = true; R.loose.push(m); }
// Kit that faces one way: `u` runs across it and `w` the way its user faces, from its middle (cx, cz), turned to face f (0: +z, PI/2: +x, PI: -z,
// -PI/2: -x). Boxes and drums in those terms, put into the room the right way round.
export function kit(R, cx, cz, f) {
  const c = Math.round(Math.cos(f)), s = Math.round(Math.sin(f)), P = (u, w) => [cx + u * c + w * s, cz - u * s + w * c];
  const rect = (u0, w0, u1, w1) => { const [ax, az] = P(u0, w0), [bx, bz] = P(u1, w1); return [Math.min(ax, bx), Math.min(az, bz), Math.max(ax, bx), Math.max(az, bz)]; };
  return {
    R, P, f, box: (kind, u0, w0, u1, w1, y0, y1, col, solid = false) => { const [x0, z0, x1, z1] = rect(u0, w0, u1, w1); R.box(kind, x0, z0, x1, z1, y0, y1, col, solid); },
    drum: (kind, u, w, r, y0, y1, col, solid = false, n = 14) => { const [x, z] = P(u, w); R.drum(kind, x, z, r, y0, y1, col, solid, n); },
    // A wheel standing upright in the w-y plane (a flywheel, a rower's fan): a loose mesh.
    wheel: (u, w, y, r, th, mat) => { const [x, z] = P(u, w), m = new THREE.Mesh(new THREE.CylinderGeometry(r, r, th, 28).rotateZ(Math.PI / 2), mat); m.position.set(R.ox + x, R.oy + R.lift + y, R.oz + z); m.rotation.y = f; m.castShadow = true; R.loose.push(m); return m; },
  };
}
const GRAPH = C(0x2a2d32), SILVER = C(0xc6cbd0), BLACK = C(0x141517), UPH = C(0x1c1d21), ACC = C(0xf2c230), CHROME = new THREE.MeshStandardMaterial({ color: 0xc8ced4, roughness: 0.18, metalness: 1 }), DARKM = new THREE.MeshStandardMaterial({ color: 0x24272b, roughness: 0.4, metalness: 0.6 });
const PLATEM = new THREE.MeshStandardMaterial({ color: 0x141517, roughness: 0.5, metalness: 0.3 }), UPHM = new THREE.MeshStandardMaterial({ color: 0x1c1d21, roughness: 0.7 }), SILVERM = new THREE.MeshStandardMaterial({ color: 0xc6cbd0, roughness: 0.3, metalness: 0.9 });
const rep = p => 0.5 - 0.5 * Math.cos(p * Math.PI * 2);
// A loose box (a part that moves: a stack's top plates, a rower's seat, a leg press's foot plate), in a kit's terms.
function looseBox(K, u0, w0, u1, w1, y0, y1, mat) {
  const R = K.R, [ax, az] = K.P(u0, w0), [bx, bz] = K.P(u1, w1), m = new THREE.Mesh(new THREE.BoxGeometry(Math.abs(bx - ax), y1 - y0, Math.abs(bz - az)), mat);
  m.position.set(R.ox + (ax + bx) / 2, R.oy + R.lift + (y0 + y1) / 2, R.oz + (az + bz) / 2); m.castShadow = true; R.loose.push(m); return m;
}
// Where a person's hands are, and the point between them.
const _h1 = new THREE.Vector3(), _h2 = new THREE.Vector3();
function handsMid(w, out) { if (!w.person) return null; w.person.worldPos('Bip01_L_Hand', _h1); w.person.worldPos('Bip01_R_Hand', _h2); return out.copy(_h1).add(_h2).multiplyScalar(0.5); }
const _mid = new THREE.Vector3();
// A weight stack: a column of black plates on two guide rods between side shrouds, a header across the top, a yellow stripe on each shroud. The top four
// plates are a loose piece: lifted while the machine is worked (returned for the item's anim).
function stack(K, u0, u1, w0, w1, h) {
  K.box('metal', u0, w0, u1, w1, 0, 0.06, GRAPH, true);
  for (const u of [u0, u1 - 0.045]) { K.box('prop', u, w0, u + 0.045, w1, 0.06, h, GRAPH); K.box('prop', u - 0.002, w0 + 0.03, u + 0.047, w1 - 0.03, h - 0.42, h - 0.36, ACC); }
  K.box('prop', u0, w0, u1, w1, h, h + 0.07, GRAPH);
  for (let k = 0; k < 10; k++) K.box('prop', u0 + 0.07, w0 + 0.04, u1 - 0.07, w1 - 0.04, 0.1 + k * 0.05, 0.144 + k * 0.05, BLACK);
  const um = (u0 + u1) / 2, wm = (w0 + w1) / 2; for (const d of [-0.09, 0.09]) K.box('metal', um + d - 0.009, wm - 0.009, um + d + 0.009, wm + 0.009, 0.1, h, SILVER);
  return looseBox(K, u0 + 0.07, w0 + 0.04, u1 - 0.07, w1 - 0.04, 0.6, 0.8 - 0.006, PLATEM);
}
const lifts = (m, k = 0.3) => { const y0 = m.position.y; return { anim: (w, ex) => { m.position.y = y0 + rep(ex.p) * k; }, reset: () => { m.position.y = y0; } }; };
// A selectorised machine (chest press, shoulder press, lat pulldown, seated row, pec fly, leg extension, leg curl): a stack, a silver frame, a padded seat
// and back, and the arms, bar or pads of its exercise. Returns where its user sits (the walker's place), how high the seat is, and the stack's moving plates.
const MACHINE = { chest: ['CHEST PRESS', -0.18, 0.55], shoulder: ['SHOULDER PRESS', -0.18, 0.55], lat: ['LAT PULLDOWN', -0.2, 0.55], row: ['SEATED ROW', -0.42, 0.55], pec: ['PEC FLY', -0.18, 0.55], legext: ['LEG EXTENSION', -0.15, 0.59], legcurl: ['LEG CURL', -0.15, 0.59] };
function machine(R, cx, cz, f, kind) {
  const K = kit(R, cx, cz, f), front = kind === 'lat' || kind === 'row', sw = front ? 1 : -1, ws = sw * 0.95, wi = sw * 0.68;
  K.box('metal', -0.42, -0.95, 0.42, 0.95, 0, 0.04, GRAPH);
  const top = stack(K, -0.3, 0.3, Math.min(ws, wi), Math.max(ws, wi), 2.05);
  const post = (w, y) => K.box('metal', -0.035, w - 0.035, 0.035, w + 0.035, 0.04, y, SILVER), seat = (w0, w1, y) => { post((w0 + w1) / 2, y); K.box('prop', -0.22, w0, 0.22, w1, y, y + 0.09, UPH); };
  const back = (w, y0, y1) => { K.box('metal', -0.03, w - 0.12, 0.03, w - 0.06, 0.4, y1 - 0.1, SILVER); K.box('prop', -0.2, w - 0.08, 0.2, w, y0, y1, UPH); };
  const arm = (u, w0, w1, y) => K.box('metal', u - 0.025, Math.min(w0, w1), u + 0.025, Math.max(w0, w1), y - 0.025, y + 0.025, SILVER), grip = (u, w, y) => K.box('prop', u - 0.022, w - 0.022, u + 0.022, w + 0.022, y - 0.13, y + 0.13, BLACK);
  K.box('metal', -0.04, sw * 0.62, 0.04, sw * 0.68, 0.04, 2.05, SILVER);                                            // the upright by the stack
  if (kind === 'chest' || kind === 'shoulder') {
    const y = kind === 'chest' ? 1.05 : 1.45, w = kind === 'chest' ? 0.32 : 0.12;
    seat(-0.32, 0.06, 0.46); back(-0.34, 0.58, 1.35);
    K.box('metal', -0.45, -0.62, 0.45, -0.56, 1.75, 1.82, SILVER);
    for (const s of [-1, 1]) { K.box('metal', s * 0.42 - 0.025, -0.62, s * 0.42 + 0.025, -0.56, 0.04, 1.8, SILVER); arm(s * 0.38, -0.56, w, y); grip(s * 0.38, w, y); }
  } else if (kind === 'lat') {
    seat(-0.35, -0.02, 0.46); K.box('prop', -0.2, 0.0, 0.2, 0.12, 0.72, 0.82, UPH); post(0.06, 0.72);
    K.box('metal', -0.04, -0.2, 0.04, 0.68, 2.2, 2.28, SILVER); K.box('prop', -0.004, -0.12, 0.004, -0.112, 1.72, 2.2, BLACK);
    K.box('metal', -0.62, -0.15, 0.62, -0.11, 1.68, 1.72, SILVER); for (const s of [-1, 1]) grip(s * 0.55, -0.13, 1.7);
  } else if (kind === 'row') {
    seat(-0.55, -0.2, 0.46); K.box('prop', -0.18, 0.22, 0.18, 0.32, 0.8, 1.25, UPH); post(0.3, 0.8);
    for (const s of [-1, 1]) { arm(s * 0.3, 0.1, 0.62, 1.0); grip(s * 0.3, 0.1, 1.0); }
    K.box('prop', -0.25, 0.08, 0.25, 0.14, 0.15, 0.45, GRAPH);                                                            // the foot plate
  } else if (kind === 'pec') {
    seat(-0.32, 0.06, 0.46); back(-0.34, 0.58, 1.4); K.box('metal', -0.5, -0.62, 0.5, -0.56, 1.75, 1.82, SILVER);
    for (const s of [-1, 1]) { K.box('metal', s * 0.47 - 0.025, -0.62, s * 0.47 + 0.025, -0.56, 0.04, 1.8, SILVER); arm(s * 0.47, -0.56, -0.05, 1.15); K.box('prop', s * 0.47 - 0.04, -0.07, s * 0.47 + 0.04, 0.0, 0.85, 1.4, UPH); }
  } else if (kind === 'legext' || kind === 'legcurl') {
    seat(-0.3, 0.12, 0.5); back(-0.32, 0.6, 1.3);
    K.box('prop', -0.25, 0.2, 0.25, 0.3, kind === 'legext' ? 0.22 : 0.62, kind === 'legext' ? 0.32 : 0.72, UPH);                       // the roller pad
    arm(0.28, -0.6, 0.25, 0.5); K.box('metal', 0.26, 0.22, 0.3, 0.28, 0.22, 0.72, SILVER);
    for (const s of [-1, 1]) grip(s * 0.3, -0.05, 0.62);
  }
  const [name, ow, seatY] = MACHINE[kind], at = K.P(0, ow);
  return { K, x: at[0], z: at[1], f, seat: seatY, name, ...lifts(top) };
}
// Cardio, each facing f: a treadmill, a cross trainer, a spin bike (or an upright bike), a stair climber, a rowing machine. Each returns where its user
// stands or sits, and an anim for whatever turns or slides on it.
function treadmill(R, cx, cz, f) {
  const K = kit(R, cx, cz, f);
  K.box('metal', -0.46, -1.0, 0.46, 1.0, 0, 0.14, GRAPH); K.box('prop', -0.37, -0.95, 0.37, 0.72, 0.14, 0.152, BLACK);          // (not solid: you step onto it)
  K.box('prop', -0.46, 0.72, 0.46, 1.02, 0.14, 0.32, C(0x3a3e44));                                                         // the motor hood
  for (const s of [-1, 1]) { K.box('metal', s * 0.43 - 0.03, 0.82, s * 0.43 + 0.03, 0.92, 0.3, 1.28, SILVER); K.box('metal', s * 0.43 - 0.022, 0.3, s * 0.43 + 0.022, 0.92, 1.0, 1.04, SILVER); }
  K.box('prop', -0.46, 0.8, 0.46, 1.0, 1.24, 1.5, C(0x1d1f23)); K.box('emit', -0.24, 0.79, 0.24, 0.8, 1.29, 1.46, C(0x5fb6ff).multiplyScalar(1.5));
  K.box('prop', -0.46, 0.79, -0.3, 0.8, 1.27, 1.48, ACC);
  const at = K.P(0, -0.15); return { x: at[0], z: at[1], f };
}
const spins = (m, rate) => { const r0 = m.rotation.x; return { anim: (w, ex) => { m.rotation.x = r0 + ex.p * Math.PI * 2 * rate; }, reset: () => {} }; };
function crossTrainer(R, cx, cz, f) {
  const K = kit(R, cx, cz, f);
  K.box('metal', -0.1, -0.9, 0.1, 0.95, 0, 0.1, GRAPH); K.box('metal', -0.32, -0.95, 0.32, -0.85, 0, 0.08, GRAPH);                 // (not solid: you step onto it)
  K.box('prop', -0.18, 0.55, 0.18, 0.98, 0.1, 0.72, C(0x34373c));                                                          // the flywheel housing
  const wheel = K.wheel(0.19, 0.76, 0.42, 0.24, 0.02, DARKM); wheel.rotation.order = 'YXZ';
  for (const [s, w] of [[-1, 0.42], [1, 0.36]]) { K.box('metal', s * 0.3 - 0.02, w - 0.02, s * 0.3 + 0.02, w + 0.02, 0.5, 1.72, SILVER); K.box('prop', s * 0.3 - 0.028, w - 0.028, s * 0.3 + 0.028, w + 0.028, 1.2, 1.6, BLACK); }
  K.box('metal', -0.03, 0.62, 0.03, 0.7, 0.72, 1.35, SILVER); K.box('prop', -0.22, 0.6, 0.22, 0.74, 1.32, 1.5, C(0x1d1f23)); K.box('emit', -0.15, 0.59, 0.15, 0.6, 1.36, 1.47, C(0x5fb6ff).multiplyScalar(1.4));
  const at = K.P(0, -0.05); return { x: at[0], z: at[1], f, ...spins(wheel, 2) };
}
function spinBike(R, cx, cz, f, upright = false) {
  const K = kit(R, cx, cz, f);
  for (const w of [-0.5, 0.5]) K.box('metal', -0.28, w - 0.05, 0.28, w + 0.05, 0, 0.07, GRAPH, w > 0);
  K.box('metal', -0.04, -0.5, 0.04, 0.5, 0.07, 0.16, GRAPH);
  K.box('metal', -0.035, -0.3, 0.035, -0.22, 0.1, 0.82, GRAPH); K.box('prop', -0.09, -0.42, 0.09, -0.12, 0.82, 0.88, BLACK);           // the seat post and the saddle
  const by = upright ? 1.18 : 1.06; K.box('metal', -0.035, 0.24, 0.035, 0.32, 0.1, by, GRAPH); K.box('metal', -0.26, 0.26, 0.26, 0.34, by, by + 0.04, SILVER);   // the bars
  for (const s of [-1, 1]) K.box('metal', s * 0.24 - 0.02, 0.34, s * 0.24 + 0.02, 0.5, by + 0.02, by + 0.06, SILVER);
  const wheel = K.wheel(0, 0.32, 0.4, 0.25, 0.05, CHROME); wheel.rotation.order = 'YXZ'; K.box('prop', -0.035, 0.05, 0.035, 0.6, 0.66, 0.72, C(0xb0121a));   // the flywheel, and the guard over it
  if (upright) { K.box('prop', -0.2, 0.3, 0.2, 0.46, by - 0.1, by + 0.18, C(0x1d1f23)); K.box('emit', -0.14, 0.29, 0.14, 0.3, by - 0.04, by + 0.12, C(0x5fb6ff).multiplyScalar(1.4)); }
  const at = K.P(0, -0.27); return { x: at[0], z: at[1], f, seat: 0.86, bar: by + 0.02, ...spins(wheel, 1) };
}
function climber(R, cx, cz, f) {
  const K = kit(R, cx, cz, f);
  K.box('metal', -0.48, -0.75, 0.48, 0.75, 0, 0.18, GRAPH);
  for (let i = 0; i < 6; i++) K.box('prop', -0.34, -0.55 + i * 0.17, 0.34, -0.36 + i * 0.17, 0.18 + i * 0.19, 0.22 + i * 0.19, BLACK);
  for (const s of [-1, 1]) { K.box('prop', s * 0.44 - 0.04, -0.75, s * 0.44 + 0.04, 0.75, 0.18, 0.9, C(0x34373c)); K.box('metal', s * 0.44 - 0.025, -0.6, s * 0.44 + 0.025, 0.7, 1.15, 1.2, SILVER); K.box('metal', s * 0.44 - 0.025, 0.6, s * 0.44 + 0.025, 0.7, 0.18, 1.2, SILVER); }
  K.box('prop', -0.3, 0.6, 0.3, 0.75, 1.3, 1.6, C(0x1d1f23)); K.box('emit', -0.2, 0.59, 0.2, 0.6, 1.35, 1.55, C(0x5fb6ff).multiplyScalar(1.4));
  const at = K.P(0, -0.18); return { x: at[0], z: at[1], f };
}
function rower(R, cx, cz, f) {
  const K = kit(R, cx, cz, f);
  K.box('metal', -0.05, -1.2, 0.05, 0.9, 0.22, 0.3, SILVER); for (const w of [-1.15, 0.85]) K.box('metal', -0.25, w - 0.05, 0.25, w + 0.05, 0, 0.22, GRAPH);
  K.box('prop', -0.2, 0.42, 0.2, 0.62, 0.3, 0.5, C(0x2a2c30));                                                                        // the foot stretcher
  K.box('prop', -0.2, 0.92, 0.2, 1.3, 0.05, 0.75, C(0x2a2d32)); const fan = K.wheel(0, 1.1, 0.42, 0.3, 0.3, DARKM); fan.rotation.order = 'YXZ';   // the fan housing
  K.box('metal', -0.03, 0.9, 0.03, 0.97, 0.6, 1.05, SILVER); K.box('prop', -0.12, 0.88, 0.12, 0.98, 1.02, 1.18, C(0x1d1f23));
  const seat = looseBox(K, -0.17, -0.13, 0.17, 0.13, 0.31, 0.38, UPHM), handle = looseBox(K, -0.26, 0.82, 0.26, 0.86, 0.68, 0.71, SILVERM);
  const s0 = seat.position.clone(), h0 = handle.position.clone(), fw = new THREE.Vector3(Math.sin(f), 0, Math.cos(f));
  const at = K.P(0, 0.0);
  return { x: at[0], z: at[1], f, seat: 0.38, anim: (w, ex) => { seat.position.copy(s0).addScaledVector(fw, ex.dz || 0); if (handsMid(w, _mid)) handle.position.copy(_mid); fan.rotation.x += 0.05 + rep(ex.p) * 0.12; }, reset: () => { seat.position.copy(s0); handle.position.copy(h0); } };
}
// A Smith machine: two uprights with the bar on rails between them (the bar slides up and down them), a bench under it.
function smith(R, cx, cz, f) {
  const K = kit(R, cx, cz, f);
  K.box('metal', -1.1, -0.7, 1.1, 0.7, 0, 0.05, GRAPH);
  for (const u of [-1.0, 1.0]) for (const w of [-0.55, 0.55]) K.box('metal', u - 0.05, w - 0.05, u + 0.05, w + 0.05, 0.05, 2.3, GRAPH, true);
  for (const u of [-1.0, 1.0]) { K.box('metal', u - 0.05, -0.55, u + 0.05, 0.55, 2.25, 2.33, GRAPH); K.box('metal', u - 0.012, -0.012, u + 0.012, 0.012, 0.05, 2.25, SILVER); }
  const bar = new THREE.Group(), rod = new THREE.Mesh(new THREE.CylinderGeometry(0.016, 0.016, 2.2, 8).rotateZ(Math.PI / 2), CHROME); bar.add(rod);
  for (const s of [-1, 1]) { const sl = new THREE.Mesh(new THREE.BoxGeometry(0.12, 0.1, 0.08), PLATEM); sl.position.x = s * 1.0; bar.add(sl); for (let k = 0; k < 2; k++) { const pl = new THREE.Mesh(new THREE.CylinderGeometry(0.225 - k * 0.03, 0.225 - k * 0.03, 0.05, 24).rotateZ(Math.PI / 2), PLATEM); pl.position.x = s * (0.78 - k * 0.06); bar.add(pl); } }
  bar.position.set(R.ox + cx, R.oy + R.lift + 1.33, R.oz + cz); bar.rotation.y = f; bar.traverse(m => { m.castShadow = true; }); R.loose.push(bar);
  const y0 = bar.position.y, at = K.P(0, 0.12);
  return { x: at[0], z: at[1], f: f + Math.PI, anim: (w) => { if (handsMid(w, _mid)) bar.position.y = _mid.y; }, reset: () => { bar.position.y = y0; } };
}
// A barbell that a lifter takes off its hooks: it follows the hands while it is in use, and goes back after.
const carried = g => { const p0 = g.position.clone(); return { anim: (w) => { if (handsMid(w, _mid)) g.position.copy(_mid); }, reset: () => { g.position.copy(p0); } }; };
// A rig for functional training: uprights and beams, pull-up bars, rings on straps, a ladder of J-hooks.
function rig(R, x0, z0, x1, z1, H) {
  const posts = []; for (const x of [x0, (x0 + x1) / 2, x1]) for (const z of [z0, z1]) posts.push([x, z]);
  for (const [x, z] of posts) { R.box('metal', x - 0.045, z - 0.045, x + 0.045, z + 0.045, 0, H, GRAPH, true); for (let k = 0; k < 14; k++) R.box('prop', x - 0.047, z - 0.047, x + 0.047, z + 0.047, 0.4 + k * 0.14, 0.41 + k * 0.14, SILVER); }
  for (const z of [z0, z1]) R.box('metal', x0, z - 0.045, x1, z + 0.045, H - 0.09, H, GRAPH);
  for (const x of [x0, (x0 + x1) / 2, x1]) R.box('metal', x - 0.045, z0, x + 0.045, z1, H - 0.09, H, GRAPH);
  for (const z of [z0 + 0.35, z1 - 0.35]) R.box('metal', x0, z - 0.016, x1, z + 0.016, H - 0.32, H - 0.29, SILVER);                        // pull-up bars
  for (const x of [x0 + 0.6, x0 + 1.0]) { R.box('prop', x - 0.015, (z0 + z1) / 2 - 0.004, x + 0.015, (z0 + z1) / 2 + 0.004, H - 1.3, H - 0.09, C(0xb0121a)); const ring = new THREE.Mesh(new THREE.TorusGeometry(0.11, 0.018, 8, 20), new THREE.MeshStandardMaterial({ color: 0x8a6a40, roughness: 0.5 })); ring.position.set(R.ox + x, R.oy + H - 1.42, R.oz + (z0 + z1) / 2); ring.rotation.y = Math.PI / 2; ring.castShadow = true; R.loose.push(ring); }
  return H - 0.305;                                                                                                                        // (how high the pull-up bars are)
}
// Battle ropes: two heavy ropes from an anchor, lying along the floor; in use they leave the floor in the hands and travel in waves to the anchor.
function ropes(R, ax, az, len) {
  const N = 28, mat = new THREE.MeshStandardMaterial({ color: 0x18191b, roughness: 0.85, side: THREE.DoubleSide }), list = [];
  for (const s of [-1, 1]) {
    const g = new THREE.BufferGeometry(), pos = new Float32Array((N + 1) * 2 * 3), idx = []; for (let i = 0; i < N; i++) { const a = i * 2; idx.push(a, a + 1, a + 3, a, a + 3, a + 2); }
    g.setAttribute('position', new THREE.BufferAttribute(pos, 3)); g.setIndex(idx); const m = new THREE.Mesh(g, mat); m.frustumCulled = false; m.castShadow = true; R.loose.push(m); list.push({ m, g, pos, s });
  }
  const A = new THREE.Vector3(R.ox + ax, R.oy + 0.3, R.oz + az), tmp = new THREE.Vector3(), lay = (r, end, t, amp, ph) => {
    for (let i = 0; i <= N; i++) {
      const k = i / N, x = end.x + (A.x - end.x) * k, z = end.z + (A.z - end.z) * k, y = end.y + (A.y - end.y) * k + (amp ? Math.sin(k * 9 - t * 14 + ph) * amp * (1 - k) * Math.min(1, k * 6) : 0);
      const dx = A.x - end.x, dz = A.z - end.z, l = Math.hypot(dx, dz) || 1, ox = -dz / l * 0.024, oz = dx / l * 0.024;
      r.pos.set([x + ox, Math.max(R.oy + 0.02, y), z + oz, x - ox, Math.max(R.oy + 0.02, y), z - oz], i * 6);
    }
    r.g.attributes.position.needsUpdate = true; r.g.computeVertexNormals(); r.g.computeBoundingSphere();
  };
  const rest = () => { for (const r of list) lay(r, tmp.set(R.ox + ax + r.s * 0.22, R.oy + 0.03, R.oz + az + len), 0, 0, 0); };
  rest(); A.y = R.oy + 0.3;
  return { anim: (w, ex) => { for (const r of list) { if (!w.person) continue; w.person.worldPos(r.s < 0 ? 'Bip01_R_Hand' : 'Bip01_L_Hand', tmp); lay(r, tmp, ex.t || 0, 0.16, r.s < 0 ? 0 : Math.PI); } }, reset: rest };
}
// A kettlebell on the floor by the rack: it goes into the hands for a swing.
function kettlebell(R, x, z) {
  const g = new THREE.Group(), bell = new THREE.Mesh(new THREE.SphereGeometry(0.11, 16, 12), PLATEM), handle = new THREE.Mesh(new THREE.TorusGeometry(0.06, 0.012, 6, 14, Math.PI), PLATEM);
  bell.position.y = -0.14; handle.position.y = -0.04; g.add(bell, handle); g.position.set(R.ox + x, R.oy + 0.25, R.oz + z); g.traverse(m => { m.castShadow = true; }); R.loose.push(g);
  const p0 = g.position.clone(); return { anim: (w) => { if (handsMid(w, _mid)) g.position.copy(_mid); }, reset: () => { g.position.copy(p0); } };
}
// The sled on the turf: pushed along the track (it moves with whoever pushes it).
function sled(R, x, z) {
  const g = new THREE.Group(), frame = new THREE.Mesh(new THREE.BoxGeometry(0.9, 0.08, 0.8), DARKM); frame.position.y = 0.06; g.add(frame);
  for (const s of [-1, 1]) { const pole = new THREE.Mesh(new THREE.BoxGeometry(0.06, 1.1, 0.06), DARKM); pole.position.set(s * 0.32, 0.6, -0.36); pole.rotation.x = -0.25; g.add(pole); const bar = new THREE.Mesh(new THREE.CylinderGeometry(0.02, 0.02, 0.2, 8).rotateZ(Math.PI / 2), CHROME); bar.position.set(s * 0.38, 1.1, -0.5); g.add(bar); }
  for (let k = 0; k < 3; k++) { const p = new THREE.Mesh(new THREE.CylinderGeometry(0.225 - k * 0.012, 0.225 - k * 0.012, 0.05, 24), bumperMats[k % 4]); p.position.y = 0.14 + k * 0.055; g.add(p); }
  g.position.set(R.ox + x, R.oy, R.oz + z); g.traverse(m => { m.castShadow = true; }); R.loose.push(g);
  const p0 = g.position.clone(), r0 = g.rotation.y;
  return { group: g, anim: (w) => { g.position.set(w.x + Math.sin(w.h) * 0.95, R.oy, w.z + Math.cos(w.h) * 0.95); g.rotation.y = w.h; }, reset: () => { g.position.copy(p0); g.rotation.y = r0; } };
}
// ---- A gym (gym.js runs it): not a place to rob but to train, and an Iron City health club on a big scale: a hall 52 m by 40 under a dark ceiling eight
// high, crossed by lines of LED light, with a gallery over the front at 4 m (a stair up to it). Under the gallery, reception and a café; on it a spin studio
// behind glass and a balcony of cardio machines looking over the hall (treadmills, cross trainers, stair climbers, upright bikes, rowers). On the floor:
// free weights on black rubber in front of a mirror wall (dumbbells, three squat racks on platforms, two bench presses, a Smith machine, kettlebells), two
// rows of selectorised machines (chest press, shoulder press, lat pulldown, seated row, pec fly, leg extension, leg curl, two leg presses) and a cable
// crossover; a turf track with a sled, a rig for pull-ups, battle ropes, boxes; the heavy bags and kick bags; a boxing ring under a square of light; a
// karate studio behind glass. EVERY machine can be used (gym.js): each is an item with the exercise it is for (person.js exercisePose) and an anim for
// what moves on it (a stack's plates, a bar, a flywheel, a seat, the sled, the ropes). The bags hang from pivots (R.bags), so a blow sets them swinging.
PLANS.gym = function (R, v, rnd) {
  R.bags = [];
  const W = 52, D = 40, H = 8, M = 4.0, black = C(0x18181b), steel = C(0x8e959c), dark = C(0x232428), red = C(0xb0121a), blue = C(0x1c4fb0), white = C(0xf2f0ec), oak = C(0xffffff), stone = C(0xeeebe4);
  R.shell(W, D, H, { floor: C(0xffffff), wall: C(0xf1eee8), trim: C(0x2a2c30), ceil: C(0x3a3c41), floorS: 4 });
  const lineX = (x0, x1, z, col, w = 0.05) => R.box('prop', x0, z - w / 2, x1, z + w / 2, 0.012, 0.016, col), lineZ = (x, z0, z1, col, w = 0.05) => R.box('prop', x - w / 2, z0, x + w / 2, z1, 0.012, 0.016, col);
  const counter = (x0, z0, x1, z1, h) => { R.box('wood', x0, z0, x1, z1, 0, h - 0.05, oak, true); R.box('prop', x0 - 0.04, z0 - 0.04, x1 + 0.04, z1 + 0.04, h - 0.05, h, stone); };
  // Items: every machine is something to use. ex: the exercise; stat: what it builds ('str', 'sta' or 'both'); the rest is where and how.
  const use = (id, ex, stat, label, m, extra = {}) => R.item({ id, type: 'machine', ex, stat, label: 'TRAIN: ' + label, x: m.x, z: m.z, y: (R.lift || 0) + 1, r: 0.8, dur: 0, face: m.f, seat: m.seat, bar: m.bar, deck: R.lift || 0, anim: m.anim, reset: m.reset, ...extra });
  // ---- Floors: oak at the front (reception and the café, under the gallery), black rubber under the free weights, the bags and the rig, turf for the sled.
  R.box('wood', -W / 2, 0.02, W / 2, 10, 0, 0.01, C(0xe8dccb));
  R.box('prop', -W / 2 + 0.02, 11, -9, 26, 0, 0.012, C(0x1a1b1d)); R.box('prop', -22.6, 26.5, -6, D - 0.02, 0, 0.012, C(0x1a1b1d));
  for (let a = -25; a < -9; a += 1.0) R.box('prop', a, 11, a + 0.012, 26, 0.012, 0.014, C(0x2a2b2e));
  R.box('turf', -W / 2 + 0.02, 26.5, -23, D - 0.02, 0, 0.02, C(0xffffff));
  for (const x of [-25.85, -24.45, -23.1]) lineZ(x, 26.5, D - 0.05, white, 0.06);
  for (let z = 28.5; z < D - 1; z += 2.0) lineX(-25.85, -23.1, z, white, 0.05);
  // ---- The gallery over the front: its slab and its glass balustrade (a gap where the stair arrives), and the stair up to it on the right.
  R.box('prop', -W / 2, 0, W / 2, 10, M - 0.3, M, C(0x2a2c30)); R.box('wood', -W / 2, 0, W / 2, 10, M, M + 0.01, C(0xe8dccb)); R.gb.ceil.ceil(R.ox - W / 2, R.oz, R.ox + W / 2, R.oz + 10, R.oy + M - 0.3, 4, C(0xf4f2ee)); R.deck(-W / 2, 0, W / 2, 10, M);
  for (const x of [-16, -6, 6, 16]) R.drum('prop', x, 10, 0.25, 0, M - 0.3, C(0xf0eee8), true, 16);
  for (let x = -22; x <= 22; x += 6) R.panel(x, 5, 2.4, 0.2, M - 0.3, C(0xfff4e2), 3);
  R.rail(-W / 2, 10, 21.9, 10, M, C(0xb9bec4), true); R.rail(24.9, 10, W / 2, 10, M, C(0xb9bec4), true);
  R.stairs(22.1, 10, 24.7, 17.5, '-z', 0, M, 'prop', C(0x2a2c30), 'ab', C(0xb9bec4), true);
  // ---- Under the gallery: reception (an oak desk, a lit wall of timber slats) and the café.
  counter(-17, 2.4, -9, 3.2, 1.1); R.box('prop', -17, 2.36, -9, 2.4, 0.04, 0.1, C(0x101113));
  till(R, -13, 2.8, 1.1, true); till(R, -10.4, 2.8, 1.1, true);
  R.box('wall', -19, 5.6, -7, 5.8, 0, M - 0.3, C(0x2a2b2f), true); for (let x = -18.9; x < -7.1; x += 0.16) R.box('wood', x, 5.52, x + 0.09, 5.6, 0, M - 0.3, oak);
  R.box('prop', -15, 5.48, -11, 5.52, 1.6, 2.6, C(0x111113)); sign(R, 'IRON CITY GYM', -13, 1.68, 5.48, 3.8, 0.84, 0, -1, { fg: '#ffd23a', bg: '#111113' });
  R.item({ id: 'desk', type: 'desk', x: -13, z: 1.9, y: 1.0, r: 2.0, label: 'MEMBERSHIP', dur: 0 }); R.spot('staff', -13, 4.0, Math.PI);
  counter(9, 3, 17, 3.7, 1.08); R.slab('prop', 9, 7.6, 17, 8.4, 0, 0.92, C(0x2a2b2f), stone);
  for (const y of [1.5, 1.95]) { R.box('wood', 9, 8.2, 17, 8.4, y, y + 0.04, oak); for (let x = 9.1; x < 16.9; x += 0.17) if ((x * 13 | 0) % 4) R.box('prop', x, 8.25, x + 0.08, 8.35, y + 0.04, y + 0.04 + 0.18 + ((x * 7 | 0) % 3) * 0.04, C([0x2f6f3a, 0xc9a24a, 0x8a2a26, 0xe8e2d0, 0x3a5a8a][(x * 11 | 0) % 5])); }
  espresso(R, 15.4, 8.0, 0.92, Math.PI);
  for (const x of [10, 11.4, 12.8, 14.2, 15.6]) stool(R, x, 2.3, 0, 'metal', UPH);
  for (const [x, z] of [[20, 3], [20, 6.5], [-21.5, 3], [-21.5, 7]]) { R.drum('metal', x, z, 0.04, 0, 0.73, GRAPH, true, 8); R.drum('wood', x, z, 0.42, 0.73, 0.76, oak, false, 18); for (const s of [-1, 1]) { R.box('prop', x + s * 0.72 - 0.2, z - 0.2, x + s * 0.72 + 0.2, z + 0.2, 0.42, 0.47, C(0x5a6e6a)); R.box('prop', x + s * 0.92 - 0.04, z - 0.2, x + s * 0.92 + 0.04, z + 0.2, 0.47, 0.85, C(0x5a6e6a)); } }
  R.spot('barista', 13, 4.4, Math.PI); R.spot('cafe', 12.8, 1.8, 0);
  R.item({ id: 'cafe', type: 'cafe', x: 13, z: 2.4, y: 1.0, r: 2.2, label: 'THE CAFÉ: BUY A DRINK', dur: 0 });          // (gym.js: drinks that help or hinder your training: life.js)
  plant(R, -6, 1.4, 1.8); plant(R, 6, 1.4, 1.8); plant(R, -24.5, 9, 2.0); plant(R, 24.5, 1.4, 2.0);
  // The front windows (light through them under the gallery and above it).
  for (const [x0, x1] of [[-24, -2], [2, 24]]) { for (const [y0, y1] of [[0.5, M - 0.5], [M + 0.5, H - 0.6]]) { R.box('view', x0, -0.02, x1, 0.0, y0, y1, C(0xffffff).multiplyScalar(1.8)); R.windows.push({ side: 'front', a0: x0, a1: x1, y0, y1 }); } for (let x = x0; x <= x1 + 0.01; x += (x1 - x0) / Math.round((x1 - x0) / 2)) R.box('metal', x - 0.04, -0.01, x + 0.04, 0.06, 0.45, H - 0.55, GRAPH); }
  // ---- On the gallery: the spin studio behind glass (an instructor's bike facing eight), and the cardio balcony.
  R.lift = M;
  const spinW = [[-25.2, 5, Math.PI / 2]], studio = [];
  for (const r of [0, 1]) for (let k = 0; k < 4; k++) studio.push([-22 + k * 2.4, 3 + r * 3.6, -Math.PI / 2]);
  for (const [x, z, f] of spinW.concat(studio)) { const b = spinBike(R, x, z, f); const it = use('spin' + x + ',' + z, 'spin', 'sta', 'SPIN BIKE', b); if (f > 0) { it.busy = true; R.spot('instructor', b.x, b.z, f, { ex: 'spin', item: it.id, seat: b.seat, bar: b.bar, y: M, key: 'ped_f3' }); } }
  R.lift = 0;
  // (the studio's door is in its side, onto the balcony)
  for (const [x0, z0, x1, z1] of [[-26, 9.6, -8, 9.7], [-8.1, 0.2, -8, 3.4], [-8.1, 5.6, -8, 9.7]]) { glassBox(R, x0, z0, x1, z1, M, M + 3); R.block(x0, z0, x1, z1, M, M + 3); R.box('metal', x0, z0, x1, z1, M + 2.95, M + 3.05, GRAPH); }
  R.box('wall', -26, 9.6, -8, 9.7, M + 3, H, C(0xf1eee8)); R.box('wall', -8.1, 0, -8, 9.7, M + 3, H, C(0xf1eee8)); R.box('metal', -8.12, 3.4, -7.98, 5.6, M + 2.4, M + 3.05, GRAPH);
  R.box('prop', -W / 2 + 0.01, 0.4, -W / 2 + 0.05, 9.4, M + 0.6, M + 2.8, C(0x1a1a1c)); R.box('emit', -W / 2 + 0.05, 1.2, -W / 2 + 0.06, 8.6, M + 1.0, M + 1.1, C(0xb0121a).multiplyScalar(1.8));
  for (const z of [2.5, 5, 7.5]) R.panel(-17, z, 16, 0.08, H, C(0xff5a8a), 2.4);
  R.lift = M;
  const rowA = []; for (const x of [-5.6, -3.8, -2, -0.2, 1.6, 3.4]) rowA.push(['tread', x, treadmill(R, x, 8.3, 0)]);
  for (const x of [6.6, 8.4, 10.2, 12]) rowA.push(['cross', x, crossTrainer(R, x, 8.4, 0)]);
  for (const x of [15, 17]) rowA.push(['climb', x, climber(R, x, 8.6, 0)]);
  for (const x of [19.4, 21]) rowA.push(['ubike', x, spinBike(R, x, 4.0, 0, true)]);
  const rows = []; for (const x of [-4, -1, 2, 5]) rows.push(rower(R, x, 3.4, 0));
  R.lift = 0;
  rowA.forEach(([k, x, m], i) => {
    if (k === 'tread') R.item({ id: 'tread' + i, type: 'treadmill', x: m.x, z: m.z, y: M + 1, r: 0.75, label: 'TRAIN: TREADMILL', dur: 0, face: m.f, deck: M });
    else if (k === 'cross') use('cross' + i, 'cross', 'sta', 'CROSS TRAINER', m);
    else if (k === 'climb') use('climb' + i, 'climber', 'sta', 'STAIR CLIMBER', m);
    else use('ubike' + i, 'bike', 'sta', 'EXERCISE BIKE', m);
  });
  rows.forEach((m, i) => use('rower' + i, 'rower', 'both', 'ROWING MACHINE', m));
  for (const it of R.items) if (/^(tread|cross|climb|ubike|rower|spin)/.test(it.id)) { it.deck = M; it.y = R.oy + M + 1; }
  R.spot('runner', rowA[5][2].x, rowA[5][2].z, 0, { tread: 3.0, y: M });
  const xt = R.items.find(i => i.id === 'cross7'); if (xt) { xt.busy = true; R.spot('runner2', xt.x - R.ox, xt.z - R.oz, 0, { ex: 'cross', item: xt.id, y: M, key: 'ped_f4' }); }
  const rw = R.items.find(i => i.id === 'rower3'); if (rw) { rw.busy = true; R.spot('rowerm', rw.x - R.ox, rw.z - R.oz, 0, { ex: 'rower', item: rw.id, seat: rw.seat, y: M, key: 'tee' }); }
  // ---- Free weights: two dumbbell racks under a mirror wall, benches, three squat racks on platforms, two bench presses, a Smith machine, kettlebells.
  for (const [z0, z1] of [[11.5, 17.5], [19, 25]]) {
    R.box('metal', -W / 2 + 0.05, z0, -W / 2 + 0.65, z1, 0, 0.9, C(0x2a2c30), true);
    for (let k = 0; k < 15; k++) { const z = z0 + 0.25 + k * 0.38, r = 0.04 + (k % 15) * 0.0055; dumbbell(R, -W / 2 + 0.35, 0.95, z, 'x', 0.3 + k * 0.012, r); dumbbell(R, -W / 2 + 0.35, 0.5, z, 'x', 0.3 + k * 0.012, r); }
  }
  { const m = new THREE.Mesh(new THREE.PlaneGeometry(14, 2.4), new THREE.MeshStandardMaterial({ color: 0xe8ecef, metalness: 1, roughness: 0.04, envMapIntensity: 1.4 })); m.position.set(R.ox - W / 2 + 0.065, R.oy + 2.2, R.oz + 18.25); m.rotation.y = Math.PI / 2; R.loose.push(m); }
  R.box('prop', -W / 2 + 0.01, 11, -W / 2 + 0.05, 25.5, 0.96, 3.44, C(0x1a1a1c));
  R.item({ id: 'weights', type: 'weights', x: -24.4, z: 14.5, y: 1.0, r: 1.2, label: 'TRAIN: DUMBBELLS', dur: 0, face: -Math.PI / 2 }); R.spot('lifter', -24.4, 22, -Math.PI / 2);
  for (const z of [13.2, 16.2, 20.4, 23.4]) { R.slab('prop', -22.2, z - 0.62, -21.9, z + 0.62, 0, 0.45, black, UPH); R.box('metal', -22.12, z - 0.5, -21.98, z + 0.5, 0, 0.4, steel); }
  [-19.5, -16, -12.5].forEach((x0, i) => {
    const x1 = x0 + 1.6, z0 = 11.6, z1 = 13.0;
    R.box('wood', x0 - 0.5, z0 - 0.5, x1 + 0.5, z1 + 0.5, 0, 0.05, C(0xd8c8b0));
    for (const [x, z] of [[x0, z0], [x1, z0], [x0, z1], [x1, z1]]) R.box('metal', x - 0.04, z - 0.04, x + 0.04, z + 0.04, 0.05, 2.3, dark, true);
    for (const z of [z0, z1]) R.box('metal', x0, z - 0.03, x1, z + 0.03, 2.25, 2.31, dark); for (const x of [x0, x1]) R.box('metal', x - 0.03, z0, x + 0.03, z1, 2.25, 2.31, dark);
    for (const x of [x0, x1]) R.box('metal', x - 0.03, z0, x + 0.03, z1, 0.66, 0.7, steel);
    const bb = barbell(R, (x0 + x1) / 2, 1.42, z1 - 0.05, 'x', 2.2, [0.225, 0.225, 0.2], i), it = use('squat' + i, 'squat', 'str', 'SQUATS', { x: (x0 + x1) / 2, z: z1 + 0.18, f: 0, ...carried(bb) });
    if (i === 1) { it.busy = true; R.spot('squatter', it.x - R.ox, it.z - R.oz, 0, { ex: 'squat', item: it.id, key: 'ped_m3' }); }
  });
  for (const bx of [-20, -15.5]) {
    const z0 = 16.8; R.slab('prop', bx - 0.15, z0 + 0.3, bx + 0.15, z0 + 1.5, 0, 0.44, black, UPH);
    for (const s of [-1, 1]) { R.box('metal', bx + s * 0.55 - 0.03, z0 + 0.22, bx + s * 0.55 + 0.03, z0 + 0.3, 0, 1.12, dark, true); R.box('metal', bx + s * 0.55 - 0.04, z0 + 0.22, bx + s * 0.55 + 0.04, z0 + 0.4, 1.05, 1.1, steel); }
    const bb = barbell(R, bx, 1.12, z0 + 0.3, 'x', 2.0, [0.225, 0.2], 2); use('bench' + bx, 'bench', 'str', 'BENCH PRESS', { x: bx, z: z0 + 2.08, f: 0, seat: 0.44, ...carried(bb) });
  }
  { const s = smith(R, -12, 18.2, Math.PI); use('smith', 'squat', 'str', 'SMITH MACHINE SQUATS', s); }
  R.drum('metal', -10, 23.8, 0.05, 0, 1.1, dark, true, 8); R.box('prop', -10.35, 23.45, -9.65, 24.15, 0, 0.04, dark);
  for (let k = 0; k < 4; k++) { plate(R, -10 - 0.09, 0.3 + k * 0.22, 23.8, 0.2 - k * 0.025, 0); plate(R, -10 + 0.09, 0.3 + k * 0.22, 23.8, 0.2 - k * 0.025, 0); }
  R.box('metal', -16, 24.6, -12.4, 25.0, 0, 0.4, C(0x2a2c30), true); for (let k = 0; k < 10; k++) { const x = -15.85 + k * 0.34, r = 0.07 + k * 0.006; R.drum('prop', x, 24.8, r, 0.4, 0.4 + r * 1.6, C(0x16171a), false, 10); R.box('prop', x - r * 0.6, 24.79, x + r * 0.6, 24.81, 0.4 + r * 1.6, 0.4 + r * 2.1, C(0x16171a)); }
  { const kb = kettlebell(R, -14, 23.9); use('kb', 'kbswing', 'both', 'KETTLEBELL SWINGS', { x: -14, z: 23.3, f: 0, ...kb }); }
  // ---- Two rows of selectorised machines facing each other across an aisle; two leg presses; the cable crossover.
  [['chest', -5], ['shoulder', -2.4], ['lat', 0.2], ['row', 2.8], ['pec', 5.4], ['legext', 8], ['legcurl', 10.6]].forEach(([k, x], i) => { const m = machine(R, x, 14.2, Math.PI, k); const it = use('mA' + i, k, 'str', m.name, m); if (i === 0) { it.busy = true; R.spot('presser', m.x, m.z, Math.PI, { ex: k, item: it.id, seat: m.seat, key: 'ped_m4' }); } });
  [['chest', -5], ['shoulder', -2.4], ['lat', 0.2], ['row', 2.8], ['pec', 5.4]].forEach(([k, x], i) => { const m = machine(R, x, 19.4, 0, k); use('mB' + i, k, 'str', m.name, m); });
  for (const x of [8.2, 11.2]) {
    const K = kit(R, x, 19.4, 0); K.R = R;
    K.box('metal', -0.5, -1.2, 0.5, 1.1, 0, 0.06, GRAPH); const top = stack(K, -0.3, 0.3, -1.2, -0.95, 1.9);
    for (let i = 0; i < 4; i++) K.box('prop', -0.24, -0.85 + i * 0.12, 0.24, -0.7 + i * 0.12, 0.45 + i * 0.22, 0.6 + i * 0.22, UPH);
    K.box('prop', -0.25, -0.35, 0.25, 0.25, 0.4, 0.52, UPH); K.box('metal', -0.06, -0.3, 0.06, 0.2, 0.06, 0.4, SILVER);
    for (const s of [-1, 1]) K.box('metal', s * 0.42 - 0.03, 0.3, s * 0.42 + 0.03, 1.15, 0.06, 0.12, SILVER);
    const plt = looseBox(K, -0.32, 0.42, 0.32, 0.5, 0.4, 1.15, DARKM), p0 = plt.position.clone(), fw = new THREE.Vector3(Math.sin(K.f), 0, Math.cos(K.f)), at = K.P(0, -0.1), st = lifts(top);
    use('legpress' + x, 'legpress', 'str', 'LEG PRESS', { x: at[0], z: at[1], f: 0, seat: 0.52, anim: (w, ex) => { plt.position.copy(p0).addScaledVector(fw, rep(ex.p) * 0.32); st.anim(w, ex); }, reset: () => { plt.position.copy(p0); st.reset(); } });
  }
  { const K = kit(R, 16.5, 16.8, 0); K.R = R;                                                                                       // the cable crossover
    for (const s of [-1, 1]) { stack(K, s * 1.6 - 0.3, s * 1.6 + 0.3, -0.2, 0.15, 2.3); K.box('metal', s * 1.6 - 0.04, 0.15, s * 1.6 + 0.04, 0.25, 0.06, 2.4, SILVER); K.drum('metal', s * 1.5, 0.3, 0.06, 2.1, 2.2, SILVER, false, 10); K.drum('metal', s * 1.5, 0.3, 0.06, 0.25, 0.35, SILVER, false, 10); }
    K.box('metal', -1.7, -0.06, 1.7, 0.08, 2.4, 2.5, GRAPH); K.box('metal', -1.2, 0.0, 1.2, 0.04, 2.25, 2.29, SILVER); }
  R.item({ id: 'cable', type: 'cable', x: 16.5, z: 16.0, y: 1.0, r: 1.0, label: 'TRAIN: CABLE CURLS', dur: 0, face: 0 });
  // ---- Functional: the sled on the turf, the rig (pull-ups), plyo boxes, battle ropes, wall balls; a stretching area.
  { const s = sled(R, -24.45, 28.2); use('sled', 'sled', 'both', 'PUSH THE SLED', { x: -24.45, z: 27.25, f: 0, anim: s.anim, reset: s.reset }, { track: [R.oz + 27.25, R.oz + 38.3] }); }
  const barY = rig(R, -21, 28, -15.4, 29.4, 2.9);
  for (const [x, z, f] of [[-19.8, 28.35 - 0.06, 0], [-16.6, 29.05 + 0.06, Math.PI]]) use('pull' + x, 'pullup', 'str', 'PULL-UPS', { x, z, f, bar: barY });
  for (const [x, h] of [[-21.2, 0.5], [-20.3, 0.6], [-19.3, 0.75]]) R.box('wood', x - 0.38, 31.2, x + 0.38, 31.8, 0, h, oak, true);
  for (let k = 0; k < 5; k++) R.drum('prop', -17.6 + k * 0.42, 31.5, 0.17, 0, 0.34, C([0x2a7aa8, 0xb0121a, 0x2f2f33, 0xf2c230, 0x2f8a3c][k]), false, 12);
  R.box('metal', -19.3, D - 1.0, -18.7, D - 0.4, 0, 0.35, GRAPH, true); { const r = ropes(R, -19, D - 0.7, -5.5); use('ropes', 'ropes', 'both', 'BATTLE ROPES', { x: -19, z: D - 6.6, f: 0, ...r }); }
  for (let x = 13; x < 24; x += 2.6) { R.box('prop', x, 24.5, x + 2.0, 26.5, 0, 0.02, C(0x3a5a6a)); R.drum('prop', x + 1.0, 24.9, 0.075, 0.02, 0.17, C(0x2f2f33), false, 10); }
  R.spot('pt', -17.5, 30.4, -Math.PI * 0.75);
  // ---- Heavy bags on a beam along the back wall, and the kick bags.
  R.box('metal', -14.2, D - 1.1, -5.4, D - 0.9, H - 0.25, H - 0.05, steel);
  [-13.4, -11, -8.6, -6.2].forEach((x, i) => {
    heavyBag(R, x, D - 1.0, { top: H - 0.25, col: [0x1c1c1e, 0x5a1010, 0x1c1c1e, 0x1c2a4a][i] });
    R.item({ id: 'bag' + i, type: 'bag', x, z: D - 1.8, y: 1.3, r: 1.0, label: 'TRAIN: HEAVY BAG', dur: 0, face: 0, bag: R.bags.length - 1 });
  });
  R.spot('boxer', -6.2, D - 1.8, 0, { bag: 3 });
  for (const x of [-4, -2]) { standingBag(R, x, 33.6); R.item({ id: 'kick' + x, type: 'kickbag', x, z: 32.55, y: 1.2, r: 1.0, label: 'TRAIN: KICK BAG', dur: 0, face: 0, bag: R.bags.length - 1 }); }
  // ---- The boxing ring: a raised canvas, four padded corner posts, three ropes a side, steps up to it. (gym.js: train, spar or fight a bout in it.)
  const rx0 = 18.2, rx1 = 24.4, rz0 = 31.4, rz1 = 37.6, rh = 0.62;
  R.slab('prop', rx0, rz0, rx1, rz1, 0, rh, C(0x16161a), C(0x2a4f8a), false);
  for (const [x0, z0, x1, z1] of [[rx0, rz0, rx1, rz0 + 0.2], [rx0, rz1 - 0.2, rx1, rz1], [rx0, rz0, rx0 + 0.2, rz1], [rx1 - 0.2, rz0, rx1, rz1]]) R.boxes.push({ x0: R.ox + x0, x1: R.ox + x1, z0: R.oz + z0, z1: R.oz + z1, y0: R.oy, y1: R.oy + rh + 1.4 });      // (the ropes keep you out, and the boxers in)
  (R.decks || (R.decks = [])).push({ x0: R.ox + rx0, x1: R.ox + rx1, z0: R.oz + rz0, z1: R.oz + rz1, h: rh });
  R.box('prop', rx0 + 0.4, rz0 + 0.4, rx1 - 0.4, rz1 - 0.4, rh, rh + 0.006, C(0x3a64a8));
  R.box('prop', (rx0 + rx1) / 2 - 1.0, (rz0 + rz1) / 2 - 0.35, (rx0 + rx1) / 2 + 1.0, (rz0 + rz1) / 2 + 0.35, rh + 0.006, rh + 0.008, C(0xe8e2d0));       // the club's name on the canvas
  const posts = [[rx0 + 0.15, rz0 + 0.15, red], [rx1 - 0.15, rz0 + 0.15, C(0xf0f0f0)], [rx1 - 0.15, rz1 - 0.15, blue], [rx0 + 0.15, rz1 - 0.15, C(0xf0f0f0)]];
  for (const [x, z, c] of posts) { R.drum('metal', x, z, 0.06, rh, rh + 1.45, steel, false, 10); R.box('prop', x - 0.11, z - 0.11, x + 0.11, z + 0.11, rh + 0.25, rh + 1.35, c); }
  for (let k = 0; k < 3; k++) {
    const y = rh + 0.45 + k * 0.38, t = 0.025, c = [red, C(0xf0f0f0), blue][k];
    R.box('prop', rx0 + 0.15, rz0 + 0.13, rx1 - 0.15, rz0 + 0.17, y - t, y + t, c); R.box('prop', rx0 + 0.15, rz1 - 0.17, rx1 - 0.15, rz1 - 0.13, y - t, y + t, c);
    R.box('prop', rx0 + 0.13, rz0 + 0.15, rx0 + 0.17, rz1 - 0.15, y - t, y + t, c); R.box('prop', rx1 - 0.17, rz0 + 0.15, rx1 - 0.13, rz1 - 0.15, y - t, y + t, c);
  }
  R.box('metal', rx0 - 0.6, rz0 + 1.0, rx0, rz0 + 1.8, 0, 0.3, steel); R.box('metal', rx0 - 0.3, rz0 + 1.0, rx0, rz0 + 1.8, 0.3, 0.5, steel);
  R.spot('sparA', 20.6, 34.5, Math.PI / 2, { ring: rh }); R.spot('sparB', 22.0, 34.5, -Math.PI / 2, { ring: rh });
  R.item({ id: 'ring', type: 'ring', x: rx0 - 0.9, z: rz0 + 1.4, y: 1.0, r: 1.2, label: 'BOXING: TRAIN OR FIGHT', dur: 0, face: Math.PI / 2 });
  R.gymRing = { x0: R.ox + rx0, x1: R.ox + rx1, z0: R.oz + rz0, z1: R.oz + rz1, h: rh };
  for (const [x0, z0, x1, z1] of [[rx0 + 0.3, rz0 + 0.3, rx1 - 0.3, rz0 + 0.4], [rx0 + 0.3, rz1 - 0.4, rx1 - 0.3, rz1 - 0.3], [rx0 + 0.3, rz0 + 0.3, rx0 + 0.4, rz1 - 0.3], [rx1 - 0.4, rz0 + 0.3, rx1 - 0.3, rz1 - 0.3]]) { R.box('prop', x0, z0, x1, z1, H - 2.32, H - 2.25, GRAPH); R.gb.emit.ceil(R.ox + x0, R.oz + z0, R.ox + x1, R.oz + z1, R.oy + H - 2.33, 1, C(0xfff6e6).multiplyScalar(4.2)); }
  for (const [x, z] of [[rx0 + 0.35, rz0 + 0.35], [rx1 - 0.35, rz1 - 0.35], [rx0 + 0.35, rz1 - 0.35], [rx1 - 0.35, rz0 + 0.35]]) R.box('metal', x - 0.006, z - 0.006, x + 0.006, z + 0.006, H - 2.25, H, black);
  R.box('prop', 14, D - 0.04, W / 2, D - 0.01, 0, H, C(0x1f2024)); for (const y of [3.6, 3.85]) R.box('emit', 14.2, D - 0.05, W / 2 - 0.2, D - 0.04, y, y + 0.06, ACC.clone().multiplyScalar(1.6));
  // ---- The karate studio: tatami behind glass walls (a door in the front), mirrors at the back, its own lights.
  const mx0 = 1.2, mx1 = 9.6, mz0 = 31.0, mz1 = D - 0.4;
  for (let a = 0; a < 8; a++) for (let b = 0; b < 7; b++) {
    const x0 = mx0 + a * (mx1 - mx0) / 8, z0 = mz0 + b * (mz1 - mz0) / 7, edge = a === 0 || a === 7 || b === 0 || b === 6, vv = 0.92 + ((a * 7 + b * 3) % 5) * 0.03;
    R.box('prop', x0 + 0.005, z0 + 0.005, x0 + (mx1 - mx0) / 8 - 0.005, z0 + (mz1 - mz0) / 7 - 0.005, 0, 0.04, (edge ? C(0x8a2a26) : C(0x6d7d4e)).multiplyScalar(vv));
  }
  for (const x of [(mx0 + mx1) / 2 - 1.0, (mx0 + mx1) / 2 + 1.0]) R.box('prop', x - 0.04, (mz0 + mz1) / 2 - 0.5, x + 0.04, (mz0 + mz1) / 2 + 0.5, 0.04, 0.042, C(0xf0ece0));
  R.box('wood', 0.4, 30.2, 10.4, D, 0, 0.008, C(0xe2d4bf));
  const glassWall = (x0, z0, x1, z1) => { glassBox(R, x0, z0, x1, z1, 0.05, 3.0); R.boxes.push({ x0: R.ox + x0, x1: R.ox + x1, z0: R.oz + z0, z1: R.oz + z1, y0: R.oy, y1: R.oy + 3.0 }); const along = x1 - x0 > z1 - z0;
    for (const y of [0, 2.98]) R.box('metal', x0 - 0.01, z0 - 0.01, x1 + 0.01, z1 + 0.01, y, y + 0.06, GRAPH);
    const n = Math.max(1, Math.round((along ? x1 - x0 : z1 - z0) / 1.5)); for (let k = 0; k <= n; k++) { const t = k / n; if (along) { const x = x0 + (x1 - x0) * t; R.box('metal', x - 0.03, z0 - 0.01, x + 0.03, z1 + 0.01, 0, 3.0, GRAPH); } else { const z = z0 + (z1 - z0) * t; R.box('metal', x0 - 0.01, z - 0.03, x1 + 0.01, z + 0.03, 0, 3.0, GRAPH); } }
    R.box('prop', x0 - 0.004, z0 - 0.004, x1 + 0.004, z1 + 0.004, 1.15, 1.3, C(0xe6e8ea));
    R.box('wall', x0, z0, x1, z1, 3.0, H, C(0xf1eee8)); };
  glassWall(0.4, 30.15, 4.5, 30.25); glassWall(6.3, 30.15, 10.4, 30.25); glassWall(0.35, 30.25, 0.45, D); glassWall(10.35, 30.25, 10.45, D);
  R.box('wall', 4.5, 30.15, 6.3, 30.25, 2.4, H, C(0xf1eee8));
  { const m = new THREE.Mesh(new THREE.PlaneGeometry(9.6, 2.3), new THREE.MeshStandardMaterial({ color: 0xe8ecef, metalness: 1, roughness: 0.04, envMapIntensity: 1.4 })); m.position.set(R.ox + 5.4, R.oy + 1.6, R.oz + D - 0.03); m.rotation.y = Math.PI; R.loose.push(m); }
  for (const z of [32.6, 35, 37.4]) R.panel(5.4, z, 9.4, 0.06, H, C(0xfff4e2), 4.2);
  R.spot('karA', (mx0 + mx1) / 2 - 1.0, (mz0 + mz1) / 2, Math.PI / 2, { mat: true }); R.spot('karB', (mx0 + mx1) / 2 + 1.0, (mz0 + mz1) / 2, -Math.PI / 2, { mat: true });
  R.item({ id: 'dojo', type: 'dojo', x: 5.4, z: 29.5, y: 1.0, r: 1.2, label: 'KARATE: TRAIN OR SPAR', dur: 0, face: 0 });
  R.gymMat = { x0: R.ox + mx0, x1: R.ox + mx1, z0: R.oz + mz0, z1: R.oz + mz1 };
  // ---- Lockers' corridor (a door in the right wall with a sign), a water fountain, a towel station, more plants; a member walking round.
  R.box('prop', W / 2 - 0.05, 20.8, W / 2 - 0.01, 22.4, 0, 2.3, C(0x6b4f36)); R.box('metal', W / 2 - 0.08, 21.0, W / 2 - 0.05, 21.06, 1.0, 1.3, SILVER); R.box('emit', W / 2 - 0.06, 21.0, W / 2 - 0.04, 22.2, 2.45, 2.7, C(0xf4efe0).multiplyScalar(1.3));
  R.box('prop', W / 2 - 0.45, 23.0, W / 2 - 0.02, 23.5, 0, 1.0, C(0xd8dcdf), true); R.box('metal', W / 2 - 0.4, 23.05, W / 2 - 0.1, 23.45, 1.0, 1.04, SILVER);
  R.box('wood', W / 2 - 0.5, 18.5, W / 2 - 0.02, 19.7, 0, 1.2, oak, true); for (let k = 0; k < 6; k++) R.box('prop', W / 2 - 0.45, 18.6 + k * 0.18, W / 2 - 0.08, 18.74 + k * 0.18, 1.2, 1.3, white);
  plant(R, -0.8, 29.4, 1.7); plant(R, 11.4, 29.4, 1.7); plant(R, 25, 28.5, 2.0); plant(R, -8, 11.2, 2.0);
  R.spot('member', 0, 11.5, 0, { route: [[0, 11.5], [-7, 11.5], [-7, 26], [12, 26], [13.4, 22], [13.4, 11.6]] });
  // ---- The ceiling: dark, with long lines of LED light across it, round ducts under it.
  for (const z of [14, 19, 24, 29, 34]) for (const [x0, x1] of [[-24, -1], [1, 24]]) R.panel((x0 + x1) / 2, z, x1 - x0, 0.08, H, C(0xfff7ec), 4.0);
  for (const z of [12.5, 27]) { const duct = new THREE.Mesh(new THREE.CylinderGeometry(0.36, 0.36, W - 1, 20).rotateZ(Math.PI / 2), new THREE.MeshStandardMaterial({ color: 0xa8aeb4, roughness: 0.35, metalness: 0.9 })); duct.position.set(R.ox, R.oy + H - 0.6, R.oz + z); duct.castShadow = false; R.loose.push(duct); for (let x = -24; x <= 24; x += 6) R.box('metal', x - 0.01, z - 0.01, x + 0.01, z + 0.01, H - 0.24, H, black); }
  R.light(-14, H - 1.2, 18, 1.7); R.light(9, H - 1.2, 18, 1.7); R.light(-12, H - 1.2, 33, 1.6); R.light(14, H - 1.2, 33, 1.7);
};
// ---- A police station (jail.js runs it): the public lobby with the front desk behind glass, and behind a locked steel door the custody suite: a
// corridor and four cells, each with a steel bunk and a thin mattress, a steel toilet and basin, a small barred window high in the back wall and a
// caged light. You can walk into the lobby; you see the cells from the inside when you are arrested (stop.js), and the cell door and the custody door
// open on the morning you are let out. The windows (R.jail.win) and the cell lights (R.jail.lamp) are materials of their own, so the day can pass.
const moving = (R, x0, z0, x1, z1, y0, y1, mat) => { const m = new THREE.Mesh(new THREE.BoxGeometry(x1 - x0, y1 - y0, z1 - z0), mat); m.position.set(R.ox + (x0 + x1) / 2, R.oy + (y0 + y1) / 2, R.oz + (z0 + z1) / 2); m.castShadow = true; return m; };
PLANS.police = function (R, v, rnd) {
  const W = 16, D = 12.6, H = 3.2, CZ = 8.6, navy = C(0x1d2c4a), steel = C(0x8d949b), cream = C(0xe9e4d4), lower = C(0x7f93a8);
  R.shell(W, D, H, { floor: C(0xffffff), floorS: 3, wall: cream, trim: C(0x2a3346), ceil: C(0xb9bbbd) });
  const steelMat = new THREE.MeshStandardMaterial({ color: 0x8d949b, metalness: 0.9, roughness: 0.35, envMapIntensity: 1.1 });
  const J = R.jail = { win: new THREE.MeshBasicMaterial({ color: 0xcfe0ff }), lamp: new THREE.MeshBasicMaterial({ color: 0xffffff }), doors: {}, cell: null, tray: null };
  // Two-tone paint: the lower metre and a bit of every wall a darker blue-grey (the walls' own texture under both).
  R.box('wall', -W / 2, 0.01, -W / 2 + 0.012, D, 0, 1.25, lower); R.box('wall', W / 2 - 0.012, 0.01, W / 2, D, 0, 1.25, lower); R.box('wall', -W / 2, D - 0.012, W / 2, D, 0, 1.25, lower);
  // ---- The lobby: the front desk behind glass, a bench, a notice board, posters.
  R.slab('prop', -2.8, 3.3, 2.8, 4.1, 0, 1.08, navy, C(0xd8d4c8)); glassBox(R, -2.8, 3.62, 2.8, 3.7, 1.08, 2.35); R.box('metal', -2.85, 3.6, 2.85, 3.72, 2.35, 2.42, steel);
  R.box('metal', -0.35, 3.58, 0.35, 3.74, 1.08, 1.12, steel);                                                                    // (the slot under the glass)
  till(R, -1.3, 3.92, 1.08, true); R.put('desk_lamp_arm_01', 2.3, 3.9, 2.6, { y: 1.08, s: 0.55 }); R.put('binder_notebook', 1.3, 3.92, 0.1, { y: 1.08, s: 0.7 }); R.put('clipboard', -2.2, 3.9, 0.4, { y: 1.08 }); for (const x of [-7.3, -6.1, -4.9]) R.put('drawer_cabinet', x, 5.32, Math.PI, { solid: true }); desk(R, 5.9, 3.2, Math.PI, screen); R.put('metal_trash_can', 3.8, 0.55, 0, { solid: true }); R.put('Megaphone_01', -6.1, 5.3, 2.8, { y: 1.765 }); R.put('cardboard_box_01', -4.9, 5.3, 0.1, { y: 1.765 });
  R.item({ id: 'desk', type: 'desk', x: 0, z: 2.75, y: 1.1, r: 1.7, label: 'FRONT DESK', dur: 0 });
  R.slab('prop', -7.65, 1.0, -7.05, 4.4, 0, 0.46, C(0x2b3a52), C(0x3a4a66));                                                       // the bench
  R.box('prop', -7.99, 1.3, -7.96, 3.9, 1.25, 2.3, C(0x8a6a3a)); for (let k = 0; k < 7; k++) { const z = 1.45 + k * 0.34 + rnd() * 0.05, y = 1.4 + (k % 2) * 0.42; R.box('prop', -7.96, z, -7.95, z + 0.22, y, y + 0.3, C(k % 3 ? 0xf2f0e8 : 0xf4e27a)); }
  for (let k = 0; k < 3; k++) { const z = 1.6 + k * 1.1; R.box('prop', 7.95, z, 7.99, z + 0.62, 1.35, 2.2, C(0xf4f1e6)); R.box('prop', 7.94, z + 0.08, 7.95, z + 0.54, 1.75, 2.1, C(0x3a3d44)); R.box('prop', 7.94, z + 0.06, 7.95, z + 0.56, 1.42, 1.52, C(0xb0121a)); }      // WANTED posters
  R.box('prop', -0.75, 5.5, 0.75, 5.55, 2.0, 2.85, navy); sign(R, 'POLICE', 0, 2.05, 5.5, 1.4, 0.75, 0, -1, { fg: '#e6eeff', bg: '#1d3a78', k: 1.1 });                 // the force's crest, lit
  R.spot('sergeant', 0.6, 4.75, Math.PI); R.spot('visitor', -6.6, 3.0, -Math.PI / 2);
  // ---- The partition, and the custody door in it (locked: it opens when you are let out).
  R.box('wall', -W / 2, 5.6, 4.6, 5.85, 0, H, cream, true); R.box('wall', 5.8, 5.6, W / 2, 5.85, 0, H, cream, true); R.box('wall', 4.6, 5.6, 5.8, 5.85, 2.3, H, cream);
  R.box('wall', -W / 2, 5.585, 4.6, 5.6, 0, 1.25, lower); R.box('wall', -W / 2, 5.85, 4.6, 5.865, 0, 1.25, lower);
  { const g = new THREE.Group(); g.add(moving(R, 4.62, 5.66, 5.78, 5.8, 0, 2.28, steelMat)); const pane = moving(R, 5.0, 5.64, 5.4, 5.82, 1.4, 1.9, R.mats.glass); pane.castShadow = false; g.add(pane); R.loose.push(g);
    const box = { x0: R.ox + 4.6, x1: R.ox + 5.8, z0: R.oz + 5.6, z1: R.oz + 5.85, y0: R.oy, y1: R.oy + 2.3 }; R.boxes.push(box); J.doors.custody = { g, box, slide: [1.15, 0], open: 0 }; }
  R.box('prop', 6.0, 5.53, 6.18, 5.6, 1.2, 1.45, C(0x1e2024)); R.box('emit', 6.03, 5.52, 6.15, 5.53, 1.3, 1.4, C(0x5dff8a).multiplyScalar(1.6));         // the keypad
  // ---- The custody corridor and the four cells.
  for (const x of [-4, 0, 4]) { R.box('wall', x - 0.1, CZ, x + 0.1, D, 0, H, cream, true); for (const s of [-1, 1]) R.box('wall', x + s * 0.1 - (s < 0 ? 0.012 : 0), CZ, x + s * 0.1 + (s > 0 ? 0.012 : 0), D, 0, 1.25, lower); }
  for (let i = 0; i < 4; i++) {
    const x0 = -W / 2 + i * 4 + (i ? 0.1 : 0), x1 = -W / 2 + (i + 1) * 4 - (i < 3 ? 0.1 : 0), cx = (x0 + x1) / 2, mine = i === 1;
    // The bars: uprights every 13 cm, three flat bands across, a concrete lintel over them. In your cell, the door is a panel of bars of its own that slides.
    const dx0 = cx + 0.15, dx1 = cx + 1.25;
    for (let x = x0 + 0.08; x < x1 - 0.04; x += 0.13) { if (mine && x > dx0 - 0.02 && x < dx1 + 0.02) continue; R.box('metal', x - 0.016, CZ - 0.02, x + 0.016, CZ + 0.02, 0, 2.45, steel); }
    for (const y of [0.12, 1.1, 2.4]) { if (mine) { R.box('metal', x0, CZ - 0.04, dx0, CZ + 0.04, y - 0.03, y + 0.03, steel); R.box('metal', dx1, CZ - 0.04, x1, CZ + 0.04, y - 0.03, y + 0.03, steel); } else R.box('metal', x0, CZ - 0.04, x1, CZ + 0.04, y - 0.03, y + 0.03, steel); }
    R.box('wall', x0, CZ - 0.1, x1, CZ + 0.1, 2.45, H, cream);
    if (mine) {
      R.boxes.push({ x0: R.ox + x0, x1: R.ox + dx0, z0: R.oz + CZ - 0.05, z1: R.oz + CZ + 0.05, y0: R.oy, y1: R.oy + H }, { x0: R.ox + dx1, x1: R.ox + x1, z0: R.oz + CZ - 0.05, z1: R.oz + CZ + 0.05, y0: R.oy, y1: R.oy + H });
      const g = new THREE.Group(); for (let x = dx0 + 0.06; x < dx1 - 0.03; x += 0.13) g.add(moving(R, x - 0.016, CZ - 0.07, x + 0.016, CZ - 0.03, 0.02, 2.44, steelMat));
      for (const y of [0.12, 1.1, 2.4]) g.add(moving(R, dx0, CZ - 0.09, dx1, CZ - 0.03, y - 0.035, y + 0.035, steelMat));
      g.add(moving(R, dx1 - 0.16, CZ - 0.13, dx1 - 0.04, CZ - 0.07, 1.0, 1.2, steelMat));                                                                 // the lock
      R.loose.push(g); const box = { x0: R.ox + dx0, x1: R.ox + dx1, z0: R.oz + CZ - 0.1, z1: R.oz + CZ + 0.05, y0: R.oy, y1: R.oy + H }; R.boxes.push(box); J.doors.cell = { g, box, slide: [-1.05, 0], open: 0 };
      // The hatch in the bars where the food comes through, and the tray (put there at mealtimes).
      R.box('metal', dx1 + 0.05, CZ - 0.02, dx1 + 0.55, CZ + 0.32, 0.92, 0.96, steel);
      const tray = new THREE.Group(); tray.add(moving(R, dx1 + 0.08, CZ + 0.02, dx1 + 0.52, CZ + 0.3, 0.96, 0.985, new THREE.MeshStandardMaterial({ color: 0x6f7378, roughness: 0.5, metalness: 0.4 })));
      for (const [ox, oz, c] of [[0.17, 0.1, 0xd9c48a], [0.36, 0.1, 0x8a5a2a], [0.27, 0.22, 0x4f8a3a]]) { const m = new THREE.Mesh(new THREE.SphereGeometry(0.055, 10, 6).scale(1, 0.45, 1), new THREE.MeshStandardMaterial({ color: c, roughness: 0.8 })); m.position.set(R.ox + dx1 + ox, R.oy + 1.0, R.oz + CZ + oz); tray.add(m); }
      tray.visible = false; R.loose.push(tray); J.tray = tray;
      // Tally marks scratched by whoever was here before: rows of four strokes and one across.
      for (let gI = 0; gI < 7; gI++) { const z = 9.4 + (gI % 4) * 0.42, y = 1.55 + Math.floor(gI / 4) * 0.32; for (let k = 0; k < 4; k++) R.box('prop', x0 + 0.002, z + k * 0.05, x0 + 0.006, z + k * 0.05 + 0.012, y, y + 0.2, C(0x55534c)); R.box('prop', x0 + 0.003, z - 0.03, x0 + 0.007, z + 0.21, y + 0.09, y + 0.11, C(0x55534c)); }
      J.cell = { x0: R.ox + x0, x1: R.ox + x1, z0: R.oz + CZ, z1: R.oz + D, cx: R.ox + cx, cz: R.oz + 10.6, door: { x: R.ox + (dx0 + dx1) / 2, z: R.oz + CZ } };
    } else R.boxes.push({ x0: R.ox + x0, x1: R.ox + x1, z0: R.oz + CZ - 0.05, z1: R.oz + CZ + 0.05, y0: R.oy, y1: R.oy + H });
    // The bunk: a steel shelf on the wall, a thin blue mattress, a grey blanket folded at the foot, a pillow.
    const bx0 = x0 + 0.06, bx1 = x0 + 0.84;
    R.slab('metal', bx0, 9.4, bx1, 11.5, 0.3, 0.44, steel, C(0x9aa0a8)); R.box('metal', bx0 + 0.05, 9.5, bx0 + 0.11, 11.4, 0, 0.3, steel);
    R.boxes.push({ x0: R.ox + bx0, x1: R.ox + bx1, z0: R.oz + 9.4, z1: R.oz + 11.5, y0: R.oy, y1: R.oy + 0.44 });
    R.box('prop', bx0 + 0.03, 9.45, bx1 - 0.03, 11.45, 0.44, 0.53, C(0x3d5a7a)); R.box('prop', bx0 + 0.05, 9.52, bx1 - 0.05, 9.92, 0.53, 0.6, C(0xe8e6de));
    R.box('prop', bx0 + 0.06, 10.95, bx1 - 0.06, 11.4, 0.53, 0.63, C(0x6b6e74));
    if (mine) R.item({ id: 'bunk', type: 'bunk', x: bx1 + 0.35, z: 10.45, y: 0.6, r: 1.2, label: 'SLEEP', dur: 0 });
    // The steel toilet and basin in the back corner.
    const tx = x1 - 0.42; R.box('metal', tx - 0.3, D - 0.42, tx + 0.3, D - 0.02, 0, 0.42, steel, true); R.drum('metal', tx, D - 0.62, 0.22, 0.22, 0.42, steel, false, 12);
    R.box('metal', tx - 0.3, D - 0.3, tx + 0.3, D - 0.02, 0.42, 1.0, steel); R.box('metal', tx - 0.22, D - 0.46, tx + 0.22, D - 0.3, 0.86, 0.95, steel); R.box('prop', tx - 0.03, D - 0.36, tx + 0.03, D - 0.3, 0.98, 1.05, C(0x30343a));
    // The window: a slot high in the back wall, three bars across it, the sky behind (its colour changes with the hour).
    const wx = cx - 0.3; { const m = new THREE.Mesh(new THREE.PlaneGeometry(0.62, 0.36), J.win); m.position.set(R.ox + wx, R.oy + 2.28, R.oz + D - 0.015); m.rotation.y = Math.PI; R.loose.push(m); }
    R.box('wall', wx - 0.36, D - 0.2, wx + 0.36, D, 2.06, 2.1, cream); R.box('wall', wx - 0.36, D - 0.2, wx + 0.36, D, 2.46, 2.5, cream); R.box('wall', wx - 0.36, D - 0.2, wx - 0.32, D, 2.06, 2.5, cream); R.box('wall', wx + 0.32, D - 0.2, wx + 0.36, D, 2.06, 2.5, cream);
    for (const k of [-0.16, 0, 0.16]) R.box('metal', wx + k - 0.012, D - 0.12, wx + k + 0.012, D - 0.09, 2.1, 2.46, steel);
    // The caged light in the middle of the ceiling.
    { const m = new THREE.Mesh(new THREE.BoxGeometry(0.42, 0.03, 0.22), J.lamp); m.position.set(R.ox + cx, R.oy + H - 0.06, R.oz + 10.6); R.loose.push(m); }
    R.box('metal', cx - 0.25, 10.45, cx + 0.25, 10.75, H - 0.1, H - 0.08, steel); for (const k of [-0.2, 0, 0.2]) R.box('metal', cx + k - 0.006, 10.45, cx + k + 0.006, 10.75, H - 0.1, H, steel);
  }
  // The people: three others in the cells (pacing, shadow-boxing, standing at the bars), and a custody officer walking the corridor.
  R.spot('inmate', -6, 10.4, Math.PI, { act: 'pace', key: 'ped_m2' }); R.spot('inmate', 2.4, 10.2, Math.PI, { act: 'box', key: 'hoodie' }); R.spot('inmate', 6.2, 9.05, Math.PI, { act: 'bars', key: 'ped_m4' });
  R.spot('guard', -6.4, 7.25, Math.PI / 2, { patrol: [-6.4, 6.4] });
  // Lights: the lobby, the corridor (two), and your cell.
  for (const x of [-4.5, 0, 4.5]) R.panel(x, 2.4, 1.6, 0.3, H, C(0xfff6e8), 3); for (const x of [-5, 0, 5]) R.panel(x, 7.2, 1.2, 0.25, H, C(0xf2f6ff), 2.6);
  R.light(0, 2.8, 2.4, 1.1); R.light(-4, 2.9, 7.2, 0.75); R.light(4, 2.9, 7.2, 0.75, 0xeef2ff); R.light(-2, 2.9, 10.6, 0.7);
};
Object.assign(PLANS, VISIT_PLANS, SHOP_PLANS);                                                       // (the buildings you walk into to look round: rooms-visit.js)
export function planFor(kind) {
  const f = PLANS[kind];
  return (R, v) => { const s = (v.seed ?? 1) >>> 0; let a = s + 0x6D2B79F5; const rnd = () => { a = (a + 0x6D2B79F5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; }; f(R, v, rnd); plantMesh(R); };
}
