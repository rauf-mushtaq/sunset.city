// Light in the air (volumetric light). Haze is only visible where light falls on it, so shafts of sun stand between the towers and through the palms, and
// at night there is a cone of light under every street lamp, in front of the headlights and round the police lights. The sun's part is marched: a number
// of points along each line of sight are looked up in the sun's shadow maps, and those that are in the sun scatter some of it towards you, more when you
// look towards the sun. The lamps' part needs no steps: how much light a lamp scatters along a straight line has an exact answer, shaped by the
// lamp's own cone. Done at half size, with the points staggered from pixel to pixel in a 4 x 4 pattern that the second pass averages away without
// crossing the edges of things.
import * as THREE from 'three';
import { Pass, FullScreenQuad } from 'three/addons/postprocessing/Pass.js';
import { LIGHT_DIR } from './sky.js';
import { TOD } from './tod.js';
import { Q } from './quality.js';

const STEPS = { ultra: 24, high: 16, medium: 8 }[Q.name] || 8, LAMPS = { ultra: 24, high: 18, medium: 8 }[Q.name] || 8, SCALE = Q.name === 'medium' ? 3 : 2, RANGE = Q.name === 'medium' ? 58 : 230;
const VERT = 'varying vec2 vUv; void main(){ vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }';
// The lamps in the air this frame: begin(), add() each, and the nearest and brightest are drawn.
export const AIRLAMPS = {
  list: [], n: 0, cam: new THREE.Vector3(), fwd: new THREE.Vector3(),
  begin(camera) { this.n = 0; camera.getWorldPosition(this.cam); camera.getWorldDirection(this.fwd); },
  // (r, g, b): its light; reach: metres; (dx, dy, dz): the way it points and cone: the cosine of its half angle (-1: all round)
  add(x, y, z, r, g, b, reach, dx = 0, dy = -1, dz = 0, cone = -1) {
    const ex = x - this.cam.x, ey = y - this.cam.y, ez = z - this.cam.z, d2 = ex * ex + ey * ey + ez * ez; if (d2 > 140 * 140 || ex * this.fwd.x + ey * this.fwd.y + ez * this.fwd.z < -reach) return;
    const o = this.list[this.n] || (this.list[this.n] = {}); this.n++; o.x = x; o.y = y; o.z = z; o.r = r; o.g = g; o.b = b; o.reach = reach; o.dx = dx; o.dy = dy; o.dz = dz; o.cone = cone; o.k = Math.max(r, g, b) / (60 + d2);
  },
};
export class AirPass extends Pass {
  constructor(camera) {
    super(); this.camera = camera; this.needsSwap = false; this.maps = []; this.vp = new THREE.Matrix4(); this.sunOn = !TOD.night; this.inside = null;
    const rt = () => new THREE.WebGLRenderTarget(4, 4, { type: THREE.HalfFloatType, depthBuffer: false }); this.a = rt(); this.b = rt(); this.texture = this.b.texture;
    const A = TOD.air || {}, sun = new THREE.Color(TOD.sunColor).multiplyScalar(TOD.sunI * (A.sun ?? 0.0006)); this.street = sun; this.toSun = LIGHT_DIR.clone().normalize();
    this.mat = new THREE.ShaderMaterial({
      uniforms: { tDepth: { value: null }, uInv: { value: new THREE.Matrix4() }, uCam: { value: new THREE.Vector3() }, uFwd: { value: new THREE.Vector3() }, tS0: { value: null }, tS1: { value: null }, tS2: { value: null }, uM: { value: [new THREE.Matrix4(), new THREE.Matrix4(), new THREE.Matrix4()] }, uB: { value: new THREE.Vector3(1, 0, 0) },
        uSun: { value: sun }, uDir: { value: LIGHT_DIR.clone().normalize() }, uSunOn: { value: 1 }, uY: { value: 0 }, uLN: { value: 0 }, uLP: { value: Array.from({ length: LAMPS }, () => new THREE.Vector4()) }, uLC: { value: Array.from({ length: LAMPS }, () => new THREE.Vector4()) }, uLD: { value: Array.from({ length: LAMPS }, () => new THREE.Vector3()) } },
      vertexShader: VERT, depthTest: false, depthWrite: false,
      fragmentShader: `
        #include <packing>
        uniform sampler2D tDepth, tS0, tS1, tS2; uniform mat4 uInv, uM[3]; uniform vec3 uCam, uFwd, uSun, uDir, uB; uniform float uSunOn, uY; uniform int uLN; uniform vec4 uLP[${LAMPS}], uLC[${LAMPS}]; uniform vec3 uLD[${LAMPS}]; varying vec2 vUv;
        float lit(sampler2D m, mat4 M, vec3 p) { vec3 c = (M * vec4(p, 1.0)).xyz; if (min(c.x, c.y) < 0.0 || max(c.x, c.y) > 1.0) return 1.0; return step(c.z - 0.0004, unpackRGBAToDepth(textureLod(m, c.xy, 0.0))); }
        void main() {
          float d = texture2D(tDepth, vUv).r; vec4 w = uInv * vec4(vUv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0); vec3 r = w.xyz / w.w - uCam; float D = length(r); r /= D; float lin = D * dot(r, uFwd); vec3 acc = vec3(0.0);
          if (uSunOn > 0.5) {
            ivec2 px = ivec2(gl_FragCoord.xy) & 3; float j = (float((px.x * 5 + px.y * 7 + (px.x ^ px.y) * 3) & 15) + 0.5) / 16.0, L = min(D, ${RANGE.toFixed(1)}), pf = 0.0, s = 0.0, cz = dot(r, uFwd);
            for (int i = 0; i < ${STEPS}; i++) {
              float f = (float(i) + j) / ${STEPS}.0, t = L * f * sqrt(f), z = t * cz; vec3 p = uCam + r * t; float v;
              if (z < uB.x) v = lit(tS0, uM[0], p); else if (z < uB.y) v = lit(tS1, uM[1], p); else if (z < uB.z) v = lit(tS2, uM[2], p); else v = 0.6;
              s += v * (t - pf) * exp(-max(p.y - uY, 0.0) * 0.018); pf = t;
            }
            float c = dot(r, uDir), g = 0.72, ph = 0.25 + 0.75 * (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * c, 1.5) * 0.28;
            acc = uSun * s * ph;
          }
          for (int i = 0; i < ${LAMPS}; i++) {
            if (i >= uLN) break;
            vec3 q = uCam - uLP[i].xyz; float R = uLP[i].w, b = dot(q, r), c2 = dot(q, q) - b * b; if (c2 > R * R) continue;
            float h = sqrt(max(c2, 0.02)), t0 = 0.0, t1 = D, near = clamp(-b, 0.0, D); if (t1 <= t0) continue;
            float I = (atan((t1 + b) / h) - atan((t0 + b) / h)) / h, k = 1.0 - sqrt(c2) / R; vec3 e = q + r * near; float cone = 1.0;
            if (uLC[i].w > -0.99) {          // (the cone, looked at where the line of sight passes nearest, and a little either side)
              float s1 = clamp(near - 1.5, 0.0, D), s2 = clamp(near + 1.5, 0.0, D); float co = uLC[i].w, ci = co + (1.0 - co) * 0.55;
              cone = 0.34 * (smoothstep(co, ci, dot(normalize(e), uLD[i])) + smoothstep(co, ci, dot(normalize(q + r * s1), uLD[i])) + smoothstep(co, ci, dot(normalize(q + r * s2), uLD[i])));
            }
            acc += uLC[i].rgb * I * k * k * cone;
          }
          gl_FragColor = vec4(min(acc, vec3(12.0)), min(lin, 6000.0));
        }`,
    });
    this.sm = new THREE.ShaderMaterial({
      uniforms: { t: { value: this.a.texture } }, vertexShader: VERT, depthTest: false, depthWrite: false,
      fragmentShader: `uniform sampler2D t; varying vec2 vUv; void main() { ivec2 p = ivec2(gl_FragCoord.xy), m = textureSize(t, 0) - 1; vec4 c = texelFetch(t, p, 0); vec3 a = vec3(0.0); float n = 0.0;
        for (int y = -2; y < 2; y++) for (int x = -2; x < 2; x++) { vec4 s = texelFetch(t, clamp(p + ivec2(x, y), ivec2(0), m), 0); float w = 1.0 / (0.02 + abs(s.a - c.a) / (0.5 + 0.06 * c.a)); w = min(w, 8.0); a += s.rgb * w; n += w; } gl_FragColor = vec4(a / n, c.a); }`,
    });
    this.q1 = new FullScreenQuad(this.mat); this.q2 = new FullScreenQuad(this.sm);
  }
  setSize(w, h) { for (const t of [this.a, this.b]) t.setSize(Math.max(2, Math.ceil(w / SCALE)), Math.max(2, Math.ceil(h / SCALE))); }
  // (inside: in a room, the sun through its windows, roomlight.js; null out of doors)
  // The sun's shadow maps: the lights (nearest first) and how far from the camera each reaches.
  sun(lights, reach) { this.lights = lights; this.reach = reach; }
  render(renderer, writeBuffer, readBuffer) {
    const U = this.mat.uniforms, cam = this.camera, I = this.inside, L = (I || this).lights || []; U.uSun.value = I ? I.color : this.street; U.uDir.value = I ? I.dir : this.toSun; U.uY.value = I ? I.y : 0; U.tDepth.value = readBuffer.depthTexture; if (!readBuffer.depthTexture) return;
    U.uInv.value.copy(this.vp.multiplyMatrices(cam.projectionMatrix, cam.matrixWorldInverse)).invert(); cam.getWorldPosition(U.uCam.value); cam.getWorldDirection(U.uFwd.value);
    const ok = this.sunOn && L.length && L.every(l => l.shadow.map); U.uSunOn.value = ok ? 1 : 0;
    if (ok) { for (let i = 0; i < 3; i++) { const l = L[Math.min(i, L.length - 1)]; U['tS' + i].value = l.shadow.map.texture; U.uM.value[i].copy(l.shadow.matrix); } const r = (I || this).reach(); U.uB.value.set(r[0] || 0, r[1] || 0, r[2] || 0); }
    const A = AIRLAMPS, use = A.list.slice(0, A.n).sort((p, q) => q.k - p.k); U.uLN.value = Math.min(LAMPS, use.length);
    for (let i = 0; i < U.uLN.value; i++) { const o = use[i]; U.uLP.value[i].set(o.x, o.y, o.z, o.reach); U.uLC.value[i].set(o.r, o.g, o.b, o.cone); U.uLD.value[i].set(o.dx, o.dy, o.dz); }
    renderer.setRenderTarget(this.a); this.q1.render(renderer); renderer.setRenderTarget(this.b); this.q2.render(renderer);
  }
  dispose() { this.a.dispose(); this.b.dispose(); this.mat.dispose(); this.sm.dispose(); this.q1.dispose(); this.q2.dispose(); }
}
