// The wet road as a mirror. The street is drawn a second time from a camera the same distance under the road, looking up (which is exactly what a mirror
// lying on the ground shows), at a fraction of the size, and the wet asphalt and pavements read it back where their own reflected line of sight goes.
// So the towers, the sky, neon signs, police lights and the cars' own lamps all stand on their heads in the road, including what is off the
// top of the picture, which reflections taken from the picture itself (ssr.js) can never show. Rough, merely damp tarmac reads a blurred, stretched
// version of it and puddles a sharp one. Everything the far end of a reflection would not show is left out of the second drawing.
import * as THREE from 'three';
import { Q } from './quality.js';
import { withoutSSR } from './ssr.js';

const none = new THREE.DataTexture(new Uint8Array([0, 0, 0, 255]), 1, 1); none.needsUpdate = true;
export const MIRROR = { tex: { value: none }, vp: { value: new THREE.Matrix4() }, amt: { value: 0 }, y: { value: 0 } };
const SIZE = { ultra: 0.6, high: 0.5, medium: 0.34 }[Q.name] || 0, FAR = { ultra: 420, high: 300, medium: 170 }[Q.name] || 0;

export const HAS_MIRROR = SIZE > 0;

export class RoadMirror {
  constructor(renderer, scene, camera) {
    Object.assign(this, { renderer, scene, camera, enabled: true });
    this.rt = new THREE.WebGLRenderTarget(4, 4, { type: THREE.HalfFloatType, generateMipmaps: true, minFilter: THREE.LinearMipmapLinearFilter, magFilter: THREE.LinearFilter, samples: Q.name === 'medium' ? 0 : 2 });
    this.cam = new THREE.PerspectiveCamera(); this.v = new THREE.Vector3(); this.t = new THREE.Vector3(); this.pl = new THREE.Plane(); this.c4 = new THREE.Vector4(); this.q4 = new THREE.Vector4();
    this.bias = new THREE.Matrix4().set(0.5, 0, 0, 0.5, 0, 0.5, 0, 0.5, 0, 0, 0.5, 0.5, 0, 0, 0, 1);
  }
  setSize(w, h) { this.rt.setSize(Math.max(8, Math.round(w * SIZE)), Math.max(8, Math.round(h * SIZE))); }
  off() { MIRROR.amt.value = 0; }
  // y: the height of the road. thin(far): hides what is too far off to show in a reflection; returns a function that puts it back.
  render(y, wet, thin) {
    const cam = this.camera, m = this.cam, high = cam.position.y - y;
    if (!this.enabled || wet < 0.02 || high < 0.05 || high > 60) { MIRROR.amt.value = 0; return; }
    m.fov = cam.fov; m.aspect = cam.aspect; m.near = cam.near; m.far = cam.far; m.updateProjectionMatrix(); m.layers.mask = cam.layers.mask;
    m.position.set(cam.position.x, 2 * y - cam.position.y, cam.position.z);
    cam.getWorldDirection(this.t); this.t.y *= -1; this.t.add(m.position);
    this.v.set(0, 1, 0).applyQuaternion(cam.quaternion); m.up.set(-this.v.x, this.v.y, -this.v.z); m.lookAt(this.t); m.updateMatrixWorld(true);
    MIRROR.vp.value.copy(this.bias).multiply(m.projectionMatrix).multiply(m.matrixWorldInverse);
    // The near plane is laid along the road (Lengyel's oblique clipping), so nothing under it is drawn.
    this.pl.setFromNormalAndCoplanarPoint(this.v.set(0, 1, 0), this.t.set(0, y + 0.03, 0)).applyMatrix4(m.matrixWorldInverse);
    const c = this.c4.set(this.pl.normal.x, this.pl.normal.y, this.pl.normal.z, this.pl.constant), P = m.projectionMatrix.elements, q = this.q4;
    q.set((Math.sign(c.x) + P[8]) / P[0], (Math.sign(c.y) + P[9]) / P[5], -1, (1 + P[10]) / P[14]); c.multiplyScalar(2 / c.dot(q));
    P[2] = c.x; P[6] = c.y; P[10] = c.z + 1; P[14] = c.w; m.projectionMatrixInverse.copy(m.projectionMatrix).invert();
    const R = this.renderer, was = R.getRenderTarget(), auto = R.shadowMap.autoUpdate, back = thin(FAR);
    MIRROR.tex.value = none; MIRROR.amt.value = 0; R.shadowMap.autoUpdate = false;
    try { R.setRenderTarget(this.rt); R.clear(); withoutSSR(() => R.render(this.scene, m)); }
    finally { R.setRenderTarget(was); R.shadowMap.autoUpdate = auto; back(); }
    MIRROR.tex.value = this.rt.texture; MIRROR.amt.value = Math.min(1, wet * 1.5); MIRROR.y.value = y;
  }
}

