// The light inside the rooms you walk into (interior.js):
//  - a photographed panorama of a real room of the same sort (Poly Haven, CC0; packed by tools/rooms/env.py) lights everything in it and is reflected in it;
//  - the sun comes in through the windows and the open door: a light of its own with soft shadows, let through only where there is glass, so its bright
//    patches lie on the floor in the shape of the window with the bars across them, and air.js draws the shafts it makes in the air;
//  - through the glass you see the street that is really there: a picture of the city taken from the door as you go in.
import * as THREE from 'three';
import { TOD } from './tod.js';
import { Q } from './quality.js';
import { softLight } from './softshadow.js';
import { withoutSSR } from './ssr.js';

const DIR = new URL('../assets/rooms/', import.meta.url).href, RANGE = 6, W = 512, H = 256;
// The panorama for each kind of place, and how strong its light is.
const ENV = {
  petrol: ['shop'], shop: ['shop'], pharmacy: ['shop'], liquor: ['shop', 0.85], electronics: ['shop'], exchange: ['shop'], pawn: ['shop', 0.85], guns: ['works', 0.85], store: ['shop'], laundry: ['shop'], clothes: ['home'],
  jeweller: ['hall', 0.9], bank: ['hall'], hotel: ['hall'], museum: ['hall'], gallery: ['office'], church: ['nave', 0.8], office: ['office'], home: ['home'], flats: ['home'], motel: ['home', 0.8],
  diner: ['cafe'], cafe: ['cafe', 0.9], casino: ['bar', 0.8], cinema: ['bar', 0.45], bowling: ['bar', 0.7], gym: ['gym'], garage: ['works'], dealer: ['works', 1.1], warehouse: ['works', 0.7], police: ['works', 0.85],
};
export const envOf = kind => ENV[kind] || ENV.shop;
const made = new Map();
// The panorama of a kind of place, filtered for lighting; null until it has loaded (then done() is called).
export function roomEnv(renderer, kind, done) {
  const name = envOf(kind)[0]; let e = made.get(name); if (e) { if (!e.tex && done) e.wait.push(done); return e.tex; }
  made.set(name, e = { tex: null, wait: done ? [done] : [] }); const img = new Image();
  img.onload = () => {
    const cv = document.createElement('canvas'); cv.width = W; cv.height = H * 2; const g = cv.getContext('2d', { willReadFrequently: true }); g.drawImage(img, 0, 0);
    const px = g.getImageData(0, 0, W, H * 2).data, out = new Uint16Array(W * H * 4), half = THREE.DataUtils.toHalfFloat, lin = new Float32Array(256), one = half(1), k = new Float32Array(256);
    for (let i = 0; i < 256; i++) { const c = i / 255; lin[i] = c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4); k[i] = Math.pow(2, c * RANGE); }
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { const s = (y * W + x) * 4, t = ((H - 1 - y) * W + x) * 4, m = k[px[s + W * H * 4]]; for (let c = 0; c < 3; c++) out[t + c] = half(lin[px[s + c]] * m); out[t + 3] = one; }
    const T = new THREE.DataTexture(out, W, H, THREE.RGBAFormat, THREE.HalfFloatType); T.mapping = THREE.EquirectangularReflectionMapping; T.magFilter = T.minFilter = THREE.LinearFilter; T.needsUpdate = true;
    const pm = new THREE.PMREMGenerator(renderer); e.tex = pm.fromEquirectangular(T).texture; pm.dispose(); T.dispose(); for (const f of e.wait) f(e.tex); e.wait.length = 0;
  };
  img.onerror = () => made.delete(name); img.src = DIR + 'env_' + name + '.webp'; return null;
}

