---
name: kodljud
description: Ljudeffekter som räknas fram i koden i stället för ljudfiler, i sfxr-stil. Täcker vågor, kuvert, klockor, glidande toner, filtrerat brus och ackord, en plockserie där tonen stiger, en pool med röster i raylib (LoadSoundAlias), att stänga av ljudet med M, och att skriva ut WAV-filer och granska dem som vågform och spektrogram utan ljudkort. Använd när ett spel eller program behöver ljud men inga ljudfiler finns eller får användas, eller när ljud ska granskas i en container.
---

# Ljud som räknas fram i koden

Ett tidigare spel hade elva ljud och inga ljudfiler. Mallen finns i
`filer/sound.h` och `filer/sound.cpp`, och fungerar på Linux, Windows och
webben med raylibs raudio (miniaudio).

## Byggstenarna

- Sampla i **44,1 kHz mono** i en `std::vector<float>`. Normalisera toppen
  till 0,9 och gör om till `int16_t`.
- **Kuvert** `env(t, attack, decay)`: en linjär attack och sedan en
  exponentiell avklingning. Det mesta låter bra med en attack på 1–5 ms.
- **Klocka** `bell(t, f, decay)`: en sinus på `f`, plus deltoner på `2,76·f`
  och `5,4·f` som klingar av fortare. Deltonerna är inte harmoniska, så det
  låter som metall.
- **Ton som faller**: `f = f0 + f1·exp(-t/τ)` ger ett "tock" eller en duns.
  Ta in fasen stegvis (`ph += TAU·f/RATE`), räkna inte `sin(TAU·f·t)` med
  `f` som ändras.
- **Brus** från en LCG, lågpassfiltrerat med `lp += k·(noise - lp)`. Två
  filter efter varandra ger ett mjukt steg i gräs. Ett kort brusklick ger
  skrap.
- **Ackord och arpeggio**: klockor med tonerna `midi(n)` förskjutna 30–90 ms,
  till exempel C, E, G och C för ett klarat mål.
- Exempel från spelet:

  | Ljud | Hur det låter |
  |---|---|
  | plock | ett "tock" |
  | lägga i | en duns |
  | mynt | två höga toner |
  | köp | en duns och ett ackord |
  | mål | ett ackord uppåt |
  | glitter | 16 små plingar på slumpade tider |
  | fynd | ett svep uppåt och en klocka |
  | klar maskin | en kort klocka |
  | klick | ett klick |
  | steg | ett steg i gräs |
  | fel | två toner nedåt |

## Spela upp i raylib

- `InitAudioDevice()` efter `InitWindow`. Är ljudkortet inte redo, så är allt
  tyst. Starta inte ljud i skärmbildsläget.
- Bygg varje ljud en gång vid start: `Wave{frameCount, 44100, 16, 1, data}`,
  sedan `LoadSoundFromWave`, sedan **4 `LoadSoundAlias`**, som turas om.
  Samma ljud kan då höras flera gånger samtidigt.
- `play(s, volym, tonhöjd)` med `SetSoundPitch`. Variera tonhöjden lite
  (±3 %), så att upprepningar inte låter mekaniska.
- **Plockserien**: varje plock inom 1 s går ett halvtonsteg upp, högst en
  oktav, och serien börjar om efter en paus. Det känns som att man kommer
  igång.
- Ljud som kan komma ofta (mynt från band som säljer, maskiner): spela
  svagare och högst ett per bildruta. Ett myntljud som är kul första gången
  blir tröttsamt den tionde.
- Tangenten M stänger av och sätter på ljudet, med en notis på skärmen.
- Makefile: raudio måste vara med (`-DSUPPORT_MODULE_RAUDIO=1`), men inga
  filformat (`-DSUPPORT_FILEFORMAT_WAV=0`, `OGG=0`, `MP3=0` och så vidare).
  Ange miniaudio i CREDITS (public domain eller MIT-0).

## Granska utan ljudkort

```sh
./dist/spel-linux --sounds <mapp>          # dump(): en WAV per ljud
ffmpeg -i coin.wav -lavfi "showwavespic=s=480x90:colors=0x4a8" w_coin.png
ffmpeg -i coin.wav -lavfi "showspectrumpic=s=480x240:legend=0" s_coin.png
montage w_*.png -tile 1x -geometry +2+2 vagor.png
```

Titta på bilderna:
- Klipper vågen?
- Klingar ljudet av som det ska, eller tar det tvärt slut?
- Ligger frekvenserna där de ska?
- Är det för mycket brus?

Ljud som ska höras på webben kräver ett klick i sidan först, eftersom
webbläsaren blockerar ljud innan dess. I Playwright: `--autoplay-policy=no-user-gesture-required`.

Förebilder: sfxr av DrPetter (Ludum Dare 2007) och "dinget" i PowerWash
Simulator när en del blir ren.
