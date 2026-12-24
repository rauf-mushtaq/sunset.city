// A look at the interiors without Unreal: three.js in a headless browser draws what sunset_interiors.py built, placed as the game places it.
// It is a check on sizes, places and which way things face, not on the light: Unreal lights the rooms with Lumen (light bouncing round the
// room); this has lamps and a flat fill instead.
//
//   node unreal/tools/interiors/preview.mjs <built folder> <downloads folder> <views.json> <out folder>
//
// views.json: [{ name, w, h, ev (exposure, EV100), fill (0..1, the flat light that stands in for bounced light), camera: { at: [x,y,z],
//   look: [x,y,z], fov }, items: [{ gltf (/f/ and its path from the folder holding both), at: [x,y,z], yaw, scale }], lights: [{ type: point|spot|rect,
//   at, look?, lm, k (colour temperature), r (reach, cm), shadow }], glows: [{ min, max, color, nits }], boxes: [{ min, max, color }] }]
// All in Unreal's numbers: cm, x forward, y right, z up, yaw in degrees (x towards y).
import fs from 'fs';
import path from 'path';
import http from 'http';
import { createRequire } from 'module';
import { fileURLToPath } from 'url';

const here = path.dirname(fileURLToPath(import.meta.url));
const repo = path.resolve(here, '../../..');
const { chromium } = createRequire(import.meta.url)('playwright');

const TYPES = { '.js': 'text/javascript', '.json': 'application/json', '.gltf': 'model/gltf+json', '.bin': 'application/octet-stream',
  '.jpg': 'image/jpeg', '.png': 'image/png', '.html': 'text/html' };

