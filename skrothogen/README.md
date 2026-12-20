# Potato Mountain

Ett mysigt inkrementellt spel i 3D med förstapersonsvy. Någon har tippat ett
berg av potatis på gården: två miljoner potatisar. Du plockar dem för hand och
säljer dem i gårdsståndet. För mynten köper du uppgraderingar och maskiner, en
i taget: tvättbalja, vevskalare och frityrgryta. Varje steg gör potatisen mer
värd. Sedan kommer den första automatiken: transportband som går genom
maskinerna, en potatisskopa som gräver i berget själv och en tvättrumma. Berget krymper för varje potatis du tar, och varje synlig potatis ritas
för sig. Målet är att få bort hela berget.

Det här är en **prototyp**. I början görs allt för hand, och de första
maskinerna är manuella (utom grytan, som friterar själv). Den första
automatiken finns: band, skopa, tvättrumma och den stora skopan. Större
maskiner, fordon, årstider, konstiga potatisar och hjälpare kommer senare. Designen finns i
[`docs/DESIGN.md`](docs/DESIGN.md), idéerna i [`docs/IDEER.md`](docs/IDEER.md)
och målbilden för grafiken i [`docs/GRAFIK.md`](docs/GRAFIK.md). Mappen heter
fortfarande `skrothogen/` efter spelets första tema.

## Spela

| Plattform | Fil |
|---|---|
| Linux (x86-64) | `dist/skrothogen-linux` |
| Windows (64 bit) | `make windows` ger `dist/skrothogen.exe`: statiskt länkad, startar direkt |
| Webben | `make web` ger `dist/web/index.html`: en enda fil, öppna den i en webbläsare |

Just nu ligger fokus på grafiken, så Windows- och webbversionen byggs inte om
för varje steg. Linux-binären i repot är aktuell.

### Kontroller

| Tangent | Vad den gör |
|---|---|
| W A S D | gå |
| Mus | titta runt |
| E eller vänsterklick | plocka, lägga i, ta ut, sälja och lägga potatis på ett band |
| Håll E | fortsätt plocka vid berget, eller jobba vid en maskin (tvätta, skala) |
| Tab | uppgraderingsträdet |
| B | byggläge: sifferknapparna väljer det du vill köpa, F flyttar det du tittar på, R vrider, X tar bort den sista bandbiten, högerklick avbryter |
| M | ljudet av och på |
| Esc | meny |

På webben låses musen när du klickar i spelet. Esc släpper den och öppnar
menyn.

### Så går det till

1. Gå till berget och tryck **E**. Du kan bara bära en potatis i början.
2. Bär den till **gårdsståndet** i hörnet vid boningshuset (POTATOES-skylten med
   myntet ovanför; stigen från berget leder dit) och tryck **E**. Mynten kommer
   direkt. Ståndet står fast, men maskinerna kan du ställa var du vill.
3. Köp uppgraderingar med **Tab**: hink, handskar, säck och skottkärra (bära
   mer), stövlar (gå fortare), skyltar och större stånd (bättre pris).
4. Köp en **tvättbalja** (50 mynt). Tryck **B**, välj den och ställ ut den var
   du vill. Lägg i potatisar med **E** och håll **E** för att tvätta. En
   tvättad potatis är värd 3 mynt i stället för 1. Allt köps ett i taget till
   fullt pris, och varje ny av samma sak kostar 60 % mer. Nästa sak i
   bygglistan syns först när du har köpt den förra.
5. Sedan **vevskalaren** (skalad: 7 mynt) och **frityrgrytan** (pommes: 16
   mynt). Grytan friterar fem åt gången av sig själv.
6. Köp **transportband**, en bit på två meter i taget (30 mynt, och varje bit
   du har gör nästa 3 % dyrare). Klicka där bandet ska börja; varje klick
   lägger nästa bit tills bandet når fram. **Bandet går genom maskinerna:**
   ett band som slutar vid en maskin matar den, och ett band som börjar vid en
   maskin tar det maskinen gör. Slutar bandet vid ståndet säljs sakerna
   direkt. Det första bandet från berget fyller du själv: bär potatis dit och
   tryck **E** vid bandet. **X** tar bort den sista biten och ger tillbaka vad
   den kostade.
