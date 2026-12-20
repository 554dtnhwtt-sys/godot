#!/usr/bin/env python3
# MALL från Potato Mountain: listorna med modeller (NATURE, VILLAGE, ...) och mapparna hör
# till det projektet. Funktionerna read_gltf, read_obj, compact och write_glb går att återanvända.
"""Packar om de gratispaket som miljön använder, så att de blir små nog för webben.

Paketen laddas ner från OpenGameArt (alla är CC0) och packas upp i en egen mapp:

    SRC/megakit/   Quaternius, Stylized Nature MegaKit (standard)
    SRC/village/   Quaternius, Medieval Village MegaKit (standard)
    SRC/naturekit/ Kenney, Nature Kit 2.1
    SRC/survival/  Kenney, Survival Kit 2.0
    SRC/carkit/    Kenney, Car Kit 3.1 (traktorer och bilar)
    SRC/crops/     Quaternius, Nature Crops Pack (OBJ)

Användning:
    python3 tools/prepare_assets.py SRC

Verktyget gör så här för varje vald modell:
- läser glTF, GLB eller OBJ (OBJ-färgerna från MTL-filen blir materialfärger);
- skriver en GLB utan bilder, med bara position, normal, uv och färg
  (färgen som 8 bitar), så att filerna blir mindre;
- krymper texturerna med ImageMagick (`convert`) och sparar dem en gång var,
  även om flera modeller delar dem;
- skriver `assets/env/models.txt` med vilken textur varje material ska ha.

Raylib laddar GLB-filen, och spelet sätter sedan texturerna från listan.
"""
import json
import os
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "env")

# ---------------------------------------------------------------- urval
# (paket, källmapp relativt SRC, filändelse, [modeller])
NATURE = [
    "CommonTree_1", "CommonTree_2", "CommonTree_3", "CommonTree_5",
    "Pine_2", "Pine_3", "Pine_5",
    "DeadTree_1", "DeadTree_3",
    "TwistedTree_1",
    "Bush_Common", "Bush_Common_Flowers",
    "Grass_Common_Short", "Grass_Common_Tall", "Grass_Wispy_Short", "Grass_Wispy_Tall",
    "Flower_3_Group", "Flower_4_Group", "Flower_3_Single", "Flower_4_Single",
    "Clover_1", "Clover_2", "Fern_1", "Plant_1", "Plant_1_Big", "Plant_7", "Plant_7_Big",
    "Mushroom_Common", "Mushroom_Laetiporus",
    "Rock_Medium_1", "Rock_Medium_2", "Rock_Medium_3",
    "Pebble_Round_1", "Pebble_Round_2", "Pebble_Round_3", "Pebble_Square_1", "Pebble_Square_2",
    "RockPath_Square_Small_1", "RockPath_Square_Small_2", "RockPath_Square_Small_3",
    "RockPath_Round_Small_1", "RockPath_Round_Small_2",
]
VILLAGE = [
    "Wall_Plaster_Straight", "Wall_Plaster_Window_Wide_Round", "Wall_Plaster_Window_Thin_Round",
    "Wall_Plaster_Door_Round", "Wall_Plaster_WoodGrid", "Wall_UnevenBrick_Straight",
    "Corner_Exterior_Wood", "Corner_Exterior_Brick",
    "Floor_WoodDark", "Floor_RedBrick",
    "Door_1_Round", "Door_2_Round",
    "Window_Wide_Round1", "Window_Thin_Round1",
    "WindowShutters_Wide_Round_Open", "WindowShutters_Thin_Round_Open",
    "Roof_RoundTiles_4x6", "Roof_RoundTiles_6x8", "Roof_RoundTiles_8x8", "Roof_RoundTiles_6x10", "Roof_Front_Brick4", "Roof_Front_Brick6", "Roof_Front_Brick8",
    "DoorFrame_Round_WoodDark", "Wall_Plaster_Straight_Base", "Overhang_Plaster_Long", "Overhang_Plaster_Corner", "Corner_ExteriorWide_Wood",
    "Prop_Chimney", "Prop_Wagon", "Prop_Crate", "Prop_WoodenFence_Single", "Prop_WoodenFence_Extension1",
    "Prop_WoodenFence_Extension2", "Prop_Vine2", "Prop_Vine9", "Prop_Support",
    "Stairs_Exterior_Straight", "Prop_ExteriorBorder_Straight1", "Prop_ExteriorBorder_Straight2",
]
NATUREKIT = [
    "fence_planks", "fence_simple", "fence_gate", "stump_old", "stump_round", "log_large", "log",
    "path_stone", "path_stoneCircle", "log_stack", "log_stackLarge", "flower_yellowA", "flower_purpleA", "flower_redA",
]
SURVIVAL = [
    "barrel", "barrel-open", "workbench", "workbench-anvil", "chest", "bucket", "signpost",
    "metal-panel", "metal-panel-screws", "resource-planks", "resource-wood", "tool-shovel",
    "box-large", "box", "tree-log", "fence", "fence-doorway",
]

