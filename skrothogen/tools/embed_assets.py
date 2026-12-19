#!/usr/bin/env python3
"""Bäddar in spelets tillgångar (modeller, textur, typsnitt) i en C++-fil.

Spelet läser sedan filerna ur minnet via raylibs SetLoadFileDataCallback, så
att samma binär fungerar på Linux, Windows och webben utan extra filer.

Användning:
    python3 tools/embed_assets.py UT.cpp [extra-modell ...]

Alla modeller som nämns som strängar i src/core/content.cpp tas med
automatiskt, plus de extra modeller som ges som argument (dekor).
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KIT = os.path.join(ROOT, "assets", "kenney", "factory-kit")
FONTS = os.path.join(ROOT, "assets", "fonts")


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    out = sys.argv[1]
    extra = sys.argv[2:]

    # Modeller från innehållstabellerna: varje strängliteral som är namnet på en GLB-fil.
    with open(os.path.join(ROOT, "src", "core", "content.cpp"), encoding="utf-8") as f:
        literals = set(re.findall(r'"([a-z0-9-]+)"', f.read()))
    models = sorted(m for m in literals if os.path.isfile(os.path.join(KIT, m + ".glb")))
    for m in extra:
        if not os.path.isfile(os.path.join(KIT, m + ".glb")):
            print(f"embed_assets: modellen {m} finns inte i {KIT}", file=sys.stderr)
            return 1
        if m not in models:
            models.append(m)

    files = [(f"models/{m}.glb", os.path.join(KIT, m + ".glb")) for m in models]
    files.append(("models/Textures/colormap.png", os.path.join(KIT, "Textures", "colormap.png")))
    for name in sorted(os.listdir(FONTS)):
        if name.endswith(".ttf"):
            files.append((f"fonts/{name}", os.path.join(FONTS, name)))

    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    total = 0
    with open(out, "w", encoding="utf-8") as o:
        o.write("// Genererad av tools/embed_assets.py. Ändra inte för hand.\n")
        o.write('#include "app/embedded.h"\n\nnamespace emb {\n\n')
        for i, (_, path) in enumerate(files):
            with open(path, "rb") as f:
                data = f.read()
            total += len(data)
            o.write(f"static const unsigned char d{i}[{len(data)}] = {{\n")
            for k in range(0, len(data), 24):
                o.write(",".join(str(b) for b in data[k:k + 24]))
                o.write(",\n")
            o.write("};\n")
        o.write(f"\nconst File files[] = {{\n")
        for i, (name, _) in enumerate(files):
            o.write(f'    {{"{name}", d{i}, sizeof(d{i})}},\n')
        o.write("};\n")
        o.write(f"const int fileCount = {len(files)};\n\n}} // namespace emb\n")
    print(f"embed_assets: {len(files)} filer, {total // 1024} KB -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
