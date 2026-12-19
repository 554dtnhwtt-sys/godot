# Skrothögen

> Spelet byter tema till **Potato Mountain**, ett berg av en miljon potatisar
> på en gård. Se `docs/DESIGN.md`. Prototypen som beskrivs här är fortfarande
> skrothögen.

Ett mysigt inkrementellt spel i 3D med förstapersonsvy. Bakgården är full av
skrot. Du plockar saker från högen, smälter dem till tackor i ugnen och säljer
tackorna i säljlådan. För pengarna köper du uppgraderingar och bygger fler
ugnar och säljlådor. Högen krymper för varje sak du tar, och marken blir grön
och himlen klarnar ju mer som försvinner. Målet är att få bort hela högen.

Det här är en **prototyp**: allt görs för hand. Automatik (gripklo, band,
verkstad) och hjälpare kommer i nästa steg. Designen finns i
[`docs/DESIGN.md`](docs/DESIGN.md) och idéerna i [`docs/IDEER.md`](docs/IDEER.md).

## Spela

| Plattform | Fil |
|---|---|
| Webben | `dist/web/index.html`: en enda fil, öppna den i en webbläsare |
| Linux (x86-64) | `dist/skrothogen-linux` |
| Windows (64 bit) | `dist/skrothogen.exe`: statiskt länkad, startar direkt |

### Kontroller

| Tangent | Vad den gör |
|---|---|
| W A S D | gå |
| Mus | titta runt |
| E eller vänsterklick | plocka, lägga i ugnen, ta tackor, sälja (håll inne vid högen) |
| Tab | uppgraderingsträdet |
| B | byggläge: 1 = ugn, 2 = säljlåda, F flyttar det du tittar på, R vrider, högerklick avbryter |
| Esc | meny |

På webben låses musen när du klickar i spelet. Esc släpper den och öppnar
menyn.

### Så går det till

1. Gå till högen och tryck **E**. Du kan bara bära en sak i början.
2. Bär skrotet till **ugnen** och tryck **E**. En stapel visar hur länge det
   smälter. Färdiga tackor läggs på hyllan framför ugnen (högst 6).
3. Ta tackorna (**E** vid ugnen) och släpp dem i **säljlådan** (myntet ovanför).
4. Köp uppgraderingar med **Tab**: handskar, ryggsäck och skottkärra (bära
   mer), skor (gå fortare), bälg och dubbelugn (smälta fortare och mer),
   säljskylt och marknadsstånd (bättre pris), och lås upp fler ugnar och
   säljlådor.
5. Bygg nya stationer med **B** och ställ dem där det passar. Flytta de gamla
   närmare högen om vägen är lång.

Spelet sparas automatiskt (i webbläsarens localStorage på webben, och i
`skrothogen_save.txt` i arbetsmappen på Linux och Windows). Inget händer när
spelet är stängt.

## Bygga

Allt byggs med `make` från mappen `skrothogen/`. raylib 6.2 hämtas automatiskt
från Go-proxyn första gången (`tools/fetch_raylib.sh`, kontrolleras med sha256).

| Mål | Kräver | Resultat |
|---|---|---|
| `make linux` | g++, libx11-dev, libxrandr-dev, libxi-dev, libxcursor-dev, libxinerama-dev, libgl-dev | `dist/skrothogen-linux` |
| `make windows` | MinGW-w64 (`x86_64-w64-mingw32-g++`) | `dist/skrothogen.exe` |
| `make web` | Emscripten (`emcc` i PATH, eller `source emsdk_env.sh`) | `dist/web/index.html` |
| `make test` | g++ | tester med `-fsanitize=address,undefined` |
| `make sim` | g++ | `build/sim/skrothogen-sim`, botar som spelar utan grafik |
| `make balance` | g++ | kör simuleringen med olika reaktionstider |

Modeller, texturer och typsnitt bäddas in i binären av `tools/embed_assets.py`
(`build/gen/embedded_assets.cpp`, modellerna packade med deflate), så det behövs
inga extra filer bredvid spelet. Webbversionen byggs som ren JavaScript i en fil
(`-sWASM=0 -sSINGLE_FILE=1 -sDYNAMIC_EXECUTION=0`), så att den fungerar även på
sidor med strikt säkerhetspolicy. Den kräver WebGL 2 (skuggkarta och instanser).

Miljömodellerna i `assets/env/` görs om från de nedladdade paketen med
`python3 tools/prepare_assets.py <mapp>`, där mappen innehåller `megakit/`,
`village/`, `naturekit/` och `survival/` (se [`CREDITS.md`](CREDITS.md)). Det
behövs bara om urvalet ska ändras; resultatet ligger i repot.

### Simulering

```sh
make sim
./build/sim/skrothogen-sim --games 100                # perfekt bot
./build/sim/skrothogen-sim --games 60 --reaction 0.5  # paus efter varje handling, mer mänsklig
./build/sim/skrothogen-sim --games 20 --naive --nobuy # flyttar inget och köper inget
```

### Skärmbilder

Spelet har ett testläge som spolar fram en omgång med boten och sparar en bild:

```sh
xvfb-run -a ./dist/skrothogen-linux --shot bild.png --scene play --advance 200
```

Scener: `title`, `play`, `tree`, `build`, `pause`, `help`, `win`. `--cam x,z,yaw,pitch`
ställer kameran. På webben fungerar samma sak i adressen:
`index.html#scene=play&advance=200`.

## Kodens delar

| Mapp | Innehåll |
|---|---|
| `src/core/` | spellogiken utan raylib: datatabeller (`content.cpp`), regler och sparning (`game.cpp`), bot (`bot.cpp`), slumptal med seed (`rng.h`) |
| `src/app/` | 3D-appen i raylib: skärmar och HUD (`main.cpp`), världen (`world.cpp`), miljön runt gården (`scenery.cpp`), renderaren med ljus, skuggor, himmel och instanser (`gfx.cpp`), tillgångar (`assets.cpp`), knappar (`ui.cpp`), sparning och muslåsning per plattform (`platform.cpp`) |
| `tests/` | tester för logiken |
| `tools/` | simulering, inbäddning av tillgångar, hämtning av raylib |
| `web/shell.html` | sidan runt webbversionen |
| `assets/` | Kenney Factory Kit, miljön från Quaternius och Kenney (`assets/env/`) och typsnitt (se [`CREDITS.md`](CREDITS.md)) |

Nytt innehåll (skrot, tackor, stationer, uppgraderingar, platser) läggs till i
tabellerna i `src/core/content.cpp`. Kör sedan `make test`, som också
kontrollerar att tabellerna hänger ihop.