CARKIT = ["tractor", "tractor-shovel", "truck", "truck-flat", "delivery", "van", "sedan"]
CROPS = [
    "Wheat_4", "Wheat_3", "Corn_4", "Corn_3", "Pumpkin_4", "Pumpkin_Crop", "Carrot_4", "Beet_4",
    "Lettuce_4", "BushBerries_1", "BushBerries_2", "Flower_4", "Grass_4",
]

PACKS = [
    ("q-nature", "megakit/glTF", ".gltf", NATURE),
    ("q-village", "village/glTF", ".gltf", VILLAGE),
    ("k-nature", "naturekit/Models/GLTF format", ".glb", NATUREKIT),
    ("k-survival", "survival/Models/GLB format", ".glb", SURVIVAL),
    ("k-car", "carkit/Models/GLB format", ".glb", CARKIT),
    ("q-crops", "crops/OBJ", ".obj", CROPS),
]
LICENSES = [
    ("megakit/License_Standard.txt", "License-Quaternius-StylizedNatureMegaKit.txt"),
    ("village/License_Standard.txt", "License-Quaternius-MedievalVillageMegaKit.txt"),
    ("naturekit/License.txt", "License-Kenney-NatureKit.txt"),
    ("survival/License.txt", "License-Kenney-SurvivalKit.txt"),
    ("carkit/License.txt", "License-Kenney-CarKit.txt"),
    # Grödpaketet har ingen licensfil; OpenGameArt anger CC0.
    (None, "License-Quaternius-NatureCropsPack.txt"),
]
CROPS_LICENSE = """Nature Crops Pack by Quaternius
https://opengameart.org/content/lowpoly-crops-pack

License: CC0 1.0 Universal (CC0 1.0), Public Domain Dedication
https://creativecommons.org/publicdomain/zero/1.0/
(Paketet saknar licensfil. Licensen ovan är den som OpenGameArt anger.)
"""

# Texturer: största sida och format. Bilder med genomskinlighet blir PNG.
def texture_plan(name: str):
    low = name.lower()
    if low.startswith("leaves") or "leaf" in low or "vine" in low or low in ("flowers.png", "grass.png"):
        return 512, "png"
    if "colormap" in low or "windowgradient" in low:
        return 256, "png"
    if low.startswith("t_"):
        return 512, "jpg"
    return 512, "jpg"


# ---------------------------------------------------------------- glTF
COMP_SIZE = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}
COMP_FMT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
TYPE_N = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
KEEP_ATTR = ("POSITION", "NORMAL", "TEXCOORD_0", "COLOR_0")


def read_gltf(path: str):
    if path.endswith(".glb"):
        b = open(path, "rb").read()
        jl = struct.unpack_from("<I", b, 12)[0]
        doc = json.loads(b[20:20 + jl])
        off = 20 + jl
        bins = [b""]
        if off < len(b):
            bl = struct.unpack_from("<I", b, off)[0]
            bins = [b[off + 8:off + 8 + bl]]
        return doc, bins
    doc = json.load(open(path, encoding="utf-8"))
    base = os.path.dirname(path)
    bins = [open(os.path.join(base, buf["uri"]), "rb").read() for buf in doc.get("buffers", [])]
    return doc, bins


