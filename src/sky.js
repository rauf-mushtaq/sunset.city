// The sky, sunlight, reflections, distant mountains and clouds, for the time
// of day picked in Settings (see tod.js). Sunset adds the pink smoke plume.
import * as THREE from 'three';
import { Sky } from 'three/addons/objects/Sky.js';
import { fbm, mulberry32, lerp, clamp } from './util.js';
import { puffTex } from './textures.js';
import { buildCloudLayer } from './clouds.js';
import { TOD, TOD_NAME } from './tod.js';
import { softLight } from './softshadow.js';
import { Q } from './quality.js';

export const SUN_DIR = new THREE.Vector3(...TOD.sun).normalize();
// Light (and shadow) direction; at sunset it's higher than the sun so shadows stay readable.
export const LIGHT_DIR = new THREE.Vector3(...TOD.light).normalize();

function setSky(sky) {
  const u = sky.material.uniforms;
  u.turbidity.value = TOD.sky.turbidity;
  u.rayleigh.value = TOD.sky.rayleigh;
  u.mieCoefficient.value = TOD.sky.mie;
  u.mieDirectionalG.value = TOD.sky.mieG;
  u.sunPosition.value.copy(SUN_DIR).multiplyScalar(1000);
}

// The sky is a photograph (Poly Haven, CC0; packed by tools/sky/make.py as a picture and a map of how much its bright parts were pulled down). It is what
// you see overhead and what lights and is reflected in everything, turned so its sun sits where ours does. az: where the sun is in the picture (degrees).
const PHOTO_AZ = { golden: 38.9, day: 34.2, sunset: 39.7, night: 36.1 };
const GLSL_PHOTO = `
  uniform sampler2D tSky, tGain; uniform float uRot;
  vec3 photo(vec3 d) {
    float el = asin(clamp(d.y, -1.0, 1.0)) * 57.29578;
    vec2 uv = vec2(fract((atan(d.z, d.x) - uRot) * 0.15915494 + 0.5), clamp((el + 6.0) / 96.0, 0.004, 0.999));
    return textureLod(tSky, uv, 0.0).rgb * exp2(textureLod(tGain, uv, 0.0).r * 7.0);
  }`;
export async function loadPhoto() {
  const get = (f, srgb) => new Promise((res, rej) => new THREE.TextureLoader().load(f, t => {
    t.colorSpace = srgb ? THREE.SRGBColorSpace : THREE.NoColorSpace; t.minFilter = t.magFilter = THREE.LinearFilter; t.generateMipmaps = false; t.wrapS = THREE.RepeatWrapping; res(t);
  }, undefined, rej));
  const [sky, gain] = await Promise.all([get(`assets/sky/${TOD_NAME}.webp`, true), get(`assets/sky/${TOD_NAME}_gain.webp`, false)]);
  return { tSky: { value: sky }, tGain: { value: gain }, uRot: { value: Math.atan2(TOD.sun[2], TOD.sun[0]) - PHOTO_AZ[TOD_NAME] * Math.PI / 180 } };
}
// The dome you see. The clouds drift: the picture is read twice, a little way along the wind, each reading fading out before it starts again (so they flow
// without the picture ever sliding away from its sun; next to the sun they keep still).
function photoDome(photo) {
  const m = new THREE.Mesh(new THREE.SphereGeometry(8900, 48, 24), new THREE.ShaderMaterial({
    side: THREE.BackSide, depthWrite: false, fog: false, uniforms: { ...photo, uGain: { value: TOD.photo.sky }, uTime: WIND_T, uSun: { value: SUN_DIR } },
    vertexShader: 'varying vec3 vD; void main(){ vD = position; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
    fragmentShader: GLSL_PHOTO + `
      uniform float uGain, uTime; uniform vec3 uSun; varying vec3 vD;
      void main() {
        vec3 d = normalize(vD); float k = 0.05 * smoothstep(0.0, 0.25, d.y) * (1.0 - smoothstep(0.93, 0.985, dot(d, uSun)));
        vec3 w = vec3(0.8, 0.0, 0.6) * k; float a = fract(uTime / 90.0), b = fract(uTime / 90.0 + 0.5);
        vec3 c = mix(photo(normalize(d + w * (a - 0.5))), photo(normalize(d + w * (b - 0.5))), abs(a * 2.0 - 1.0));
        ${TOD.night ? `// (a city's own light on the haze along the horizon)
        c = min(c, vec3(9.0)); c += vec3(1.5, 0.95, 0.75) * exp(-max(d.y, 0.0) * 9.0) * (0.75 + 0.25 * sin(atan(d.x, d.z) * 3.0 + 1.0));` : ''}
        gl_FragColor = vec4(c * uGain, 1.0);
        #include <tonemapping_fragment>
        #include <colorspace_fragment>
      }`,
  }));
  m.renderOrder = -10; m.frustumCulled = false; return m;
}
export const WIND_T = { value: 0 };          // (seconds: main.js moves it on)

