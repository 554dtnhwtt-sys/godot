// Spellogiken för Potato Mountain. Ingen raylib här: allt kan köras utan grafik.
//
// Koordinater: marken är xz-planet i meter, y uppåt. Berget står i (0, 0).
// Berget är bara ett antal potatisar; grafiken ritar dem.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "content.h"
#include "rng.h"

namespace sk {

constexpr float REACH = 1.7f;          // hur långt man når (från kanten på saken)
constexpr float BASE_SPEED = 4.2f;     // meter per sekund
constexpr float PICK_COOLDOWN = 0.3f;  // sekunder mellan två plock
constexpr float PLAYER_RADIUS = 0.3f;
constexpr float BUILD_RANGE = 8.0f;    // hur långt bort man kan placera i byggläget
constexpr float WORK_HOLD = 0.15f;     // så länge en manuell maskin jobbar efter work()

// Band: raka bitar som köps en i taget och sätts ihop till en linje.
constexpr float BELT_SPEED = 1.2f;     // meter per sekund
constexpr float BELT_GAP = 0.32f;      // minsta avstånd mellan två saker på bandet
constexpr float BELT_MIN = 1.0f;       // kortaste biten (när den fästs vid något)
constexpr float BELT_PIECE = 2.0f;     // en hel bit
constexpr int BELT_PIECE_COST = 30;    // den första biten
constexpr int BELT_COST_STEP = 3;      // varje bit man har gör nästa så här många procent dyrare
constexpr float BELT_HALF = 0.25f;     // halva bredden
constexpr float BELT_CLEAR = 0.3f;     // minsta avstånd från bandets mitt till en maskin
constexpr float BELT_LINK = 0.8f;      // en ände så här nära en maskin kopplas till den
constexpr float BELT_SNAP = 0.45f;     // där en ände hamnar när den fästs vid en maskin
constexpr float BELT_JOIN = 0.5f;      // en ände så här nära ett annat band går över till det
// Konstiga potatisar: den första kommer tidigast efter FIND_MIN sekunder,
// sedan en ny var FIND_MIN–FIND_MAX sekund. Den ligger kvar i FIND_LIFE sekunder.
constexpr float FIND_MIN = 120.0f;
constexpr float FIND_MAX = 300.0f;
constexpr float FIND_LUCKY_MIN = 15.0f;   // med en Lucky Potato
constexpr float FIND_LUCKY_MAX = 35.0f;
constexpr float FIND_LIFE = 80.0f;
constexpr float FIND_REACH = 2.4f;        // från spelaren till fyndet, på marken
// Skopan står vid bergets fot.
constexpr float SCOOP_PLACE = 1.0f;    // hur långt från berget den får ställas
constexpr float SCOOP_REACH = 1.8f;    // hur långt från berget den når när berget krymper

struct Station {
    int def = 0;
    float x = 0, z = 0;
    int rot = 0;                  // 0..3, kvartsvarv
    int in = 0;                   // saker som väntar på att bli gjorda
    int out = 0;                  // färdiga saker
    std::vector<float> jobs;      // sekunder kvar för varje sak som görs nu
};

struct BeltItem {
    int item = 0;
    float pos = 0;                // meter från bandets början
};

struct Belt {
    float ax = 0, az = 0;         // början: sakerna kommer in här
    float bx = 0, bz = 0;         // slutet: sakerna lämnas här
    std::vector<BeltItem> items;  // den som ligger längst fram först
    // Kopplingar. Räknas om när något byggs, flyttas eller tas bort.
    int from = -1;                // maskin eller skopa som bandet tar ur där det börjar
    int to = -1;                  // station som bandet lämnar till
    int next = -1;                // band som sakerna går över till
    float nextPos = 0;            // var på det bandet de hamnar
};

enum class TargetKind : uint8_t { None, Pile, Station, Belt, Find };
struct Target {
    TargetKind kind = TargetKind::None;
    int index = -1;
    float at = 0;                 // bandet: var på det man pekar
    bool operator==(const Target& o) const { return kind == o.kind && index == o.index; }
};

// Händelser som grafiken kan visa (siffror som flyger upp, ljud, notiser).
// Built och Removed med station = -1 gäller ett band (a = bandets nummer).
// Fed: ett band lämnade saken a i en maskin. Loaded: skopan lade saken a på ett band.
// Sold med belt >= 0: ett band sålde en sak vid ståndet.
// OnBelt: man lade en sak på bandet, vid pos.
// Passed: saken gick från bandet belt till bandet a, vid pos.
// Goal: målet item klarades och gav a mynt (text = målets text).
// FindAppeared, FindTaken, FindGone: en konstig potatis (item = sorten) dök upp,
// togs (a = mynt den gav) eller sjönk tillbaka i berget.
enum class Msg : uint8_t { Picked, Deposited, Took, Sold, Bought, Built, Moved, Made, Cleared, Fail, Scooped, Removed, Fed, Loaded,
                           OnBelt, Passed, Goal, FindAppeared, FindTaken, FindGone };
struct GameEvent {
    Msg msg = Msg::Fail;
    int a = 0;         // till exempel mynt, antal eller sak
    int station = -1;
    int belt = -1;     // bandet det gäller
    int item = -1;     // saken det gäller
    float pos = 0;     // var på bandet (OnBelt, Passed)
    std::string text;
};

struct Stats {
    double time = 0;     // speltid i sekunder
    int64_t picked = 0;
    int64_t made = 0;    // saker som maskinerna gjort
    int64_t sold = 0;
    int64_t earned = 0;
    double clearedAt = 0;
    int64_t scooped = 0; // potatisar som skoporna tagit ur berget
    int64_t beltSold = 0; // saker som banden sålt
    int64_t onBelt = 0;   // saker man lagt på banden själv
    std::vector<int64_t> soldBy; // sålda per sak (index i content().items)
    std::vector<int64_t> madeBy; // gjorda av maskinerna per sak
    int64_t finds = 0;           // konstiga potatisar man har tagit
};

// En konstig potatis som ligger på berget just nu.
struct PileFind {
    int def = -1;                // sorten (index i content().finds), -1 = ingen
    float x = 0, z = 0;          // på berget, nära foten
    float life = 0;              // sekunder kvar innan den sjunker tillbaka
};

struct Game {
    uint64_t seed = 1;
    int place = 0;
    Rng rng;

