---
name: inkrementell-speldesign
description: Designkunskap för inkrementella spel, idle-spel och fabriksspel, samlad från forskning om liknande spel (Cookie Clicker, PowerWash Simulator, Hydroneer, Satisfactory, Hardspace Shipbreaker, AdVenture Capitalist) och från ett eget spelprojekt. Täcker tempo och siffror, prisökning per köp, vägen från handarbete till manuella och automatiska maskiner, köp en sak i taget, band genom maskinerna med små lager som visar flaskhalsar, mål med belöning, sällsynta fynd, och synliga framsteg mot ett stort slutmål. Använd när du designar eller balanserar ett inkrementellt spel, ett fabriksspel eller ett spel där något ska automatiseras.
---

# Inkrementell speldesign

Kunskapen kommer från forskningscyklerna i ett tidigare eget projekt, ett
inkrementellt spel i förstapersonsvy om en jättehög som ska bort och förädlas
i maskiner. Det mesta fungerade.
Det som inte gjorde det står under **Varning**.

## Tempo

- **Första köpet inom en minut**, den första automatiken inom några minuter.
  Någon återkoppling var 30–90 s och ett större delmål var 10–15 min. De
  tidiga belöningarna ska ändra *vad* man kan göra, inte bara hur snabbt.
- Det ska alltid finnas ett nästa mål som känns nära men betyder något, oavsett
  om man spelat i fem minuter eller tio timmar.
- **Pris och produktion** (Anthony Pecorella, "The Math of Idle Games",
  Kongregate och Game Developer): priset växer exponentiellt,
  `pris = bas · tillväxt^antal`. Tillväxten är 1,07 i AdVenture Capitalist och
  1,10–1,15 hos andra. Produktionen växer linjärt, och **nya nivåer av
  producenter tar över** när de gamla planar ut.
- I ett spel där varje maskin syns och tar plats fungerade **+60 % per ny
  maskin av samma sort** och +3 % per bandbit. Takten bärs då av nya sorters
  maskiner och produkter, inte av fler av samma.
- **Mät tempot med en bot** (skill `spellogik-bot-tester`): när köps varje sak,
  hur lång är den längsta väntan och när är allt köpt? Kör med 0, 0,25 och
  0,5 s paus efter varje handling. Krav i testerna: ingen väntan mellan två
  mål över 15 minuter.
- **Inga framsteg när spelet är stängt** var ett medvetet val. Det gör
  balansen enklare och spelet lugnare.

## Från handen till automatiken

1. **För hand, en sak i taget:** plocka, bär och sälj. Uppgraderingar gör att
   man bär mer (hink 5, säck 10, skottkärra 20), går fortare och får bättre
   pris.
2. **Manuella maskiner:** man står vid maskinen och håller E (tvättbalja,
   skalare med vev). Varje steg gör varan mer värd, ungefär ×2–2,5 per steg:
   1, 3, 7, 16, 40.
3. **Den första automatiken:** en maskin som jobbar själv, och band.
4. **Hela linjer:** skopa, band, tvätt, skalning, förädling och försäljning.
   När linjen går själv är det ett stort ögonblick. Ge den en egen
   uppgradering (Water Jets ×2).
5. **Nya produktkedjor** öppnar nya maskinlinjer, och till sist udda
   uppfinningar.
6. **Stora maskiner** som flyttar mycket åt gången, så att det stora målet
   faktiskt krymper (se Varning).

## Köp och bygge

- **En sak i taget till fullt pris** (användarens krav). Inget "lås upp i
  trädet och bygg billigt". Bygglistan visar bara det man kan köpa nu och
  nästa sak; nästa sort syns först när den förra är köpt. Målet syns, och
  listan blir inte lång.
- Trädet har uppgraderingar för händerna, kläderna och ståndet, och
  förbättringar av maskinerna. En förbättring syns från början men kräver att
  man äger maskinen ("Needs a Wash Tub").
- **Bandet går genom maskinerna.** Det är enklast att förstå och bygga:
  - ett band som slutar vid en maskin matar den;
  - ett band som börjar vid en maskin tar det maskinen gör;
  - ett band som slutar vid ståndet säljer;
  - ett band som möter ett annat lämnar över till det.

  Bandet byggs i bitar om 2 m, en per klick. En ände fäster vid maskiner och
  band i närheten. Tar man bort en bit får man tillbaka vad den kostade.
- **En gripklo som tar från en hög fungerar inte:** högen krymper bort från
  den. Ska något plocka, låt det plocka från en station där saker lämnas.
- **Små lager framför varje maskin:** när kön växer syns det var kedjan är
  för långsam. Ett stopp syns som en kö på bandet.
- **Varje föremål syns hela vägen.** Inget teleporterar: från bandet upp i
  tratten, genom maskinen, ner i backen och ut på nästa band. Användaren
  märkte det direkt när det inte var så.
- Först fyller man bandet själv ur skottkärran (E vid bandet lägger ut allt
  med mellanrum). Sedan tar skopan över.