7. **Potatisskopan** ställs vid foten av berget och gräver upp potatis i sin
   låda av sig själv, och ett band från lådan tar med dem. **Tvättrumman**
   tvättar tre åt gången. Med band från skopan till trumman och från trumman
   till ståndet går gården av sig själv. **Big Scoop** gör skopan dubbelt så
   snabb och **Fast Belts** gör banden snabbare.
8. **Rullskalaren** skalar själv. Med band från trumman till rullskalaren och
   vidare till frityrgrytan blir det pommes utan att du rör något.
9. **Chipslinjen:** chipsskäraren gör tunna skivor av skalad potatis och
   chipsfritösen steker dem till chips, som är värda mest av allt.

**Mål** i övre högra hörnet visar vad du ska göra härnäst och ger lite mynt
när de är klara. Ibland glittrar en **konstig potatis** på berget, med en
ljuspelare som syns över gården: gå dit och ta den med **E** innan den sjunker
tillbaka. Guldpotatisen ger mynt, tvillingpotatisen gör maskinerna dubbelt så
snabba en stund, turpotatisen lockar fram fler och raketpotatisen gör dig
snabbare.

Alla ljud räknas fram i koden (som i sfxr), så det finns inga ljudfiler.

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
./build/sim/skrothogen-sim                          # perfekt bot: när köps varje uppgradering?
./build/sim/skrothogen-sim --reaction 0.5           # paus efter varje handling, mer mänsklig
./build/sim/skrothogen-sim --nobuy --minutes 10     # köper inget, bara plockar och säljer
./build/sim/skrothogen-sim --pile 2000 --minutes 120 # litet berg: går det att plocka klart?
```

### Ljuden

`./dist/skrothogen-linux --sounds MAPP` skriver alla ljud som WAV-filer, så
att de går att granska utan ljudkort (till exempel som spektrogram med
ffmpeg).

### Skärmbilder

Spelet har ett testläge som spolar fram en omgång med boten och sparar en bild:

```sh
xvfb-run -a ./dist/skrothogen-linux --shot bild.png --scene play --advance 200
```

Scener: `title`, `play`, `machines`, `tree`, `build`, `pause`, `help`, `win`,
`auto` (boten har byggt skopa, trumma och band) och `belttool` (ett band ritas).
`--cam x,z,yaw,pitch` ställer kameran, `--dig N` gräver N potatisar runt siktet,
`--find golden` lägger en konstig potatis framför kameran, `--carry 20,17` låter
en bära 17 av 20 (i skottkärran) och `--model farm/wash_tub --view yaw,pitch,avstånd`
visar en enda modell. På webben fungerar samma sak i adressen:
`index.html#scene=play&advance=200`.

## Kodens delar

| Mapp | Innehåll |
|---|---|
| `src/core/` | spellogiken utan raylib: datatabeller (`content.cpp`), regler och sparning (`game.cpp`), bot (`bot.cpp`), slumptal med seed (`rng.h`) |
| `src/app/` | 3D-appen i raylib: skärmar och HUD (`main.cpp`), världen (`world.cpp`), potatisberget (`pile.cpp`), gårdens och maskinernas modeller ritade med kod (`farm.cpp`), miljön runt gården (`scenery.cpp`), renderaren med ljus, skuggor, himmel och instanser (`gfx.cpp`), tillgångar (`assets.cpp`), knappar (`ui.cpp`), ljud som räknas fram med kod (`sound.cpp`), sparning och muslåsning per plattform (`platform.cpp`) |
| `tests/` | tester för logiken |
| `tools/` | simulering, inbäddning av tillgångar, hämtning av raylib |
| `web/shell.html` | sidan runt webbversionen |
| `assets/` | Kenney Factory Kit, miljön från Quaternius och Kenney (`assets/env/`) och typsnitt (se [`CREDITS.md`](CREDITS.md)) |

Nytt innehåll (saker, maskiner, uppgraderingar, platser) läggs till i
tabellerna i `src/core/content.cpp`. Kör sedan `make test`, som också
kontrollerar att tabellerna hänger ihop.