export function buildSky(scene, renderer, quality, photo = null) {
  const sky = new Sky();
  sky.scale.setScalar(9000);
  sky.renderOrder = -10;
  sky.frustumCulled = false;
  setSky(sky);
  // The sky, far ridges and clouds move with the camera, so they're always round you
  // wherever in the world you are.
  const dome = new THREE.Group(); scene.add(dome);
  dome.add(photo ? photoDome(photo) : sky);

  // Reflections and image-based light come from the same sky, over the ground.
  const pm = new THREE.PMREMGenerator(renderer);
  const envScene = new THREE.Scene();
  const E = photo ? TOD.photo.env : 1;
  if (photo) envScene.add(new THREE.Mesh(new THREE.SphereGeometry(98, 48, 24), new THREE.ShaderMaterial({          // (without the sun itself: the game's own sun lamp does the sunlight and the shadows)
    side: THREE.BackSide, depthWrite: false, uniforms: { ...photo, uGain: { value: E } }, vertexShader: 'varying vec3 vD; void main(){ vD = position; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
    fragmentShader: GLSL_PHOTO + 'uniform float uGain; varying vec3 vD; void main(){ gl_FragColor = vec4(min(photo(normalize(vD)), vec3(7.0)) * uGain, 1.0); }',
  })));
  else { const sky2 = new Sky(); sky2.scale.setScalar(100); setSky(sky2); envScene.add(sky2); }
  const gnd = new THREE.Mesh(new THREE.CircleGeometry(95, 48).rotateX(-Math.PI / 2), new THREE.MeshBasicMaterial({ color: new THREE.Color(TOD.envGround).multiplyScalar(photo ? 1.4 : 1) }));
  gnd.position.y = -1.5; envScene.add(gnd);
  const rnd = mulberry32(4);
  if (TOD.lampsOn) {
    // A few warm city lights along the horizon give the paint some sparkle.
    const warm = new THREE.MeshBasicMaterial({ color: new THREE.Color(6, 3.6, 1.8) });
    // At night there are neon signs and shopfronts as well, in many colours, for the wet roads and the paint to catch.
    const neon = [warm, new THREE.MeshBasicMaterial({ color: new THREE.Color(0.8, 4.2, 6) }), new THREE.MeshBasicMaterial({ color: new THREE.Color(6, 0.8, 3.4) }), new THREE.MeshBasicMaterial({ color: new THREE.Color(1.2, 6, 2.0) }), new THREE.MeshBasicMaterial({ color: new THREE.Color(5, 5, 6) })];
    for (let i = 0; i < (TOD.night ? 110 : 40); i++) {
      const a = rnd() * Math.PI * 2, d = 60 + rnd() * 25, lampMat = TOD.night ? neon[(rnd() * rnd() * neon.length) | 0] : warm;
      const m = new THREE.Mesh(new THREE.SphereGeometry(TOD.night ? 0.3 + rnd() * 0.5 : 0.35, 6, 4), lampMat);
      m.position.set(Math.sin(a) * d, -0.6 + rnd() * 1.2, Math.cos(a) * d); envScene.add(m);
    }
  } else {
    // Buildings around the horizon, so the paint and glass reflect a city, not just sky.
    const bm = new THREE.MeshBasicMaterial({ color: 0x8a8f96 });
    for (let i = 0; i < 70; i++) {
      const a = rnd() * Math.PI * 2, d = 55 + rnd() * 30, h = 3 + rnd() * 16, w = 4 + rnd() * 8;
      const m = new THREE.Mesh(new THREE.BoxGeometry(w, h, w), bm);
      m.material = new THREE.MeshBasicMaterial({ color: new THREE.Color().setHSL(0.08 + rnd() * 0.5, 0.08, 0.45 + rnd() * 0.3).multiplyScalar(photo ? 0.75 : 1) });
      m.position.set(Math.sin(a) * d, h / 2 - 1.5, Math.cos(a) * d); m.lookAt(0, h / 2, 0); envScene.add(m);
    }
  }
  const env = pm.fromScene(envScene, 0.015, 0.1, 400).texture;
  scene.environment = env;
  pm.dispose();

  // Fog colour matches the horizon haze.
  scene.fog = new THREE.FogExp2(TOD.fog, TOD.fogDensity * (Q.haze ?? 1));          // (thinner on the higher settings, which build the city further out: quality.js)

  const hemi = new THREE.HemisphereLight(TOD.hemiSky, TOD.hemiGround, TOD.hemiI);
  scene.add(hemi);
  const sun = new THREE.DirectionalLight(TOD.sunColor, TOD.sunI);
  sun.castShadow = Q.shadows;
  const ms = Math.min(Q.shadow || 1024, 4096);
  sun.shadow.mapSize.set(ms, ms);
  Object.assign(sun.shadow.camera, { left: -60, right: 60, top: 60, bottom: -60, near: 1, far: 300 });
  sun.shadow.bias = -0.0003; sun.shadow.normalBias = 0.04;
  softLight(sun);
  scene.add(sun); scene.add(sun.target);

  buildMountains(dome);
  if (photo) { const none = new THREE.Group(); dome.add(none); return { sky, sun, hemi, dome, clouds: none, layer: none, photo: true }; }
  // (The picture could not be loaded: the drawn sky, with the drawn clouds, stands in.)
  if (TOD.night) buildNight(dome);
  const clouds = buildClouds(dome);
  const C = TOD.clouds, layer = buildCloudLayer({ sun: TOD.night ? LIGHT_DIR : SUN_DIR, sunCol: C.sunCol, amb: C.amb, haze: C.haze, cover: C.cover, taps: Q.cloudTaps ?? 2 });
  dome.add(layer);
  return { sky, sun, hemi, dome, clouds, layer };
}

