// What is behind the glass: photographs of real rooms (assets/rooms, made by tools/rooms/make.py from Poly Haven's CC0 panoramas) seen through the shop
// windows, the glass doors and the windows upstairs.
//
// A window is a flat pane with nothing behind it. For every pixel of it the line of sight is carried on into a box the size of a real room, and where it
// meets the box's far wall, side, floor or ceiling, the panorama taken inside a real room is looked up in that direction. So the inside moves the way an
// inside does as you walk past, for the price of one look at a picture. What a shop is decides which room: a diner's sign has a restaurant behind it.
import * as THREE from 'three';
import { Q } from './quality.js';

// The rooms of shops.webp, in its order (tools/rooms/make.py).
export const ROOM = { phones: 0, clothes: 1, goods: 2, stock: 3, cafe: 4, restaurant: 5, bar: 6, gym: 7, garage: 8, pool: 9, canteen: 10, lobby: 11, salon: 12, showroom: 13, lounge: 14, office: 15 };
// Behind the front of each kind of place (venues.js) ...
export const ROOM_OF = { petrol: ROOM.stock, shop: ROOM.goods, pawn: ROOM.goods, pharmacy: ROOM.phones, liquor: ROOM.bar, electronics: ROOM.phones, exchange: ROOM.office, guns: ROOM.stock, clothes: ROOM.clothes, jeweller: ROOM.phones, casino: ROOM.salon, gallery: ROOM.salon, gym: ROOM.gym, dealer: ROOM.showroom, police: ROOM.office, bank: ROOM.lobby };
// ... and behind each shop sign (the first 16 of textures.js SIGN_NAMES: diner, tacos, motel, donuts, pizza, coffee, tires, garage, burgers, laundry, sushi, bowling, video, gym, bakery, auto parts).
export const ROOM_OF_SIGN = [5, 4, 14, 4, 5, 4, 8, 8, 10, 10, 5, 9, 0, 7, 4, 3];
// The shops along the foot of a tower, whose names are drawn from the same signs.
export const roomOfSign = n => ROOM_OF_SIGN[n] ?? ROOM.goods;

const plain = () => { const t = new THREE.DataTexture(new Uint8Array([92, 84, 72, 255]), 1, 1); t.colorSpace = THREE.SRGBColorSpace; t.needsUpdate = true; return t; };          // (a dim room, until the photographs come)
export const ROOMS = { shops: { value: plain() }, homes: { value: plain() }, loaded: 0 };
function fetchSheet(key, file, k) {
  const img = new Image(); img.decoding = 'async';
  img.onload = () => {
    let src = img; if (k < 1) { src = document.createElement('canvas'); src.width = Math.round(img.width * k); src.height = Math.round(img.height * k); src.getContext('2d').drawImage(img, 0, 0, src.width, src.height); }
    const t = new THREE.Texture(src); t.colorSpace = THREE.SRGBColorSpace; t.minFilter = THREE.LinearMipmapLinearFilter; t.generateMipmaps = true; t.needsUpdate = true; ROOMS[key].value = t; ROOMS.loaded++;
  };
  img.onerror = () => console.warn('the photographs of the rooms did not load: ' + file);
  img.src = new URL('../assets/rooms/' + file, import.meta.url).href;
}
if (typeof document !== 'undefined') { fetchSheet('shops', 'shops.webp', Q.name === 'high' || Q.name === 'ultra' ? 1 : 0.5); fetchSheet('homes', 'homes.webp', 1); }

export const GLSL_ROOMS = `
uniform sampler2D tRoomShops, tRoomHomes;
// Where a line of sight from p (metres: x from the middle of the room, y above its floor, z in from the glass) along d meets a room of size rs; t comes back in w.
vec4 roomHit(vec3 p, vec3 d, vec3 rs) {
  p.x = clamp(p.x, -0.49 * rs.x, 0.49 * rs.x); p.y = clamp(p.y, 0.02, rs.y - 0.02); d.z = max(d.z, 0.02);
  float tx = (sign(d.x) * 0.5 * rs.x - p.x) / (abs(d.x) < 1e-4 ? 1e-4 * (d.x < 0.0 ? -1.0 : 1.0) : d.x), ty = ((d.y > 0.0 ? rs.y : 0.0) - p.y) / (abs(d.y) < 1e-4 ? 1e-4 * (d.y > 0.0 ? 1.0 : -1.0) : d.y);
  float t = min(min(tx, ty), rs.z / d.z); return vec4(p + d * t, t);
}
// A shop, seen from the street (id: the number of its photograph; far: how far off the glass is).
vec3 roomShop(float id, vec3 p, vec3 d, vec3 rs, float far) {
  vec4 h = roomHit(p, d, rs); vec3 v = h.xyz - vec3(0.0, 1.55, 1.2);
  vec2 q = clamp(vec2(atan(v.x, v.z) / 4.18879 + 0.5, atan(v.y, length(v.xz)) / 1.83260 + 0.5), vec2(0.004, 0.008), vec2(0.996, 0.992));
  float r = floor(id / 4.0), c = id - r * 4.0;
  vec3 s = textureLod(tRoomShops, vec2((c + q.x) / 4.0, 1.0 - (r + 1.0 - q.y) / 4.0), clamp(log2((far + h.w) * 0.04), 0.0, 5.0)).rgb;
  return s * (1.0 - 0.35 * smoothstep(0.0, 1.0, h.z / rs.z)) ;
}
// A room upstairs (id 0 to 5 a home, 6 and 7 an office; rnd: 0..1, which way round it is).
vec3 roomHome(float id, float rnd, vec3 p, vec3 d, vec3 rs, float far) {
  vec4 h = roomHit(p, d, rs); vec3 v = h.xyz - vec3(0.0, 1.5, rs.z * 0.4); if (rnd > 0.5) v.x = -v.x;
  vec2 q = vec2(fract(atan(v.x, v.z) / 6.28319 + 0.5 + (fract(rnd * 7.0) - 0.5) * 0.12), atan(v.y, length(v.xz)) / 3.14159 + 0.5); q = clamp(q, vec2(0.003, 0.006), vec2(0.997, 0.994));
  float r = floor(id / 2.0), c = id - r * 2.0;
  return textureLod(tRoomHomes, vec2((c + q.x) / 2.0, 1.0 - (r + 1.0 - q.y) / 4.0), clamp(log2((far + h.w) * 0.02), 0.0, 4.0)).rgb * (1.0 - 0.4 * h.z / rs.z);
}`;
export const useRooms = sh => { sh.uniforms.tRoomShops = ROOMS.shops; sh.uniforms.tRoomHomes = ROOMS.homes; };

// The "colour" of a pane of shop glass carries which room is behind it: r the number of the photograph, g the place across the pane (in its texture
// coordinate) of the middle of the room, b how high the foot of the pane is above the floor. t0, t1: the pane, tc: the middle of the room, all along the face f.
export function paneOf(room, f, t0, t1, tc, foot) {
  const [dx, dz] = f.dir, off = dx > 0 ? 0 : dx < 0 ? 0.37 : dz > 0 ? 0.61 : 0.13;                    // (geom.js walls(): each side's coordinate starts at its left edge, from here)
  return new THREE.Color().set(0, 0, 0).setRGB(room + 0.5, off + (dx > 0 || dz < 0 ? t1 - tc : tc - t0) / 4, foot);
}
