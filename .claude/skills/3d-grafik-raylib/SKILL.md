---
name: 3d-grafik-raylib
description: Stiliserad 3D-grafik av hög kvalitet med raylib (OpenGL 3.3 och WebGL 2) utan motor. Täcker egna shaders med solskuggor (skuggkarta, PCF, texelsnäppning), halvsfäriskt ljus, dimma och tonmappning i varje shader, himmel med moln, mark med karta och brus, vind i gräs och löv, instansiering (även utan basinstans i WebGL 2), texturer och modeller som byggs med kod (mesh-byggare med AO per hörn), stora högar med tusentals föremål som ligger på varandra, föremål i handen i förstapersonsvy och färgjustering med mätning. Använd vid 3D i raylib, shaders, skuggor, procedurella modeller eller texturer, instansiering eller när en scen "ser platt eller billig ut".
---

# Stiliserad 3D med raylib

Kunskap och kod från ett tidigare spelprojekt (en gård i förstapersonsvy).
Det fungerade: användaren gillade bilden när ljuset och miljön var på plats.
Filer i `referens/` (de går att kopiera, men är inte fristående):

| Fil | Vad den är |
|---|---|
| `gfx.h`, `gfx.cpp` | hela renderaren: shaders, skuggkarta, himmel, mark, instanser och brus |
| `builder.cpp` | brus för texturer, en texturfunktion, mesh-byggaren och exempelmodeller (knöl, strut, balja) |
| `held.cpp` | det man håller i förstapersonsvy (behållare och en hög som växer) |

Koden är ett utdrag. Sorter och modeller som bara hörde till det spelet ska
bytas mot ditt spels.

## Stil och mål

- **Stiliserat**, inte realistiskt. Gratismodellerna (Kenney, Quaternius) är
  stiliserade, och realistiska texturer krockar med dem.
- Kvaliteten kommer från **ljus, växtlighet och djup**, inte från fler
  polygoner. Förebilder med låg polygonmängd som ser fina ut: *A Short Hike*
  och *Lonely Mountains: Downhill*.
- Steg som gjorde mest skillnad, i den här ordningen:
  1. solskuggor och halvsfäriskt ljus;
  2. himmel med sol och moln;
  3. kullar och en mark med variation;
  4. gräs som vajar;
  5. träd och växter i lager (förgrund, mellanplan, skogsbryn, berg i fjärran);
  6. liv, som rök, fjärilar och fåglar.

## Renderaren (`gfx.cpp`)

- **En gemensam ljusbit (`LIGHT`)** läggs före varje shader med samma
  uniformer: sol, himmel, mark, dimma, exponering och skuggkarta. Huvudet
  skiljer sig: `#version 330` på datorn och `#version 300 es` med
  `precision highp float/int/sampler2D` på webben.
- **Allt ljus räknas linjärt, och varje shader tonmappar själv:**
  `toLinear`, sedan ljuset och dimman, sedan
  `finish()` = exponering, ACES-approximation, gamma 1/2,2 och mättnad. Då
  behövs ingen extra renderingspass, och MSAA (`FLAG_MSAA_4X_HINT`) fungerar.
- **Uniformer:** en tabell med namn och en `Prog{Shader, loc[]}` per program.
  `setFrame` sätter allt en gång per bild för alla program. Materialen skiljs
  åt med `uniform int kind`: vanlig, löv, gräs och egna sorter.
- **Ljusmodellen (`shade`):**
  - Omgivningsljus = `mix(groundColor, skyColor, n.y*0.5+0.5) * ao`.
  - Solljus = diffust × skugga.
  - Löv får wrap-ljus (`ndl*0.55+0.45`) och motljus.
  - Liten glans och ett kantljus från himlen.
  - Varm sol (3,0; 2,8; 2,5) och sval himmel (0,45; 0,6; 0,85).
  - Dimma med exponentiell täthet och en ton som dras mot solen.
- **Skuggkartan:**
  - Ett djupbuffertobjekt med `rlLoadFramebuffer` och `rlLoadTextureDepth`, 2048², fäst med `rlFramebufferAttach`.
  - En ortografisk kamera från solen, som täcker 88 m framför spelaren.
  - **Flytta mitten i hela texlar sett från solen**, annars fladdrar
    skuggkanterna när man går.
  - PCF 3×3, bias efter lutningen och mjuk övergång mot kanten.
  - Koppla loss skuggtexturen innan den ritas.
  - Saker med alfa < 255 kastar ingen skugga. Små saker och träd långt bort
    hoppas över i skuggpasset.
  - Återställ klipplanen efteråt (`rlSetClipPlanes(0.05, 1500)`).
