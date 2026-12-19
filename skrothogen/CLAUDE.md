# Projektregel: Potato Mountain (inkrementellt spel i C++)

Den här filen är projektets regel. Längst ner står uppdraget som gavs när
projektet startade, ordagrant. Användaren har sedan bytt speltyp. Ändringarna
direkt nedan gäller före uppdraget där de säger emot det.

Arbetsgången är: skriv idéer först, sedan designdokument, sedan kod. Ställ
frågor till användaren längs utvecklingen, och bygg först en enkel prototyp.

## Ändringar från användaren (gäller före uppdraget)

- **Speltyp:** ett inkrementellt spel i stället för ett strategispel. I
  början går det långsamt och man gör allt för hand, en sak i taget.
  Uppgraderingar leder först till manuella maskiner och sedan till
  automatiska maskiner som tar över. Målet ska synas.
- **Tema:** *Potato Mountain* (spelet hette först *Skrothögen*). Ett stort
  berg av potatis ligger på en gård, med bondgården i bakgrunden.
  Årstiderna går medan berget krymper. I
  början plockar och säljer man potatis för hand. Produkterna är pommes och
  chips, mos och mjöl, stärkelse till plast och papper och knäppa
  uppfinningar. Det finns ingen stad. Mappen heter fortfarande `skrothogen/`.
- **Uppgraderingar:** ett träd utan val. Kravet på vägar som kan fördjupas
  eller kombineras, med hybrider och avvägning, gäller inte längre.
- **Vy och grafik:** 3D med förstapersonsvy där man styr sin egen gubbe hela
  tiden. 3D-modeller från Kenney (CC0), och kodritat där något saknas.
- **Bygga:** maskiner och band placeras fritt från start, med små lager mellan
  stegen så att flaskhalsar syns.
- **Längd:** ungefär 6 timmar till första slutmålet. Sedan nystart på en ny
  plats med en ny miljö och ett nytt berg, där man väljer en sak att köpa för
  prestige. Köpen samlas för alltid.
- **Tid:** ingen framsteg när spelet är stängt.
- **Plattform:** webben först. Windows och Linux byggs också.
- **Fynd:** konstiga potatisar i berget ger bonusar, och några blir hjälpare.
- **Grafik först (för nu):** spelet behöver inte vara spelklart. Framsteg
  visas med skärmbilder; Windows och webbsidan behöver inte byggas om för
  varje steg. Målbilden för grafiken finns i `docs/GRAFIK.md`.
- **Språk:** spelet ska vara på engelska, både all text i spelet och
  spelets namn.
- Designen finns i `docs/DESIGN.md` och idéerna i `docs/IDEER.md`.

---

UPPDRAG
Gör ett enklare strategispel. Det behöver inte vara för mobilen.
I varje genomspelning ska man kunna välja en specifik väg och bemästra den,
eller kombinera olika vägar. Valet är helt fritt. Varje väg leder till
häftigt och unikt innehåll. Vad spelet ska gå ut på bestämmer du själv.
Du får använda vilka verktyg du vill och be om fler om det behövs.
Du får använda gratis grafikpaket. Spelet ska kodas i C++.

KRAV PÅ DESIGNEN
- Skriv först ett kort designdokument: spelidé, spelloop, vägarna,
  vad varje väg låser upp och hur vägar kan kombineras.
- Vägarna ska kännas olika: egna enheter, förmågor, händelser och gärna
  ett eget sätt att vinna. Kombinationer av vägar ska låsa upp eget
  hybridinnehåll.
- Det ska vara en avvägning: man ska inte kunna ta allt i en genomspelning.
  Man ska behöva välja mellan att fördjupa en väg och att bredda sig.
- Reglerna ska vara enkla, men innehållet rikt. Det ska gå att spela om
  många gånger, gärna med något som sparas mellan omgångarna.
- Spelet ska ha en titelskärm, regler eller tips i spelet, en
  vinst- och förlustskärm och en tydlig visning av resurserna.

