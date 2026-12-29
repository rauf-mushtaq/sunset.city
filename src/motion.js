// Motion blur, the way a film camera makes it: whatever moved across the picture while the shutter was open is smeared along the way it went, and what did
// not move stays sharp. For every pixel the place in the world it shows is worked out from the depth, and where that place was in the last frame's picture;
// the difference is how far it moved. Things that move by themselves (your car, the traffic, the police) are given as boxes with where they are and where
// they were, and a pixel inside one moves with it: so in a chase the road and the walls streak past while your own car, and a police car keeping up with
// you, stay sharp, and one coming the other way is a blur. The first pass writes the movement at half size, the second smears the picture along it.
import * as THREE from 'three';
import { Pass, FullScreenQuad } from 'three/addons/postprocessing/Pass.js';
import { Q } from './quality.js';

const BOXES = 14, TAPS = { ultra: 14, high: 10, medium: 6 }[Q.name] || 6;
const VERT = 'varying vec2 vUv; void main(){ vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }';
export class MotionPass extends Pass {
  constructor(camera) {
    super(); this.camera = camera; this.strength = 1; this.have = false; this.prev = new THREE.Matrix4(); this.vp = new THREE.Matrix4(); this.pos = new THREE.Vector3(); this.p = new THREE.Vector3(); this.list = []; this.n = 0; this.seen = new Map(); this.stamp = 0; this.dt = 1 / 60;
    this.rt = new THREE.WebGLRenderTarget(4, 4, { type: THREE.HalfFloatType, depthBuffer: false, minFilter: THREE.NearestFilter, magFilter: THREE.NearestFilter });
    const inv = Array.from({ length: BOXES }, () => new THREE.Matrix4()), was = Array.from({ length: BOXES }, () => new THREE.Matrix4()), half = Array.from({ length: BOXES }, () => new THREE.Vector3());
    this.vel = new THREE.ShaderMaterial({
      uniforms: { tDepth: { value: null }, uInv: { value: new THREE.Matrix4() }, uPrev: { value: this.prev }, uN: { value: 0 }, uBI: { value: inv }, uBW: { value: was }, uBH: { value: half }, uK: { value: 0.5 }, uMax: { value: 0.04 }, uAspect: { value: 1.78 } },
      vertexShader: VERT, depthTest: false, depthWrite: false,
      fragmentShader: `
        uniform sampler2D tDepth; uniform mat4 uInv, uPrev, uBI[${BOXES}], uBW[${BOXES}]; uniform vec3 uBH[${BOXES}]; uniform int uN; uniform float uK, uMax, uAspect; varying vec2 vUv;
        void main() {
          float d = texture2D(tDepth, vUv).r; vec4 w = uInv * vec4(vUv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0); vec3 P = w.xyz / w.w; float own = 0.0;
          if (d < 0.99999) for (int i = 0; i < ${BOXES}; i++) {
            if (i >= uN) break;
            vec3 l = (uBI[i] * vec4(P, 1.0)).xyz;
            if (all(lessThan(abs(l), uBH[i]))) { P = (uBW[i] * vec4(l, 1.0)).xyz; own = 1.0; break; }
          }
          vec4 q = uPrev * vec4(P, 1.0); vec2 v = q.w > 0.05 ? (vUv - (q.xy / q.w * 0.5 + 0.5)) * uK : vec2(0.0);
          float s = length(v * vec2(uAspect, 1.0)); v *= min(1.0, uMax / max(s, 1e-6));
          gl_FragColor = vec4(v, 1.0 / max(w.w, 1e-6), own);
        }`,
    });
    this.blur = new THREE.ShaderMaterial({
      uniforms: { tColor: { value: null }, tVel: { value: this.rt.texture }, uPx: { value: new THREE.Vector2(1 / 1920, 1 / 1080) } }, vertexShader: VERT, depthTest: false, depthWrite: false,
      fragmentShader: `
        uniform sampler2D tColor, tVel; uniform vec2 uPx; varying vec2 vUv;
        void main() {
          vec4 c = texture2D(tColor, vUv), v0 = texture2D(tVel, vUv); vec2 v = v0.xy; float l0 = length(v / uPx);
          if (l0 < 0.8) { gl_FragColor = c; return; }
          float j = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5; vec3 a = min(c.rgb, vec3(24.0)); float n = 1.0;
          for (int i = 0; i < ${TAPS}; i++) {
            vec2 u = vUv + v * ((float(i) + 0.5 + j) / ${TAPS}.0 - 0.5); vec4 s = texture2D(tVel, u);
            // (something sharp in front, your car, must not be dragged over the road behind it)
            float ok = s.a > 0.5 && v0.a < 0.5 && length(s.xy / uPx) < l0 * 0.5 ? 0.0 : 1.0;
            a += min(texture2D(tColor, u).rgb, vec3(24.0)) * ok; n += ok;
          }
          gl_FragColor = vec4(a / n, c.a);
        }`,
    });
    this.q1 = new FullScreenQuad(this.vel); this.q2 = new FullScreenQuad(this.blur); this.m4 = new THREE.Matrix4(); this.q = new THREE.Quaternion(); this.e = new THREE.Euler(); this.one = new THREE.Vector3(1, 1, 1); this.v3 = new THREE.Vector3();
  }
  setSize(w, h) { this.rt.setSize(Math.max(2, w >> 1), Math.max(2, h >> 1)); this.blur.uniforms.uPx.value.set(1 / w, 1 / h); this.vel.uniforms.uAspect.value = w / h; this.have = false; }
  // Before each frame: the things that move by themselves. key: the thing; x, y, z: the middle of its box; h, pitch, roll: how it is turned; w, t, l: its size.
  begin(dt) { this.n = 0; this.stamp++; this.dt = dt; }
  add(key, x, y, z, h, w, t, l) {
    if (this.n >= BOXES) return;
    let r = this.seen.get(key); if (!r) this.seen.set(key, r = { now: new THREE.Matrix4(), was: new THREE.Matrix4(), s: -9 });
    const old = r.s === this.stamp - 1; r.was.copy(r.now); r.now.compose(this.v3.set(x, y, z), this.q.setFromEuler(this.e.set(0, h, 0)), this.one); if (!old) r.was.copy(r.now); r.s = this.stamp;
    const U = this.vel.uniforms, i = this.n++; U.uBI.value[i].copy(r.now).invert(); U.uBW.value[i].copy(r.was); U.uBH.value[i].set(w / 2 + 0.12, t / 2 + 0.08, l / 2 + 0.12);
    if (this.seen.size > 200) for (const [k, q] of this.seen) if (q.s < this.stamp - 2) this.seen.delete(k);
  }
  render(renderer, writeBuffer, readBuffer) {
    const U = this.vel.uniforms, depth = readBuffer.depthTexture, cam = this.camera;
    this.vp.multiplyMatrices(cam.projectionMatrix, cam.matrixWorldInverse); cam.getWorldPosition(this.p);
    const cut = !this.have || this.p.distanceToSquared(this.pos) > 25; if (cut) this.prev.copy(this.vp);
    U.tDepth.value = depth; U.uInv.value.copy(this.vp).invert(); U.uN.value = this.n;
    U.uK.value = this.strength * Math.min(1.2, (1 / 85) / Math.max(this.dt, 1 / 240));          // (the shutter is open 1/85 s, whatever the frame rate, so the blur looks the same at 30 and at 120)
    renderer.setRenderTarget(this.rt); this.q1.render(renderer);
    this.blur.uniforms.tColor.value = readBuffer.texture;
    renderer.setRenderTarget(this.renderToScreen ? null : writeBuffer); this.q2.render(renderer);
    this.prev.copy(this.vp); this.pos.copy(this.p); this.have = true;
  }
  dispose() { this.rt.dispose(); this.vel.dispose(); this.blur.dispose(); this.q1.dispose(); this.q2.dispose(); }
}
