"""Sunset City's interiors: real furniture and surfaces from Poly Haven (polyhaven.com, all CC0: free for any use, nothing to agree to),
made into Unreal assets by the editor without opening a window (the one-click script runs it: SunsetCity.ps1, Install-Interiors).

What it does, in the editor (run_in_unreal):
  1. Imports a probe (a box 3 m by 0.5 m by 1 m) to find how the editor turns glTF's axes into Unreal's, so that what is made here comes out
     in Unreal exactly as laid out (Unreal: x forward, y right, z up, in cm).
  2. Each model in interiors.json: its Poly Haven glTF, every part of it baked into one mesh (one Unreal static mesh), turned to face +x,
     its feet at its origin (the middle of its bottom), and imported into /Game/SunsetCity/Interiors/Models.
  3. Each room's walls, floor, ceiling and fittings (boxes and drums, from interiors.json) as glTF meshes with Poly Haven's surfaces at their
     real size (the texture coordinates are in the world, so one wall runs on into the next), imported into /Game/SunsetCity/Interiors/Rooms.
  4. Lists what it made in the project's Saved\\SunsetCityInteriors.txt (name=asset path), which the game reads.

The geometry work is plain Python (no Unreal) so it can be tried anywhere: python3 sunset_interiors.py selftest | measure | build.
"""
import json
import math
import os
import random
import shutil
import struct
import sys
import zlib

# ---------------------------------------------------------------------------------------------------------------------------- the axes

class Axes:
    """How the importer turns glTF (metres, y up) into Unreal (cm, z up): unreal[i] = scale * sign[i] * gltf[src[i]]."""

    def __init__(self, src=(0, 2, 1), sign=(1, 1, 1), scale=100.0):
        self.src = tuple(src)
        self.sign = tuple(sign)
        self.scale = float(scale)

    def to_ue(self, g):
        return [self.scale * self.sign[i] * g[self.src[i]] for i in range(3)]

    def to_gltf(self, u):
        g = [0.0, 0.0, 0.0]
        for i in range(3):
            g[self.src[i]] = u[i] / (self.scale * self.sign[i])
        return g

    def dir_to_ue(self, g):
        return [self.sign[i] * g[self.src[i]] for i in range(3)]

    def dir_to_gltf(self, u):
        g = [0.0, 0.0, 0.0]
        for i in range(3):
            g[self.src[i]] = u[i] * self.sign[i]
        return g

    def det(self):
        """+1 or -1: the sign of the matrix from Unreal's numbers to glTF's (a mirror turns faces inside out unless their corners are swapped)."""
        p = list(self.src)
        parity = 1
        for i in range(3):
            for j in range(i + 1, 3):
                if p[i] > p[j]:
                    parity = -parity
        return parity * self.sign[0] * self.sign[1] * self.sign[2]

    def describe(self):
        names = "xyz"
        return " ".join("ue.%s=%s%s" % (names[i], "-" if self.sign[i] < 0 else "+", names[self.src[i]]) for i in range(3)) + " scale=%g" % self.scale

    @staticmethod
    def from_probe(lo, hi):
        """From the imported probe's bounding box (Unreal cm): the probe is glTF x 0..3, y 0..0.5, z 0..1 (metres)."""
        ext = [hi[i] - lo[i] for i in range(3)]
        big = max(ext)
        if big <= 0:
            raise ValueError("the probe came in empty")
        scale = big / 3.0
        want = {0: 3.0, 1: 0.5, 2: 1.0}
        src = [None, None, None]
        for i in range(3):
            r = ext[i] / scale
            j = min(want, key=lambda k: abs(want[k] - r))
            if abs(want[j] - r) > 0.08 * want[j]:
                raise ValueError("the probe's size came in wrong (%s)" % ext)
            src[i] = j
        if sorted(src) != [0, 1, 2]:
            raise ValueError("the probe's axes could not be told apart (%s)" % ext)
        sign = [1 if abs(hi[i]) >= abs(lo[i]) else -1 for i in range(3)]
        return Axes(src, sign, scale)


# ---------------------------------------------------------------------------------------------------------------------------- matrices

def mat_identity():
    return [1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0]


def mat_mul(a, b):
    # column-major 4x4, as glTF: r = a * b
    r = [0.0] * 16
    for c in range(4):
        for rr in range(4):
            r[c * 4 + rr] = sum(a[k * 4 + rr] * b[c * 4 + k] for k in range(4))
    return r


def mat_trs(t, q, s):
    x, y, z, w = q
    xx, yy, zz = x * x, y * y, z * z
    xy, xz, yz, wx, wy, wz = x * y, x * z, y * z, w * x, w * y, w * z
    r = [1 - 2 * (yy + zz), 2 * (xy + wz), 2 * (xz - wy),
         2 * (xy - wz), 1 - 2 * (xx + zz), 2 * (yz + wx),
         2 * (xz + wy), 2 * (yz - wx), 1 - 2 * (xx + yy)]
    return [r[0] * s[0], r[1] * s[0], r[2] * s[0], 0.0,
            r[3] * s[1], r[4] * s[1], r[5] * s[1], 0.0,
            r[6] * s[2], r[7] * s[2], r[8] * s[2], 0.0,
            t[0], t[1], t[2], 1.0]


def node_matrix(n):
    if "matrix" in n:
        return [float(v) for v in n["matrix"]]
    return mat_trs(n.get("translation", [0, 0, 0]), n.get("rotation", [0, 0, 0, 1]), n.get("scale", [1, 1, 1]))


def apply_point(m, p):
    return [m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12],
            m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
            m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]]