    int64_t pileLeft = 0;        // potatisar kvar i berget
    int64_t pileTotal = 0;
    float pileFootprint = 0;     // bergets radie just nu

    float px = 0, pz = 0;        // spelarens position
    float yaw = 0, pitch = 0;    // bara för sparning, styrs av grafiken
    std::vector<int> carried;    // saker man bär (index i content().items)
    int64_t money = 0;
    double moneyFrac = 0;        // bråkdel av ett mynt som sparas till nästa försäljning
    float pickCooldown = 0;

    std::vector<uint8_t> owned;  // köpta uppgraderingar
    int capacity = 1;
    int pickPct = 0, walkPct = 0, pricePct = 0, beltPct = 0;
    std::vector<int> bought;            // köpta per station
    int beltsBought = 0;                // bandbitar som någonsin köpts
    std::vector<int> speedPct;          // per station
    std::vector<int> batch;             // per station

    std::vector<Station> stations;
    std::vector<Belt> belts;
    int workStation = -1;        // maskinen man håller E vid
    float workHold = 0;
    bool cleared = false;
    int goal = 0;                // det aktiva målet (index i content().goals); alla klara = goals.size()
    PileFind find;
    float findClock = 0;         // sekunder sedan den förra konstiga potatisen
    float findNext = FIND_MIN;   // när nästa kommer (räknat på findClock)
    float luckyTime = 0, twinTime = 0, rocketTime = 0; // sekunder kvar av effekterna
    double income = 0;           // mynt per sekund, utjämnat över ett par minuter
    int64_t incomeSeen = 0;      // stats.earned förra gången inkomsten räknades
    Stats stats;
    std::vector<GameEvent> events;
};

// ------------------------------------------------------------ start och tid
// pileSize < 0 ger platsens berg. Testerna använder ett litet berg.
void newGame(Game& g, uint64_t seed, int place = 0, int64_t pileSize = -1);
void update(Game& g, float dt);

// ------------------------------------------------------------ frågor
const PlaceDef& placeOf(const Game& g);
float walkSpeed(const Game& g);
float pickInterval(const Game& g);
int sellPrice(const Game& g, int item);
float workTime(const Game& g, int def);
int machineBatch(const Game& g, int def);
int carriedCount(const Game& g, int item);
int64_t carriedValue(const Game& g);
float cleanFraction(const Game& g); // 0 = hela berget kvar, 1 = borta
float pileShell(const Game& g);     // bergets storlek: 1 = helt, 0 = borta
int64_t pileLeft(const Game& g);
int standIndex(const Game& g);      // gårdsståndet bland stationerna
void stationHalf(int def, int rot, float& hx, float& hz);
bool inReach(const Game& g, Target t);
float distanceTo(const Game& g, Target t); // från spelaren till sakens kant
std::string prompt(const Game& g, Target t);
std::string itemName(int item, int count);  // "Potato" eller "5 Potatoes"

// Mål: hur långt man har kommit med målet (upp till goals[i].target).
int64_t goalProgress(const Game& g, int goal);
bool allGoalsDone(const Game& g);
// Hoppar över mål som redan är klara, utan belöning (gamla sparningar, testscener).
void skipDoneGoals(Game& g);

// ------------------------------------------------------------ handlingar
bool interact(Game& g, Target t); // gör det som passar: plocka, lägga i, ta, sälja
bool takeFind(Game& g);           // ta den konstiga potatisen på berget
int findCoins(const Game& g, int def); // vad en Golden Potato ger just nu
bool pick(Game& g);
bool deposit(Game& g, int station);
bool takeOutput(Game& g, int station);
bool sell(Game& g, int station);
// Håll E vid en manuell maskin: den jobbar en kort stund (WORK_HOLD).
bool work(Game& g, int station);
bool canWork(const Game& g, int station);

bool canBuy(const Game& g, int upgrade, std::string* why = nullptr);
bool buy(Game& g, int upgrade);

bool buildable(int def);           // går att köpa i byggläget
// Bygglistan (Content::shop): det som syns är köpt minst en gång, eller nästa i ordningen.
bool shopVisible(const Game& g, int shop);
int shopCost(const Game& g, int shop);
bool shopOwned(const Game& g, int shop);   // minst en köpt
bool builtOk(const Game& g, int upgrade, std::string* why = nullptr); // äger det uppgraderingen gäller
int stationCost(const Game& g, int def);
bool canPlace(const Game& g, int def, float x, float z, int rot, int ignore = -1, std::string* why = nullptr);
bool canAffordBuild(const Game& g, int def, std::string* why = nullptr);
bool buildStation(Game& g, int def, float x, float z, int rot);
bool canMove(const Game& g, int station, std::string* why = nullptr);
bool moveStation(Game& g, int station, float x, float z, int rot);
bool scoopReaches(const Game& g, int station); // skopan når berget


// Band.
float beltLength(const Belt& b);
float beltLength(float ax, float az, float bx, float bz);
float beltSpeed(const Game& g);
int beltCost(const Game& g);       // nästa bit
int beltRefund(const Game& g);     // vad man får tillbaka för en bit (samma som den senaste kostade)
void beltPoint(const Belt& b, float pos, float& x, float& z);
// Var en ny bit från (ax, az) mot siktet hamnar: upp till en hel bit, och
// fäst vid en maskin, ett stånd eller ett band om siktet är nära.
void beltPieceEnd(const Game& g, float ax, float az, float aimX, float aimZ, float& bx, float& bz);
bool canPlaceBelt(const Game& g, float ax, float az, float bx, float bz, std::string* why = nullptr);
bool buildBelt(Game& g, float ax, float az, float bx, float bz);
bool removeBelt(Game& g, int belt); // ger tillbaka vad nästa bit kostar
float beltDistance(const Game& g, int belt);           // från spelaren till bandets kant
bool putOnBelt(Game& g, int belt, float at);           // lägg det man bär på bandet
int beltAt(const Game& g, float x, float z, float tol = 0.5f); // närmaste band, -1 om inget
// Flyttar en punkt till en bra plats för en bandände: vid en maskins kant,
// vid ett annat bands ände eller sida. (ox, oz) är åt vilket håll bandet går.
void snapBeltEnd(const Game& g, bool isEnd, float ox, float oz, float& x, float& z);
void connectBelts(Game& g);

// ------------------------------------------------------------ rörelse
bool blocked(const Game& g, float x, float z, float radius);
void movePlayer(Game& g, float dx, float dz); // glider längs hinder

// ------------------------------------------------------------ sparning
std::string saveGame(const Game& g);
bool loadGame(Game& g, const std::string& text, std::string* err = nullptr);

// Kontrollerar att tillståndet är rimligt. Används av testerna.
std::vector<std::string> checkInvariants(const Game& g);

} // namespace sk
