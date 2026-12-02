"""Merge a static .glb's primitives by material so raylib draws one mesh per material.

usage: python tools/optimize_glb.py <in.glb> <out.glb>

Node transforms are baked into the vertices, primitives sharing a material are
concatenated (split at 65535 vertices so indices stay 16-bit), and TEXCOORD_1 is
dropped. Images, textures, samplers and materials are copied unchanged.
"""

import json
import math
import struct
import sys
from array import array

MAX_VERTS = 65535
GLB_MAGIC = 0x46546C67
CHUNK_JSON = 0x4E4F534A
CHUNK_BIN = 0x004E4942
FLOAT = 5126
USHORT = 5123
UINT = 5125
UBYTE = 5121
ARRAY_BUFFER = 34962
ELEMENT_ARRAY_BUFFER = 34963
TRIANGLES = 4

COMPONENTS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
CTYPE_FMT = {FLOAT: "f", USHORT: "H", UINT: "I", UBYTE: "B"}


def read_glb(path):
    data = open(path, "rb").read()
    magic, _, _ = struct.unpack_from("<III", data, 0)
    if magic != GLB_MAGIC:
        sys.exit(f"{path}: not a GLB file")
    off, js, binary = 12, None, b""
    while off < len(data):
        length, kind = struct.unpack_from("<II", data, off)
        chunk = data[off + 8 : off + 8 + length]
        off += 8 + length
        if kind == CHUNK_JSON:
            js = json.loads(chunk)
        elif kind == CHUNK_BIN:
            binary = chunk
    return js, binary


def read_accessor(js, binary, index):
    acc = js["accessors"][index]
    if "sparse" in acc:
        sys.exit("sparse accessors are not supported")
    view = js["bufferViews"][acc["bufferView"]]
    comps = COMPONENTS[acc["type"]]
    fmt = CTYPE_FMT[acc["componentType"]]
    elem = struct.calcsize(fmt) * comps
    stride = view.get("byteStride", elem)
    base = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    out = array(fmt)
    if stride == elem:
        out.frombytes(binary[base : base + elem * acc["count"]])
    else:
        for i in range(acc["count"]):
            out.frombytes(binary[base + i * stride : base + i * stride + elem])
    return out


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def node_matrix(node):
    if "matrix" in node:
        m = node["matrix"]
        return [[m[c * 4 + r] for c in range(4)] for r in range(4)]
    t = node.get("translation", [0, 0, 0])
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    s = node.get("scale", [1, 1, 1])
    r = [
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
    ]
    return [[r[i][0] * s[0], r[i][1] * s[1], r[i][2] * s[2], t[i]] for i in range(3)] + [[0, 0, 0, 1]]


def normal_matrix(m):
    a = [[m[i][j] for j in range(3)] for i in range(3)]
    det = (a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
           - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
           + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]))
    if abs(det) < 1e-12:
        return a
    inv = [[0.0] * 3 for _ in range(3)]
    for i in range(3):
        for j in range(3):
            r = [k for k in range(3) if k != j]
            c = [k for k in range(3) if k != i]
            minor = a[r[0]][c[0]] * a[r[1]][c[1]] - a[r[0]][c[1]] * a[r[1]][c[0]]
            inv[i][j] = (-1) ** (i + j) * minor / det
    return [[inv[j][i] for j in range(3)] for i in range(3)]


def collect(js, binary):
    prims = []

    def walk(node_index, parent):
        node = js["nodes"][node_index]
        world = mat_mul(parent, node_matrix(node))
        if "mesh" in node:
            nrm = normal_matrix(world)
            for p in js["meshes"][node["mesh"]]["primitives"]:
                if p.get("mode", TRIANGLES) != TRIANGLES:
                    sys.exit("only triangle primitives are supported")
                prims.append((p, world, nrm))
        for child in node.get("children", []):
            walk(child, world)

    identity = [[1 if i == j else 0 for j in range(4)] for i in range(4)]
    for root in js["scenes"][js.get("scene", 0)]["nodes"]:
        walk(root, identity)

    groups = {}
    for p, world, nrm in prims:
        attrs = p["attributes"]
        pos = read_accessor(js, binary, attrs["POSITION"])
        count = len(pos) // 3
        normals = read_accessor(js, binary, attrs["NORMAL"]) if "NORMAL" in attrs else array("f", [0.0, 1.0, 0.0] * count)
        uvs = read_accessor(js, binary, attrs["TEXCOORD_0"]) if "TEXCOORD_0" in attrs else array("f", [0.0] * count * 2)
        idx = read_accessor(js, binary, p["indices"]) if "indices" in p else array("I", range(count))
        if count > MAX_VERTS:
            sys.exit(f"a single primitive has {count} vertices, more than {MAX_VERTS}")

        wp, wn = array("f"), array("f")
        for v in range(count):
            x, y, z = pos[v * 3], pos[v * 3 + 1], pos[v * 3 + 2]
            wp.extend(world[r][0] * x + world[r][1] * y + world[r][2] * z + world[r][3] for r in range(3))
            nx, ny, nz = normals[v * 3], normals[v * 3 + 1], normals[v * 3 + 2]
            tn = [nrm[r][0] * nx + nrm[r][1] * ny + nrm[r][2] * nz for r in range(3)]
            length = math.sqrt(sum(c * c for c in tn)) or 1.0
            wn.extend(c / length for c in tn)
        groups.setdefault(p.get("material", -1), []).append((wp, wn, uvs, idx, count))
    return prims, groups


