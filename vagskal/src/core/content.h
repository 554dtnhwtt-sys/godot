// Innehållstyper för Vägskäl. Själva tabellerna ligger i content.cpp.
// Den här filen får inte inkludera raylib.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace vg {

// ------------------------------------------------------------------ grunder
enum PathId : int { P_STAL = 0, P_LUND, P_STJARNOR, P_GULD, P_ANDAR, P_COUNT };
static const int MAX_TIER = 5;

enum class Side : uint8_t { Player, Mist };
enum class Terrain : uint8_t { Plains, Forest, Hills, Mountain, Water, Ruins, COUNT };

enum Victory : int { V_NONE = 0, V_STAL, V_LUND, V_STJARNOR, V_GULD, V_ANDAR, V_FORBUND, V_COUNT };

// Enhetsegenskaper (bitflaggor).
enum UnitFlag : uint32_t {
    UF_FLYING        = 1u << 0,  // ignorerar terräng
    UF_MIST_IMMUNE   = 1u << 1,  // tar ingen dimskada
    UF_SPIRIT        = 1u << 2,  // andeväsen: renar inte dimma, Dimfrid
    UF_LIFESTEAL     = 1u << 3,  // läker hälften av given skada
    UF_CHARGE        = 1u << 4,  // +2 skada efter minst 2 steg
    UF_FIRST_STRIKE  = 1u << 5,  // ingen motattack
    UF_SIEGE         = 1u << 6,  // dubbel skada mot byggnader och nästen
    UF_BOSS          = 1u << 7,  // kan inte mutas eller förvisas
    UF_AURA_ATK      = 1u << 8,  // grannar får +1 anfall
    UF_SOUL_HARVEST  = 1u << 9,  // +1 själ per träff
    UF_NEAR_KILL_GOLD= 1u << 10, // +3 guld när fiende dör bredvid
};

// Passiva modifierare som vägar, byggnader, gåvor och händelser bygger upp.
enum ModId : int {
    M_INCOME_GOLD = 0, M_INCOME_MANA, M_INCOME_INSIGHT, M_INCOME_SOULS,
    M_MAX_MANA, M_UNIT_HP, M_UNIT_ATK, M_VETERANS, M_NESTS_STAY_DEAD,
    M_FOREST_MANA, M_ROOTED_FOREST, M_TERRITORY_HEAL, M_ABILITY_DISCOUNT,
    M_GOLD_PER_OUTPOST, M_INTEREST, M_INTEREST_CAP, M_SOULS_ON_KILL,
    M_SOULS_PER_MIST, M_MIST_PEACE, M_MIST_MANA, M_MIST_CROWN,
    M_CAPITAL_ARMOR, M_CAPITAL_SHOOT, M_TIER1_DISCOUNT,
    M_COUNT
};

// Effekter: används av vägnoder, byggnader, förmågor, händelser och gåvor.
enum class Fx : uint8_t {
    None,
    Gold, Mana, Insight, Souls,          // a = mängd (kan vara negativ)
    CapitalHeal, CapitalDamage,          // a
    CapitalMaxHp,                        // a (höjer max och läker)
    HealAll,                             // a
    DamageOwnAll,                        // a (lämnar minst 1 HP)
    DamageAllEnemies,                    // a
    DamageUnit,                          // a, mål: fiende
    DamageArea,                          // a skada, b radie, mål: ruta
    DamageMistArea,                      // a skada på fiender på dimma, b radie
    Drain,                               // a skada på mål, läker svagaste egna
    Banish,                              // a = max-HP som förvisas, annars a/2 skada
    BuffAtk, BuffMove, BuffPierce,       // a = värde, b = rundor
    BuffThorns, BuffGoldPerKill,         // a = värde, b = rundor
    UnitStep,                            // mål: egen enhet +a steg och flyger
    Cleanse,                             // b = radie, mål: ruta
    CleanseRandom,                       // a = antal dimrutor nära territoriet
    SpreadMist,                          // b = radie, mål: ruta
    SpreadMistRandom,                    // a = antal
    Root,                                // a skada, b radie: fiender fastnar 1 runda
    Convert,                             // mål: fiende, kostar 4 guld/HP
    Summon,                              // ref = enhet, a = antal (vid borgen)
    Raise,                               // ref = enhet, mål: fri ruta
    SpawnEnemy,                          // ref = monster, a = antal (nära borgen)
    Channel,                             // ritualen +1, lockar fram en dimvåg
    PlantTree,                           // mål: skog i territoriet
    TreeGrowth,                          // a
    PlantForest,                         // a slätter i territoriet blir skog
    GoldPerTerritory,                    // a guld per slätt/skog i territoriet
    SellSouls,                           // a guld per själ
    Mod,                                 // b = ModId, a = mängd
    UnlockUnit, UnlockAbility, UnlockBuilding, // ref
    Win,                                 // a = Victory
};

