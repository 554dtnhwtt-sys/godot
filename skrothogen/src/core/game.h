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

struct Station {
    int def = 0;
    float x = 0, z = 0;
    int rot = 0;                  // 0..3, kvartsvarv
    int in = 0;                   // saker som väntar på att bli gjorda
    int out = 0;                  // färdiga saker
    std::vector<float> jobs;      // sekunder kvar för varje sak som görs nu
};

enum class TargetKind : uint8_t { None, Pile, Station };
struct Target {
    TargetKind kind = TargetKind::None;
    int index = -1;
    bool operator==(const Target& o) const { return kind == o.kind && index == o.index; }
};

// Händelser som grafiken kan visa (siffror som flyger upp, ljud, notiser).
enum class Msg : uint8_t { Picked, Deposited, Took, Sold, Bought, Built, Moved, Made, Cleared, Fail };
struct GameEvent {
    Msg msg = Msg::Fail;
    int a = 0;         // till exempel mynt, antal eller sak
    int station = -1;
    std::string text;
};

struct Stats {
    double time = 0;     // speltid i sekunder
    int64_t picked = 0;
    int64_t made = 0;    // saker som maskinerna gjort
    int64_t sold = 0;
    int64_t earned = 0;
    double clearedAt = 0;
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
    int pickPct = 0, walkPct = 0, pricePct = 0;
    std::vector<uint8_t> buildUnlocked; // per station
    std::vector<int> bought;            // byggda per station (gratis inräknade)
    std::vector<int> speedPct;          // per station
    std::vector<int> batch;             // per station

    std::vector<Station> stations;
    int workStation = -1;        // maskinen man håller E vid
    float workHold = 0;
    bool cleared = false;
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

// ------------------------------------------------------------ handlingar
bool interact(Game& g, Target t); // gör det som passar: plocka, lägga i, ta, sälja
bool pick(Game& g);
bool deposit(Game& g, int station);
bool takeOutput(Game& g, int station);
bool sell(Game& g, int station);
// Håll E vid en manuell maskin: den jobbar en kort stund (WORK_HOLD).
bool work(Game& g, int station);
bool canWork(const Game& g, int station);

bool canBuy(const Game& g, int upgrade, std::string* why = nullptr);
bool buy(Game& g, int upgrade);

bool buildable(int def);           // finns i byggmenyn
int stationCost(const Game& g, int def);
bool canPlace(const Game& g, int def, float x, float z, int rot, int ignore = -1, std::string* why = nullptr);
bool canAffordBuild(const Game& g, int def, std::string* why = nullptr);
bool buildStation(Game& g, int def, float x, float z, int rot);
bool canMove(const Game& g, int station, std::string* why = nullptr);
bool moveStation(Game& g, int station, float x, float z, int rot);

// ------------------------------------------------------------ rörelse
bool blocked(const Game& g, float x, float z, float radius);
void movePlayer(Game& g, float dx, float dz); // glider längs hinder

// ------------------------------------------------------------ sparning
std::string saveGame(const Game& g);
bool loadGame(Game& g, const std::string& text, std::string* err = nullptr);

// Kontrollerar att tillståndet är rimligt. Används av testerna.
std::vector<std::string> checkInvariants(const Game& g);

} // namespace sk