def normal_matrix(m):
    """The inverse transpose of the 3x3 part (rows), and its determinant."""
    a, b, c = m[0], m[4], m[8]
    d, e, f = m[1], m[5], m[9]
    g, h, i = m[2], m[6], m[10]
    det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g)
    if abs(det) < 1e-20:
        return [[1, 0, 0], [0, 1, 0], [0, 0, 1]], 1.0
    inv = [[(e * i - f * h) / det, (c * h - b * i) / det, (b * f - c * e) / det],
           [(f * g - d * i) / det, (a * i - c * g) / det, (c * d - a * f) / det],
           [(d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det]]
    # transpose of the inverse
    return [[inv[0][0], inv[1][0], inv[2][0]], [inv[0][1], inv[1][1], inv[2][1]], [inv[0][2], inv[1][2], inv[2][2]]], det


def unit(v):
    l = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    return [v[0] / l, v[1] / l, v[2] / l] if l > 1e-12 else [0.0, 0.0, 1.0]


# ---------------------------------------------------------------------------------------------------------------------------- reading glTF

_COMP = {5120: ("b", 1, 127.0), 5121: ("B", 1, 255.0), 5122: ("h", 2, 32767.0), 5123: ("H", 2, 65535.0), 5125: ("I", 4, None), 5126: ("f", 4, None)}
_COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


class Gltf:
    def __init__(self, path):
        self.path = path
        self.dir = os.path.dirname(os.path.abspath(path))
        with open(path, "rb") as f:
            data = f.read()
        self.glb_bin = None
        if data[:4] == b"glTF":
            length = struct.unpack_from("<I", data, 8)[0]
            off = 12
            self.j = None
            while off < length:
                clen, ctype = struct.unpack_from("<II", data, off)
                chunk = data[off + 8: off + 8 + clen]
                if ctype == 0x4E4F534A:
                    self.j = json.loads(chunk.decode("utf-8"))
                elif ctype == 0x004E4942:
                    self.glb_bin = chunk
                off += 8 + clen
        else:
            self.j = json.loads(data.decode("utf-8"))
        self.buffers = []
        for b in self.j.get("buffers", []):
            uri = b.get("uri")
            if uri is None:
                self.buffers.append(self.glb_bin)
            elif uri.startswith("data:"):
                import base64
                self.buffers.append(base64.b64decode(uri.split(",", 1)[1]))
            else:
                with open(os.path.join(self.dir, _unquote(uri)), "rb") as f:
                    self.buffers.append(f.read())

    def accessor(self, index):
        """The accessor's values as a list of tuples (floats for normalised integers)."""
        a = self.j["accessors"][index]
        if "sparse" in a:
            raise ValueError("sparse accessors are not handled")
        fmt, size, norm = _COMP[a["componentType"]]
        n = _COUNT[a["type"]]
        count = a["count"]
        if "bufferView" not in a:
            return [tuple([0.0] * n)] * count
        bv = self.j["bufferViews"][a["bufferView"]]
        buf = self.buffers[bv["buffer"]]
        base = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        stride = bv.get("byteStride", 0) or size * n
        out = []
        unpack = struct.Struct("<" + fmt * n).unpack_from
        scale = norm if (a.get("normalized") and norm) else None
        for k in range(count):
            v = unpack(buf, base + k * stride)
            if scale:
                v = tuple(max(-1.0, x / scale) for x in v)
            out.append(v)
        return out


def _unquote(uri):
    try:
        from urllib.parse import unquote
        return unquote(uri)
    except Exception:
        return uri


# ---------------------------------------------------------------------------------------------------------------------------- merging a model

class Prim:
    """Triangles with one material: positions, normals, uvs (lists of lists), indices."""

    def __init__(self, material):
        self.material = material
        self.pos, self.nrm, self.uv, self.idx = [], [], [], []

    def add(self, pos, nrm, uv, idx):
        base = len(self.pos)
        self.pos.extend(pos)
        self.nrm.extend(nrm)
        self.uv.extend(uv)
        self.idx.extend(i + base for i in idx)


def load_model(path, node_filter=None, drop=()):
    """Every triangle of the glTF's default scene, node transforms baked in, grouped by material. Returns (gltf, {material: Prim}).
    drop: parts of material names to leave out (a picture's glass, which comes in as a solid sheet over the picture)."""
    g = Gltf(path)
    j = g.j
    prims = {}
    mats = j.get("materials", [])
    gone = set(k for k, m in enumerate(mats) if any(d.lower() in m.get("name", "").lower() for d in drop))
    scene = j.get("scenes", [{}])[j.get("scene", 0)] if j.get("scenes") else {"nodes": list(range(len(j.get("nodes", []))))}
    want = node_filter.lower() if node_filter else None

    def visit(ni, parent, keep):
        n = j["nodes"][ni]
        m = mat_mul(parent, node_matrix(n))
        here = keep or (want is not None and want in n.get("name", "").lower())
        if "mesh" in n and (want is None or here):
            nm, det = normal_matrix(m)
            for p in j["meshes"][n["mesh"]]["primitives"]:
                if p.get("mode", 4) != 4 or p.get("material", -1) in gone:
                    continue
                at = p["attributes"]
                pos = [apply_point(m, v) for v in g.accessor(at["POSITION"])]
                count = len(pos)
                idx = [int(i[0]) for i in g.accessor(p["indices"])] if "indices" in p else list(range(count))
                if det < 0:          # (a mirrored node: swap two corners so the faces still face out)
                    for t in range(0, len(idx) - 2, 3):
                        idx[t + 1], idx[t + 2] = idx[t + 2], idx[t + 1]
                if "NORMAL" in at:
                    nrm = []
                    for v in g.accessor(at["NORMAL"]):
                        nrm.append(unit([nm[0][0] * v[0] + nm[0][1] * v[1] + nm[0][2] * v[2],
                                         nm[1][0] * v[0] + nm[1][1] * v[1] + nm[1][2] * v[2],
                                         nm[2][0] * v[0] + nm[2][1] * v[1] + nm[2][2] * v[2]]))
                else:
                    nrm = flat_normals(pos, idx)
                uv = [list(v) for v in g.accessor(at["TEXCOORD_0"])] if "TEXCOORD_0" in at else [[0.0, 0.0]] * count
                mat = p.get("material", -1)
                if mat not in prims:
                    prims[mat] = Prim(mat)
                prims[mat].add(pos, nrm, uv, idx)
        for c in n.get("children", []):
            visit(c, m, here)

    for ni in scene.get("nodes", []):
        visit(ni, mat_identity(), False)
    if not prims:
        raise ValueError("no triangles in %s%s" % (os.path.basename(path), (" for '" + node_filter + "'") if node_filter else ""))
    return g, prims


def flat_normals(pos, idx):
    acc = [[0.0, 0.0, 0.0] for _ in pos]
    for t in range(0, len(idx) - 2, 3):
        a, b, c = pos[idx[t]], pos[idx[t + 1]], pos[idx[t + 2]]
        u = [b[0] - a[0], b[1] - a[1], b[2] - a[2]]
        v = [c[0] - a[0], c[1] - a[1], c[2] - a[2]]
        n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
        for k in (idx[t], idx[t + 1], idx[t + 2]):
            acc[k] = [acc[k][0] + n[0], acc[k][1] + n[1], acc[k][2] + n[2]]
    return [unit(n) for n in acc]


def normalise(prims, axes, front=(0.0, 0.0, 1.0), turn=0.0, scale=1.0):
    """Turns the model to face Unreal's +x (its front: glTF +z unless told), then puts the middle of its bottom at the origin. In place.
    Returns its size in Unreal (cm: along x, along y, up)."""
    f = axes.dir_to_ue(list(front))
    yaw = -math.atan2(f[1], f[0]) + math.radians(turn)
    c, s = math.cos(yaw), math.sin(yaw)
    lo = [1e30] * 3
    hi = [-1e30] * 3
    for p in prims.values():
        for k, v in enumerate(p.pos):
            u = axes.to_ue(v)
            u = [(u[0] * c - u[1] * s) * scale, (u[0] * s + u[1] * c) * scale, u[2] * scale]
            p.pos[k] = u
            for i in range(3):
                lo[i] = min(lo[i], u[i])
                hi[i] = max(hi[i], u[i])
            n = axes.dir_to_ue(p.nrm[k])
            p.nrm[k] = [n[0] * c - n[1] * s, n[0] * s + n[1] * c, n[2]]
    off = [-(lo[0] + hi[0]) / 2.0, -(lo[1] + hi[1]) / 2.0, -lo[2]]
    for p in prims.values():
        for k, u in enumerate(p.pos):
            p.pos[k] = axes.to_gltf([u[0] + off[0], u[1] + off[1], u[2] + off[2]])
            p.nrm[k] = axes.dir_to_gltf(p.nrm[k])
    return [hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]]


def heights(prims, axes, n=8):
    """How high the model is over an n x n grid of its footprint (cm): where a cushion sits on a sofa, or a clock on a nightstand."""
    lo = [1e30, 1e30]
    hi = [-1e30, -1e30]
    pts = []
    for p in prims.values():
        for v in p.pos:
            u = axes.to_ue(v)
            pts.append(u)
            lo = [min(lo[0], u[0]), min(lo[1], u[1])]
            hi = [max(hi[0], u[0]), max(hi[1], u[1])]
    grid = [0.0] * (n * n)
    sx = max(1e-6, (hi[0] - lo[0]) / n)
    sy = max(1e-6, (hi[1] - lo[1]) / n)
    for u in pts:
        i = min(n - 1, int((u[0] - lo[0]) / sx))
        j = min(n - 1, int((u[1] - lo[1]) / sy))
        grid[i * n + j] = max(grid[i * n + j], u[2])
    return {"n": n, "x": [round(lo[0], 1), round(hi[0], 1)], "y": [round(lo[1], 1), round(hi[1], 1)], "z": [round(z, 1) for z in grid]}


def glow_centre(g, prims, axes, glow):
    """The middle of a lamp's glowing part, where the game puts its light."""
    names = {k: m.get("name", "").lower() for k, m in enumerate(g.j.get("materials", []))}
    lo = [1e30] * 3
    hi = [-1e30] * 3
    for k, p in prims.items():
        if not any(part.lower() in names.get(k, "") for part in glow):
            continue
        for v in p.pos:
            u = axes.to_ue(v)
            lo = [min(lo[i], u[i]) for i in range(3)]
            hi = [max(hi[i], u[i]) for i in range(3)]
    if lo[0] > hi[0]:
        return None
    return [round((lo[i] + hi[i]) / 2.0, 1) for i in range(3)]


def levels(prims, axes, min_share=0.12):
    """Flat, upward surfaces of a normalised model, as (height cm, share of the footprint, [x0, x1, y0, y1]): its shelves and its top."""
    buckets = {}
    lo = [1e30, 1e30]
    hi = [-1e30, -1e30]
    for p in prims.values():
        for t in range(0, len(p.idx) - 2, 3):
            a, b, c = (axes.to_ue(p.pos[p.idx[t + k]]) for k in range(3))
            for v in (a, b, c):
                lo = [min(lo[0], v[0]), min(lo[1], v[1])]
                hi = [max(hi[0], v[0]), max(hi[1], v[1])]
            u = [b[0] - a[0], b[1] - a[1], b[2] - a[2]]
            w = [c[0] - a[0], c[1] - a[1], c[2] - a[2]]
            n = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]]
            area2 = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2)
            if area2 <= 0 or n[2] / area2 < 0.97:
                continue
            z = round((a[2] + b[2] + c[2]) / 3.0)
            bk = buckets.setdefault(z, [0.0, 1e30, -1e30, 1e30, -1e30])
            bk[0] += area2 / 2.0
            bk[1] = min(bk[1], a[0], b[0], c[0])
            bk[2] = max(bk[2], a[0], b[0], c[0])
            bk[3] = min(bk[3], a[1], b[1], c[1])
            bk[4] = max(bk[4], a[1], b[1], c[1])
    foot = max(1.0, (hi[0] - lo[0]) * (hi[1] - lo[1]))
    out = []
    for z in sorted(buckets):
        # neighbouring centimetres are one surface
        if out and z - out[-1][0] <= 1.5:
            prev = out[-1]
            bk = buckets[z]
            prev[1] += bk[0] / foot
            prev[2] = [min(prev[2][0], bk[1]), max(prev[2][1], bk[2]), min(prev[2][2], bk[3]), max(prev[2][3], bk[4])]
            continue
        bk = buckets[z]
        out.append([float(z), bk[0] / foot, [bk[1], bk[2], bk[3], bk[4]]])
    return [[round(z, 1), round(share, 3), [round(v, 1) for v in box]] for z, share, box in out if share >= min_share and z > 1.0]


