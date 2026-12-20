# Idéer

## Omgång 4: forskning om liknande spel (cykler)

Användaren bad om cykler: undersök liknande spel, utveckla, och granska
grafiken ibland. Här samlas det som hittas och vad det ledde till.

### Cykel 1: mål och tempo

| Spel eller källa | Vad de gör | Vad vi tar |
|---|---|---|
| Inkrementella spel i allmänhet (bloggar om design) | Första köpet inom en minut, första automatiken inom några minuter. Någon återkoppling var 30–90 s, ett större delmål var 10–15 min. Tidiga belöningar ska ändra vad man kan göra. | En mållista som leder genom första timmen. Varje mål ger lite mynt. |
| PowerWash Simulator | Procent i hörnet, och varje del av ett jobb har en egen mätare som "dingar" när den är klar. Det sista lilla blir segt. | Målet syns i hörnet med en mätare och ett tydligt "Goal complete!". Berget delas i delmål (1 %, 5 %). |
| Hydroneer | Långsam start för hand, sedan band och automatik. Spelarna gillar när kedjan blir pålitlig och ogillar röran. | Målen pekar på nästa maskin i kedjan, en i taget, så att man inte går vilse. |

**Gjort:** 20 mål från "Pick a potato" till "Dig 5% of the mountain away",
med belöning, konfetti och en kö om flera klaras samtidigt. För köpmål visar
mätaren mynten mot priset. Boten klarar alla mål utom de två om berget, och
den längsta väntan mellan två mål är under tio minuter.

### Cykel 2: grafikgranskning av HUD och menyer

Mysiga gårdsspel (Stardew Valley och gratis "cozy farming"-paket) har
varma färger, ramar av trä och ljusa paneler. The Long Dark-analysen påminner
om att läsbarheten går före stilen.

**Gjort:** alla rutor är små träskyltar med mörk ram, svaga ådror, en ljus
kant och spikar i hörnen. Knapparna och korten i trädet är i samma bruna
ton. Räknaren för berget har fått en egen skylt, eftersom texten var svår att
läsa mot potatisen.

### Cykel 3: konstiga potatisar

| Spel | Vad de gör | Vad vi tar |
|---|---|---|
| Cookie Clicker | Gyllene kakor dyker upp slumpvis efter en minsta tid, ligger kvar en stund och ger en av flera halvslumpade belöningar som växer med produktionen. | Samma rytm: minst 2 minuter, sedan 2–5 minuter. Guldpotatisen ger sekunder av inkomsten, så den betyder lika mycket sent som tidigt. |
| Spel med sällsynta fynd i allmänhet | Det sällsynta ska synas på långt håll och kännas som en överraskning. | En ljuspelare över berget, gnistor, konfetti i fyndets färg och mynt som flyger till handen. |

**Gjort:** fyra sorter (guld, tvilling, tur och raket) med färg, glöd,
gnistor, ljuspelare, effekter med nedräkning i HUD:en och sparning. Den
första balansen gav en kedja av turpotatisar (boten köpte allt på 19
minuter). Nu kan ingen ny turpotatis komma medan en verkar, och effekterna är
kortare.

### Cykel 4: ljud

PowerWash Simulator får mycket av sin känsla från "dinget" när en del blir
ren. sfxr (DrPetter, Ludum Dare 2007) visar att enkla toner, glidningar och
brus räcker för spelljud. Ett Godot-exempel låter tonen stiga för varje mynt i
en serie och börja om efter en paus, med ett tak så att det inte blir gällt.
Ett råd var att ett myntljud som är kul en gång kan bli tröttsamt tionde
gången.

**Gjort:** elva ljud räknade med kod, en stigande plockserie, svagare mynt för
banden (högst ett per bild), fotsteg, klick i menyerna och M för att stänga av.
`--sounds` skriver ljuden som WAV så att de kan granskas som spektrogram.

### Cykel 5: grafikgranskning av det man bär

Skärmbilder mitt i spelet visade ett högt torn av tjugo potatisar i handen.
I förstapersonsspel är händerna och det man håller nästan alltid i bild
(TV Tropes, "First Person Ghost"), och man ritar dem som en egen modell för
kameran, eftersom modellen för tredje person ser ryckig ut nära kameran
(Cyberpunk-moddarnas guide). En studie från York University om HUD i
förstapersonsspel påpekar att rutor ovanpå bilden kan bryta inlevelsen. Att
visa hur mycket man bär på själva föremålet är ett sätt att slippa dem.

