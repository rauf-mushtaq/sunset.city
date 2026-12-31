"""Sunset City's interiors: real furniture and surfaces from Poly Haven (polyhaven.com, all CC0: free for any use, nothing to agree to) and
our own (names starting sc_: made for these rooms, or others' free ones cleaned up; unreal/CREDITS.md says whose), made into Unreal assets by the editor without opening a window (the one-click script runs it: SunsetCity.ps1, Install-Interiors and
Install-Paints).

What it does, in the editor (run_in_unreal: the shapes):
  1. Imports a probe (a box 3 m by 0.5 m by 1 m) to find how the editor turns glTF's axes into Unreal's, so that what is made here comes out
     in Unreal exactly as laid out (Unreal: x forward, y right, z up, in cm).
  2. Each model in interiors.json: its Poly Haven glTF, every part of it baked into one mesh (one Unreal static mesh), turned to face +x,
     its feet at its origin (the middle of its bottom), and imported into /Game/SunsetCity/Interiors/Models.
  3. Each room's walls, floor, ceiling and fittings (boxes and drums, from interiors.json) as glTF meshes with Poly Haven's surfaces at their
     real size (the texture coordinates are in the world, so one wall runs on into the next), imported into /Game/SunsetCity/Interiors/Rooms.
  4. Lists what it made in the project's Saved\\SunsetCityInteriors.txt (name=asset path), which the game reads.
Then, in a run of its own with a renderer (paint_in_unreal: what they look like):
  5. Paints of our own (solid, seen from both sides, with holes, leaves, glass, marks on a wall), every picture brought in once, and an instance of a paint
     for every surface and every model's material, put on the meshes. The importer's own materials cannot be on many copies of a thing at once.
  6. The view through an open door, and the seas.
Both keep a list of what they made from what (Ledger), so an update brings in and makes again only what has changed.

The geometry work is plain Python (no Unreal) so it can be tried anywhere: python3 sunset_interiors.py selftest | measure | build.
"""
import hashlib
import inspect
import json
import math
import os
import random
import re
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


def unpack_glb(path):
    """A .glb opened up beside itself: the editor (and what is written here) want its pictures as files of their own. Returns the .gltf's path."""
    out = os.path.splitext(path)[0] + ".gltf"
    if os.path.isfile(out) and os.path.getmtime(out) >= os.path.getmtime(path):
        return out
    g = Gltf(path)
    j, here, stem = g.j, os.path.dirname(path), os.path.splitext(os.path.basename(path))[0]
    for n, im in enumerate(j.get("images", [])):
        if "bufferView" not in im:
            continue
        bv = j["bufferViews"][im["bufferView"]]
        at = bv.get("byteOffset", 0)
        name = re.sub(r"[^A-Za-z0-9_]+", "_", im.get("name") or "%s_%d" % (stem, n)) + (".png" if im.get("mimeType") == "image/png" else ".jpg")
        with open(os.path.join(here, name), "wb") as f:
            f.write(g.buffers[bv["buffer"]][at: at + bv["byteLength"]])
        del im["bufferView"]
        im["uri"] = name
    with open(os.path.join(here, stem + ".bin"), "wb") as f:
        f.write(g.glb_bin)
    j["buffers"] = [{"uri": stem + ".bin", "byteLength": len(g.glb_bin)}]
    with open(out, "w") as f:
        json.dump(j, f)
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


def fix_material(m, images, glow=None, clear=False):
    """What the editor would get wrong: a see-through material whose picture has no see-through part (a .jpg) comes in as a solid sheet
    drawn last, so it is made solid; one with a .png is cut out instead (Lumen and shadows take cut-outs, not see-through). A lamp's
    glowing part gets a brightness the camera sees indoors (glTF's own glow is a thousand times too faint for a room's exposure).
    clear: a model whose glass is real glass (a display case, a jar)."""
    if m.get("alphaMode") == "BLEND" and not clear:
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
            face = m.get("pbrMetallicRoughness", {}).get("baseColorTexture")
            if m.get("name", "").startswith("GLOW_") and face is not None and "emissiveTexture" not in m:
                # (a screen, a lit sign, a lamp's alabaster: it shines through its own picture, not plain white over it)
                m["emissiveTexture"] = dict(face)
                m.setdefault("emissiveFactor", [1.0, 1.0, 1.0])
            if "emissiveFactor" not in m or max(m["emissiveFactor"]) <= 0:
                m["emissiveFactor"] = [1.0, 0.9, 0.75]
            m.setdefault("extensions", {})["KHR_materials_emissive_strength"] = {"emissiveStrength": float(nits)}
            return True
    return False


SHARED = "SURF_"          # (a part of one of our models named SURF_brick wears the rooms' brick; its texture coordinates are in metres)


def export_model(src_gltf, out_path, token, axes, node=None, front=(0.0, 0.0, 1.0), turn=0.0, scale=1.0, drop=(), glow=None, surfaces=None, clear=False):
    """A model as one mesh, normalised, written next to its source (its textures stay where they are). Returns its size."""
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
        shared = m.get("name", "").split(".")[0]
        if shared.startswith(SHARED):
            shared = shared[len(SHARED):]
            if shared not in (surfaces or {}):
                raise ValueError("no surface " + shared)
            size_m = float(surfaces[shared].get("size", 2.0))
            for t in prims[old].uv:
                t[0], t[1] = t[0] / size_m, t[1] / size_m
            materials.append({"name": surface_token(shared)})          # (its paint is that surface's)
            continue
        if fix_material(m, tex_images, glow, clear):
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


def add_poly(prim, corners, normals, out, face, axes, size_cm, rot=0.0, off=(0.0, 0.0)):
    """A flat face of three or four corners, each with a normal of its own (so that light runs round an edge), looking out; its picture is laid on
    as on the face whose normal is given."""
    base = len(prim.pos)
    for p, n in zip(corners, normals):
        prim.pos.append(axes.to_gltf(list(p)))
        prim.nrm.append(axes.dir_to_gltf(list(n)))
        prim.uv.append(_uv(p, face, size_cm, rot, off))
    ccw = _winding_ok(corners, out)
    for k in range(1, len(corners) - 1):
        _tri(prim, base, base + k, base + k + 1, axes, ccw)