const PAGE = `<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0;background:#000}</style></head><body>
<script type="importmap">{"imports":{"three":"/three/build/three.module.js","three/addons/":"/three/addons/"}}</script>
<script type="module">
import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
const U = p => new THREE.Vector3(p[0] / 100, p[2] / 100, p[1] / 100);         // Unreal cm -> glTF/three metres (the importer's own swap)
function kelvin(k) {                                                            // a colour temperature as linear RGB (near enough)
  const t = k / 100; let r, g, b;
  r = t <= 66 ? 255 : 329.7 * Math.pow(t - 60, -0.1332);
  g = t <= 66 ? 99.47 * Math.log(t) - 161.12 : 288.12 * Math.pow(t - 60, -0.0755);
  b = t >= 66 ? 255 : t <= 19 ? 0 : 138.52 * Math.log(t - 10) - 305.04;
  const c = new THREE.Color().setRGB(Math.min(255, r) / 255, Math.min(255, g) / 255, Math.min(255, b) / 255, THREE.SRGBColorSpace);
  return c;
}
window.render = async function (v) {
  const renderer = new THREE.WebGLRenderer({ antialias: true, preserveDrawingBuffer: true });
  renderer.setSize(v.w, v.h);
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  const exposure = 1 / (1.2 * Math.pow(2, v.ev));                             // Unreal's: 1 / (1.2 x 2^EV100)
  renderer.toneMappingExposure = exposure;
  document.body.appendChild(renderer.domElement);
  const scene = new THREE.Scene();
  scene.add(new THREE.HemisphereLight(0xfff4e8, 0x6a6058, (v.fill ?? 0.25) / exposure / 3));
  const loader = new GLTFLoader();
  const pictures = new Map();          // (each picture once, however many models have it)
  loader.register(parser => ({ name: 'once', loadTexture(i) {
    const d = parser.json.textures[i], u = parser.json.images[d.source].uri; if (!u || u.startsWith('data:')) return null;
    const key = new URL(parser.options.path + u, location.href).href; if (!pictures.has(key)) pictures.set(key, parser.loadTextureImage(i, d.source, parser.textureLoader)); return pictures.get(key);
  } }));
  const cache = new Map();
  const load = url => { if (!cache.has(url)) cache.set(url, loader.loadAsync(url)); return cache.get(url); };
  for (const it of v.items) {
    const g = await load(it.gltf);
    const o = g.scene.clone(true);
    o.position.copy(U(it.at || [0, 0, 0]));
    o.rotation.y = -THREE.MathUtils.degToRad(it.yaw || 0);
    const s = it.scale ?? 1;
    if (Array.isArray(s)) o.scale.set(s[0], s[2], s[1]); else o.scale.setScalar(s);
    o.traverse(m => { if (m.isMesh) { m.castShadow = it.shadow !== false; m.receiveShadow = true; const k = m.material.userData; if (k.lift && !k.lifted) { m.material.color.multiplyScalar(k.lift); k.lifted = true; } } });
    scene.add(o);
    if (it.sea && v.sea) o.traverse(m => {
      if (!m.isMesh) return;
      const g = v.sea, ny = g.h.length / g.nx, S = 256, c = document.createElement('canvas'); c.width = c.height = S; const x = c.getContext('2d'), im = x.createImageData(S, S), K = [[-60, 196, 205, 176], [0, 150, 204, 186], [60, 104, 197, 187], [160, 46, 170, 178], [330, 16, 128, 156], [620, 8, 86, 122], [901, 6, 66, 100]];
      for (let r = 0; r < S; r++) for (let q = 0; q < S; q++) { let d = g.z - g.h[Math.round(r / (S - 1) * (ny - 1)) * g.nx + Math.round(q / (S - 1) * (g.nx - 1))]; const e = Math.min(r, q, S - 1 - r, S - 1 - q) / 10; if (e < 1) d = d * e + 900 * (1 - e); d = Math.max(-60, Math.min(900, d)); let i = 0; while (d > K[i + 1][0]) i++; const t = (d - K[i][0]) / (K[i + 1][0] - K[i][0]); for (let k = 0; k < 3; k++) im.data[(r * S + q) * 4 + k] = K[i][k + 1] * (1 - t) + K[i + 1][k + 1] * t; im.data[(r * S + q) * 4 + 3] = 255; }
      x.putImageData(im, 0, 0); const t = new THREE.CanvasTexture(c); t.flipY = false; t.colorSpace = THREE.SRGBColorSpace; m.material = new THREE.MeshStandardMaterial({ map: t, roughness: 0.12 }); m.castShadow = false;
    });
  }
  for (const b of v.boxes || []) {
    const lo = U(b.min), hi = U(b.max);
    const m = new THREE.Mesh(new THREE.BoxGeometry(hi.x - lo.x, hi.y - lo.y, hi.z - lo.z),
      new THREE.MeshStandardMaterial({ color: new THREE.Color().setRGB(...b.color), roughness: b.rough ?? 0.6, metalness: b.metal ?? 0 }));
    m.position.set((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2);
    m.castShadow = m.receiveShadow = true;
    scene.add(m);
  }
  for (const gl of v.glows || []) {
    const lo = U(gl.min), hi = U(gl.max);
    const c = new THREE.Color().setRGB(...gl.color).multiplyScalar(gl.nits);
    const m = new THREE.Mesh(new THREE.BoxGeometry(Math.abs(hi.x - lo.x), Math.abs(hi.y - lo.y), Math.abs(hi.z - lo.z)), new THREE.MeshBasicMaterial({ color: c }));
    m.position.set((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2);
    scene.add(m);
  }
  for (const l of v.lights || []) {
    const col = kelvin(l.k || 4000);
    let light;
    if (l.type === 'point') light = new THREE.PointLight(col, l.lm / (4 * Math.PI), (l.r || 1000) / 100, 2);
    else {
      // a spot (Unreal: lumens as if it shone all round); a rect panel as a wide spot (its brightest straight down: lm / pi)
      const cd = l.type === 'rect' ? l.lm / Math.PI : l.lm / (4 * Math.PI);
      light = new THREE.SpotLight(col, cd, (l.r || 1000) / 100, THREE.MathUtils.degToRad(l.type === 'rect' ? 85 : (l.cone || 45)), l.type === 'rect' ? 1 : 0.4, 2);
      light.target.position.copy(U(l.look || [l.at[0], l.at[1], l.at[2] - 100]));
      scene.add(light.target);
    }
    light.position.copy(U(l.at));
    if (l.shadow) { light.castShadow = true; light.shadow.mapSize.set(1024, 1024); light.shadow.bias = -0.0005; light.shadow.radius = 4; }
    scene.add(light);
  }
  // out of doors: a sun with shadows round what is looked at, the sky, the air in between, words on signs, a sea coloured by its depth
  if (v.sky) {
    const day = 9000 * 1.7;
    const c = document.createElement('canvas'); c.width = 4; c.height = 512; const x = c.getContext('2d'), gr = x.createLinearGradient(0, 0, 0, 512);
    gr.addColorStop(0, '#2f6fc0'); gr.addColorStop(0.35, '#6fa6de'); gr.addColorStop(0.497, '#d6e4ee'); gr.addColorStop(0.503, '#c9d2d2'); gr.addColorStop(1, '#8f8f88'); x.fillStyle = gr; x.fillRect(0, 0, 4, 512);
    const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; t.mapping = THREE.EquirectangularReflectionMapping;
    scene.background = t; scene.environment = t; scene.environmentIntensity = day * 1.5; scene.fog = new THREE.FogExp2(new THREE.Color().setRGB(0.62, 0.74, 0.84).multiplyScalar(day * 0.36), 0.00011);
  }
  if (v.sun) {
    const l = new THREE.DirectionalLight(new THREE.Color().setRGB(1, 0.9, 0.76), v.sun.lux), mid = U(v.camera.at).lerp(U(v.camera.look), 0.55), r = v.sun.reach / 100;
    l.position.copy(mid).add(U(v.sun.from).normalize().multiplyScalar(150)); l.target.position.copy(mid); l.castShadow = true; l.shadow.mapSize.set(4096, 4096); Object.assign(l.shadow.camera, { left: -r, right: r, top: r, bottom: -r, near: 1, far: 320 }); l.shadow.bias = -0.0004; l.shadow.normalBias = 0.05;
    scene.add(l, l.target);
  }
  for (const s of v.signs || []) {
    const c = document.createElement('canvas'); let x = c.getContext('2d'); x.font = '100px Arial'; c.width = Math.ceil(x.measureText(s.text).width) + 8; c.height = 128; x = c.getContext('2d'); x.font = '100px Arial'; x.fillStyle = 'rgb(' + s.color + ')'; x.textBaseline = 'middle'; x.fillText(s.text, 4, 66);
    const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; const m = new THREE.Mesh(new THREE.PlaneGeometry(c.width / 128 * s.size * 1.28 / 100, s.size * 1.28 / 100), new THREE.MeshStandardMaterial({ map: t, transparent: true }));
    m.position.copy(U(s.at)); m.rotation.y = Math.PI / 2 - THREE.MathUtils.degToRad(s.yaw); scene.add(m);
  }
  const cam = new THREE.PerspectiveCamera(v.camera.fov || 70, v.w / v.h, v.camera.far ? 0.2 : 0.02, v.camera.far || 200);
  cam.position.copy(U(v.camera.at));
  cam.lookAt(U(v.camera.look));
  renderer.render(scene, cam);
  return true;
};
window.ready = true;
</script></body></html>`;