def srgb(c: float) -> float:
    """Linjär färg till sRGB. Spelets shader läser materialfärgerna som sRGB."""
    c = max(0.0, min(1.0, c))
    return c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055


def read_obj(path: str):
    """En OBJ med MTL blir ett glTF-dokument i minnet: en primitiv per material."""
    base = os.path.dirname(path)
    kd, order = {}, []
    v, vn, prims = [], [], {}
    cur = None
    mtl = None
    for line in open(path, encoding="utf-8", errors="replace"):
        p = line.split()
        if not p:
            continue
        if p[0] == "mtllib":
            mtl = os.path.join(base, " ".join(p[1:]))
        elif p[0] == "v":
            v.append(tuple(float(x) for x in p[1:4]))
        elif p[0] == "vn":
            vn.append(tuple(float(x) for x in p[1:4]))
        elif p[0] == "usemtl":
            cur = p[1]
            if cur not in prims:
                prims[cur] = []
                order.append(cur)
        elif p[0] == "f":
            if cur is None:
                cur = "Default"
                prims[cur] = []
                order.append(cur)
            idx = []
            for t in p[1:]:
                parts = t.split("/")
                vi = int(parts[0])
                ni = int(parts[2]) if len(parts) > 2 and parts[2] else 0
                idx.append((vi - 1 if vi > 0 else len(v) + vi, (ni - 1 if ni > 0 else len(vn) + ni) if ni else -1))
            for k in range(1, len(idx) - 1):
                prims[cur].append((idx[0], idx[k], idx[k + 1]))
    if mtl and os.path.isfile(mtl):
        name = None
        for line in open(mtl, encoding="utf-8", errors="replace"):
            p = line.split()
            if not p:
                continue
            if p[0] == "newmtl":
                name = p[1]
            elif p[0] == "Kd" and name:
                kd[name] = [srgb(float(x)) for x in p[1:4]]
    out = bytearray()
    views, accs, meshes_prims, mats = [], [], [], []

    def add(raw, ct, typ, count, target, mm=None):
        while len(out) % 4:
            out.append(0)
        views.append({"buffer": 0, "byteOffset": len(out), "byteLength": len(raw), "target": target})
        out.extend(raw)
        a = {"bufferView": len(views) - 1, "componentType": ct, "count": count, "type": typ}
        if mm:
            a["min"], a["max"] = mm
        accs.append(a)
        return len(accs) - 1

    for mi, name in enumerate(order):
        tris = prims[name]
        pos, nrm, ind = [], [], []
        for tri in tris:
            a, b, c = (v[t[0]] for t in tri)
            # Platt normal om filen saknar normaler.
            ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
            wx, wy, wz = c[0] - a[0], c[1] - a[1], c[2] - a[2]
            fn = (uy * wz - uz * wy, uz * wx - ux * wz, ux * wy - uy * wx)
            ln = max(1e-9, (fn[0] ** 2 + fn[1] ** 2 + fn[2] ** 2) ** 0.5)
            for t in tri:
                pos.append(v[t[0]])
                nrm.append(vn[t[1]] if t[1] >= 0 else (fn[0] / ln, fn[1] / ln, fn[2] / ln))
                ind.append(len(ind))
        mm = ([min(q[i] for q in pos) for i in range(3)], [max(q[i] for q in pos) for i in range(3)])
        pa = add(b"".join(struct.pack("<3f", *q) for q in pos), 5126, "VEC3", len(pos), 34962, mm)
        na = add(b"".join(struct.pack("<3f", *q) for q in nrm), 5126, "VEC3", len(nrm), 34962)
        ct, fmt = (5123, "<H") if len(ind) < 65536 else (5125, "<I")
        ia = add(b"".join(struct.pack(fmt, i) for i in ind), ct, "SCALAR", len(ind), 34963)
        meshes_prims.append({"attributes": {"POSITION": pa, "NORMAL": na}, "indices": ia, "material": mi, "mode": 4})
        col = kd.get(name, [0.8, 0.8, 0.8])
        mats.append({"name": name, "pbrMetallicRoughness": {"baseColorFactor": col + [1.0]}})
    doc = {
        "asset": {"version": "2.0"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"mesh": 0}],
        "meshes": [{"name": os.path.basename(path), "primitives": meshes_prims}],
        "materials": mats,
        "accessors": accs,
        "bufferViews": views,
        "buffers": [{"byteLength": len(out)}],
    }
    return doc, [bytes(out)]


