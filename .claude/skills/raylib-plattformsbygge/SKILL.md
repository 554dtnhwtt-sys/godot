---
name: raylib-plattformsbygge
description: Bygg ett C++17-program eller spel med raylib för Linux, Windows (.exe med MinGW, statiskt länkad) och webben (Emscripten, en enda HTML-fil som ren JavaScript för strikt CSP, WebGL 2) från en Makefile, i en container utan raylib-paket. Täcker att hämta raylib från Go-proxyn, egen rglfw.c, installera emsdk, bädda in tillgångar i binären, typsnitt med å/ä/ö, sparning i localStorage, muslåsning och HiDPI på webben, och att lägga upp webbversionen som Claude-artefakt. Använd vid raylib, Emscripten, emcc, MinGW, korskompilering, webbspel eller "bygg för alla plattformar".
---

# raylib för Linux, Windows och webben

Mallarna i `filer/` kommer från Potato Mountain och fungerade på alla tre
plattformarna.

| Fil | Vad den är |
|---|---|
| `Makefile` | mål för `linux`, `windows`, `web`, `test`, `sim`, `assets` och `balance` |
| `fetch_raylib.sh` | hämtar raylib 6.2 från Go-proxyn och kontrollerar sha256 |
| `rglfw.c` | samlar GLFW i en översättningsenhet (saknas i gen2brain-paketet) |
| `embed_assets.py`, `embedded.h` | bäddar in modeller, texturer och typsnitt i binären |
| `platform.h`, `platform.cpp` | sparning, muslåsning och HiDPI per plattform |
| `shell.html` | sidan runt webbversionen |

Hela originalet: `git show d47e9c660:skrothogen/<fil>`.

## Verktyg i containern

```sh
apt-get install -y mingw-w64 libx11-dev libxrandr-dev libxi-dev libxcursor-dev \
  libxinerama-dev libgl-dev libglu1-mesa-dev librsvg2-bin xvfb imagemagick ffmpeg
# Emscripten (tar några minuter; kör i bakgrunden och gör annat under tiden):
cd <scratchpad> && git clone --depth 1 https://github.com/emscripten-core/emsdk.git
cd emsdk && ./emsdk install latest && ./emsdk activate latest
source <scratchpad>/emsdk/emsdk_env.sh   # före varje make web
```

Scratchpad kan rensas. Finns inte emsdk längre, installera det igen.

## raylib utan paket

- Ubuntus apt har inget raylib. Go-proxyn tillåts och har hela C-källkoden
  med GLFW, i `github.com/gen2brain/raylib-go/raylib/@v/<version>.zip`.
  Versionen `v0.63.0` är raylib 6.2. `fetch_raylib.sh` packar upp den i
  `third_party/raylib/`, som ska ligga i `.gitignore`.
- Paketet saknar `rglfw.c`; använd den i `filer/`. Den måste definiera
  `_glfwConnectNull`, annars blir det ett länkfel på Windows.
- raylib kompileras med `-w`. Spelets kod får `-isystem third_party/raylib/src`,
  så att `-Wall -Wextra` bara gäller den egna koden.
- Stäng av det som inte behövs med `RL_DEFS`, till exempel
  `-DSUPPORT_FILEFORMAT_OBJ=0` och `-DSUPPORT_MODULE_RAUDIO=0` om spelet är
  utan ljud. Ljud räknat i koden (skill `kodljud`) behöver raudio men inga
  filformat.

## Flaggor per plattform

- **Linux:** `-DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 -D_GLFW_X11 -D_GNU_SOURCE`.
  Länka med `-lGL -lm -lpthread -ldl -lrt -lX11 -s`.
- **Windows:** samma, men `-D_GLFW_WIN32` och `x86_64-w64-mingw32-gcc/g++`.
  Länka med `-static -static-libgcc -static-libstdc++ -mwindows -lopengl32 -lgdi32 -lwinmm -lole32 -lshell32 -s`,
  så att .exe-filen startar utan DLL:er.
- **Webben:** kompilera med `-DPLATFORM_WEB -DGRAPHICS_API_OPENGL_ES3`. Länka med:
  - `-sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2`: WebGL 2 behövs
    för djuptexturer (skuggkarta) och instansiering.
  - `-sWASM=0 -sSINGLE_FILE=1 -sDYNAMIC_EXECUTION=0`: ren JavaScript i en fil,
    som fungerar på sidor med strikt CSP, till exempel Claude-artefakter.
    Varningen om att WASM=0 är föråldrat går att strunta i.
  - `-sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=1048576 -sENVIRONMENT=web`.
  - `-sMINIFY_HTML=0 --shell-file web/shell.html`. Utan MINIFY_HTML=0 tas
    `<!DOCTYPE html>` bort, sidan hamnar i quirks-läge och duken får fel storlek.