// ---- The street outside the glass ----------------------------------------------------------------------------------------------------------------------
// One picture taken from the door, looking away from the building. A window shows the part of it that lies along your line of sight, so it moves behind the
// glass as you walk past, as something far off does. Until there is one (and in the tests, which draw nothing) the glass is plain daylight.
const DAY = TOD.night ? new THREE.Color(0.05, 0.07, 0.13) : TOD.lampsOn ? new THREE.Color(0.9, 0.62, 0.5) : new THREE.Color(0.78, 0.9, 1.0);
const plain = new THREE.DataTexture(new Uint8Array([255, 255, 255, 255]), 1, 1); plain.needsUpdate = true;
export const VIEW = { tOut: { value: plain }, uHave: { value: 0 }, uDay: { value: DAY } };
export function viewMaterial() {
  const m = new THREE.MeshBasicMaterial({ vertexColors: true });
  m.onBeforeCompile = sh => {
    Object.assign(sh.uniforms, VIEW);
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vVw, vNv;').replace('#include <project_vertex>', '#include <project_vertex>\nvVw = (modelMatrix * vec4(transformed, 1.0)).xyz; vNv = normal;');
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vVw, vNv; uniform sampler2D tOut; uniform float uHave; uniform vec3 uDay;')
      .replace('#include <color_fragment>', `#include <color_fragment>
      // (the picture is two halves side by side, each a quarter turn wide: to the left of straight out and to the right of it)
      vec3 vd = normalize(vVw - cameraPosition), vf = -normalize(vNv); float vs = dot(vd.xz, vec2(-vf.z, vf.x)) * (abs(vNv.x) > 0.5 ? -1.0 : 1.0), vz = max(dot(vd.xz, vf.xz), 0.0), va = abs(vs) + 1e-4, vk = (vz + va) * 0.70711;
      vec2 vu = vec2(clamp((va - vz) / (va + vz), -0.99, 0.99) * 0.5 + 0.5, clamp(vd.y / vk * 0.5 + 0.5, 0.004, 0.996)); vu.x = vs > 0.0 ? 0.5 + 0.5 * vu.x : 0.5 - 0.5 * vu.x;
      diffuseColor.rgb *= mix(uDay * 0.5, min(textureLod(tOut, vu, 0.8).rgb, vec3(12.0)), uHave);`);
  };
  m.customProgramCacheKey = () => 'roomview3'; return m;
}
let rt = null; const cam = new THREE.PerspectiveCamera();
export function takeView(renderer, scene, venue, camera, y, thin) {
  VIEW.uHave.value = 0; if (Q.name === 'low' || (typeof window !== 'undefined' && window.__noRender) || venue.dx === undefined) return;
  const S = 704; if (!rt) { rt = new THREE.WebGLRenderTarget(S * 2, S, { type: THREE.HalfFloatType, generateMipmaps: true, minFilter: THREE.LinearMipmapLinearFilter, magFilter: THREE.LinearFilter }); rt.scissorTest = true; }
  cam.fov = 90; cam.aspect = 1; cam.near = 0.3; cam.far = camera.far; cam.layers.mask = camera.layers.mask; cam.updateProjectionMatrix(); cam.position.set(venue.x + venue.dx * 0.8, y + 2.2, venue.z + venue.dz * 0.8);
  const was = renderer.getRenderTarget(), back = thin ? thin() : null;
  try {
    for (const s of [-1, 1]) {          // (left of straight out, then right of it)
      cam.lookAt(cam.position.x + venue.dx - venue.dz * s, cam.position.y, cam.position.z + venue.dz + venue.dx * s); cam.updateMatrixWorld(true); rt.viewport.set(s < 0 ? 0 : S, 0, S, S); rt.scissor.set(s < 0 ? 0 : S, 0, S, S);
      renderer.setRenderTarget(rt); renderer.clear(); withoutSSR(() => renderer.render(scene, cam));
    }
    VIEW.tOut.value = rt.texture; VIEW.uHave.value = 1;
  } finally { renderer.setRenderTarget(was); if (back) back(); }
}

