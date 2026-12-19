# Tillgångar och licenser

## 3D-modeller

| Paket | Upphov | Licens | Plats i repot |
|---|---|---|---|
| Factory Kit 3.0 (tidigare Conveyor Kit) | Kenney, [kenney.nl](https://kenney.nl/assets/factory-kit) | CC0 1.0 (public domain) | `assets/kenney/factory-kit/` |

| Stylized Nature MegaKit (Standard) | Quaternius, [quaternius.com](https://quaternius.com), hämtat från [OpenGameArt](https://opengameart.org/content/stylized-nature-megakit) | CC0 1.0 (public domain) | `assets/env/q-nature/` |
| Medieval Village MegaKit (Standard) | Quaternius, [quaternius.com](https://quaternius.com), hämtat från [OpenGameArt](https://opengameart.org/content/medieval-village-megakit) | CC0 1.0 (public domain) | `assets/env/q-village/` |
| Nature Kit 2.1 | Kenney, [kenney.nl](https://kenney.nl/assets/nature-kit), hämtat från OpenGameArt | CC0 1.0 (public domain) | `assets/env/k-nature/` |
| Survival Kit 2.0 | Kenney, [kenney.nl](https://kenney.nl/assets/survival-kit), hämtat från OpenGameArt | CC0 1.0 (public domain) | `assets/env/k-survival/` |

Alla paketen är CC0 och kräver inget omnämnande, men vi tackar gärna Kenney och
Quaternius. Licenstexterna följer med: `assets/kenney/factory-kit/License.txt`
och `assets/env/License-*.txt`.

Miljömodellerna i `assets/env/` är ett urval som `tools/prepare_assets.py` har
gjort mindre: bara position, normal, UV och vertexfärg sparas, och texturerna är
nerskalade till 512 pixlar. Factory Kits färgkarta får varmare metalltoner när
den laddas (`warmMetal` i `src/app/assets.cpp`).

## Typsnitt

| Typsnitt | Upphov | Licens | Plats i repot |
|---|---|---|---|
| Alegreya Sans (Regular, Bold) | Copyright 2013 The Alegreya Sans Project Authors (https://github.com/huertatipografica/Alegreya-Sans) | SIL Open Font License 1.1 | `assets/fonts/` |
| Cinzel (Bold) | Copyright 2020 The Cinzel Project Authors (https://github.com/NDISCOVER/Cinzel) | SIL Open Font License 1.1 | `assets/fonts/` |

Typsnitten är hämtade från Google Fonts. Licenstexterna finns i
`assets/fonts/OFL-AlegreyaSans.txt` och `assets/fonts/OFL-Cinzel.txt`.

## Grafik som ritas med kod

Marken med jord, oljefläckar, grus och grönska, himlen med moln, solskuggorna,
bruset, rökprickarna, gruset i högen, mynten, tackorna, fjärilarna och fåglarna
ritas med kod (`src/app/gfx.cpp`, `src/app/scenery.cpp`, `src/app/world.cpp`).

## Kod från tredje part

| Kod | Licens | Hur den används |
|---|---|---|
| raylib 6.2 (via gen2brain/raylib-go på Go-proxyn) | zlib/libpng | Hämtas vid bygge av `tools/fetch_raylib.sh`, ligger inte i repot |
| GLFW (följer med raylib) | zlib/libpng | Byggs in via `tools/rglfw.c` |
| miniaudio (följer med raylib) | public domain eller MIT-0 | Spelar ljuden; ljuden själva räknas fram i `src/app/sound.cpp` och har inga filer |
