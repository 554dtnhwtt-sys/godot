---
name: gratis-speltillgangar
description: Var gratis 3D-modeller, texturer, typsnitt och ikoner med fri licens finns (Kenney, Quaternius, KayKit, OpenGameArt, Google Fonts, game-icons.net) och hur man når dem från en container med begränsat nätverk. Täcker licenskontroll, CREDITS-fil, att mäta och granska modeller, att packa om GLB och texturer så att de blir små nog för webben, och vad som är okej och inte okej när en sajt blockerar automatisk hämtning. Använd när ett projekt behöver grafik, typsnitt eller ikoner, eller när en tillgång ska läggas till med rätt licens.
---

# Gratis tillgångar med rätt licens

## Källor som fungerade

| Källa | Licens | Innehåll | Hur den nåddes |
|---|---|---|---|
| Kenney (Factory Kit, Nature Kit, Survival Kit, Car Kit) | CC0 | stiliserade modeller i GLB, med en gemensam färgkarta | **OpenGameArt**, där Kenney lägger upp sina paket |
| Quaternius (Stylized Nature MegaKit, Medieval Village MegaKit, Nature Crops) | CC0 | träd, växter, stenar, hus och grödor, med texturer | OpenGameArt (glTF och OBJ) |
| KayKit (Kay Lousberg) | CC0 | stad, möbler och rekvisita | GitHub |
| Google Fonts | SIL OFL 1.1 | TTF | `github.com/google/fonts/tree/main/ofl/<namn>` (TTF och OFL.txt), eller CSS-API:t (se nedan) |
| game-icons.net | CC BY 3.0 (**upphovspersonerna måste nämnas**) | SVG-ikoner | npm: `npm pack @iconify-json/game-icons`. Upphovspersonerna står i mapparna i `game-icons-transparent` |
| Poly Haven, ambientCG | CC0 | realistiska texturer och himlar | användes inte, eftersom stilen var stiliserad |

- **Kod är alltid ett alternativ:** himmel, mark, gräs, moln, rök, texturer,
  hus, maskiner och småsaker ritades med kod (skill `3d-grafik-raylib`).
  Det som saknas i paketen kan byggas så, och det passar ofta bättre ihop.
- Läs licensfilen i varje paket (`License.txt`) innan det används, och lägg
  den i repot bredvid filerna.

## Nätverket

- Containerns proxy släpper bara igenom vissa värdar. GitHub, npm, PyPI och
  Go-proxyn brukar vara öppna. opengameart.org och kenney.nl kan användaren
  lägga till. Är en värd blockerad: läs `read_documentation` (ämnet
  environment.network) och be användaren lägga till just den värden.
- **kenney.nl svarar 403 till automatiska klienter.** Att låtsas vara en
  webbläsare (falsk user agent) för att komma runt det är inte okej utan
  användarens uttryckliga tillstånd för just det kommandot, och stoppades av
  säkerhetskontrollen. Hämta Kenneys paket från OpenGameArt i stället, eller be
  användaren ladda ner och lägga in filen.
- Google Fonts CSS-API:t ger TTF-länkar om user agent är gammal:
  `curl -A "Mozilla/4.0" "https://fonts.googleapis.com/css2?family=Cinzel:wght@700"`,
  och filerna ligger på `fonts.gstatic.com`. Det enklaste är ändå google/fonts
  på GitHub, eftersom licensfilen ligger där.
- npm-paket packas upp med `npm pack <paket> && tar xzf *.tgz`. Varje
  nedladdning packas upp i en egen tom mapp. Python körs med `-I` på data
  utifrån.

## Granska och välja

- Gör en förhandsvisning av ett paket: lägg bilderna i ett kontaktark
  (`montage`) och titta innan du väljer.
- Mät modellerna: `python3 -I filer/glbbox.py *.glb` ger mått, antal noder och
  storlek. Logga också måtten som raylib ser när modellen laddas, eftersom de
  kan skilja sig från filens.
- Kontrollera antalet trianglar och hur materialen är satta: vertexfärg,
  textur och om alfa används.
- Färgerna ska passa ihop. Kenneys Factory Kit hade blålila metall som krockade
  med gården, så färgkartan färgades om när den laddades (`warmMetal` i skill
  `3d-grafik-raylib`).
- Låt användaren styra urvalet. I ett tidigare projekt ville användaren inte ha
  djur eller bilar, så de togs bort ur urvalet.

## Packa om för webben (`filer/prepare_assets.py`)

Gratispaketen är stora. Verktyget:

1. läser glTF, GLB eller OBJ med MTL, där OBJ-färgerna blir materialfärger;
2. skriver en ny GLB med bara POSITION, NORMAL, TEXCOORD_0 och COLOR_0 (8 bitar)
   och utan inbäddade bilder;
3. **räknar om scenens rotnoder** när noder tas bort. Annars laddar raylib
   fel eller ingenting; det syntes som modeller som inte laddades;
4. krymper texturerna till 512 px med ImageMagick och sparar varje textur en
   gång, även om flera modeller delar den. Löv och slingerväxter behålls som
   PNG för alfa;
5. återställer texturer som bara kodats om men inte ändrats, så att git inte
   får nya binärfiler i onödan;
6. skriver `models.txt` med vilken textur varje material ska ha. Spelet sätter
   texturen när modellen laddas.

Lägg till de omgjorda filerna i repot. Lägg inte till originalpaketen (bara
licensen). Skriv hur man gör om dem i README.

## CREDITS.md

Ha en tabell per sort (3D-modeller, typsnitt, grafik som ritas med kod och
kod från tredje part), med kolumnerna **Paket | Upphov (med länk) | Licens |
Plats i repot**. Exempel:

```
| Stylized Nature MegaKit | Quaternius, quaternius.com, hämtat från OpenGameArt | CC0 1.0 | assets/env/q-nature/ |
| Alegreya Sans | Copyright 2013 The Alegreya Sans Project Authors | SIL OFL 1.1 | assets/fonts/ |
| raylib 6.2 (via gen2brain/raylib-go) | Ramon Santamaria | zlib/libpng | hämtas vid bygget |
| miniaudio (följer med raylib) | David Reid | public domain eller MIT-0 | i raylib |
```

För CC BY (game-icons) ska varje upphovsperson nämnas, i filen och gärna på
titelskärmen.
