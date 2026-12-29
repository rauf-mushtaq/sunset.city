// What thieves come for: the jewellery in a glass case (rings on velvet, necklaces on busts, watches on cushions, bracelets on bars, the great diamond),
// bundles of notes with a paper band round each, and gold bars. One mesh a case: every point says how much of a metal it is, how rough, and how much it
// shines of itself, so gold, velvet, pearls and cut stones are one draw.
import * as THREE from 'three';
import { mergeGeoms, mergeGeomsUV } from './geom.js';

const GOLD = 0xf0c04a, SILVER = 0xe4e8ee, ROSE = 0xe8a582, PEARL = 0xf6efe4, STONES = [0xf4f8ff, 0xd8203a, 0x1f9a5a, 0x2a56d8, 0xf4f8ff, 0x8a3ad0];
const MAT = new THREE.MeshStandardMaterial({ vertexColors: true, metalness: 1, roughness: 1, envMapIntensity: 2.2 });
MAT.onBeforeCompile = sh => {
  sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nattribute vec3 mre; varying vec3 vMre;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvMre = mre;');
  sh.fragmentShader = sh.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vMre;').replace('#include <metalnessmap_fragment>', '#include <metalnessmap_fragment>\nmetalnessFactor *= vMre.x;').replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nroughnessFactor *= vMre.y;')
    .replace('#include <emissivemap_fragment>', '#include <emissivemap_fragment>\ntotalEmissiveRadiance += vColor.rgb * vMre.z;');
};
MAT.customProgramCacheKey = () => 'jewels';
const c0 = new THREE.Color();
// One part: a shape, its colour, how much of a metal, how rough, how much light of its own; flat: each face its own (a cut stone).
function part(list, g, col, metal, rough, glow = 0, flat = false) {
  g = g.index ? g.toNonIndexed() : g; if (flat) g.computeVertexNormals(); g.deleteAttribute('uv'); const n = g.attributes.position.count, a = new Float32Array(n * 3), b = new Float32Array(n * 3); c0.set(col);
  for (let i = 0; i < n; i++) { a[i * 3] = c0.r; a[i * 3 + 1] = c0.g; a[i * 3 + 2] = c0.b; b[i * 3] = metal; b[i * 3 + 1] = rough; b[i * 3 + 2] = glow; }
  g.setAttribute('color', new THREE.BufferAttribute(a, 3)); g.setAttribute('mre', new THREE.BufferAttribute(b, 3)); list.push(g);
}
// A brilliant: a flat table, a crown sloping out to the girdle, and a point below. r: its radius.
const brilliant = (r, n = 6) => new THREE.LatheGeometry([[0, -0.78], [1, 0], [1, 0.06], [0.56, 0.36], [0, 0.36]].map(p => new THREE.Vector2(p[0] * r, p[1] * r)), n);
const stone = (L, r, x, y, z, col, n) => fine && part(L, brilliant(r, n).translate(x, y, z), col, col === STONES[0] ? 0.95 : 0.75, 0.03, 0.12, true);
const velvet = (L, g, col) => part(L, g, col, 0, 0.95);
// A display bust: slim at the neck, sloping out over the shoulders to a chest that leans forward a little (front: -z). skin(y, a): the point of its
// surface at height y, going round (a: 0 to the right, PI / 2 the front), so that what is hung on it lies on it.
const RIM = [[0, 0.055, 0.03], [0.02, 0.066, 0.034], [0.06, 0.078, 0.04], [0.1, 0.079, 0.041], [0.128, 0.068, 0.036], [0.148, 0.046, 0.03], [0.165, 0.032, 0.0265], [0.19, 0.027, 0.025], [0.222, 0.0265, 0.0245]];
function skin(y, a, out = 0) {
  let i = 1; while (i < RIM.length - 1 && RIM[i][0] < y) i++; const p = RIM[Math.max(0, i - 2)], q = RIM[i - 1], r = RIM[i], s = RIM[Math.min(RIM.length - 1, i + 1)], t = Math.min(1, Math.max(0, (y - q[0]) / (r[0] - q[0])));
  const cr = k => 0.5 * (2 * q[k] + (r[k] - p[k]) * t + (2 * p[k] - 5 * q[k] + 4 * r[k] - s[k]) * t * t + (3 * q[k] - p[k] - 3 * r[k] + s[k]) * t * t * t), lean = 0.016 * Math.sin(Math.min(1, y / 0.17) * Math.PI), front = Math.sin(a) > 0 ? 1.12 : 0.8;
  return [Math.cos(a) * (cr(1) + out), y, -Math.sin(a) * (cr(2) * front + out) - lean];
}
function bustGeo(nu, nv) {
  const pos = [], ix = []; for (let j = 0; j <= nv; j++) for (let i = 0; i <= nu; i++) pos.push(...skin(j / nv * 0.222, i / nu * Math.PI * 2)); const top = pos.length / 3; pos.push(0, 0.226, 0); for (let j = 0; j < nv; j++) for (let i = 0; i < nu; i++) { const a = j * (nu + 1) + i, b = a + nu + 1; ix.push(a, a + 1, b, a + 1, b + 1, b); }
  for (let i = 0; i < nu; i++) ix.push(nv * (nu + 1) + i, nv * (nu + 1) + i + 1, top); const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(new Float32Array(pos.length / 3 * 2), 2)); g.setIndex(ix); g.computeVertexNormals(); return g;
}
let fine = true;          // (fine: as seen from beside the case; otherwise as seen from across the room)
const PIECES = {
  // A roll of dark velvet with rings standing in it.
  rings(L, x, z, k, w) {
    velvet(L, new THREE.CapsuleGeometry(0.022, w - 0.05, 2, 8).rotateZ(Math.PI / 2).scale(1, 0.8, 1.6).translate(x, 0.016, z), 0x15151c); const n = Math.floor(w / 0.034);
    for (let i = 0; i < n; i++) { const q = x - w / 2 + 0.024 + i * (w - 0.048) / (n - 1), m = [GOLD, SILVER, ROSE][(i + k) % 3]; part(L, new THREE.TorusGeometry(0.0105, 0.0016, fine ? 4 : 3, fine ? 12 : 6).rotateY(Math.PI / 2 * 0.15).translate(q, 0.034, z), m, 1, 0.16); stone(L, 0.0042 + 0.0014 * ((i * 7 + k) % 3), q, 0.0475, z, STONES[(i * 5 + k) % 6]); }
  },
  // A necklace on a bust: a string of pearls or a gold chain, with a stone hanging at the front.
  necklace(L, x, z, k) {
    velvet(L, bustGeo(fine ? 28 : 12, fine ? 18 : 8).translate(x, 0, z), k % 2 ? 0xe9e2d6 : 0x17171d); const pearls = k % 3 === 0, n = !fine ? 18 : pearls ? 46 : 56, m = k % 3 === 1 ? GOLD : SILVER, low = pearls ? 0.098 : 0.078;
    const at = a => { const s = Math.max(0, Math.sin(a)) ** 1.5 * 0.94 + 0.06 * (0.5 + 0.5 * Math.sin(a)); return skin(0.172 - (0.172 - low) * s, a, pearls ? 0.004 : 0.0018); };          // (from the nape down over the collarbones to the breast)
    for (let i = 0; i < n; i++) {
      const [px, y, pz] = at(i / n * Math.PI * 2);
      if (pearls) part(L, new THREE.SphereGeometry(fine ? 0.0046 : 0.007, fine ? 7 : 5, fine ? 5 : 4).translate(x + px, y, z + pz), PEARL, 0.1, 0.2); else part(L, new THREE.TorusGeometry(fine ? 0.0036 : 0.0065, 0.0011, 3, 6).rotateY(i / n * Math.PI * 2 + (i % 2) * 1.5).translate(x + px, y, z + pz), m, 1, 0.18);
    }
    if (!pearls) { const [, y, fz] = skin(low - 0.013, Math.PI / 2, 0.004); part(L, new THREE.TorusGeometry(0.0095, 0.0016, 6, 20).translate(x, y, z + fz), m, 1, 0.15); part(L, brilliant(0.0085, 8).rotateX(-Math.PI / 2).translate(x, y, z + fz - 0.001), STONES[k % 6], 0.8, 0.03, 0.12, true); }
  },
  // A watch round a cushion.
  watch(L, x, z, k) {
    const m = [SILVER, GOLD, 0x2a2c30, ROSE][k % 4], y = 0.052; velvet(L, new THREE.CylinderGeometry(0.0235, 0.0235, 0.062, 12).rotateZ(Math.PI / 2).scale(1, 1, 0.86).translate(x, y - 0.005, z), 0xe6dfd2); velvet(L, new THREE.BoxGeometry(0.07, 0.03, 0.05).translate(x, 0.015, z), 0x1a1a20);
    if (!fine) part(L, new THREE.TorusGeometry(0.026, 0.003, 3, 12).rotateY(Math.PI / 2).scale(4, 1, 0.9).translate(x, y - 0.005, z), m, 1, 0.25); else for (let i = 0; i < 22; i++) { const a = i / 22 * Math.PI * 2; if (Math.abs(Math.atan2(Math.sin(a + 0.75), Math.cos(a + 0.75))) < 0.55) continue; part(L, new THREE.BoxGeometry(0.018, 0.0028, 0.0064).translate(0, 0.026, 0).rotateX(a).scale(1, 1, 0.95).translate(x, y - 0.005, z), m, 1, 0.22 + 0.12 * (i % 2)); }
    const face = g => g.translate(0, 0.0285, 0).rotateX(-0.75).translate(x, y - 0.005, z);
    part(L, face(new THREE.CylinderGeometry(0.0195, 0.0205, 0.0085, fine ? 18 : 8)), m, 1, 0.18); part(L, face(new THREE.CylinderGeometry(0.0165, 0.0165, 0.0095, fine ? 18 : 8)), [0x10203a, 0xf4f1e8, 0x0c0c0e, 0x14301f][(k >> 1) % 4], 0.3, 0.15);
    if (fine) for (const [len, w, a] of [[0.011, 0.0016, 0.9], [0.014, 0.0011, -0.6]]) part(L, face(new THREE.BoxGeometry(w, 0.0102, len).translate(0, 0, len / 2).rotateY(a)), 0xf2f2f2, 1, 0.2, 0.05);
    if (fine) for (let i = 0; i < 12; i++) part(L, face(new THREE.BoxGeometry(0.0009, 0.0099, 0.0026).translate(0, 0, 0.0142).rotateY(i * Math.PI / 6)), 0xf4e6b0, 1, 0.2, 0.05);
  },
  // Bracelets on a bar.
  bangles(L, x, z, k, w) {
    velvet(L, new THREE.CapsuleGeometry(0.017, w - 0.05, 4, 12).rotateZ(Math.PI / 2).translate(x, 0.085, z), 0x17171d); velvet(L, new THREE.CylinderGeometry(0.012, 0.012, 0.08, 10).translate(x, 0.04, z), 0x17171d); velvet(L, new THREE.CylinderGeometry(0.04, 0.045, 0.012, 20).translate(x, 0.006, z), 0x17171d); const n = Math.floor(w / 0.026);
    for (let i = 0; i < n; i++) { const q = x - w / 2 + 0.03 + i * (w - 0.06) / (n - 1), m = [GOLD, GOLD, SILVER, ROSE][(i + k) % 4], fat = 0.0017 + 0.0012 * ((i * 3 + k) % 3); part(L, new THREE.TorusGeometry(0.031, fat, fine ? 5 : 3, fine ? 18 : 8).rotateY(Math.PI / 2 + 0.06 * ((i % 3) - 1)).translate(q, 0.071, z), m, 1, 0.14); if ((i + k) % 3 === 0) for (let j = 0; j < 9; j++) { const a = -2.2 + j * 0.16; stone(L, 0.0024, q, 0.071 + Math.cos(a) * 0.033, z + Math.sin(a) * 0.033, STONES[(i + k) % 6], 6); } }
  },
  // A ring by itself in an open box.
  solitaire(L, x, z, k) {
    const b = [0x5a1020, 0x12284a, 0x123a2a][k % 3]; velvet(L, new THREE.BoxGeometry(0.056, 0.026, 0.056).translate(x, 0.013, z), b); velvet(L, new THREE.BoxGeometry(0.046, 0.004, 0.046).translate(x, 0.027, z), 0xf0eadf); velvet(L, new THREE.BoxGeometry(0.056, 0.05, 0.012).rotateX(0.25).translate(x, 0.05, z + 0.034), b); velvet(L, new THREE.BoxGeometry(0.044, 0.04, 0.004).rotateX(0.25).translate(x, 0.05, z + 0.027), 0xf0eadf);
    part(L, new THREE.TorusGeometry(0.0108, 0.0015, 4, fine ? 14 : 6).translate(x, 0.036, z), k % 2 ? GOLD : SILVER, 1, 0.12); stone(L, 0.0072, x, 0.0535, z, STONES[k % 6]);
  },
};
const made = new Map();
// A tray of it, w metres long and d deep, its front to -z.
function tray(w, d, k, big, tall, near, both) {
  fine = near; const key = [w.toFixed(2), d.toFixed(2), k, big, tall, near, both].join(), had = made.get(key); if (had) return had; const L = [];
  if (big) {
    velvet(L, new THREE.CylinderGeometry(0.1, 0.2, 0.26, 32).translate(0, 0.13, 0), 0x17171d); part(L, new THREE.TorusGeometry(0.1, 0.006, 8, 40).rotateX(Math.PI / 2).translate(0, 0.262, 0), GOLD, 1, 0.15); for (let i = 0; i < 4; i++) part(L, new THREE.CylinderGeometry(0.003, 0.003, 0.09, 8).rotateX(0.5).translate(0, 0.3, 0.05).rotateY(i * Math.PI / 2), GOLD, 1, 0.15);
    part(L, brilliant(0.085, 16).translate(0, 0.345, 0), 0xeaf4ff, 0.92, 0.02, 0.35, true); for (let i = 0; i < 6; i++) { const a = i / 6 * Math.PI * 2 + 0.5; PIECES.necklace(L, Math.cos(a) * d * 0.33, Math.sin(a) * d * 0.33, i); }
  } else if (both) {          // (an island, looked at from either side: the tall pieces along the middle, facing one way and the other; rings and boxes in front of them on both sides)
    const n = Math.max(2, Math.floor(w / 0.2)), s = w / n, kinds = ['necklace', 'watch', 'necklace', 'bangles'];
    for (const side of [0, 1]) {
      const from = L.length;
      for (let i = 0; i < n; i++) {
        const x = -w / 2 + s * (i + 0.5); if (i % 2 === side) { const kd = kinds[((i >> 1) + k + side) % 4]; if (kd === 'watch') for (const q of [-0.045, 0.045]) PIECES.watch(L, x + q, -0.01, k + i + (q > 0)); else PIECES[kd](L, x, 0, k + i, s * 0.85); }
        PIECES.rings(L, x, -d * 0.2, k + i * 2 + side, s * 0.86); if ((i + side) % 2) PIECES.rings(L, x, -d * 0.35, k + i, s * 0.86); else for (const q of [-0.06, 0, 0.06]) PIECES.solitaire(L, x + q, -d * 0.37, k + i + Math.round(q * 50));
      }
      if (side) for (let i = from; i < L.length; i++) L[i].rotateY(Math.PI);
    }
  } else {
    const n = Math.max(2, Math.floor(w / 0.24)), s = w / n, kinds = tall ? ['necklace', 'watch', 'necklace', 'bangles', 'solitaire'] : ['watch', 'rings', 'bangles', 'watch', 'solitaire'];
    for (let i = 0; i < n; i++) {
      const x = -w / 2 + s * (i + 0.5), kd = kinds[(i + k) % kinds.length], z = d * 0.2; if (kd === 'bangles') PIECES.bangles(L, x, z, k + i, s * 0.85); else if (kd === 'rings') PIECES.rings(L, x, z, k + i, s * 0.85); else if (kd === 'necklace') PIECES.necklace(L, x, z, k + i); else for (const q of [-0.05, 0.05]) PIECES[kd](L, x + q, z, k + i + (q > 0));
      PIECES.rings(L, x, -d * 0.12, k + i * 2, s * 0.86); if (i % 2) PIECES.rings(L, x, -d * 0.3, k + i, s * 0.86); else for (const q of [-0.06, 0.02, 0.09]) PIECES.solitaire(L, x + q - 0.015, -d * 0.31, k + i + Math.round(q * 50));
    }
  }
  const g = mergeGeoms(L), m = []; for (const x of L) m.push(x.attributes.mre.array); const all = new Float32Array(m.reduce((n, a) => n + a.length, 0)); let o = 0; for (const a of m) { all.set(a, o); o += a.length; } g.setAttribute('mre', new THREE.BufferAttribute(all, 3)); g.computeBoundingSphere(); made.set(key, g); return g;
}
// The jewels in a case standing at (x, z), its inside w (along x) by d (along z), the tray at height y; front: the way its front faces (0: -z).
export function jewels(R, x, z, w, d, y, k, { big = false, front = null, tall = true, both = false } = {}) {
  const long = w >= d, f = front ?? (long ? 0 : x > 0 ? Math.PI / 2 : -Math.PI / 2), m = new THREE.LOD(), W = long ? w : d, D = long ? d : w;
  for (const near of [true, false]) { const q = new THREE.Mesh(tray(W, D, k % 5, big, tall, near, both), MAT); q.userData.noShadow = true; m.addLevel(q, near ? 0 : big ? 16 : 7); }
  m.position.set(R.ox + x, R.oy + y, R.oz + z); m.rotation.y = f; R.loose.push(m); return m;
}

