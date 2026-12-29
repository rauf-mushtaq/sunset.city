// Soft shadows. A real shadow is sharp where the thing that throws it touches the ground and gets softer the further it falls, because the sun is a disc,
// not a point. Three's own filter blurs every shadow by the same couple of texels; this replaces it with one that works out the softness: a few
// reads of the shadow map round the point find how far away whatever is in the way is, and that distance (times the width of the sun) is how wide the
// second set of reads is spread. The reads lie on a spiral turned by a different angle at each pixel, so few of them are needed and no pattern shows.
//
// A wide spread over ground the sun hits at a slant would shade itself, so each read is compared with the depth the lit surface itself would have there
// (its slope in the shadow map, which is exact: it comes from the interpolated coordinates of the triangle).
//
// light.shadow.radius (which three does not use with this filter) carries the size of the light: how much of the map's width the edge spreads per unit of
// depth between the thing and its shadow. softLight() works it out.
import * as THREE from 'three';
import { Q } from './quality.js';

const TAPS = { ultra: [10, 22], high: [8, 14], medium: [5, 9], low: [4, 6] }[Q.name] || [6, 10];
export function installSoftShadows() {
  const C = THREE.ShaderChunk, a = C.shadowmap_pars_fragment.indexOf('#elif defined( SHADOWMAP_TYPE_PCF_SOFT )'), b = C.shadowmap_pars_fragment.indexOf('#elif defined( SHADOWMAP_TYPE_VSM )');
  if (a < 0 || b < 0) return;
  C.shadowmap_pars_fragment = C.shadowmap_pars_fragment.slice(0, a) + `#elif defined( SHADOWMAP_TYPE_PCF_SOFT )
      float ssT = 1.0 / shadowMapSize.x, ssMax = min(22.0 * ssT, shadowRadius * 0.45), ssR = clamp(shadowRadius * 0.12, 3.0 * ssT, 14.0 * ssT);
      vec3 ssX = dFdx(shadowCoord.xyz), ssY = dFdy(shadowCoord.xyz);
      float ssD = ssX.x * ssY.y - ssX.y * ssY.x;
      vec2 ssG = abs(ssD) > 1e-14 ? vec2(ssY.y * ssX.z - ssX.y * ssY.z, ssX.x * ssY.z - ssY.x * ssX.z) / ssD : vec2(0.0);
      float ssL = 0.05 / max(shadowRadius, 1e-4); ssG *= min(1.0, ssL / max(length(ssG), 1e-6));
      float ssA = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2831853, ssZ = 0.0, ssN = 0.0;
      for (int i = 0; i < ${TAPS[0]}; i++) {
        float f = float(i), an = f * 2.3999632 + ssA; vec2 o = vec2(cos(an), sin(an)) * sqrt((f + 0.5) / ${TAPS[0]}.0) * ssR;
        float d = unpackRGBAToDepth(textureLod(shadowMap, shadowCoord.xy + o, 0.0));
        if (d < shadowCoord.z + dot(ssG, o)) { ssZ += d; ssN += 1.0; }
      }
      if (ssN > 0.5) {
        float ssW = clamp((shadowCoord.z - ssZ / ssN) * shadowRadius, 1.25 * ssT, max(ssMax, 1.25 * ssT)), ssS = 0.0;
        for (int i = 0; i < ${TAPS[1]}; i++) {
          float f = float(i), an = f * 2.3999632 + ssA + 1.7; vec2 o = vec2(cos(an), sin(an)) * sqrt((f + 0.5) / ${TAPS[1]}.0) * ssW;
          ssS += step(shadowCoord.z + dot(ssG, o), unpackRGBAToDepth(textureLod(shadowMap, shadowCoord.xy + o, 0.0)));
        }
        shadow = ssS / ${TAPS[1]}.0;
      }
    ` + C.shadowmap_pars_fragment.slice(b);
}
// The softness of a light's shadows: `spread` metres of blur for each metre between the thing and where its shadow falls (the sun through a hazy sky is about 0.016).
export function softLight(light, spread = 0.016) {
  const c = light.shadow.camera; light.shadow.radius = (c.far - c.near) * spread / Math.max(1, c.right - c.left);
}

// The sun's shadow maps, one for each distance. The engine draws every tree and lamp post into all of them; here the far ones get only the buildings and the
// hills (layer 2), and are drawn every few frames, since nothing in them moves but the camera (with a margin round them for that). A jump of the camera
// brings them all up to date at once.
export class ShadowCascades {
  constructor(renderer, csm) {
    this.csm = csm; this.frame = 0; this.pos = new THREE.Vector3(1e9, 0, 0); this.dir = new THREE.Vector3(); this.p = new THREE.Vector3(); this.d = new THREE.Vector3(); this.cam = null;
    this.every = csm.lights.map((l, i) => (i === 0 ? 1 : i === 1 ? 2 : i + 1));
    csm.lights.forEach((l, i) => {
      l.shadow.autoUpdate = i === 0; l.shadow.needsUpdate = true;
      const own = l.shadow.updateMatrices.bind(l.shadow);
      l.shadow.updateMatrices = lt => { own(lt); if (this.cam) this.cam.layers.mask = i >= 2 ? 4 : this.mask; };
    });
    const sm = renderer.shadowMap, draw = sm.render;
    sm.render = (lights, scene, camera) => { this.cam = camera; this.mask = camera.layers.mask; try { draw.call(sm, lights, scene, camera); } finally { camera.layers.mask = this.mask; this.cam = null; } };
    this.fit();
  }
  // (after csm.updateFrustums(): the picture's shape changed)
  fit() {
    this.csm.lights.forEach((l, i) => {
      const c = l.shadow.camera; if (i) { const k = 1.12; c.left *= k; c.right *= k; c.top *= k; c.bottom *= k; c.updateProjectionMatrix(); }
      softLight(l); l.shadow.needsUpdate = true;
    });
  }
  update(camera) {
    this.csm.update(); this.frame++;
    camera.getWorldPosition(this.p); camera.getWorldDirection(this.d);
    const jump = this.p.distanceToSquared(this.pos) > 36 || this.d.dot(this.dir) < 0.97; if (jump) { this.pos.copy(this.p); this.dir.copy(this.d); }
    this.csm.lights.forEach((l, i) => { if (i && (jump || (this.frame + i) % this.every[i] === 0)) l.shadow.needsUpdate = true; });
    if (this.frame % 4 === 0) { this.pos.copy(this.p); this.dir.copy(this.d); }
  }
}
