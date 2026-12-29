// The places you can walk into: what each is worth and how hard it is, where they are in the city, and what their fronts look like from the street.
//
// From the easiest to the hardest: a petrol station (a till and a clerk), a convenience store (a till, a safe, a clerk who may be armed), a jeweller
// (a showroom as big as an office lobby: rows of glass cases, three guards, cameras), a bank (a banking hall with tellers and guards, and behind it
// fourteen vaults, each opened by the manager's key card, a long drill or a rocket) and a museum (patrolling
// guards, sweeping cameras, laser beams round the treasures, a security room to switch them all off). Harder places: quicker police, more stars,
// guards who shoot straighter, and far more money.
import * as THREE from 'three';
import { addCollider } from './city.js';
import { ROOM, ROOM_OF, paneOf } from './behindglass.js';
import { hash3 } from './util.js';
import { SIDEWALK, hw, laneOffset, laneCount } from './grid.js';

const CURB = 0.15;
export const VENUE_TYPES = {
  petrol:   { kind: 'petrol',   name: 'PETROL STATION',   tier: 1, stars: 1, delay: 16, press: [10, 18], dmg: 4.0, aim: 0.8, blurb: 'A till and one clerk', worth: '$300 – $900' },
  shop:     { kind: 'shop',     name: 'CONVENIENCE STORE', tier: 2, stars: 1, delay: 11, press: [7, 12], dmg: 4.5, aim: 0.9, blurb: 'A till, a safe in the back', worth: '$2,400 – $6,000' },
  jeweller: { kind: 'jeweller', name: 'DIAMOND JEWELLER', tier: 3, stars: 2, delay: 6, press: [5, 9], dmg: 5.5, aim: 1.0, blurb: '37 glass cases, three guards, cameras', worth: '$90,000 – $130,000' },
  bank:     { kind: 'bank',     name: 'BANK',             tier: 4, stars: 3, delay: 3, press: [4, 8], dmg: 6.5, aim: 1.1, blurb: 'Fourteen vaults: blow them open with a rocket', worth: '$200,000 – $280,000' },
  // Three more (they take over some of the lots the convenience stores and the jewellers had): a pawn shop, a pharmacy with its drug safe, and a casino.
  pawn:     { kind: 'pawn',     name: 'PAWN SHOP',        tier: 2, stars: 1, delay: 9, press: [6, 11], dmg: 5.0, aim: 0.95, blurb: 'Gold and watches under glass, an armed broker, a safe', worth: '$7,000 – $14,000' },
  pharmacy: { kind: 'pharmacy', name: 'PHARMACY',         tier: 2, stars: 2, delay: 8, press: [6, 10], dmg: 5.0, aim: 0.95, blurb: 'A guard at the door, the drug safe in the dispensary', worth: '$6,000 – $11,000' },
  casino:   { kind: 'casino',   name: 'CASINO',           tier: 4, stars: 3, delay: 4, press: [4, 8], dmg: 6.5, aim: 1.1, blurb: 'Chips on the tables, the cage, a vault and five guards', worth: '$120,000 – $190,000' },
  // And four more: a liquor store, an electronics store (phones and laptops in glass cases), a cash exchange (cheques cashed and gold bought, behind
  // bulletproof glass) and an art gallery (paintings worth a fortune on the walls, guards and cameras).
  liquor:      { kind: 'liquor',      name: 'LIQUOR STORE',      tier: 2, stars: 1, delay: 10, press: [7, 12], dmg: 4.5, aim: 0.9, blurb: 'A till, the back-office safe, a clerk with a shotgun under the counter', worth: '$3,000 – $7,000' },
  electronics: { kind: 'electronics', name: 'ELECTRONICS STORE', tier: 3, stars: 2, delay: 7, press: [6, 10], dmg: 5.0, aim: 0.95, blurb: 'Phones, laptops and watches in glass cases; a guard; the stockroom safe', worth: '$25,000 – $50,000' },
  exchange:    { kind: 'exchange',    name: 'CASH EXCHANGE',     tier: 3, stars: 2, delay: 6, press: [5, 9], dmg: 5.5, aim: 1.0, blurb: 'Three tellers behind bulletproof glass, gold in the back, two guards', worth: '$25,000 – $45,000' },
  guns:        { kind: 'guns',        name: 'GUN SHOP',          tier: 2, stars: 2, delay: 6, press: [5, 9], dmg: 5.5, aim: 1.05, blurb: 'Guns, ammunition, grenades, body armour and add-ons for your car, at the counter (or the till and the safe: the owner is armed)', worth: '$4,500 – $8,000' },
  clothes:     { kind: 'clothes',     name: 'CLOTHING STORE',    tier: 2, stars: 1, delay: 10, press: [7, 12], dmg: 4.5, aim: 0.9, blurb: 'Rails of clothes, a wall of hats; caps and glasses for sale at the counter (or the till and the safe)', worth: '$3,500 – $7,000' },
  gallery:     { kind: 'gallery',     name: 'ART GALLERY',       tier: 4, stars: 3, delay: 4, press: [4, 8], dmg: 6.0, aim: 1.05, blurb: 'Eight paintings worth a fortune, sculptures, guards and cameras', worth: '$120,000 – $320,000' },
  museum:   { kind: 'museum',   name: 'MUSEUM',           tier: 5, stars: 4, delay: 0, press: [3, 6], dmg: 7.5, aim: 1.2, blurb: 'Patrols, cameras, lasers', worth: '$315,000' },
  // Not a place to rob: a gym, to train in (gym.js).
  gym:      { kind: 'gym',      name: 'IRON CITY GYM',    gym: true, tier: 0, stars: 0, blurb: 'Train: hit harder, run faster' },
  // Nor this: a car dealership, to buy a new car in (dealer.js, rooms-dealer.js). The cars are on show inside and on the forecourt out front.
  dealer:   { kind: 'dealer',   name: 'SUNSET MOTORS',    dealer: true, tier: 0, stars: 0, blurb: 'Supercars, luxury SUVs and off-roaders for sale' },
  // Nor this: a police station, with its front desk and its cells (jail.js). Arrested, you are kept here.
  police:   { kind: 'police',   name: 'POLICE STATION',   station: true, tier: 0, stars: 0, blurb: 'The front desk, and the cells' },
  // And every other building: walk in through any wall to look round (rooms-visit.js, visit.js). Nothing to rob, people about.
  office:    { kind: 'office',    name: 'THE OFFICES',         visit: true, tier: 0, stars: 0, blurb: 'A lobby five storeys high, galleries, the floors above' },
  flats:     { kind: 'flats',     name: 'THE FLATS',           visit: true, tier: 0, stars: 0, blurb: 'A loft flat over two floors' },
  home:      { kind: 'home',      name: 'THE HOUSE',           visit: true, tier: 0, stars: 0, blurb: 'A family home' },
  store:     { kind: 'store',     name: 'THE STORE',           visit: true, tier: 0, stars: 0, blurb: 'A department store and supermarket' },
  hotel:     { kind: 'hotel',     name: 'THE HOTEL',           visit: true, tier: 0, stars: 0, blurb: 'A grand lobby and its galleries' },
  cinema:    { kind: 'cinema',    name: 'THE CINEMA',          visit: true, tier: 0, stars: 0, blurb: 'The big screen' },
  // The small businesses, each what its sign says (rooms-shops.js; city.js records the sign: bld.sign).
  diner:     { kind: 'diner',     name: 'THE DINER',           visit: true, tier: 0, stars: 0, blurb: 'Booths, a counter and the kitchen' },
  cafe:      { kind: 'cafe',      name: 'THE CAFÉ',            visit: true, tier: 0, stars: 0, blurb: 'Coffee and cake' },
  laundry:   { kind: 'laundry',   name: 'THE LAUNDERETTE',     visit: true, tier: 0, stars: 0, blurb: 'Washers, dryers, a long wait' },
  bowling:   { kind: 'bowling',   name: 'THE BOWLING ALLEY',   visit: true, tier: 0, stars: 0, blurb: 'Eight lanes, the shoe counter, a snack bar' },
  garage:    { kind: 'garage',    name: 'THE GARAGE',          visit: true, tier: 0, stars: 0, blurb: 'Two bays, a wall of tyres, the parts counter' },
  motel:     { kind: 'motel',     name: 'THE MOTEL',           visit: true, tier: 0, stars: 0, blurb: 'Reception: rooms by the night or the week' },
  church:    { kind: 'church',    name: 'THE CATHEDRAL',       visit: true, tier: 0, stars: 0, blurb: 'The nave and the high altar' },
  warehouse: { kind: 'warehouse', name: 'THE WAREHOUSE',       visit: true, tier: 0, stars: 0, blurb: 'Racking, pallets and forklifts' },
};
// Which kind of room is behind the walls of a building, from what the city knows of it (city.js tags its colliders with `bld`).
// Which kind of inside an ordinary shop's sign makes (its cell in the sign atlas: textures.js SIGN_NAMES), or null.
const SIGN_KIND = ['diner', 'diner', 'motel', 'cafe', 'diner', 'cafe', 'garage', 'garage', 'diner', 'laundry', 'diner', 'bowling', null, 'gym', 'cafe', 'garage'];
export const shopKindOfSign = n => SIGN_KIND[n] || null;
export function insideKindFor(c) {
  const use = c && c.bld && c.bld.use;
  // An ordinary shop (not one of the places built to be robbed, which are tagged venue): what its sign says it is, a diner, a café, a launderette...
  // (It used to be taken for a convenience store, whatever its sign said, and every one had the same inside.)
  if (use === 'shop' && c.bld.venue === false) return (c.bld.sign != null && shopKindOfSign(c.bld.sign)) || 'store';
  if (use && VENUE_TYPES[use]) return use;
  return { glass: 'office', modern: 'office', civic: 'office', apt: 'flats', brick: 'flats', shop: 'store', house: 'home' }[use] || 'warehouse';
}
// The nearest police station that has been built so far (or null).
export function stationNear(x, z) { let best = null, bd = 1e18; for (const v of VENUES.values()) { if (v.kind !== 'police') continue; const d = (v.x - x) ** 2 + (v.z - z) ** 2; if (d < bd) { bd = d; best = v; } } return best; }

