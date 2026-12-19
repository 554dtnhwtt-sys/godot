// 3D-världen: gården, berget, maskinerna, effekterna och det man bär.
#pragma once
#include <vector>

#include "app/gfx.h"
#include "app/pile.h"
#include "app/scenery.h"
#include "core/game.h"
#include "raylib.h"

struct Ghost {
    bool active = false;
    int def = 0;
    float x = 0, z = 0;
    int rot = 0;
    bool ok = false;
};

// Ett band som dras i byggläget: först början, sedan slutet.
struct BeltGhost {
    bool active = false;
    bool started = false;      // början är vald
    float ax = 0, az = 0, bx = 0, bz = 0;
    bool ok = false;
};

struct WorldView {
    sk::Target highlight;      // det man tittar på
    bool highlightInReach = false;
    Ghost ghost;               // byggläget
    BeltGhost belt;
    int beltHighlight = -1;    // bandet som X tar bort
    int hiddenStation = -1;    // stationen som flyttas
    bool drawHeld = true;
};

// En sak som flyttas mellan två ställen där den syns, så att den aldrig hoppar.
// Målet kan följa handen, en plats i en maskin (som döljs tills saken landat)
// eller en sak på ett band (som döljs medan den här flyger dit).
struct FlyFx {
    int item = 0;              // sak i content().items, eller -1 för ett mynt
    Vector3 from{}, to{};
    float t = 0, dur = 0.3f, delay = 0;
    float since = 0;           // sekunder sedan den skapades (med väntan)
    float arc = 0.45f;         // hur högt den går i mitten
    float scale = 1.0f;
    bool toHand = false;       // målet följer handen
    int slotSt = -1, slotList = 0, slotIdx = 0; // en plats i en maskin
    int belt = -1;             // en sak på det här bandet
    float beltPos = 0;         // där den lades
};

struct Puff {
    Vector3 pos{};
    float age = 0, life = 2.0f, size = 0.3f;
    float grow = 0.35f;        // meter per sekund
    float rise = 0.5f;         // meter per sekund
    float spin = 0;            // vridning i grader
    Color c{190, 186, 180, 255};
    float alpha = 0.55f;
};

// Fjärilar över det gröna och fåglar högt uppe när luften är ren.
struct Critter {
    Vector3 pos{}, vel{}, target{};
    float phase = 0, retarget = 0, speed = 1;
    Color c{};
};

struct Confetti {
    Vector3 pos{}, vel{};
    float spin = 0, age = 0;
    Color c{};
};

struct FloatText {
    Vector3 pos{};
    char text[48] = {0};
    Color c{};
    float age = 0;
};

struct World {
    Scenery scenery;           // mark, natur, hus och staket
    PileLook pile;             // högens form, yta och dekor
    float half = 12;
    float shownClean = 0;      // grönskan följer högen mjukt
    std::vector<FlyFx> fly;
    std::vector<Puff> puffs;
    std::vector<Confetti> confetti;
    std::vector<FloatText> texts;
    std::vector<float> puffTimer;  // per station
    std::vector<float> anim;       // per station: veven och borsten snurrar när man jobbar
    // Per station och lista (in, spisen, ut): saker på väg dit som inte ska synas än.
    std::vector<int> arrive[3];
    std::vector<int> prevJobs;     // per station: jobb förra bilden (för att se när ett börjar)
    std::vector<int> madeNow;      // per station: färdiga saker den här bilden
    std::vector<int> claimed;      // per station: jobb som redan fått en flygning
    std::vector<std::vector<char>> beltHide; // per band och sak: flyger dit just nu
    int onBeltNow = 0;             // saker man lagt på bandet den här bilden
    std::vector<float> beltPhase;  // per band: hur långt listerna gått
    std::vector<float> beltSum;    // per band: var sakerna låg förra gången (står bandet still?)
    double beltTime = -1;          // speltiden förra gången
    int beltCoins = 0;             // mynt som banden sålt för sedan siffran visades
    int beltCoinStation = -1;
    float beltCoinTimer = 0;
    std::vector<Critter> butterflies, birds;
    // Den konstiga potatisen på berget: var den ligger och hur länge den har synts.
    int findDef = -1;
    Vector3 findPos{};
    float findAge = 0, findProbe = 0;
    float time = 0;
    Vector3 hand{};            // där handen är i världen just nu
};

void worldInit(World& w, const sk::Game& g);
void worldFree(World& w);
void worldUpdate(World& w, const sk::Game& g, float dt);
void worldEvent(World& w, const sk::Game& g, const sk::GameEvent& e, Vector3 pickedFrom);
// Plockar potatisen man siktar på i berget (bara grafiken), så att den under
// syns. Ger punkten där den låg.
bool worldDigPile(World& w, Ray ray, float maxDist, Vector3& hit);
void worldCelebrate(World& w, Vector3 around, int count = 260, float spread = 6.0f);

// Ljuset, himlen och luften för den här bilden: smog i början, klart och
// frodigt när högen är borta.
gfx::Frame worldFrame(const World& w, const sk::Game& g);
Color skyColor(const World& w); // bakgrund om himlen inte ritas

void worldDraw(World& w, const sk::Game& g, const Camera3D& cam, const WorldView& v);
void worldDrawHeld(World& w, const sk::Game& g, const Camera3D& cam, float bob);
// Text och staplar ovanför stationer (anropas efter EndMode3D).
void worldDrawLabels(World& w, const sk::Game& g, const Camera3D& cam, int screenW, int screenH);

// Var spelaren tittar: närmaste station eller högen längs strålen.
sk::Target pickTarget(const sk::Game& g, Ray ray, float maxDist, int ignoreStation = -1);
// Träffar strålen den konstiga potatisen? Den ligger ovanpå berget, så den går före.
bool worldFindHit(const World& w, const sk::Game& g, Ray ray, float maxDist);
// Var strålen träffar marken (y = 0). Returnerar false om den inte gör det.
bool groundPoint(Ray ray, float maxDist, Vector3& out);