// Gives a road or pavement material the mirror. The material's shader must already have the world position as vPdW (puddles(), city.js).
// at: the name of the varying the shader has the world position in.
export function attachMirror(mat, at = 'vPdW') {
  if (!SIZE) return mat;
  const prev = mat.onBeforeCompile, key = mat.customProgramCacheKey();
  mat.onBeforeCompile = (sh, r) => {
    prev.call(mat, sh, r);
    sh.uniforms.tMirror = MIRROR.tex; sh.uniforms.uMirVP = MIRROR.vp; sh.uniforms.uMirAmt = MIRROR.amt; sh.uniforms.uMirY = MIRROR.y;
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>
      uniform sampler2D tMirror; uniform mat4 uMirVP; uniform float uMirAmt, uMirY; float gMirK = 0.0;
      vec3 mirAt(vec3 P, vec3 r, float lod) { vec4 c = uMirVP * vec4(P + r * 9.0, 1.0); return min(textureLod(tMirror, clamp(c.xy / max(c.w, 0.01), 0.002, 0.998), lod).rgb, vec3(30.0)); }`)
      .replace('#include <lights_fragment_maps>', `#include <lights_fragment_maps>
      #if defined( USE_ENVMAP ) && defined( RE_IndirectSpecular )
      if (uMirAmt > 0.0) {
        gMirK = uMirAmt * (1.0 - smoothstep(0.7, 1.8, abs(${at}.y - uMirY))) * smoothstep(0.75, 0.5, material.roughness);
        if (gMirK > 0.0) {
          mat3 camR = transpose(mat3(viewMatrix));
          // (the grain of the tarmac only shivers the picture a little; the spread of a rough surface is made by reading it blurred, and taller than wide)
          vec3 mn = normalize(camR * mix(nonPerturbedNormal, geometryNormal, 0.22)), mr = reflect(-(camR * geometryViewDir), mn); mr.y = max(mr.y, 0.02);
          float mg = clamp((material.roughness - 0.03) * 1.6, 0.0, 1.0), lod = 0.3 + mg * 5.0; vec3 up = vec3(0.0, mg * 0.42, 0.0);
          vec3 mc = mirAt(${at}, mr, lod) * 0.4 + (mirAt(${at}, normalize(mr + up), lod) + mirAt(${at}, normalize(vec3(mr.x, max(mr.y - up.y * 0.5, 0.01), mr.z)), lod)) * 0.22 + mirAt(${at}, normalize(mr + up * 2.2), lod + 0.6) * 0.16;
          radiance = mix(radiance, mc * 1.25, gMirK);
          #ifdef USE_CLEARCOAT
          clearcoatRadiance = mix(clearcoatRadiance, mirAt(${at}, reflect(-(camR * geometryViewDir), normalize(camR * geometryClearcoatNormal)), 0.4 + material.clearcoatRoughness * 4.0), gMirK);
          #endif
        }
      }
      #endif`);
  };
  mat.customProgramCacheKey = () => key + '|mirror';
  return mat;
}
