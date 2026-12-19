# Vägskäl: designdokument

## Spelidé

Ett litet rike omges av **Dimman**, en levande dimma som breder ut sig över
kartan och föder monster ur sina **nästen**. Du är rikets väktare. Från din
borg leder du riket i högst **40 rundor**. Fem **vägar** står öppna: Stål,
Lund, Stjärnor, Guld och Andar. Varje väg har egna enheter, förmågor,
byggnader och händelser, och ett eget sätt att vinna. Du kan fördjupa dig i
en väg eller kombinera flera. Två vägar som båda nått nivå 2 låser upp en
hybrid.

En omgång tar 20–40 minuter. Kartan slumpas fram från ett seed.

## Spelloop (en runda)

1. **Rundans början:** du får inkomst av guld, mana, insikt och (med Andar)
   själar. Nedkylningar räknas ner. Ibland kommer en **händelse** med två
   eller tre val.
2. **Din tur:** gör följande i valfri ordning, så länge resurserna räcker.
   - Flytta enheter och anfall. Varje enhet kan flytta och sedan anfalla en
     gång.
   - Rekrytera enheter vid borgen.
   - Bygg byggnader (i riket) eller utposter (på kartan, de utökar ditt
     territorium).
   - Använd förmågor (kostar mana, guld eller själar och har nedkylning).
   - Lås upp nästa nivå i en väg med **insikt**.
3. **Avsluta rundan:** dina enheter på dimrutor renar dem (och tar 1 skada).
   Dimman sprider sig. Monster rör sig och anfaller, och nästena föder nya.
4. Seger eller förlust kontrolleras.

**Förlust:** borgen faller (0 HP), eller den långa natten kommer efter runda
40 utan att du har vunnit.

## Kartan

- En sexhörningskarta på 14 × 10 rutor med terrängen slätt, skog, kulle,
  berg (ofarbart), sjö (ofarbar) och ruiner.
- Ditt **territorium** är rutorna inom 2 steg från borgen och inom 1 steg från
  varje utpost. Territorierutor utan dimma ger inkomst: slätt 1 guld, skog
  1 guld, kulle 1 guld och ruin 1 insikt.
- Skog och kulle kostar 2 förflyttningspoäng och ger försvararen −1 skada.
- Ruiner kan utforskas en gång och ger en skatt, eller ett bakhåll.
- **Dimman** startar runt 3 nästen. Dimrutor ger ingen inkomst och skadar dina
  vanliga enheter med 1 per runda.

## Resurser

| Resurs | Används till | Källa |
|---|---|---|
| Guld | Rekrytering, byggnader, underhåll | Borgen, territoriet, byggnader |
| Mana (max 20+) | Förmågor, magiska enheter | Borgen, helgedom, vägar |
| Insikt | Vägarnas nivåer | Borgen, bibliotek, ruiner |
| Själar | Andarnas enheter och förmågor | Döda fiender, dimma (Andar) |

## Vägarna

Varje väg har 5 nivåer. Nivå *n* kostar `bas[n] + breddskatt`, där
`bas = 2, 3, 4, 6, 8` (23 insikt för en hel väg). **Breddskatt:** varje
öppnad väg utöver den första gör *alla* noder 1 insikt dyrare. Med normal
insiktstakt räcker det till en hel väg och en eller två grunda, eller till
tre vägar på nivå 3. Det räcker aldrig till allt.

### ⚔ Stålets väg: Erövring
| Nivå | Låser upp |
|---|---|
| 1 Drillade led | Enheten **Sköldbärare**. Alla enheter får +2 HP. |
| 2 Smedjan | Byggnaden **Smedja** (+1 anfall). Förmågan **Krigsrop** (+2 anfall i 2 rundor). |
| 3 Riddarskap | Enheten **Riddare** (stormanfall: +2 skada efter minst 2 steg). Veteraner: +1 anfall efter 2 dödade. |
| 4 Belägring | Enheten **Blida** (räckvidd 3, dubbel skada mot nästen). Förmågan **Stormanfall** (+2 steg för alla). |
| 5 Krigsherren | **Seger: krossa alla nästen.** Utan Stål växer krossade nästen upp igen. Enheten **Järnkoloss**. |