- Fel som bara syns med em++: inkludera `<cstdlib>` där `RL_FREE` och
  `RL_MALLOC` används, och använd inga tomma teckenkonstanter.

## Tillgångar inbäddade i binären

`embed_assets.py` skriver en .cpp med en array per fil. Allt utom PNG och JPG
packas med raw deflate (`zlib.compressobj(9, zlib.DEFLATED, -15)`).

Vid start anropas `SetLoadFileDataCallback(loadEmbedded)`, och callbacken
packar upp med raylibs `sinflate` (deklarera
`extern "C" int sinflate(void*, int, const void*, int)`). raylibs
glTF-laddare lägger till `./` före filnamnet, så ta bort det. Då fungerar
samma binär utan extra filer på alla tre plattformarna.

Make-regeln för den genererade filen ska bero på skriptet, Makefile och
alla tillgångar.

## Typsnitt med å, ä och ö

- Google Fonts:
  `curl -A "Mozilla/4.0" "https://fonts.googleapis.com/css2?family=Alegreya+Sans:wght@400;700"`.
  En gammal user agent ger länkar till TTF-filer på `fonts.gstatic.com`
  i stället för woff2. Hämta OFL-texten från typsnittets GitHub-repo och lägg
  den bredvid filen.
- Ladda med `LoadFontEx(fil, stor storlek, codepoints, n)`, där listan har
  ASCII och de tecken som behövs (`åäöÅÄÖé…`). Kör `GenTextureMipmaps` och
  sätt filtret `TEXTURE_FILTER_TRILINEAR`, så att texten är skarp även
  förminskad.

## Plattformslagret (`platform.cpp`)

- **Sparning:** i `localStorage` via `EM_JS` på webben (lägg till
  `EM_JS_DEPS(..., "$stringToUTF8,$lengthBytesUTF8,$UTF8ToString")`). På
  datorn: skriv till en `.tmp`-fil och byt namn, så att en krasch inte
  förstör sparningen. Spara automatiskt var 5:e sekund på webben och var
  20:e på datorn.
- **Muslåsning (förstapersonsvy):** webbläsaren låser bara musen efter ett
  klick.
  - Hoppa över musrörelsen de första 3–6 bildrutorna efter låsningen.
  - Släng hopp som är större än 250 px; vissa webbläsare ger ett jättehopp
    när musen låses.
  - Har låsningen inte lyckats efter 1,5 s, gå över till att titta genom att
    dra med musen och med piltangenterna, och visa ett meddelande.
  - När webbläsaren släpper musen (Esc): visa pausmenyn.
  - Sätt `SetExitKey(KEY_NULL)`, så att Esc inte stänger spelet.
- **HiDPI:** ritytan ska ha storleken i CSS-pixlar gånger
  `devicePixelRatio`, högst 2. Kör `SetWindowSize` när storleken ändras. Använd
  inte `FLAG_WINDOW_RESIZABLE` på webben, för då sätter raylib storleken i
  CSS-pixlar. Skala gränssnittet med pixelkvoten.
- **Huvudloopen:** `emscripten_set_main_loop(frame, 0, 1)` på webben, och
  `while (!quit && !WindowShouldClose()) frame();` på datorn.
- **Sidan (`shell.html`):** `preventDefault` på Tab, mellanslag och
  piltangenterna, så att sidan inte scrollar och fokus inte flyttas. Visa en
  laddningsruta tills `onRuntimeInitialized` körs, och ett felmeddelande vid
  `window.onerror`. Sätt `oncontextmenu` på duken till `preventDefault`.
- **Testläge i adressen:** läs `window.location.hash`
  (`#scene=play&advance=200`) och tolka det med samma kod som
  kommandoradsflaggorna. Då kan Playwright styra webbversionen (skill
  `skarmbilder-granskning`).

## Claude-artefakt

1. Läs `guide` (ämnet pages) före första gången.
2. Skapa artefakten med `publish_files`, med filen `[{as: "index.html", path: "<abs>/dist/web/index.html"}]`
   och ett kort `icon`.
3. När den ska uppdateras: ange `slug` och `base_version` från förra
   resultatet. Ange `shared_live` om den är delad.
4. Säg till användaren att du skapade eller uppdaterade artefakten, inte att
   den publicerades.

## Kontroll före leverans

1. Kör `make test` (med sanitizers). Kör sedan `make linux` och kontrollera med en skärmbild under Xvfb.
2. Kör `make windows` och kontrollera att .exe-filen finns och är statiskt länkad.
3. Kör `make web` och kontrollera med Playwright att JavaScript-felen är `[]`.
4. Uppdatera README med en tabell för varje plattform (mål, vad som krävs, resultat). Committa binärerna om de är spårade.