// ---- The sun through the windows ------------------------------------------------------------------------------------------------------------------------
const UP = { front: [0, 1], back: [0, -1], left: [1, 0], right: [-1, 0] };           // (the way the light goes in from each side)
export class WindowSun {
  constructor(scene, big) {
    const L = this.light = new THREE.DirectionalLight(TOD.sunColor, 0); L.layers.set(1); L.visible = false; L.castShadow = true; L.shadow.mapSize.set(big ? 2048 : 1024, big ? 2048 : 1024); L.shadow.bias = -0.0005; L.shadow.normalBias = 0.03;
    scene.add(L); scene.add(L.target); this.dir = new THREE.Vector3(0, 1, 0); this.color = new THREE.Color(); this.lights = [L]; this.reach = () => [1e6, 1e6, 1e6]; this.y = 0; this.on = false;
    this.mat = new THREE.MeshBasicMaterial({ colorWrite: false, depthWrite: false, side: THREE.DoubleSide });
  }
  // The room's windows (R.windows: which wall, from where to where along it, from what height to what height): the sun is on the side with the most glass.
  // Returns the shutter: a wall no one sees, with a hole for each window, that keeps the light out everywhere else.
  build(R) {
    const by = {}; for (const w of R.windows) by[w.side] = (by[w.side] || 0) + (w.a1 - w.a0) * (w.y1 - w.y0) * (w.door ? 0.5 : 1);
    const side = Object.keys(by).sort((a, b) => by[b] - by[a])[0]; this.on = !!side; if (!side) { this.light.intensity = 0; return null; }
    const [ix, iz] = UP[side], el = R.D > 25 || R.H > 7 ? 0.62 : 0.5, az = 0.42, ca = Math.cos(az), sa = Math.sin(az), tx = ix * ca - iz * sa, tz = iz * ca + ix * sa, b = R.bounds;
    const cx = (b.x0 + b.x1) / 2, cz = (b.z0 + b.z1) / 2, cy = R.oy + R.H / 2, r = Math.hypot(b.x1 - b.x0, b.z1 - b.z0, R.H) / 2 + 0.5, L = this.light, c = L.shadow.camera;
    this.dir.set(-tx * Math.cos(el), Math.sin(el), -tz * Math.cos(el)); L.position.set(cx, cy, cz).addScaledVector(this.dir, r + 12); L.target.position.set(cx, cy, cz); L.target.updateMatrixWorld();
    c.left = c.bottom = -r; c.right = c.top = r; c.near = 1; c.far = 2 * r + 24; c.updateProjectionMatrix(); softLight(L, 0.014); L.shadow.needsUpdate = true;
    L.intensity = TOD.night ? 0.5 : TOD.sunI * 0.9; this.color.set(TOD.sunColor).multiplyScalar(L.intensity * (TOD.night ? 0.008 : 0.0026) * (R.W > 25 ? 0.45 : 1)); this.y = R.oy;
    const along = side === 'front' || side === 'back', n0 = -60, n1 = 60, S = new THREE.Shape([[n0, -5], [n1, -5], [n1, R.H + 50], [n0, R.H + 50]].map(p => new THREE.Vector2(...p)));
    for (const w of R.windows) if (w.side === side) S.holes.push(new THREE.Path([[w.a0, w.y0], [w.a0, w.y1], [w.a1, w.y1], [w.a1, w.y0]].map(p => new THREE.Vector2(...p))));
    const m = new THREE.Mesh(new THREE.ShapeGeometry(S), this.mat); m.castShadow = true; m.frustumCulled = false; m.userData.shutter = true;
    if (along) m.position.set(R.ox, R.oy, side === 'front' ? b.z0 - 0.33 : b.z1 + 0.33); else { m.rotation.y = -Math.PI / 2; m.position.set(side === 'left' ? b.x0 - 0.33 : b.x1 + 0.33, R.oy, R.oz); }
    return m;
  }
}