// The folder holding both (the built rooms point at the downloaded textures by relative paths, which must stay inside what is served).
export function commonRoot(a, b) {
  const pa = path.resolve(a).split(path.sep), pb = path.resolve(b).split(path.sep);
  let i = 0;
  while (i < pa.length && i < pb.length && pa[i] === pb[i]) i++;
  return pa.slice(0, i).join(path.sep) || path.sep;
}
export const fileUrl = (root, f) => '/f/' + path.relative(root, path.resolve(f)).split(path.sep).join('/');

export async function renderViews(builtDir, srcDir, views, outDir) {
  const roots = { '/three/': path.join(repo, 'vendor/three'), '/f/': commonRoot(builtDir, srcDir) };
  const server = http.createServer((req, res) => {
    const url = decodeURIComponent(req.url.split('?')[0]);
    if (url === '/' || url === '/index.html') { res.writeHead(200, { 'content-type': 'text/html' }); return res.end(PAGE); }
    for (const [pre, dir] of Object.entries(roots)) {
      if (!url.startsWith(pre)) continue;
      const f = path.resolve(dir, url.slice(pre.length));
      if (!f.startsWith(path.resolve(dir)) || !fs.existsSync(f)) break;
      res.writeHead(200, { 'content-type': TYPES[path.extname(f)] || 'application/octet-stream' });
      return fs.createReadStream(f).pipe(res);
    }
    res.writeHead(404); res.end();
  });
  await new Promise(r => server.listen(0, '127.0.0.1', r));
  const port = server.address().port;
  const browser = await chromium.launch({ args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
  fs.mkdirSync(outDir, { recursive: true });
  const outs = [];
  try {
    for (const v of views) {
      const page = await browser.newPage({ viewport: { width: v.w, height: v.h } });
      const errors = [];
      page.on('pageerror', e => errors.push(String(e)));
      page.on('console', m => { if (m.type() === 'error') errors.push(m.text()); });
      await page.goto(`http://127.0.0.1:${port}/`);
      await page.waitForFunction('window.ready === true');
      await page.evaluate(v => window.render(v), v);
      const out = path.join(outDir, v.name + '.png');
      await page.locator('canvas').screenshot({ path: out });
      if (errors.length) console.log(v.name + ': ' + errors.slice(0, 3).join(' | '));
      outs.push(out);
      await page.close();
    }
  } finally { await browser.close(); server.close(); }
  return outs;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const [built, src, viewsPath, out] = process.argv.slice(2);
  if (!out) { console.log('node preview.mjs <built> <downloads> <views.json> <out>'); process.exit(2); }
  const outs = await renderViews(path.resolve(built), path.resolve(src), JSON.parse(fs.readFileSync(viewsPath, 'utf8')), path.resolve(out));
  console.log(outs.join('\n'));
}