// ---- Where they are ------------------------------------------------------------------------------------------------------------------------------------
// Built as the city streams in (a region's buildings are made when it is near); the list stays, and says where every door is.
export const VENUES = new Map();
const cells = new Map(), CELL = 96;
const ck = (x, z) => Math.floor(x / CELL) + ',' + Math.floor(z / CELL);
// (the new city builds each place square-on and then turns it to face its street: newcity.js collects the places made meanwhile, and moves them)
export const VENUE_HOOK = { list: null };
export function addVenue(v) {
  const key = v.kind + Math.round(v.x) + ',' + Math.round(v.z);
  if (VENUES.has(key)) { const o = VENUES.get(key); if (VENUE_HOOK.list) VENUE_HOOK.list.push(o); return o; }
  if (VENUE_HOOK.list) VENUE_HOOK.list.push(v);
  v.id = key; v.seed = (Math.round(v.x * 7.3) * 73856093) ^ (Math.round(v.z * 5.1) * 19349663); VENUES.set(key, v);
  const c = ck(v.x, v.z); (cells.get(c) || cells.set(c, []).get(c)).push(v); return v;
}
// Move a place's door (and its index entry) to (x, z), facing (dx, dz).
export function placeVenue(v, x, z, dx, dz) {
  const a = cells.get(ck(v.x, v.z)); if (a) { const i = a.indexOf(v); if (i >= 0) a.splice(i, 1); }
  v.x = x; v.z = z; v.dx = dx; v.dz = dz; const c = ck(x, z); (cells.get(c) || cells.set(c, []).get(c)).push(v);
}
// The door nearest to a point, within r metres (or null).
export function venueNear(x, z, r = 3.4) {
  let best = null, bd = r * r;
  for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) for (const v of cells.get(ck(x + i * CELL, z + j * CELL)) || []) { const d = (v.x - x) ** 2 + (v.z - z) ** 2; if (d < bd) { bd = d; best = v; } }
  return best;
}
export function venuesWithin(x, z, r) { const out = []; for (const v of VENUES.values()) if ((v.x - x) ** 2 + (v.z - z) ** 2 < r * r) out.push(v); return out; }

