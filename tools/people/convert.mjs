// Turns the people of the Microsoft Rocketbox library (MIT; FBX files) into plain .glb files for the game: one mesh, one material per picture set (body, head, helmet, opacity...),
// welded, the skeleton exactly as three.js reads it (every recorded move in assets/people depends on that). The surfaces are made afterwards (tools/people/dress.py).
//   node tools/people/convert.mjs <the library's Assets/Avatars folder> <output folder> [Name...]        (needs three@0.160 and @gltf-transform/core and /functions beside it)
import fs from 'fs'; import path from 'path';
console.warn = () => {};
globalThis.window = globalThis; globalThis.self = globalThis;
globalThis.document = { createElementNS: () => ({ addEventListener() {}, removeEventListener() {}, set src(v) { /* the pictures are not read here */ }, get src() { return ''; } }) };
const { FBXLoader } = await import('three/examples/jsm/loaders/FBXLoader.js'), THREE = await import('three');
const { Document, NodeIO } = await import('@gltf-transform/core'), { weld, prune } = await import('@gltf-transform/functions');
const [SRC, OUT, ...only] = process.argv.slice(2); fs.mkdirSync(OUT, { recursive: true });
const DROP = /pistol|shotgun|machinegun|rifle|weapon/i;                                                    // (the game has its own guns)
const all = ['Adults', 'Professions'].flatMap(d => fs.readdirSync(path.join(SRC, d)).map(n => [n, path.join(SRC, d, n, 'Export', n + '.fbx')])).filter(([n, f]) => fs.existsSync(f) && (!only.length || only.includes(n)));
for (const [name, file] of all) {
  const b = fs.readFileSync(file), g = new FBXLoader().parse(b.buffer.slice(b.byteOffset, b.byteOffset + b.length), ''); g.updateMatrixWorld(true);
  let mesh = null; g.traverse(o => { if (o.isSkinnedMesh && (!mesh || o.geometry.attributes.position.count > mesh.geometry.attributes.position.count)) mesh = o; }); if (!mesh) { console.log('NO MESH', name); continue; }
  const doc = new Document(), buf = doc.createBuffer(), scene = doc.createScene('AuxScene'), nodes = new Map(), clean = s => s.replace(/\s+/g, '_');
  const visit = (o, par) => { const n = doc.createNode(clean(o.name)); o.updateMatrix(); n.setTranslation(o.position.toArray()).setRotation(o.quaternion.toArray()).setScale(o.scale.toArray()); nodes.set(o, n); par.addChild(n); for (const c of o.children) if (c.isBone || c.isMesh || c.children.length || /^Bip01/.test(clean(c.name))) visit(c, n); };
  const top = doc.createNode('person'); scene.addChild(top); for (const c of g.children) visit(c, top);
  const G = mesh.geometry, mats = [].concat(mesh.material), at = (k, i, n) => { const a = G.attributes[k], o = []; for (let q = 0; q < n; q++) o.push(a.array[i * a.itemSize + q] ?? 0); return o; };
  const M = doc.createMesh(name), acc = (type, arr) => doc.createAccessor().setType(type).setArray(arr).setBuffer(buf), parts = new Map();
  const groups = G.groups.length ? G.groups : [{ start: 0, count: G.attributes.position.count, materialIndex: 0 }], kept = [];
  for (const q of groups) { const nm = clean((mats[q.materialIndex] || {}).name || 'body').replace(/^[a-z]+\d+_/i, '').toLowerCase(); if (DROP.test(nm)) continue; if (!parts.has(nm)) parts.set(nm, []); parts.get(nm).push(q); }
  for (const [nm, list] of parts) {
    const n = list.reduce((s, q) => s + q.count, 0), P = new Float32Array(n * 3), N = new Float32Array(n * 3), U = new Float32Array(n * 2), J = new Uint16Array(n * 4), W = new Float32Array(n * 4); let k = 0;
    for (const q of list) for (let i = q.start; i < q.start + q.count; i++, k++) {
      P.set(at('position', i, 3), k * 3); N.set(at('normal', i, 3), k * 3); const u = at('uv', i, 2); U[k * 2] = u[0]; U[k * 2 + 1] = u[1];
      const w = at('skinWeight', i, 4), s = w.reduce((a, c) => a + c, 0) || 1, j = at('skinIndex', i, 4); J.set(j.map((v, z) => (w[z] > 0 ? v : 0)), k * 4); W.set(w.map(v => v / s), k * 4);
    }
    const mat = doc.createMaterial(nm).setMetallicFactor(0).setRoughnessFactor(1); if (/opacity/.test(nm)) mat.setAlphaMode('MASK').setAlphaCutoff(0.5).setDoubleSided(true);
    M.addPrimitive(doc.createPrimitive().setMaterial(mat).setAttribute('POSITION', acc('VEC3', P)).setAttribute('NORMAL', acc('VEC3', N)).setAttribute('TEXCOORD_0', acc('VEC2', U)).setAttribute('JOINTS_0', acc('VEC4', J)).setAttribute('WEIGHTS_0', acc('VEC4', W))); kept.push(nm + ':' + n / 3);
  }
  const skin = doc.createSkin(), inv = new Float32Array(mesh.skeleton.bones.length * 16); mesh.skeleton.bones.forEach((bn, i) => { skin.addJoint(nodes.get(bn)); inv.set(mesh.skeleton.boneInverses[i].clone().multiply(mesh.bindMatrix).elements, i * 16); }); skin.setInverseBindMatrices(acc('MAT4', inv));
  nodes.get(mesh).setMesh(M).setSkin(skin); await doc.transform(weld({}), prune({ keepAttributes: true }));
  await new NodeIO().write(path.join(OUT, name + '.glb'), doc); console.log(name, kept.join(' '), 'bones', mesh.skeleton.bones.length, 'verts', M.listPrimitives().reduce((s, p) => s + p.getAttribute('POSITION').getCount(), 0));
}