struct Effect {
    Fx kind = Fx::None;
    int a = 0;
    int b = 0;
    std::string ref;   // id-referens, slås upp vid start
    int refIdx = -1;   // uppslagen referens
};

// Hjälpare för läsbara tabeller.
namespace E {
inline Effect gold(int a) { return {Fx::Gold, a, 0, "", -1}; }
inline Effect mana(int a) { return {Fx::Mana, a, 0, "", -1}; }
inline Effect insight(int a) { return {Fx::Insight, a, 0, "", -1}; }
inline Effect souls(int a) { return {Fx::Souls, a, 0, "", -1}; }
inline Effect capHeal(int a) { return {Fx::CapitalHeal, a, 0, "", -1}; }
inline Effect capDamage(int a) { return {Fx::CapitalDamage, a, 0, "", -1}; }
inline Effect capMax(int a) { return {Fx::CapitalMaxHp, a, 0, "", -1}; }
inline Effect healAll(int a) { return {Fx::HealAll, a, 0, "", -1}; }
inline Effect hurtOwn(int a) { return {Fx::DamageOwnAll, a, 0, "", -1}; }
inline Effect hurtEnemies(int a) { return {Fx::DamageAllEnemies, a, 0, "", -1}; }
inline Effect damage(int a) { return {Fx::DamageUnit, a, 0, "", -1}; }
inline Effect area(int a, int r) { return {Fx::DamageArea, a, r, "", -1}; }
inline Effect mistArea(int a, int r) { return {Fx::DamageMistArea, a, r, "", -1}; }
inline Effect drain(int a) { return {Fx::Drain, a, 0, "", -1}; }
inline Effect banish(int a) { return {Fx::Banish, a, 0, "", -1}; }
inline Effect buffAtk(int a, int t) { return {Fx::BuffAtk, a, t, "", -1}; }
inline Effect buffMove(int a, int t) { return {Fx::BuffMove, a, t, "", -1}; }
inline Effect pierce(int t) { return {Fx::BuffPierce, 1, t, "", -1}; }
inline Effect thorns(int a, int t) { return {Fx::BuffThorns, a, t, "", -1}; }
inline Effect goldPerKill(int a, int t) { return {Fx::BuffGoldPerKill, a, t, "", -1}; }
inline Effect step(int a) { return {Fx::UnitStep, a, 0, "", -1}; }
inline Effect cleanse(int r) { return {Fx::Cleanse, 0, r, "", -1}; }
inline Effect cleanseRandom(int a) { return {Fx::CleanseRandom, a, 0, "", -1}; }
inline Effect spreadMist(int r) { return {Fx::SpreadMist, 0, r, "", -1}; }
inline Effect spreadRandom(int a) { return {Fx::SpreadMistRandom, a, 0, "", -1}; }
inline Effect root(int a, int r) { return {Fx::Root, a, r, "", -1}; }
inline Effect convert() { return {Fx::Convert, 0, 0, "", -1}; }
inline Effect summon(const char* u, int n) { return {Fx::Summon, n, 0, u, -1}; }
inline Effect raise(const char* u) { return {Fx::Raise, 1, 0, u, -1}; }
inline Effect spawnEnemy(const char* u, int n) { return {Fx::SpawnEnemy, n, 0, u, -1}; }
inline Effect channel() { return {Fx::Channel, 1, 0, "", -1}; }
inline Effect plantTree() { return {Fx::PlantTree, 0, 0, "", -1}; }
inline Effect treeGrowth(int a) { return {Fx::TreeGrowth, a, 0, "", -1}; }
inline Effect plantForest(int a) { return {Fx::PlantForest, a, 0, "", -1}; }
inline Effect goldPerTerritory(int a) { return {Fx::GoldPerTerritory, a, 0, "", -1}; }
inline Effect sellSouls(int a) { return {Fx::SellSouls, a, 0, "", -1}; }
inline Effect mod(ModId m, int a) { return {Fx::Mod, a, (int)m, "", -1}; }
inline Effect unit(const char* id) { return {Fx::UnlockUnit, 0, 0, id, -1}; }
inline Effect ability(const char* id) { return {Fx::UnlockAbility, 0, 0, id, -1}; }
inline Effect building(const char* id) { return {Fx::UnlockBuilding, 0, 0, id, -1}; }
inline Effect win(Victory v) { return {Fx::Win, (int)v, 0, "", -1}; }
} // namespace E

