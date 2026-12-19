# Grafik: mål och plan

Användaren tyckte att prototypen såg dålig ut och bad om fokus på grafiken:
fler gratispaket, förebilder från liknande spel, och att börja med en miljö av
hög kvalitet. Det här dokumentet är målbilden. Den gäller före äldre text om
grafik i `DESIGN.md`.

**Nytt tema:** spelet heter nu *Potato Mountain*. Högen blir ett berg av
potatis och bondgården står i bakgrunden. Miljön, ljuset och renderaren
behålls. Det som hörde till skrot (smogg, oljefläckar, rost och skrotdekor på
högen) byts ut när potatisberget byggs.

## Vad som ser dåligt ut nu

- Marken är platt och brun, utan detaljer. Den ser ut som en enfärgad matta.
- Ljuset är platt. Det finns inga skuggor, bara mörka fläckar under sakerna.
- Himlen är en beige dimma utan sol, moln eller horisont.
- Bakom staketet finns nästan ingenting: några koner som träd och en tom ängsplatta.
- Huset, träden och blommorna är enkla former ritade med kod och ser billiga ut.
- Röken är stora grå klot.
- Grönskan är bara en färg på marken. Inget gräs växer och inget rör sig.

## Förebilder

| Spel | Varför det är en förebild |
|---|---|
| The Planet Crafter | Förstapersonsvy. En död plats blir grön steg för steg, och förändringen syns i hela världen: himlen, vattnet och växterna. Precis vår känsla. |
| Terra Nil | En ödemark återställs till frodig natur. Skillnaden mellan före och efter är målet i sig. |
| PowerWash Simulator | Förstapersonsvy och tillfredsställande städning. Rent, klart ljus gör att framstegen syns. |
| Softscape, Tidy Botanical | Nya mysiga spel där man städar upp en skräpig tomt och gör den till en trädgård. Samma tema som vi. |
| Lonely Mountains: Downhill, A Short Hike | Bevis på att låg polygonmängd kan se väldigt fint ut när ljus, skuggor, dimma och färger är genomtänkta. |
| Satisfactory | Förebild för senare: maskiner och band i förstapersonsvy. |

### Vad förebilderna gör som vi inte gör

1. **Ljus:** en tydlig sol med mjuka skuggor. Solljuset är varmt och skuggan
   sval. Himlen lyser upp skuggsidan. Dis i fjärran ger djup.
2. **Växtlighet som lever:** tätt gräs, blommor och buskar som vajar i vinden.
3. **Inga platta ytor:** marken böljar och har variation i färg och struktur.
4. **Lager i bilden:** förgrund, mellanplan och bakgrund med kullar, skog och
   himmel med moln.
5. **En sammanhållen färgpalett,** mättad men harmonisk, med en färgsättning
   över hela bilden.
6. **Små tecken på liv:** fåglar, fjärilar, löv och dammkorn i solljuset.
7. **Före och efter syns överallt:** smogg, brunt och dött blir klart, grönt
   och levande.

## Stil

Stiliserat och mysigt, inte realistiskt. Skälen:

- De gratismodeller av hög kvalitet som finns (Kenney, Quaternius, KayKit) är
  stiliserade. Skrot och maskiner är redan Kenney.
- Realistiska texturer (Poly Haven, ambientCG) skulle krocka med modellerna,
  och det finns nästan inga realistiska gratismodeller av skrot.
- Stiliserat är lättare för webbläsaren och åldras bättre.

Kvaliteten ska komma från ljuset, växtligheten och miljöns djup, inte från
fler polygoner.

## Gratiskällor

| Källa | Licens | Innehåll som passar | Hur vi når den |
|---|---|---|---|
| Quaternius, Stylized Nature MegaKit | CC0 | Omkring 110 modeller: 40 träd, 35 växter och blommor, 27 stenar, gräs och buskar, med texturer. Glb finns. | OpenGameArt eller quaternius.com. Kräver att nätverket tillåter sajten. |
| Kenney, Nature Kit och Survival Kit | CC0 | Träd, stenar, staket, stockar, tält, verktyg | kenney.nl eller OpenGameArt |
| Kenney, Factory Kit | CC0 | Maskiner och skrot. Används redan. | Finns i repot |
| KayKit (Kay Lousberg) | CC0 | Stad, möbler och rekvisita. Passar senare platser. | GitHub |
| Poly Haven, ambientCG | CC0 | Realistiska himlar och texturer | Används inte, eftersom stilen är stiliserad |
| Kod | Vår egen | Himmel, moln, mark, gräs, vind, dimma, skuggor, partiklar | Skrivs i `src/app/` |

## Plan för miljön

Ordningen är vald så att varje steg syns tydligt för sig.

1. **Ljus och skuggor:** solskuggor med skuggkarta och mjuka kanter.
   Halvsfäriskt omgivningsljus från himmel och mark. Varmt solljus och sval
   skugga. Kantljus som skiljer föremål från bakgrunden. Tonmappning och
   färgsättning i alla shaders.