// Moves the sun's shadow box with the car, snapped to whole shadow texels so
// shadow edges don't crawl as you drive.
const right = new THREE.Vector3(0, 1, 0).cross(LIGHT_DIR).normalize(), up = LIGHT_DIR.clone().cross(right);
export function placeSun(sun, p) {
  const texel = 120 / sun.shadow.mapSize.x, snap = v => Math.round(v / texel) * texel;
  sun.target.position.copy(right).multiplyScalar(snap(p.dot(right))).addScaledVector(up, snap(p.dot(up))).addScaledVector(LIGHT_DIR, p.dot(LIGHT_DIR));
  sun.position.copy(sun.target.position).addScaledVector(LIGHT_DIR, 180);
}

// A night sky: a dark gradient with a glow of city light at the horizon, a field of stars (a few bright) and a moon with a halo.
function buildNight(scene) {
  const rnd = mulberry32(31);
  const grad = new THREE.Mesh(new THREE.SphereGeometry(8800, 32, 16), new THREE.ShaderMaterial({
    side: THREE.BackSide, depthWrite: false, depthTest: false, fog: false,
    vertexShader: 'varying vec3 vP; void main(){ vP = position; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
    fragmentShader: `varying vec3 vP; void main(){ vec3 d = normalize(vP); float e = clamp(d.y, 0.0, 1.0);
      vec3 top = vec3(0.004, 0.009, 0.03), mid = vec3(0.016, 0.03, 0.085), hor = vec3(0.075, 0.07, 0.14);
      vec3 c = mix(hor, mid, smoothstep(0.0, 0.22, e)); c = mix(c, top, smoothstep(0.18, 0.95, e));
      float glow = exp(-e * 9.0) * 0.55; c += vec3(0.16, 0.085, 0.07) * glow * (0.55 + 0.45 * sin(atan(d.x, d.z) * 3.0 + 1.0));
      gl_FragColor = vec4(c, 1.0); }`,
  }));
  grad.renderOrder = -9.5; grad.frustumCulled = false; scene.add(grad);
  const n = 1500, pos = new Float32Array(n * 3), col = new Float32Array(n * 3);
  for (let i = 0; i < n; i++) {
    const az = rnd() * Math.PI * 2, y = 0.04 + 0.96 * Math.pow(rnd(), 0.8), r = Math.sqrt(1 - y * y), b = 0.12 + Math.pow(rnd(), 4) * 0.9, tint = rnd();
    pos.set([Math.sin(az) * r * 8700, y * 8700, Math.cos(az) * r * 8700], i * 3);
    col.set([b * (0.8 + 0.3 * tint), b * (0.85 + 0.1 * tint), b * (1.1 - 0.3 * tint)], i * 3);
  }
  const sg = new THREE.BufferGeometry(); sg.setAttribute('position', new THREE.BufferAttribute(pos, 3)); sg.setAttribute('color', new THREE.BufferAttribute(col, 3));
  const stars = new THREE.Points(sg, new THREE.PointsMaterial({ size: 2.2, sizeAttenuation: false, vertexColors: true, transparent: true, depthWrite: false, fog: false, blending: THREE.AdditiveBlending }));
  stars.renderOrder = -9; stars.frustumCulled = false; scene.add(stars);
  // The moon, in the direction the moonlight comes from.
  const c = document.createElement('canvas'); c.width = c.height = 256; const g = c.getContext('2d');
  const body = g.createRadialGradient(118, 112, 10, 128, 128, 120); body.addColorStop(0, '#fffdf4'); body.addColorStop(0.7, '#e8e6dc'); body.addColorStop(1, '#bdbdb4');
  g.fillStyle = body; g.beginPath(); g.arc(128, 128, 118, 0, 7); g.fill();
  g.globalCompositeOperation = 'source-atop';
  for (let i = 0; i < 26; i++) { const x = 30 + rnd() * 196, y = 30 + rnd() * 196, rr = 6 + rnd() * 26; g.fillStyle = `rgba(110,112,120,${0.06 + rnd() * 0.16})`; g.beginPath(); g.arc(x, y, rr, 0, 7); g.fill(); }
  const mt = new THREE.CanvasTexture(c); mt.colorSpace = THREE.SRGBColorSpace;
  const dir = LIGHT_DIR.clone().multiplyScalar(8600);
  const moon = new THREE.Sprite(new THREE.SpriteMaterial({ map: mt, color: new THREE.Color(2.6, 2.6, 2.4), fog: false, depthWrite: false })); moon.position.copy(dir); moon.scale.set(560, 560, 1); moon.renderOrder = -8; scene.add(moon);
  const halo = new THREE.Sprite(new THREE.SpriteMaterial({ map: puffTex(), color: new THREE.Color(0.2, 0.3, 0.55), fog: false, depthWrite: false, blending: THREE.AdditiveBlending, transparent: true })); halo.position.copy(dir); halo.scale.set(3600, 3600, 1); halo.renderOrder = -8.5; scene.add(halo);
}

