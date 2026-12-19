# Tillgångar och licenser

## 3D-modeller

| Paket | Upphov | Licens | Plats i repot |
|---|---|---|---|
| Factory Kit 3.0 (tidigare Conveyor Kit) | Kenney, [kenney.nl](https://kenney.nl/assets/factory-kit) | CC0 1.0 (public domain) | `assets/kenney/factory-kit/` |

Kenneys paket är CC0 och kräver inget omnämnande, men vi tackar gärna Kenney.
Licenstexten följer med i `assets/kenney/factory-kit/License.txt`.

## Kod från tredje part

| Kod | Licens | Hur den används |
|---|---|---|
| raylib 6.2 (via gen2brain/raylib-go på Go-proxyn) | zlib/libpng | Hämtas vid bygge av `tools/fetch_raylib.sh`, ligger inte i repot |
| GLFW (följer med raylib) | zlib/libpng | Byggs in via `tools/rglfw.c` |
