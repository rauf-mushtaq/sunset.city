// The furniture of the rooms: real modelled and scanned pieces (assets/rooms/*.glb, made ready in Blender by tools/blender/furniture.py), each drawn once for all
// the copies of it in the room (instanced), with its own colours, relief and shine. A room asks for them with R.put(); they are fetched the first time
// a room that has them is walked up to, and taken off the graphics card again when you leave.
import * as THREE from 'three';
import { SCANS } from './scans.js';
import { SIZE, NEEDS } from './furnkit.js';
export { SIZE };

const DIR = new URL('../assets/rooms/', import.meta.url).href, KIT = new Map(); let loader = null;
async function getLoader() {
  const [{ GLTFLoader }, { DRACOLoader }] = await Promise.all([import('three/addons/loaders/GLTFLoader.js'), import('three/addons/loaders/DRACOLoader.js')]);
  const L = new GLTFLoader(), d = new DRACOLoader(); d.setDecoderPath(new URL('../assets/draco/', import.meta.url).href); d.setWorkerLimit(2); L.setDRACOLoader(d); return L;
}
// Bulbs that are lit (the others' own pictures already say where they shine), and how strongly.
const LIT = { Chandelier_03_glass: 3.2, lamps_classic_chandelier_1: 3, mounted_fluorescent_lights_glass: 2.5, industrial_wall_sconce_bulb: 3 };
// One piece: { parts: [{ geo, mat }] } when it has come (null if it could not be had).
export function piece(name) {
  let p = KIT.get(name); if (p) return p;
  KIT.set(name, p = { parts: null, ready: null });
  p.ready = (loader || (loader = getLoader())).then(L => L.loadAsync(DIR + name + '.glb')).then(g => {
    const parts = []; g.scene.updateMatrixWorld(true);
    g.scene.traverse(o => {
      if (!o.isMesh) return; const geo = o.geometry.applyMatrix4(o.matrixWorld), m = o.material; m.envMapIntensity = 0.75; m.userData.envDim = true; const lit = LIT[m.name]; if (lit) { m.emissive.set(0xffb070); m.emissiveMap = null; m.emissiveIntensity = lit; if (m.transparent) m.opacity = Math.max(m.opacity, 0.85); }
      // (leaves and lace are cut out, not blended: nothing to sort, and they cast their own shadows)
      if (m.transparent && !/glass/i.test(m.name)) { m.transparent = false; m.alphaTest = 0.4; m.depthWrite = true; m.side = THREE.DoubleSide; }
      for (const k of ['map', 'normalMap', 'roughnessMap']) if (m[k]) m[k].anisotropy = 4;
      parts.push({ geo, mat: m });
    });
    p.parts = parts; return p;
  }).catch(e => { console.warn('furniture ' + name + ' did not load', e); p.parts = []; return p; });
  return p;
}
// Fetches what a kind of place has in it (called as you walk up to its door). Resolves when it is all here.
const asked = new Map();
export function fetchKind(kind) { let p = asked.get(kind); if (!p) asked.set(kind, p = SCANS.on && NEEDS[kind] ? Promise.all(NEEDS[kind].map(n => piece(n).ready)) : Promise.resolve()); return p; }

// (too small, and too many, for shadows of their own: the crate they lie in has one)
const SMALL = new Set(['lemon', 'yellow_onion', 'food_apple_01', 'croissant', 'hamburger_buns', 'bananas']);
// Puts everything the room asked for into its group: at once if it is here, else as it arrives (unless the room has gone by then).
export function placeKit(R, group, alive, changed) {
  const m4 = new THREE.Matrix4(), q = new THREE.Quaternion(), up = new THREE.Vector3(0, 1, 0), v = new THREE.Vector3(), s = new THREE.Vector3(), c = new THREE.Color(), late = [];
  const place = (list, p, name) => {
    for (const part of p.parts) {
      const im = new THREE.InstancedMesh(part.geo, part.mat, list.length), tint = list.some(i => i.col);
      list.forEach((it, i) => { q.setFromAxisAngle(up, it.f); v.set(it.x, it.y, it.z); if (Array.isArray(it.s)) s.set(...it.s); else s.setScalar(it.s); im.setMatrixAt(i, m4.compose(v, q, s)); if (tint) im.setColorAt(i, it.col || c.setRGB(1, 1, 1)); });
      const glass = part.mat.transparent; im.castShadow = !glass && !SMALL.has(name); im.receiveShadow = true; im.renderOrder = glass ? 3 : 0; im.userData.kit = true; im.computeBoundingSphere(); im.layers.set(1); group.add(im);
    }
  };
  for (const [name, list] of Object.entries(R.kit)) { if (!list.length) continue; const p = piece(name); if (p.parts) place(list, p, name); else late.push(p.ready.then(() => { if (alive()) { place(list, p, name); if (changed) changed(); } })); }
  return Promise.all(late);
}
// (off the graphics card when the room is left: the pictures are sent again if it is needed again)
export function restKit(R) { for (const n of Object.keys(R.kit)) { const p = KIT.get(n); if (p && p.parts) for (const { mat } of p.parts) for (const k of ['map', 'normalMap', 'roughnessMap', 'metalnessMap', 'aoMap', 'emissiveMap']) if (mat[k]) mat[k].dispose(); } }
// One piece on its own (something that can be taken off its plinth): a group that fills in when the piece has come. col: a tint; metal: made of metal (a bronze, a gold one).
export function single(R, name, o = {}) {
  const g = new THREE.Group(), p = piece(name); if (!R.kit[name]) R.kit[name] = [];
  p.ready.then(() => { for (const { geo, mat } of p.parts) { let m = mat; if (o.col || o.metal) { m = mat.clone(); if (o.col) m.color.copy(o.col); if (o.metal) { m.metalness = 1; m.metalnessMap = null; m.roughness = o.rough ?? 0.4; m.envMapIntensity = 1.2; } } const q = new THREE.Mesh(geo, m); q.castShadow = q.receiveShadow = true; q.layers.set(1); g.add(q); } });
  g.scale.setScalar(o.s || 1); g.rotation.y = o.f || 0; return g;
}