# ---------------------------------------------------------------------------------------------------------------------------- writing glTF

def write_gltf(path, name, prims, materials, textures=None, images=None, samplers=None, extensions=None):
    """One node, one mesh (one primitive per material), its own .bin next to it. prims: list of Prim with .material an index into materials."""
    blob = bytearray()
    views, accessors, out_prims = [], [], []

    def add_view(data, target):
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": target})
        blob.extend(data)
        return len(views) - 1

    for p in prims:
        if not p.idx:
            continue
        pos = struct.pack("<%df" % (len(p.pos) * 3), *[c for v in p.pos for c in v])
        lo = [min(v[i] for v in p.pos) for i in range(3)]
        hi = [max(v[i] for v in p.pos) for i in range(3)]
        accessors.append({"bufferView": add_view(pos, 34962), "componentType": 5126, "count": len(p.pos), "type": "VEC3", "min": lo, "max": hi})
        ap = len(accessors) - 1
        nrm = struct.pack("<%df" % (len(p.nrm) * 3), *[c for v in p.nrm for c in v])
        accessors.append({"bufferView": add_view(nrm, 34962), "componentType": 5126, "count": len(p.nrm), "type": "VEC3"})
        an = len(accessors) - 1
        uv = struct.pack("<%df" % (len(p.uv) * 2), *[c for v in p.uv for c in v[:2]])
        accessors.append({"bufferView": add_view(uv, 34962), "componentType": 5126, "count": len(p.uv), "type": "VEC2"})
        au = len(accessors) - 1
        idx = struct.pack("<%dI" % len(p.idx), *p.idx)
        accessors.append({"bufferView": add_view(idx, 34963), "componentType": 5125, "count": len(p.idx), "type": "SCALAR"})
        ai = len(accessors) - 1
        prim = {"attributes": {"POSITION": ap, "NORMAL": an, "TEXCOORD_0": au}, "indices": ai, "mode": 4}
        if p.material is not None and p.material >= 0:
            prim["material"] = p.material
        out_prims.append(prim)
    binname = os.path.splitext(os.path.basename(path))[0] + ".bin"
    j = {
        "asset": {"version": "2.0", "generator": "Sunset City interiors"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": name, "mesh": 0}],
        "meshes": [{"name": name, "primitives": out_prims}],
        "materials": materials,
        "buffers": [{"uri": binname, "byteLength": len(blob)}],
        "bufferViews": views,
        "accessors": accessors,
    }
    if textures:
        j["textures"] = textures
    if images:
        j["images"] = images
    if samplers:
        j["samplers"] = samplers
    if extensions:
        j["extensionsUsed"] = sorted(extensions)
    with open(os.path.join(os.path.dirname(path), binname), "wb") as f:
        f.write(bytes(blob))
    with open(path, "w") as f:
        json.dump(j, f, indent=1)
    return path


def fix_material(m, images, glow=None):
    """What the editor would get wrong: a see-through material whose picture has no see-through part (a .jpg) comes in as a solid sheet
    drawn last, so it is made solid; one with a .png is cut out instead (Lumen and shadows take cut-outs, not see-through). A lamp's
    glowing part gets a brightness the camera sees indoors (glTF's own glow is a thousand times too faint for a room's exposure)."""
    if m.get("alphaMode") == "BLEND":
        t = m.get("pbrMetallicRoughness", {}).get("baseColorTexture")
        uri = ""
        if t is not None and images is not None:
            try:
                uri = images[t["index"]].get("uri", "")
            except (IndexError, KeyError, TypeError):
                uri = ""
        if uri.lower().endswith(".png"):
            m["alphaMode"] = "MASK"
            m["alphaCutoff"] = 0.5
        else:
            del m["alphaMode"]
    # glow: {part of a material's name: brightness (nits)}
    for part, nits in sorted((glow or {}).items()):
        if part.lower() in m.get("name", "").lower():
            if "emissiveFactor" not in m or max(m["emissiveFactor"]) <= 0:
                m["emissiveFactor"] = [1.0, 0.9, 0.75]
            m.setdefault("extensions", {})["KHR_materials_emissive_strength"] = {"emissiveStrength": float(nits)}
            return True
    return False


def export_model(src_gltf, out_path, token, axes, node=None, front=(0.0, 0.0, 1.0), turn=0.0, scale=1.0, drop=(), glow=None):
    """A Poly Haven model as one mesh, normalised, written next to its source (its textures stay where they are). Returns its size."""
    g, prims = load_model(src_gltf, node, drop)
    size = normalise(prims, axes, front, turn, scale)
    j = g.j
    used = sorted(k for k in prims if k is not None and k >= 0)
    remap = {old: new for new, old in enumerate(used)}
    materials = []
    ext = set(j.get("extensionsUsed", []))
    tex_images = [j["images"][t["source"]] if "source" in t and t["source"] < len(j.get("images", [])) else {} for t in j.get("textures", [])]
    for old in used:
        m = json.loads(json.dumps(j["materials"][old]))
        if fix_material(m, tex_images, glow):
            ext.add("KHR_materials_emissive_strength")
        m["name"] = token + "_m%d" % len(materials)
        materials.append(m)
    plist = []
    for k, p in prims.items():
        p.material = remap.get(k, -1)
        plist.append(p)
    rel = os.path.relpath(os.path.dirname(os.path.abspath(src_gltf)), os.path.dirname(os.path.abspath(out_path)))
    images = []
    for im in j.get("images", []):
        im = dict(im)
        if "uri" in im and not im["uri"].startswith("data:"):
            im["uri"] = (rel + "/" + im["uri"]).replace("\\", "/") if rel != "." else im["uri"]
        images.append(im)
    write_gltf(out_path, token, plist, materials, j.get("textures"), images, j.get("samplers"), ext)
    return size


# ---------------------------------------------------------------------------------------------------------------------------- room shells

def box_faces(lo, hi):
    """The six faces of a box (Unreal cm): (outward normal, four corners counter-clockwise seen from outside, in Unreal's numbers)."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    return [
        ("+x", (1, 0, 0), [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)]),
        ("-x", (-1, 0, 0), [(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)]),
        ("+y", (0, 1, 0), [(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)]),
        ("-y", (0, -1, 0), [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)]),
        ("+z", (0, 0, 1), [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]),
        ("-z", (0, 0, -1), [(x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0)]),
    ]


def _uv(p, n, size_cm, rot, off):
    ax = max(range(3), key=lambda i: abs(n[i]))
    if ax == 2:
        u, v = p[0], p[1]
    elif ax == 0:
        u, v = p[1], -p[2]
    else:
        u, v = p[0], -p[2]
    if rot:
        c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
        u, v = u * c - v * s, u * s + v * c
    return [u / size_cm + off[0], v / size_cm + off[1]]


def _winding_ok(corners, n):
    """Whether the corners, as given, turn counter-clockwise about n in Unreal's numbers (cross product along n)."""
    a, b, c = corners[0], corners[1], corners[2]
    u = [b[i] - a[i] for i in range(3)]
    v = [c[i] - a[i] for i in range(3)]
    cr = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
    return cr[0] * n[0] + cr[1] * n[1] + cr[2] * n[2] > 0


def add_quad(prim, corners, n, axes, size_cm, rot=0.0, off=(0.0, 0.0)):
    base = len(prim.pos)
    for p in corners:
        prim.pos.append(axes.to_gltf(list(p)))
        prim.nrm.append(axes.dir_to_gltf(list(n)))
        prim.uv.append(_uv(p, n, size_cm, rot, off))
    # counter-clockwise in Unreal's numbers; written to glTF, a mirror (det < 0) reverses it, so swap to keep the faces facing out
    tri = [0, 1, 2, 0, 2, 3] if axes.det() > 0 else [0, 2, 1, 0, 3, 2]
    prim.idx.extend(base + t for t in tri)


def add_box(prim, shape, axes, size_cm):
    skip = set(shape.get("skip", []))
    for name, n, corners in box_faces(shape["min"], shape["max"]):
        if name in skip:
            continue
        add_quad(prim, corners, n, axes, size_cm, shape.get("rot", 0.0), shape.get("off", (0.0, 0.0)))


def add_cylinder(prim, shape, axes, size_cm):
    """An upright (or lying) drum: c = its middle, axis 'x', 'y' or 'z', length along it, radius r, n sides."""
    axis = "xyz".index(shape.get("axis", "z"))
    c = shape["c"]
    half = shape["len"] / 2.0
    r = shape["r"]
    sides = int(shape.get("n", 20))
    a1, a2 = [k for k in range(3) if k != axis]

    def pt(ang, t):
        p = [0.0, 0.0, 0.0]
        p[axis] = c[axis] + t
        p[a1] = c[a1] + r * math.cos(ang)
        p[a2] = c[a2] + r * math.sin(ang)
        return p

    def nv(ang):
        n = [0.0, 0.0, 0.0]
        n[a1] = math.cos(ang)
        n[a2] = math.sin(ang)
        return n

    ax_dir = [0.0, 0.0, 0.0]
    ax_dir[axis] = 1.0
    # the sides: texture across the circumference, along the length
    for k in range(sides):
        t0, t1 = 2 * math.pi * k / sides, 2 * math.pi * (k + 1) / sides
        base = len(prim.pos)
        for ang, t in ((t0, -half), (t1, -half), (t1, half), (t0, half)):
            prim.pos.append(axes.to_gltf(pt(ang, t)))
            prim.nrm.append(axes.dir_to_gltf(nv(ang)))
            prim.uv.append([ang * r / size_cm, -(c[axis] + t) / size_cm])
        quad = [pt(t0, -half), pt(t1, -half), pt(t1, half)]
        mid = nv((t0 + t1) / 2)
        ccw = _winding_ok(quad, mid)
        if (axes.det() > 0) != (not ccw):
            tri = [0, 1, 2, 0, 2, 3]
        else:
            tri = [0, 2, 1, 0, 3, 2]
        prim.idx.extend(base + i for i in tri)
    # the ends
    if not shape.get("open"):
        for sgn in (-1.0, 1.0):
            n = [d * sgn for d in ax_dir]
            centre = list(c)
            centre[axis] += sgn * half
            ring = [pt(2 * math.pi * k / sides, sgn * half) for k in range(sides)]
            base = len(prim.pos)
            prim.pos.append(axes.to_gltf(centre))
            prim.nrm.append(axes.dir_to_gltf(n))
            prim.uv.append([centre[a1] / size_cm, centre[a2] / size_cm])
            for p in ring:
                prim.pos.append(axes.to_gltf(p))
                prim.nrm.append(axes.dir_to_gltf(n))
                prim.uv.append([p[a1] / size_cm, p[a2] / size_cm])
            for k in range(sides):
                i0, i1 = 1 + k, 1 + (k + 1) % sides
                ccw = _winding_ok([centre, ring[k], ring[(k + 1) % sides]], n)
                if (axes.det() > 0) == ccw:
                    prim.idx.extend([base, base + i0, base + i1])
                else:
                    prim.idx.extend([base, base + i1, base + i0])


def _tri(prim, ia, ib, ic, axes, ccw):
    """A triangle whose corners turn counter-clockwise (or not) in Unreal's numbers, seen from outside."""
    prim.idx.extend([ia, ib, ic] if (axes.det() > 0) == ccw else [ia, ic, ib])


def add_quads(prim, shape, axes, size_cm):
    """Flat four-sided faces, twelve numbers each; they face the way their corners turn (counter-clockwise seen from outside). uvbox: the
    texture laid once over [x0, y0, x1, y1] (the sea's map of how deep it is), instead of at its real size."""
    p = shape["p"]
    over = shape.get("uvbox")
    for at in range(0, len(p), 12):
        c = [p[at + k:at + k + 3] for k in (0, 3, 6, 9)]
        d1 = [c[2][i] - c[0][i] for i in range(3)]
        d2 = [c[3][i] - c[1][i] for i in range(3)]
        n = unit([d1[1] * d2[2] - d1[2] * d2[1], d1[2] * d2[0] - d1[0] * d2[2], d1[0] * d2[1] - d1[1] * d2[0]])
        base = len(prim.pos)
        for v in c:
            prim.pos.append(axes.to_gltf(v))
            prim.nrm.append(axes.dir_to_gltf(n))
            prim.uv.append([(v[0] - over[0]) / (over[2] - over[0]), (v[1] - over[1]) / (over[3] - over[1])] if over else _uv(v, n, size_cm, 0.0, (0.0, 0.0)))
        _tri(prim, base, base + 1, base + 2, axes, True)
        if c[2] != c[3]:
            _tri(prim, base, base + 2, base + 3, axes, True)


def add_grid(prim, shape, axes, size_cm):
    """The ground: heights on a grid, smooth, each square cut from its first corner to the one opposite (the game's ground is cut the same way)."""
    nx, d, h = shape["nx"], float(shape["d"]), shape["h"]
    ny = len(h) // nx
    base = len(prim.pos)
    for j in range(ny):
        for i in range(nx):
            x, y = shape["x0"] + i * d, shape["y0"] + j * d
            west, east = h[j * nx + max(0, i - 1)], h[j * nx + min(nx - 1, i + 1)]
            south, north = h[max(0, j - 1) * nx + i], h[min(ny - 1, j + 1) * nx + i]
            dx, dy = d * (min(nx - 1, i + 1) - max(0, i - 1)), d * (min(ny - 1, j + 1) - max(0, j - 1))
            prim.pos.append(axes.to_gltf([x, y, h[j * nx + i]]))
            prim.nrm.append(axes.dir_to_gltf(unit([-(east - west) / dx, -(north - south) / dy, 1.0])))
            prim.uv.append([x / size_cm, y / size_cm])
    for j in range(ny - 1):
        for i in range(nx - 1):
            a = base + j * nx + i
            _tri(prim, a, a + 1, a + nx + 1, axes, True)
            _tri(prim, a, a + nx + 1, a + nx, axes, True)


def add_loft(prim, shape, axes, size_cm):
    """A skin over rings of n points each: smooth, closed round, facing out from the rings' middles, its ends capped unless open."""
    n, p = shape["n"], shape["p"]
    pts = [p[k:k + 3] for k in range(0, len(p), 3)]
    rings = [pts[k:k + n] for k in range(0, len(pts), n)]
    mid = [[sum(v[i] for v in ring) / n for i in range(3)] for ring in rings]
    nrm = [[[0.0, 0.0, 0.0] for _ in range(n)] for _ in rings]
    out = 0.0
    faces = []
    for k in range(len(rings) - 1):
        for j in range(n):
            j2 = (j + 1) % n
            a, b, c, d = rings[k][j], rings[k][j2], rings[k + 1][j2], rings[k + 1][j]
            u, v = [c[i] - a[i] for i in range(3)], [d[i] - b[i] for i in range(3)]
            f = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
            centre = [(mid[k][i] + mid[k + 1][i]) / 2 for i in range(3)]
            out += sum(f[i] * ((a[i] + b[i] + c[i] + d[i]) / 4 - centre[i]) for i in range(3))
            faces.append((k, j, j2))
            for kk, jj in ((k, j), (k, j2), (k + 1, j2), (k + 1, j)):
                nrm[kk][jj] = [nrm[kk][jj][i] + f[i] for i in range(3)]
    side = 1.0 if out >= 0 else -1.0
    round_cm = max(sum(math.dist(ring[j], ring[(j + 1) % n]) for j in range(n)) for ring in rings)
    round_uv = max(1.0, round(round_cm / size_cm)) if round_cm > size_cm * 0.5 else round_cm / size_cm          # (a whole number of times round: no seam)
    base, along = len(prim.pos), 0.0
    for k, ring in enumerate(rings):
        if k:
            along += sum(math.dist(rings[k - 1][j], ring[j]) for j in range(n)) / n
        for j in range(n + 1):
            v, m = ring[j % n], nrm[k][j % n]
            m = unit([side * q for q in m]) if max(abs(q) for q in m) > 1e-9 else [0.0, 0.0, 1.0]
            prim.pos.append(axes.to_gltf(v))
            prim.nrm.append(axes.dir_to_gltf(m))
            prim.uv.append([round_uv * j / n, -along / size_cm])
    for k, j, j2 in faces:
        a, b = base + k * (n + 1) + j, base + (k + 1) * (n + 1) + j
        _tri(prim, a, a + 1, b + 1, axes, side > 0)
        _tri(prim, a, b + 1, b, axes, side > 0)
    if shape.get("open"):
        return
    for k, other in ((0, 1), (len(rings) - 1, len(rings) - 2)):
        ring = rings[k]
        if max(math.dist(v, mid[k]) for v in ring) < 1.5:
            continue
        m = [0.0, 0.0, 0.0]
        for j in range(n):
            u, v = [ring[j][i] - mid[k][i] for i in range(3)], [ring[(j + 1) % n][i] - mid[k][i] for i in range(3)]
            m = [m[0] + u[1] * v[2] - u[2] * v[1], m[1] + u[2] * v[0] - u[0] * v[2], m[2] + u[0] * v[1] - u[1] * v[0]]
        m = unit(m)
        ccw = sum(m[i] * (mid[k][i] - mid[other][i]) for i in range(3)) >= 0
        m = m if ccw else [-q for q in m]
        b0 = len(prim.pos)
        for v in [mid[k]] + ring:
            prim.pos.append(axes.to_gltf(v))
            prim.nrm.append(axes.dir_to_gltf(m))
            prim.uv.append(_uv(v, m, size_cm, 0.0, (0.0, 0.0)))
        for j in range(n):
            _tri(prim, b0, b0 + 1 + j, b0 + 1 + (j + 1) % n, axes, ccw)


SHAPES = {"box": add_box, "cyl": add_cylinder, "quads": add_quads, "grid": add_grid, "loft": add_loft}


def surface_material(name, surf, image_index):
    """A glTF material for one of interiors.json's surfaces: Poly Haven's colour, normal and ambient/rough/metal maps, or plain values."""
    m = {"name": "SCS_" + name + "_X", "pbrMetallicRoughness": {}}
    pbr = m["pbrMetallicRoughness"]
    col = surf.get("color", [1.0, 1.0, 1.0])
    pbr["baseColorFactor"] = [col[0], col[1], col[2], surf.get("alpha", 1.0)]
    if surf.get("alpha", 1.0) < 1.0:
        m["alphaMode"] = "BLEND"
    maps = surf.get("maps", {})
    if "diff" in maps:
        pbr["baseColorTexture"] = {"index": image_index(maps["diff"])}
    if "arm" in maps:
        t = image_index(maps["arm"])
        pbr["metallicRoughnessTexture"] = {"index": t}
        m["occlusionTexture"] = {"index": t}
        pbr["metallicFactor"] = surf.get("metal", 1.0)
        pbr["roughnessFactor"] = surf.get("rough", 1.0)
    else:
        pbr["metallicFactor"] = surf.get("metal", 0.0)
        pbr["roughnessFactor"] = surf.get("rough", 0.6)
    if "nor" in maps:
        m["normalTexture"] = {"index": image_index(maps["nor"]), "scale": surf.get("bump", 1.0)}
    if surf.get("double"):
        m["doubleSided"] = True
    if surf.get("lift"):
        m["extras"] = {"lift": surf["lift"]}          # (for the preview: glTF has no colour brighter than its picture. The editor brightens the picture)
    if surf.get("glow"):
        m["emissiveFactor"] = [float(c) for c in col]
        m["extensions"] = {"KHR_materials_emissive_strength": {"emissiveStrength": float(surf["glow"])}}
    return m


def export_piece(out_path, token, shapes, surfaces, src_root, axes):
    """A room's piece (a wall, the floor, a counter...): its boxes and drums, one primitive per surface, textures from src_root."""
    by_surface = {}
    for sh in shapes:
        by_surface.setdefault(sh["s"], []).append(sh)
    images, textures, materials, prims = [], [], [], []
    image_of = {}
    out_dir = os.path.dirname(os.path.abspath(out_path))

    def image_index(rel):
        if rel not in image_of:
            uri = os.path.relpath(os.path.join(src_root, rel), out_dir).replace("\\", "/")
            images.append({"uri": uri, "name": os.path.splitext(os.path.basename(rel))[0]})
            textures.append({"source": len(images) - 1, "sampler": 0})
            image_of[rel] = len(textures) - 1
        return image_of[rel]

    for sname in sorted(by_surface):
        surf = surfaces[sname]
        materials.append(surface_material(sname, surf, image_index))
        prim = Prim(len(materials) - 1)
        size_cm = float(surf.get("size", 2.0)) * 100.0
        for sh in by_surface[sname]:
            if sh["t"] not in SHAPES:
                raise ValueError("unknown shape " + sh["t"])
            SHAPES[sh["t"]](prim, sh, axes, size_cm)
        prims.append(prim)
    samplers = [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}]
    glows = ["KHR_materials_emissive_strength"] if any("extensions" in m for m in materials) else None
    write_gltf(out_path, token, prims, materials, textures, images, samplers, glows)
    return out_path