def add_round_box(prim, lo, hi, b, axes, size_cm, rot, off):
    """A box as it is made in the world: no edge is a knife's. Each is cut back by b and shaded round, so that it catches the light."""
    def at(axis, side, others):
        p = [0.0, 0.0, 0.0]
        for k in range(3):
            s = side if k == axis else others[k]
            p[k] = (hi[k] if s > 0 else lo[k]) - (0.0 if k == axis else s * b)
        return p

    def toward(axis, side):
        return [side if k == axis else 0.0 for k in range(3)]

    both = (-1.0, 1.0)
    for a in range(3):
        c, d = [k for k in range(3) if k != a]
        for sa in both:
            n = toward(a, sa)
            add_poly(prim, [at(a, sa, {c: u, d: v}) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [n] * 4, n, n, axes, size_cm, rot, off)
        for c, d in ((c, d), (d, c)):
            if a > c:
                continue          # (each edge once)
            for sa in both:
                for sc in both:
                    na, nc = toward(a, sa), toward(c, sc)
                    pts = [at(a, sa, {c: sc, d: -1}), at(a, sa, {c: sc, d: 1}), at(c, sc, {a: sa, d: 1}), at(c, sc, {a: sa, d: -1})]
                    add_poly(prim, pts, [na, na, nc, nc], [na[k] + nc[k] for k in range(3)], na, axes, size_cm, rot, off)
    for sx in both:
        for sy in both:
            for sz in both:
                s = {0: sx, 1: sy, 2: sz}
                add_poly(prim, [at(k, s[k], s) for k in range(3)], [toward(k, s[k]) for k in range(3)], [sx, sy, sz], toward(2, sz), axes, size_cm, rot, off)


def add_box(prim, shape, axes, size_cm, bevel=0.0):
    skip = set(shape.get("skip", []))
    b = min(shape.get("bevel", bevel), 0.28 * min(shape["max"][i] - shape["min"][i] for i in range(3)))
    if b >= 0.02 and not skip:
        return add_round_box(prim, shape["min"], shape["max"], b, axes, size_cm, shape.get("rot", 0.0), shape.get("off", (0.0, 0.0)))
    for name, n, corners in box_faces(shape["min"], shape["max"]):
        if name in skip:
            continue
        add_quad(prim, corners, n, axes, size_cm, shape.get("rot", 0.0), shape.get("off", (0.0, 0.0)))


def add_cylinder(prim, shape, axes, size_cm, bevel=0.0):
    """An upright (or lying) drum: c = its middle, axis 'x', 'y' or 'z', length along it, radius r, n sides."""
    axis = "xyz".index(shape.get("axis", "z"))
    c = shape["c"]
    half = shape["len"] / 2.0
    r = shape["r"]
    sides = int(shape.get("n", 20))
    a1, a2 = [k for k in range(3) if k != axis]
    b = 0.0 if shape.get("open") else min(shape.get("bevel", bevel), 0.28 * r, 0.28 * shape["len"])
    b = b if b >= 0.02 else 0.0          # (its rims, rounded off a little as a box's edges are)

    def pt(ang, t, back=0.0):
        p = [0.0, 0.0, 0.0]
        p[axis] = c[axis] + t
        p[a1] = c[a1] + (r - back) * math.cos(ang)
        p[a2] = c[a2] + (r - back) * math.sin(ang)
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
        for ang, t in ((t0, -half + b), (t1, -half + b), (t1, half - b), (t0, half - b)):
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
        for s in (-1.0, 1.0) if b else ():
            up = [d * s for d in ax_dir]
            n0, n1 = nv(t0), nv(t1)
            add_poly(prim, [pt(t0, s * (half - b)), pt(t1, s * (half - b)), pt(t1, s * half, b), pt(t0, s * half, b)], [n0, n1, up, up],
                     [mid[k] + up[k] for k in range(3)], up, axes, size_cm)
    # the ends
    if not shape.get("open"):
        for sgn in (-1.0, 1.0):
            n = [d * sgn for d in ax_dir]
            centre = list(c)
            centre[axis] += sgn * half
            ring = [pt(2 * math.pi * k / sides, sgn * half, b) for k in range(sides)]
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


def surface_token(name):
    return "SCS_" + name + "_X"


def surface_material(name, surf, image_index):
    """A glTF material for one of interiors.json's surfaces: Poly Haven's colour, normal and ambient/rough/metal maps, or plain values."""
    m = {"name": surface_token(name), "pbrMetallicRoughness": {}}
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
    fine = {"sc_" + k: surf[k] for k in FINE if k in surf}
    if fine:
        m.setdefault("extras", {}).update(fine)
    if surf.get("glow"):
        m["emissiveFactor"] = [float(c) for c in col]
        m["extensions"] = {"KHR_materials_emissive_strength": {"emissiveStrength": float(surf["glow"])}}
    return m


# Walls, floors and ceilings are put together from boxes that have to run on into one another; everything else has rounded edges (cm).
ONE_PIECE = ("wall", "floor", "ceiling", "ground", "road", "sea", "far")
ROUNDED = 0.28


def export_piece(out_path, token, shapes, surfaces, src_root, axes, rounded=0.0):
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
            if sh["t"] in ("box", "cyl"):
                SHAPES[sh["t"]](prim, sh, axes, size_cm, rounded)
            else:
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


def soft_noise(size, cells, seed):
    """Smooth noise, 0 to 1, that repeats without a seam: chance values on a grid of cells x cells, blended between."""
    rnd = random.Random(seed)
    grid = [[rnd.random() for _ in range(cells)] for _ in range(cells)]
    steps = []
    for c in range(size):
        u = c * cells / float(size)
        a = u - int(u)
        steps.append((int(u) % cells, (int(u) + 1) % cells, a * a * (3 - 2 * a)))
    rows = []
    for j0, j1, b in steps:
        line = [x * (1 - b) + y * b for x, y in zip(grid[j0], grid[j1])]
        rows.append([line[i0] * (1 - a) + line[i1] * a for i0, i1, a in steps])
    return rows


def layered(size, layers):
    """Noise of several sizes laid over one another ((cells, how much, seed)...), stretched to 0 to 1."""
    total = [[0.0] * size for _ in range(size)]
    for cells, much, seed in layers:
        for row, more in zip(total, soft_noise(size, cells, seed)):
            for c in range(size):
                row[c] += much * more[c]
    lo, hi = min(min(r) for r in total), max(max(r) for r in total)
    return [[(v - lo) / (hi - lo) for v in r] for r in total]


def wear_map(path, size=256):
    """What years of use do to a wall or a floor, to be laid over it large: red, big soft patches; green, blotches and smears; blue, specks."""
    parts = [layered(size, ((3, 1.0, 1), (6, 0.7, 2), (13, 0.45, 3), (29, 0.25, 4))), layered(size, ((8, 1.0, 5), (19, 0.8, 6), (41, 0.6, 7), (90, 0.4, 8))),
             layered(size, ((60, 1.0, 9), (110, 1.0, 10)))]
    rows = []
    for r in range(size):
        row = bytearray()
        for c in range(size):
            row.extend(int(round(255 * part[r][c])) for part in parts)
        rows.append(row)
    return write_png(path, size, size, rows, 3)


def grain_map(path, size=256):
    """The fine unevenness of anything painted, moulded or cast, as a normal map that repeats: nothing real is perfectly flat."""
    h = layered(size, ((24, 1.0, 11), (52, 0.7, 12), (101, 0.45, 13)))
    rows = []
    for r in range(size):
        row = bytearray()
        for c in range(size):
            n = unit([(h[r][c - 1] - h[r][(c + 1) % size]) * 3.0, (h[r - 1][c] - h[(r + 1) % size][c]) * 3.0, 1.0])
            row.extend(int(round(127.5 + 127.5 * v)) for v in n)
        rows.append(row)
    return write_png(path, size, size, rows, 3)


def brushed_map(path, size=256):
    """Metal that was brushed or rolled: fine lines all one way, as a normal map that repeats."""
    rnd = random.Random(31)
    lines = [rnd.random() for _ in range(size)]
    slow = soft_noise(size, 5, 32)
    rows = []
    for r in range(size):
        row = bytearray()
        for c in range(size):
            lean = (lines[r - 1] - lines[(r + 1) % size]) * (0.35 + 0.65 * slow[r][c])
            row.extend(int(round(127.5 + 127.5 * v)) for v in unit([0.0, lean * 0.7, 1.0]))
        rows.append(row)
    return write_png(path, size, size, rows, 3)


def plain_map(path, colour):
    """Four pixels of one colour: what a paint shows where a thing has no picture of its own."""
    return write_png(path, 4, 4, [bytes(colour) * 4] * 4, 3)


# What a surface, or a part of one of our models (its extras: sc_detail...), can say about itself up close: which fine pattern is over it (DETAILS),
# how many of it across one copy of its own picture, how deep; how much it has been touched and scratched (marks) and how much dust is on it; the
# pile of velvet and suede (fuzz: how much lighter it is seen along it); a cut stone (gem: how bright its sparks are, in nits).
FINE = ("detail", "detail_tile", "detail_bump", "marks", "marks_tile", "dust", "wear", "vary", "fuzz", "gem")
# The fine patterns: a normal map (none: made here), and how many metres across it is.
DETAILS = {"grain": (None, 0.10), "leather": ("surfaces/sc_leather037/sc_leather037_nor_gl_2k.jpg", 0.30), "canvas": ("surfaces/sc_fabric030/sc_fabric030_nor_gl_2k.jpg", 0.12),
           "weave": ("surfaces/sc_fabric061/sc_fabric061_nor_gl_2k.jpg", 0.16), "brushed": (None, 0.25)}
MARKS = "surfaces/sc_marks/sc_marks_1k.jpg"          # (red, fingers and smears; green, scratches; blue, dust and dirt: from real ones)

# Leaves and thin cloth let the light through; these are that, whatever their pictures say.
LEAFY_MODELS = ("plant_big", "plant_mid", "plant_small", "shrub_a", "shrub_b")
LEAFY_SURFACES = ("palm_leaf", "palm_dead", "sage", "straw", "cloth_blue", "cloth_red", "cloth_white", "cloth_yellow")
# Too smooth to have a grain or a mark on them.
CLEAN_SURFACES = ("glass", "glass_dark", "mirror", "water", "pool_water", "sea", "gem_blue", "gem_green", "gem_red", "gem_diamond", "gem_ruby", "gem_sapphire", "gem_emerald", "gem_amethyst", "gold", "silver", "chrome", "rosegold", "pearl")


def paint_of(j, m, where):
    """What a glTF material asks for: which of the paints it takes ("solid", "sheet": seen from both sides, "cut": with holes, "leaf", "glass",
    "gem": a cut stone), its pictures (paths) and its numbers. j: the glTF it is in; where: that glTF's folder."""
    pbr = m.get("pbrMetallicRoughness", {})

    def picture(ref):
        if not ref:
            return None
        try:
            uri = j["images"][j["textures"][ref["index"]]["source"]].get("uri", "")
        except (IndexError, KeyError, TypeError):
            return None
        return None if not uri or uri.startswith("data:") else os.path.normpath(os.path.join(where, _unquote(uri)))

    mode, both = m.get("alphaMode", "OPAQUE"), bool(m.get("doubleSided"))
    surface, shade = picture(pbr.get("metallicRoughnessTexture")), picture(m.get("occlusionTexture"))
    glow = [float(c) for c in m.get("emissiveFactor", (0.0, 0.0, 0.0))]
    tint = [float(c) for c in pbr.get("baseColorFactor", (1.0, 1.0, 1.0, 1.0))]
    return {
        "kind": "gem" if "sc_gem" in m.get("extras", {}) else "glass" if mode == "BLEND" else "cut" if mode == "MASK" else "sheet" if both else "solid",
        "tint": tint[:3], "opacity": tint[3], "color": picture(pbr.get("baseColorTexture")),
        "normal": picture(m.get("normalTexture")), "bump": float((m.get("normalTexture") or {}).get("scale", 1.0)),
        "surface": surface, "rough": float(pbr.get("roughnessFactor", 1.0)), "metal": float(pbr.get("metallicFactor", 1.0)),
        # (its shading picture is used where it is the same one, in red: Poly Haven's "arm" pictures. An older model has none)
        "shade": float((m.get("occlusionTexture") or {}).get("strength", 1.0)) if surface and shade == surface else 0.0,
        "glow": glow, "glow_color": picture(m.get("emissiveTexture")),
        "power": float(m.get("extensions", {}).get("KHR_materials_emissive_strength", {}).get("emissiveStrength", 1.0)) if max(glow) > 0 else 0.0,
        "wear": 0.0, "detail": "grain", "detail_tile": 6.0, "detail_bump": 0.0, "marks": 0.0, "marks_tile": 1.0, "dust": 0.0, "vary": 0.09,
        **{k: m["extras"]["sc_" + k] for k in FINE if "sc_" + k in m.get("extras", {})},
    }


def paints_wanted(spec, src_root):
    """{a material's name: what it takes (paint_of)}: every surface of interiors.json, and every material of every model that is there, from the
    glTF written for it."""
    out = {}
    for name, surf in spec.get("surfaces", {}).items():
        images, textures = [], []

        def index(rel):
            images.append({"uri": rel})
            textures.append({"source": len(images) - 1})
            return len(textures) - 1

        m = surface_material(name, surf, index)
        p = paint_of({"images": images, "textures": textures}, m, src_root)
        p["tint"] = [c * float(surf.get("lift", 1.0)) for c in p["tint"]]          # (a picture too dark for what it is used for)
        if name in LEAFY_SURFACES:
            p["kind"] = "leaf"
        size_m = float(surf.get("size", 2.0))
        if not surf.get("glow"):
            clean = name in CLEAN_SURFACES
            p["wear"] = surf.get("wear", 0.0 if clean else 0.18 if p["color"] else 0.08)
            p["detail_bump"] = surf.get("detail_bump", 0.0 if clean or p["normal"] else 0.10 if p["metal"] < 0.5 else 0.05)
            p["marks"] = surf.get("marks", 0.15 if clean else 0.30)
        p["detail_tile"] = surf.get("detail_tile", size_m / DETAILS[p["detail"]][1])
        p["marks_tile"] = surf.get("marks_tile", size_m / 1.3)
        out[m["name"]] = p
    for key, mdef in spec.get("models", {}).items():
        path = os.path.join(src_root, "models", mdef["id"], model_token(key) + ".gltf")
        if not os.path.isfile(path):
            continue
        with open(path) as f:
            j = json.load(f)
        for m in j.get("materials", []):
            if m["name"].startswith("SCS_"):
                continue          # (one of the rooms' own surfaces)
            p = paint_of(j, m, os.path.dirname(path))
            if "sc_marks" not in m.get("extras", {}):
                p["marks"], p["marks_tile"] = 0.15, 2.0
            if p["kind"] == "cut" and key in LEAFY_MODELS:
                p["kind"] = "leaf"
            out[m["name"]] = p
    return out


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
    packed = os.path.join(d, mdef["id"] + ".glb")
    if os.path.isfile(packed):
        return unpack_glb(packed)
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
                                m.get("scale", 1.0), m.get("drop", ()), m.get("glow"), spec.get("surfaces", {}), bool(m.get("clear")))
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
                export_piece(out, tok, shapes, spec["surfaces"], src_root, axes, 0.0 if pname.startswith(ONE_PIECE) or room.get("kind") == "town" else ROUNDED)
                made.append((tok, out, "piece", None))
            except Exception as e:
                log("Sunset City interiors: room %s, %s: %s" % (rname, pname, e))
    return made


