# Potato Mountain: designdokument

Spelet hette tidigare *Skrothögen* och handlade om en skrothög. Temat byttes
efter frågerunda 3 i `IDEER.md`. Mappen heter fortfarande `skrothogen/`, och
den gamla designen finns i git-historiken.

## Spelidé

Ett mysigt inkrementellt spel i **3D med förstapersonsvy**. Mitt på en gård
ligger ett **jättelikt berg av potatis**. Bondgården syns i bakgrunden.
Målet är att få berget att försvinna. I början plockar man en potatis i taget
och säljer den i gårdsståndet vid vägen. För pengarna köper man först
**manuella maskiner** som man sköter själv, till exempel en tvättbalja och en
skalare med vev. Sedan köper man **automatiska maskiner** som man placerar
fritt och kopplar ihop med band. Till slut sköter maskinerna allt, och
potatisen blir pommes, chips, mos, mjöl, bioplast och knäppa uppfinningar.
Berget krymper hela tiden, och en räknare visar hur många potatisar som är
kvar.

Allt i spelet är på engelska. Svenska namn i det här dokumentet följs av det
engelska namnet i spelet inom parentes där det behövs.

## Beslut från frågerundorna

| Del | Beslut |
|---|---|
| Namn | **Potato Mountain** (engelska, som all text i spelet) |
| Speltyp | Inkrementellt: först för hand, sedan manuella maskiner, sedan automatiska. |
| Mål | Ett potatisberg som syns och krymper. Platsen är klar när berget är borta. |
| Årstider | Årstiderna går medan berget krymper: vår i början, sedan sommar och höst, och vinter när berget är borta. |
| Miljö | En gård med bondgården i bakgrunden. Miljön vi har byggt återanvänds. |
| Stad | **Ingen stad.** Det blir för mycket jobb. Man säljer vid gården. |
| Produkter | Pommes och chips, mos och mjöl, stärkelse till plast och papper, knäppa uppfinningar. |
| Fynd | **Konstiga potatisar** som ger bonusar, och några blir hjälpare. De hittas på nytt på varje plats. |
| Tempo | Aktivt först, sedan idle medan spelet är öppet. **Ingen** framsteg när spelet är stängt. |
| Längd | Ungefär **6 timmar** till första slutmålet. Nystarter går snabbare. |
| Uppgraderingar | Ett träd **utan val**: till slut kan man köpa allt. |
| Bygga | **Fritt från start**, med små lager mellan stegen så att flaskhalsar syns. |
| Nystart | **Ny miljö och nytt berg** av en annan sorts potatis på varje plats. Man väljer en sak att köpa för prestige, och köpen samlas för alltid. |
| Spelaren | Man styr sin egen gubbe hela tiden i **förstapersonsvy** (WASD och mus). |
| Grafik | Stiliserat med snyggt ljus. Modeller från Kenney och Quaternius (CC0), egna modeller där något saknas. |
| Plattform | **Webben först.** Windows och Linux byggs också. |

## Spelloop

1. **Plocka:** gå fram till berget och plocka en potatis (E). I början bär man
   en i taget, och den syns i handen.
2. **Sälj:** lägg potatisen i gårdsståndet (Farm Stand) och få ett mynt.
3. **Köp:** öppna trädet (Tab) och köp uppgraderingar, eller bygg maskiner (B)
   och placera dem.
4. **Förädla för hand:** med manuella maskiner blir potatisen värd mer. Man
   tvättar den i baljan, vevar skalaren och friterar i grytan. Man måste stå
   vid maskinen medan den jobbar.
5. **Automatisera:** en skopa tar potatis från berget och lägger den på ett
   band. Bandet för den genom tvätt, skalare, skärare och fritös till
   lastkajen. Varje maskin har ett litet lager framför sig. När lagret växer
   syns det var kedjan är för långsam.
6. **Fler kedjor:** mos, mjöl, stärkelse och uppfinningar ger högre priser och
   nya maskiner.
7. **Berget krymper.** När det är borta är platsen klar, och man reser vidare
   med ett prestigeköp.