// ---- Money ----------------------------------------------------------------------------------------------------------------------------------------------
let NOTE = null;
function noteMat() {
  if (NOTE) return NOTE; const c = document.createElement('canvas'); c.width = 512; c.height = 256; const g = c.getContext('2d'); g.fillStyle = '#c9d3b8'; g.fillRect(0, 0, 512, 256); g.strokeStyle = '#4f6b4c'; g.lineWidth = 5; g.strokeRect(14, 12, 484, 200); g.lineWidth = 1.5; g.strokeRect(24, 22, 464, 180);
  g.globalAlpha = 0.5; for (let i = 0; i < 46; i++) { g.beginPath(); g.ellipse(256, 112, 60 + i * 3.4, 70 - i * 0.6, 0, 0, 7); g.stroke(); } g.globalAlpha = 1; g.fillStyle = '#dfe6cf'; g.beginPath(); g.ellipse(256, 112, 62, 78, 0, 0, 7); g.fill(); g.stroke(); g.fillStyle = '#5a7455'; g.beginPath(); g.ellipse(256, 96, 24, 32, 0, 0, 7); g.fill(); g.beginPath(); g.ellipse(256, 168, 46, 34, 0, Math.PI, 0); g.fill();
  g.font = 'bold 44px Georgia'; g.textAlign = 'center'; for (const [x, y] of [[70, 66], [442, 66], [70, 196], [442, 196]]) g.fillText('100', x, y); g.fillStyle = '#efe6d2'; g.fillRect(120, 0, 62, 218); g.fillStyle = '#b0842a'; g.fillRect(126, 0, 6, 218); g.fillRect(170, 0, 6, 218);
  for (let y = 222; y < 256; y++) { const v = 170 + (y * 37 % 7) * 11; g.fillStyle = `rgb(${v},${v + 6},${v - 18})`; g.fillRect(0, y, 512, 1); } g.fillStyle = '#efe6d2'; g.fillRect(120, 222, 62, 34);          // (the cut edges of the notes, along the bottom of the picture)
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; return (NOTE = new THREE.MeshStandardMaterial({ map: t, roughness: 0.85, envMapIntensity: 0.6 }));
}
// A bundle of notes (w by d, h high), its middle at the origin.
function bundle(w = 0.156, h = 0.03, d = 0.068) {
  const g = new THREE.BoxGeometry(w, h, d), u = g.attributes.uv; for (let i = 0; i < 24; i++) { const f = i >> 2, top = f === 2 || f === 3; u.setY(i, top ? 0.16 + u.getY(i) * 0.84 : 0.005 + u.getY(i) * 0.12); if (f < 2) u.setX(i, 0.5 + u.getX(i) * 0.4); } return g;
}
export function notes(R, list) {          // (list: [x, y, z, turn]: how many bundles, and where)
  const m = new THREE.Mesh(mergeGeomsUV(list.map(([x, y, z, a = 0]) => bundle().rotateY(a).translate(R.ox + x, R.oy + y + 0.015, R.oz + z))), noteMat()); m.castShadow = true; R.loose.push(m); return m;
}
const BAR_MAT = new THREE.MeshStandardMaterial({ color: 0xf2bb3c, roughness: 0.24, metalness: 1, envMapIntensity: 1.8 });
// Cast gold bars: narrower at the top.
function bar() { const g = new THREE.BoxGeometry(0.07, 0.038, 0.22, 1, 1, 1), p = g.attributes.position; for (let i = 0; i < p.count; i++) if (p.getY(i) > 0) { p.setX(i, p.getX(i) * 0.74); p.setZ(i, p.getZ(i) * 0.93); } const q = g.toNonIndexed(); q.computeVertexNormals(); return q; }
export function bars(R, list) { const m = new THREE.Mesh(mergeGeoms(list.map(([x, y, z, a = 0]) => bar().rotateY(a).translate(R.ox + x, R.oy + y + 0.019, R.oz + z))), BAR_MAT); m.castShadow = true; R.loose.push(m); return m; }