// Which place (if any) goes on this lot? Downtown and the middle city get the jewellers, museums and some shops; the outskirts the petrol stations and shops.
export function venueKindFor(zone, lot, faces) {
  const k = venueKindOf(zone, lot, faces); if (k !== 'shop' && k !== 'jeweller') return k;
  // (a second draw from the lot's corner, so the places that were already there stay put: some stores are pawn shops or pharmacies, some jewellers casinos)
  const h2 = hash3(Math.round(lot.x0), Math.round(lot.z0), 97);
  if (k === 'shop') return h2 < 0.13 ? 'pawn' : h2 < 0.25 ? 'pharmacy' : h2 < 0.36 ? 'liquor' : h2 < 0.46 ? 'electronics' : h2 < 0.55 ? 'exchange' : h2 < 0.66 ? 'clothes' : h2 < 0.86 ? 'guns' : 'shop';          // (a gun shop in about one in five)
  return h2 < 0.25 && Math.min(lot.x1 - lot.x0, lot.z1 - lot.z0) >= 22 ? 'casino' : h2 < 0.5 && Math.min(lot.x1 - lot.x0, lot.z1 - lot.z0) >= 20 ? 'gallery' : 'jeweller';
}
function venueKindOf(zone, lot, faces) {
  const w = lot.x1 - lot.x0, d = lot.z1 - lot.z0, h = hash3(Math.round(lot.x0), Math.round(lot.z0), 73);
  if (!faces.length || Math.min(w, d) < 15) return null;
  const gym = w >= 20 && d >= 18, station = w >= 20 && d >= 17;                              // (a gym needs a lot big enough for its hall; a police station for its cells)
  if (zone === 'down' || zone === 'mid') {
    if (h < 0.014 && w >= 34 && d >= 30) return 'museum';
    if (h < 0.05) return 'jeweller';
    if (h < 0.095) return 'shop';
    if (zone === 'mid' && h < 0.135 && w >= 27 && d >= 24) return 'petrol';
    if (h >= 0.135 && h < 0.175 && gym) return 'gym';
    if (h >= 0.175 && h < 0.2 && station) return 'police';
  } else if (zone === 'low') {
    if (h < 0.07 && w >= 27 && d >= 24) return 'petrol';
    if (h < 0.13) return 'shop';
    if (h < 0.17 && gym) return 'gym';
    if (h < 0.19 && station) return 'police';
  } else if (zone === 'sub') {
    if (h < 0.05 && w >= 27 && d >= 24) return 'petrol';
    if (h < 0.09) return 'shop';
    if (h < 0.12 && gym) return 'gym';
    if (h < 0.135 && station) return 'police';
  }
  return null;
}

// ---- What they look like -----------------------------------------------------------------------------------------------------------------------------
const col = (r, g, b) => new THREE.Color(r, g, b);
// A front door in a building's face, and the place registered at the pavement in front of it. The door sits back in a portal (the jambs and the head stand
// out from the wall, in the front's cladding): a pair of glass leaves in a slim metal frame (vmetal: real brushed aluminium, or brass, that reflects
// the street), each with a kick plate and a push bar on stand-offs, a threshold, and through the glass (vglass, city.js) the lit inside of the place.
function frontDoor(city, ctx, b, f, kind, o = {}) {
  const G = ctx.gb, h = o.h || 2.5, W = o.w || 2.1, clad = o.clad || col(0.15, 0.15, 0.16), metal = o.metal || col(0.66, 0.68, 0.71), room = ROOM_OF[kind] ?? ROOM.lobby, Y = CURB;
  const fb = (gb, t0, t1, o0, o1, y0, y1, c) => city.faceBox(gb, b, f, t0, t1, o0, o1, y0, y1, c);
  fb(G.props, -W / 2 - 0.34, -W / 2, 0, 0.3, Y, Y + h + 0.42, clad); fb(G.props, W / 2, W / 2 + 0.34, 0, 0.3, Y, Y + h + 0.42, clad); fb(G.props, -W / 2 - 0.34, W / 2 + 0.34, 0, 0.3, Y + h, Y + h + 0.42, clad);
  fb(G.vmetal, -W / 2, -W / 2 + 0.06, 0, 0.1, Y, Y + h, metal); fb(G.vmetal, W / 2 - 0.06, W / 2, 0, 0.1, Y, Y + h, metal); fb(G.vmetal, -W / 2, W / 2, 0, 0.1, Y + h - 0.08, Y + h, metal); fb(G.vmetal, -0.035, 0.035, 0, 0.1, Y, Y + h - 0.08, metal);
  for (const [t0, t1] of [[-W / 2 + 0.06, -0.035], [0.035, W / 2 - 0.06]]) {
    fb(G.vglass, t0 + 0.04, t1 - 0.04, 0.035, 0.05, Y + 0.3, Y + h - 0.12, paneOf(room, f, t0 + 0.04, t1 - 0.04, 0, 0.3));          // the glass, and the photograph of a room behind it (behindglass.js)
    fb(G.vmetal, t0, t1, 0.03, 0.075, Y, Y + 0.3, metal); fb(G.vmetal, t0, t1, 0.03, 0.075, Y + h - 0.12, Y + h - 0.08, metal);     // the bottom rail (kick plate) and top rail
    fb(G.vmetal, t0, t0 + 0.04, 0.03, 0.075, Y, Y + h - 0.08, metal); fb(G.vmetal, t1 - 0.04, t1, 0.03, 0.075, Y, Y + h - 0.08, metal);
    fb(G.vmetal, t0 + 0.12, t1 - 0.12, 0.13, 0.16, Y + 1.0, Y + 1.04, metal);                                       // the push bar
    for (const tt of [t0 + 0.16, t1 - 0.16]) fb(G.vmetal, tt - 0.012, tt + 0.012, 0.075, 0.13, Y + 1.005, Y + 1.035, metal);
  }
  fb(G.props, -W / 2 - 0.34, W / 2 + 0.34, 0, 0.55, Y - 0.02, Y + 0.03, col(0.55, 0.54, 0.52));                       // the threshold
  const [px, pz] = city.facePt(b, f, 0, 2.0);
  return addVenue({ kind, x: px, z: pz, dx: f.dir[0], dz: f.dir[1] });
}
// A display window (or a run of shop-front glazing) from t0 to t1, y0 to y1 above the pavement: glass in a slim frame, with mullions every `bay` metres,
// standing a little out from the wall, and behind it the inside: o.room, the number of its photograph (behindglass.js), its middle at o.centre along the wall.
export function glazing(city, ctx, b, f, t0, t1, y0, y1, o = {}) {
  const G = ctx.gb, metal = o.metal || col(0.66, 0.68, 0.71), bay = o.bay || 1.6, Y = CURB, fr = o.frame ?? 0.06;
  const fb = (gb, a0, a1, o0, o1, ya, yb, c) => city.faceBox(gb, b, f, a0, a1, o0, o1, ya, yb, c);
  fb(G.vglass, t0, t1, 0.03, 0.05, Y + y0, Y + y1, paneOf(o.room ?? ROOM.lobby, f, t0, t1, o.centre || 0, y0));
  fb(G.vmetal, t0 - fr, t1 + fr, 0, 0.09, Y + y0 - fr, Y + y0, metal); fb(G.vmetal, t0 - fr, t1 + fr, 0, 0.09, Y + y1, Y + y1 + fr, metal);
  const n = Math.max(1, Math.round((t1 - t0) / bay)); for (let k = 0; k <= n; k++) { const t = t0 + (t1 - t0) * k / n; fb(G.vmetal, t - fr / 2, t + fr / 2, 0, 0.09, Y + y0, Y + y1, metal); }
  if (o.riser) fb(G.props, t0 - fr, t1 + fr, 0, 0.06, Y, Y + y0 - fr, o.riser);                                       // the stall riser under it
}
// A sign above the door, and a small lit panel on the pavement edge so it can be seen from the road.
function signOver(city, ctx, b, f, cell, y, w, h, o = 0.3) { city.faceSign(ctx, b, f, cell, 0, o, CURB + y, w, h); }

