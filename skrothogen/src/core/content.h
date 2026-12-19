// Innehållstabeller för Skrothögen. Ingen raylib här.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sk {

// Tackor som ugnen gör av skrotet.
struct IngotDef {
    std::string id, name;
    int value = 1;          // kronor
    uint32_t color = 0;     // 0xRRGGBBAA
};

// Saker i skrothögen.
struct ScrapDef {
    std::string id, name;
    std::string model;      // Kenney-modell som ritas
    float scale = 0.4f;     // skala i högen och i händerna
    std::string ingot;      // vilken tacka den blir
    int ingotIdx = -1;
    int ingotCount = 1;     // hur många tackor
    float smeltTime = 4.0f; // sekunder i ugnen
    int weight = 10;        // hur vanlig den är i högen
    uint32_t tint = 0xFFFFFFFF;
};

// Vad en uppgradering gör.
enum class UpFx : uint8_t {
    Carry,         // a = antal saker man kan bära
    Speed,         // a = procent snabbare gång
    SmeltSpeed,    // a = procent snabbare smältning
    FurnaceSlots,  // a = platser per ugn
    Price,         // a = procent högre pris
    UnlockBuild,   // ref = station som går att köpa och placera
};

struct UpEffect {
    UpFx kind = UpFx::Carry;
    int a = 0;
    std::string ref;
    int refIdx = -1;
};

struct UpgradeDef {
    std::string id, name, desc;
    int cost = 10;
    std::vector<std::string> needs;
    std::vector<int> reqIdx;
    std::vector<UpEffect> effects;
    int col = 0, row = 0;   // plats i trädet
    bool comingLater = false; // syns men går inte att köpa i prototypen
};

enum class StationKind : uint8_t { Furnace, SellBox };

struct StationDef {
    std::string id, name, desc, model;
    StationKind kind = StationKind::Furnace;
    int cost = 50;          // pris för första extra stationen
    int costStepPct = 60;   // varje ny blir så här mycket dyrare
    float sizeX = 1.2f, sizeZ = 1.5f; // fotavtryck i meter (rotation 0)
    std::string unlock;     // uppgradering som låser upp köp
    int unlockIdx = -1;
};

struct BranchDef {
    std::string name;       // kolumnrubrik i trädet
};

struct PlaceDef {
    std::string id, name;
    int pileSize = 150;
    float yardHalf = 12.0f; // gården är [-yardHalf, yardHalf] i x och z
    float pileRadius = 3.2f;
    float pileHeight = 2.4f;
};

struct Content {
    std::vector<IngotDef> ingots;
    std::vector<ScrapDef> scrap;
    std::vector<UpgradeDef> upgrades;
    std::vector<StationDef> stations;
    std::vector<BranchDef> branches;
    std::vector<PlaceDef> places;
    std::vector<std::string> tips;

    int ingotIndex(const std::string& id) const;
    int scrapIndex(const std::string& id) const;
    int upgradeIndex(const std::string& id) const;
    int stationIndex(const std::string& id) const;
    std::vector<std::string> allModels() const;
};

const Content& content();
std::vector<std::string> validateContent();

} // namespace sk