## Mål (Goals)

- **Ett mål i taget** i ett hörn, med text, mätare och belöning.
  - När det är klart: en grön ruta med "Goal complete!", konfetti och ett
    "ding". Nästa mål glider in. Klaras flera på en gång, köa dem.
  - För köpmål visar mätaren mynten mot priset, och "Press Tab!" när man har
    råd.
- Målen leder genom kedjan: nästa maskin, använd den, sälj det den gör. Då
  går man inte vilse (Hydroneer-spelare ogillar röran).
- Belöningarna ska vara små jämfört med inkomsten just då. Räknemål räknar
  sedan omgången började, så de kan klaras direkt.
- Dela upp det stora målet i delmål ("Clear 1% / 5% of the pile").
  PowerWash Simulator dingar för varje del, och Hardspace: Shipbreaker har en
  mätare i segment. Det sista lilla brukar bli segt.

## Sällsynta fynd (som Cookie Clickers gyllene kakor)

- Det första fyndet kommer tidigast efter 2 minuter, och sedan ett nytt var
  2–5 minut. Det ligger kvar i 80 s.
- Det syns på långt håll: en ljuspelare, glöd, gnistor och glitterljud.
- Belöningar som växer med spelet: "45 sekunders inkomst, minst 10". Då
  betyder det lika mycket sent som tidigt.
- Sorter som fungerade:

  | Sort | Hur ofta | Effekt |
  |---|---|---|
  | guld | 50 % | mynt |
  | tvilling | 20 % | maskinerna dubbelt så snabba i 30 s |
  | tur | 15 % | fler fynd i 90 s |
  | raket | 15 % | spring 60 % fortare i 45 s |

  Visa nedräkningen i HUD:en.
- **Akta kedjor:** turfyndet gav fler turfynd, och boten köpte allt på
  19 minuter. Låt inte en effekt kunna ge sig själv medan den verkar.
- Senare idéer: fynd som blir hjälpare (något som planteras och växer, en
  figur som plockar åt en), och en hylla där man ser vad man hittat.

## Känsla

- Ljud: en plockserie där tonen stiger, ett myntljud som inte tröttar, och ett
  "ding" när något är klart (skill `kodljud`).
- Visa det man bär i själva föremålet (hink, säck, skottkärra) i stället för
  rutor på skärmen. Rutor ovanpå bilden kan bryta inlevelsen i
  förstapersonsspel.
- Mysig stil: varma färger, skyltar av trä, läsbar text före stil.
- Före och efter ska synas: platsen blir renare och grönare när målet närmar
  sig (The Planet Crafter, Terra Nil).
- Prestige: när målet är nått, börja om på en ny plats med en ny miljö och
  välj **en** sak att köpa för prestige. Köpen samlas för alltid.

## Varning: det stora målet måste röra sig

Det tidigare projektet hade en hög med 2 000 000 föremål som mål, och "målet
ska synas". Efter 67 minuter hade boten köpt allt, men bara cirka 5 400 föremål
(0,27 %) var borta. En hög krymper dessutom med kubroten av andelen som är
kvar, så den såg helt orörd ut. Planen var sex timmar till slutmålet, och det
kräver i snitt ungefär 5 500 i minuten.

**Gör så här i stället:**
- Räkna baklänges från slutmålet innan innehållet byggs: hur stort flöde krävs
  i varje fas?
- Skala målet efter flödet, eller lägg in maskiner som växer exponentiellt.
- Låt simuleringen skriva ut hur stor del av målet som är klart över tiden.
- Gör de första delmålen så små att de nås under första timmen (0,1 %, 1 %).

## Källor

- [The Math of Idle Games, del III (Game Developer)](https://gamedeveloper.com/design/the-math-of-idle-games-part-iii), Anthony Pecorella
- [Incremental game (Wikipedia)](https://en.wikipedia.org/wiki/Incremental_game)
- [How to design an idle or incremental game (Bugnet)](https://bugnet.io/blog/how-to-design-an-idle-or-incremental-game)
- [PowerWash Simulator, recension (GameSpot)](https://gamespot.com/reviews/powerwash-simulator-review-filthy-rich/1900-6417923/): dinget för varje del
- [Hardspace: Shipbreaker, guide (TheGamer)](https://www.thegamer.com/hardspace-shipbreaker-mackerel-class-ship-salvaging-guide-walkthrough/): mätaren i segment
- Andra källor som lästes:
  - Cookie Clicker (gyllene kakor);
  - Hydroneer (spelarnas omdömen om kedjor);
  - Game Developer, "An ode to optimization videogames" (mellanspelet blir lätt tjatigt);
  - spelarkommentarer om Idle Tycoon Manufacturing;
  - TV Tropes, "First Person Ghost" (händerna syns i förstapersonsspel);
  - en studie från York University om HUD i förstapersonsspel;
  - beskrivningar av riktiga livsmedelslinjer (skalning med karborundumrullar, kontinuerliga fritöser), som förebild för maskinerna.
