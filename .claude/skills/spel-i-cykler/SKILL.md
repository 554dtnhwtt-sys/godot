---
name: spel-i-cykler
description: Arbetsgång för ett långt spelprojekt (eller annat kreativt projekt) som byggs tillsammans med användaren i många steg. Innehåller projektregel i CLAUDE.md, idéer, designdokument, enkel prototyp och frågerundor. Sedan följer cykler med forskning om liknande spel, utveckling och grafikgranskning, med skärmbilder, test, commit, push och uppdaterad artefakt efter varje steg. Använd när användaren vill göra ett spel, ber om "cykler", "forska och utveckla", "fortsätt tills tokens tar slut", eller startar ett projekt med många vägval.
---

# Spel i cykler

Det här arbetssättet användes för *Potato Mountain*, ett inkrementellt
förstapersonsspel i C++ och raylib med ett 50-tal commits. Användaren tyckte
att själva arbetssättet var ett av de mest lyckade. Spelet i sig blev inte så
bra; se **Lärdomar** längst ner.

Referens: hela projektet finns i git-historiken, i commit `d47e9c660` på grenen
`claude/awesome-mccarthy-ke1yn9`, i mappen `skrothogen/`. Läs en fil med
`git show d47e9c660:skrothogen/docs/DESIGN.md`.

## 1. Projektregeln först

Skapa `<projekt>/CLAUDE.md` innan någon kod skrivs:

```
# Projektregel: <namn>
Den här filen är projektets regel. Längst ner står uppdraget ordagrant.
Ändringarna direkt nedan gäller före uppdraget där de säger emot det.

## Ändringar från användaren (gäller före uppdraget)
- **Speltyp:** ...
- **Tema:** ...
(en punkt per beslut, uppdateras varje gång användaren ändrar något)

---
UPPDRAG
<användarens text, ordagrant>
---
## Praktiska noter för kodbasen
- Vilka mappar som inte får röras, bygg-kommandon, `make test` efter innehållsändringar.
```

Lägg en rot-`CLAUDE.md` som importerar den med `@<projekt>/CLAUDE.md`. Skriv in
användarens rättelser som regler direkt. Exempel från projektet: "köp en sak i
taget till fullt pris", "bandet går genom maskinerna, ingen gripklo", "inga
djur", "mindre gräs", "inga bilar än", "all text i spelet på engelska".

## 2. Dokumenten

Docs skrivs på användarens språk. All text i spelet är på det språk
användaren valt.

| Fil | Innehåll |
|---|---|
| `docs/IDEER.md` | Alla idéer i omgångar. Vad som föreslogs (tabell), vad som valdes och varför. Forskningscyklerna med källor och "Gjort:" och "Nästa:". |
| `docs/DESIGN.md` | Spelidé, spelloop i numrerade steg, tabeller (produkter, maskiner, uppgraderingar, mål). Beslut från frågerundorna, mål för versionen i minuter och öppna frågor. |
| `docs/GRAFIK.md` | Målbild: vad som ser dåligt ut nu, en tabell med förebilder och varför, stil, gratiskällor, en plan i ordning och "Läget nu". |
| `README.md` | Hur man spelar (kontroller i en tabell), hur man bygger för varje plattform, flaggorna för skärmbilder och en översikt över koden. |
| `CREDITS.md` | Varje paket, typsnitt och kodbibliotek med upphov, licens och plats i repot. |

## 3. Frågerundor

- Använd AskUserQuestion med 2–4 alternativ. Lägg det du rekommenderar först
  och märk det "(Recommended)". Ställ frågan före ett stort vägval (speltyp,
  tema, vy, köpmodell, hur stort målet ska vara) och bygg sedan.
- Fråga inte om sådant som har en vanlig standard. Välj den, säg det och kör.
- Ger användaren ett nytt tema: ta fram 10–15 förslag i en tabell med en rad
  per förslag och låt användaren välja. Projektet bytte tema flera gånger;
  ju tidigare valet görs, desto mindre kastas bort.

## 4. Prototyp först, med testläge från början

Bygg den enklaste spelbara versionen, men lägg in från början:

- logik utan grafik, och en bot som spelar (skill `spellogik-bot-tester`);
- ett skärmbildsläge med `--shot`, `--scene` och `--cam` (skill `skarmbilder-granskning`);
- bygget för alla plattformar (skill `raylib-plattformsbygge`).

## 5. Cyklerna

Ber användaren om "cykler" eller att "fortsätta tills tokens tar slut", så
arbeta utan att stanna och fråga. En cykel ser ut så här:

1. **Forska** (1–3 WebSearch, `standard`). Leta upp liknande spel och
   verkliga förebilder, till exempel hur riktiga maskiner fungerar. Skriv i
   `IDEER.md` en tabell med kolumnerna "Spel eller källa | Vad de gör | Vad vi
   tar", med länkar.
2. **Utveckla en sak som syns**: en maskin, en produktkedja, ett system eller
   en modell. Data i tabeller, tester och bot följer med.
3. **Var tredje eller fjärde cykel: grafikgranskning.** Ta 4–8 skärmbilder:
   översikt, nära håll, från där spelaren oftast står, och HUD. Gör ett
   kontaktark och skriv ner de två saker som sticker ut mest. Rätta dem och
   jämför före och efter, gärna med uppmätta färger.
4. **Avsluta**:
   - kör `make test` och bygg Linux och Windows;
   - skriv en cykelanteckning i IDEER.md, uppdatera DESIGN och README;
   - committa och pusha;
   - bygg webben, kontrollera den i Chromium och uppdatera artefakten.
5. Berätta kort för användaren vad som gjordes och vad som kommer härnäst,
   med källänkar.

Säg vad du gör i en kort rad när användaren inte har hört av dig på ett tag.
Bygg långa saker (webbygget, Emscripten-installationen) i bakgrunden och gör
annat under tiden. En stop-hook som kräver commit följs alltid.

## 6. Grafik: en sak i taget och visa

- Bygg **en modell i taget**. Rendera den ensam från 2–4 vinklar och skicka
  bilden (SendUserFile). Gå vidare när den ser bra ut.
- Jämför alltid med skärmbilder före och efter, aldrig ur minnet.
- Visa framsteg med kontaktark. Webben och Windows behöver inte byggas om för
  varje steg om användaren säger att skärmbilder räcker.

## 7. Leverans

- Committa och pusha efter varje steg. Är binärerna i `dist/` spårade, lägg
  till dem med `git add -u`. Lämna inga skrapfiler i repot: skärmbilder och
  testskript ligger i scratchpad, och bara utvalda bilder hamnar i
  `docs/bilder/` som JPG.
- Bygg webbversionen som en enda HTML-fil och lägg upp den som Claude-artefakt
  med `publish_files`. Läs `guide` (ämnet pages) före första gången. Säg
  "uppdaterade artefakten", aldrig "publicerade". Uppdatera den efter varje
  ändring i spelet.
- Avsluta en större etapp med en kort sammanfattning: vad spelet är, vad som
  är testat (med siffror från boten) och vad som återstår.

## 8. Lärdomar

- **Räkna på huvudmålet tidigt.** Målet i Potato Mountain var att berget med
  2 000 000 potatisar skulle krympa. Efter 67 minuter hade boten köpt allt,
  men bara 0,27 % av berget var borta, så målet syntes aldrig. Räkna ut vilket
  flöde som krävs innan innehållet byggs: 2 miljoner på 6 timmar är ungefär
  5 500 i minuten. Låt simuleringen skriva ut hur stor del av målet som är
  klart, inte bara när saker köps.
- **Bestäm speltyp och tema innan grafiken.** Projektet gick från strategi
  till inkrementellt, till skrot och till potatis. Grafik och logik fick göras
  om varje gång.
- **Det användaren gillade:** skärmbilder i varje steg, en modell i taget,
  innehåll i tabeller, botar som testar allt, cykler med forskning och
  tydliga anteckningar.
- **Det användaren rättade:** för mycket på en gång (djur, bilar, mycket
  gräs), föremål som teleporterade mellan maskiner (varje potatis ska synas
  hela vägen), och en gripklo som tog från en hög som tar slut.
- Följ användarens direktiv om vad som är i fokus, till exempel "grafik först,
  spelet behöver inte vara spelklart".

## Relaterade skills

- `raylib-plattformsbygge`: C++ och raylib för Linux, Windows och webben, med artefakt.
- `spellogik-bot-tester`: logik utan grafik, datatabeller, bot, simulering och tester.
- `3d-grafik-raylib`: ljus, skuggor, himmel, mark, instanser, modeller med kod och stora högar.
- `skarmbilder-granskning`: skärmbildsläge, Xvfb, kontaktark, färgmätning och Playwright.
- `kodljud`: ljudeffekter som räknas fram i koden.
- `gratis-speltillgangar`: var gratispaket, typsnitt och ikoner finns, och licenserna.
- `inkrementell-speldesign`: tempo, köpmodell, mål, fynd och vad forskningen sa.