# ---------------------------------------------------------------------------------------------------------------------------- the sea

def write_png(path, w, h, rows, channels):
    """A picture, 8 bits a channel (3 or 4 channels). rows: h byte strings of w * channels."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6 if channels == 4 else 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
    return path


# The colour of the sea over pale sand, by how deep it is (cm): what is seen looking down into it.
SEA_COLOURS = [(-60, (196, 205, 176)), (0, (150, 204, 186)), (60, (104, 197, 187)), (160, (46, 170, 178)), (330, (16, 128, 156)), (620, (8, 86, 122)), (900, (6, 66, 100))]


def sea_map(path, sea, size=320):
    """How deep the sea is round an island, from its ground (interiors.json, "seas"): the colour, and in alpha the depth (0 the shore, 1 four
    metres down), laid over the ground's own square. Its edge is open sea."""
    g, z = sea["ground"], sea["z"]
    nx, h = g["nx"], g["h"]
    ny = len(h) // nx
    rows = []
    for r in range(size):
        v = r / (size - 1.0) * (ny - 1.001)
        j, b = int(v), v - int(v)
        row = bytearray()
        for c in range(size):
            u = c / (size - 1.0) * (nx - 1.001)
            i, a = int(u), u - int(u)
            low = h[j * nx + i] * (1 - a) + h[j * nx + i + 1] * a
            high = h[(j + 1) * nx + i] * (1 - a) + h[(j + 1) * nx + i + 1] * a
            deep = z - (low * (1 - b) + high * b)
            edge = min(r, c, size - 1 - r, size - 1 - c) / 12.0
            if edge < 1.0:
                deep = deep * edge + 900.0 * (1.0 - edge)
            deep = max(-60.0, min(900.0, deep))
            for (d0, c0), (d1, c1) in zip(SEA_COLOURS, SEA_COLOURS[1:]):
                if deep <= d1:
                    t = (deep - d0) / (d1 - d0)
                    row.extend(int(round(c0[k] * (1 - t) + c1[k] * t)) for k in range(3))
                    break
            row.append(int(round(255 * max(0.0, min(1.0, deep / 400.0)))))
        rows.append(row)
    return write_png(path, size, size, rows, 4)