def merge(groups):
    merged = []
    for material, parts in groups.items():
        cur = None
        for wp, wn, uvs, idx, count in parts:
            if cur is None or cur["count"] + count > MAX_VERTS:
                cur = {"material": material, "pos": array("f"), "nrm": array("f"), "uv": array("f"), "idx": array("H"), "count": 0}
                merged.append(cur)
            base = cur["count"]
            cur["pos"].extend(wp)
            cur["nrm"].extend(wn)
            cur["uv"].extend(uvs)
            cur["idx"].extend(i + base for i in idx)
            cur["count"] += count
    return merged


class Writer:
    def __init__(self):
        self.bin = bytearray()
        self.views = []
        self.accessors = []

    def add_view(self, payload, target=None):
        while len(self.bin) % 4:
            self.bin.append(0)
        view = {"buffer": 0, "byteOffset": len(self.bin), "byteLength": len(payload)}
        if target:
            view["target"] = target
        self.bin.extend(payload)
        self.views.append(view)
        return len(self.views) - 1

    def add_accessor(self, values, ctype, kind, target, minmax=False):
        view = self.add_view(values.tobytes(), target)
        comps = COMPONENTS[kind]
        acc = {"bufferView": view, "componentType": ctype, "count": len(values) // comps, "type": kind}
        if minmax:
            acc["min"] = [min(values[i::comps]) for i in range(comps)]
            acc["max"] = [max(values[i::comps]) for i in range(comps)]
        self.accessors.append(acc)
        return len(self.accessors) - 1


def write_glb(js, binary, merged, out_path):
    w = Writer()
    images = []
    for img in js.get("images", []):
        img = dict(img)
        if "bufferView" in img:
            src = js["bufferViews"][img["bufferView"]]
            start = src.get("byteOffset", 0)
            img["bufferView"] = w.add_view(binary[start : start + src["byteLength"]])
        images.append(img)

    primitives = []
    for m in merged:
        prim = {
            "attributes": {
                "POSITION": w.add_accessor(m["pos"], FLOAT, "VEC3", ARRAY_BUFFER, minmax=True),
                "NORMAL": w.add_accessor(m["nrm"], FLOAT, "VEC3", ARRAY_BUFFER),
                "TEXCOORD_0": w.add_accessor(m["uv"], FLOAT, "VEC2", ARRAY_BUFFER),
            },
            "indices": w.add_accessor(m["idx"], USHORT, "SCALAR", ELEMENT_ARRAY_BUFFER),
            "mode": TRIANGLES,
        }
        if m["material"] >= 0:
            prim["material"] = m["material"]
        primitives.append(prim)

    while len(w.bin) % 4:
        w.bin.append(0)

    out = {
        "asset": {"version": "2.0", "generator": "optimize_glb.py"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "map", "mesh": 0}],
        "meshes": [{"name": "map", "primitives": primitives}],
        "accessors": w.accessors,
        "bufferViews": w.views,
        "buffers": [{"byteLength": len(w.bin)}],
    }
    for key in ("materials", "textures", "samplers", "extensionsUsed", "extensionsRequired"):
        if key in js:
            out[key] = js[key]
    if images:
        out["images"] = images

    text = json.dumps(out, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    total = 12 + 8 + len(text) + 8 + len(w.bin)
    with open(out_path, "wb") as f:
        f.write(struct.pack("<III", GLB_MAGIC, 2, total))
        f.write(struct.pack("<II", len(text), CHUNK_JSON) + text)
        f.write(struct.pack("<II", len(w.bin), CHUNK_BIN) + bytes(w.bin))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    js, binary = read_glb(sys.argv[1])
    prims, groups = collect(js, binary)
    merged = merge(groups)
    write_glb(js, binary, merged, sys.argv[2])

    verts_in = sum(c for parts in groups.values() for *_, c in parts)
    tris_in = sum(len(idx) // 3 for parts in groups.values() for _, _, _, idx, _ in parts)
    print(f"in : {len(js['nodes'])} nodes, {len(prims)} primitives, {verts_in} verts, {tris_in} tris")
    print(f"out: 1 node, {len(merged)} primitives, {sum(m['count'] for m in merged)} verts, "
          f"{sum(len(m['idx']) for m in merged) // 3} tris, {len(groups)} materials")


if __name__ == "__main__":
    main()
