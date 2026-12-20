---
name: spellogik-bot-tester
description: Hur spellogiken skiljs helt från grafiken och testas utan fönster. Innehållet ligger i datatabeller med validering, slumpen kommer från en generator med seed och kärnan skickar händelser till grafiken. Sparningen är text med version, och invarianter kontrolleras. En bot spelar spelet, en simulering mäter tempot och testerna körs med ASan/UBSan, med determinism, sparning fram och tillbaka, fuzzning med hundratals seeds och tempokrav på målen. Använd när du bygger logik för ett spel eller en simulering, skriver en bot eller datorspelare, balanserar tempo eller felsöker en bot som fastnar.
---

# Spellogik, bot och tester

Referens: Potato Mountain, `git show d47e9c660:skrothogen/src/core/game.h`
(och `game.cpp`, `content.h`, `content.cpp`, `bot.h`, `bot.cpp`,
`tests/test_main.cpp`, `tools/sim.cpp`). Mallar finns i `filer/`:

| Fil | Vad den är |
|---|---|
| `rng.h` | splitmix64 med `range`, `below`, `unit` och `chance` |
| `tester_exempel.cpp` | CHECK-makrot, determinism, sparning, tempo för målen och fuzzning |
| `sim.cpp` | simuleringen som skriver ut när varje sak köps |

## Uppdelningen

```
src/core/   logiken: får ALDRIG inkludera raylib. Byggs ensam för test och sim.
  content.h/.cpp  datatabeller + validateContent()
  game.h/.cpp     Game-struct, update(g, dt), handlingar, frågor, save/load, invarianter
  bot.h/.cpp      Bot::step(g, dt) och runBot(seed, cfg, ...)
  rng.h           slump med seed
src/app/    grafik, ljud och input (raylib). Läser Game, anropar handlingar, ritar händelser.
tests/      tester för core med -fsanitize=address,undefined
tools/sim.cpp  botar som spelar och skriver ut tempot
```

- **Game** är vanlig data: position, inventarium, pengar, köpt, stationer
  och statistik. All logik ligger i fria funktioner, som `update(g, dt)`,
  `pick(g)`, `buy(g, i)`, `buildStation(...)`, `interact(g, target)` och
  `prompt(g, target)`. Grafiken kan också fråga efter text, som `"Press E to pick"`.
- **Händelser:** kärnan lägger `GameEvent{msg, a, station, belt, item, pos, text}`
  i `g.events`. Grafiken läser dem varje bild och visar flygande mynt, ljud
  och notiser, och tömmer sedan listan. Kärnan behöver då inte veta något om
  grafiken.
- **Tillståndsmaskin för skärmarna** ligger i appen:
  `enum class Screen { Title, Help, Playing, Tree, Pause, Win }`, med en
  update- och en draw-funktion per skärm.

## Datatabeller

- Lägg allt innehåll i vektorer av structar i `content.cpp`: saker, maskiner,
  uppgraderingar, bygglistan, mål, fynd, platser och tips. Använd sträng-id:n
  (`"wash_tub"`), och låt `content()` slå upp dem en gång och fylla i index
  (`inputIdx`, `reqIdx`).
- Effekter är data: `enum class UpFx { Carry, PickSpeed, MachineSpeed, ... }`
  med `a` och `ref`. Mål är data: `GoalKind { Pick, Sell, SellItem, Earn, Own, Build, Make, ... }`
  med `target` och `reward`.
- `validateContent()` letar efter dubbletter, tomma id:n, id:n som inte finns,
  värden ≤ 0 och modeller som saknas. Kör den vid start (skriv ut felen) och
  i första testet.
- Efter varje ändring i innehållet: kör `make test`.

## Slump och determinism

- All slump kommer från `Rng` i `Game`, med en seed. Samma seed och samma
  handlingar ska ge exakt samma omgång. Det gör buggar reproducerbara och
  testet `testDeterminism` möjligt.
- Grafiken får använda sin egen slump. För saker som ska se likadana ut varje
  gång, som en potatis position i berget, räkna fram värdet med en hash av
  rutan och ett frö, i stället för att spara det.

## Sparning

- Spara som text, rad för rad: `"potatomountain 3\nseed 1\nmoney 132 0.4\nstation wash_tub 1.2 3.4 0 ...\n"`.
  Den första raden har ett versionsnummer, och sakerna sparas med sina id:n,
  inte index. Då går gamla sparningar att läsa (testa det med en sparning av
  version 1 som ligger inkopierad i testet).