# ---------------------------------------------------------------------------------------------------------------------------- what is there already

LEDGER = 1          # (another number: everything is brought in and made anew)
_prints = {}


def stamp_of(*parts):
    """A short fingerprint of some words, numbers, lists or bytes."""
    h = hashlib.sha1()
    for p in parts:
        h.update(p if isinstance(p, (bytes, bytearray)) else json.dumps(p, sort_keys=True).encode("utf-8"))
        h.update(b"|")
    return h.hexdigest()[:20]


def file_print(path):
    """A file's name and what is in it, as a fingerprint (None without one)."""
    if not path or not os.path.isfile(path):
        return None
    if path not in _prints:
        with open(path, "rb") as f:
            _prints[path] = os.path.basename(path) + " " + hashlib.sha1(f.read()).hexdigest()[:20]
    return _prints[path]


_twice = set()


def _stem(path):
    return re.sub(r"[^A-Za-z0-9]+", "_", os.path.splitext(os.path.basename(path))[0])


def _what_is_in(path):
    return file_print(path).rsplit(" ", 1)[1]


def tell_apart(paths):
    """Looks through every picture that is wanted for names that more than one of them goes by, before any is brought in. The project does not tell
    capitals apart, and models come from many people: one's "Material" was another's "material", and an armchair wore a statue."""
    seen = {}
    for p in paths:
        if p and os.path.isfile(p):
            seen.setdefault(_stem(p).lower(), set()).add(_what_is_in(p))
    _twice.clear()
    _twice.update(n for n, kinds in seen.items() if len(kinds) > 1)


def picture_name(path):
    """What a picture is called in the project: as its file, and where others go by that name too, a bit of what is in it after it."""
    return "T_SC_" + _stem(path) + ("_" + _what_is_in(path)[:6] if _stem(path).lower() in _twice else "")


def shape_print(path, nanite):
    """A glTF's shape and which paint goes where, as a fingerprint: not what the paints look like, which is no reason to bring it in again."""
    with open(path) as f:
        j = json.load(f)
    with open(os.path.splitext(path)[0] + ".bin", "rb") as f:
        blob = f.read()
    return stamp_of(nanite, [m.get("name") for m in j.get("materials", [])], j.get("meshes"), j.get("accessors"), blob)


class Ledger:
    """What is in the project already and what it was made from, so that an update brings in and makes again only what has changed since. Kept next
    to what was built here; without it, or with another version's, everything is made anew."""

    def __init__(self, path, version):
        self.path, self.version, self.made, self.seen = path, version, {}, set()
        try:
            with open(path) as f:
                j = json.load(f)
            if j["version"] == version:
                self.made = j["made"]
        except Exception:
            pass

    def any(self, kind):
        return any(w.startswith(kind + " ") for w in self.made)

    def same(self, what, made_from):
        """Its record if it was made from the same things, else None."""
        self.seen.add(what)
        r = self.made.get(what)
        return r if r and r.get("from") == made_from else None

    def like(self, what, print_of):
        """Whether a file is the one it was made from: by what is in it, whatever the file is called."""
        self.seen.add(what)
        return str(self.made.get(what, {}).get("from") or "").rsplit(" ", 1)[-1] == str(print_of).rsplit(" ", 1)[-1]

    def keep(self, what, made_from, **more):
        self.seen.add(what)
        self.made[what] = dict(more, **{"from": made_from})
        return self.made[what]

    def lose(self, what):
        self.made.pop(what, None)

    def gone(self, kind):
        """[(what, its record)] of a kind that nothing asked for this time, struck off the list."""
        out = [(w, self.made[w]) for w in sorted(self.made) if w.startswith(kind + " ") and w not in self.seen]
        for w, r in out:
            del self.made[w]
        return out

    def save(self):
        with open(self.path + ".new", "w") as f:
            json.dump({"version": self.version, "made": self.made}, f, indent=0, sort_keys=True)
        os.replace(self.path + ".new", self.path)


def ledger_of(unreal, work):
    try:
        engine = str(unreal.SystemLibrary.get_engine_version())
    except Exception:
        engine = "?"
    return Ledger(os.path.join(work, "ledger.json"), "%d %s" % (LEDGER, engine))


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