def wave_map(path, size=256, waves=44):
    """Ripples as a normal map that repeats without a seam (whole numbers of waves across it, most of them running one way)."""
    rnd = random.Random(7)
    set_ = []
    for k in range(waves):
        n = 1.5 * (1.09 ** k)
        q = rnd.gauss(0.5, 0.75)
        kx, ky = int(round(n * math.cos(q))), int(round(n * math.sin(q)))
        if kx == 0 and ky == 0:
            kx = 1
        set_.append((kx, ky, rnd.random() * 2 * math.pi, 1.0 / math.hypot(kx, ky) ** 1.12))
    step = 2 * math.pi / size
    sins = [math.sin(step * k) for k in range(size)]
    sx, sy = [[0.0] * size for _ in range(size)], [[0.0] * size for _ in range(size)]
    for kx, ky, phase, amp in set_:
        shift = int(round(phase / step))
        for r in range(size):
            at, rx, ry = (ky * r + shift) % size, sx[r], sy[r]
            for c in range(size):
                w = amp * sins[(kx * c + at) % size]
                rx[c] += w * kx
                ry[c] += w * ky
    most = max(max(abs(v) for v in row) for row in sx + sy)
    rows = []
    for r in range(size):
        row = bytearray()
        for c in range(size):
            n = unit([-1.5 * sx[r][c] / most, -1.5 * sy[r][c] / most, 1.0])
            row.extend(int(round(127.5 + 127.5 * v)) for v in n)
        rows.append(row)
    return write_png(path, size, size, rows, 3)


def write_probe(out_dir, axes=None):
    axes = axes or Axes()
    prim = Prim(0)
    # glTF x 0..3, y 0..0.5, z 0..1 m: written straight in glTF's numbers (the probe is how the axes are found)
    ident = Axes((0, 1, 2), (1, 1, 1), 1.0)
    for name, n, corners in box_faces((0, 0, 0), (3, 0.5, 1)):
        add_quad(prim, corners, n, ident, 100.0)
    path = os.path.join(out_dir, "SCP_probe_X.gltf")
    write_gltf(path, "SCP_probe_X", [prim], [{"name": "SCP_probe_m", "pbrMetallicRoughness": {"baseColorFactor": [1, 0, 1, 1]}}])
    return path


# ---------------------------------------------------------------------------------------------------------------------------- the whole set

def model_source(src_root, mdef):
    d = os.path.join(src_root, "models", mdef["id"])
    if not os.path.isdir(d):
        raise IOError("not downloaded: " + d)
    found = [f for f in os.listdir(d) if f.endswith(".gltf") and not f.startswith("SC")]
    if not found:
        raise IOError("no .gltf in " + d)
    return os.path.join(d, sorted(found)[0])


def model_token(key):
    return "SCM_" + key + "_X"


def piece_token(room, piece):
    return "SCR_" + room + "_" + piece + "_X"