function ridge(radius, segs, base, height, seed, top, bottom, focus) {
  const pos = [], col = [], idx = [];
  const ct = new THREE.Color(top), cb = new THREE.Color(bottom), c = new THREE.Color();
  const rows = 6;
  for (let i = 0; i <= segs; i++) {
    const a = i / segs * Math.PI * 2;
    const x = Math.sin(a), z = Math.cos(a);
    // Taller to the north (-z) and east, lower behind.
    const toward = Math.max(0, -z * 0.8 + 0.2 + x * focus);
    const n = fbm(x * 2.2 + 10, z * 2.2 + 10, 5, seed);
    const peaks = Math.pow(clamp(n * 1.35 - 0.2, 0, 1), 1.6);
    const h = base + height * peaks * (0.35 + 0.65 * toward);
    for (let r = 0; r <= rows; r++) {
      const t = r / rows, y = lerp(-40, h, t);
      pos.push(x * radius, y, z * radius);
      c.copy(cb).lerp(ct, Math.pow(t, 0.8)); col.push(c.r, c.g, c.b);
    }
  }
  for (let i = 0; i < segs; i++) for (let r = 0; r < rows; r++) {
    const a = i * (rows + 1) + r, b = a + rows + 1;
    idx.push(a, b, a + 1, b, b + 1, a + 1);
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
  g.setIndex(idx);
  const m = new THREE.Mesh(g, new THREE.MeshBasicMaterial({ vertexColors: true, fog: false, side: THREE.DoubleSide }));
  m.renderOrder = -5; m.frustumCulled = false;
  return m;
}

function buildMountains(scene) {
  const [r1, r2, r3] = TOD.ridges;
  const k = TOD.ridgeScale;
  scene.add(ridge(10000, 360, 60, 2000 * k, 3, r1[0], r1[1], 0.15));
  scene.add(ridge(7600, 300, 20, 1000 * k, 9, r2[0], r2[1], 0.3));
  if (TOD.plume) scene.add(ridge(6800, 260, 5, 320, 17, r3[0], r3[1], 0.0));
}

// All the clouds are one mesh: quads that face the middle of the city (they're
// kilometres away, so they look the same from anywhere in town), each with its
// own colour and opacity, drawn far to near.
function buildClouds(scene) {
  const tex = puffTex();
  const rnd = mulberry32(99);
  const quads = [];
  const mk = (p, sx, sy, c, a) => quads.push({ p, sx, sy, c, a });
  if (TOD.plume) {
    // The plume: a tall column of smoke that leans and spreads at the top.
    const base = new THREE.Vector3(-1500, 300, -6300);
    for (let i = 0; i < 70; i++) {
      const t = i / 69;
      const p = base.clone();
      p.y = 250 + t * 4300;
      p.x += Math.sin(t * 5.5) * 140 + t * t * 1400 + (rnd() - 0.5) * 200 * (0.3 + t);
      p.z += (rnd() - 0.5) * 300;
      const size = 650 + t * 1500 + rnd() * 400;
      const c = new THREE.Color().setRGB(lerp(0.66, 0.88, t), lerp(0.52, 0.7, t), lerp(0.54, 0.7, t));          // (smoke lit by a low sun: a dusty, greyed pink, faint, not a bright cut-out)
      mk(p, size * (1 + rnd() * 0.4), size, c, 0.1 + 0.1 * (1 - t) + rnd() * 0.05);
    }
  }                                                            // (the rest of the sky's clouds are the shader layer in clouds.js)
  if (!quads.length) { const none = new THREE.Group(); scene.add(none); return none; }           // (only the sunset has sprite clouds: its smoke plume)
  quads.sort((a, b) => Math.hypot(b.p.x, b.p.z) - Math.hypot(a.p.x, a.p.z));
  const pos = [], uv = [], col = [], idx = [];
  const up = new THREE.Vector3(0, 1, 0), right = new THREE.Vector3();
  for (const q of quads) {
    right.set(q.p.x, 0, q.p.z).normalize().cross(up).multiplyScalar(q.sx / 2);
    const b = pos.length / 3;
    for (const [u, v] of [[0, 0], [1, 0], [1, 1], [0, 1]]) {
      pos.push(q.p.x + right.x * (u * 2 - 1), q.p.y + (v - 0.5) * q.sy, q.p.z + right.z * (u * 2 - 1));
      uv.push(u, v); col.push(q.c.r, q.c.g, q.c.b, q.a);
    }
    idx.push(b, b + 1, b + 2, b, b + 2, b + 3);
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
  g.setAttribute('color', new THREE.Float32BufferAttribute(col, 4));
  g.setIndex(idx);
  const m = new THREE.Mesh(g, new THREE.MeshBasicMaterial({ map: tex, vertexColors: true, transparent: true, depthWrite: false, fog: false, side: THREE.DoubleSide }));
  m.renderOrder = -2; m.frustumCulled = false;
  scene.add(m);
  return m;
}