export function buildVenue(city, ctx, lot, faces, zone, kind, rnd) {
  ctx.use = kind; try { return buildVenueOf(city, ctx, lot, faces, zone, kind, rnd); } finally { ctx.use = null; }          // (its walls lead into it too: city.js tags its building)
}
function buildVenueOf(city, ctx, lot, faces, zone, kind, rnd) {
  const f = faces[0], G = ctx.gb, along = f.dir[0] !== 0 ? lot.z1 - lot.z0 : lot.x1 - lot.x0, depth = f.dir[0] !== 0 ? lot.x1 - lot.x0 : lot.z1 - lot.z0;
  const g = 0.8 + rnd() * 0.8, b = { x0: lot.x0 + g, z0: lot.z0 + g, x1: lot.x1 - g, z1: lot.z1 - g };
  for (const ff of faces) { if (ff.dir[0] < 0) b.x0 = lot.x0 + 0.3; if (ff.dir[0] > 0) b.x1 = lot.x1 - 0.3; if (ff.dir[1] < 0) b.z0 = lot.z0 + 0.3; if (ff.dir[1] > 0) b.z1 = lot.z1 - 0.3; }
  const set = (key, v) => { if (key === 'x0') b.x0 = v; else if (key === 'x1') b.x1 = v; else if (key === 'z0') b.z0 = v; else b.z1 = v; };
  if (kind === 'petrol') {
    // The kiosk at the back of the lot (7 m deep, about 12 wide), a canopy over the pumps between it and the road, and a tall price sign.
    const kw = Math.min(13, along - 8), kd = 7, mid = f.dir[0] !== 0 ? (lot.z0 + lot.z1) / 2 : (lot.x0 + lot.x1) / 2, forecourt = Math.min(13, depth - kd - 2);
    if (f.dir[0] !== 0) { const back = f.dir[0] < 0 ? lot.x1 - 1 : lot.x0 + 1; b.z0 = mid - kw / 2; b.z1 = mid + kw / 2; if (f.dir[0] < 0) { b.x1 = back; b.x0 = back - kd; } else { b.x0 = back; b.x1 = back + kd; } }
    else { const back = f.dir[1] < 0 ? lot.z1 - 1 : lot.z0 + 1; b.x0 = mid - kw / 2; b.x1 = mid + kw / 2; if (f.dir[1] < 0) { b.z1 = back; b.z0 = back - kd; } else { b.z0 = back; b.z1 = back + kd; } }
    city.buildMass(ctx, b, 'brick', 4.2, [], rnd, { rect: true, color: col(0.9, 0.88, 0.82) });
    city.faceBox(G.props, b, f, -kw / 2 - 0.2, kw / 2 + 0.2, 0, 1.0, CURB + 3.2, CURB + 3.5, col(0.75, 0.1, 0.12));                    // the red fascia
    signOver(city, ctx, b, f, 4, 3.55, 5.2, 1.3, 0.1);
    const door = frontDoor(city, ctx, b, f, 'petrol', { h: 2.4, w: 2.0, clad: col(0.75, 0.1, 0.12) });
    for (const s of [-1, 1]) glazing(city, ctx, b, f, s > 0 ? 1.45 : -kw / 2 + 0.6, s > 0 ? kw / 2 - 0.6 : -1.45, 0.7, 2.6, { room: ROOM_OF[kind], riser: col(0.75, 0.1, 0.12), bay: 1.4 });
    // Canopy: a flat roof on four posts, with the pumps under it.
    const cw = Math.min(11, kw), cd = Math.min(7, forecourt - 1); const cb = { x0: b.x0, x1: b.x1, z0: b.z0, z1: b.z1 };
    const [qx, qz] = city.facePt(b, f, 0, forecourt * 0.62), cx0 = qx - (f.dir[0] !== 0 ? cd / 2 : cw / 2), cx1 = qx + (f.dir[0] !== 0 ? cd / 2 : cw / 2), cz0 = qz - (f.dir[0] !== 0 ? cw / 2 : cd / 2), cz1 = qz + (f.dir[0] !== 0 ? cw / 2 : cd / 2);
    G.props.box(cx0, cz0, cx1, cz1, CURB + 5.0, CURB + 5.6, 4, col(0.92, 0.92, 0.9)); G.props.box(cx0 - 0.1, cz0 - 0.1, cx1 + 0.1, cz1 + 0.1, CURB + 5.45, CURB + 5.6, 4, col(0.75, 0.1, 0.12));
    for (const [px, pz] of [[cx0 + 0.4, cz0 + 0.4], [cx1 - 0.4, cz0 + 0.4], [cx0 + 0.4, cz1 - 0.4], [cx1 - 0.4, cz1 - 0.4]]) { G.props.box(px - 0.2, pz - 0.2, px + 0.2, pz + 0.2, CURB, CURB + 5.0, 3, col(0.85, 0.85, 0.85)); addCollider({ type: 'circ', x: px, z: pz, r: 0.35 }, ctx.colliders); }
    const alongX = f.dir[0] === 0;                                                                              // the pumps: two islands under the canopy
    for (const t of [0.3, 0.7]) {
      const ax = alongX ? cx0 + (cx1 - cx0) * t : (cx0 + cx1) / 2, az = alongX ? (cz0 + cz1) / 2 : cz0 + (cz1 - cz0) * t;
      G.props.box(ax - 0.4, az - 0.4, ax + 0.4, az + 0.4, CURB, CURB + 0.2, 3, col(0.6, 0.6, 0.58)); G.props.box(ax - 0.28, az - 0.28, ax + 0.28, az + 0.28, CURB + 0.2, CURB + 1.5, 3, col(0.85, 0.12, 0.14)); G.props.box(ax - 0.3, az - 0.3, ax + 0.3, az + 0.3, CURB + 1.5, CURB + 1.65, 3, col(0.1, 0.1, 0.1));
      addCollider({ type: 'box', x0: ax - 0.45, x1: ax + 0.45, z0: az - 0.45, z1: az + 0.45 }, ctx.colliders);
    }
    const [sx, sz] = city.facePt({ x0: lot.x0, x1: lot.x1, z0: lot.z0, z1: lot.z1 }, f, (rnd() < 0.5 ? -1 : 1) * (along / 2 - 2), 1.0);
    G.props.box(sx - 0.2, sz - 0.2, sx + 0.2, sz + 0.2, CURB, CURB + 7.0, 3, col(0.8, 0.8, 0.8)); city.faceSign(ctx, { x0: sx, x1: sx, z0: sz, z1: sz }, f, 4, 0, 0.3, CURB + 5.2, 2.8, 1.4);
    addCollider({ type: 'box', x0: sx - 0.25, x1: sx + 0.25, z0: sz - 0.25, z1: sz + 0.25 }, ctx.colliders); return door;
  }
  if (kind === 'shop' || kind === 'pawn' || kind === 'pharmacy' || kind === 'liquor' || kind === 'electronics' || kind === 'exchange' || kind === 'clothes' || kind === 'guns') {
    // (a pawn shop and a pharmacy have the store's front, in their own colours and with their own sign; the same draws from rnd, so the street is unchanged)
    city.buildMass(ctx, b, 'brick', 8.5, faces, rnd, { rect: true });
    const W = Math.min(along - 3, 11), brand0 = [col(0.1, 0.42, 0.22), col(0.68, 0.12, 0.12), col(0.12, 0.26, 0.6)][(rnd() * 3) | 0], brand = kind === 'pawn' ? col(0.55, 0.4, 0.12) : kind === 'pharmacy' ? col(0.08, 0.5, 0.26) : kind === 'liquor' ? col(0.42, 0.06, 0.1) : kind === 'clothes' ? col(0.06, 0.06, 0.07) : kind === 'guns' ? col(0.45, 0.06, 0.04) : kind === 'electronics' ? col(0.05, 0.3, 0.62) : kind === 'exchange' ? col(0.82, 0.62, 0.08) : brand0;
    city.faceBox(G.props, b, f, -W / 2 - 0.2, W / 2 + 0.2, 0, 0.02, CURB, CURB + 3.2, col(0.2, 0.21, 0.22));                         // the front's dark surround (flat on the wall: the glass and the door stand in front of it)
    for (const s of [-1, 1]) glazing(city, ctx, b, f, s > 0 ? 1.55 : -W / 2 + 0.1, s > 0 ? W / 2 - 0.1 : -1.55, 0.55, 2.95, { room: ROOM_OF[kind], riser: col(0.16, 0.17, 0.18), bay: 1.5 });
    city.faceBox(G.props, b, f, -W / 2 - 0.3, W / 2 + 0.3, 0, 0.3, CURB + 3.2, CURB + 3.9, brand);                                // the fascia, in the brand's colour
    city.faceBox(G.props, b, f, -W / 2 - 0.35, W / 2 + 0.35, 0, 1.3, CURB + 3.9, CURB + 3.98, col(0.2, 0.2, 0.21));               // a canopy over the front
    signOver(city, ctx, b, f, ({ pawn: -28, pharmacy: -29, liquor: -26, electronics: -27, exchange: -31, clothes: -25, guns: -24 })[kind] ?? 5, 3.15, Math.min(7, W * 0.7), 0.82, 0.32);
    const door = frontDoor(city, ctx, b, f, kind, { h: 2.6, w: 2.0, clad: col(0.2, 0.21, 0.22) });
    if (kind === 'pharmacy') for (const s of [-1, 1]) { const t = s * (W / 2 + 0.9); city.faceBox(G.props, b, f, t - 0.5, t + 0.5, 0, 0.12, CURB + 2.7, CURB + 2.9, col(0.2, 1.6, 0.6)); city.faceBox(G.props, b, f, t - 0.1, t + 0.1, 0, 0.12, CURB + 2.3, CURB + 3.3, col(0.2, 1.6, 0.6)); }      // (a green cross each side)
    const [kx, kz] = city.facePt(b, f, W / 2 + 2, 0.8); G.props.box(kx - 0.45, kz - 0.45, kx + 0.45, kz + 0.45, CURB, CURB + 1.3, 3, col(0.8, 0.5, 0.2)); addCollider({ type: 'box', x0: kx - 0.5, x1: kx + 0.5, z0: kz - 0.5, z1: kz + 0.5 }, ctx.colliders);       // a newspaper stand
    return door;
  }
  if (kind === 'jeweller' || kind === 'casino' || kind === 'gallery') {
    // (a casino has the jeweller's front, in deep red and gold with its name in lights; a gallery in pale stone and bronze: the same draws from rnd)
    const casino = kind === 'casino', gallery = kind === 'gallery';
    city.buildMass(ctx, b, 'modern', 12 + Math.floor(rnd() * 3) * 3.5, faces, rnd, { rect: true, color: casino ? col(0.32, 0.05, 0.08) : gallery ? col(0.86, 0.84, 0.8) : col(0.18, 0.16, 0.16) });
    // A front of polished black stone with brass: two deep-set display windows (lit cases behind them) in brass frames, brass bands, a brass door.
    // (a showroom as big as an office lobby inside: the front is as wide as the lot allows, up to 24 m, with four display windows when there is room)
    const W = Math.min(along - 4, 24), gold = gallery ? col(0.45, 0.32, 0.2) : col(0.92, 0.72, 0.38), stone = casino ? col(0.2, 0.02, 0.04) : gallery ? col(0.82, 0.8, 0.76) : col(0.045, 0.042, 0.045);
    // (the stone is built round the openings, standing 0.24 m proud, so the windows and the door are set deep into it)
    city.faceBox(G.props, b, f, -W / 2, W / 2, 0, 0.02, CURB, CURB + 3.6, stone);
    const wins = (W >= 20 ? [-W / 2 + 3.2, -W / 2 + 7.8, W / 2 - 7.8, W / 2 - 3.2] : [-W / 2 + 3.2, W / 2 - 3.2]), P = 0.24, fb = (t0, t1, y0, y1) => city.faceBox(G.props, b, f, t0, t1, 0, P, CURB + y0, CURB + y1, stone);
    fb(-W / 2, W / 2, 2.98, 3.6);
    const gaps = [-W / 2, ...wins.filter(c => c < 0).flatMap(c => [c - 1.95, c + 1.95]), -1.3, 1.3, ...wins.filter(c => c > 0).flatMap(c => [c - 1.95, c + 1.95]), W / 2];          // (the solid stone between the openings, left to right)
    for (let i = 0; i < gaps.length; i += 2) if (gaps[i + 1] - gaps[i] > 0.01) fb(gaps[i], gaps[i + 1], 0, 2.98);
    for (const c of wins) { fb(c - 1.95, c + 1.95, 0, 0.68); glazing(city, ctx, b, f, c - 1.85, c + 1.85, 0.75, 2.88, { metal: gold, room: ROOM_OF[kind], bay: 3.7, frame: 0.05 }); }
    city.faceBox(G.vmetal, b, f, -W / 2 - 0.05, W / 2 + 0.05, 0.22, 0.27, CURB + 3.5, CURB + 3.57, gold); city.faceBox(G.vmetal, b, f, -W / 2 - 0.05, W / 2 + 0.05, 0.22, 0.27, CURB + 0.6, CURB + 0.66, gold);
    city.faceBox(G.props, b, f, -W / 2 - 0.2, W / 2 + 0.2, 0, 0.42, CURB + 3.62, CURB + 4.8, stone);
    signOver(city, ctx, b, f, casino ? -30 : gallery ? -22 : 6, 3.7, Math.min(casino ? 9 : 6.5, W * 0.55), casino ? 1.4 : 1.0, 0.44);
    if (casino) for (let q = 0; q < 14; q++) { const t = -W / 2 + 0.6 + q * (W - 1.2) / 13; city.faceBox(G.props, b, f, t - 0.12, t + 0.12, 0.4, 0.46, CURB + 4.86, CURB + 5.1, col(2.4, 1.8, 0.8)); }      // (a row of bulbs along the top)
    const door = frontDoor(city, ctx, b, f, kind, { h: 2.6, w: 1.9, clad: stone, metal: gold, room: ROOM_OF[kind] });
    for (const t of [-1.6, 1.6]) { const [px, pz] = city.facePt(b, f, t, 1.0); G.props.box(px - 0.08, pz - 0.08, px + 0.08, pz + 0.08, CURB, CURB + 1.0, 3, gold); addCollider({ type: 'circ', x: px, z: pz, r: 0.25 }, ctx.colliders); }
    return door;
  }
  if (kind === 'gym') {
    // A big plain hall: brick, a wall of tall dark windows with the gym lit up behind them, a black-and-yellow fascia, the sign, a bike rack.
    city.buildMass(ctx, b, 'brick', 7.5 + Math.floor(rnd() * 2) * 3.5, faces, rnd, { rect: true, color: col(0.55, 0.53, 0.52) });
    const W = Math.min(along - 3, 15), black = col(0.06, 0.06, 0.07), yellow = col(0.95, 0.76, 0.19);
    city.faceBox(G.props, b, f, -W / 2, W / 2, 0, 0.02, CURB, CURB + 4.2, black);                                                // the front: a dark steel curtain wall
    const steel = col(0.2, 0.21, 0.23);
    for (const s of [-1, 1]) glazing(city, ctx, b, f, s > 0 ? 1.55 : -W / 2 + 0.25, s > 0 ? W / 2 - 0.25 : -1.55, 0.35, 4.0, { metal: steel, room: ROOM_OF[kind], bay: 1.5, frame: 0.08 });
    city.faceBox(G.props, b, f, -W / 2 - 0.3, W / 2 + 0.3, 0, 0.5, CURB + 4.2, CURB + 5.2, black); city.faceBox(G.props, b, f, -W / 2 - 0.3, W / 2 + 0.3, 0, 0.52, CURB + 4.2, CURB + 4.32, yellow); city.faceBox(G.props, b, f, -W / 2 - 0.3, W / 2 + 0.3, 0, 0.52, CURB + 5.08, CURB + 5.2, yellow);
    city.faceSign(ctx, b, f, -23, 0, 0.56, CURB + 4.25, Math.min(6, W * 0.5), 0.92);                                             // (cell 13 of the sign atlas: GYM)
    const door = frontDoor(city, ctx, b, f, 'gym', { h: 2.8, w: 2.2, clad: black, metal: steel, room: ROOM_OF[kind] });
    const [kx, kz] = city.facePt(b, f, W / 2 + 1.8, 0.9); for (let k = 0; k < 3; k++) { const o = k * 0.55 - 0.55, ax = f.dir[0] !== 0 ? 0 : o, az = f.dir[0] !== 0 ? o : 0; G.props.box(kx + ax - 0.03, kz + az - 0.03, kx + ax + 0.03, kz + az + 0.03, CURB, CURB + 0.8, 3, col(0.7, 0.72, 0.75)); }
    addCollider({ type: 'box', x0: kx - 0.7, x1: kx + 0.7, z0: kz - 0.7, z1: kz + 0.7 }, ctx.colliders);
    return door;
  }
  if (kind === 'dealer') {
    // A showroom of glass two storeys high, set back behind a forecourt of polished stone where three cars stand on show at an angle, each on its own
    // lit plinth; a white fascia with the name in lights over the glass, a canopy over the door, and a tall sign at the pavement's edge. The cars on the
    // forecourt are drawn by dealer.js (venue.show says where); the one you buy is waiting where venue.handover says, pointing the way the traffic goes.
    const fore = Math.min(12, depth * 0.3), H0 = CURB;
    if (f.dir[0] < 0) b.x0 = lot.x0 + fore; else if (f.dir[0] > 0) b.x1 = lot.x1 - fore; else if (f.dir[1] < 0) b.z0 = lot.z0 + fore; else b.z1 = lot.z1 - fore;
    city.buildMass(ctx, b, 'glass', 10.5, faces, rnd, { rect: true, color: col(0.8, 0.83, 0.86) });
    const W = Math.min(along - 3, 36), frame = col(0.78, 0.8, 0.83), white = col(0.94, 0.94, 0.93), dark = col(0.08, 0.085, 0.09);
    city.faceBox(G.props, b, f, -W / 2 - 0.3, W / 2 + 0.3, 0, 0.02, H0, H0 + 6.6, dark);                                                   // (the dark backing the glass stands on)
    for (const s of [-1, 1]) glazing(city, ctx, b, f, s > 0 ? 1.7 : -W / 2 + 0.2, s > 0 ? W / 2 - 0.2 : -1.7, 0.08, 6.4, { metal: frame, room: ROOM_OF[kind], bay: 3.2, frame: 0.07 });
    glazing(city, ctx, b, f, -1.7, 1.7, 3.3, 6.4, { metal: frame, room: ROOM_OF[kind], bay: 3.4, frame: 0.07 });
    city.faceBox(G.props, b, f, -W / 2 - 0.45, W / 2 + 0.45, 0, 0.7, H0 + 6.6, H0 + 8.0, white); city.faceBox(G.props, b, f, -W / 2 - 0.45, W / 2 + 0.45, 0, 0.72, H0 + 6.6, H0 + 6.7, dark);
    city.faceSign(ctx, b, f, -32, 0, 0.73, H0 + 6.75, Math.min(11, W * 0.42), 1.15);                                                        // (cell 22 of the sign atlas: SUNSET MOTORS)
    city.faceBox(G.props, b, f, -2.6, 2.6, 0, 2.6, H0 + 3.15, H0 + 3.3, white);                                                              // the canopy over the door
    const door = frontDoor(city, ctx, b, f, 'dealer', { h: 2.95, w: 2.6, clad: col(0.2, 0.21, 0.23), metal: frame, room: ROOM_OF[kind] });
    // The forecourt: polished dark stone from the glass to the pavement, with a light strip along its edge.
    const lb = { x0: lot.x0, x1: lot.x1, z0: lot.z0, z1: lot.z1 };
    city.faceBox(G.props, b, f, -along / 2 + 0.4, along / 2 - 0.4, 0, fore - 0.6, H0, H0 + 0.03, col(0.16, 0.165, 0.17));
    city.faceBox(G.props, b, f, -along / 2 + 0.4, along / 2 - 0.4, fore - 0.75, fore - 0.6, H0, H0 + 0.045, col(0.9, 0.92, 0.95));
    // Three cars on show, at an angle to the glass, each on a pale plinth (solid: you walk and drive round them); not in front of the door.
    const nx = f.dir[0], nz = f.dir[1], ax = -nz, az = nx, faceYaw = Math.atan2(nx, nz), show = [];
    const ids = ['furia', 'r9turbo', 'sovereign', 'halcyon', 'bergwagen', 'vitesse', 'r9rs'], k0 = Math.floor(hash3(Math.round(lot.x0), Math.round(lot.z0), 41) * ids.length);
    const ts = along > 34 ? [-along * 0.33, along * 0.2, along * 0.38] : [-along * 0.32, along * 0.3];
    ts.forEach((t, i) => {
      const [px, pz] = city.facePt(b, f, t, fore * 0.5), h = faceYaw + (t < 0 ? -0.65 : 0.65) + Math.PI;
      const pts = []; for (let k = 0; k < 28; k++) { const a = k / 28 * Math.PI * 2; pts.push([px + Math.cos(a) * 3.0, pz + Math.sin(a) * 3.0]); }
      G.props.extrude(pts, H0, H0 + 0.08, 2, 2, col(0.86, 0.87, 0.88), 0, true); G.props.cap(pts.slice().reverse(), H0 + 0.08, 2, col(0.86, 0.87, 0.88));
      for (const o of [-1.3, 0, 1.3]) addCollider({ type: 'circ', x: px + Math.sin(h) * o, z: pz + Math.cos(h) * o, r: 1.05 }, ctx.colliders);
      show.push({ id: ids[(k0 + i * 2) % ids.length], x: px, z: pz, y: H0 + 0.08, h });
    });
    // The tall sign at the pavement's edge, by the forecourt's end.
    const [sx, sz] = city.facePt(lb, f, along / 2 - 1.6, 0.9);
    G.props.box(sx - 0.35, sz - 0.35, sx + 0.35, sz + 0.35, H0, H0 + 6.2, 3, white); city.faceSign(ctx, { x0: sx, x1: sx, z0: sz, z1: sz }, f, -32, 0, 0.37, H0 + 4.6, 3.4, 1.2);
    addCollider({ type: 'box', x0: sx - 0.4, x1: sx + 0.4, z0: sz - 0.4, z1: sz + 0.4 }, ctx.colliders);
    // Where a car you buy is left for you: in the kerb lane of the road in front of the door, facing the way the traffic on this side goes (on the right).
    const [hx, hz] = city.facePt(lb, f, 0, f.toLane ?? SIDEWALK + hw(f.line) - laneOffset(f.line, laneCount(f.line) - 1));      // (f.toLane: the new city says how far)
    door.show = show; door.handover = { x: hx, z: hz, y: H0, h: Math.atan2(-nz, nx) }; door.front = { ax, az, nx, nz };
    return door;
  }
  if (kind === 'police') {
    // A civic building in pale stone: a dark glass front, a navy band with a chequered strip along its foot and POLICE in white over the door, a lamp
    // on a bracket each side of the door, steps up to it, and a bollard or two on the pavement.
    city.buildMass(ctx, b, 'modern', 10.5 + Math.floor(rnd() * 2) * 3.5, faces, rnd, { rect: true, color: col(0.78, 0.76, 0.72) });
    const W = Math.min(along - 3, 14), navy = col(0.05, 0.1, 0.26), white = col(0.93, 0.94, 0.96);
    city.faceBox(G.props, b, f, -W / 2, W / 2, 0, 0.02, CURB, CURB + 3.4, col(0.11, 0.13, 0.16));
    for (const s of [-1, 1]) glazing(city, ctx, b, f, s > 0 ? 1.75 : -W / 2 + 0.2, s > 0 ? W / 2 - 0.2 : -1.75, 0.6, 3.15, { room: ROOM_OF[kind], bay: 1.6 });
    city.faceBox(G.props, b, f, -W / 2 - 0.3, W / 2 + 0.3, 0, 0.45, CURB + 3.4, CURB + 4.5, navy);
    const n = Math.max(8, Math.round((W + 0.6) / 0.45)); for (let k = 0; k < n; k++) { const t0 = -W / 2 - 0.3 + k * (W + 0.6) / n, t1 = t0 + (W + 0.6) / n; city.faceBox(G.props, b, f, t0, t1, 0, 0.47, CURB + 3.4, CURB + 3.62, k % 2 ? white : navy); }
    city.faceSign(ctx, b, f, -33, 0, 0.5, CURB + 3.66, Math.min(5.2, W * 0.42), 0.8);                                         // (cell 23 of the sign atlas: POLICE)
    const door = frontDoor(city, ctx, b, f, 'police', { h: 2.6, clad: col(0.7, 0.68, 0.64), room: ROOM_OF[kind] });
    for (const s of [-1, 1]) { city.faceBox(G.props, b, f, s * 1.55 - 0.05, s * 1.55 + 0.05, 0, 0.35, CURB + 2.55, CURB + 2.62, col(0.1, 0.1, 0.12)); city.faceBox(G.props, b, f, s * 1.55 - 0.13, s * 1.55 + 0.13, 0.28, 0.54, CURB + 2.3, CURB + 2.62, col(0.25, 0.45, 0.95)); }      // the lamps
    city.faceBox(G.props, b, f, -1.6, 1.6, 0, 0.9, CURB, CURB + 0.12, col(0.7, 0.69, 0.66));                                        // a step
    // Police cars parked on the pavement out front, against the building and either side of the door: clear of the bollards, and of the people
    // walking along the pavement (peds.js keeps them 1.8 to 3 m from the kerb). traffic.js draws them; you can take one (main.js).
    const nCars = along >= 17 ? 2 : along >= 15.5 ? 1 : 0, yaw = f.dir[0] !== 0 ? 0 : Math.PI / 2;
    for (let k = 0; k < nCars; k++) {
      const t = nCars === 2 ? (k ? 1 : -1) * Math.min(along / 2 - 2.7, 6.2) : along / 2 - 2.6, [px, pz] = city.facePt(b, f, t, 1.2), ax = Math.sin(yaw), az = Math.cos(yaw);
      const hh = hash3(Math.round(px), Math.round(pz), 31);                                    // (not rnd: the rest of the street is built from the same sequence)
      city.parkCar(ctx, { x: px, z: pz, h: yaw + (k ? Math.PI : 0), y: CURB + ctx.H(px, pz), type: 0, ci: 0, police: hh < 0.7 ? 0 : 1 }, [-1.25, 1.25].map(o => ({ type: 'circ', x: px + ax * o, z: pz + az * o, r: 1.05 })));
    }
    for (const t of [-2.6, 2.6]) { const [px, pz] = city.facePt(b, f, t, 1.6); G.props.box(px - 0.12, pz - 0.12, px + 0.12, pz + 0.12, CURB, CURB + 0.9, 3, col(0.15, 0.16, 0.18)); addCollider({ type: 'circ', x: px, z: pz, r: 0.25 }, ctx.colliders); }
    return door;
  }
  return null;
}