- **Ordningen för en bild:**
  1. skuggpass (`worldDraw` i `beginShadowPass`/`endShadowPass`);
  2. `ClearBackground`;
  3. himlen i 2D;
  4. `BeginMode3D`, världen och det man håller;
  5. `EndMode3D` och etiketterna i 2D.
- **Himlen:** en rektangel över hela skärmen. Riktningen räknas ur `invVP` och
  `gl_FragCoord`. Den har en övergång från horisont till zenit, en gloria runt
  solen och en solskiva, och moln av brus som projiceras på ett plan
  (`dir.xz/(y+0.12)`) och driver med vinden.
- **Marken:** ett stort nät som böljar utanför spelytan och är nästan plant på
  den.
  - En kartstextur (RGBA = jord, grus, åker, vete) som ritas på processorn
    säger vad som ligger var.
  - Brus i fyra skalor ger variation i färg och normal.
  - Mönster som rader och spår görs med `fwidth`-kantutjämning.
  - Branta sluttningar blir sten.
- **Vind:** i vertexshadern, `sway = sin(t*1.4 + pos) + sin(t*2.9 + ...)`
  gånger vindbyar gånger höjd². Löv fladdrar dessutom i små rörelser. Varje
  material har `wind` och `windHeight`.
- **Brustexturen:** 256², fyra kanaler, sömlöst värdebrus med flera oktaver
  (fbm) och olika skalor per kanal. Samma data finns kvar på processorn
  (`gfx::noise`), så att gräset kan placeras där shadern målar grönt.

## Instansiering (tusentals grässtrån, träd och småsaker)

- `struct Inst { x, y, z, yaw, scale, threshold, phase, tint }` är 32 byte och
  blir två `vec4` på attributplatserna **10 och 11** med `divisor 1`, via
  `rlLoadVertexBuffer`, `rlSetVertexAttribute` och `rlSetVertexAttributeDivisor`.
- Rita med `rlDrawVertexArrayElementsInstanced`. Saknar nätet vertexfärger,
  sätt ett standardattribut (`rlSetVertexAttributeDefault`).
- **WebGL 2 har ingen basinstans.** För att rita en del av bufferten: koppla
  om attributets byteoffset till `first * sizeof(Inst)` före varje anrop
  (`instDraw`).
- `threshold` per instans gör att gräset växer fram när ett värde, som hur ren
  gården är, passerar tröskeln. Inget behöver laddas upp igen.

## Modeller som byggs med kod (`builder.cpp`)

- `Builder` samlar hörn per material (`parts[M_COUNT]`). Funktioner:
  - `quad` (texturkoordinater i meter för materialet, eller hela rutan);
  - `poly` (konvex);
  - `box` (med vridning);
  - `cylinder` (topp och avsmalning), `cylinderIn` (insidan, för baljor);
  - `annulus`, `disc`;
  - `pole` (en stång från a till b), `beam` (en fyrkantig balk från a till b).
- `b.ao` är en lambda `Vector3 → 0..1` som bakas in i vertexfärgen och används
  som AO i shadern, till exempel mörkare nere vid marken och under takfoten.
- `finish()` gör en raylib-`Model` med ett nät och ett material per använt
  material (`UploadMesh`), och räknar ut en `BoundingBox`.
- Konventioner:
  - Fyrhörningar går **moturs sedda framifrån**.
  - Modellerna står med framsidan mot +z och foten i y = 0.
  - Registrera dem med namn (`"farm/wash_tub"`) och logga trianglar och mått.
- **Vanligaste felet är vända ytor.** Rendera modellen ensam från flera
  vinklar (`--model`, se skill `skarmbilder-granskning`) och vänd ordningen
  där ytan saknas.
- Delar som rör sig, som vevar, rullar och paddlar, byggs som egna modeller
  och animeras när de ritas.

## Texturer som räknas fram med kod

- `hash3`, sedan `rnd01`, sedan `vnoise` med period (sömlöst), sedan `fbm(u, v, cellerX, cellerY, oktaver, frö)`.
  `makeImage(w, h, f(u, v, x, y) → Color)`.
- Bygg texturen i lager. Plankor: färg per bräda, ådring av fbm, väder,
  kvistar och en list med ljus kant och skugga. Samma sätt fungerar för
  takpannor, sten, betong, zink, säckväv, karborundum och randigt papper.
- Kör alltid `GenTextureMipmaps`, `TEXTURE_FILTER_TRILINEAR`,
  `TEXTURE_FILTER_ANISOTROPIC_8X` och `TEXTURE_WRAP_REPEAT`. Materialtabellen
  säger hur många meter en textur täcker.
