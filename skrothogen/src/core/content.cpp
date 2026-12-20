// Datatabeller för Potato Mountain. Lägg till nytt innehåll här och kör `make test`.
// Text som syns i spelet är på engelska.
#include <cmath>
#include "content.h"

#include <algorithm>
#include <functional>
#include <set>

namespace sk {

static UpEffect carry(int n) { return {UpFx::Carry, n, "", -1}; }
static UpEffect pickSpeed(int pct) { return {UpFx::PickSpeed, pct, "", -1}; }
static UpEffect walk(int pct) { return {UpFx::Walk, pct, "", -1}; }
static UpEffect price(int pct) { return {UpFx::Price, pct, "", -1}; }
static UpEffect machineSpeed(const char* station, int pct) { return {UpFx::MachineSpeed, pct, station, -1}; }
static UpEffect machineBatch(const char* station, int n) { return {UpFx::MachineBatch, n, station, -1}; }
static UpEffect beltSpeed(int pct) { return {UpFx::BeltSpeed, pct, "", -1}; }

static UpgradeDef up(const char* id, const char* name, int cost, int col, int row,
                     std::vector<std::string> req, std::vector<UpEffect> fx, const char* desc) {
    UpgradeDef u;
    u.id = id; u.name = name; u.cost = cost; u.col = col; u.row = row;
    u.needs = std::move(req); u.effects = std::move(fx); u.desc = desc;
    return u;
}

// En förbättring av en maskin: syns från början men kräver att man äger maskinen.
static UpgradeDef better(const char* id, const char* name, int cost, int col, int row, const char* built,
                         std::vector<std::string> req, std::vector<UpEffect> fx, const char* desc) {
    UpgradeDef u = up(id, name, cost, col, row, std::move(req), std::move(fx), desc);
    u.needsBuilt = {built};
    return u;
}

[[maybe_unused]] static UpgradeDef later(const char* id, const char* name, int col, int row,
                        std::vector<std::string> req, const char* desc) {
    UpgradeDef u = up(id, name, 0, col, row, std::move(req), {}, desc);
    u.comingLater = true;
    return u;
}

static StationDef machine(const char* id, const char* name, const char* model, const char* in, const char* out,
                          const char* verb, bool manual, float time, int batch, int cost, const char* desc) {
    StationDef s;
    s.id = id; s.name = name; s.model = model; s.kind = StationKind::Machine;
    s.input = in; s.output = out; s.verb = verb; s.manual = manual;
    s.workTime = time; s.batch = batch; s.cost = cost; s.desc = desc;
    return s;
}

static Content build() {
    Content c;

    // ------------------------------------------------------------ saker
    //       id         namn             plural             värde  färg
    c.items = {
        {"potato",  "Potato",        "Potatoes",         1, 0xA8875CFF},
        {"washed",  "Washed Potato", "Washed Potatoes",  3, 0xD2B27AFF},
        {"peeled",  "Peeled Potato", "Peeled Potatoes",  7, 0xF0DC98FF},
        {"fries",   "Fries",         "Fries",           16, 0xF2C14EFF},
        {"slices",  "Potato Slices", "Potato Slices",    9, 0xEEDDA0FF},
        {"chips",   "Chips",         "Chips",           40, 0xE8B040FF},
    };

    // ------------------------------------------------------------ stationer
    StationDef stand;
    stand.id = "stand"; stand.name = "Farm Stand"; stand.model = "farm/stand";
    // Ytan räknar med lådorna, tunnorna och bänken runt själva ståndet.
    stand.kind = StationKind::Stand; stand.sizeX = 6.0f; stand.sizeZ = 2.2f;
    stand.desc = "Sell what you carry here. You get paid right away.";

    StationDef tub = machine("wash_tub", "Wash Tub", "farm/wash_tub", "potato", "washed", "Wash", true, 0.5f, 1,
                             50, "Hold E to scrub potatoes clean. Washed potatoes sell for more.");
    tub.sizeX = 1.3f; tub.sizeZ = 1.0f;
    StationDef peeler = machine("peeler", "Hand Peeler", "farm/peeler", "washed", "peeled", "Peel", true, 1.0f, 1,
                                400, "Hold E to crank. Turns washed potatoes into peeled ones.");
    peeler.sizeX = 1.0f; peeler.sizeZ = 1.0f;
    StationDef pot = machine("fry_pot", "Fry Pot", "farm/fry_pot", "peeled", "fries", "Fry", false, 8.0f, 5,
                             1200, "Fries peeled potatoes by itself. Bring them here and come back for the fries.");
    pot.sizeX = 1.2f; pot.sizeZ = 1.2f;

    // Den första automatiken: skopan gräver och trumman tvättar själv.
    StationDef scoop;
    scoop.id = "scoop"; scoop.name = "Potato Scoop"; scoop.model = "farm/scoop";
    scoop.kind = StationKind::Scoop; scoop.output = "potato"; scoop.verb = "Scoop";
    scoop.manual = false; scoop.workTime = 1.2f; scoop.batch = 1; scoop.inCap = 0; scoop.outCap = 20;
    scoop.cost = 2500; scoop.sizeX = 1.4f; scoop.sizeZ = 1.4f;
    scoop.desc = "Digs a potato out of the mountain every 1.2 s and drops it on a belt that starts at its chute.";
    StationDef drum = machine("wash_drum", "Wash Drum", "farm/wash_drum", "potato", "washed", "Wash", false, 2.4f, 3,
                              3500, "Washes 3 potatoes at a time by itself. Feed it with a belt.");
    drum.sizeX = 1.8f; drum.sizeZ = 1.2f;
    // Rullskalaren skalar själv: med den kan hela pommeslinjen gå utan en.
    StationDef roller = machine("roller_peeler", "Roller Peeler", "farm/roller_peeler", "washed", "peeled", "Peel", false, 3.0f, 5,
                                8000, "Peels 5 washed potatoes at a time on rough rollers. Feed it with a belt.");
    roller.sizeX = 2.2f; roller.sizeZ = 1.0f;
    // Chipslinjen: skäraren gör tunna skivor och fritösen steker dem medan ett
    // band drar dem genom oljan.
    StationDef slicer = machine("slicer", "Chip Slicer", "farm/slicer", "peeled", "slices", "Slice", false, 1.0f, 2,
                                25000, "Spins peeled potatoes against sharp blades and cuts them into thin slices.");
    slicer.sizeX = 1.3f; slicer.sizeZ = 1.0f;
    StationDef fryer = machine("chip_fryer", "Chip Fryer", "farm/chip_fryer", "slices", "chips", "Fry", false, 6.0f, 10,
                               40000, "A long pan of hot oil. Slices ride through it and come out as crispy chips.");
    fryer.sizeX = 2.8f; fryer.sizeZ = 1.1f;
    c.stations = {stand, tub, peeler, pot, scoop, drum, roller, slicer, fryer};

    // ------------------------------------------------------------ bygglistan
    // En sak i taget, i den här ordningen: nästa syns när den förra är köpt.
    c.shop = {{"wash_tub", -1}, {"peeler", -1}, {"fry_pot", -1}, {"belt", -1}, {"scoop", -1}, {"wash_drum", -1}, {"roller_peeler", -1},
              {"slicer", -1}, {"chip_fryer", -1}};

    // ------------------------------------------------------------ trädet
    c.branches = {{"Hands"}, {"Boots"}, {"Farm Stand"}, {"Washing"}, {"Peeling"}, {"Fries & Chips"}, {"Automation"}};
    c.upgrades = {
        up("bucket",      "Bucket",        10, 0, 0, {},              {carry(5)},       "Carry 5 things at once."),
        up("gloves",      "Work Gloves",   30, 0, 1, {"bucket"},      {pickSpeed(40)},  "Pick potatoes 40% faster."),
        up("sack",        "Sack",         180, 0, 2, {"gloves"},      {carry(10)},      "Carry 10 things at once."),
        up("wheelbarrow", "Wheelbarrow", 1500, 0, 3, {"sack", "rubber_boots"}, {carry(20)}, "Carry 20 things at once."),

        up("rubber_boots",  "Rubber Boots",  60, 1, 0, {},               {walk(20)}, "Walk 20% faster."),
        up("running_boots", "Running Boots", 700, 1, 1, {"rubber_boots"}, {walk(20)}, "Walk another 20% faster."),

        up("price_sign",   "Price Sign",    40, 2, 0, {},               {price(20)}, "Everything sells for 20% more."),
        up("bigger_stand", "Bigger Stand", 600, 2, 1, {"price_sign"},   {price(30)}, "Everything sells for another 30% more."),
        up("painted_sign", "Painted Sign", 3000, 2, 2, {"bigger_stand"}, {price(40)}, "Everything sells for another 40% more."),

        better("scrub_brush", "Scrub Brush", 150, 3, 0, "wash_tub", {}, {machineSpeed("wash_tub", 100)}, "Wash twice as fast."),
        better("sharp_blade", "Sharp Blade", 900, 4, 0, "peeler",   {}, {machineSpeed("peeler", 100)}, "Peel twice as fast."),
        better("water_jets",  "Water Jets", 20000, 4, 1, "roller_peeler", {}, {machineSpeed("roller_peeler", 100)},
               "Every roller peeler peels twice as fast."),
        better("big_pot",     "Big Pot",    2500, 5, 0, "fry_pot",  {}, {machineBatch("fry_pot", 8), machineSpeed("fry_pot", 50)},
               "Each fry pot holds 8 at once and fries 50% faster."),
        better("slicer_blades", "Slicer Blades", 50000, 5, 1, "slicer", {}, {machineSpeed("slicer", 100)},
               "Every chip slicer cuts twice as fast."),
        better("long_fryer",  "Longer Fryer", 80000, 5, 2, "chip_fryer", {"slicer_blades"}, {machineBatch("chip_fryer", 20)},
               "Every chip fryer holds 20 slices at once."),

        better("fast_belts",  "Fast Belts",  1200, 6, 0, "belt",  {},            {beltSpeed(50)}, "All belts run 50% faster."),
        better("big_scoop",   "Big Scoop",   5000, 6, 1, "scoop", {},            {machineSpeed("scoop", 100)}, "Every scoop digs twice as fast."),
    };

    // ------------------------------------------------------------ platser
    PlaceDef farm;
    farm.id = "farm"; farm.name = "The Farm";
    // Staketet står vid 25,5 m; spelaren och maskinerna håller sig innanför.
    farm.pileSize = 2000000; farm.yardHalf = 25.0f;
    farm.pileRadius = 8.0f; farm.pileHeight = 6.0f;
    // Ståndet i nordöstra hörnet, mot vägen till boningshuset. Man börjar bredvid.
    farm.standX = 21.5f; farm.standZ = -23.4f; farm.standRot = 0;
    farm.startX = 17.0f; farm.startZ = -18.5f;
    c.places = {farm};

    // ------------------------------------------------------------ mål
    // Ett i taget. Tidiga mål kommer tätt (var halv till var annan minut), senare
    // glesare, och de pekar mot nästa sak att köpa. Belöningen är liten jämfört
    // med vad man tjänar just då, så balansen ändras knappt.
    auto goal = [](const char* id, const char* text, GoalKind k, const char* ref, int64_t target, int reward) {
        GoalDef d;
        d.id = id; d.text = text; d.kind = k; d.ref = ref; d.target = target; d.reward = reward;
        return d;
    };
    c.goals = {
        goal("first_pick",  "Pick a potato from the mountain",     GoalKind::Pick,     "",            1,      1),
        goal("first_sale",  "Sell 5 potatoes at the Farm Stand",   GoalKind::Sell,     "",            5,      3),
        goal("bucket",      "Buy a Bucket (press Tab)",            GoalKind::Own,      "bucket",      1,      5),
        goal("sell30",      "Sell 30 potatoes",                    GoalKind::Sell,     "",           30,     10),
        goal("sign",        "Buy the Price Sign",                  GoalKind::Own,      "price_sign",  1,     10),
        goal("tub",         "Buy a Wash Tub (press B)",            GoalKind::Build,    "wash_tub",    1,     15),
        goal("washed",      "Sell 25 washed potatoes",             GoalKind::SellItem, "washed",     25,     25),
        goal("earn300",     "Earn 300 coins",                      GoalKind::Earn,     "",          300,     30),
        goal("peeler",      "Buy a Hand Peeler",                   GoalKind::Build,    "peeler",      1,     40),
        goal("peel30",      "Peel 30 potatoes",                    GoalKind::Make,     "peeled",     30,     60),
        goal("pot",         "Buy a Fry Pot",                       GoalKind::Build,    "fry_pot",     1,    100),
        goal("fries",       "Sell 40 Fries",                       GoalKind::SellItem, "fries",      40,    100),
        goal("belt",        "Lay a piece of conveyor belt",        GoalKind::Build,    "belt",        1,     30),
        goal("beltsell",    "Let a belt sell 50 things",           GoalKind::BeltSell, "",           50,    150),
        goal("scoop",       "Buy a Potato Scoop",                  GoalKind::Build,    "scoop",       1,    200),
        goal("scooped",     "Let the scoop dig 200 potatoes",      GoalKind::Scoop,    "",          200,    250),
        goal("drum",        "Buy a Wash Drum",                     GoalKind::Build,    "wash_drum",   1,    300),
        goal("earn25k",     "Earn 25,000 coins",                   GoalKind::Earn,     "",        25000,   1000),
        goal("roller",      "Buy a Roller Peeler",                 GoalKind::Build,    "roller_peeler", 1,    800),
        goal("fries1k",     "Make 1,000 fries",                    GoalKind::Make,     "fries",    1000,   3000),
        goal("earn100k",    "Earn 100,000 coins",                  GoalKind::Earn,     "",       100000,   2000),
        goal("slicer",      "Buy a Chip Slicer",                   GoalKind::Build,    "slicer",      1,   2500),
        goal("fryer",       "Buy a Chip Fryer",                    GoalKind::Build,    "chip_fryer",  1,   4000),
        goal("chips500",    "Sell 500 chips",                      GoalKind::SellItem, "chips",     500,  10000),
        goal("dig1",        "Dig 1% of the mountain away",         GoalKind::Dig,      "",        20000,   2000),
        goal("dig5",        "Dig 5% of the mountain away",         GoalKind::Dig,      "",       100000,   5000),
    };

    // ------------------------------------------------------------ konstiga potatisar
    auto find = [](const char* id, const char* name, FindFx fx, int a, int b, int weight, uint32_t color, const char* desc) {
        FindDef d;
        d.id = id; d.name = name; d.fx = fx; d.a = a; d.b = b; d.weight = weight; d.color = color; d.desc = desc;
        return d;
    };
    c.finds = {
        find("golden", "Golden Potato", FindFx::Coins,  45, 10, 50, 0xE0A228FF, "Worth a pile of coins!"),
        find("twin",   "Twin Potato",   FindFx::Twin,   30,  0, 20, 0x9BE07AFF, "Machines work twice as fast for 30 s."),
        find("lucky",  "Lucky Potato",  FindFx::Lucky,  90,  0, 15, 0xFF7FA8FF, "More odd potatoes for 90 s."),
        find("rocket", "Rocket Potato", FindFx::Rocket, 60, 45, 15, 0x7FC8FFFF, "You run 60% faster for 45 s."),
    };

    c.tips = {
        "Walk up to the mountain and press E to pick a potato.",
        "Bring the potato to the Farm Stand in the corner by the house and press E to sell it.",
        "Press Tab to buy upgrades.",
        "Hold E at the mountain to keep picking.",
        "Press B to buy and place machines. Hold E at a machine to work it.",
        "Each click buys one piece of belt. The next piece starts where the last one ends.",
        "A belt that ends at the Farm Stand sells everything it brings.",
        "Press E at a belt to put what you carry on it.",
        "A belt that starts at a machine takes what the machine makes. Run the belt through your machines.",
        "Press X in build mode to take a belt piece away.",
    };

    // ------------------------------------------------------------ slå upp referenser
    for (auto& s : c.stations) {
        s.inputIdx = c.itemIndex(s.input);
        s.outputIdx = c.itemIndex(s.output);
    }
    for (auto& e : c.shop) e.station = e.id == "belt" ? -1 : c.stationIndex(e.id);
    for (auto& gd : c.goals) {
        switch (gd.kind) {
            case GoalKind::SellItem: case GoalKind::Make: gd.refIdx = c.itemIndex(gd.ref); break;
            case GoalKind::Own: gd.refIdx = c.upgradeIndex(gd.ref); break;
            case GoalKind::Build: gd.refIdx = c.shopIndex(gd.ref); break;
            default: gd.refIdx = -1; break;
        }
    }
    for (auto& u : c.upgrades) {
        u.reqIdx.clear();
        for (auto& r : u.needs) u.reqIdx.push_back(c.upgradeIndex(r));
        u.builtIdx.clear();
        for (auto& b : u.needsBuilt) u.builtIdx.push_back(c.shopIndex(b));
        for (auto& e : u.effects)
            if (!e.ref.empty()) e.refIdx = c.stationIndex(e.ref);
    }
    return c;
}

const Content& content() {
    static const Content c = build();
    return c;
}

template <class T>
static int findId(const std::vector<T>& v, const std::string& id) {
    for (size_t i = 0; i < v.size(); i++)
        if (v[i].id == id) return (int)i;
    return -1;
}

int Content::itemIndex(const std::string& id) const { return findId(items, id); }
int Content::upgradeIndex(const std::string& id) const { return findId(upgrades, id); }
int Content::stationIndex(const std::string& id) const { return findId(stations, id); }
int Content::shopIndex(const std::string& id) const { return findId(shop, id); }
int Content::findIndex(const std::string& id) const { return findId(finds, id); }

// Kenney-modeller som ska laddas. Modeller som börjar med "farm/" ritas med kod.
std::vector<std::string> Content::allModels() const {
    std::set<std::string> m;
    for (auto& s : stations)
        if (s.model.rfind("farm/", 0) != 0) m.insert(s.model);
    return std::vector<std::string>(m.begin(), m.end());
}

std::vector<std::string> validateContent() {
    const Content& c = content();
    std::vector<std::string> err;
    auto dupCheck = [&](const char* what, auto& v) {
        std::set<std::string> seen;
        for (auto& x : v) {
            if (x.id.empty()) err.push_back(std::string(what) + ": tomt id");
            if (!seen.insert(x.id).second) err.push_back(std::string(what) + ": dubblett " + x.id);
        }
    };
    dupCheck("sak", c.items);
    dupCheck("uppgradering", c.upgrades);
    dupCheck("station", c.stations);

    for (auto& it : c.items) {
        if (it.value <= 0) err.push_back("sak " + it.id + ": värdet måste vara > 0");
        if (it.name.empty() || it.plural.empty()) err.push_back("sak " + it.id + ": saknar namn");
    }
    for (size_t i = 0; i < c.upgrades.size(); i++) {
        auto& u = c.upgrades[i];
        for (size_t k = 0; k < u.reqIdx.size(); k++) {
            int r = u.reqIdx[k];
            if (r < 0) err.push_back("uppgradering " + u.id + ": okänt krav " + u.needs[k]);
            else if (r == (int)i) err.push_back("uppgradering " + u.id + ": kräver sig själv");
            else if (!u.comingLater && c.upgrades[r].comingLater)
                err.push_back("uppgradering " + u.id + ": kräver något som inte finns än");
            else if (c.upgrades[r].row >= u.row)
                err.push_back("uppgradering " + u.id + ": kravet " + u.needs[k] + " måste ligga på en rad ovanför");
        }
        for (size_t k = 0; k < u.builtIdx.size(); k++)
            if (u.builtIdx[k] < 0) err.push_back("uppgradering " + u.id + ": okänd sak i bygglistan " + u.needsBuilt[k]);
        for (auto& e : u.effects) {
            bool needsRef = e.kind == UpFx::MachineSpeed || e.kind == UpFx::MachineBatch;
            if (needsRef && e.refIdx < 0) err.push_back("uppgradering " + u.id + ": okänd maskin " + e.ref);
            if (needsRef && e.refIdx >= 0 && c.stations[e.refIdx].kind == StationKind::Stand)
                err.push_back("uppgradering " + u.id + ": " + e.ref + " är ingen maskin");
            if (e.kind == UpFx::MachineBatch && e.refIdx >= 0 && c.stations[e.refIdx].kind != StationKind::Machine)
                err.push_back("uppgradering " + u.id + ": bara maskiner kan ta fler samtidigt");
            if (e.kind != UpFx::Carry && e.a <= 0) err.push_back("uppgradering " + u.id + ": effekten måste vara > 0");
        }
        if (!u.comingLater && u.cost <= 0) err.push_back("uppgradering " + u.id + ": pris måste vara > 0");
        if (u.col < 0 || u.col >= (int)c.branches.size()) err.push_back("uppgradering " + u.id + ": kolumn utanför trädet");
    }
    // Inga cykler i trädet: varje uppgradering måste gå att nå.
    {
        std::vector<int> state(c.upgrades.size(), 0); // 0 = okänd, 1 = besöks, 2 = klar
        std::function<bool(int)> visit;
        visit = [&](int i) -> bool {
            if (state[i] == 2) return true;
            if (state[i] == 1) return false;
            state[i] = 1;
            for (int r : c.upgrades[i].reqIdx)
                if (r >= 0 && !visit(r)) return false;
            state[i] = 2;
            return true;
        };
        for (size_t i = 0; i < c.upgrades.size(); i++)
            if (!visit((int)i)) { err.push_back("uppgraderingsträdet har en cykel vid " + c.upgrades[i].id); break; }
    }
    // Två uppgraderingar får inte ligga på samma plats i trädet.
    {
        std::set<std::pair<int, int>> cells;
        for (auto& u : c.upgrades)
            if (!cells.insert({u.col, u.row}).second) err.push_back("uppgradering " + u.id + ": krockar med en annan i trädet");
    }
    // Bygglistan: varje sak som går att bygga finns där exakt en gång, och bandet med.
    {
        std::set<int> inShop;
        int beltsInShop = 0;
        for (auto& e : c.shop) {
            if (e.id == "belt") { beltsInShop++; continue; }
            if (e.station < 0) { err.push_back("bygglistan: okänd sak " + e.id); continue; }
            if (c.stations[e.station].kind == StationKind::Stand) err.push_back("bygglistan: ståndet går inte att köpa");
            inShop.insert(e.station);
        }
        if (beltsInShop != 1) err.push_back("bygglistan: bandet ska finnas en gång");
        for (size_t i = 0; i < c.stations.size(); i++)
            if (c.stations[i].kind != StationKind::Stand && !inShop.count((int)i))
                err.push_back("station " + c.stations[i].id + ": finns inte i bygglistan");
    }
    dupCheck("konstig potatis", c.finds);
    {
        int total = 0;
        for (auto& f : c.finds) {
            if (f.weight <= 0 || f.a <= 0 || f.b < 0) err.push_back("konstig potatis " + f.id + ": ogiltiga värden");
            total += std::max(0, f.weight);
        }
        if (c.finds.empty() || total <= 0) err.push_back("det finns inga konstiga potatisar");
    }
    // Mål: kända referenser, positiva mål och belöningar, unika id.
    dupCheck("mål", c.goals);
    for (auto& gd : c.goals) {
        bool needsRef = gd.kind == GoalKind::SellItem || gd.kind == GoalKind::Make || gd.kind == GoalKind::Own ||
                        gd.kind == GoalKind::Build;
        if (needsRef && gd.refIdx < 0) err.push_back("mål " + gd.id + ": okänd referens " + gd.ref);
        if (gd.target <= 0 || gd.reward < 0) err.push_back("mål " + gd.id + ": ogiltigt mål eller belöning");
        if (gd.text.empty()) err.push_back("mål " + gd.id + ": saknar text");
        if (gd.kind == GoalKind::Dig && !c.places.empty() && gd.target >= c.places[0].pileSize)
            err.push_back("mål " + gd.id + ": större än berget");
    }
    int stands = 0;
    for (auto& s : c.stations) {
        if (s.sizeX <= 0 || s.sizeZ <= 0) err.push_back("station " + s.id + ": ogiltig storlek");
        if (s.kind == StationKind::Stand) { stands++; continue; }
        if (s.cost <= 0 || s.costStepPct < 0) err.push_back("station " + s.id + ": ogiltigt pris");
        if (s.kind == StationKind::Scoop) {
            if (s.outputIdx != 0) err.push_back("skopa " + s.id + ": ska ge råpotatis");
            if (!s.input.empty()) err.push_back("skopa " + s.id + ": tar inget in");
            if (s.workTime <= 0 || s.batch != 1 || s.outCap <= 0) err.push_back("skopa " + s.id + ": ogiltiga värden");
            continue;
        }
        if (s.inputIdx < 0) err.push_back("maskin " + s.id + ": okänd sak in " + s.input);
        if (s.outputIdx < 0) err.push_back("maskin " + s.id + ": okänd sak ut " + s.output);
        if (s.inputIdx >= 0 && s.inputIdx == s.outputIdx) err.push_back("maskin " + s.id + ": gör samma sak som den tar");
        if (s.workTime <= 0 || s.batch <= 0 || s.inCap <= 0 || s.outCap <= 0) err.push_back("maskin " + s.id + ": ogiltiga värden");
        if (s.verb.empty()) err.push_back("maskin " + s.id + ": saknar verb");
    }
    if (stands != 1 || c.stationIndex("stand") < 0) err.push_back("det ska finnas exakt ett gårdsstånd med id stand");
    // Varje sak utom råpotatisen ska gå att göra.
    for (size_t i = 1; i < c.items.size(); i++) {
        bool made = false;
        for (auto& s : c.stations) made |= s.outputIdx == (int)i;
        if (!made) err.push_back("sak " + c.items[i].id + ": ingen maskin gör den");
    }
    if (c.itemIndex("potato") != 0) err.push_back("potato måste vara första saken");
    for (auto& p : c.places) {
        if (p.pileSize <= 0) err.push_back("plats " + p.id + ": berget måste ha potatis");
        if (p.pileRadius + 4.0f > p.yardHalf) err.push_back("plats " + p.id + ": berget är för stort för gården");
        // Ståndet ska rymmas innanför staketet och inte stå i berget.
        int st = c.stationIndex("stand");
        if (st >= 0) {
            const StationDef& d = c.stations[st];
            bool turned = p.standRot % 2 == 1;
            float hx = (turned ? d.sizeZ : d.sizeX) / 2, hz = (turned ? d.sizeX : d.sizeZ) / 2;
            float lim = p.yardHalf - 0.4f;
            if (std::fabs(p.standX) + hx > lim || std::fabs(p.standZ) + hz > lim) err.push_back("plats " + p.id + ": ståndet står utanför staketet");
            if (std::sqrt(p.standX * p.standX + p.standZ * p.standZ) < p.pileRadius + 2.0f) err.push_back("plats " + p.id + ": ståndet står i berget");
        }
        if (std::fabs(p.startX) > p.yardHalf || std::fabs(p.startZ) > p.yardHalf) err.push_back("plats " + p.id + ": man börjar utanför gården");
    }
    if (c.places.empty()) err.push_back("det finns inga platser");
    return err;
}

} // namespace sk