def build_all(spec, src_root, out_root, axes, log=print, only=None):
    """Writes every model beside its download and every room piece at the top of src_root, as glTF. Returns [(token, path, kind, expected size or
    None)]. (The editor from 5.9 on takes no picture from outside a glTF's own folder: "Path traversal blocked", and the whole piece is left out.
    So a piece is written above the pictures it uses, never beside them with a "../" in the way.)"""
    made = []
    shutil.rmtree(os.path.join(out_root, "rooms"), ignore_errors=True)          # (where they were written before that)
    for key, m in sorted(spec["models"].items()):
        if only and key not in only:
            continue
        try:
            src = model_source(src_root, m)
            out = os.path.join(os.path.dirname(src), model_token(key) + ".gltf")
            size = export_model(src, out, model_token(key), axes, m.get("node"), tuple(m.get("front", (0.0, 0.0, 1.0))), m.get("turn", 0.0),
                                m.get("scale", 1.0), m.get("drop", ()), m.get("glow"))
            made.append((model_token(key), out, "model", size))
        except Exception as e:  # (one model missing is not the end: the room goes without it)
            log("Sunset City interiors: model %s: %s" % (key, e))
    for rname, room in sorted(spec["rooms"].items()):
        for pname, shapes in sorted(room["pieces"].items()):
            if not shapes:
                continue
            tok = piece_token(rname, pname)
            out = os.path.join(src_root, tok + ".gltf")
            try:
                export_piece(out, tok, shapes, spec["surfaces"], src_root, axes)
                made.append((tok, out, "piece", None))
            except Exception as e:
                log("Sunset City interiors: room %s, %s: %s" % (rname, pname, e))
    return made


# ---------------------------------------------------------------------------------------------------------------------------- in the editor

def make_portal(unreal, base):
    """The paint of the pane in an open doorway (SunsetCityDoors.cpp): the picture a camera on the other side draws ("Tex"), laid over the screen
    where the pane is. The picture is already as bright as the eye would see it, so the exposure the game puts on it afterwards is divided out."""
    eal = unreal.EditorAssetLibrary
    mel = unreal.MaterialEditingLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    folder = base + "/Doors"
    picture = tools.create_asset("SC_DoorPicture", folder, unreal.TextureRenderTarget2D, unreal.TextureRenderTargetFactoryNew())
    picture.set_editor_property("render_target_format", unreal.TextureRenderTargetFormat.RTF_RGBA16F)
    picture.set_editor_property("size_x", 64)
    picture.set_editor_property("size_y", 64)
    m = tools.create_asset("M_SC_DoorView", folder, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    try:
        m.set_editor_property("has_pixel_animation", True)          # (its picture moves on its own: less ghosting, in the versions that know it)
    except Exception:
        pass
    where = mel.create_material_expression(m, unreal.MaterialExpressionScreenPosition, -900, 0)
    tex = mel.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -650, 0)
    tex.set_editor_property("parameter_name", "Tex")
    tex.set_editor_property("texture", picture)
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    eye = mel.create_material_expression(m, unreal.MaterialExpressionEyeAdaptation, -650, 300)
    least = mel.create_material_expression(m, unreal.MaterialExpressionMax, -450, 300)
    least.set_editor_property("const_b", 0.0001)
    out = mel.create_material_expression(m, unreal.MaterialExpressionDivide, -250, 0)
    ok = mel.connect_material_expressions(where, "", tex, "")
    ok = mel.connect_material_expressions(eye, "", least, "A") and ok
    ok = mel.connect_material_expressions(tex, "", out, "A") and ok
    ok = mel.connect_material_expressions(least, "", out, "B") and ok
    ok = mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR) and ok
    if not ok:
        raise RuntimeError("its parts did not join up")
    mel.recompile_material(m)
    eal.save_loaded_asset(picture)
    eal.save_loaded_asset(m)
    return m.get_path_name()


