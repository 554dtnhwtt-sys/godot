// Datatabeller för Skrothögen. Lägg till nytt innehåll här och kör `make test`.
#include "content.h"

#include <algorithm>
#include <functional>
#include <set>

namespace sk {

static UpEffect carry(int n) { return {UpFx::Carry, n, "", -1}; }
static UpEffect speed(int pct) { return {UpFx::Speed, pct, "", -1}; }
static UpEffect smelt(int pct) { return {UpFx::SmeltSpeed, pct, "", -1}; }
static UpEffect slots(int n) { return {UpFx::FurnaceSlots, n, "", -1}; }
static UpEffect price(int pct) { return {UpFx::Price, pct, "", -1}; }
static UpEffect unlockBuild(const char* station) { return {UpFx::UnlockBuild, 0, station, -1}; }

static UpgradeDef up(const char* id, const char* name, int cost, int col, int row,
                     std::vector<std::string> req, std::vector<UpEffect> fx, const char* desc) {
    UpgradeDef u;
    u.id = id; u.name = name; u.cost = cost; u.col = col; u.row = row;
    u.needs = std::move(req); u.effects = std::move(fx); u.desc = desc;
    return u;
}

static UpgradeDef later(const char* id, const char* name, int col, int row,
                        std::vector<std::string> req, const char* desc) {
    UpgradeDef u = up(id, name, 0, col, row, std::move(req), {}, desc);
    u.comingLater = true;
    return u;
}

static Content build() {
    Content c;

    // ------------------------------------------------------------ tackor
    c.ingots = {
        {"aluminium", "Aluminiumtacka", 3, 0xC9D1D9FF},
        {"jarn",      "Järntacka",      5, 0x6B7280FF},
        {"koppar",    "Koppartacka",    8, 0xD9773BFF},
        {"massing",   "Mässingstacka", 14, 0xE8C547FF},
    };

    // ------------------------------------------------------------ skrot
    //            id            namn              modell            skala tacka       st  tid  vikt  färgton
    auto S = [](const char* id, const char* name, const char* model, float scale, const char* ingot,
                int count, float t, int weight, uint32_t tint) {
        ScrapDef s;
        s.id = id; s.name = name; s.model = model; s.scale = scale; s.ingot = ingot;
        s.ingotCount = count; s.smeltTime = t; s.weight = weight; s.tint = tint;
        return s;
    };
    c.scrap = {
        S("platlada",  "Plåtlåda",      "box-small",       0.70f, "aluminium", 1, 3.0f, 30, 0xC8B8A8FF),
        S("kugghjul",  "Kugghjul",      "cog-a",           0.55f, "jarn",      1, 3.5f, 26, 0xB89A86FF),
        S("rorbit",    "Rörbit",        "pipe-large",      0.42f, "jarn",      1, 4.0f, 18, 0xA89080FF),
        S("kolv",      "Kolv",          "piston-round",    0.42f, "koppar",    1, 5.0f, 12, 0xD0A080FF),
        S("skarm",     "Trasig skärm",  "screen-small",    0.60f, "koppar",    2, 6.5f,  7, 0xB0A8B8FF),
        S("spak",      "Spak",          "lever-single",    0.80f, "massing",   1, 4.5f,  5, 0xE0C890FF),
        S("robot",     "Gammal robot",  "oopi",            0.90f, "massing",   2, 8.0f,  2, 0xE8D8C8FF),
    };

    // ------------------------------------------------------------ stationer
    StationDef ugn;
    ugn.id = "ugn"; ugn.name = "Ugn"; ugn.model = "machine";
    ugn.kind = StationKind::Furnace; ugn.cost = 90; ugn.costStepPct = 70;
    ugn.sizeX = 1.2f; ugn.sizeZ = 1.5f; ugn.unlock = "extra_ugn";
    ugn.desc = "Smälter skrot till tackor. Lägg i skrot och hämta tackorna när de är klara.";
    StationDef salj;
    salj.id = "saljlada"; salj.name = "Säljlåda"; salj.model = "hopper-square";
    salj.kind = StationKind::SellBox; salj.cost = 45; salj.costStepPct = 60;
    salj.sizeX = 1.12f; salj.sizeZ = 1.12f; salj.unlock = "extra_saljlada";
    salj.desc = "Släpp tackorna här så får du betalt direkt.";
    c.stations = {ugn, salj};

    // ------------------------------------------------------------ trädet
    c.branches = {{"Bära"}, {"Gå"}, {"Ugn"}, {"Sälja"}, {"Automatik"}};
    c.upgrades = {
        up("handskar",  "Arbetshandskar", 12, 0, 0, {},            {carry(2)},  "Du kan bära 2 saker."),
        up("ryggsack",  "Ryggsäck",       70, 0, 1, {"handskar"},  {carry(4)},  "Du kan bära 4 saker."),
        up("skottkarra","Skottkärra",    220, 0, 2, {"ryggsack", "loparskor"}, {carry(8)}, "Du kan bära 8 saker."),

        up("skor",      "Snabba skor",    20, 1, 0, {},            {speed(20)}, "Du går 20 % snabbare."),
        up("loparskor", "Löparskor",     110, 1, 1, {"skor"},      {speed(20)}, "Du går ytterligare 20 % snabbare."),

        up("balg",      "Bälg",           25, 2, 0, {},            {smelt(35)}, "Ugnarna smälter 35 % snabbare."),
        up("dubbelugn", "Dubbelugn",      60, 2, 1, {"balg"},      {slots(2)},  "Varje ugn har plats för 2 saker samtidigt."),
        up("extra_ugn", "Fler ugnar",     90, 2, 2, {"dubbelugn"}, {unlockBuild("ugn")}, "Du kan köpa fler ugnar och placera dem var du vill (B)."),
        up("masugn",    "Masugn",        300, 2, 3, {"extra_ugn"}, {slots(3), smelt(35)}, "3 platser per ugn och 35 % snabbare."),

        up("skylt",     "Säljskylt",      35, 3, 0, {},            {price(20)}, "Tackorna säljs för 20 % mer."),
        up("extra_saljlada", "Fler säljlådor", 50, 3, 1, {"skylt"}, {unlockBuild("saljlada")}, "Du kan köpa fler säljlådor och placera dem var du vill (B)."),
        up("marknad",   "Marknadsstånd", 180, 3, 2, {"extra_saljlada"}, {price(30)}, "Tackorna säljs för ytterligare 30 % mer."),

        later("gripklo", "Gripklo", 4, 0, {}, "Lyfter skrot från högen åt dig. Kommer i nästa steg."),
        later("band",    "Band",    4, 1, {"gripklo"}, "För saker mellan maskinerna. Kommer i nästa steg."),
        later("verkstad","Verkstad",4, 2, {"band"}, "Gör tackor till saker som säljs för mer. Kommer i nästa steg."),
    };

    // ------------------------------------------------------------ platser
    PlaceDef bakgard;
    bakgard.id = "bakgarden"; bakgard.name = "Bakgården";
    // Staketet står vid 25,5 m; spelaren och stationerna håller sig innanför.
    bakgard.pileSize = 240; bakgard.yardHalf = 25.0f;
    bakgard.pileRadius = 8.0f; bakgard.pileHeight = 6.0f;
    c.places = {bakgard};

    c.tips = {
        "Gå fram till skrothögen och tryck E för att plocka en sak.",
        "Bär skrotet till ugnen och tryck E för att lägga i det.",
        "När tackan är klar: tryck E vid ugnen för att ta den.",
        "Släpp tackan i säljlådan (E) och få betalt.",
        "Tryck Tab för att köpa uppgraderingar.",
        "Tryck B för att bygga eller flytta ugnar och säljlådor.",
    };

    // ------------------------------------------------------------ slå upp referenser
    for (auto& s : c.scrap) s.ingotIdx = c.ingotIndex(s.ingot);
    for (auto& u : c.upgrades) {
        u.reqIdx.clear();
        for (auto& r : u.needs) u.reqIdx.push_back(c.upgradeIndex(r));
        for (auto& e : u.effects)
            if (e.kind == UpFx::UnlockBuild) e.refIdx = c.stationIndex(e.ref);
    }
    for (auto& s : c.stations) s.unlockIdx = c.upgradeIndex(s.unlock);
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

int Content::ingotIndex(const std::string& id) const { return findId(ingots, id); }
int Content::scrapIndex(const std::string& id) const { return findId(scrap, id); }
int Content::upgradeIndex(const std::string& id) const { return findId(upgrades, id); }
int Content::stationIndex(const std::string& id) const { return findId(stations, id); }

std::vector<std::string> Content::allModels() const {
    std::set<std::string> m;
    for (auto& s : scrap) m.insert(s.model);
    for (auto& s : stations) m.insert(s.model);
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
    dupCheck("tacka", c.ingots);
    dupCheck("skrot", c.scrap);
    dupCheck("uppgradering", c.upgrades);
    dupCheck("station", c.stations);

    for (auto& s : c.scrap) {
        if (s.ingotIdx < 0) err.push_back("skrot " + s.id + ": okänd tacka " + s.ingot);
        if (s.weight <= 0) err.push_back("skrot " + s.id + ": vikt måste vara > 0");
        if (s.smeltTime <= 0) err.push_back("skrot " + s.id + ": smälttid måste vara > 0");
        if (s.ingotCount <= 0) err.push_back("skrot " + s.id + ": antal tackor måste vara > 0");
        if (s.model.empty()) err.push_back("skrot " + s.id + ": saknar modell");
    }
    for (size_t i = 0; i < c.upgrades.size(); i++) {
        auto& u = c.upgrades[i];
        for (size_t k = 0; k < u.reqIdx.size(); k++) {
            int r = u.reqIdx[k];
            if (r < 0) err.push_back("uppgradering " + u.id + ": okänt krav " + u.needs[k]);
            else if (r == (int)i) err.push_back("uppgradering " + u.id + ": kräver sig själv");
            else if (!u.comingLater && c.upgrades[r].comingLater)
                err.push_back("uppgradering " + u.id + ": kräver något som inte finns än");
        }
        for (auto& e : u.effects)
            if (e.kind == UpFx::UnlockBuild && e.refIdx < 0)
                err.push_back("uppgradering " + u.id + ": okänd station " + e.ref);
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
    for (auto& s : c.stations) {
        if (s.unlockIdx < 0) err.push_back("station " + s.id + ": okänd upplåsning " + s.unlock);
        if (s.sizeX <= 0 || s.sizeZ <= 0) err.push_back("station " + s.id + ": ogiltig storlek");
    }
    if (c.stationIndex("ugn") < 0 || c.stationIndex("saljlada") < 0)
        err.push_back("stationerna ugn och saljlada måste finnas");
    for (auto& p : c.places) {
        if (p.pileSize <= 0) err.push_back("plats " + p.id + ": högen måste ha saker");
        if (p.pileRadius + 4.0f > p.yardHalf) err.push_back("plats " + p.id + ": högen är för stor för gården");
    }
    if (c.places.empty()) err.push_back("det finns inga platser");
    return err;
}

} // namespace sk
