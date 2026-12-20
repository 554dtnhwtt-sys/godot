// Ljudeffekter som räknas fram med kod (som sfxr): inga ljudfiler behövs.
// Allt är tyst om ljudkortet inte går att öppna (t.ex. i skärmbildsläget).
#pragma once

namespace sound {

enum Sfx {
    Pick,       // något plockas upp (tonen stiger i en serie)
    Drop,       // något läggs i en maskin eller på ett band
    Coin,       // sålt vid ståndet
    Buy,        // köpt en uppgradering eller byggt något
    Goal,       // ett mål är klart
    Glitter,    // ett sällsynt fynd dök upp
    Found,      // man tog fyndet
    Made,       // en maskin blev klar med något
    Click,      // knappar och menyer
    Step,       // fotsteg på gräs och grus
    Fail,       // det gick inte
    Count
};

void init();             // efter InitWindow
void shutdown();
void play(Sfx s, float volume = 1.0f, float pitch = 1.0f);
// Plock i en serie: varje plock inom en kort stund går ett halvtonsteg upp.
void playPick();
void update(float dt);   // räknar ned serien
// Skriver alla ljud som WAV-filer i mappen (för att granska dem utan ljudkort).
void dump(const char* dir);
bool muted();
void setMuted(bool m);

} // namespace sound
