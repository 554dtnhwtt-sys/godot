// Innehållstabeller för Potato Mountain. Ingen raylib här.
// All text som syns i spelet är på engelska.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sk {

// Saker man bär och säljer: potatis och det maskinerna gör av den.
struct ItemDef {
    std::string id, name, plural;
    int value = 1;          // mynt i gårdsståndet
    uint32_t color = 0;     // 0xRRGGBBAA, för ikoner och för potatisens ton
};

// Vad en uppgradering gör.
enum class UpFx : uint8_t {
    Carry,         // a = antal saker man kan bära
    PickSpeed,     // a = procent fortare plockning
    Walk,          // a = procent fortare gång
    Price,         // a = procent högre pris
    MachineSpeed,  // ref = maskin, a = procent fortare
    MachineBatch,  // ref = maskin, a = antal samtidigt
    BeltSpeed,     // a = procent fortare band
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
    // Saker i bygglistan som man måste ha köpt minst en av (id i Content::shop).
    std::vector<std::string> needsBuilt;
    std::vector<int> builtIdx;
    std::vector<UpEffect> effects;
    int col = 0, row = 0;     // plats i trädet
    bool comingLater = false; // syns men går inte att köpa än
};

// Stand: säljer. Machine: gör en sak av en annan. Scoop: tar potatis ur berget.
enum class StationKind : uint8_t { Stand, Machine, Scoop };

struct StationDef {
    std::string id, name, desc, model;
    StationKind kind = StationKind::Machine;
    // Maskiner: tar en sorts sak och gör nästa. Skopan har bara output.
    std::string input, output;
    int inputIdx = -1, outputIdx = -1;
    std::string verb;         // "Wash", "Peel", "Fry"
    bool manual = true;       // jobbar bara medan man håller E vid den
    float workTime = 1.0f;    // sekunder per sak
    int batch = 1;            // saker samtidigt
    int inCap = 20, outCap = 20;
    // Bygga: varje köps en i taget i byggläget.
    int cost = 50;            // pris för den första
    int costStepPct = 60;     // varje ny blir så här mycket dyrare
    float sizeX = 1.2f, sizeZ = 1.2f; // fotavtryck i meter (rotation 0)
};

// Bygglistan i den ordning sakerna dyker upp: nästa syns när man har köpt
// den förra. station = -1 är en bandbit.
struct ShopDef {
    std::string id;
    int station = -1;
};

// Mål: ett i taget, i ordning. Det aktiva syns i hörnet och ger mynt när det klaras.
enum class GoalKind : uint8_t {
    Pick,      // plocka potatisar för hand
    Sell,      // sälja saker (alla sorter)
    SellItem,  // ref = sak: sälja av just den sorten
    Earn,      // tjäna mynt totalt
    Own,       // ref = uppgradering: äga den
    Build,     // ref = id i bygglistan: ha köpt minst en
    Make,      // ref = sak: maskinerna gör så många
    BeltSell,  // band säljer saker vid ståndet
    Scoop,     // skoporna gräver potatisar
    Dig,       // potatisar som är borta ur berget
};

struct GoalDef {
    std::string id, text;     // texten syns i spelet: "Sell 5 potatoes"
    GoalKind kind = GoalKind::Pick;
    std::string ref;
    int refIdx = -1;
    int64_t target = 1;
    int reward = 0;           // mynt
};

// Konstiga potatisar: dyker upp ibland på berget, glittrar och försvinner
// om ingen tar dem. Varje sort gör något direkt när man tar den.
enum class FindFx : uint8_t {
    Coins,   // mynt: a sekunders inkomst, minst b
    Lucky,   // fler konstiga potatisar i a sekunder
    Twin,    // maskiner och skopor jobbar dubbelt så fort i a sekunder
    Rocket,  // man går a procent fortare i b sekunder
};

struct FindDef {
    std::string id, name, desc;  // desc syns när man tar den
    FindFx fx = FindFx::Coins;
    int a = 0, b = 0;
    int weight = 1;              // hur ofta den kommer jämfört med de andra
    uint32_t color = 0;          // 0xRRGGBBAA, för glittret och skalet
};

struct BranchDef {
    std::string name;       // kolumnrubrik i trädet
};

struct PlaceDef {
    std::string id, name;
    int64_t pileSize = 2000000;
    float yardHalf = 25.0f; // spelytan är [-yardHalf, yardHalf] i x och z
    float pileRadius = 8.0f;
    float pileHeight = 6.0f;
    // Gårdsståndet står fast i hörnet närmast huset, där kunderna kommer.
    float standX = 0, standZ = 0;
    int standRot = 0;
    float startX = 0, startZ = 0; // där man står när omgången börjar
};

struct Content {
    std::vector<ItemDef> items;
    std::vector<UpgradeDef> upgrades;
    std::vector<StationDef> stations;
    std::vector<BranchDef> branches;
    std::vector<PlaceDef> places;
    std::vector<ShopDef> shop;
    std::vector<GoalDef> goals;
    std::vector<FindDef> finds;
    std::vector<std::string> tips;

    int itemIndex(const std::string& id) const;
    int upgradeIndex(const std::string& id) const;
    int stationIndex(const std::string& id) const;
    int shopIndex(const std::string& id) const;
    int findIndex(const std::string& id) const;
    std::vector<std::string> allModels() const;
};

const Content& content();
std::vector<std::string> validateContent();

} // namespace sk