- `loadGame` avvisar skräp och returnerar ett fel. Testa att
  `saveGame(load(saveGame(g))) == saveGame(g)`. Skiljer det, skriv ut den
  första raden som skiljer.
- `checkInvariants(g)` returnerar en lista med fel: inget negativt, inga
  index utanför, band som håller avstånd mellan sakerna, antal som stämmer.
  Kör den i testerna och i fuzzningen.

## Boten

- `Bot::step(g, dt)` gör det en spelare gör, via samma handlingar:
  1. `chooseTask` väljer ett mål: plocka, lägga i en maskin, ta ut, sälja,
     hämta ett fynd.
  2. `walkTo` går dit med `movePlayer`.
  3. `interact` utförs.
  4. Då och då ser `manage` över köpen enligt en `BUY_ORDER`-lista (`"bucket", "+wash_tub", ...`,
     där `+id` betyder köp och ställ ut) och bygger linjer med en egen
     `buildStep` per maskin.
- `BotConfig{reactionTime}` lägger in en paus efter varje handling. Med 0,
  0,25 och 0,5 s ser man spannet mellan en perfekt spelare och en mer mänsklig.
- `runBot(seed, cfg, maxTid, dt, ...)` returnerar `BotResult`: när allt var
  köpt, en köplogg, en mållogg, statistik och fel i invarianterna.
- **När boten fastnar:**
  1. Skriv ett litet spårprogram som kör boten och skriver ut position,
     vad den bär och vart den vill var 20:e steg.
  2. Upptäck att den står still länge, och skriv då ut alla stationer.
  3. Vanliga orsaker:
     - Den går rakt in i ett hinder. Lös det med pathfinding i ett rutnät,
       eller håll en sidoriktning när vägen är blockerad.
     - Maskiner har ställts så att vägen stängs. Ställ dem bredvid stigen med
       plats att gå.
     - Pengarna tar slut. Låt den sälja när den inte kommer vidare.
     - Den väljer fel uppgift. Låt den välja den mest värdefulla uppgiften.

## Simuleringen (`tools/sim.cpp`, `make sim`)

Simuleringen skriver ut varje köp med pris, tidpunkt och tiden sedan förra
köpet, till exempel `Wash Tub 50 mynt 2:07 (+1:15)`. Där syns var spelet står
still: en lucka på 15 minuter är en vägg. Den har flaggorna `--reaction S`,
`--nobuy`, `--pile N` (ett litet mål, för att se att spelet går att vinna) och
`--minutes M`. `make balance` kör flera varianter.

**Skriv också ut hur stor del av huvudmålet som är klart.** Det glömdes i
Potato Mountain, och spelets mål syntes aldrig (skill `spel-i-cykler`,
Lärdomar).

## Testerna (`make test`)

Kompilera med `g++ -std=c++17 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined`.

Använd ett eget `CHECK(cond, msg)` som räknar fel och fortsätter. `main`
returnerar 1 om något testfall misslyckades. Testfall som var med:

1. innehållet är giltigt;
2. determinism: samma seed ger samma `BotResult`;
3. grundloopen: plocka, sälj och få pengar; kan inte nå berget från start;
4. maskiner, uppgraderingar och byggregler (kollisioner, pris som växer per köp);
5. band och automatik: saker går hela vägen genom maskinerna, och invarianterna håller;
6. sparning och laddning fram och tillbaka, en gammal version och skräp som avvisas;
7. boten köper hela trädet inom en tidsgräns, och tiden skrivs ut med 0, 0,25 och 0,5 s paus;
8. målen klaras i ordning, och den **längsta väntan mellan två mål är under
   15 minuter** (skriv ut vilket mål som tog längst tid);
9. fynd dyker upp, kan tas och ger rätt effekt;
10. ett litet berg går att tömma helt;
11. **fuzzning:** 300 seeds × 1 500 slumpade handlingar (köp, bygg, flytta,
    ta bort, gå, plocka, lägga på band). Efter varje seed kontrolleras
    invarianterna och sparningen fram och tillbaka.

Sanitizers och fuzzningen hittade flera fel: index efter borttagning, band
som pekade på stationer som inte fanns, och positioner som avrundades olika
vid sparning (lös det med lite marginal vid laddning).

## Tumregler

- Bygg och testa kärnan först, koppla på grafiken sedan. Kompileras appen
  inte efter en ändring i kärnan, lista felen fil för fil.
- Pengar i `int64_t`. Spara bråkdelar av mynt mellan försäljningar (`moneyFrac`).
- Fyll ut kolumner efter antal tecken, inte byte (UTF-8), när du skriver
  tabeller i terminalen.