struct Cost {
    int gold = 0, mana = 0, insight = 0, souls = 0;
};

// ------------------------------------------------------------------ enheter
struct UnitDef {
    std::string id, name, desc, icon;
    Side side = Side::Player;
    int hp = 5, atk = 2, armor = 0, range = 1, move = 2;
    Cost cost;
    int upkeep = 1;
    int regen = 0, healAdj = 0, burnAdj = 0, goldPerTurn = 0, vsMist = 0;
    uint32_t flags = 0;
    int path = -1;        // väg som enheten hör till (-1 = allmän)
    int hybrid = -1;      // hybridindex om hybridenhet
    bool recruitable = true;
    int minTurn = 1;      // monster: första runda den kan födas
    int spawnWeight = 0;  // monster: vikt vid födsel

    UnitDef() = default;
    UnitDef(const char* i, const char* n, const char* ic) : id(i), name(n), icon(ic) {}
    UnitDef& stats(int h, int a, int mv) { hp = h; atk = a; move = mv; return *this; }
    UnitDef& arm(int a) { armor = a; return *this; }
    UnitDef& rng(int r) { range = r; return *this; }
    UnitDef& price(int g, int m = 0, int s = 0) { cost.gold = g; cost.mana = m; cost.souls = s; return *this; }
    UnitDef& up(int u) { upkeep = u; return *this; }
    UnitDef& regenerate(int r) { regen = r; return *this; }
    UnitDef& heals(int h) { healAdj = h; return *this; }
    UnitDef& burns(int b) { burnAdj = b; return *this; }
    UnitDef& income(int g) { goldPerTurn = g; return *this; }
    UnitDef& mistBane(int v) { vsMist = v; return *this; }
    UnitDef& flag(uint32_t f) { flags |= f; return *this; }
    UnitDef& onPath(int p) { path = p; return *this; }
    UnitDef& summonOnly() { recruitable = false; return *this; }
    UnitDef& mist(int turn, int weight) { side = Side::Mist; minTurn = turn; spawnWeight = weight; recruitable = false; upkeep = 0; flags |= UF_MIST_IMMUNE; return *this; }
    UnitDef& text(const char* d) { desc = d; return *this; }
};

// ------------------------------------------------------------------ förmågor
enum class Target : uint8_t {
    None,             // ingen målruta
    AnyTile,          // valfri ruta på kartan
    Enemy,            // fiendeenhet
    Own,              // egen enhet
    ForestTerritory,  // skog i territoriet utan enhet
    FreeNearOwn,      // fri ruta i territoriet eller bredvid egen enhet
};

struct AbilityDef {
    std::string id, name, desc, icon;
    int path = -1, hybrid = -1;
    Cost cost;
    int cooldown = 1;
    Target target = Target::None;
    std::vector<Effect> effects;

    AbilityDef() = default;
    AbilityDef(const char* i, const char* n, const char* ic) : id(i), name(n), icon(ic) {}
    AbilityDef& price(int mana, int gold = 0, int souls = 0) { cost.mana = mana; cost.gold = gold; cost.souls = souls; return *this; }
    AbilityDef& cd(int c) { cooldown = c; return *this; }
    AbilityDef& tgt(Target t) { target = t; return *this; }
    AbilityDef& fx(Effect e) { effects.push_back(e); return *this; }
    AbilityDef& onPath(int p) { path = p; return *this; }
    AbilityDef& text(const char* d) { desc = d; return *this; }
};

// ------------------------------------------------------------------ byggnader
struct BuildingDef {
    std::string id, name, desc, icon;
    int path = -1;
    Cost cost;
    int maxCount = 1;
    bool startsUnlocked = false;
    bool needsAlliance = false; // kräver tre vägar på nivå 3
    std::vector<Effect> effects;