### 🌳 Lundens väg: Livets träd
| Nivå | Låser upp |
|---|---|
| 1 Lundens vänner | Enheten **Varg** (snabb). Skog i territoriet ger +1 mana per 2 skogar. |
| 2 Druidcirkeln | Byggnaden **Druidlund** (+1 mana, läker enheter i territoriet). Förmågan **Rena** (rensar dimma i en radie). |
| 3 Trädväktare | Enheten **Trädväktare** (tålig, läker sig). Rotfäste: dimma kan inte sprida sig in i skog i ditt territorium. |
| 4 Vildmarkens vrede | Förmågan **Rotsnår** (fiender i radie 1 fastnar och tar skada). Förmågan **Läkande regn**. |
| 5 Världsträdet | Förmågan **Plantera Världsträdet** på en skog. Trädet växer varje runda, snabbare med fler skogar. **Seger vid tillväxt 12.** Monster jagar trädet. |

### ✦ Stjärnornas väg: Stjärnportalen
| Nivå | Låser upp |
|---|---|
| 1 Lärlingar | Enheten **Lärling** (räckvidd 2). +1 mana per runda, +5 max mana. |
| 2 Magitornet | Byggnaden **Magitorn** (+2 mana, +1 insikt). Förmågan **Blixt** (6 skada). |
| 3 Elementarer | Enheten **Eldväsen** (bränner grannar). Alla förmågor kostar 1 mana mindre. |
| 4 Kosmisk kraft | Förmågan **Stjärnfall** (skada i en radie). Förmågan **Förflyttning** (teleport). |
| 5 Stjärnportalen | Byggnaden **Stjärnportal**, som låser upp förmågan **Kanalisera**. **Seger efter 6 kanaliseringar.** Varje kanalisering lockar fram en dimvåg. |

### 🪙 Guldets väg: Solkontraktet
| Nivå | Låser upp |
|---|---|
| 1 Köpmansgillet | Enheten **Legoknekt**. +2 guld per runda, +1 guld per utpost. |
| 2 Marknaden | Byggnaden **Marknad** (+3 guld). Förmågan **Muta** (köp över ett monster till din sida). |
| 3 Karavaner | Enheten **Lönnmördare** (slår först, ingen motattack). Ränta: +1 guld per 25 sparat guld (max +6). |
| 4 Guldflottan | Byggnaden **Bank** (räntetak +6). Förmågan **Legoarmé** (två legoknektar direkt). |
| 5 Solkontraktet | Byggnaden **Solkontraktet** (300 guld). **Seger när det köps:** solflottan bränner bort Dimman. |

### 👻 Andarnas väg: Dimkronan
| Nivå | Låser upp |
|---|---|
| 1 Viskningar | Enheten **Gast** (flyger, tål dimma, suger liv). Själar: +1 per dödad fiende, +1 per 6 dimrutor och runda. |
| 2 Benmakaren | Byggnaden **Benkrypta** (+1 själ). Förmågan **Återuppväck** (skapar en benkrigare). |
| 3 Dimmans röst | Enheten **Dimbunden** (tämjt troll). Dimfrid: monster anfaller inte andeväsen. Dimrutor i territoriet ger mana. |
| 4 Mörkrets herre | Förmågan **Kalla dimman** (sprider dimma). Förmågan **Själsdränering** (skada och läkning). |
| 5 Dimkronan | **Seger när Dimman täcker 55 % av landet:** du blir dess härskare. Enheten **Dimfurste**. |

### ⛓ Förbundet (seger genom bredd)
Har du tre vägar på minst nivå 3 kan du bygga **Förbundsstenen**. Den kostar
mycket guld, mana och insikt och ger seger direkt. Det är vägen för den som
breddar sig.

## Hybrider (kombinationer)

När två vägar båda når nivå 2 låser de upp en **hybridenhet** och en
**hybridförmåga**. Det finns 10 par:

| Par | Enhet | Förmåga |
|---|---|---|
| Stål + Lund | Björnkrigare (läker sig) | Taggpansar (anfallare tar skada) |
| Stål + Stjärnor | Runriddare (+3 mot monster) | Glödande klingor (+3 anfall, ignorerar rustning) |
| Stål + Guld | Kondottiär (grannar +1 anfall) | Krigsbyte (guld per dödad fiende) |
| Stål + Andar | Dödsriddare (suger liv, tål dimma) | Blodsed (blod för styrka) |
| Lund + Stjärnor | Stjärnhjort (läker grannar) | Norrsken (läker allt, ger mana) |
| Lund + Guld | Örtkrämare (guld och läkning) | Skördefest (guld per skog och slätt) |
| Lund + Andar | Svampjätte (tål dimma, läker sig) | Sporregn (skadar monster i dimma) |
| Stjärnor + Guld | Alkemist (ger guld varje runda) | Transmutation (mana blir guld) |
| Stjärnor + Andar | Själsvävare (räckvidd 3, skördar själar) | Tomrumsrift (förvisar svaga monster) |
| Guld + Andar | Själsmånglare (guld per död i närheten) | Själshandel (själar blir guld) |

Hybriderna visas i krönikan när de har upptäckts. Det blir en samling att
fylla mellan omgångarna.

## Händelser

Ungefär var tredje runda kommer en händelse med 2–3 val, till exempel
flyktingar, en vandrande köpman eller en dimstorm. Varje väg har egna
händelser som bara kan dyka upp när vägen är öppnad, till exempel en
smedmästare för Stål, älvor för Lund, en komet för Stjärnor, en kunglig bank
för Guld och de dödas röster för Andar. Händelserna ligger i en datatabell
med villkor (lägsta runda, vägnivå) och effekter.

## Monster

- **Dimvarg** är snabb och svag.
- **Skuggkrypare** anfaller på avstånd.
- **Dimtroll** är tåligt och har rustning.
- **Vålnad** flyger.
- **Dimjätte** är en boss från runda 24.

Nästena föder monster allt oftare. Var tionde runda kommer en **dimvåg**.
Monster ligger på lur i dimman tills något kommer nära eller runda 8 har
passerat. Därefter jagar de dina enheter, utposter, borgen och Världsträdet.

## Strid (enkel och förutsägbar)

`skada = anfall + bonusar − rustning`, minst 1. Försvarare i skog eller på
kulle tar 1 mindre. En närstridsförsvarare som överlever slår tillbaka med
halva sitt anfall. Avståndsanfall får ingen motattack om försvararen inte når
tillbaka. All strid är deterministisk så att man kan planera. Slumpen finns
bara i kartan, händelser, ruiner och Dimmans spridning.

## Mellan omgångarna (sparas)

- **Arv:** poäng efter varje omgång (rundor, nivåer, dödade fiender, seger,
  svårighetsgrad).
- **Förfädernas gåvor:** permanenta uppgraderingar som köps för arv, till
  exempel startguld, startinsikt, starkare murar, en manakälla, veteraner och
  en vägfinnare.
- **Dimmans styrka 0–5:** varje seger låser upp nästa svårighetsgrad.
- **Krönikan:** segrar per väg, upptäckta hybrider och bästa poäng.
- **Ursprung:** vid start väljer du en gratis nivå 1 i en väg, eller
  *Vandraren*, som får +3 insikt.

## Skärmar (tillståndsmaskin)

Titel → Val (ursprung, svårighetsgrad, seed) → Spel ⇄ popuper (händelse,
vägar, hjälp, meny, ny hybrid) → Slutskärm (seger eller förlust med
statistik och arv) → Titel. Från titeln når du också Krönikan med gåvorna
och Hjälp.

## Teknisk struktur

- `src/core/` innehåller ren spellogik utan raylib: karta, regler, monster-AI,
  innehållstabeller, meta-sparning, botar och slumpgenerator med seed.
- `src/app/` innehåller raylib: rendering, UI, skärmar och inbäddade
  tillgångar.
- `tools/sim.cpp` kör botar utan grafik över hundratals seeds per strategi
  (varje väg, varje par och bredd) och skriver ut vinstandelar.
- `tests/` innehåller validering av innehållstabeller, determinism och en
  slumpbot som letar krascher (körs med ASan och UBSan).
