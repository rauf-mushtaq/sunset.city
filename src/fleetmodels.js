// The cars of the street and of the police: real modelled ones (by Daniel Zhabotinsky and comrade1280, CC BY 4.0: see assets/CREDITS.md), prepared in Blender by
// tools/blender/cars.py. One file holds them all (assets/cars/street/street.glb), each in the same parts, and all but the painted panels take their colours from one
// sheet of pictures (tyres, lamps, seats, undersides), so a street of a dozen different cars is drawn with one set of materials. loadFleet() gives them in the shape
// that carModel.js gives its own (which stay as what is drawn if these do not load): see traffic.js, police.js, fleet.js (instances) and fleetcar.js (one you drive).
import * as THREE from 'three';
import { attachSSR } from './ssr.js';
import { paintFlakes } from './paintfx.js';
import { TOD } from './tod.js';

const DIR = new URL('../assets/cars/street/', import.meta.url).href;
// What each one stands for in the game (its handling, fleetcar.js: KINDS), and what it weighs.
const WHAT = {
  saloon: {}, suv: { mass: 1900 }, hatch: { mass: 1200 }, van: { mass: 2100 }, truck: { mass: 7000, rad: 1.35, big: true }, bus: { mass: 11000, rad: 1.35, big: true },
  saloon2: { kind: 'saloon' }, saloon3: { kind: 'saloon' }, hatch2: { kind: 'hatch', mass: 1300 }, mini: { kind: 'hatch', mass: 850 }, taxi: { kind: 'saloon', mass: 1700 }, muscle: { kind: 'saloon', mass: 1650 }, wedge: { kind: 'saloon', mass: 1450 }, panelvan: { kind: 'van', mass: 2200 },
  cruiser: { mass: 1850 }, police4x4: { mass: 2600 },
};
export const FLEET = { on: typeof location === 'undefined' || !/[?&]nofleet\b/.test(location.search), loaded: false };

export function makePaint(map = null, vertexColors = false, color = 0xffffff) {
  const m = attachSSR(new THREE.MeshPhysicalMaterial({ color, map, vertexColors, metalness: map ? 0.15 : 0.25, roughness: map ? 0.36 : 0.32, clearcoat: 1.0, clearcoatRoughness: 0.04, sheen: 0.25, sheenRoughness: 0.5, sheenColor: new THREE.Color(0.8, 0.85, 1), envMapIntensity: 1.35 }), { range: 55, rough: 0.45, view: 120 });
  return paintFlakes(m, map ? 0.25 : 0.4);
}
const white = (g, r = 1, gg = r, b = r) => { const n = g.attributes.position.count, a = new Float32Array(n * 3); for (let i = 0; i < n; i++) { a[i * 3] = r; a[i * 3 + 1] = gg; a[i * 3 + 2] = b; } g.setAttribute('color', new THREE.BufferAttribute(a, 3)); return g; };