def make_water(unreal, base, name, depth, waves, across):
    """The sea's paint: its colour from how deep it is, ripples of three sizes that move, and lines of foam that run up the shore. It is not
    see-through (what is under it is painted in), so it costs next to nothing and Lumen's reflections work on it as on anything else.
    depth, waves: the two pictures' textures; across: how wide the depth picture is, in cm."""
    eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_SC_Sea_" + name, base + "/Sea", unreal.Material, unreal.MaterialFactoryNew())
    try:
        m.set_editor_property("has_pixel_animation", True)
    except Exception:
        pass
    joined = []

    def node(kind, x, y, **props):
        e = mel.create_material_expression(m, getattr(unreal, "MaterialExpression" + kind), x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def join(a, out, b, into):
        joined.append((mel.connect_material_expressions(a, out, b, into), "%s.%s to %s.%s" % (a.get_name(), out, b.get_name(), into)))

    def give(a, out, prop):
        joined.append((mel.connect_material_property(a, out, prop), "%s.%s to %s" % (a.get_name(), out, prop)))

    def op(kind, a, b, x, y, ao="", bo=""):          # a (kind) b; b a number or a node
        e = node(kind, x, y)
        join(a, ao, e, "A")
        if isinstance(b, (int, float)):
            e.set_editor_property("const_b", float(b))
        else:
            join(b, bo, e, "B")
        return e

    def clamped(a, x, y):
        e = node("Clamp", x, y)          # (0 to 1)
        join(a, "", e, "")
        return e

    colour = node("TextureSample", -1500, -500, texture=depth, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    # ripples: the same picture at three sizes, each drifting its own way
    total = None
    for k, (tile, sx, sy, strength) in enumerate(((900.0, 0.021, 0.013, 0.42), (2300.0, -0.006, 0.011, 0.5), (7800.0, 0.0035, 0.0015, 0.4))):
        y = 100 + 300 * k
        at = node("TextureCoordinate", -2100, y, u_tiling=across[0] / tile, v_tiling=across[1] / tile)
        pan = node("Panner", -1850, y, speed_x=sx, speed_y=sy)
        join(at, "", pan, "Coordinate")
        t = node("TextureSample", -1600, y, texture=waves, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        join(pan, "", t, "UVs")
        flat = node("Constant3Vector", -1600, y + 200, constant=unreal.LinearColor(strength, strength, 1.0, 0.0))
        part = op("Multiply", t, flat, -1300, y)
        total = part if total is None else op("Add", total, part, -1050, y)
        if k == 1:
            chop = t
    # foam: lines that come in from two metres down to the shore and fade as they go out, broken up by the ripples; and the water's edge itself
    time = node("Time", -2100, 1200)
    slow = op("Multiply", time, 0.085, -1900, 1200)
    lines = op("Multiply", colour, 4.2, -1900, 1050, ao="A")
    phase = op("Add", lines, slow, -1700, 1100)
    rough = op("Multiply", chop, 0.42, -1700, 1300, ao="R")
    phase = op("Add", phase, rough, -1500, 1100)
    saw = node("Frac", -1350, 1100)
    join(phase, "", saw, "")
    crest = node("Power", -1200, 1100, const_exponent=9.0)
    join(saw, "", crest, "Base")
    near = node("OneMinus", -1350, 1300)
    join(clamped(op("Multiply", colour, 2.3, -1700, 1450, ao="A"), -1500, 1400), "", near, "")
    crest = op("Multiply", crest, near, -1050, 1150)
    brink = node("OneMinus", -1350, 1550)
    join(clamped(op("Multiply", colour, 26.0, -1700, 1600, ao="A"), -1500, 1550), "", brink, "")
    foam = clamped(op("Add", crest, op("Multiply", brink, 0.75, -1200, 1550), -900, 1250), -750, 1250)
    white = node("Constant3Vector", -750, -250, constant=unreal.LinearColor(0.78, 0.82, 0.82, 0.0))
    paint = node("LinearInterpolate", -400, -400)
    join(colour, "RGB", paint, "A")
    join(white, "", paint, "B")
    join(foam, "", paint, "Alpha")
    shine = node("LinearInterpolate", -400, 0, const_a=0.07, const_b=0.75)
    join(foam, "", shine, "Alpha")
    give(paint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    give(shine, "", unreal.MaterialProperty.MP_ROUGHNESS)
    give(node("Constant", -400, 200, r=0.255), "", unreal.MaterialProperty.MP_SPECULAR)          # (water's own: it mirrors 2% looking straight down)
    give(total, "", unreal.MaterialProperty.MP_NORMAL)
    bad = [what for ok, what in joined if not ok]
    if bad:
        raise RuntimeError("its parts did not join up: " + "; ".join(bad[:4]))
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m.get_path_name()


def import_file(unreal, path, dest):
    """One file into the project, by the editor's own importer; the paths of what came in."""
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", path)
    t.set_editor_property("destination_path", dest)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    try:
        return list(t.get_editor_property("imported_object_paths") or [])
    except Exception:
        return []


def paint_in_unreal(src_root, json_path, report_path):
    """The paints made in the editor itself (the view through an open door, the seas): in a run of their own, with a renderer (Unreal 5.9 makes
    no materials without one, and brings the models in many times slower with one). Lists them in the report run_in_unreal wrote."""
    import unreal

    with open(json_path) as f:
        spec = json.load(f)
    base = "/Game/SunsetCity/Interiors"
    eal = unreal.EditorAssetLibrary
    work = os.path.join(src_root, "_built")
    os.makedirs(work, exist_ok=True)
    lines, warnings = [], []
    try:
        portal = make_portal(unreal, base)
        if portal:
            lines.append("SCX_portal_X=" + portal)
    except Exception as e:
        warnings.append("the view through an open door: %s (a plain glow stands in for it)" % e)
    # the sea round an island: its two pictures made here, then its paint
    waves = None
    for name, sea in sorted(spec.get("seas", {}).items()):
        try:
            pictures = []
            for path in ([] if waves else [wave_map(os.path.join(work, "T_SC_Waves.png"))]) + [sea_map(os.path.join(work, "T_SC_Depth_%s.png" % name), sea)]:
                import_file(unreal, path, base + "/Sea")
                t = eal.load_asset(base + "/Sea/" + os.path.splitext(os.path.basename(path))[0])
                if not t:
                    raise RuntimeError(os.path.basename(path) + " was not imported")
                pictures.append(t)
            if waves is None:
                waves = pictures[0]
                waves.set_editor_property("srgb", False)
                waves.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                eal.save_loaded_asset(waves)
            depth = pictures[-1]
            depth.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
            depth.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
            eal.save_loaded_asset(depth)
            g = sea["ground"]
            across = ((g["nx"] - 1) * g["d"], (len(g["h"]) // g["nx"] - 1) * g["d"])
            lines.append("SCX_sea_%s_X=%s" % (name, make_water(unreal, base, name, depth, waves, across)))
        except Exception as e:
            warnings.append("the sea at %s: %s (still water stands in for it)" % (name, e))
    eal.save_directory(base, only_if_is_dirty=True, recursive=True)
    for w in warnings:
        lines.append("#warning " + w)
        unreal.log_warning("Sunset City interiors: " + w)
    with open(report_path) as f:
        old = [l for l in f.read().splitlines() if l and not l.startswith("SCX_") and not l.startswith("#painted") and "stands in for it)" not in l]
    lines.append("#painted %d" % len([l for l in lines if l.startswith("SCX_")]))
    with open(report_path, "w") as f:
        f.write("\n".join(old + lines) + "\n")


def run_in_unreal(src_root, json_path, report_path):
    import unreal

    def log(msg):
        unreal.log(msg)

    with open(json_path) as f:
        spec = json.load(f)
    base = "/Game/SunsetCity/Interiors"
    eal = unreal.EditorAssetLibrary
    lines = ["# Sunset City's interiors (made by Interiors/sunset_interiors.py; the game reads this)"]
    warnings = []
    if eal.does_directory_exist(base):
        eal.delete_directory(base)
    work = os.path.join(src_root, "_built")
    os.makedirs(work, exist_ok=True)

    def import_gltf(path, dest):
        return import_file(unreal, path, dest)

    def meshes_in(folder):
        """{token: object path} for every static mesh under folder whose name carries a token (SCM_..._X, SCR_..._X, SCP_..._X)."""
        found = {}
        if not eal.does_directory_exist(folder):
            return found
        for p in eal.list_assets(folder, recursive=True, include_folder=False):
            name = p.rsplit("/", 1)[-1].split(".")[0]
            for pre in ("SCM_", "SCR_", "SCP_"):
                at = name.find(pre)
                if at < 0:
                    continue
                end = name.find("_X", at)
                if end < 0:
                    continue
                tok = name[at:end + 2]
                a = eal.load_asset(p)
                if isinstance(a, unreal.StaticMesh):
                    found[tok] = a.get_path_name()
        return found

    def bounds(path):
        sm = eal.load_asset(path)
        try:
            bb = sm.get_bounding_box()
            return [bb.min.x, bb.min.y, bb.min.z], [bb.max.x, bb.max.y, bb.max.z]
        except Exception:
            b = sm.get_bounds()
            o, e = b.origin, b.box_extent
            return [o.x - e.x, o.y - e.y, o.z - e.z], [o.x + e.x, o.y + e.y, o.z + e.z]

    # 1. which way the editor turns glTF
    axes = Axes()
    try:
        import_gltf(write_probe(work), base + "/Probe")
        probe = meshes_in(base + "/Probe").get("SCP_probe_X")
        if probe:
            lo, hi = bounds(probe)
            axes = Axes.from_probe(lo, hi)
        else:
            warnings.append("the probe was not imported: assuming the usual axes")
    except Exception as e:
        warnings.append("the probe: %s (assuming the usual axes)" % e)
    lines.append("#axes " + axes.describe())
    log("Sunset City interiors: axes " + axes.describe())

    # 2, 3. the models and the rooms, written as glTF, then imported
    made = build_all(spec, src_root, work, axes, lambda m: warnings.append(m))
    for n, (tok, path, kind, size) in enumerate(made):
        log("Sunset City interiors: importing %d of %d: %s" % (n + 1, len(made), tok))
        try:
            import_gltf(path, base + ("/Models" if kind == "model" else "/Rooms"))
        except Exception as e:
            warnings.append("%s: %s" % (tok, e))
    eal.save_directory(base, only_if_is_dirty=True, recursive=True)

    # 4. what is there now
    found = meshes_in(base)
    for tok, path, kind, size in made:
        p = found.get(tok)
        if not p:
            warnings.append("%s was not imported" % tok)
            continue
        lines.append("%s=%s" % (tok, p))
        if size:
            lo, hi = bounds(p)
            got = [hi[i] - lo[i] for i in range(3)]
            if any(abs(got[i] - size[i]) > max(2.0, 0.05 * size[i]) for i in range(3)):
                warnings.append("%s came in %s cm, not %s" % (tok, [round(v) for v in got], [round(v) for v in size]))
    # pictures that are too dark for what they are used for, brightened (lift: how many times)
    lifts = {}
    for surf in spec["surfaces"].values():
        if surf.get("lift") and surf.get("maps", {}).get("diff"):
            lifts[os.path.splitext(os.path.basename(surf["maps"]["diff"]))[0].lower()] = float(surf["lift"])
    # and the materials pieces have in common: one of each, so a picture is not in memory once for every piece that has it
    kept = {}
    try:
        for p in eal.list_assets(base, recursive=True, include_folder=False):
            lift = lifts.get(p.rsplit("/", 1)[-1].split(".")[0].lower())
            if lift:
                t = eal.load_asset(p)
                if isinstance(t, unreal.Texture2D):
                    t.set_editor_property("adjust_brightness", lift)
                    eal.save_loaded_asset(t)
        for tok, p in sorted(found.items()):
            if not tok.startswith("SCR_"):
                continue
            sm = eal.load_asset(p)
            changed = False
            for i, slot in enumerate(sm.get_editor_property("static_materials")):
                m = slot.get_editor_property("material_interface")
                name = m.get_name() if m else ""
                at, end = name.find("SCS_"), name.rfind("_X")
                if at < 0 or end < at:
                    continue
                first = kept.setdefault(name[at:end + 2], m)
                if first != m:
                    sm.set_material(i, first)
                    changed = True
            if changed:
                eal.save_loaded_asset(sm)
    except Exception as e:
        warnings.append("sharing materials: %s (every piece keeps its own)" % e)
    # the towns' ground and buildings (thousands of triangles each) drawn by Nanite, where the editor knows how
    try:
        sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        for tok, p in sorted(found.items()):
            if not tok.startswith("SCR_area_") or "_sea_X" in tok or "_wires_X" in tok:
                continue
            sm = eal.load_asset(p)
            ns = sm.get_editor_property("nanite_settings")
            if not ns.get_editor_property("enabled"):
                ns.set_editor_property("enabled", True)
                sub.set_nanite_settings(sm, ns, True)
                eal.save_loaded_asset(sm)
    except Exception as e:
        warnings.append("Nanite for the towns: %s (they are drawn the usual way)" % e)
    for w in warnings:
        lines.append("#warning " + w)
        unreal.log_warning("Sunset City interiors: " + w)
    lines.append("#made %d of %d" % (len(found), len(made)))
    with open(report_path, "w") as f:
        f.write("\n".join(lines) + "\n")


# ---------------------------------------------------------------------------------------------------------------------------- here (no editor)

def _selftest():
    import tempfile
    ok = True

    def check(cond, what):
        nonlocal ok
        print(("  ok   " if cond else "  FAIL ") + what)
        ok = ok and cond

    # the axes: the probe as the usual importer would bring it in
    ax = Axes()
    lo = [0, 0, 0]
    hi = ax.to_ue([3, 0.5, 1])
    got = Axes.from_probe([min(lo[i], hi[i]) for i in range(3)], [max(lo[i], hi[i]) for i in range(3)])
    check(got.src == ax.src and got.sign == ax.sign and abs(got.scale - 100) < 1e-6, "the probe gives back the axes it was brought in with")
    for src, sign in (((2, 0, 1), (-1, 1, 1)), ((0, 2, 1), (1, -1, 1)), ((2, 0, 1), (1, -1, 1))):
        a = Axes(src, sign, 100.0)
        h = a.to_ue([3, 0.5, 1])
        b = Axes.from_probe([min(0, v) for v in h], [max(0, v) for v in h])
        check(b.src == a.src and b.sign == a.sign, "and for other axes too (%s)" % a.describe())
        v = [12.0, -7.0, 3.0]
        check(all(abs(x - y) < 1e-9 for x, y in zip(a.to_ue(a.to_gltf(v)), v)), "  there and back again")
    check(Axes().det() == -1, "the usual axes are a mirror in numbers (glTF turns right-handed, Unreal left)")

    tmp = tempfile.mkdtemp()
    # a model: a 2 x 1 x 0.5 m box in glTF, its front (+z) 1 m deep, standing on y = 0, offset; in two nodes, one mirrored
    prim = Prim(0)
    ident = Axes((0, 1, 2), (1, 1, 1), 1.0)
    for name, n, corners in box_faces((-1, 0, -0.5), (1, 0.5, 0.5)):
        add_quad(prim, corners, n, ident, 100.0)
    src = os.path.join(tmp, "box.gltf")
    write_gltf(src, "box", [prim], [{"name": "m"}])
    j = json.load(open(src))
    j["nodes"] = [{"name": "a", "mesh": 0, "translation": [5, 2, 1]}, {"name": "b", "mesh": 0, "translation": [5, 2, 1], "scale": [-1, 1, 1]}]
    j["scenes"] = [{"nodes": [0, 1]}]
    json.dump(j, open(src, "w"))
    out = os.path.join(tmp, "SCM_box_X.gltf")
    size = export_model(src, out, "SCM_box_X", ax)
    check(abs(size[0] - 100) < 1e-6 and abs(size[1] - 200) < 1e-6 and abs(size[2] - 50) < 1e-6, "a model is turned to face +x: 1 m deep, 2 m wide, 0.5 m high (%s)" % [round(v, 3) for v in size])
    g, prims = load_model(out)
    pts = [ax.to_ue(v) for p in prims.values() for v in p.pos]
    check(abs(min(p[2] for p in pts)) < 1e-6 and abs(min(p[0] for p in pts) + max(p[0] for p in pts)) < 1e-6, "its feet are at the origin, its middle over it")
    check(faces_out(prims, ax), "its faces all face out (the mirrored part too)")
    # a room piece: a box, its faces facing out after the trip to glTF
    piece = os.path.join(tmp, "SCR_t_floor_X.gltf")
    export_piece(piece, "SCR_t_floor_X", [{"t": "box", "min": [0, 0, -30], "max": [400, 300, 0], "s": "w"},
                                           {"t": "cyl", "c": [100, 100, 50], "len": 100, "r": 20, "s": "w", "n": 12},
                                           {"t": "cyl", "c": [200, 100, 50], "len": 80, "r": 10, "s": "w", "axis": "x"}],
                 {"w": {"size": 2.0, "color": [0.5, 0.5, 0.5]}}, tmp, ax)
    g, prims = load_model(piece)
    check(faces_out(prims, ax), "a room's boxes and drums face out")
    # every picture is under the glTF that uses it, all the way through build_all
    whole = build_all({"models": {}, "surfaces": {"w": {"size": 2.0, "maps": {"diff": "surfaces/w/w_diff_1k.jpg", "nor": "surfaces/w/w_nor_gl_1k.jpg", "arm": "surfaces/w/w_arm_1k.jpg"}}},
                       "rooms": {"t": {"pieces": {"wall": [{"t": "box", "min": [0, 0, 0], "max": [100, 100, 10], "s": "w"}]}}}}, tmp, os.path.join(tmp, "_built"), ax)
    uris = [im["uri"] for t, p, k, z in whole for im in json.load(open(p)).get("images", [])]
    check(len(whole) == 1 and len(uris) >= 2 and not any(u.startswith(("..", "/")) or ":" in u for u in uris), "a room's pictures are under its own folder: the editor takes no others (%s)" % uris)
    # the towns' shapes: ground, flat faces, skins over rings (a drum with caps, a dish), the same trip
    town = os.path.join(tmp, "SCR_t_town_X.gltf")
    ring = lambda r, z: [c for k in range(9) for c in (r * math.cos(2 * math.pi * k / 9), r * math.sin(2 * math.pi * k / 9), z)]
    export_piece(town, "SCR_t_town_X", [{"t": "grid", "s": "w", "x0": -100, "y0": -200, "d": 100, "nx": 4, "h": [0, 5, 9, 3, 2, 8, 1, 4, 7, 7, 0, 2]},
                                         {"t": "quads", "s": "w", "p": [0, 0, 50, 100, 0, 50, 100, 100, 50, 0, 100, 50, 0, 0, 90, 100, 0, 90, 50, 80, 90, 50, 80, 90]},
                                         {"t": "loft", "s": "w", "n": 9, "p": ring(50, 0) + ring(60, 100) + ring(30, 200)},
                                         {"t": "loft", "s": "w", "n": 9, "p": ring(30, 400) + ring(50, 300)}], {"w": {"size": 2.0, "glow": 500}}, tmp, ax)
    g2, p2 = load_model(town)
    up = [ax.dir_to_ue(n) for p in p2.values() for n in p.nrm[:12]]
    check(faces_out(p2, ax) and all(n[2] > 0.9 for n in up), "ground, flat faces and skins over rings face out, the ground up")
    skin = [(ax.to_ue(v), ax.dir_to_ue(n)) for p in p2.values() for v, n in zip(p.pos, p.nrm)][20:50]
    check(all(v[0] * n[0] + v[1] * n[1] > 0 for v, n in skin), "a skin's normals point away from its middle")
    check("KHR_materials_emissive_strength" in g2.j.get("extensionsUsed", []), "a glowing tube says how brightly it shines")
    png = sea_map(os.path.join(tmp, "d.png"), {"z": -100, "ground": {"nx": 4, "d": 100, "h": [-900] * 5 + [0, 0] + [-900] * 5}}, 40)
    data = open(png, "rb").read()
    row = zlib.decompress(data[data.index(b"IDAT") + 4:-16])
    check(len(row) == 40 * (40 * 4 + 1) and row[4] == 255 and row[20 * 161 + 1 + 20 * 4 + 3] == 0, "the sea's map is deep at its edge and dry in the middle")
    pts = [ax.to_ue(v) for p in prims.values() for v in p.pos]
    check(abs(max(p[0] for p in pts) - 400) < 1e-3 and abs(min(p[2] for p in pts) + 30) < 1e-3, "and are where they were put, in cm")
    print("all passed" if ok else "FAILED")
    return 0 if ok else 1


def faces_out(prims, axes):
    """Whether every triangle turns counter-clockwise seen from where its normals point (glTF's rule, in glTF's numbers)."""
    for p in prims.values():
        for t in range(0, len(p.idx) - 2, 3):
            ia, ib, ic = p.idx[t], p.idx[t + 1], p.idx[t + 2]
            a, b, c = p.pos[ia], p.pos[ib], p.pos[ic]
            u = [b[i] - a[i] for i in range(3)]
            v = [c[i] - a[i] for i in range(3)]
            cr = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
            n = [p.nrm[ia][i] + p.nrm[ib][i] + p.nrm[ic][i] for i in range(3)]
            if cr[0] * n[0] + cr[1] * n[1] + cr[2] * n[2] < -1e-9:
                return False
    return True


def _main(argv):
    if len(argv) < 2 or argv[1] == "selftest":
        return _selftest()
    cmd = argv[1]
    if cmd == "measure":
        # measure <downloads> <catalog.json> <out.json>: each model's size and shelves, normalised as the editor will get it
        src_root, cat_path, out_path = argv[2], argv[3], argv[4]
        cat = json.load(open(cat_path))
        ax = Axes()
        out = {}
        for key, m in sorted(cat["models"].items()):
            try:
                g, prims = load_model(model_source(src_root, m), m.get("node"), m.get("drop", ()))
                size = normalise(prims, ax, tuple(m.get("front", (0.0, 0.0, 1.0))), m.get("turn", 0.0), m.get("scale", 1.0))
                out[key] = {"size": [round(v, 1) for v in size], "levels": levels(prims, ax), "tris": sum(len(p.idx) // 3 for p in prims.values()),
                            "heights": heights(prims, ax)}
                if m.get("glow"):
                    out[key]["glow_at"] = glow_centre(g, prims, ax, m["glow"])
                print("%-34s %s" % (key, out[key]["size"]))
            except Exception as e:
                print("%-34s FAILED: %s" % (key, e))
        with open(out_path, "w") as f:
            json.dump(out, f, indent=1, sort_keys=True)
        return 0
    if cmd == "build":
        # build <downloads> <interiors.json> <out>: everything as the editor would import it (for a look in a browser)
        src_root, json_path, out_root = argv[2], argv[3], argv[4]
        spec = json.load(open(json_path))
        made = build_all(spec, src_root, out_root, Axes())
        with open(os.path.join(out_root, "made.json"), "w") as f:
            json.dump([{"token": t, "path": os.path.relpath(p, out_root).replace("\\", "/"), "kind": k} for t, p, k, s in made], f, indent=1)
        print("built %d" % len(made))
        return 0
    if cmd == "nodes":
        for path in argv[2:]:
            g = Gltf(path)
            print(os.path.basename(path), [n.get("name") for n in g.j.get("nodes", [])])
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(_main(sys.argv))
