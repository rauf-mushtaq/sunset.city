# The surfaces of the game's many people (assets/folk): takes the plain models from convert.mjs and the library's full-size pictures, and makes a small finished .glb for each person, and
# "re-dressed" people: the same body in other clothes, another hair colour and another shade of skin (one picture each, beside the model: tools/people/README in the header of src/folk.js).
#   python -I tools/people/dress.py <plain models> <the library's Assets/Avatars> <output> [--looks N] <Name>...       (Python with bpy: Blender 4.4 or later; numpy, Pillow)
# As in tools/blender/people.py: soft shade in the sockets, folds and under the chin (Cycles), the weave and pores of the photographs turned into relief, and the shine from the original's own shine.
import bpy, sys, os, io, json, struct, glob, hashlib, re
import numpy as np
from PIL import Image
a = sys.argv[1:]; LOOKS = 0
if '--looks' in a: i = a.index('--looks'); LOOKS = int(a[i + 1]); del a[i:i + 2]
RAW, LIB, OUT, WHO = a[0], a[1], a[2], a[3:]; os.makedirs(OUT, exist_ok=True)
C, N, H = 1024, 512, 512                                                                               # (colour, relief, hair and other cut-outs: pixels)

def glb(path): b = open(path, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; return json.loads(b[20:20 + n]), b[20 + n + 8:]
def arr(im, size=None, mode='RGB'): im = im.convert(mode); im = im if size is None or im.size == (size, size) else im.resize((size, size), Image.LANCZOS); return np.asarray(im, np.float32) / 255
def pic(x, size=None): im = Image.fromarray((np.clip(x, 0, 1) * 255 + .5).astype(np.uint8)); return im if size is None or im.size == (size, size) else im.resize((size, size), Image.LANCZOS)
def f32(x, size): return np.asarray(Image.fromarray(x.astype(np.float32), 'F').resize((size, size), Image.BICUBIC), np.float32)
def blur(x, s): n = x.shape[0]; k = max(8, int(n / s)); im = Image.fromarray(x.astype(np.float32), 'F'); return np.asarray(im.resize((k, k), Image.BOX if k < n else Image.BICUBIC).resize((n, n), Image.BICUBIC), np.float32)
LUM = np.array([.3, .59, .11], np.float32)

def bakes(path, size=512):
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; bpy.ops.import_scene.gltf(filepath=path); me = [o for o in bpy.data.objects if o.type == 'MESH' and len(o.data.vertices) > 500]
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 20; sc.cycles.use_denoising = False; sc.world = bpy.data.worlds.new('w'); sc.world.light_settings.distance = 30 if max(me[0].dimensions) > 10 else .3
    sc.render.bake.margin = 8; sc.render.threads_mode = 'FIXED'; sc.render.threads = 1; out = {}
    for o in me:
        c = o.data.color_attributes.new('eye', 'FLOAT_COLOR', 'POINT'); g = {v.index for v in o.vertex_groups if v.name in ('Bip01_LEye', 'Bip01_REye')}
        for v in o.data.vertices: e = sum(w.weight for w in v.groups if w.group in g); c.data[v.index].color = (e, e, e, 1)
    mats = {s.material for o in me for s in o.material_slots if s.material}; ims = {}
    for m in mats: nt = m.node_tree; im = bpy.data.images.new('b_' + m.name, size, size, float_buffer=True); n = nt.nodes.new('ShaderNodeTexImage'); n.image = im; nt.nodes.active = n; ims[m.name.split('.')[0]] = im
    def bake(kind):
        bpy.ops.object.select_all(action='DESELECT')
        for o in me: o.select_set(True)
        bpy.context.view_layer.objects.active = me[0]; bpy.ops.object.bake(type=kind); return {k: np.array(im.pixels[:], np.float32).reshape(size, size, 4)[::-1, :, 0].copy() for k, im in ims.items()}
    out['shade'] = bake('AO')
    for m in mats: nt = m.node_tree; e = nt.nodes.new('ShaderNodeEmission'); at = nt.nodes.new('ShaderNodeAttribute'); at.attribute_name = 'eye'; nt.links.new(at.outputs['Color'], e.inputs['Color']); nt.links.new(e.outputs[0], next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL').inputs['Surface'])
    out['eye'] = bake('EMIT'); sc.cycles.samples = 1; PART = [r'Hand|Finger', r'Forearm', r'UpperArm', r'Foot|Toe', r'Calf', r'Thigh', r'Neck|Head|Jaw|Lip|Eye|Cheek|Nose|Mouth|Tongue|Caninus|Mass', r'Pelvis', r'Spine|Clavicle']; best = {k: np.full((size, size), .02, np.float32) for k in ims}; out['part'] = {k: np.full((size, size), 8, np.uint8) for k in ims}
    for i, rx in enumerate(PART):                                                                      # (which part of the body each bit of the pictures is on)
        for o in me:
            c = o.data.color_attributes['eye']; g = {v.index for v in o.vertex_groups if re.search(rx, v.name)}
            for v in o.data.vertices: e = sum(w.weight for w in v.groups if w.group in g); c.data[v.index].color = (e, e, e, 1)
        for k, x in bake('EMIT').items(): w = x > best[k]; best[k][w] = x[w]; out['part'][k][w] = i
    return out

def find(who, n, kind):
    d = [q for q in glob.glob(f'{LIB}/*/{who}/Textures/*') if q.lower().endswith(('.tga', '.png', '.jpg', '.jpeg'))]; b = lambda q: os.path.basename(q).lower().split('.')[0]
    n = {'a_head': 'head'}.get(n, n)
    for want in (f'_{n}_{kind}', f'_{n}_opacity_{kind}'):
        for q in sorted(d, key=len):
            if b(q).split('_', 1)[1:] and ('_' + b(q).split('_', 1)[1]).startswith(want): return Image.open(q).transpose(Image.FLIP_TOP_BOTTOM)          # (the game's files hold their pictures the other way up)
    return None

# ---- Colours ---------------------------------------------------------------------------------------------------------------------------------------------------
def lab(c):
    c = np.where(c > .04045, ((c + .055) / 1.055) ** 2.4, c / 12.92) @ np.array([[.4124, .2126, .0193], [.3576, .7152, .1192], [.1805, .0722, .9505]], np.float32); c = c / np.array([.9505, 1, 1.089], np.float32)
    f = np.where(c > .008856, np.cbrt(c), 7.787 * c + 16 / 116); return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)
def rgb(l):
    y = (l[..., 0] + 16) / 116; f = np.stack([y + l[..., 1] / 500, y, y - l[..., 2] / 200], -1); c = np.where(f > .2069, f ** 3, (f - 16 / 116) / 7.787) * np.array([.9505, 1, 1.089], np.float32)
    c = c @ np.array([[3.2406, -.9689, .0557], [-1.5372, 1.8758, -.2040], [-.4986, .0415, 1.0570]], np.float32); c = np.clip(c, 0, 1); return np.where(c > .0031308, 1.055 * c ** (1 / 2.4) - .055, 12.92 * c)
def hexlab(h): return lab(np.array([[int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]], np.float32))[0]
# What people really wear: tops and bottoms in quiet colours, and a few loud ones.
TOPS = [hexlab(h) for h in 'e8e4da 2b2f36 6f1d24 27405e 55604a c9b28a 8d9299 3f6c74 7d5a3c a9402f d8c24a 4a3a5e f0eee9 1b1c1f 98a88c 5b7fa6 b56a7e 34503c c97b3a 6b6f78'.split()]
LOWS = [hexlab(h) for h in '1f2a3e 26272b 4a5566 6e6250 3a2f28 8f8468 2f3a2c 55575c b9ad94 41506b'.split()]
HAIR = [hexlab(h) for h in '17130f 2c1d14 4a2f1d 6b4526 94683a b98f55 8a3f1e 8d8a86 55524f 23201f'.split()]
def clusters(l, m, k=5, seed=1):
    """the few colours that clothes are made of: where each is (soft), and how much of the clothes it covers"""
    r = np.random.default_rng(seed); q = l[m > .5]; q = q[r.integers(0, len(q), min(len(q), 9000))] * np.array([.6, 1.4, 1.4], np.float32); c = [q[r.integers(len(q))]]
    for _ in range(k - 1): d = np.min([((q - x) ** 2).sum(1) for x in c], 0); c.append(q[r.choice(len(q), p=d / d.sum())] if d.sum() > 0 else c[0])
    c = np.array(c)
    for _ in range(14): w = ((q[:, None] - c[None]) ** 2).sum(2).argmin(1); c = np.array([q[w == i].mean(0) if (w == i).any() else c[i] for i in range(k)])
    d = ((l[:, :, None] * np.array([.6, 1.4, 1.4], np.float32) - c[None, None]) ** 2).sum(3); s = np.exp(-(d - d.min(2, keepdims=True)) / 90); s /= s.sum(2, keepdims=True); s = np.stack([blur(s[..., i], 2.2) for i in range(k)], 2); s /= s.sum(2, keepdims=True)
    c = c / np.array([.6, 1.4, 1.4], np.float32); own = np.array([(s[..., i] * m).sum() for i in range(k)])
    for i in range(k):                                                                                 # (two shades of one cloth are one cloth)
        for q in range(i):
            if own[q] > 0 and own[i] > 0 and np.linalg.norm((c[i] - c[q]) * np.array([.8, 1, 1])) < 21: c[q] = (c[q] * own[q] + c[i] * own[i]) / (own[q] + own[i]); own[q] += own[i]; own[i] = 0; s[..., q] += s[..., i]; s[..., i] = 0; c[i] = 999; break
    return c, s, np.array([(s[..., i] * m).sum() / max(1, m.sum()) for i in range(k)])
SUITS = [hexlab(h) for h in '1f2a3e 26272b 4a5566 3a2f28 6b6f78 2f3a45 55575c 8d8476 1b1c1f 5a4a52'.split()]
SCRUBS = [hexlab(h) for h in '2f6f73 1f3a5f 5f8f86 6d2433 7fa3bd 4a5a3c 3b3f63 e8ebea'.split()]
SHIRT = [hexlab(h) for h in 'e8ecf0 a9c0d8 d8c7cf 2b2f36 b9c8b4 e6dcc4'.split()]
def put(l, frm, to, w, keep=.9):
    """the same cloth in another colour: its light and dark stay, a little gentler on a dark cloth"""
    k = np.clip(.55 + to[0] / 110, .6, 1.25); n = np.stack([to[0] + (l[..., 0] - frm[0]) * k * keep, to[1] + (l[..., 1] - frm[1]) * .6, to[2] + (l[..., 2] - frm[2]) * .6], -1); return l + (n - l) * w[..., None]

def surface(who, n, K):
    c = find(who, n, 'color'); g = find(who, n, 'normal'); sp = find(who, n, 'specular'); S = 2048 if n in ('body', 'head') else 1024
    if c is None: return None
    c = arr(c, S); shade = f32(K['shade'].get(n, np.ones((8, 8), np.float32)), S); shade = np.where(shade <= .001, 1, .3 + .7 * np.clip(shade, 0, 1)); eye = np.clip(f32(K['eye'][n], S), 0, 1) if n == 'head' else np.zeros((S, S), np.float32)
    lum = c @ LUM; r, gg, b = c[..., 0], c[..., 1], c[..., 2]; tan = (r > 1.13 * gg) & (gg > b * .95) & (r - b > .3 * lum) & (r - b < .6) & (lum > (.1 if n == 'head' else .15)); skin = np.clip(blur(tan * 1.0, 24) * 1.4 - .2, 0, 1) if n in ('head', 'body') else lum * 0
    fine = np.clip(lum - blur(lum, 10 * S / 2048), -.12, .12); k = (5.0 * (1 - skin) + 2.2 * skin) * (1 - eye) * S / 2048; dx, dy = (np.roll(fine, -1, 1) - np.roll(fine, 1, 1)) * k, (np.roll(fine, -1, 0) - np.roll(fine, 1, 0)) * k
    nm = arr(g, S) * 2 - 1 if g is not None else np.dstack([lum * 0, lum * 0, lum * 0 + 1]); nm[..., 1] *= SIGN; nm[..., 0] -= dx; nm[..., 1] += dy; nm[..., :2] *= (1 - .7 * eye)[..., None]; nm /= np.linalg.norm(nm, axis=2, keepdims=True) + 1e-6
    s = arr(sp, S).mean(2) if sp is not None else lum * 0 + .2; rough = np.clip(.96 - .75 * s, .45, 1) * (1 - skin) + np.clip(.66 - .55 * s, .36, .72) * skin; rough = rough * (1 - eye) + .1 * eye
    return dict(c=c, shade=shade, eye=eye, skin=skin, tan=tan, lum=lum, nm=nm, orm=np.stack([shade, rough, rough * 0], 2))
def finish(c, T):
    c = c * (1 - .35 * (1 - T['shade']))[..., None]; grey = (c @ LUM)[..., None]; ey = (grey * .45 + c * .55) * (.62 * (.45 + .55 * T['shade']))[..., None]; return c * (1 - T['eye'][..., None]) + ey * T['eye'][..., None]
SIGN = -1.0

def hairline(T):                                                                                        # (the hair painted on the head: what is not skin, not an eye, and near the colour most of that is)
    m = np.clip(1 - T['skin'] * 1.6, 0, 1) * (1 - np.clip(T['eye'] * 3, 0, 1)) * (T['lum'] < .75); l = lab(T['c'])
    if m.sum() < 9000: return None, None, l
    q = l[m > .6]; mid = np.median(q, 0) if len(q) > 500 else None
    if mid is None: return None, None, l
    d = np.sqrt((((l - mid) * np.array([.5, 1.2, 1.2], np.float32)) ** 2).sum(2)); return mid, blur(m * np.clip(1.6 - d / 16, 0, 1), 3), l

def build(who):
    j, B = glb(f'{RAW}/{who}.glb'); K = bakes(f'{RAW}/{who}.glb'); T = {}; ims = []; tx = []; key = lambda m: m['name']
    def add(im, q): o = io.BytesIO(); im.save(o, 'WEBP', quality=q, method=6, alpha_quality=88); ims.append(o.getvalue()); tx.append({'extensions': {'EXT_texture_webp': {'source': len(ims) - 1}}, 'sampler': 0}); return len(tx) - 1
    cut = {}
    for m in j['materials']:
        n = key(m); p = m.setdefault('pbrMetallicRoughness', {}); p.update(metallicFactor=0, roughnessFactor=1)
        if 'opacity' in n or n in ('glasses', 'mask'):
            c = find(who, n, 'color')
            if c is None: continue
            if n != 'opacity' and 'A' not in c.mode: p['baseColorTexture'] = {'index': add(pic(arr(c, 256)), 80)}; continue
            cut[n] = arr(c, H, 'RGBA'); p['baseColorTexture'] = {'index': add(pic(cut[n]), 80)}; m.update(alphaMode='MASK', alphaCutoff=.5, doubleSided=True); continue
        q = surface(who, n, K)
        if q is None: print('  no pictures for', who, n); continue
        big = n in ('body', 'head', 'a_head'); T[n] = q; p['baseColorTexture'] = {'index': add(pic(finish(q['c'], q), C if big else H), 78)}
        m['normalTexture'] = {'index': add(pic(q['nm'] * .5 + .5, N if big else 256), 82)}; p['metallicRoughnessTexture'] = {'index': add(pic(q['orm'], 256), 80)}; m['occlusionTexture'] = {'index': p['metallicRoughnessTexture']['index'], 'strength': 1.0}
        if n == 'a_head': m['name'] = 'head'
    off = len(B); body = B + b'\0' * (-len(B) % 4); j['images'] = []
    for b in ims: j['bufferViews'].append({'buffer': 0, 'byteOffset': len(body), 'byteLength': len(b)}); j['images'].append({'mimeType': 'image/webp', 'bufferView': len(j['bufferViews']) - 1}); body += b + b'\0' * (-len(b) % 4)
    j['textures'] = tx; j['samplers'] = [{'magFilter': 9729, 'minFilter': 9987, 'wrapS': 10497, 'wrapT': 10497}]; j['extensionsUsed'] = sorted({*j.get('extensionsUsed', []), 'EXT_texture_webp'}); j['buffers'] = [{'byteLength': len(body)}]
    h = json.dumps(j, separators=(',', ':')).encode(); h += b' ' * (-len(h) % 4); open(f'{OUT}/{who}.glb', 'wb').write(struct.pack('<4sII', b'glTF', 2, 28 + len(h) + len(body)) + struct.pack('<I4s', len(h), b'JSON') + h + struct.pack('<I4s', len(body), b'BIN\0') + body)
    T['part'] = K['part']['body']; looks = [redress(who, i, T, cut) for i in range(LOOKS)]; print('PERSON', who, len(body) // 1024, 'KB', '+'.join(looks), [m['name'] for m in j['materials']], flush=True)

# ---- The same body as somebody else ------------------------------------------------------------------------------------------------------------------------------
def redress(who, i, T, cut):
    r = np.random.default_rng(int(hashlib.md5(f'{who}{i}'.encode()).hexdigest()[:8], 16)); bt, hd = T['body'], T.get('head') or T['a_head']; small = lambda x: np.asarray(pic(x, C), np.float32) / 255 if x.ndim == 3 else f32(x, C)
    B = {k: small(v) for k, v in bt.items() if k in ('c', 'shade', 'eye', 'skin', 'lum')}; D = {k: small(v) for k, v in hd.items() if k in ('c', 'shade', 'eye', 'skin', 'lum')}
    lb = lab(B['c']); cloth = np.clip(1 - B['skin'] * 1.5, 0, 1); used = blur((B['lum'] > .012) * 1.0, 3)
    part = np.asarray(Image.fromarray(T['part']).resize((C, C), Image.NEAREST)); tan = blur(small(bt['tan'] * 1.0), 6); face = np.median(lab(D['c'])[D['skin'] > .8], 0) if (D['skin'] > .8).any() else np.array([60, 14, 18]); near = np.sqrt((((lb - face) * np.array([.45, 1.3, 1.3], np.float32)) ** 2).sum(2)); on = B['lum'] > .02; sk = np.zeros((C, C), np.float32)
    for q in range(9):                                                                                 # (bare skin, part by part: a cream jumper is as pale as an arm, but a sleeve is cloth all over)
        z = (part == q) & on
        if z.sum() < 200: continue
        bare = (tan[z] > .5).mean(); ok = np.clip(1.7 - near / 15, 0, 1) if q == 8 or q == 7 else np.clip(2.4 - near / 14, 0, 1); sk = np.where(part == q, np.clip(tan * 1.5 - .3, 0, 1) * ok * (1 if bare > (.45 if q in (1, 2, 4, 5) else .25) or (q in (7, 8) and bare > .03) else 0), sk)
    B['skin'] = np.clip(blur(sk, 5) * 1.3 - .1, 0, 1); cloth = np.clip(1 - B['skin'] * 1.5, 0, 1); legs = (part >= 3) & (part <= 5) | (part == 7)
    mid, w, cover = clusters(lb, cloth * (used > .5), 5, 3 + i); order = np.argsort(-cover); taken = []; ys = np.linspace(0, 1, C)[:, None] * np.ones((1, C))
    for z, c in enumerate(order):
        if cover[c] < .05: break
        m = mid[c]; grey = np.hypot(m[1], m[2]) < 5; foot = (w[..., c] * (part == 3) * on).sum() > .45 * (w[..., c] * on).sum()
        if foot or z > 1 and grey and (m[0] < 22 or m[0] > 82): continue                                      # (black shoes and belts, white collars and soles stay)
        low = (w[..., c] * cloth * legs * on).sum() > .5 * (w[..., c] * cloth * on).sum(); pal = SCRUBS if 'Medical' in who else (SUITS if m[0] < 55 else SHIRT) if 'Business' in who else LOWS if low else TOPS; pick = [p for p in pal if np.linalg.norm(p - m) > 22 and all(np.linalg.norm(p - t) > 14 for t in taken)] or pal; to = pick[r.integers(len(pick))]; taken.append(to)
        if to[0] - m[0] > 45: to = np.array([m[0] + 45, to[1], to[2]], np.float32)                      # (a black cloth has no folds to show in white)
        lb = put(lb, m, to, w[..., c] * cloth)
    # Skin: a shade lighter or darker, the same on the face and the hands.
    dl = float(r.uniform(-13, 9)); sm = np.median(lab(D['c'])[D['skin'] > .8], 0) if (D['skin'] > .8).any() else np.array([60, 14, 18]); dl = float(np.clip(sm[0] + dl, 30, 76) - sm[0]); da, db = -dl * .03 + r.uniform(-1, 1), dl * .02 + r.uniform(-1.5, 1.5)
    tone = lambda l, s: l + np.stack([dl * np.clip(l[..., 0] / max(20, sm[0]), .3, 1.15), da + 0 * l[..., 0], db + 0 * l[..., 0]], -1) * (s * 1.0)[..., None]
    lb = tone(lb, np.clip(B['skin'] * 1.3, 0, 1)); hm, hw, lh = hairline(D); lh = tone(lh, np.clip(D['skin'] * 1.3, 0, 1) * (1 - np.clip(D['eye'] * 3, 0, 1)))
    out = Image.new('RGBA' if 'opacity' in cut else 'RGB', (C, 2 * C + (H if 'opacity' in cut else 0)))
    if hm is not None:
        pick = [h for h in HAIR if np.linalg.norm(h - hm) > 12]; to = pick[r.integers(len(pick))]
        if to[0] - hm[0] > 26: to = np.array([hm[0] + 26, to[1], to[2]], np.float32)
        lh = put(lh, hm, to, np.clip(hw, 0, 1), 1.0)
        if 'opacity' in cut: o = cut['opacity'].copy(); lo = lab(o[..., :3]); d = np.sqrt((((lo - hm) * np.array([.4, 1.2, 1.2], np.float32)) ** 2).sum(2)); o[..., :3] = rgb(put(lo, hm, to, np.clip(1.8 - d / 16, 0, 1), 1.0)); cut = {**cut, 'opacity': o}
    out.paste(pic(finish(rgb(lb), B)), (0, 0)); out.paste(pic(finish(rgb(lh), D)), (0, C))
    if 'opacity' in cut: out.paste(pic(cut['opacity']), (0, 2 * C))
    f = f'{OUT}/{who}_{"bcdefgh"[i]}.webp'; out.save(f, 'WEBP', quality=70, method=6, alpha_quality=88); return f'{os.path.getsize(f) // 1024}KB'
if __name__ == '__main__':
    for w in WHO: build(w)