## Tre nivåer av arbete

| Nivå | Hur det känns | Exempel |
|---|---|---|
| För hand | En sak i taget, långsamt | Händer, hink (bär 5), säck, skottkärra (bär 20) |
| Manuella maskiner | Man står vid maskinen och håller E eller vevar | Tvättbalja, skalare med vev, potatisskärare med spak, frityrgryta, mosstöt, handkvarn |
| Automatiska maskiner | Går av sig själva, kopplas med band | Skopa, band, tvättrumma, skalmaskin, skärmaskin, fritös, förpackare, kokare, tork, kvarn, stärkelsepress, extruder |
| Stora maskiner | Flyttar mycket åt gången | Traktor med frontlastare (man kör den själv), grävmaskin, potatiskanon |

## Produktkedjor

| Kedja | Steg | Säljs som (namn i spelet) |
|---|---|---|
| Rå | Plocka | Potato |
| Tvättad | Plocka → tvätta | Washed Potato |
| Pommes | Tvätta → skala → skär i stavar → fritera → packa | Fries |
| Chips | Tvätta → skiva tunt → fritera → salta och påsa | Chips |
| Mos | Tvätta → skala → koka → mosa | Mashed Potatoes |
| Mjöl | Tvätta → skiva → torka → mala | Potato Flour |
| Bröd | Mjöl → baka | Potato Bread |
| Stärkelse | Riv → skölj → låt sjunka → torka | Starch |
| Plast och papper | Stärkelse → koka med tillsatser → pressa | Bioplastic, Paper, Glue |
| Uppfinningar | Potatis + koppar och zink | Potato Battery, Potato Cannon |

Potatisbatterier säljs, men de kan också sättas bredvid en maskin så att den
går fortare. Potatiskanonen skjuter potatis från berget till en tratt långt
bort och blir ett roligt sätt att frakta.

Man säljer i **gårdsståndet** vid vägen, där bilar stannar. Senare bygger man
en **lastkaj** där en lastbil hämtar fulla pallar.

## Uppgraderingsträdet (utan val)

Ett träd där varje nod låser upp nästa. Exempel:

- **Händer:** arbetshandskar, hink, säck, skottkärra och snabba stövlar.
- **Ståndet:** större stånd, bättre skyltar och högre pris.
- **Manuellt:** tvättbalja, skalare, skärare, frityrgryta, mosstöt och
  handkvarn.
- **Automatik:** band, skopa, tvättrumma, skalmaskin, skärmaskin, fritös och
  förpackare.
- **Fler kedjor:** kokare och mos, tork och kvarn, bageri, stärkelse, plast,
  papper och uppfinningar.
- **Berget:** traktor, grävmaskin och potatiskanon, som tar många potatisar
  åt gången.

## Mål (Goals)