class Graph:
    """A material put together in the editor, a node at a time; done() says what did not join up."""

    def __init__(self, unreal, name, folder, **settings):
        self.unreal, self.mel, self.joined = unreal, unreal.MaterialEditingLibrary, []
        there = unreal.EditorAssetLibrary.load_asset(folder + "/" + name) if unreal.EditorAssetLibrary.does_asset_exist(folder + "/" + name) else None
        if isinstance(there, unreal.Material):          # (made anew where it is: what wears it goes on wearing it)
            self.m = there
            self.mel.delete_all_material_expressions(there)
            settings = dict({"blend_mode": unreal.BlendMode.BLEND_OPAQUE, "shading_model": unreal.MaterialShadingModel.MSM_DEFAULT_LIT, "two_sided": False}, **settings)
        else:
            self.m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        if not self.m:
            raise RuntimeError(name + " could not be made")
        for k, v in settings.items():
            try:
                self.m.set_editor_property(k, v)
            except Exception:
                if k in ("blend_mode", "shading_model"):
                    raise          # (the rest are extras not every version of the editor knows)

    def node(self, kind, x, y, **props):
        e = self.mel.create_material_expression(self.m, getattr(self.unreal, "MaterialExpression" + kind), x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def join(self, a, out, b, into):
        self.joined.append((self.mel.connect_material_expressions(a, out, b, into), "%s.%s to %s.%s" % (a.get_name(), out, b.get_name(), into)))

    def give(self, a, out, prop):
        prop = getattr(self.unreal.MaterialProperty, "MP_" + prop)
        self.joined.append((self.mel.connect_material_property(a, out, prop), "%s.%s to %s" % (a.get_name(), out, prop)))

    def op(self, kind, a, b, x, y, ao="", bo=""):          # a (kind) b; b a number or a node
        e = self.node(kind, x, y)
        self.join(a, ao, e, "A")
        if isinstance(b, (int, float)):
            e.set_editor_property("const_b", float(b))
        else:
            self.join(b, bo, e, "B")
        return e

    def clamped(self, a, x, y):
        e = self.node("Clamp", x, y)          # (0 to 1)
        self.join(a, "", e, "")
        return e

    def mix(self, a, b, by, x, y, ao="", bo="", byo=""):          # from a to b, by by; a and b numbers or nodes
        e = self.node("LinearInterpolate", x, y)
        for v, o, prop, pin in ((a, ao, "const_a", "A"), (b, bo, "const_b", "B")):
            if isinstance(v, (int, float)):
                e.set_editor_property(prop, float(v))
            else:
                self.join(v, o, e, pin)
        self.join(by, byo, e, "Alpha")
        return e

    def mix_colour(self, a, b, by, x, y):          # from the colour a to the node b, by by
        e = self.node("LinearInterpolate", x, y)
        self.join(self.node("Constant3Vector", x - 200, y - 100, constant=self.unreal.LinearColor(a[0], a[1], a[2], 0.0)), "", e, "A")
        self.join(b, "", e, "B")
        self.join(by, "", e, "Alpha")
        return e

    def number(self, name, value, x, y):
        return self.node("ScalarParameter", x, y, parameter_name=name, default_value=float(value))

    def colour(self, name, value, x, y):
        return self.node("VectorParameter", x, y, parameter_name=name, default_value=self.unreal.LinearColor(*value))

    def done(self):
        bad = [what for ok, what in self.joined if not ok]
        if bad:
            raise RuntimeError("its parts did not join up: " + "; ".join(bad[:4]))
        self.mel.recompile_material(self.m)
        self.unreal.EditorAssetLibrary.save_loaded_asset(self.m)
        return self.m


# Where on the street's picture a point of a window is: out through the glass until it meets the street (flat) or the buildings round it (a ring),
# and from there back to where the picture was taken. (Out: which way the window faces; From: the foot of the door, or of the window; Eye and Lens:
# where the picture was taken, from that foot, and how wide it is.)
LOOK_OUT = """float3 n = normalize(float3(Out.xy, 0.00001));
float3 s = float3(-n.y, n.x, 0);
float3 r = World - From;
float3 v = -Cam;
float3 p = float3(dot(r, n), dot(r, s), r.z);
float3 d = normalize(float3(max(dot(v, n), 0.02), dot(v, s), v.z));
float b = dot(p, d);
float t = -b + sqrt(max(b * b - dot(p, p) + Lens.z * Lens.z, 1.0));
if (d.z < -0.001) t = min(t, max(p.z, 1.0) / -d.z);
float3 h = p + d * t - Eye;
h.x = max(h.x, 20.0);
return clamp(float2(0.5 + 0.5 * h.y / (h.x * Lens.x), 0.5 - 0.5 * h.z / (h.x * Lens.y)), 0.004, 0.996);"""


# How bright that picture is to be: by night as it was, by day so that the street outside (its walls and its road, not its sky) comes out as bright
# as it does in a photograph taken for the room (Want, in nits), whether it lies in the sun or in the shade.
STREET_LEVEL = """float sum = 0;
for (int y = 0; y < 3; y++)
    for (int x = 0; x < 4; x++)
    {
        float3 c = Texture2DSampleLevel(Pic, PicSampler, float2(0.2 + 0.2 * x, 0.46 + 0.1 * y), 7).rgb;
        sum += log(max(dot(c, float3(0.2126, 0.7152, 0.0722)), 0.00001));
    }
return lerp(Night, clamp(Want / exp(sum / 12.0), Night * 0.25, Night * 40.0), Day);"""


def make_view(unreal, base, marks):
    """The glass of a room's window: the street outside, as it was from the doorstep when the room was built ("Tex": SunsetCityDoors.cpp takes the
    picture), at the place where it would be seen from here; the room mirrored in it, more the flatter you look along it; hands and dust on it.
    Light that bounces round the room gets the street's brightness there, not one pixel of it."""
    g = Graph(unreal, "M_SC_View", base + "/Doors")
    node, join, give, op = g.node, g.join, g.give, g.op
    picture = unreal.EditorAssetLibrary.load_asset(base + "/Doors/SC_DoorPicture")
    linear = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    here = node("TruncateLWC", -1500, -300)
    join(node("WorldPosition", -1700, -300), "", here, "")
    where = node("Custom", -1200, 0, code=LOOK_OUT, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT2, description="LookOut")
    pins = []
    for name in ("World", "Cam", "Out", "From", "Eye", "Lens"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    where.set_editor_property("inputs", pins)
    join(here, "", where, "World")
    join(node("CameraVectorWS", -1500, -150), "", where, "Cam")
    join(g.colour("Out", (-1.0, 0.0, 0.0, 0.0), -1500, 0), "", where, "Out")
    join(g.colour("From", (0.0, 0.0, 0.0, 0.0), -1500, 180), "", where, "From")
    join(g.colour("Eye", (110.0, 0.0, 165.0, 0.0), -1500, 360), "", where, "Eye")
    join(g.colour("Lens", (1.6, 1.0, 2200.0, 0.0), -1500, 540), "", where, "Lens")
    sharp = node("TextureSampleParameter2D", -900, 0, parameter_name="Tex", texture=picture, sampler_type=linear)
    join(where, "", sharp, "UVs")
    soft = node("TextureSampleParameter2D", -900, 300, parameter_name="Tex", texture=picture, sampler_type=linear, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=8)
    join(where, "", soft, "UVs")
    seen = node("Custom", -600, 100, code="#if defined(LUMEN_CARD_CAPTURE) && LUMEN_CARD_CAPTURE\nreturn Soft;\n#else\nreturn Sharp;\n#endif",
                output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Seen")
    pins = []
    for name in ("Sharp", "Soft"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    seen.set_editor_property("inputs", pins)
    join(sharp, "RGB", seen, "Sharp")
    join(soft, "RGB", seen, "Soft")
    # what the glass sends back is not coming through it
    through = node("OneMinus", -600, 400)
    join(node("Fresnel", -800, 400, exponent=5.0, base_reflect_fraction=0.04), "", through, "")
    shine = g.number("Shine", 1.0, -800, 700)
    touched = node("TextureSample", -900, 850, texture=marks, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    dusty = g.clamped(op("Multiply", op("Add", op("Multiply", touched, 0.5, -650, 850, "R"), op("Multiply", touched, 0.7, -650, 980, "B"), -500, 900), g.number("Marks", 0.35, -650, 1100), -350, 900), -250, 900)
    lit = op("Multiply", seen, g.colour("Tint", (0.90, 0.95, 0.92, 0.0), -600, 250), -400, 150)
    lit = op("Multiply", lit, through, -250, 200)
    level = node("Custom", -600, 550, code=STREET_LEVEL, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description="Level")
    pins = []
    for name in ("Pic", "Night", "Want", "Day"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    level.set_editor_property("inputs", pins)
    join(node("TextureObjectParameter", -900, 550, parameter_name="Tex", texture=picture, sampler_type=linear), "", level, "Pic")
    join(g.number("Night", 1.2, -900, 1250), "", level, "Night")
    join(g.number("Want", 75.0, -900, 1350), "", level, "Want")
    join(g.number("Day", 1.0, -900, 1450), "", level, "Day")
    lit = op("Multiply", lit, level, -100, 200)
    give(lit, "", "EMISSIVE_COLOR")
    give(op("Multiply", node("Constant3Vector", -250, -200, constant=unreal.LinearColor(0.30, 0.29, 0.27, 0.0)), op("Multiply", dusty, 0.35, -250, -50), -50, -150), "", "BASE_COLOR")
    give(g.mix(0.03, 0.4, dusty, -50, 500), "", "ROUGHNESS")
    give(op("Multiply", shine, 0.5, -500, 700), "", "SPECULAR")
    return g.done().get_path_name()


def make_water(unreal, base, name, depth, waves, across):
    """The sea's paint: its colour from how deep it is, ripples of three sizes that move, and lines of foam that run up the shore. It is not
    see-through (what is under it is painted in), so it costs next to nothing and Lumen's reflections work on it as on anything else.
    depth, waves: the two pictures' textures; across: how wide the depth picture is, in cm."""
    g = Graph(unreal, "M_SC_Sea_" + name, base + "/Sea", has_pixel_animation=True)
    node, join, give, op, clamped = g.node, g.join, g.give, g.op, g.clamped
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
    give(paint, "", "BASE_COLOR")
    give(shine, "", "ROUGHNESS")
    give(node("Constant", -400, 200, r=0.255), "", "SPECULAR")          # (water's own: it mirrors 2% looking straight down)
    give(total, "", "NORMAL")
    return g.done().get_path_name()


def shapes_only(unreal, nanite=True):
    """How a glTF is to come in: its shape alone, no pictures and no materials (paint_in_unreal makes those, once each, instead of once for every
    piece that wears them). None where this editor's importer does not take orders: then everything comes in, and is painted over later."""
    try:
        how = unreal.InterchangeGenericAssetsPipeline()
        paints = how.get_editor_property("material_pipeline")
        paints.set_editor_property("import_materials", False)
        paints.get_editor_property("texture_pipeline").set_editor_property("import_textures", False)
        meshes = how.get_editor_property("mesh_pipeline")
        meshes.set_editor_property("build_nanite", nanite)
        how.get_editor_property("common_meshes_properties").set_editor_property("recompute_normals", False)          # (the glTF's own)
        orders = unreal.InterchangePipelineStackOverride()
        orders.add_pipeline(how)
        return orders
    except Exception as e:
        unreal.log_warning("Sunset City interiors: the importer takes no orders here (%s): everything comes in as it is" % e)
        return None


def import_file(unreal, path, dest, orders=None, name=None):
    """One file into the project, by the editor's own importer; the paths of what came in."""
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", path)
    t.set_editor_property("destination_path", dest)
    if name:
        t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    if orders:
        t.set_editor_property("options", orders)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    try:
        return list(t.get_editor_property("imported_object_paths") or [])
    except Exception:
        return []


def bring_picture(unreal, folder, path, use, led):
    """A picture into the project, once however many things wear it, set up for what it is used for ("color", "normal", "surface", or
    "sheet": moments of a moving picture side by side, every one of them sharp from the start)."""
    eal = unreal.EditorAssetLibrary
    name = picture_name(path)
    here = eal.does_asset_exist(folder + "/" + name)
    if not (led.like("picture " + name, file_print(path)) and here):
        if here:
            eal.delete_asset(folder + "/" + name)
        import_file(unreal, path, folder, None, name)
        led.keep("picture " + name, file_print(path))
    t = eal.load_asset(folder + "/" + name)
    if not isinstance(t, unreal.Texture2D):
        led.lose("picture " + name)
        raise RuntimeError(os.path.basename(path) + " was not imported")
    kinds = unreal.TextureCompressionSettings
    want = {"srgb": use == "color", "compression_settings": {"color": kinds.TC_DEFAULT, "normal": kinds.TC_NORMALMAP, "surface": kinds.TC_MASKS, "sheet": kinds.TC_BC7}[use],
            "never_stream": use == "sheet", "virtual_texture_streaming": False, "flip_green_channel": use == "normal" and "_nor_gl" in os.path.basename(path)}
    if any(t.get_editor_property(k) != v for k, v in want.items()):
        t.set_editor_properties(want)
        eal.save_loaded_asset(t)
    return t


def make_mark(unreal, base, own):
    """The paint of what is on a wall or a floor rather than of it: a sign painted on the bricks, a stain, a leak, scuffs (a decal: the game lays
    each over whatever is there). Its picture's see-through part says how much of it there is."""
    g = Graph(unreal, "M_SC_Mark", base + "/Paints", material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    pic = g.node("TextureSampleParameter2D", -900, 0, parameter_name="Color", texture=own["plain"], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    g.give(g.op("Multiply", pic, g.colour("Tint", (1.0, 1.0, 1.0, 1.0), -900, 250), -550, 0, "RGB"), "", "BASE_COLOR")
    g.give(g.number("Rough", 0.7, -550, 250), "", "ROUGHNESS")
    g.give(g.op("Multiply", pic, g.number("Opacity", 1.0, -900, 450), -550, 400, "A"), "", "OPACITY")
    return g.done()


# What is seen in a cut stone: the look goes in, is bent, meets one of the eight big facets underneath (or a small one near the edge), is thrown
# across to the one opposite and out through the top again, each colour a little further than the next. What it finds up there: a ceiling of lamps
# (sparks), walls (soft patches), and where it cannot get out, or meets whoever is looking, darkness. Every stone has its own numbers: its place in
# the picture is a whole number (which stone) and -0.45 to 0.45 across it. Far away it is its own average.
GEM_LOOK = """float2 which = floor(UV + 0.5);
float2 p = (UV - which) / 0.45;
float seed = dot(which, float2(1.7, 0.9)) + 0.37;
float3 v = normalize(View);
float wide = saturate((max(length(Dx), length(Dy)) / 0.45 - 0.25) / 0.6);
#if defined(LUMEN_CARD_CAPTURE) && LUMEN_CARD_CAPTURE
wide = 1;
#endif
const float turn = 0.78539816;
float3 seen = 0;
for (int c = 0; c < 3; c++)
{
    float n = c == 0 ? 2.36 : c == 1 ? 2.42 : 2.50;
    float3 d = float3(-v.xy / n, 0);
    d.z = -sqrt(saturate(1 - dot(d.xy, d.xy)));
    float2 q = p - d.xy / d.z * 0.5;
    float a = atan2(q.y, q.x + 1e-5) / turn, s = floor(a + 0.5), f = a - s;
    bool small = length(q) > 0.50 + 0.42 * abs(f);
    float t = (small ? s + 0.30 * sign(f) : s) * turn;
    float2 lean = small ? float2(0.672, 0.7405) : float2(0.654, 0.7565);
    float3 r = reflect(d, float3(-cos(t) * lean.x, -sin(t) * lean.x, lean.y));
    t = floor(atan2(r.y, r.x + 1e-5) / turn + 0.5) * turn;
    r = reflect(r, float3(-cos(t) * 0.654, -sin(t) * 0.654, 0.7565));
    float2 e = r.xy * n;
    float up = sqrt(saturate(1 - dot(e, e)));
    float2 cell = e * 4.2 + seed * float2(1.7, 0.9), at = floor(cell);
    cell = cell - at - 0.5;
    float h = frac(sin(dot(at, float2(127.1, 311.7))) * 43758.5453), h2 = frac(sin(dot(at.yx, float2(127.1, 311.7)) + 231.6) * 43758.5453);
    float lamp = h > 0.76 ? pow(saturate(1 - dot(cell, cell) * 3.2), 2) * (0.15 + 0.85 * h2 * h2 * h2) * Power : 0;
    at = floor(e * 2.6 + float2(seed, -seed));
    h = frac(sin(dot(at, float2(127.1, 311.7)) + 127.0) * 43758.5453);
    float wall = (4 + 66 * h * h) * (0.35 + 0.65 * up);
    float self = saturate((length(e - v.xy) - 0.08) / 0.14);
    float out1 = dot(e, e) > 1 ? 1.2 : (lamp + wall) * self * (0.55 + 0.45 * up);
    out1 = lerp(out1, Power * 0.02 + 16, wide);
    seen[c] = out1 * pow(Tint[c], 1.6) + (dot(e, e) > 1 ? 0 : lamp * 0.10 * (1 - wide));
}
return seen;"""


def make_gem(unreal, base):
    """A cut stone's paint: what is seen in it (GEM_LOOK), and the room mirrored on its facets."""
    g = Graph(unreal, "M_SC_Gem", base + "/Paints", used_with_instanced_static_meshes=True, used_with_nanite=True)
    node, join, give = g.node, g.join, g.give
    tint = g.colour("Tint", (1.0, 1.0, 1.0, 1.0), -900, -300)
    look = node("Custom", -450, 0, code=GEM_LOOK, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="GemLook")
    pins = []
    for name in ("UV", "View", "Dx", "Dy", "Power", "Tint"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    look.set_editor_property("inputs", pins)
    uv = node("TextureCoordinate", -1200, 0)
    join(uv, "", look, "UV")
    view = node("Transform", -900, 100, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    join(node("CameraVectorWS", -1200, 150), "", view, "")
    join(view, "", look, "View")
    for k, (kind, pin) in enumerate((("DDX", "Dx"), ("DDY", "Dy"))):
        d = node(kind, -900, 250 + 100 * k)
        join(uv, "", d, "")
        join(d, "", look, pin)
    join(g.number("Power", 600.0, -900, 480), "", look, "Power")
    join(tint, "", look, "Tint")
    give(look, "", "EMISSIVE_COLOR")
    give(g.mix_colour((0.17, 0.17, 0.17), g.op("Multiply", tint, 0.17, -500, -300), node("Constant", -500, -180, r=0.6), -250, -250), "", "BASE_COLOR")
    give(node("Constant", -250, -100, r=1.0), "", "METALLIC")
    give(g.number("Rough", 0.02, -250, 150), "", "ROUGHNESS")
    return g.done()


def make_paint(unreal, base, kind, own, thin=True):
    """One of the paints everything in the rooms and the towns wears (paint_of's kinds), its pictures and numbers left open for each thing's own
    instance of it. It can be put on many copies of a thing at once (each a touch lighter or darker than the next) and on Nanite's meshes, which
    the importer's own materials cannot: that is what left the chairs grey. own: the paints' own pictures, by name."""
    blend, shading = unreal.BlendMode, unreal.MaterialShadingModel
    settings = {"used_with_instanced_static_meshes": True, "used_with_nanite": True}
    if kind in ("sheet", "cut", "leaf"):
        settings["two_sided"] = True
    if kind in ("cut", "leaf"):
        settings["blend_mode"] = blend.BLEND_MASKED
    if kind == "leaf":
        settings["shading_model"] = shading.MSM_TWO_SIDED_FOLIAGE
    if kind == "glass":
        settings = {"used_with_instanced_static_meshes": True, "blend_mode": blend.BLEND_TRANSLUCENT, "screen_space_reflections": True,
                    "translucency_lighting_mode": unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING}
        if thin:
            settings["shading_model"] = shading.MSM_THIN_TRANSLUCENT
    g = Graph(unreal, "M_SC_" + kind.capitalize(), base + "/Paints", **settings)
    types = unreal.MaterialSamplerType

    def picture(name, tex, sampler, x, y, at=None):
        t = g.node("TextureSampleParameter2D", x, y, parameter_name=name, texture=own[tex], sampler_type=sampler)
        if at is not None:
            g.join(at, "", t, "UVs")
        return t

    tint = g.colour("Tint", (1.0, 1.0, 1.0, 1.0), -1500, -700)
    if kind == "glass":
        # what gets through it (its tint, a little at a time: twice through a thick pane is greener than once), and a skin that mirrors the room,
        # with fingers on it
        opacity = g.number("Opacity", 0.16, -1500, -450)
        uv = g.node("TextureCoordinate", -1800, 100)
        touched = g.node("TextureSample", -1300, 100, texture=own["marks"], sampler_type=types.SAMPLERTYPE_MASKS)
        g.join(g.op("Multiply", uv, g.number("MarksTile", 1.0, -1800, 250), -1550, 150), "", touched, "UVs")
        smears = g.clamped(g.op("Multiply", g.op("Add", touched, touched, -1100, 100, "R", "G"), g.number("Marks", 0.15, -1300, 350), -950, 150), -800, 150)
        g.give(g.mix(g.number("Rough", 0.03, -950, 0), 0.35, smears, -600, 50), "", "ROUGHNESS")
        g.give(g.node("Constant3Vector", -600, -100, constant=unreal.LinearColor(0.0, 0.0, 0.0, 0.0)) if thin else tint, "", "BASE_COLOR")
        if thin:
            through = g.node("ThinTranslucentMaterialOutput", -200, 400)
            g.join(g.mix_colour((1.0, 1.0, 1.0), tint, opacity, -500, 400), "", through, "")
            g.give(g.op("Multiply", smears, 0.06, -500, 250), "", "OPACITY")
        else:
            edge = g.node("Fresnel", -900, 500, exponent=4.0, base_reflect_fraction=0.03)
            g.give(g.mix(opacity, 0.85, edge, -500, 300), "", "OPACITY")
        return g.done()

    colour = picture("Color", "plain", types.SAMPLERTYPE_COLOR, -1500, -500)
    surface = picture("Surface", "full", types.SAMPLERTYPE_MASKS, -1500, 0)
    uv = g.node("TextureCoordinate", -2600, 300)
    # use: patches and smears over the whole of it, larger than its own picture, so that a wall does not look tiled
    wide = g.op("Multiply", uv, g.number("WearTile", 0.19, -2600, 450), -2300, 350)
    marks = g.node("TextureSample", -2100, 350, texture=own["wear"], sampler_type=types.SAMPLERTYPE_MASKS)
    g.join(wide, "", marks, "UVs")
    wear = g.number("Wear", 0.0, -2100, 650)
    patch = g.op("Add", g.op("Multiply", marks, 0.65, -1850, 330, "R"), g.op("Multiply", marks, 0.35, -1850, 460, "G"), -1650, 380)
    centred = g.op("Subtract", patch, 0.5, -1500, 380)
    dirt = g.op("Multiply", centred, wear, -1350, 400)          # (-wear/2 to wear/2)
    # hands have been on it, things have been dragged over it, dust has settled: real marks, dulling its shine more than its colour
    touched = g.node("TextureSample", -2100, 1700, texture=own["marks"], sampler_type=types.SAMPLERTYPE_MASKS)
    g.join(g.op("Multiply", uv, g.number("MarksTile", 1.0, -2600, 1800), -2300, 1700), "", touched, "UVs")
    much = g.number("Marks", 0.0, -2100, 1950)
    smears = g.clamped(g.op("Multiply", g.op("Add", g.op("Multiply", touched, 0.7, -1850, 1650, "R"), g.op("Multiply", touched, 0.8, -1850, 1780, "G"), -1650, 1700), much, -1500, 1720), -1350, 1720)
    dusty = g.clamped(g.op("Multiply", touched, g.number("Dust", 0.0, -2100, 2050), -1850, 2000, "B"), -1650, 2000)
    # each copy of a thing a touch lighter or darker
    chance = g.op("Multiply", g.op("Subtract", g.node("PerInstanceRandom", -2100, 800), 0.5, -1850, 800), g.number("Vary", 0.09, -2100, 900), -1650, 820)
    level = g.op("Add", g.op("Add", dirt, chance, -1150, 500), 1.0, -1000, 500)
    clean = g.op("Multiply", g.op("Multiply", colour, tint, -1200, -600, "RGB"), level, -900, -500)
    painted = g.node("LinearInterpolate", -650, -450)
    g.join(clean, "", painted, "A")
    g.join(g.node("Constant3Vector", -900, -300, constant=unreal.LinearColor(0.30, 0.275, 0.24, 0.0)), "", painted, "B")
    g.join(dusty, "", painted, "Alpha")
    # velvet and suede: their pile catches the light seen along it
    pile = g.op("Multiply", g.node("Fresnel", -900, -850, exponent=3.0, base_reflect_fraction=0.0), g.op("Multiply", g.number("Fuzz", 0.0, -900, -950), 2.0, -700, -950), -550, -850)
    painted = g.op("Multiply", painted, g.op("Add", pile, 1.0, -400, -800), -250, -500)
    g.give(painted, "", "BASE_COLOR")
    g.give(g.op("Multiply", surface, g.op("Multiply", g.number("Metal", 0.0, -1350, 0), g.op("Subtract", g.node("Constant", -1500, 60, r=1.0), dusty, -1350, 80), -1150, 20), -950, 0, "B"), "", "METALLIC")
    # shine: its own, dulled and polished in patches; smears and scratches go towards half dull, dust right to dull
    shine = g.op("Multiply", surface, g.number("Rough", 0.6, -1200, 120), -950, 120, "G")
    used = g.op("Add", g.op("Multiply", centred, g.op("Multiply", wear, 1.6, -1150, 640), -950, 620), 1.0, -800, 620)
    handled = g.mix(g.op("Multiply", shine, used, -700, 150), 0.48, smears, -520, 180)
    g.give(g.clamped(g.mix(handled, 0.85, dusty, -380, 200), -250, 200), "", "ROUGHNESS")
    g.give(g.mix(1.0, surface, g.number("Shade", 0.0, -1200, 240), -950, 240, bo="R"), "", "AMBIENT_OCCLUSION")
    # bumps: its own picture's, and over them the fine pattern of what it is made of (cloth, leather, the skin of paint)
    bumps = picture("Normal", "flat", types.SAMPLERTYPE_NORMAL, -1500, 1000)
    fine = picture("Detail", "grain", types.SAMPLERTYPE_NORMAL, -1850, 1250, g.op("Multiply", uv, g.number("DetailTile", 6.0, -2600, 1300), -2300, 1250))

    def sideways(t, much, x, y):          # (a normal's lean, times much; nothing up or down)
        two = g.node("AppendVector", x, y)
        g.join(much, "", two, "A")
        g.join(much, "", two, "B")
        three = g.node("AppendVector", x + 150, y)
        g.join(two, "", three, "A")
        g.join(g.node("Constant", x, y + 120, r=0.0), "", three, "B")
        return g.op("Multiply", t, three, x + 300, y, "RGB")

    lean = g.op("Add", sideways(bumps, g.number("Bump", 1.0, -1500, 1200), -1250, 1050), sideways(fine, g.number("DetailBump", 0.0, -1500, 1400), -1250, 1300), -800, 1150)
    g.give(g.op("Add", lean, g.node("Constant3Vector", -800, 1350, constant=unreal.LinearColor(0.0, 0.0, 1.0, 0.0)), -600, 1200), "", "NORMAL")
    if kind in ("cut", "leaf"):
        g.give(colour, "A", "OPACITY_MASK")
    if kind == "leaf":
        g.give(g.op("Multiply", painted, g.colour("Through", (0.55, 0.62, 0.3, 0.0), -900, -300), -450, -300), "", "SUBSURFACE_COLOR")
    shining = picture("Glow", "plain", types.SAMPLERTYPE_COLOR, -1500, 2250)
    lit = g.op("Multiply", g.op("Multiply", shining, g.colour("GlowColor", (1.0, 1.0, 1.0, 0.0), -1500, 2450), -1200, 2300, "RGB"), g.number("GlowPower", 0.0, -1200, 2450), -950, 2350)
    g.give(lit, "", "EMISSIVE_COLOR")
    return g.done()


def paint_everything(unreal, base, spec, src_root, work, meshes, log, warn, led):
    """Every wall, floor and thing dressed: the paints made, every picture brought in once, an instance of a paint for every surface and every
    model's material, and those put on the meshes by their slots' names. Returns how many instances there are, and {name: path} of the marks."""
    eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    folder = base + "/Paints"
    if not led.any("paint") and eal.does_directory_exist(folder):
        eal.delete_directory(folder)
    own, prints = {}, []
    wanted = paints_wanted(spec, src_root)
    fines = [os.path.join(src_root, d[0]) for d in DETAILS.values() if d[0]]
    tell_apart([p[k] for p in wanted.values() for k in ("color", "normal", "surface", "glow_color")] + fines + [os.path.join(src_root, d["pic"]) for d in spec.get("marks", {}).values()])
    for key, path, use in (("plain", plain_map(os.path.join(work, "Plain.png"), (255, 255, 255)), "color"), ("full", plain_map(os.path.join(work, "Full.png"), (255, 255, 255)), "surface"),
                           ("flat", plain_map(os.path.join(work, "Flat.png"), (128, 128, 255)), "normal"), ("wear", wear_map(os.path.join(work, "Wear.png")), "surface"),
                           ("grain", grain_map(os.path.join(work, "Grain.png")), "normal"), ("brushed", brushed_map(os.path.join(work, "Brushed.png")), "normal"),
                           ("marks", os.path.join(src_root, MARKS) if os.path.isfile(os.path.join(src_root, MARKS)) else plain_map(os.path.join(work, "None.png"), (0, 0, 0)), "surface")):
        own[key] = bring_picture(unreal, base + "/Pictures", path, use, led)
        prints.append(file_print(path))
    paints = {}
    painter, cutter = stamp_of(prints, inspect.getsource(make_paint), inspect.getsource(Graph)), stamp_of(GEM_LOOK, inspect.getsource(make_gem), inspect.getsource(Graph))
    for kind in sorted(set(p["kind"] for p in wanted.values())):
        there, how = folder + "/M_SC_" + kind.capitalize(), cutter if kind == "gem" else painter
        if led.same("master " + kind, how) and eal.does_asset_exist(there):
            paints[kind] = eal.load_asset(there)
            continue
        try:
            paints[kind] = make_gem(unreal, base) if kind == "gem" else make_paint(unreal, base, kind, own)
        except Exception as e:
            if kind != "glass":
                raise
            warn("really clear glass: %s (the plainer kind instead)" % e)
            eal.delete_asset(there)
            paints[kind] = make_paint(unreal, base, kind, own, False)
        led.keep("master " + kind, how)
    made, marks = {}, {}

    def dress(name):          # (the paint of that name itself, not where it is)
        if isinstance(made.get(name), str):
            made[name] = eal.load_asset(made[name])
        return made.get(name)

    for n, (name, p) in enumerate(sorted(wanted.items())):
        if n % 20 == 0:
            log("Sunset City interiors: importing %d of %d: the paints" % (n + 1, len(wanted)))
        fine = DETAILS.get(p["detail"], (None,))[0]
        what = dict(p, detail_print=file_print(os.path.join(src_root, fine)) if fine else None, **{k: file_print(p[k]) for k in ("color", "normal", "surface", "glow_color")})
        shared = [picture_name(p[k]) for k in ("color", "normal", "surface", "glow_color") if p[k] and _stem(p[k]).lower() in _twice]
        if shared:
            what["pictures"] = shared
        if led.same("paint " + name, stamp_of(PAINTED, what)) and eal.does_asset_exist(folder + "/MI_" + name):
            made[name] = folder + "/MI_" + name
            continue
        wrong = []
        try:
            mi = eal.load_asset(folder + "/MI_" + name) if eal.does_asset_exist(folder + "/MI_" + name) else None
            if isinstance(mi, unreal.MaterialInstanceConstant):
                mel.clear_all_material_instance_parameters(mi)
            else:
                mi = tools.create_asset("MI_" + name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mel.set_material_instance_parent(mi, paints[p["kind"]])
            mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(p["tint"][0], p["tint"][1], p["tint"][2], 1.0))
            numbers = {"Rough": p["rough"], "Marks": p["marks"], "MarksTile": p["marks_tile"]}
            if p["kind"] == "gem":
                numbers = {"Rough": p["rough"], "Power": p["gem"]}
            elif p["kind"] == "glass":
                numbers["Opacity"] = p["opacity"]
            else:
                numbers.update({"Metal": p["metal"], "Shade": p["shade"], "Bump": p["bump"], "Wear": p["wear"], "DetailBump": p["detail_bump"], "DetailTile": p["detail_tile"],
                                "Dust": p["dust"], "Vary": p["vary"], "GlowPower": p["power"], "Fuzz": p.get("fuzz", 0.0)})
                if p["detail_bump"] > 0 and p["detail"] != "grain":
                    try:
                        mel.set_material_instance_texture_parameter_value(mi, "Detail", bring_picture(unreal, base + "/Pictures", os.path.join(src_root, fine), "normal", led) if fine else own[p["detail"]])
                    except Exception as e:
                        wrong.append("a picture of %s: %s" % (name, e))
                for param, key, use in (("Color", "color", "color"), ("Normal", "normal", "normal"), ("Surface", "surface", "surface"), ("Glow", "glow_color", "color")):
                    if p[key]:
                        try:
                            mel.set_material_instance_texture_parameter_value(mi, param, bring_picture(unreal, base + "/Pictures", p[key], use, led))
                        except Exception as e:
                            wrong.append("a picture of %s: %s" % (name, e))
                if p["power"] > 0:
                    mel.set_material_instance_vector_parameter_value(mi, "GlowColor", unreal.LinearColor(p["glow"][0], p["glow"][1], p["glow"][2], 0.0))
            for k, v in numbers.items():
                mel.set_material_instance_scalar_parameter_value(mi, k, v)
            mel.update_material_instance(mi)
            eal.save_loaded_asset(mi)
            made[name] = mi
            if not wrong:
                led.keep("paint " + name, stamp_of(PAINTED, what))
        except Exception as e:
            wrong.append("the paint of %s: %s (a plain colour stands in for it)" % (name, e))
        if wrong:
            led.lose("paint " + name)          # (another go at it next time)
            for w in wrong:
                warn(w)
    for what, r in led.gone("paint"):
        if eal.does_asset_exist(folder + "/MI_" + what.split(" ", 1)[1]):
            eal.delete_asset(folder + "/MI_" + what.split(" ", 1)[1])
    # pictures the game itself asks for by name
    for name, rel in sorted(spec.get("pictures", {}).items()):
        try:
            bring_picture(unreal, base + "/Pictures", os.path.join(src_root, rel), "sheet", led)
        except Exception as e:
            warn("the picture " + name + " is not there: " + str(e))
    # what is painted, stained or scuffed on them
    try:
        how = stamp_of(prints, inspect.getsource(make_mark), inspect.getsource(Graph))
        mark = None
        if spec.get("marks"):
            mark = eal.load_asset(folder + "/M_SC_Mark") if led.same("master mark", how) and eal.does_asset_exist(folder + "/M_SC_Mark") else make_mark(unreal, base, own)
            led.keep("master mark", how)
        for name, d in sorted(spec.get("marks", {}).items()):
            there = folder + "/MI_SCD_" + name + "_X"
            sign = stamp_of(PAINTED, d, file_print(os.path.join(src_root, d["pic"])))
            if led.same("mark " + name, sign) and eal.does_asset_exist(there):
                marks["SCD_" + name + "_X"] = there + "." + there.rsplit("/", 1)[1]
                continue
            mi = eal.load_asset(there) if eal.does_asset_exist(there) else tools.create_asset("MI_SCD_" + name + "_X", folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mel.set_material_instance_parent(mi, mark)
            mel.set_material_instance_texture_parameter_value(mi, "Color", bring_picture(unreal, base + "/Pictures", os.path.join(src_root, d["pic"]), "color", led))
            c = d.get("color", [1.0, 1.0, 1.0])
            mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(c[0], c[1], c[2], 1.0))
            mel.set_material_instance_scalar_parameter_value(mi, "Rough", d.get("rough", 0.7))
            mel.set_material_instance_scalar_parameter_value(mi, "Opacity", d.get("opacity", 1.0))
            mel.update_material_instance(mi)
            eal.save_loaded_asset(mi)
            marks["SCD_" + name + "_X"] = mi.get_path_name()
            led.keep("mark " + name, sign)
    except Exception as e:
        warn("what is painted on the walls: %s" % e)
    # on with them
    bare = set()
    for n, (tok, path) in enumerate(sorted(meshes.items())):
        if n % 20 == 0:
            log("Sunset City interiors: importing %d of %d: painting" % (n + 1, len(meshes)))
        r = led.made.get("shape " + tok, {})
        if r.get("painted") and not any(b in made for b in r.get("bare", ())):
            bare.update(r.get("bare", ()))
            continue          # (it wears them already)
        sm = eal.load_asset(path)
        if not isinstance(sm, unreal.StaticMesh):
            continue
        changed, without = False, []
        for i, slot in enumerate(sm.get_editor_property("static_materials")):
            name = str(slot.get_editor_property("material_slot_name"))
            mi = dress(name)
            if mi is None:
                without.append(name)
            elif slot.get_editor_property("material_interface") != mi:
                sm.set_material(i, mi)
                changed = True
        if changed:
            eal.save_loaded_asset(sm)
        bare.update(without)
        r.update(painted=True, bare=without)
    bare = sorted(b for b in bare if not b.startswith("SCP_"))
    if bare:
        warn("%d parts have no paint (%s) (a plain colour stands in for it)" % (len(bare), ", ".join(bare[:6])))
    return len(made), marks


PAINTED = 1          # (another number: every instance of a paint is set up again)


def paint_in_unreal(src_root, json_path, report_path):
    """Everything's paint, and what else the editor makes itself (the view through an open door, the seas): in a run of their own, with a renderer
    (Unreal 5.9 makes no materials without one, and brings the models in many times slower with one). Lists them in the report run_in_unreal wrote."""
    import unreal

    with open(json_path) as f:
        spec = json.load(f)
    with open(report_path) as f:
        report = [l for l in f.read().splitlines() if l]
    base = "/Game/SunsetCity/Interiors"
    eal = unreal.EditorAssetLibrary
    work = os.path.join(src_root, "_built")
    os.makedirs(work, exist_ok=True)
    led = ledger_of(unreal, work)
    lines, warnings, painted = [], [], 0
    try:
        meshes = dict(l.split("=", 1) for l in report if l.startswith(("SCM_", "SCR_")) and "=" in l)
        painted, marks = paint_everything(unreal, base, spec, src_root, work, meshes, unreal.log, warnings.append, led)
        lines.extend("%s=%s" % m for m in sorted(marks.items()))
    except Exception as e:
        warnings.append("the paints: %s (plain colours stand in for it)" % e)

    def there(what, sign, folder):          # (made before from the same things: its lines in the report; else its folder cleared for it to be made)
        r = led.same(what, sign)
        if r and all(eal.does_asset_exist(l.split("=", 1)[1]) for l in r["lines"]):
            lines.extend(r["lines"])
            return True
        if eal.does_directory_exist(base + folder):
            eal.delete_directory(base + folder)
        return False

    # the view through an open door, and out of a window
    smears = os.path.join(src_root, MARKS)
    smears = smears if os.path.isfile(smears) else plain_map(os.path.join(work, "None.png"), (0, 0, 0))
    sign = stamp_of(inspect.getsource(make_portal), inspect.getsource(make_view), inspect.getsource(Graph), LOOK_OUT, STREET_LEVEL, file_print(smears))
    if not there("other doors", sign, "/Doors"):
        n, w = len(lines), len(warnings)
        try:
            portal = make_portal(unreal, base)
            if portal:
                lines.append("SCX_portal_X=" + portal)
        except Exception as e:
            warnings.append("the view through an open door: %s (a plain glow stands in for it)" % e)
        try:
            lines.append("SCX_view_X=" + make_view(unreal, base, bring_picture(unreal, base + "/Pictures", smears, "surface", led)))
        except Exception as e:
            warnings.append("the street in the windows: %s (plain daylight stands in for it)" % e)
        if len(warnings) == w:
            led.keep("other doors", sign, lines=lines[n:])
    # the sea round an island: its two pictures made here, then its paint
    waves, seas = None, spec.get("seas", {})
    sign = stamp_of(seas, inspect.getsource(make_water), inspect.getsource(wave_map), inspect.getsource(sea_map), inspect.getsource(Graph))
    n, w, done = len(lines), len(warnings), there("other seas", sign, "/Sea")
    for name, sea in [] if done else sorted(seas.items()):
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
    if not done and len(warnings) == w:
        led.keep("other seas", sign, lines=lines[n:])
    led.save()
    for w in warnings:
        lines.append("#warning " + w)
        unreal.log_warning("Sunset City interiors: " + w)
    old = [l for l in report if not l.startswith(("SCX_", "SCD_")) and not l.startswith("#painted") and "stands in for it)" not in l and "a picture of " not in l]
    lines.append("#painted %d" % (painted + len([l for l in lines if l.startswith("SCX_")])))
    with open(report_path, "w") as f:
        f.write("\n".join(old + lines) + "\n")


def run_in_unreal(src_root, json_path, report_path):
    """The shapes of every room piece and model, into the project (their paint comes after: paint_in_unreal)."""
    import unreal

    def log(msg):
        unreal.log(msg)

    with open(json_path) as f:
        spec = json.load(f)
    base = "/Game/SunsetCity/Interiors"
    eal = unreal.EditorAssetLibrary
    lines = ["# Sunset City's interiors (made by Interiors/sunset_interiors.py; the game reads this)"]
    warnings = []
    work = os.path.join(src_root, "_built")
    os.makedirs(work, exist_ok=True)
    led = ledger_of(unreal, work)
    if not led.any("shape") and eal.does_directory_exist(base):
        eal.delete_directory(base)
    orders, flat = shapes_only(unreal), shapes_only(unreal, False)
    # (Nanite draws no see-through glass, and is not worth it for water and wires)
    see_through = set(n for n, s in spec["surfaces"].items() if s.get("alpha", 1.0) < 1.0)
    no_nanite = set(piece_token(r, p) for r, room in spec["rooms"].items() for p, shapes in room["pieces"].items()
                    if p in ("sea", "wires") or any(sh["s"] in see_through for sh in shapes))
    no_nanite.update(model_token(k) for k, m in spec["models"].items() if m.get("clear"))

    def meshes_in(folder, some=None):
        """{token: object path} for every static mesh under folder whose name carries a token (SCM_..._X, SCR_..._X, SCP_..._X), or only some of them."""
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
                if some is not None and tok not in some:
                    continue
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
        import_file(unreal, write_probe(work), base + "/Probe", orders)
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
    fresh, found = {}, {}
    for n, (tok, path, kind, size) in enumerate(made):
        sign = shape_print(path, tok not in no_nanite)
        r = led.same("shape " + tok, sign)
        if r and r.get("path") and eal.does_asset_exist(r["path"]):
            found[tok] = r["path"]
            continue
        log("Sunset City interiors: importing %d of %d: %s" % (n + 1, len(made), tok))
        old = led.made.get("shape " + tok, {}).get("path")
        if old and eal.does_asset_exist(old):
            eal.delete_asset(old)
        led.lose("shape " + tok)
        fresh[tok] = sign
        try:
            import_file(unreal, path, base + ("/Models" if kind == "model" else "/Rooms"), flat if tok in no_nanite else orders)
        except Exception as e:
            warnings.append("%s: %s" % (tok, e))
    for what, r in led.gone("shape"):
        if r.get("path") and eal.does_asset_exist(r["path"]):
            eal.delete_asset(r["path"])
    log("Sunset City interiors: %d brought in, %d there already" % (len(fresh), len(found)))

    # 4. what is there now
    if fresh:
        eal.save_directory(base, only_if_is_dirty=True, recursive=True)
        found.update(meshes_in(base, fresh))
    for tok, path, kind, size in made:
        p = found.get(tok)
        if not p:
            warnings.append("%s was not imported" % tok)
            continue
        lines.append("%s=%s" % (tok, p))
        if tok in fresh:
            led.keep("shape " + tok, fresh[tok], path=p, painted=False)
        if size and tok in fresh:
            lo, hi = bounds(p)
            got = [hi[i] - lo[i] for i in range(3)]
            if any(abs(got[i] - size[i]) > max(2.0, 0.05 * size[i]) for i in range(3)):
                warnings.append("%s came in %s cm, not %s" % (tok, [round(v) for v in got], [round(v) for v in size]))
    for w in warnings:
        lines.append("#warning " + w)
        unreal.log_warning("Sunset City interiors: " + w)
    led.save()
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
    soft = os.path.join(tmp, "SCR_t_soft_X.gltf")
    export_piece(soft, "SCR_t_soft_X", [{"t": "box", "min": [0, 0, 0], "max": [40, 30, 20], "s": "w"}, {"t": "cyl", "c": [100, 100, 50], "len": 100, "r": 20, "s": "w", "n": 12},
                                        {"t": "cyl", "c": [200, 100, 50], "len": 80, "r": 10, "s": "w", "axis": "x"}], {"w": {"size": 2.0}}, tmp, ax, 0.3)
    rounded = load_model(soft)[1]
    whole = [ax.to_ue(v) for p in rounded.values() for v in p.pos[:96]]
    check(faces_out(rounded, ax) and min(p[0] for p in whole) == 0 and abs(max(p[2] for p in whole) - 20) < 1e-6 and sum(len(p.idx) for p in rounded.values()) == 3 * (44 + (12 + 20) * 8),
          "with their edges rounded off they still do, and are no smaller")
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
    lit = {"name": "GLOW_screen", "pbrMetallicRoughness": {"baseColorTexture": {"index": 3}}}
    bulb = {"name": "bulb", "pbrMetallicRoughness": {"baseColorTexture": {"index": 3}}}
    check(fix_material(lit, None, {"GLOW_screen": 90}) and lit["emissiveTexture"]["index"] == 3 and lit["emissiveFactor"] == [1.0, 1.0, 1.0]
          and fix_material(bulb, None, {"bulb": 900}) and "emissiveTexture" not in bulb, "a lit screen shines through its own picture")
    png = sea_map(os.path.join(tmp, "d.png"), {"z": -100, "ground": {"nx": 4, "d": 100, "h": [-900] * 5 + [0, 0] + [-900] * 5}}, 40)
    data = open(png, "rb").read()
    row = zlib.decompress(data[data.index(b"IDAT") + 4:-16])
    check(len(row) == 40 * (40 * 4 + 1) and row[4] == 255 and row[20 * 161 + 1 + 20 * 4 + 3] == 0, "the sea's map is deep at its edge and dry in the middle")
    pts = [ax.to_ue(v) for p in prims.values() for v in p.pos]
    check(abs(max(p[0] for p in pts) - 400) < 1e-3 and abs(min(p[2] for p in pts) + 30) < 1e-3, "and are where they were put, in cm")
    # what each thing wears
    os.makedirs(os.path.join(tmp, "models", "chair_01"))
    with open(os.path.join(tmp, "models", "chair_01", "SCM_chair_X.gltf"), "w") as f:
        json.dump({"images": [{"uri": "textures/a%20diff_1k.jpg"}, {"uri": "textures/a_nor_gl_1k.jpg"}, {"uri": "textures/a_arm_1k.jpg"}], "textures": [{"source": 0}, {"source": 1}, {"source": 2}],
                   "materials": [{"name": "SCM_chair_X_m0", "doubleSided": True, "occlusionTexture": {"index": 2}, "normalTexture": {"index": 1, "scale": 0.5},
                                  "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 2}}},
                                 {"name": "SCM_chair_X_m1", "alphaMode": "MASK", "emissiveFactor": [1, 0.5, 0], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 900}}}]}, f)
    worn = paints_wanted({"surfaces": {"w": {"maps": {"diff": "surfaces/w/w_diff_1k.jpg", "arm": "surfaces/w/w_arm_1k.jpg"}, "color": [0.5, 0.4, 0.2], "lift": 2.0}, "glass": {"alpha": 0.2, "rough": 0.03},
                                       "palm_leaf": {"color": [0.1, 0.2, 0.05], "double": True}, "lamp": {"color": [1, 0.9, 0.8], "glow": 7000}},
                          "models": {"chair": {"id": "chair_01"}, "gone": {"id": "not_there"}}}, tmp)
    w, c0, c1 = worn["SCS_w_X"], worn["SCM_chair_X_m0"], worn["SCM_chair_X_m1"]
    check(len(worn) == 6 and w["tint"] == [1.0, 0.8, 0.4] and w["color"] == os.path.join(tmp, "surfaces", "w", "w_diff_1k.jpg") and w["shade"] == 1.0 and w["wear"] > 0 and w["kind"] == "solid",
          "a wall wears its own pictures, brightened by its lift, and some use")
    check(worn["SCS_glass_X"]["kind"] == "glass" and worn["SCS_glass_X"]["opacity"] == 0.2 and worn["SCS_palm_leaf_X"]["kind"] == "leaf" and worn["SCS_lamp_X"]["power"] == 7000 and worn["SCS_lamp_X"]["wear"] == 0,
          "glass is seen through, leaves let the light through, a lamp glows clean")
    check(c0["kind"] == "sheet" and c0["color"] == os.path.join(tmp, "models", "chair_01", "textures", "a diff_1k.jpg") and c0["bump"] == 0.5 and c0["metal"] == 1.0 and c1["kind"] == "cut" and c1["power"] == 900,
          "a chair wears its own (%s)" % c0["color"])
    cut = paints_wanted({"surfaces": {"stone": {"color": [0.9, 0.9, 1.0], "metal": 1.0, "rough": 0.02, "size": 1, "gem": 900}, "cloth": {"color": [0.1, 0.2, 0.1], "fuzz": 1.5}}}, tmp)
    check(cut["SCS_stone_X"]["kind"] == "gem" and cut["SCS_stone_X"]["gem"] == 900 and cut["SCS_cloth_X"]["kind"] == "solid" and cut["SCS_cloth_X"]["fuzz"] == 1.5, "a cut stone gets its own paint, velvet its pile")
    check(GEM_LOOK.count("{") == GEM_LOOK.count("}") and GEM_LOOK.count("(") == GEM_LOOK.count(")") and GEM_LOOK.rstrip().endswith("return seen;"), "and its sums are whole")
    for make, name in ((wear_map, "wear.png"), (grain_map, "grain.png"), (brushed_map, "brushed.png")):
        data = open(make(os.path.join(tmp, name), 64), "rb").read()
        raw = zlib.decompress(data[data.index(b"IDAT") + 4:-16])
        flat = [b for r in range(64) for b in raw[r * 193 + 1:(r + 1) * 193]]
        check(len(raw) == 64 * 193 and max(flat) - min(flat) > 60, "%s is a picture with something on it" % name)
    # an update makes again only what has changed
    wall = lambda s, x: (export_piece(town, "SCR_t_town_X", [{"t": "box", "s": "w", "min": [0, 0, 0], "max": [x, 100, 10]}], {"w": s}, tmp, ax), shape_print(town, True))[1]
    first = wall({"size": 2.0, "color": [1, 0, 0]}, 100)
    check(first == wall({"size": 2.0, "color": [0, 1, 0]}, 100) and first != wall({"size": 2.0, "color": [1, 0, 0]}, 120) and first != shape_print(town, False),
          "another colour does not bring a wall in again, another length does")
    book = os.path.join(tmp, "ledger.json")
    led = Ledger(book, "1")
    led.keep("shape a", "x", path="/a")
    led.keep("shape b", "y")
    led.keep("paint a", "z")
    led.save()
    led = Ledger(book, "1")
    check(led.same("shape a", "x")["path"] == "/a" and not led.same("shape a", "other") and led.any("paint") and [w for w, r in led.gone("shape")] == ["shape b"] and led.same("paint a", "z")
          and not Ledger(book, "2").made, "what is there already is known, what is not wanted any more is found, another version starts anew")
    # two people's models, each with a picture called the same but for a capital; a third with a copy of one of them
    names = {}
    for who, file, what in (("chair", "Material_baseColor.jpg", b"leather"), ("bust", "material_baseColor.jpg", b"stone"), ("rug", "wool.jpg", b"wool"), ("mat", "Wool.jpg", b"wool")):
        os.makedirs(os.path.join(tmp, "twice", who), exist_ok=True)
        names[who] = os.path.join(tmp, "twice", who, file)
        with open(names[who], "wb") as f:
            f.write(what)
    tell_apart(list(names.values()) + [None, os.path.join(tmp, "not there.jpg")])
    chair, bust, rug, mat = (picture_name(names[w]) for w in ("chair", "bust", "rug", "mat"))
    led.keep("picture " + rug, file_print(names["rug"]))
    check(chair.lower() != bust.lower() and chair.startswith("T_SC_Material_baseColor_") and rug == "T_SC_wool" and mat == "T_SC_Wool"
          and led.like("picture " + rug, file_print(names["mat"])) and not led.like("picture " + rug, file_print(names["bust"])),
          "different pictures of one name are each brought in under their own, capitals or not; the same picture twice is brought in once")
    _twice.clear()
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
        # measure <downloads> <catalog.json> <out.json> [new, or some models' names]: each model's size and shelves, normalised as the editor
        # will get it (new: only those out.json does not have)
        src_root, cat_path, out_path, some = argv[2], argv[3], argv[4], argv[5:]
        cat = json.load(open(cat_path))
        ax = Axes()
        out = json.load(open(out_path)) if some else {}
        for key, m in sorted(cat["models"].items()):
            if some and key not in some and not (some == ["new"] and key not in out):
                continue
            try:
                g, prims = load_model(model_source(src_root, m), m.get("node"), m.get("drop", ()))
                size = normalise(prims, ax, tuple(m.get("front", (0.0, 0.0, 1.0))), m.get("turn", 0.0), m.get("scale", 1.0))
                out[key] = {"size": [round(v, 1) for v in size], "levels": levels(prims, ax), "tris": sum(len(p.idx) // 3 for p in prims.values()),
                            "heights": heights(prims, ax)}
                wears = sorted(set(g.j["materials"][i].get("name", "").split(".")[0][len(SHARED):] for i in prims
                                   if i is not None and i >= 0 and g.j["materials"][i].get("name", "").startswith(SHARED)))
                if wears:
                    out[key]["wears"] = wears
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
