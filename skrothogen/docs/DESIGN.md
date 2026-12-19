# Skrothögen: designdokument

## Spelidé

Ett mysigt inkrementellt spel i **3D med förstapersonsvy**. Du står på en
bakgård bredvid en **gigantisk skrothög** som syns hela tiden. Målet är att få
den att försvinna. I början plockar du en sak i taget med händerna, bär den
till en ugn, smälter den och säljer metallen. För pengarna köper du
uppgraderingar och **maskiner som du placerar själv**: gripklor, band, ugnar,
verkstäder och lastkajer. Till slut sköter maskinerna allt medan du går runt
och bygger ut. Högen krymper synligt, och marken runt den blir **grönare och
renare**: gräs växer, blommor slår ut och fåglar kommer tillbaka.

## Beslut från frågerundorna

| Del | Beslut |
|---|---|
| Speltyp | Inkrementellt: först handarbete, sedan uppgraderingar och automatik. |
| Mål | En skrothög som syns och krymper. Slutmål per plats, sedan nystart med bonus. |
| Tempo | Aktivt först, sedan idle medan spelet är öppet. **Ingen** framsteg när spelet är stängt. |
| Längd | Ungefär **6 timmar** till första slutmålet. Nystarter går snabbare. |
| Uppgraderingar | Ett träd **utan val**: till slut kan man köpa allt. |
| Steg | I början plocka, smälta och sälja. Senare maskiner som tillverkar saker av materialet, och de säljs för mer. |
| Flöde | Maskiner kopplas med **band med små lager emellan**, så att flaskhalsar syns. |
| Bygga | **Fritt från start:** man placerar varje maskin och bandbit själv på marken. |
| Fynd | Sällsynta fynd i högen kan lagas och blir **hjälpare** som jobbar åt en. |
| Nystart | **Ny plats.** Vid nystart väljer man en sak att köpa för prestige (till exempel en maskin). Köpen samlas för alltid. |
| Spelaren | Man styr sin egen gubbe hela tiden i **förstapersonsvy** (WASD och mus). |
| Grafik | **3D-modeller från Kenney (CC0)**, med kodritat där något saknas. |
| Spelare | Bara ensam. |
| Plattform | **Webben först** med autosparning i webbläsaren. Windows- och Linux-versioner byggs också. |
| Känsla | Mysig och lite rolig, och samtidigt en miljöhjälte: världen blir renare. |

## Spelloop

1. **Plocka:** gå fram till högen och plocka en sak (E). Man bär en sak i
   taget, och den syns i händerna.
2. **Förädla:** lägg saken i ugnen. Efter en stund kommer en tacka ut.
3. **Sälj:** lägg tackan i säljlådan och få pengar.
4. **Köp:** öppna trädet (Tab) och köp uppgraderingar, eller bygg maskiner
   (B) och placera dem på marken.
5. **Automatisera:** en gripklo lyfter skrot från högen till ett band, bandet
   för det till ugnen och ugnen lägger tackor på nästa band mot lastkajen.
   Varje steg har ett litet lager framför sig. När lagret växer syns det var
   kedjan är för långsam.
6. **Förfina:** nya maskiner gör tackor till spik, verktyg, cyklar och
   robotar som säljs för mer. Kedjan växer från 3 till 5 steg och mer.
7. **Högen krymper** och platsen blir grönare. När högen är borta är platsen
   klar.

## Uppgraderingsträdet (utan val)

Ett träd där varje nod låser upp nästa. Det finns inga val, bara en ordning.
Exempel:

- **Händer:** arbetshandskar (bär 2), skottkärra (bär 5) och snabba skor.
- **Ugn:** större ugn, snabbare smältning och flera ugnar.
- **Automatik:** band, gripklo, magnet, sorterare och lastkaj.
- **Tillverkning:** spikpress, verktygsbänk, cykelverkstad och robotfabrik.
- **Högen:** grävskopa och skrotkran, som tar flera saker åt gången.

## Material och produkter

| Steg | Exempel |
|---|---|
| Skrot | Burkar, rör, cykeldelar, trasiga leksaker, gamla spisar |
| Material | Järntacka, aluminiumtacka, kopparstav |
| Produkter | Spik → verktyg → cyklar → robotar (högre pris för varje steg) |

## Hjälpare (fynd)

Ibland glittrar något i högen. Plockar man upp det och lagar det vid
arbetsbänken blir det en hjälpare. Den gamla robotdammsugaren plockar
småskrot, robothunden Bult bär saker mellan stationer och kråkan Kaja hittar
fler fynd.

## Platser (nystart)

1. **Bakgården**, den första platsen (cirka 6 timmar första gången).
2. **Stadens soptipp**, större hög och nya material.
3. **Havet**, en flytande sophög där man bygger på flottar.
4. **Rymdskrot**, skrot i omloppsbana.

När en plats är klar väljer man **en sak att köpa för prestige**, till exempel
en maskin man alltid startar med. Allt man köper samlas och följer med i alla
framtida omgångar.

## Kontroller

| Tangent | Gör |
|---|---|
| WASD + mus | Gå och titta |
| E | Plocka upp eller lägga i |
| Vänsterklick | Använda, placera |
| B | Byggläge (välj maskin, R roterar, högerklick avbryter) |
| Tab | Uppgraderingsträdet |
| Esc | Meny och paus |

## Teknik

- **Logiken** (`src/core/`, utan raylib): högen, saker, band, lager,
  maskiner, ekonomi, träd, hjälpare och nystart. Världen är ett rutnät på
  marken där maskiner och band placeras med riktning. Allt körs med fasta
  tidssteg och seedad slump, så att det kan simuleras utan grafik.
- **Appen** (`src/app/`, raylib i 3D): förstapersonskamera, rendering av
  Kenney-modeller, byggläge, gränssnitt och sparning.
- **Tester:** en bot spelar hela platsen utan grafik för att mäta tiden till
  målet (mål: cirka 6 timmar första gången) och hitta krascher. Testerna körs
  med ASan och UBSan.

## Prototyp (byggd)

Användaren bad om en prototyp **utan automatik**. Den finns nu:

- Bakgården (24 × 24 m) i förstapersonsvy med en hög på 240 saker som krymper
  utifrån och in.
- Allt för hand: plocka (E), bära (syns i handen och i rutorna längst ner),
  ugn med timer och hylla för tackor (högst 6), säljlåda.
- Uppgraderingsträdet (Tab) utan val: Bära, Gå, Ugn och Sälja. Kolumnen
  Automatik syns men är märkt "Snart".
- Byggläge (B): köp och placera fler ugnar och säljlådor fritt, flytta och vrid
  dem.
- Marken grönskar, blommor dyker upp och himlen klarnar när högen krymper.
- Titelskärm, hjälp, paus, vinstskärm med konfetti, autosparning.
- Med mänsklig takt tar det ungefär 9–14 minuter att tömma högen
  (simulerat med botar som pausar 0,5–1 s efter varje handling).

Nästa steg: gripklo, band med små lager och verkstad, sedan hjälpare och nästa
plats med prestige.

## Öppna frågor (ställs under utvecklingen)

1. **Vid målet:** inget avslöjande och ingen statistikskärm. Förslaget är att
   platsen blir en grön park med en liten fest, och att man sedan väljer sitt
   prestige-köp.
2. Följer hjälparna med mellan omgångarna, eller hittar man dem på nytt varje
   gång?
3. Hur många saker ska högen på varje plats ha?
4. Ska det finnas ljud och musik?
5. Vilka Kenney-paket passar bäst? Kandidater är Conveyor Kit, Nature Kit,
   Mini Characters och Survival Kit.