def accessor_values(doc, bins, ai):
    a = doc["accessors"][ai]
    bv = doc["bufferViews"][a["bufferView"]]
    data = bins[bv.get("buffer", 0)]
    ct, n = a["componentType"], TYPE_N[a["type"]]
    size = COMP_SIZE[ct] * n
    stride = bv.get("byteStride", size)
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    fmt = "<" + COMP_FMT[ct] * n
    return [struct.unpack_from(fmt, data, off + i * stride) for i in range(a["count"])], a


def compact(doc, bins, image_name):
    """Ny glTF med bara det spelet behöver. Returnerar (json, bin, texturer per material)."""
    out = bytearray()
    views, accs = [], []

    def add_view(raw: bytes, target=None):
        while len(out) % 4:
            out.append(0)
        v = {"buffer": 0, "byteOffset": len(out), "byteLength": len(raw)}
        if target:
            v["target"] = target
        out.extend(raw)
        views.append(v)
        return len(views) - 1

    def add_acc(vals, ct, typ, normalized=False, minmax=False, target=None):
        n = TYPE_N[typ]
        raw = b"".join(struct.pack("<" + COMP_FMT[ct] * n, *v) for v in vals)
        acc = {"bufferView": add_view(raw, target), "componentType": ct, "count": len(vals), "type": typ}
        if normalized:
            acc["normalized"] = True
        if minmax:
            acc["min"] = [min(v[i] for v in vals) for i in range(n)]
            acc["max"] = [max(v[i] for v in vals) for i in range(n)]
        accs.append(acc)
        return len(accs) - 1

    meshes = []
    for m in doc["meshes"]:
        prims = []
        for p in m["primitives"]:
            np = {"attributes": {}, "mode": p.get("mode", 4)}
            for key in KEEP_ATTR:
                if key not in p["attributes"]:
                    continue
                vals, a = accessor_values(doc, bins, p["attributes"][key])
                if key == "COLOR_0":
                    ct = a["componentType"]
                    if ct == 5126:
                        f = lambda x: max(0, min(255, int(round(x * 255))))
                    elif ct == 5123:
                        f = lambda x: x >> 8
                    else:
                        f = lambda x: x
                    vals = [tuple(f(c) for c in v) + ((255,) if len(v) == 3 else ()) for v in vals]
                    np["attributes"][key] = add_acc(vals, 5121, "VEC4", normalized=True, target=34962)
                else:
                    np["attributes"][key] = add_acc(vals, 5126, a["type"], minmax=(key == "POSITION"), target=34962)
            if "indices" in p:
                vals, a = accessor_values(doc, bins, p["indices"])
                ct = 5123 if max(v[0] for v in vals) < 65536 else 5125
                np["indices"] = add_acc(vals, ct, "SCALAR", target=34963)
            if "material" in p:
                np["material"] = p["material"]
            prims.append(np)
        meshes.append({"name": m.get("name", ""), "primitives": prims})

    mats, texs = [], []
    for mat in doc.get("materials", []):
        pbr = mat.get("pbrMetallicRoughness", {})
        tex = "-"
        if "baseColorTexture" in pbr:
            img = doc["images"][doc["textures"][pbr["baseColorTexture"]["index"]]["source"]]
            tex = image_name(img)
        nm = {"name": mat.get("name", ""), "pbrMetallicRoughness": {
            "baseColorFactor": pbr.get("baseColorFactor", [1, 1, 1, 1]), "metallicFactor": 0.0, "roughnessFactor": 1.0}}
        if mat.get("alphaMode"):
            nm["alphaMode"] = mat["alphaMode"]
        if mat.get("doubleSided"):
            nm["doubleSided"] = True
        mats.append(nm)
        mode = "mask" if mat.get("alphaMode") == "MASK" else "opaque"
        texs.append(f"{tex}:{mode}")

    nodes = []
    for n in doc["nodes"]:
        nn = {k: v for k, v in n.items() if k in ("name", "mesh", "children", "translation", "rotation", "scale", "matrix")}
        nodes.append(nn)
    # Scenens rötter får inte vara barn till en annan nod (cgltf vägrar då).
    # Kenney Nature Kit listar ett barn som rot, så rötterna räknas om.
    children = {c for n in nodes for c in n.get("children", [])}
    roots = [i for i in range(len(nodes)) if i not in children]
    js = {
        "asset": {"version": "2.0", "generator": "skrothogen prepare_assets"},
        "scene": 0,
        "scenes": [{"nodes": roots}],
        "nodes": nodes,
        "meshes": meshes,
        "materials": mats,
        "accessors": accs,
        "bufferViews": views,
        "buffers": [{"byteLength": len(out)}],
    }
    return js, bytes(out), texs