2. **Himmel:** en shader med färgövergång från zenit till horisont, en sol med
   gloria och moln som rör sig sakta. Smoggig och gulbrun i början, klarblå
   när gården är ren.
3. **Terräng:** en större värld där marken böljar i kullar utanför gården och
   är nästan plan inne på gården. Marken får brus i färg och struktur, stigar
   och fläckar av jord, grus och gräs.
4. **Gräs:** tusentals grässtrån och tuvor som vajar i vinden och växer fram
   där gården blir ren. Allt ritas i några få anrop, och vinden räknas ut i
   shadern.
5. **Växter och träd:** modeller från Quaternius eller Kenney i lager:
   skogsbryn, buskar längs staketet, blommor på ängen och kullar i fjärran.
6. **Detaljer och liv:** bättre rök, dammkorn i solen, fjärilar och fåglar,
   och löv som blåser förbi.
7. **Huset och staketet:** bättre modeller eller noggrannare kod med
   detaljer.

### Läget nu

Gjort: steg 1–5 och 7, och en del av steg 6.

- Solskuggor (skuggkarta 2048², mjuka kanter), halvsfäriskt ljus, kantljus,
  dimma och tonmappning i alla shaders.
- Himmel med sol, gloria och moln. Smoggig i början och klarblå mot slutet.
- Kullar och berg runt gården, en stig från grinden till huset, jord med
  oljefläckar och grus som blir gräs.
- Gräs, klöver och blommor som växer fram på gården, en äng med högt gräs
  utanför, skog i två lager, buskar, ormbunkar, svamp och stenar.
- Ett korsvirkeshus med tak, fönsterluckor, dörr, skorsten och klängväxter,
  och ett trästaket med grind (Quaternius). Tunnor, lådor, vagn, hyvelbänk och
  plåtar runt huset (Kenney och Quaternius).
- Mjuk rök från ugnarna, damm när man bygger, fjärilar över det gröna och
  fåglar högt uppe när luften är ren.
- Maskinerna har fått varm stålplåt i stället för blålila.
- Potatisberget (`src/app/pile.cpp`): för ögat är varje potatis ritad.
  Berget är sex lass som tippats ovanpå varandra och flyter ihop, så det får
  flera toppar och axlar i stället för att vara en jämn kon. Det delas i
  rutor på 8 cm med en potatis per ruta och lager. Potatisarna är 25 %
  större än livs levande, så att de syns som potatisar på avstånd. Varje
  potatis räknas fram ur rutan, lagret och ett frö, så bara antalet plockade
  potatisar per ruta sparas. Potatisarna ligger på varandra: varje potatis
  faller rakt ner tills den når en potatis i lagret under (i sin ruta eller
  hos grannarna), så ingen svävar. De tre översta lagren räknas så, och de
  djupare ligger efter ytan. Plockar man en potatis faller de som låg på den
  ner en bit. Är det brant nog rullar potatisen ovanför ner i hålet, och
  hålet flyttar uppåt så länge det är brant (uppför räcker ett lager, åt
  sidan behövs två). Den översta potatisen i raset rullar hela vägen ner,
  ovanpå de andra och med några studsar, ofta 30–90 cm. Det översta lagret ritas ut till 42 m, lagret under till 7 m och
  ett tredje lager till 4 m, i bitar om 16 × 16 rutor med instansiering
  (tre detaljnivåer). Mellan potatisarna syns ytan längre in i berget, som
  är mörkare. Potatisarna har olika nyanser: gyllenbruna, rödaktiga, gula
  och jordiga. Ljuset studsar varmt mellan dem, så skuggsidan blir inte
  svart. Bitar som är bakom kameran eller på andra sidan berget ritas inte.
  Längre bort än 32–42 m krymper potatisarna in i ytan, och där tar en
  kodritad textur med höjdkarta över. De som ligger djupare är mörkare. Runt
  foten ligger 900 lösa potatisar.

Kvar: dammkorn i solljuset, löv som blåser förbi, egna modeller för maskinerna
och en kvalitetsinställning för svaga datorer (scenen har 1,7–2,3 miljoner
trianglar).

## Teknik

- Webben byggs med WebGL 2 (OpenGL ES 3), som stöder djuptexturer och
  instansiering. Datorversionerna använder OpenGL 3.3.
- Skuggkartan ritas från solen med en ortografisk kamera som följer spelaren.
  Den filtreras med PCF.
- Gräset ritas som statiska delnät med vind i vertexshadern. Varje strå har ett
  tröskelvärde, så det kan växa fram när gården blir ren utan att något laddas
  upp på nytt.
- Färgsättningen sker i varje shader, så kantutjämningen (MSAA) finns kvar
  utan en extra renderingspass.
- Skärmbilderna jämförs före och efter varje steg.
