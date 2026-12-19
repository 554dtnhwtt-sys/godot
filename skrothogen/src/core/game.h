// Spellogiken för Skrothögen. Ingen raylib här: allt kan köras utan grafik.
//
// Koordinater: marken är xz-planet i meter, y uppåt. Skrothögen står i (0, 0).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "content.h"
#include "rng.h"

namespace sk {

constexpr float REACH = 1.7f;          // hur långt man når (från kanten på saken)
constexpr float BASE_SPEED = 4.2f;     // meter per sekund
constexpr float PICK_COOLDOWN = 0.25f; // sekunder mellan två plock
constexpr int OUTPUT_CAP = 6;          // max färdiga tackor som väntar i en ugn
constexpr float PLAYER_RADIUS = 0.3f;
constexpr float BUILD_RANGE = 8.0f;    // hur långt bort man kan placera i byggläget

struct PilePiece {
    int scrap = 0;
    float x = 0, y = 0, z = 0;
    float yaw = 0, tilt = 0;
    float shell = 0; // 0 = mitten, 1 = ytan. Plockas utifrån och in.
};

struct CarryItem {
    bool ingot = false;
    int type = 0; // skrot- eller tackindex
};

struct SmeltJob {
    int scrap = 0;
    float left = 0;  // sekunder kvar
    float total = 1;
};

struct Station {
    int def = 0;
    float x = 0, z = 0;
    int rot = 0;                  // 0..3, kvartsvarv
    std::vector<SmeltJob> jobs;   // ugn: saker som smälter
    std::vector<int> output;      // ugn: färdiga tackor
};

enum class TargetKind : uint8_t { None, Pile, Station };
struct Target {
    TargetKind kind = TargetKind::None;
    int index = -1;
    bool operator==(const Target& o) const { return kind == o.kind && index == o.index; }
};

// Händelser som grafiken kan visa (siffror som flyger upp, ljud, notiser).
enum class Msg : uint8_t { Picked, Deposited, Took, Sold, Bought, Built, Moved, Smelted, Cleared, Fail };
struct GameEvent {
    Msg msg = Msg::Fail;
    int a = 0;         // till exempel kronor eller antal
    int station = -1;
    std::string text;
};

struct Stats {
    double time = 0;     // speltid i sekunder
    int picked = 0;
    int smelted = 0;
    int ingotsSold = 0;
    int64_t earned = 0;
    double clearedAt = 0;
};

struct Game {
    uint64_t seed = 1;
    int place = 0;
    Rng rng;

    std::vector<PilePiece> pile; // pile.back() plockas först
    int pileTotal = 0;
    float pileFootprint = 0;     // högens radie just nu

    float px = 0, pz = 0;        // spelarens position
    float yaw = 0, pitch = 0;    // bara för sparning, styrs av grafiken
    std::vector<CarryItem> carried;
    int money = 0;
    float pickCooldown = 0;

    std::vector<uint8_t> owned;  // köpta uppgraderingar
    int capacity = 1;
    int speedPct = 0, smeltPct = 0, pricePct = 0;
    int furnaceSlots = 1;
    std::vector<uint8_t> buildUnlocked; // per station
    std::vector<int> bought;            // extra stationer köpta per station

    std::vector<Station> stations;
    bool cleared = false;
    Stats stats;
    std::vector<GameEvent> events;
};

// ------------------------------------------------------------ start och tid
void newGame(Game& g, uint64_t seed, int place = 0);
void update(Game& g, float dt);

// ------------------------------------------------------------ frågor
const PlaceDef& placeOf(const Game& g);
float walkSpeed(const Game& g);
int sellPrice(const Game& g, int ingot);
float smeltTime(const Game& g, int scrap);
int carriedCount(const Game& g, bool ingot);
int carriedValue(const Game& g);
float cleanFraction(const Game& g); // 0 = hela högen kvar, 1 = borta
int pileLeft(const Game& g);
void stationHalf(int def, int rot, float& hx, float& hz);
bool inReach(const Game& g, Target t);
float distanceTo(const Game& g, Target t); // från spelaren till sakens kant
std::string prompt(const Game& g, Target t);

// ------------------------------------------------------------ handlingar
bool interact(Game& g, Target t); // gör det som passar: plocka, lägga i, ta, sälja
bool pick(Game& g);
bool deposit(Game& g, int station);
bool takeOutput(Game& g, int station);
bool sell(Game& g, int station);

bool canBuy(const Game& g, int upgrade, std::string* why = nullptr);
bool buy(Game& g, int upgrade);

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