Ett mål i taget syns i övre högra hörnet: vad man ska göra, hur långt man har
kommit och belöningen i mynt. När målet klaras blir rutan grön ("Goal
complete!"), det kommer lite konfetti och nästa mål glider in. Målen ligger i
en tabell i `src/core/content.cpp`.

| Mål | Belöning |
|---|---|
| Pick a potato from the mountain | 1 |
| Sell 5 potatoes at the Farm Stand | 3 |
| Buy a Bucket (press Tab) | 5 |
| Sell 30 potatoes | 10 |
| Buy the Price Sign | 10 |
| Buy a Wash Tub (press B) | 15 |
| Sell 25 washed potatoes | 25 |
| Earn 300 coins | 30 |
| Buy a Hand Peeler | 40 |
| Peel 30 potatoes | 60 |
| Buy a Fry Pot | 100 |
| Sell 40 Fries | 100 |
| Lay a piece of conveyor belt | 30 |
| Let a belt sell 50 things | 150 |
| Buy a Potato Scoop | 200 |
| Let the scoop dig 200 potatoes | 250 |
| Buy a Wash Drum | 300 |
| Earn 25,000 coins | 1 000 |
| Buy a Roller Peeler | 800 |
| Make 1,000 fries | 3 000 |
| Earn 100,000 coins | 2 000 |
| Buy a Chip Slicer | 2 500 |
| Buy a Chip Fryer | 4 000 |
| Sell 500 chips | 10 000 |
| Dig 1% of the mountain away | 2 000 |
| Dig 5% of the mountain away | 5 000 |

- Räknemålen räknar allt sedan omgången började, så ett mål kan vara klart
  direkt när det dyker upp. Då klaras det nästa bildruta, och notiserna
  köas.
- För köpmål visar mätaren mynten mot priset, och "Press Tab!" eller "Press
  B!" när man har råd.
- Belöningarna är små jämfört med vad man tjänar just då. Boten köper hela
  trädet ungefär tre minuter fortare med målen.

## Ljud

Alla ljud räknas fram i koden när spelet startar (`src/app/sound.cpp`), som
i sfxr: toner, klockor med övertoner och filtrerat brus. Inga ljudfiler.

| Ljud | När |
|---|---|
| Ett mjukt "tock" | man plockar; i en serie går varje plock ett halvtonsteg upp (högst en oktav) och serien börjar om efter en sekunds paus |
| Duns | något läggs i en maskin, på ett band eller tas ut |
| Två toner uppåt | sålt; banden säljer svagare och högst en gång per bild |
| Duns och ackord | köpt eller byggt |
| Brutet ackord C–E–G–C | ett mål är klart |
| Plingar | en konstig potatis dyker upp |
| Glidande ton och klocka | man tar den |
| Fotsteg | när man går |

**M** stänger av och sätter på ljudet.

## Konstiga potatisar (fynd och hjälpare)

Ibland ligger en konstig potatis i berget. Den syns på långt håll, glittrar
eller har en udda form.

**Första versionen (gjord).** Som Cookie Clickers gyllene kakor: den första
kommer tidigast efter 2 minuter, och sedan en ny var 2–5 minut. Den ligger
nära bergets fot, glöder i sin färg, har gnistor och en ljuspelare som syns
över hela gården, och sjunker tillbaka efter 80 sekunder. Man tar den med E.

| Sort (namn i spelet) | Hur ofta | Vad den gör |
|---|---|---|
| Golden Potato | 50 % | Mynt: 45 sekunders inkomst, minst 10 |
| Twin Potato | 20 % | Maskiner och skopor jobbar dubbelt så fort i 30 s |
| Lucky Potato | 15 % | En ny konstig potatis var 15–35 s i 90 s (men ingen ny Lucky) |
| Rocket Potato | 15 % | Man springer 60 % fortare i 45 s |

Effekterna syns under mynten med tid kvar. Boten hämtar alla, och med dem
köper den hela trädet på 33–39 minuter.

Tabellen nedan är hela idén, med hyllan och hjälparna som kommer senare.

| Fynd (namn i spelet) | Vad den gör |
|---|---|
| Guldpotatis (Golden Potato) | Säljs för mycket, eller ställs på hyllan och höjer alla priser lite för alltid. |
| Jättepotatis (Giant Potato) | För tung att bära. Man rullar den till ståndet, och den blir lika mycket som 200 vanliga. |
| Hjärtpotatis (Lucky Potato) | Fler konstiga potatisar dyker upp en stund. |
| Groende potatis (Sprouting Potato) | Planteras i landet och växer till hjälparen **Sprout**, som bär potatis till närmaste maskin. |
| Potatis med ansikte (Tater) | Vaknar och blir en hjälpare som plockar från berget. |
| Lysande potatis (Glowing Potato) | Sätts i en maskin och gör den snabbare för alltid. |
| Tvillingpotatis (Twin Potato) | En maskin gör dubbelt så mycket en stund. |
| Urtidspotatis (Ancient Potato) | Ställs på hyllan som en samlarsak. |

Fynden samlas på en hylla i bondgården, så att man ser vad man har hittat.
De följer inte med till nästa plats, utan man hittar dem på nytt.

## Berget

- Berget har **2 000 000 potatisar** (användarens beslut). Så många rymmer ett
  berg med radien 8 m och höjden 6 m. En räknare visar hur många som är kvar
  (Potatoes left). Logiken sparar bara antalet.
- För ögat är varje potatis ritad: det översta lagret och två lager under
  (se `GRAFIK.md`). Längre bort tar en målad yta över.
- Det man plockar för hand blir gropar i berget. Berget krymper i storlek med
  kubroten av andelen som är kvar, eftersom det är volymen som minskar. Det
  syns alltså först när maskinerna tar mycket åt gången.
- När man plockar rullar några potatisar ner för sluttningen och det dammar
  lite jord.

## Första versionen av logiken: för hand och manuella maskiner

Användaren valde att logiken först ska täcka handarbetet och de manuella
maskinerna, utan automation. Pengarna kommer direkt när man lägger något i
gårdsståndet; bilar som köper över tid kan komma senare. Berget töms inte i
den här versionen, för det kräver automatiska maskiner.

**Saker man bär.** Varje maskin gör potatisen värd mer:

| Sak (namn i spelet) | Värde i mynt | Görs i |
|---|---|---|
| Potato | 1 | plockas i berget |
| Washed Potato | 3 | Wash Tub |
| Peeled Potato | 7 | Hand Peeler |
| Fries | 16 | Fry Pot |

**Plocka.** E vid berget plockar en potatis. Håller man inne E plockar man
en i taget så länge händerna har plats. I början bär man en.

**Gårdsståndet (Farm Stand).** E säljer allt man bär, och mynten kommer
direkt. Ståndet står fast i gårdens nordöstra hörn, närmast boningshuset och
vägen dit, där kunderna kommer. Det kan inte flyttas. Runt det finns ett
försäljningshörn: trägolv, lådor med potatis, en griffeltavla med priserna,
blomtunnor, en bänk, en lykta och vimplar. Utanför staketet finns en
grusficka vid vägen med en vägskylt (FRESH POTATOES) och en brevlåda. En
upptrampad stig går från berget till ståndet. Vägen är ungefär 20 meter, så i
början tar varje potatis tid; därför lönar sig hinken och att ställa
maskinerna klokt.

**Manuella maskiner.** Varje maskin tar en sorts sak och gör nästa. Den har
ett litet lager in och ett lager ut (20 vardera), så att man ser var det
stockar sig. Håller man E vid maskinen lägger man först i det den tar emot,
sedan jobbar man, och det färdiga hamnar i händerna när de har plats.

| Maskin (namn i spelet) | Tar | Gör | Hur |
|---|---|---|---|
| Wash Tub | Potato | Washed Potato | Håll E, 0,5 s per potatis |
| Hand Peeler | Washed Potato | Peeled Potato | Håll E och veva, 1 s per potatis |
| Fry Pot | Peeled Potato | Fries | Friterar själv, 5 åt gången på 8 s |

Frityrgrytan är manuell på så sätt att man måste bära dit och hämta, men
den friterar medan man gör annat. Det är en första smak av att maskiner
jobbar själva.

Maskinerna köps en i taget i byggläget (B), till fullt pris, och varje ny av
samma sort blir dyrare. De låses inte upp i trädet först (se *Köpa en sak i
taget* nedan). Allt kan placeras och flyttas fritt.

**Trädet i första versionen.** Priserna justeras efter botens körningar.
Det man köper i grenen Hands syns: potatisarna ligger i hinken, säcken eller
skottkärran man bär, och högen i den växer för varje plock.

| Gren | Uppgraderingar i ordning |
|---|---|
| Hands | Bucket (bär 5), Work Gloves (plockar 40 % fortare), Sack (bär 10), Wheelbarrow (bär 20) |
| Boots | Rubber Boots (går 20 % fortare), Running Boots (20 % till) |
| Farm Stand | Price Sign (+20 % pris), Bigger Stand (+30 %), Painted Sign (+40 %) |
| Washing | Scrub Brush (tvättar dubbelt så fort), kräver en Wash Tub |
| Peeling | Sharp Blade (skalar dubbelt så fort), kräver en Hand Peeler; Water Jets (rullskalaren dubbelt så fort), kräver en Roller Peeler |
| Fries & Chips | Big Pot (8 åt gången och 50 % fortare), kräver en Fry Pot; Slicer Blades (skäraren dubbelt så fort, 50 000); Longer Fryer (fritösen tar 20 åt gången, 80 000) |
| Automation | Fast Belts, Big Scoop (se nästa avsnitt) |

**Mynt.** Pengarna heter bara mynt och visas som en siffra med ett mynt.

**Mål för versionen.** Ungefär 30–40 minuter tills allt i trädet är köpt.
Boten mäter tiden. Ett test med ett litet berg kontrollerar att berget går
att tömma och att slutet fungerar.

## Andra versionen: den första automatiken

Nästa steg är att maskinerna börjar sköta sig själva. Bilar som köper vid
ståndet väntar (användarens beslut). Användaren ändrade versionen efter den
första provningen: man köper en sak i taget, och bandet fylls först för hand
ur skottkärran. Sedan kommer maskiner som lägger på bandet och blir bättre och
bättre.

En plockarm fanns med en kort tid men togs bort. Den står still medan berget
krymper bort från den. Användaren valde det enklaste: **bandet går genom
maskinerna.**

### Köpa en sak i taget

Inget låses upp i trädet för att sedan byggas billigt. Varje maskin och
bandbit köps en i taget i byggläget, till fullt pris. Listan visar bara det
man kan köpa nu och nästa sak i kedjan: nästa sort dyker upp när man har köpt
den förra minst en gång. Då syns målet hela tiden utan att listan blir lång.

| Ordning | Sak (namn i spelet) | Första | Varje ny |
|---|---|---|---|
| 1 | Wash Tub | 50 | +60 % |
| 2 | Hand Peeler | 400 | +60 % |
| 3 | Fry Pot | 1 200 | +60 % |
| 4 | Conveyor Belt (en bit) | 30 | +3 % per bit man har |
| 5 | Potato Scoop | 2 500 | +60 % |
| 6 | Wash Drum | 3 500 | +60 % |
| 7 | Roller Peeler | 8 000 | +60 % |
| 8 | Chip Slicer | 25 000 | +60 % |
| 9 | Chip Fryer | 40 000 | +60 % |

Trädet har kvar uppgraderingarna för händerna, stövlarna och ståndet, och
förbättringar av maskinerna. En förbättring syns i trädet från början men
kräver att man äger maskinen den gäller (till exempel *Needs a Wash Tub*).

### Bandet går genom maskinerna

Ett band byggs bit för bit. Varje klick köper en rak bit på upp till 2 m:
bitarna börjar där den förra slutade, och man svänger genom att peka åt ett
annat håll. Pekar man nära en maskin, gårdsståndet eller ett annat band fäster
bitens ände där, och biten blir kortare (minst 1 m) för samma pris. Bandet
går 1,2 m/s och sakerna ligger minst 0,32 m isär.

- **In i en maskin:** slutar bandet vid en maskin lägger det i om maskinen
  tar den sortens sak och har plats. Annars stannar bandet, och kön syns.
- **Ut ur en maskin:** börjar bandet vid en maskin tar det själv det maskinen
  gjort, en sak i taget när det finns plats på bandet. Skopan fungerar
  likadant genom sin ränna. Så går en linje från maskin till maskin: band in,
  band ut.
- Slutar bandet vid gårdsståndet säljs sakerna direkt, med samma pris som när
  man säljer själv.
- Slutar det där ett annat band börjar, eller på ett annat bands sida, går
  sakerna över till det.
- I byggläget tar X bort biten man tittar på. Man får tillbaka vad den senaste
  biten kostade, så att det inte kostar något att bygga om.

De manuella maskinerna (Wash Tub, Hand Peeler) jobbar bara när man håller E
vid dem, även om ett band går genom dem. Fry Pot, Wash Drum och Roller Peeler
jobbar själva.

**För hand ur skottkärran.** I början lägger man själv potatisen på bandet:
E vid ett band lägger allt man bär på bandet, utspritt med plats emellan från
där man pekar och bakåt. Får inte allt plats håller man inne E så fylls det på
när bandet rör sig. Ett band från bergets fot till ståndet sparar den långa
promenaden: man fyller skottkärran, tömmer den på bandet och går tillbaka.

### Potatisens väg syns hela tiden

En sak hoppar aldrig. Den rör sig alltid från där den syns till där den
kommer att synas, och platsen den ska till syns först när den landat:

- från bandets ände upp i maskinens öppning (tratten, vattnet, grytan);
- i maskinen: i vattnet, i tratten, i grytan eller på spisen bakom den;
- från maskinen ner i backen (ur skalarens pip, ur trummans ände ner för
  rännan, upp ur vattnet eller oljan);
- ur backen ner på bandet som börjar vid maskinen;
- från skopans skopor ner för rännan i lådan, och ur lådan ner på bandet;
- mellan två band som möts från sidan;
- från handen till bandet eller maskinen, och tillbaka.

### Maskiner som gör det bättre och bättre

| Steg | Vad | Flyttar ungefär |
|---|---|---|
| För hand | skottkärran, 20 åt gången på bandet | så fort man går |
| Potato Scoop | gräver 1 per 1,2 s och lägger på bandet själv genom sin ränna, eller i sin låda | 0,8 per sekund |
| Big Scoop (uppgradering) | skopan gräver dubbelt så fort | 1,7 per sekund |
| Fast Belts (uppgradering) | banden går 50 % fortare, 1,8 m/s | upp till 5,6 per sekund |

**Skopan (Potato Scoop)** står vid bergets fot. Börjar ett band vid rännan
lägger skopan potatisen direkt på bandet; annars fylls lådan (20), som man
tömmer själv. Där skopan gräver blir det en grop i berget. När berget krymper
flyttar man skopan närmare (F i byggläget).

**Tvättrumman (Wash Drum)** tvättar tre potatisar åt gången på 2,4 s. Ett band
in fyller tratten, och ett band ut tar det tvättade.

**Rullskalaren (Roller Peeler)** skalar fem tvättade potatisar åt gången på
3 s, utan att man håller E. Den liknar riktiga skalmaskiner: potatisen faller
ner i en tratt och rullar över sex sträva rullar av karborundum medan vatten
sprutar ovanifrån, och skalet faller ner i en balja. Med den kan hela linjen gå
själv: skopa, band, trumma, band, rullskalare, band, frityrgryta, band, stånd.
Pommes ger fem gånger så mycket som tvättad potatis, så linjen är ett stort
steg. Trumman blir då flaskhalsen, och man köper en till.

**Chipslinjen** kommer efter rullskalaren och liknar riktiga chipsfabriker:
**Chip Slicer** (25 000) slungar skalad potatis mot knivar i en rund kåpa och
gör två skivor i sekunden (*Potato Slices*, värda 9). **Chip Fryer** (40 000)
är ett långt tråg med het olja, en huv och en skorsten; paddlar drar tio skivor
åt gången genom oljan på 6 s, och ett lutande band lyfter upp chipsen
(*Chips*, värda 40, i en randig pappersbåt). Linjen blir då: skopa, trumma,
rullskalare, skärare, fritös, stånd. Chips är värda mer än pommes för varje
potatis, så den lönar sig att bygga om till.

| Uppgradering | Pris | Kräver |
|---|---|---|
| Fast Belts | 1 200 | en bandbit |
| Big Scoop | 5 000 | en Potato Scoop |
| Water Jets | 20 000 | en Roller Peeler |

**Mål för versionen.** Boten ska köpa hela trädet och en av varje sak på
ungefär 80–95 minuter (en människa; boten tar 67–78 minuter med målen,
rullskalaren och chipslinjen). Berget töms fortfarande inte; det kräver stora maskiner
i en senare version.

## Platser och prestige

Varje plats har en ny miljö och ett berg av en annan sorts potatis:

1. **Gården** (The Farm): gula potatisar på en nordisk gård på sommaren.
2. **Höglandet** (The Highlands): lila potatisar på terrasser i bergen.
3. **Ön** (The Island): sötpotatis på en tropisk ö.
4. **Vintern** (The Frozen North): frusen potatis i snö, med norrsken.

När berget är borta väljer man **en sak att köpa för prestige**, till exempel
att alltid börja med en maskin, bära mer, få högre priser eller hitta fler
konstiga potatisar. Köpen samlas och följer med i alla framtida omgångar.

## Kontroller

| Tangent | Gör |
|---|---|
| WASD + mus | Gå och titta |
| E | Plocka upp, lägga i, lägga på bandet, använda en manuell maskin (håll inne) |
| Vänsterklick | Använda, placera |
| B | Byggläge (välj maskin eller bandbit, R vrider, F flyttar, X tar bort en bandbit, högerklick avbryter) |
| Tab | Uppgraderingsträdet |
| Esc | Meny och paus |

## Teknik

- **Logiken** (`src/core/`, utan raylib) skrivs om för potatis: berget,
  potatis och produkter, band med lager, manuella och automatiska maskiner,
  ekonomi, trädet, fynd, hjälpare och platser. Innehållet ligger i
  datatabeller. Allt körs med fasta tidssteg och seedad slump.
- **Appen** (`src/app/`) behåller renderaren och miljön: ljus, skuggor,
  himmel, terräng, gräs och träd. Berget får en ny renderare med instansierade
  potatisar i flera detaljnivåer.
- **Tester:** en bot spelar hela platsen utan grafik för att mäta tiden till
  målet (cirka 6 timmar första gången) och hitta krascher. Testerna körs med
  ASan och UBSan.

## Modeller som behövs

Först görs modellerna som mallar utanför spelet och visas med skärmbilder.
De flesta är små och några är stora.

- **Små:** potatisar i 5 varianter (rund, avlång, knölig, liten, jordig) med
  enklare versioner för avstånd, de 8 konstiga potatisarna, produkter (pommes
  i ask, chipspåse, mosburk, mjölsäck, stärkelse, plastkulor, pappersrulle,
  limburk, potatisbatteri) och verktyg (hink, säck, back, skyffel).
- **Stora:** gårdsståndet, skottkärran, de manuella maskinerna, de automatiska
  maskinerna, band, traktor med frontlastare och lastbil.

## Gårdens miljö

Miljön hålls enkel. Det är ett staket runt området där man kan gå och bygga,
med berget i mitten. Utanför står gårdens byggnader: boningshuset, ladan,
silon och maskinhallen. Det finns inga djur eller hagar, och inget annat
extra (användarens beslut). Byggnaderna görs en i taget och visas med
skärmbilder innan nästa görs.

Spelytan är 50 × 50 m med ett gärdesgårdsstaket av grått trä runt om. Berget
har radien 8 m och står i mitten. Grinden står öppen mitt på norra sidan, mot
gårdsplanen. Bakom grinden finns grusplaner framför ladan, silon och
maskinhallen, och grusvägar med hjulspår mellan dem, med gräs däremellan.
Boningshuset står öster om gårdsplanen med en egen gräsmatta och grusgång.
Inne på spelytan är marken upptrampad runt berget och längs stigen till
grinden, och gräset står kvar närmast staketet. Marken ritas med en karta
(upptrampad jord och grus) som både shadern och gräsutplaceringen läser.

## Öppna frågor (ställs under utvecklingen)

1. Vad händer när berget är borta? En liten fest på gården i vintersnön, och
   sedan väljer man sitt prestigeköp?
2. Ska det finnas musik? (Ljudeffekter finns: de räknas fram i koden.)
3. Ska gårdsståndet senare sälja till bilar över tid i stället för direkt?

Besvarat: de andra platserna har andra sorters potatis, fynd och hjälpare
hittas på nytt på varje plats, årstiderna går medan berget krymper, och
berget har 2 000 000 potatisar.