TEKNIK OCH VERKTYG
- Språk: C++17.
- Grafik, fönster och input: raylib. Om raylib inte finns som paket
  (till exempel i Ubuntus apt) kan källkoden hämtas från ett tillåtet
  paketregister, till exempel Go-proxyn:
  proxy.golang.org/github.com/gen2brain/raylib-go/raylib/@v/<version>.zip.
  Den innehåller hela raylibs C-källkod med GLFW. Bygg raylib själv med en
  egen rglfw.c som inkluderar GLFW-filerna, och stäng av moduler som inte
  behövs (SUPPORT_MODULE_RMODELS=0, SUPPORT_MODULE_RAUDIO=0 om ljud inte
  används).
- Linux: g++ med X11- och OpenGL-headers (libx11-dev, libxrandr-dev,
  libxi-dev, libxcursor-dev, libxinerama-dev, libgl-dev).
- Windows: korskompilera en .exe med MinGW-w64 (x86_64-w64-mingw32-g++),
  statiskt länkad (-static, -lopengl32 -lgdi32 -lwinmm), så att den går
  att starta direkt.
- Webben: Emscripten (emcc) med PLATFORM_WEB och -sUSE_GLFW=3, så att
  spelet går att spela i webbläsaren utan installation. Om sidan körs med
  en strikt säkerhetspolicy (CSP) som kan blockera WebAssembly: bygg med
  -sWASM=0 -sSINGLE_FILE=1 -sDYNAMIC_EXECUTION=0, så att allt blir ren
  JavaScript i en fil.
- Bygg med en enkel Makefile eller CMake med mål för linux, windows och web.

GRAFIK OCH TYPSNITT (gratis, med rätt licens)
- Ikoner: game-icons.net (CC BY 3.0, kräver att upphovspersonerna
  nämns). Om sajten är blockerad finns ikonerna på npm som
  @iconify-json/game-icons. Konvertera SVG till PNG med rsvg-convert
  (paketet librsvg2-bin).
- Andra gratis paket: Kenney (CC0) eller OpenGameArt. Kontrollera licensen
  för varje paket.
- Typsnitt: Google Fonts (OFL) som TTF-filer. Ladda in tecknen för
  å, ä och ö (LoadFontEx med codepoints).
- Allt som saknas kan ritas med kod: former, gradienter och
  procedurgenererade kartor.
- Lägg en CREDITS- eller LICENSE-fil med alla tillgångar och deras licenser.

ARBETSSÄTT
1. Designdokument först, sedan kod.
2. Håll spellogiken helt skild från grafiken: logiken ska kunna köras utan
   raylib.
3. Lägg innehållet i datatabeller (enheter, vägar, upplåsningar,
   händelser), så att det är lätt att lägga till mer.
4. Använd en tillståndsmaskin för skärmarna (titel, val, spel, popup-fönster,
   slutskärm).
5. Använd en slumpgenerator med seed, så att fel går att återskapa.

TESTNING
- Bygg en version av spellogiken utan grafik, och låt en bot eller
  datorstyrda spelare köra hundratals omgångar för att hitta krascher
  och testa balansen. Kontrollera att varje väg och kombination går att
  vinna med.
- Kompilera med -Wall -Wextra och kör testerna med
  -fsanitize=address,undefined.
- Ta skärmbilder och titta på dem: webbversionen med Playwright och
  headless Chromium, Linux-versionen med Xvfb.
- Rätta det du ser och testa igen innan du levererar.

LEVERANS
- Källkoden i repot, committad och pushad, med en README som förklarar hur
  man spelar och hur man bygger för varje plattform.
- En färdig Windows-.exe och en Linux-binär.
- En spelbar webbversion, gärna som en länk man kan öppna direkt.
- En kort sammanfattning av spelet, vägarna, vad som är testat och vad
  som återstår.

---

## Praktiska noter för den här kodbasen

- Spelet ligger i `skrothogen/`. Resten av repot (Godot) rörs inte.
- `src/core/` får aldrig inkludera raylib. `src/app/` är grafik och input.
- Innehåll (potatis, produkter, maskiner, uppgraderingar, hjälpare,
  platser) läggs i datatabeller i `src/core/`. Kör `make test` efter varje
  innehållsändring.
- Bygg: `make linux`, `make windows`, `make web`, `make test`, `make sim`.