def write_glb(path, js, binary):
    jb = json.dumps(js, separators=(",", ":")).encode()
    jb += b" " * ((4 - len(jb) % 4) % 4)
    bb = binary + b"\0" * ((4 - len(binary) % 4) % 4)
    total = 12 + 8 + len(jb) + 8 + len(bb)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(jb), 0x4E4F534A) + jb)
        f.write(struct.pack("<II", len(bb), 0x004E4942) + bb)


# ---------------------------------------------------------------- huvudprogram
def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    src = sys.argv[1]
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    os.makedirs(os.path.join(OUT, "tex"))
    textures = {}  # namn i spelet -> källfil
    lines = []
    total = 0
    for pack, sub, ext, names in PACKS:
        os.makedirs(os.path.join(OUT, pack), exist_ok=True)
        base = os.path.join(src, sub)
        for name in names:
            path = os.path.join(base, name + ext)
            if not os.path.isfile(path):
                print(f"prepare_assets: {path} saknas", file=sys.stderr)
                return 1
            doc, bins = read_obj(path) if ext == ".obj" else read_gltf(path)

            def image_name(img, pack=pack, base=base, path=path):
                uri = img.get("uri")
                if not uri:
                    raise SystemExit(f"{path}: inbäddade bilder stöds inte")
                srcimg = os.path.normpath(os.path.join(base, uri))
                if not os.path.isfile(srcimg):
                    # Quaternius lägger texturerna i en egen mapp bredvid glTF-mappen.
                    alt = os.path.join(os.path.dirname(base), "Textures", os.path.basename(uri))
                    srcimg = alt if os.path.isfile(alt) else srcimg
                stem = os.path.splitext(os.path.basename(uri))[0]
                if pack.startswith("k-"):
                    stem = pack[2:] + "_" + stem
                size, fmt = texture_plan(stem + ".png")
                key = f"{stem}.{fmt}"
                textures[key] = (srcimg, size, fmt)
                return key

            js, binary, texs = compact(doc, bins, image_name)
            dst = os.path.join(OUT, pack, name + ".glb")
            write_glb(dst, js, binary)
            total += os.path.getsize(dst)
            lines.append(f"{pack}/{name} " + " ".join(texs))

    for key, (srcimg, size, fmt) in sorted(textures.items()):
        dst = os.path.join(OUT, "tex", key)
        cmd = ["convert", srcimg, "-resize", f"{size}x{size}>"]
        if fmt == "jpg":
            cmd += ["-background", "white", "-alpha", "remove", "-quality", "86"]
        else:
            cmd += ["-define", "png:compression-level=9"]
        subprocess.run(cmd + [dst], check=True)
        total += os.path.getsize(dst)

    with open(os.path.join(OUT, "models.txt"), "w", encoding="utf-8") as f:
        f.write("# Genererad av tools/prepare_assets.py: modell, sedan textur:läge för varje material.\n")
        f.write("\n".join(lines) + "\n")
    for s, d in LICENSES:
        if s is None:
            with open(os.path.join(OUT, d), "w", encoding="utf-8") as f:
                f.write(CROPS_LICENSE)
        else:
            shutil.copyfile(os.path.join(src, s), os.path.join(OUT, d))
    print(f"prepare_assets: {len(lines)} modeller, {len(textures)} texturer, {total // 1024} KB -> {OUT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