    BuildingDef() = default;
    BuildingDef(const char* i, const char* n, const char* ic) : id(i), name(n), icon(ic) {}
    BuildingDef& price(int g, int m = 0, int ins = 0) { cost.gold = g; cost.mana = m; cost.insight = ins; return *this; }
    BuildingDef& max(int m) { maxCount = m; return *this; }
    BuildingDef& basic() { startsUnlocked = true; return *this; }
    BuildingDef& alliance() { needsAlliance = true; return *this; }
    BuildingDef& fx(Effect e) { effects.push_back(e); return *this; }
    BuildingDef& onPath(int p) { path = p; return *this; }
    BuildingDef& text(const char* d) { desc = d; return *this; }
};

// ------------------------------------------------------------------ vägar
struct PathNode {
    std::string name, desc;
    std::vector<Effect> effects;
};

struct PathDef {
    std::string id, name, shortName, victoryName, victoryDesc, flavor, icon;
    uint32_t color = 0xFFFFFFFF; // RGBA, tolkas av grafiken
    PathNode nodes[MAX_TIER];
};

struct HybridDef {
    int a = 0, b = 0;
    std::string name, unit, ability, flavor;
    int unitIdx = -1, abilityIdx = -1;
};

// ------------------------------------------------------------------ händelser
struct EventOption {
    std::string text, result;
    Cost cost;
    int chance = 100;                 // procent för lyckat utfall
    std::vector<Effect> effects;      // vid lyckat utfall
    std::vector<Effect> failEffects;  // vid misslyckat utfall
    std::string failResult;

    EventOption() = default;
    EventOption(const char* t, const char* r) : text(t), result(r) {}
    EventOption& price(int g, int m = 0, int ins = 0, int s = 0) { cost.gold = g; cost.mana = m; cost.insight = ins; cost.souls = s; return *this; }
    EventOption& fx(Effect e) { effects.push_back(e); return *this; }
    EventOption& gamble(int pct, const char* failText) { chance = pct; failResult = failText; return *this; }
    EventOption& failFx(Effect e) { failEffects.push_back(e); return *this; }
};

struct EventDef {
    std::string id, title, text, icon;
    int path = -1;      // kräver väg (eller -1)
    int minTier = 1;    // lägsta nivå i vägen
    int minTurn = 1;
    int weight = 10;
    std::vector<EventOption> options;

    EventDef() = default;
    EventDef(const char* i, const char* t, const char* ic) : id(i), title(t), icon(ic) {}
    EventDef& story(const char* s) { text = s; return *this; }
    EventDef& needs(int p, int tier) { path = p; minTier = tier; return *this; }
    EventDef& after(int turn) { minTurn = turn; return *this; }
    EventDef& w(int weight_) { weight = weight_; return *this; }
    EventDef& opt(const EventOption& o) { options.push_back(o); return *this; }
};

// ------------------------------------------------------------------ meta
struct PerkDef {
    std::string id, name, desc, icon;
    int maxLevel = 1;
    int costs[3] = {0, 0, 0};
    std::vector<Effect> perLevel; // tillämpas en gång per nivå vid start
};

struct OriginDef {
    std::string id, name, desc, icon;
    int freePath = -1;
    std::vector<Effect> start;
};

struct DifficultyDef {
    std::string name, desc;
    int enemyHpPct = 100;   // monstrens HP i procent
    int spawnBonus = 0;     // kortare intervall mellan födslar
    int mistBonus = 0;      // fler dimrutor per runda
    int startGold = 0;      // justering av startguld
    int capitalHp = 0;      // justering av borgens HP
    int contractCost = 0;   // justering av solkontraktet
};

// ------------------------------------------------------------------ databasen
struct Content {
    std::vector<UnitDef> units;
    std::vector<AbilityDef> abilities;
    std::vector<BuildingDef> buildings;
    PathDef paths[P_COUNT];
    std::vector<HybridDef> hybrids;
    std::vector<EventDef> events;
    std::vector<PerkDef> perks;
    std::vector<OriginDef> origins;
    std::vector<DifficultyDef> difficulties;
    std::vector<std::string> tips;
    std::vector<std::string> victoryNames;

    int unitIndex(const std::string& id) const;
    int abilityIndex(const std::string& id) const;
    int buildingIndex(const std::string& id) const;
    int hybridFor(int a, int b) const;
    // Alla ikonnamn som innehållet använder (för validering mot tillgångar).
    std::vector<std::string> allIcons() const;
};

// Det globala innehållet. Byggs vid första anropet.
const Content& content();

// Validerar alla referenser. Returnerar felbeskrivningar (tom = ok).
std::vector<std::string> validateContent();

const char* terrainName(Terrain t);
const char* modName(ModId m);

} // namespace vg
