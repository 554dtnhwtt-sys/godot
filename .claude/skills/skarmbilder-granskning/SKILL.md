---
name: skarmbilder-granskning
description: Se och granska ett grafiskt program, spel eller en webbsida utan skärm. Bygg in ett skärmbildsläge i programmet (--shot, --scene, --cam, --model, --frames, --advance, --seq, samma via #hash på webben), kör under Xvfb, gör kontaktark och utsnitt med ImageMagick, mät färger, jämför före och efter, gör GIF av bildserier, och kontrollera webbversionen med Playwright i headless Chromium (WebGL via SwiftShader, JS-fel, HiDPI, muslåsning, spela med tangentbord). Använd när du ska ta skärmbilder, granska grafik, visa framsteg för användaren eller testa en webbuild.
---

# Skärmbilder och visuell granskning

I ett tidigare spelprojekt var allt framsteg synligt i skärmbilder, och användaren
följde projektet genom dem. Filer i `filer/`:

| Fil | Vad den är |
|---|---|
| `skarmbildslage.cpp` | utdrag: flaggor, scener, att spara efter N bildrutor och modellvisningen |
| `modelshot.sh` | en modell från flera vinklar i dubbel upplösning, ihop till ett ark (`BIN=...`) |
| `shot.js` | Playwright: laddar scener via `#hash`, mäter bildrutor och samlar JS-fel |
| `webplay.js` | Playwright: spelar med tangentbord och mus, kontrollerar sparningen efter omladdning |
| `webnolock.js` | Playwright: webbläsaren vägrar låsa musen (testar reservläget) |
| `webdpr.js` | Playwright: `deviceScaleFactor: 2` och ett klick, för att se om allt är skarpt |

## 1. Bygg in ett skärmbildsläge från början

Flaggor som visade sig behövas:

| Flagga | Vad den gör |
|---|---|
| `--shot fil.png` | spara bilden och avsluta |
| `--scene namn` | ställer upp ett läge: `title`, `play`, `machines` (alla maskiner på rad, fyllda), `auto` (boten har byggt allt), `tree`, `build`, `pause`, `help`, `win` och fler |
| `--advance s` | låt boten spela `s` sekunder först, så att bilden visar ett läge mitt i spelet |
| `--cam x,z,yaw,pitch` | ställ kameran, med vinklarna i grader |
| `--frames N` | vänta N bildrutor (animation, rök, saker som laddas) |
| `--seq n` | spara också var n:te bild, för en film eller GIF |
| `--model namn --view yaw,pitch,avstånd` | visa en enda modell på en gräsplätt i sommarljus, med skuggor |
| `--row N,steg` och `--extra modell,x,z,vinkel` | flera kopior av modellen, och en modell till bredvid |
| `--size BxH` | fönstrets storlek |
| egna, till exempel `--dig N`, `--find golden`, `--carry 20,17` | tvinga fram ett visst tillstånd |

- I skärmbildsläget är `dt` fast (1/60 s). Musen räknas som låst, inget ljud
  startas och nybörjartips döljs.
- Logga det som behövs för att sikta kameran, till exempel
  `SHOT: station wash_drum 3.20 -1.40 rot 1` och vart banden går.
- På webben: tolka `window.location.hash` (`#scene=auto&cam=6.6,-0.6,36,-24`)
  med samma funktion som flaggorna.

## 2. Ta bilderna

```sh
xvfb-run -a -s '-screen 0 1280x720x24' ./dist/spel-linux --shot ut.png --scene play --frames 40
xvfb-run -a -s '-screen 0 1280x720x24' ./dist/spel-linux --shot ut.png --scene auto --advance 600 --cam 6.6,-0.6,36,-24
BIN=./dist/spel-linux filer/modelshot.sh farm/barn barn.png 35,18,1 215,18,1 125,30,0.8
```

- Lägg bilderna i scratchpad (`<scratchpad>/shots/<cykel>/`), aldrig i repot.
  Utvalda bilder för README går till `docs/bilder/` som JPG.
- Bilder som bara du tittar på kan vara i 1280×720. Bilder som användaren ska
  se: rendera i dubbel storlek och skala ner, eller använd `deviceScaleFactor: 2`
  på webben.

## 3. Granska

```sh
montage a.png b.png c.png d.png -tile 2x2 -geometry 640x360+4+4 ark.png          # kontaktark
convert bild.png -crop 640x220+320+500 utsnitt.png                               # utsnitt
convert bild.png -crop 80x60+600+300 -resize 1x1 txt:-                           # medelfärg i ett område
compare -metric AE a.png b.png diff.png                                          # vad flyttade sig?
convert före.png efter.png +append jämför.png                                     # före och efter bredvid varandra
ffmpeg -framerate 20 -i f_%04d.png -vf "crop=480:320:400:200,split[a][b];[a]palettegen=max_colors=64[p];[b][p]paletteuse" ut.gif
```

- **Läs bilden** med Read-verktyget och beskriv vad du ser, innan du drar
  slutsatser. Granska också utsnitt i full upplösning; kontaktark döljer
  detaljer.
- Ta samma vinklar före och efter varje ändring och jämför dem. En
  grafikgranskning brukar vara: översikt, nära håll, från där spelaren
  oftast står, mitt i spelet (`--advance`) och HUD med menyer.
- Animationer: spara en serie med `--seq`, gör ett utsnitt av området som
  rör sig och lägg bilderna i en remsa eller en GIF.
- Ljud granskas på samma sätt (skill `kodljud`): WAV-filer, sedan vågform och
  spektrogram med `ffmpeg showwavespic/showspectrumpic`.

## 4. Visa användaren

- Skicka kontaktark och bilder från viktiga steg med SendUserFile, med en
  kort bildtext. Skicka inte varje mellanbild.
- Bygg en modell eller en vy i taget och visa den. Lyssna på synpunkterna och
  rätta dem innan du går vidare.

## 5. Webbversionen i Playwright

- Playwright och Chromium finns redan. Använd `require('playwright')` och
  installera inget.
- WebGL 2 i headless Chromium:
  `chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] })`.
- Ladda med `file:///abs/väg/index.html#scene=...`. En stor JS-fil (8 MB) kan
  behöva 20–25 s innan första bilden visas.
- Samla `page.on('pageerror')` och `console`-fel. **Felen ska vara `[]`**
  innan du levererar. `node shot.js <url> <utmapp> "auto=#scene=auto" "title=#scene=title"`
  avslutar med kod 1 om det finns fel.
- Ljud: lägg till `--autoplay-policy=no-user-gesture-required`.
- Klick: `mouse.move`, `mouse.down`, vänta 80–120 ms, `mouse.up`. Ett för
  snabbt klick missas av spel som läser knappens läge en gång per bildruta.
  Tangenter: `keyboard.down`, `waitForTimeout(100)`, `keyboard.up`.
- Testa muslåsningen: `document.pointerLockElement` efter ett klick. Testa
  reservläget genom att låta `Element.prototype.requestPointerLock` alltid
  avvisa (`addInitScript`).
- Testa sparningen: spela, vänta på autosparningen, läs
  `localStorage.getItem(...)` och ladda om sidan.
- Testa skärpan: `deviceScaleFactor: 2`, och jämför `canvas.width` med
  `clientWidth`. Ritytan ska vara i skärmpixlar.