**Gjort:** tre nya modeller med kod: en zinkhink med bygel (bär 5), en
jutesäck (bär 10) och en röd skottkärra med trähandtag och gummihjul (bär
20). Det man bär ligger i behållaren som en hög som växer, på en mörk falsk
botten så att den ser full ut när den är full. Skottkärran skjuts framför en
och lutar så att man ser ner i flaket. `--carry 20,17` i skärmbildsläget
visar det.

### Cykel 6: rullskalaren och takten i mellanspelet

Simuleringen visade att hela trädet var köpt efter 37 minuter, men målet är
sex timmar. Anthony Pecorellas serie "The Math of Idle Games" (Kongregate)
beskriver grundmodellen: priset växer exponentiellt (pris = bas · tillväxt^antal,
till exempel 1,07 i AdVenture Capitalist) medan produktionen växer linjärt,
och nya nivåer av producenter tar över när de gamla planar ut. Andra
utvecklare använder 1,1–1,15 per köp. Vi har 1,6 per maskin, eftersom varje
maskin syns och tar plats; det är nya sorters maskiner och produkter som ska
bära takten. Industriella skalmaskiner nöter bort skalet med roterande rullar
av karborundum medan vatten sprutar ovanifrån, och potatisen matas in genom en
tratt.

**Gjort:** Roller Peeler (8 000) med egen modell: tratt, sex rullar som
snurrar, spolrör med droppar, ränna, back och en balja där skalet faller ner.
Potatisen syns medan den rullar och byter till skalad på vägen. Water Jets
(20 000) gör den dubbelt så snabb. Två nya mål. Boten bygger linjen trumma →
rullskalare → gryta. Zinken är mörkare, eftersom den såg vit ut i solen, och
behållaren syns först när man bär något.

**Nästa steg för takten:** fler produkter (chips, mos, mjöl) som var och en
öppnar en ny maskinlinje, och större grävare, så att berget faktiskt krymper.

### Cykel 7: chipslinjen