- Löv och gräs med alfa: ge mipnivåerna mer täckande alfa (`keepCoverage`),
  annars tunnas de ut på avstånd.
- Om ett köpt paket har en färgkarta som inte passar, färga om den när den
  laddas (`warmMetal`: gråblå blir varm stålplåt, mättade färger lämnas).

## Stora högar av föremål

En hög med miljontals småsaker (stenar, frukter, skrot), där varje synlig
ritas för sig. Metoden fungerade för två miljoner föremål:

- **Bara antalet sparas.** Dela högen i ett rutnät (till exempel 8 cm rutor)
  och lager. Varje föremål (ruta, lager) räknas fram ur
  `hash3(i, j, lager ^ seed)`: läge, storlek, vridning, lutning och nyans. Det
  som sparas per ruta är hur många som är borttagna.
- **Inget svävar.** Varje föremål faller längs ytans normal tills det når ett
  föremål i lagret under, i sin ruta eller hos de åtta grannarna, eller sitt
  golv. Spara svaren i en cache per bit.
- **Ras:** när man plockar faller föremålen ovanför. Är det brant rullar
  föremålet ovanför ner i hålet, och det översta i raset rullar hela vägen
  ner med studsar.
- **Detaljnivåer:**
  - Rita det översta lagret ut till cirka 40 m, lagret under till 7 m och ett
    tredje lager till 4 m.
  - Bitar om 16×16 rutor med instanser, tre detaljnivåer av föremålet och
    högst cirka 24 bitar som byggs om per bild.
  - Rita inte bitar bakom kameran eller på andra sidan högen.
- **Långt bort:** en textur med en höjdkarta i alfa. Shadern räknar fram en
  relief ur skärmderivatorna (`dFdx`, `dFdy`), utan tangenter. Nära sjunker
  ytan undan och syns bara i springorna, mörkare.
- **Färgen på avstånd:** springor och skuggor blandas ihop på avstånd, och
  högen blir mörk som jord. Lyft ljusheten med avståndet: albedo ×1,5–1,7
  mellan 8 och 32 m. Mjuka upp skuggan på avstånd och ge ett varmt studsljus
  inne i högen.
- **Räkna på tempot först.** En hög som är för stor krymper inte synbart (se
  skill `inkrementell-speldesign`).

## Det man håller (förstapersonsvy, `held.cpp`)

- Kör `rlDrawRenderBatchActive()` och `glClear(GL_DEPTH_BUFFER_BIT)`, och rita
  sedan i kamerans koordinater (höger, upp, fram). Då försvinner föremålet
  inte in i väggar.
- Visa det man bär i själva föremålet, inte som rutor på skärmen. Behållaren
  beror på hur mycket man kan bära: händer, hink, säck eller skottkärra.
  Innehållet är en hög som växer, på en mörk falsk botten.
- Rita ingen behållare när den är tom. Gungningen följer gången.

## Liv och effekter

- Rök och damm ritas som billboards med en mjuk prick (rund kant med lite
  moln i, alfa). Fjärilar flyger över det gröna och fåglar högt uppe.
- Mynt och föremål flyger längs en båge till rätt ställe. Ingen
  teleportering: föremålen ska synas hela vägen mellan maskinerna.

## Prestanda

- Logga trianglarna per instansgrupp, ranka dem och skär ner de största.
  Exempel: billigare blomgrupper, gräs bara där det syns, inga skuggor från
  långa avstånd. Scenen hade 1,7–2,3 miljoner trianglar och gick bra på datorn.
- Headless Chromium med SwiftShader ger 1–5 bilder per sekund. Det säger inget
  om hur snabbt spelet är på en riktig dator.

## Färgjustering med mätning

- Mät medelfärgen i ett område i skärmbilden:
  `convert bild.png -crop WxH+X+Y -resize 1x1 txt:-`.
  Jämför före och efter i siffror. Ögat luras av kontaktarkens skala.
- Vet du inte vad som syns? Felsökningsfärg: rita varje sorts material i en
  egen klar färg, eller tredubbla albedo för att se hur mycket tonmappningen
  och dimman pressar ihop skillnaden.
- **Solens höjd:** står solen lägre än en sluttning, hamnar hela sidan i
  skugga. I det tidigare projektet höjdes solen från 37° till 51°.
- Dämpa den mest skrikiga färgen i bilden (orange skyltar, mättade lackfärger),
  och mörka ner zink som ser vit ut i solen.
