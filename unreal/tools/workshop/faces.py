"""What the MetaHuman presets look like and what state each is in, read straight from their files (no editor, no graphics card).

    python -I faces.py <folder with the presets' .uasset files> <folder for the pictures>

A package keeps its thumbnails and its asset's tags in its first part, before anything big. Each thumbnail is written out as it is (a PNG or a
JPEG), with a list for each kind of thumbnail (`kind_<name>.txt`, "picture|label" lines: sheet.ps1 lays those out on one page), and the tags go
to `tags.txt`. Nothing in the presets' folder is changed.
"""
import os
import re
import struct
import sys

PART = 48 << 20          # (as much of each file as is looked at: far more than its first part)
PNG, JPG = b"\x89PNG\r\n\x1a\n", b"\xff\xd8\xff"


def text(d, p):
    """The string at p (its length, then its letters and a nought), and where it ends; None when there is none."""
    if p < 0 or p + 4 > len(d):
        return None, p
    n = struct.unpack_from("<i", d, p)[0]
    p += 4
    if n == 0:
        return "", p
    if 0 < n < 65536 and p + n <= len(d) and d[p + n - 1] == 0:
        return d[p:p + n - 1].decode("latin-1"), p + n
    if -65536 < n < 0 and p - 2 * n <= len(d) and d[p - 2 * n - 2:p - 2 * n] == b"\0\0":
        return d[p:p - 2 * n - 2].decode("utf-16-le", "replace"), p - 2 * n
    return None, p


def tags(d):
    """The asset's tags: pairs of strings, found by one that is always there."""
    out = {}
    for known in (b"bHasHighResolutionTextures\0", b"bFixedBodyType\0", b"bHasFaceDNABlendshapes\0", b"RiggingState\0"):
        at = d.find(known)
        while at >= 0:
            p = at - 4
            for _ in range(64):
                key, q = text(d, p)
                value, q = text(d, q) if key else (None, q)
                if not key or value is None or not re.fullmatch(r"[\w .:/-]{1,80}", key):
                    break
                out.setdefault(key, value)
                p = q
            at = d.find(known, at + 1)
    return out


def named(d, at):
    """The name of the thumbnail that starts at `at`: the table of them has the name just before that number."""
    want, p = struct.pack("<i", at), -1
    while True:
        p = d.find(want, p + 1)
        if p < 0:
            return ""
        q = p - 1
        if q > 0 and d[q] == 0:
            r = q
            while r > 0 and 32 <= d[r - 1] < 127:
                r -= 1
            if q - r > 1 and r >= 4 and struct.unpack_from("<i", d, r - 4)[0] == q - r + 1:
                return d[r:q].decode("latin-1")


def pictures(d):
    for sign, ext in ((PNG, "png"), (JPG, "jpg")):
        p = d.find(sign)
        while p >= 0:
            if p >= 12:
                w, h, size = struct.unpack_from("<iii", d, p - 12)
                if 0 < w <= 4096 and 0 < abs(h) <= 4096 and 64 < size <= len(d) - p:
                    yield p - 12, w, abs(h), ext, d[p:p + size]
                    p += size - 1
            p = d.find(sign, p + 1)


def main():
    src, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    kinds, lines = {}, []
    for name in sorted(os.listdir(src)):
        if not name.endswith(".uasset"):
            continue
        path = os.path.join(src, name)
        with open(path, "rb") as f:
            d = f.read(PART)
        who = name[:-7]
        got = []
        for k, (at, w, h, ext, data) in enumerate(pictures(d)):
            label = re.sub(r"\W+", "_", (named(d, at) or "picture_%d" % k).split(".")[-1]).strip("_")
            label = label.replace(who.replace("-", "_"), "It")
            to = os.path.join(out, "%s_%d_%s.%s" % (who, k, label, ext))
            with open(to, "wb") as f:
                f.write(data)
            kinds.setdefault(label, []).append("%s|%s" % (to, who))
            got.append("%s %dx%d" % (label, w, h))
        lines.append("%s: %.1f MB; pictures: %s; tags: %s" % (who, os.path.getsize(path) / 1048576.0, ", ".join(got) or "none",
                     "; ".join("%s=%s" % (k, v if len(v) < 90 else v[:90] + "...") for k, v in sorted(tags(d).items())) or "none found"))
    for label, rows in kinds.items():
        with open(os.path.join(out, "kind_%s.txt" % label), "w", encoding="utf-8") as f:
            f.write("\n".join(rows) + "\n")
    with open(os.path.join(out, "tags.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("%d presets; kinds of picture: %s" % (len(lines), ", ".join("%s (%d)" % (k, len(v)) for k, v in sorted(kinds.items())) or "none"))


main()