Riktiga chipslinjer (PotatoPro om kontinuerliga linjer) går i ordningen
tvätt, skalning, skivning i en snabb centrifugal- eller rotationsskärare
(1,2–1,8 mm tjocka skivor), sköljning, en kontinuerlig fritös där bandets
hastighet styr tiden i oljan, kryddning och packning. Om fabriksspel skriver
utvecklare att spelaren ska lära sig en linje innan nästa blir svårare, och
att mellanspelet är där det oftast blir tjatigt (Game Developer, "An ode to
optimization videogames"; spelarkommentarer om Idle Tycoon Manufacturing).

**Gjort:** Chip Slicer och Chip Fryer med egna modeller: en rund kåpa med
tratt, motor och ränna, och en lång fritös med glödande brännare, paddlar
som drar skivorna genom oljan, huv, skorsten med ånga och ett lutande band
ut. Två nya saker (skivor och chips i en randig pappersbåt), två
uppgraderingar i grenen Fries & Chips och fyra mål. Boten bygger om linjen
till chips och har allt efter 67–78 minuter.

**Nästa:** en påsmaskin (chips blir chipspåsar) och kryddning, mos och mjöl,
och en större grävare så att berget krymper.

**Idéer för senare cykler:** fler delmål för berget (10 %, 25 %, 50 %), ljud
när ett mål klaras, och konstiga potatisar som ger överraskningar mellan
målen.

### Cykel 8: grafikgranskning av berget på avstånd och bärraden

Berget såg gyllene ut nära men som en mörk jordhög från ståndet. Två
orsaker: solen stod för lågt (cirka 37°), så hela sidan mot ståndet låg i
skugga på en hög med samma lutning, och potatisarna längst bort blev små
mörka prickar med mest skugga mellan sig.

**Gjort:** Solen står nu cirka 51° upp. Långt bort ljusnar potatisarna,
skuggorna mjukas upp och studsljuset från marken är varmare, ungefär som
luftperspektiv. Raden med upp till tjugo tomma rutor längst ner är borta.
I stället finns en liten träskylt med det man håller, "Carrying n/cap" och
en tunn stapel som blir orange när det är fullt. Hinken, säcken och
skottkärran visar redan potatisarna.

## Omgång 3: vad högen ska bestå av (gäller nu)

Användaren undrade om högen borde bestå av **en sorts sak** i stället för
blandat skrot. Svaret var ja: en miljon likadana saker går att rita, målet
blir en siffra som sjunker och kedjan blir enklare.

### Högar som föreslogs

| Grupp | Förslag |
|---|---|
| Fynd och mysterier | Lost Parcels (paket som aldrig hämtades ut), E-Waste (gamla mobiler), Dragon's Hoard (mynt och smycken) |
| Natur | Log Pile (timmer), Lemon Mountain (citroner) |
| Roliga | A Million Rubber Ducks, Lost Socks, Toy Bricks |
| Industri | Can Mountain (burkar), Bottle Hill, Tire Mountain, Barrel Yard, Car Graveyard |
| Gruva | The Mine / Asteroid |

### Asteroiden (provades och lades åt sidan)

Användaren gillade först asteroiden: man svävar med jetpack, slår loss
material och flyger med ett litet skepp till en rymdstation för att sälja.
Svaren från frågerundorna var:

- svävar men dras mot stenen;
- en jättesten som krymper;
- styr skeppet själv, kort resa;
- syre och bränsle som gränser;
- all förädling på stationen;
- borrar och band, drönare, fraktskepp och masskastare;
- stiliserat med snyggt ljus;
- skeppsdelar och beställningar som produkter;
- ådror av material som kombineras;
- målet att asteroiden ska vara borta.

Ett berg med bara sten och ådror kändes inte roligt nog: man ville kunna
**producera** något. Användaren bad sedan om en ny idé, men ville fortfarande
ha **ett berg med något som ska försvinna**.

### Berget

Förslagen var sten med malmådror, en gammal varphög, ett sandberg och en
glaciär. Användaren valde **en stor potatishög** med en **gård i
bakgrunden**, och den **stad som växer** som först föreslogs ströks eftersom
den blir för mycket jobb. Namnet blev **Potato Mountain**, och spelet ska vara
på engelska.

Det som behölls från tidigare: förstapersonsvy, långsamt för hand och sedan
maskiner, bygga fritt och prestige med ny plats.

Se `DESIGN.md`.

## Omgång 2: inkrementellt spel

Speltypen byttes från strategi till ett **inkrementellt spel**. I början går
det långsamt och man gör allt för hand, en sak i taget: förbereda, sedan
sälja. Man köper uppgraderingar, och till slut tar automatiserade processer
över. Exemplen var att sälja alla citroner eller öppna ett paket med en
miljon lager.

### Idéer som föreslogs

| Idé | Kort |
|---|---|
| Citronimperiet / Citronberget | Plocka, pressa och sälj lemonad tills miljonte citronen är såld. |
| Miljonpaketet | Ett paket med 1 000 000 lager som rivs ett i taget. |
| Djupgruvan | Gräv ner till jordens kärna. *Gillades.* |
| Paketcentralen | Sortera och skicka en miljon paket. |
| Skattdykaren | Dyk efter fynd ner till havets botten. |
| Asteroidgruvan / Asteroiden som krymper | Bryt en asteroid tills den är borta. *Gillades.* |
| Myrstacken | En myra som bär en smula i taget. |
| Från gruva till rymden, Planetätaren, Svarta hålet | Varianter på gruvan och asteroiden. |
| Guldrushen, Robotfabriken, Dinosauriegrävningen, Månbasen | Andra riktningar. |
| **Skrothögen** | En gigantisk skrothög som syns och krymper. **Vald.** |

### Vad som avgjorde

- **Målet ska synas:** en hög som ska försvinna eller ett paket som ska
  öppnas.
- Det roligaste är **maskiner som tar över** det man först gjorde för hand.
- Känslan ska vara **mysig och lite rolig**, och platsen ska bli **grönare
  och renare** när högen krymper.

Därför blev det **Skrothögen**. Temat byttes senare till potatis, se omgång 3.

## Omgång 1: strategispel (övergiven)

Den första designen var strategispelet *Vägskäl*: ett rike mot en levande
dimma, med fem vägar, hybrider och hjältar. De andra idéerna var ett
handelshus i skärgården, en månkoloni och en häxträdgård. Speltypen byttes
innan något spelbart hade byggts. Designen finns kvar i git-historiken.