// Everything, or null (they did not load: the built-in shapes are drawn). lite: half-size pictures.
export async function loadFleet({ lite = false, aniso = 4 } = {}) {
  if (!FLEET.on) return null;
  const [{ GLTFLoader }, { DRACOLoader }, { mergeGeometries }] = await Promise.all([import('three/addons/loaders/GLTFLoader.js'), import('three/addons/loaders/DRACOLoader.js'), import('three/addons/utils/BufferGeometryUtils.js')]);
  const L = new GLTFLoader(), d = new DRACOLoader(); d.setDecoderPath(new URL('../assets/draco/', import.meta.url).href); L.setDRACOLoader(d);
  const tex = async (f, srgb = true) => {
    const i = new Image(); i.src = DIR + f; await i.decode(); let src = i;
    if (lite) { src = document.createElement('canvas'); src.width = i.width >> 1; src.height = i.height >> 1; src.getContext('2d').drawImage(i, 0, 0, src.width, src.height); }
    const t = new THREE.Texture(src); t.flipY = false; t.wrapS = t.wrapT = THREE.RepeatWrapping; t.anisotropy = aniso; if (srgb) t.colorSpace = THREE.SRGBColorSpace; t.needsUpdate = true; return t;
  };
  const [gltf, info, sheet, sheetR, busC, busR, busN, taxi, cop, cop4] = await Promise.all([L.loadAsync(DIR + 'street.glb'), fetch(DIR + 'street.json').then(r => r.json()),
    tex('street_col.webp'), tex('street_orm.webp', false), tex('bus_col.webp'), tex('bus_orm.webp', false), tex('bus_nor.webp', false), tex('taxi_col.webp'), tex('cruiser_col.webp'), tex('police4x4_col.webp')]);
  d.dispose();
  // (each part of each car, as one geometry in the car's own frame)
  const parts = {}; gltf.scene.updateMatrixWorld(true);
  gltf.scene.traverse(o => { const m = o.isMesh && /^(\w+?)__(\w+)$/.exec(o.name); if (m) { const g = o.geometry.clone().applyMatrix4(o.matrixWorld); if (g.attributes.color) { const c = g.attributes.color, a = new Float32Array(c.count * 3); for (let i = 0; i < c.count; i++) { a[i * 3] = c.getX(i); a[i * 3 + 1] = c.getY(i); a[i * 3 + 2] = c.getZ(i); } g.setAttribute('color', new THREE.BufferAttribute(a, 3)); } (parts[m[1]] = parts[m[1]] || {})[m[2]] = g; } });
  // The materials they share.
  const night = TOD.night ? 1 : TOD.lampsOn ? 0.75 : 0;
  const parted = (map, orm) => {                                                             // bumpers, sills, plates, tyres, seats: their pictures say how rough and how metallic they are
    const m = new THREE.MeshStandardMaterial({ map, roughnessMap: orm, metalnessMap: orm, roughness: 1, metalness: 1, vertexColors: true, envMapIntensity: 0.85 });
    // (the cabin is marked by a darker colour: it is in the shade of the roof, and nothing here casts that shadow)
    m.onBeforeCompile = sh => { sh.fragmentShader = sh.fragmentShader.replace('#include <lights_fragment_end>', `#include <lights_fragment_end>
      if (vColor.r < 0.8) { reflectedLight.directDiffuse *= 0.22; reflectedLight.directSpecular *= 0.1; reflectedLight.indirectSpecular *= 0.3; }`); };
    m.customProgramCacheKey = () => 'cabinShade2'; return m;
  };
  const details = parted(sheet, sheetR), lamps = new THREE.MeshBasicMaterial({ map: sheet, vertexColors: true });
  const lens = new THREE.MeshPhysicalMaterial({ map: sheet, transparent: true, opacity: 0.22, roughness: 0.04, metalness: 0, clearcoat: 1, clearcoatRoughness: 0.02, envMapIntensity: 1.8, depthWrite: false });
  const barOff = new THREE.MeshPhysicalMaterial({ map: sheet, vertexColors: true, roughness: 0.12, metalness: 0.1, clearcoat: 1, envMapIntensity: 1.5 });
  const paint = makePaint(), far = makePaint(null, true), livery = { taxi: makePaint(taxi), cruiser: makePaint(cop), police4x4: makePaint(cop4) }, liveryFar = { taxi: makePaint(taxi, true), cruiser: makePaint(cop, true), police4x4: makePaint(cop4, true) };
  const busPaint = makePaint(busC); busPaint.normalMap = busN; busPaint.roughnessMap = busR; busPaint.roughness = 0.8;
  livery.bus = busPaint; liveryFar.bus = makePaint(busC, true);
  const busWheel = parted(busC, busR), lampMat = new THREE.MeshBasicMaterial({ vertexColors: true });

  const make = name => {
    const P = parts[name], I = info[name], W = WHAT[name]; if (!P || !I) throw new Error('no car ' + name);
    const halves = I.len / 2, hk = night ? 3 + 2.5 * night : 1.15, tk = night ? 1.2 + 1.2 * night : 0.85;
    const inside = P.inside && white(P.inside, 0.62), trim = P.trim && white(P.trim), bar = P.bar_l && mergeGeometries([white(P.bar_l, 0.12, 0.22, 0.75), white(P.bar_r, 0.75, 0.06, 0.05)]);
    const head = P.head && white(P.head, hk, hk * 0.97, hk * 0.88), tail = P.tail && white(P.tail, tk);
    const det = [trim, inside].filter(Boolean), none = () => { const g = new THREE.BufferGeometry(); for (const [k, n] of [['position', 3], ['normal', 3], ['uv', 2], ['color', 3]]) g.setAttribute(k, new THREE.Float32BufferAttribute(new Float32Array(9 / 3 * n), n)); g.setIndex([0, 1, 2]); return g; };
    const near = { body: white(P.body), glass: P.glass, details: det.length > 1 ? mergeGeometries(det) : det[0] || none(), lamps: [head, tail].filter(Boolean).length > 1 ? mergeGeometries([head, tail]) : head || tail || none(), wheel: white(P.wheel), lens: P.lens || null, head, tail };
    // The lamps of a far one: what shows of them down the road is two spots at each end (by day only the lamps themselves, a little).
    const spots = []; for (const s of [-1, 1]) { if (I.head) spots.push(white(new THREE.PlaneGeometry(0.26, 0.13).translate(s * I.head[0], I.head[1], I.head[2] + 0.015), hk, hk * 0.96, hk * 0.86)); if (I.tail) spots.push(white(new THREE.PlaneGeometry(0.24, 0.13).rotateY(Math.PI).translate(s * I.tail[0], I.tail[1], I.tail[2] - 0.015), night ? tk * 1.8 : 0.45, 0.03 + night * 0.08, 0.02 + night * 0.04)); }
    const at = [...I.wheels].sort((a, b) => b[1] - a[1] || a[0] - b[0]), liv = livery[name];
    // The rear seats stay when you drive it (the front of the cabin is the game's own cockpit, fleetcar.js).
    const own = () => {
      const g = trim.clone(); if (!inside) return g;
      const p = inside.attributes.position, ix = inside.index.array, keep = [], zc = I.eye[2] - 0.45; for (let i = 0; i < ix.length; i += 3) if (Math.max(p.getZ(ix[i]), p.getZ(ix[i + 1]), p.getZ(ix[i + 2])) < zc) keep.push(ix[i], ix[i + 1], ix[i + 2]);
      if (!keep.length) return g; const q = inside.clone(); q.setIndex(keep); return mergeGeometries([g, q]);
    };
    return {
      geo: P.far, lights: mergeGeometries(spots), near, wheelAt: at, wr: I.wr, wb: at[0][1] - at[2][1], len: I.len, width: I.width, mass: W.mass || 1500, rad: W.rad || 0.95, big: !!W.big,
      name, kind: W.kind || name, livery: !!liv, mirrorWheels: true, own: trim ? own : () => none(), bar,
      halves: P.bar_l ? [P.bar_r, P.bar_l] : null, barMap: P.bar_l ? sheet : null, barAt: I.bar || null,
      driver: { eye: I.eye, roof: I.roof, small: !W.big, tail: I.tail || [0.5, 0.8, -halves], head: I.head || [0.5, 0.7, halves], bar: I.bar ? [I.bar[0], I.bar[1]] : null, w: I.width / 2, clear: I.clear, zf: halves, zr: -halves },
      mats: { far: liv ? liveryFar[name] : far, paint: liv || paint, details, lamps, lampSpots: lampMat, wheel: name === 'bus' ? busWheel : details, lens, bar: barOff },
    };
  };
  const out = {}; for (const n in WHAT) out[n] = make(n);
  FLEET.loaded = true;
  return { models: ['saloon', 'suv', 'hatch', 'van', 'truck', 'bus'].map(n => out[n]), more: ['saloon2', 'saloon3', 'hatch2', 'mini', 'taxi', 'panelvan', 'muscle', 'wedge'].map(n => out[n]), police: { cruiser: out.cruiser, truck: out.police4x4 }, sheet };
}
