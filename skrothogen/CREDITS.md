# Tillgångar och licenser

## 3D-modeller

| Paket | Upphov | Licens | Plats i repot |
|---|---|---|---|
| Factory Kit 3.0 (tidigare Conveyor Kit) | Kenney, [kenney.nl](https://kenney.nl/assets/factory-kit) | CC0 1.0 (public domain) | `assets/kenney/factory-kit/` |

Kenneys paket är CC0 och kräver inget omnämnande, men vi tackar gärna Kenney.
Licenstexten följer med i `assets/kenney/factory-kit/License.txt`.

## Typsnitt

| Typsnitt | Upphov | Licens | Plats i repot |
|---|---|---|---|
| Alegreya Sans (Regular, Bold) | Copyright 2013 The Alegreya Sans Project Authors (https://github.com/huertatipografica/Alegreya-Sans) | SIL Open Font License 1.1 | `assets/fonts/` |
| Cinzel (Bold) | Copyright 2020 The Cinzel Project Authors (https://github.com/NDISCOVER/Cinzel) | SIL Open Font License 1.1 | `assets/fonts/` |

Typsnitten är hämtade från Google Fonts. Licenstexterna finns i
`assets/fonts/OFL-AlegreyaSans.txt` och `assets/fonts/OFL-Cinzel.txt`.

## Grafik som ritas med kod

Huset, staketet, träden, blommorna, marken som grönskar, gruset i högen, mynten
och tackorna ritas med kod i `src/app/world.cpp`.

## Kod från tredje part

| Kod | Licens | Hur den används |
|---|---|---|
| raylib 6.2 (via gen2brain/raylib-go på Go-proxyn) | zlib/libpng | Hämtas vid bygge av `tools/fetch_raylib.sh`, ligger inte i repot |
| GLFW (följer med raylib) | zlib/libpng | Byggs in via `tools/rglfw.c` |
