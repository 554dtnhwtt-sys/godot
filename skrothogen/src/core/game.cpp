// Spellogiken för Potato Mountain. Text som syns i spelet är på engelska.
#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace sk {

static void emit(Game& g, Msg m, int a, int station, std::string text, int belt = -1, int item = -1, float pos = 0) {
    GameEvent e;
    e.msg = m; e.a = a; e.station = station; e.text = std::move(text);
    e.belt = belt; e.item = item; e.pos = pos;
    g.events.push_back(std::move(e));
    if (g.events.size() > 200) g.events.erase(g.events.begin(), g.events.begin() + 100);
}

const PlaceDef& placeOf(const Game& g) {
    const Content& c = content();
    int p = (g.place >= 0 && g.place < (int)c.places.size()) ? g.place : 0;
    return c.places[p];
}

static const StationDef& defOf(int def) {
    const Content& c = content();
    return c.stations[(def >= 0 && def < (int)c.stations.size()) ? def : 0];
}

static bool isMachine(const Game& g, int st) {
    return st >= 0 && st < (int)g.stations.size() && defOf(g.stations[st].def).kind == StationKind::Machine;
}

static StationKind kindOf(const Game& g, int st) { return defOf(g.stations[st].def).kind; }

// Maskiner och skopor har ett lager med färdiga saker.
static bool hasOutput(const Game& g, int st) {
    if (st < 0 || st >= (int)g.stations.size()) return false;
    StationKind k = defOf(g.stations[st].def).kind;
    return k == StationKind::Machine || k == StationKind::Scoop;
}

// ------------------------------------------------------------ geometri på marken
static float distToBox(float px, float pz, float cx, float cz, float hx, float hz) {
    float dx = std::max(0.0f, std::fabs(px - cx) - hx);
    float dz = std::max(0.0f, std::fabs(pz - cz) - hz);
    return std::sqrt(dx * dx + dz * dz);
}

static float distPointSeg(float px, float pz, float ax, float az, float bx, float bz, float* tOut = nullptr) {
    float dx = bx - ax, dz = bz - az;
    float l2 = dx * dx + dz * dz;
    float t = l2 > 1e-9f ? ((px - ax) * dx + (pz - az) * dz) / l2 : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    if (tOut) *tOut = t;
    float qx = ax + t * dx - px, qz = az + t * dz - pz;
    return std::sqrt(qx * qx + qz * qz);
}

// Går sträckan genom lådan? (Liang–Barsky)
static bool segHitsBox(float ax, float az, float bx, float bz, float cx, float cz, float hx, float hz) {
    float t0 = 0.0f, t1 = 1.0f;
    const float p[2] = {ax, az}, d[2] = {bx - ax, bz - az};
    const float lo[2] = {cx - hx, cz - hz}, hi[2] = {cx + hx, cz + hz};
    for (int i = 0; i < 2; i++) {
        if (std::fabs(d[i]) < 1e-9f) {
            if (p[i] < lo[i] || p[i] > hi[i]) return false;
            continue;
        }
        float ta = (lo[i] - p[i]) / d[i], tb = (hi[i] - p[i]) / d[i];
        if (ta > tb) std::swap(ta, tb);
        t0 = std::max(t0, ta);
        t1 = std::min(t1, tb);
        if (t0 > t1) return false;
    }
    return true;
}

static float segToBox(float ax, float az, float bx, float bz, float cx, float cz, float hx, float hz) {
    if (segHitsBox(ax, az, bx, bz, cx, cz, hx, hz)) return 0.0f;
    float d = std::min(distToBox(ax, az, cx, cz, hx, hz), distToBox(bx, bz, cx, cz, hx, hz));
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            d = std::min(d, distPointSeg(cx + sx * hx, cz + sz * hz, ax, az, bx, bz));
    return d;
}

static float segToSeg(float ax, float az, float bx, float bz, float cx, float cz, float dx, float dz) {
    auto orient = [](float px, float pz, float qx, float qz, float rx, float rz) {
        return (qx - px) * (rz - pz) - (qz - pz) * (rx - px);
    };
    float o1 = orient(ax, az, bx, bz, cx, cz), o2 = orient(ax, az, bx, bz, dx, dz);
    float o3 = orient(cx, cz, dx, dz, ax, az), o4 = orient(cx, cz, dx, dz, bx, bz);
    if (o1 * o2 < 0.0f && o3 * o4 < 0.0f) return 0.0f;
    return std::min(std::min(distPointSeg(ax, az, cx, cz, dx, dz), distPointSeg(bx, bz, cx, cz, dx, dz)),
                    std::min(distPointSeg(cx, cz, ax, az, bx, bz), distPointSeg(dx, dz, ax, az, bx, bz)));
}

// ------------------------------------------------------------ berget
float pileShell(const Game& g) {
    if (g.pileTotal <= 0 || g.pileLeft <= 0) return 0.0f;
    // Det är volymen som minskar, så storleken följer kubroten.
    return (float)std::cbrt((double)g.pileLeft / (double)g.pileTotal);
}

static void updateFootprint(Game& g) {
    const PlaceDef& p = placeOf(g);
    g.pileFootprint = g.pileLeft > 0 ? std::max(0.6f, pileShell(g) * p.pileRadius + 0.25f) : 0.0f;
}

// Tar en potatis ur berget. Den som tar den sista får se slutet.
static bool takeFromPile(Game& g) {
    if (g.pileLeft <= 0) return false;
    g.pileLeft--;
    updateFootprint(g);
    if (g.pileLeft <= 0 && !g.cleared) {
        g.cleared = true;
        g.stats.clearedAt = g.stats.time;
        emit(g, Msg::Cleared, 0, -1, "The mountain is gone!");
    }
    return true;
}

void newGame(Game& g, uint64_t seed, int place, int64_t pileSize) {
    const Content& c = content();
    g = Game();
    g.seed = seed;
    g.place = place;
    g.rng.reseed(seed);

    const PlaceDef& p = placeOf(g);
    g.pileTotal = pileSize > 0 ? pileSize : p.pileSize;
    g.pileLeft = g.pileTotal;
    updateFootprint(g);

    // Man börjar söder om berget och tittar mot det, med ståndet snett framför.
    g.px = p.startX;
    g.pz = p.startZ;
    g.yaw = 0.0f;
    g.money = 0;
    g.stats.soldBy.assign(c.items.size(), 0);
    g.stats.madeBy.assign(c.items.size(), 0);
    g.owned.assign(c.upgrades.size(), 0);
    g.bought.assign(c.stations.size(), 0);
    g.speedPct.assign(c.stations.size(), 0);
    g.batch.assign(c.stations.size(), 0);
    for (size_t i = 0; i < c.stations.size(); i++) g.batch[i] = c.stations[i].batch;

    Station stand;
    stand.def = c.stationIndex("stand");
    stand.x = p.standX;
    stand.z = p.standZ;
    stand.rot = p.standRot;
    g.stations.push_back(stand);
}

// ------------------------------------------------------------ frågor
static int rocketPct(const Game& g) {
    if (g.rocketTime <= 0) return 0;
    int i = content().findIndex("rocket");
    return i >= 0 ? content().finds[i].a : 0;
}
float walkSpeed(const Game& g) { return BASE_SPEED * (1.0f + (g.walkPct + rocketPct(g)) / 100.0f); }
float pickInterval(const Game& g) { return PICK_COOLDOWN / (1.0f + g.pickPct / 100.0f); }

static double priceFactor(const Game& g) { return (100.0 + g.pricePct) / 100.0; }

int sellPrice(const Game& g, int item) {
    const Content& c = content();
    if (item < 0 || item >= (int)c.items.size()) return 0;
    return (int)std::floor(c.items[item].value * priceFactor(g) + 1e-9);
}

float workTime(const Game& g, int def) {
    const StationDef& d = defOf(def);
    int pct = (def >= 0 && def < (int)g.speedPct.size()) ? g.speedPct[def] : 0;
    return d.workTime / (1.0f + pct / 100.0f);
}

int machineBatch(const Game& g, int def) {
    if (def >= 0 && def < (int)g.batch.size()) return std::max(1, g.batch[def]);
    return std::max(1, defOf(def).batch);
}

int carriedCount(const Game& g, int item) {
    int n = 0;
    for (int it : g.carried) if (it == item) n++;
    return n;
}

static double carriedBase(const Game& g) {
    const Content& c = content();
    double v = 0;
    for (int it : g.carried)
        if (it >= 0 && it < (int)c.items.size()) v += c.items[it].value;
    return v;
}

// Mynten för allt man bär. Bråkdelar sparas till nästa försäljning, så att
// prishöjningarna märks även på en potatis i taget.
static double carriedExact(const Game& g) { return carriedBase(g) * priceFactor(g) + g.moneyFrac; }
int64_t carriedValue(const Game& g) { return (int64_t)std::floor(carriedExact(g) + 1e-9); }

float cleanFraction(const Game& g) {
    if (g.pileTotal <= 0) return 1.0f;
    return 1.0f - (float)((double)g.pileLeft / (double)g.pileTotal);
}

int64_t pileLeft(const Game& g) { return g.pileLeft; }

int standIndex(const Game& g) {
    for (size_t i = 0; i < g.stations.size(); i++)
        if (defOf(g.stations[i].def).kind == StationKind::Stand) return (int)i;
    return -1;
}

void stationHalf(int def, int rot, float& hx, float& hz) {
    const StationDef& d = defOf(def);
    hx = d.sizeX * 0.5f;
    hz = d.sizeZ * 0.5f;
    if (rot & 1) std::swap(hx, hz);
}

float distanceTo(const Game& g, Target t) {
    if (t.kind == TargetKind::Pile) {
        if (g.pileLeft <= 0) return 1e9f;
        return std::max(0.0f, std::sqrt(g.px * g.px + g.pz * g.pz) - g.pileFootprint);
    }
    if (t.kind == TargetKind::Station && t.index >= 0 && t.index < (int)g.stations.size()) {
        const Station& s = g.stations[t.index];
        float hx, hz;
        stationHalf(s.def, s.rot, hx, hz);
        return distToBox(g.px, g.pz, s.x, s.z, hx, hz);
    }
    if (t.kind == TargetKind::Belt) return beltDistance(g, t.index);
    if (t.kind == TargetKind::Find) {
        if (g.find.def < 0) return 1e9f;
        float dx = g.px - g.find.x, dz = g.pz - g.find.z;
        // Räknas som REACH-avstånd: man når den från FIND_REACH meter.
        return std::max(0.0f, std::sqrt(dx * dx + dz * dz) - (FIND_REACH - REACH));
    }
    return 1e9f;
}

float beltDistance(const Game& g, int bi) {
    if (bi < 0 || bi >= (int)g.belts.size()) return 1e9f;
    const Belt& b = g.belts[bi];
    return std::max(0.0f, distPointSeg(g.px, g.pz, b.ax, b.az, b.bx, b.bz) - BELT_HALF);
}

bool inReach(const Game& g, Target t) { return distanceTo(g, t) <= REACH; }

std::string itemName(int item, int count) {
    const Content& c = content();
    if (item < 0 || item >= (int)c.items.size()) return "";
    const ItemDef& d = c.items[item];
    if (count == 1) return d.name;
    return std::to_string(count) + " " + d.plural;
}

bool canWork(const Game& g, int st) {
    if (!isMachine(g, st)) return false;
    const Station& s = g.stations[st];
    const StationDef& d = defOf(s.def);
    if (!d.manual || !inReach(g, {TargetKind::Station, st})) return false;
    return (s.in > 0 || !s.jobs.empty()) && s.out < d.outCap;
}

std::string prompt(const Game& g, Target t) {
    const Content& c = content();
    char buf[160];
    int space = g.capacity - (int)g.carried.size();
    if (t.kind == TargetKind::Pile) {
        if (g.pileLeft <= 0) return "The mountain is gone!";
        if (space <= 0) {
            std::snprintf(buf, sizeof buf, "Hands full (%d/%d)", (int)g.carried.size(), g.capacity);
            return buf;
        }
        return g.capacity > 1 ? "E: Pick potatoes (hold)" : "E: Pick a potato";
    }
    if (t.kind == TargetKind::Find) {
        if (g.find.def < 0) return "";
        return "E: Take the " + c.finds[g.find.def].name;
    }
    if (t.kind == TargetKind::Belt) {
        if (t.index < 0 || t.index >= (int)g.belts.size()) return "";
        if (g.carried.empty()) return "Conveyor Belt: bring something to put on it";
        bool same = std::all_of(g.carried.begin(), g.carried.end(), [&](int it) { return it == g.carried[0]; });
        std::string what = same ? itemName(g.carried[0], (int)g.carried.size()) : std::to_string(g.carried.size()) + " things";
        std::snprintf(buf, sizeof buf, "E: Put %s on the belt", what.c_str());
        return buf;
    }
    if (t.kind != TargetKind::Station || t.index < 0 || t.index >= (int)g.stations.size()) return "";
    const Station& s = g.stations[t.index];
    const StationDef& d = defOf(s.def);
    if (d.kind == StationKind::Scoop) {
        if (s.out > 0 && space > 0) {
            std::snprintf(buf, sizeof buf, "E: Take %s", itemName(d.outputIdx, std::min(space, s.out)).c_str());
            return buf;
        }
        if (s.out > 0) return "Hands full";
        if (g.pileLeft <= 0) return "Potato Scoop: the mountain is gone";
        if (!scoopReaches(g, t.index)) return "Potato Scoop: too far from the mountain. Move it closer.";
        return "Potato Scoop: scooping...";
    }
    if (d.kind == StationKind::Stand) {
        if (g.carried.empty()) return "Farm Stand: bring something to sell";
        bool same = std::all_of(g.carried.begin(), g.carried.end(), [&](int it) { return it == g.carried[0]; });
        std::string what = same ? itemName(g.carried[0], (int)g.carried.size())
                                : std::to_string(g.carried.size()) + " things";
        std::snprintf(buf, sizeof buf, "E: Sell %s (+%lld)", what.c_str(), (long long)carriedValue(g));
        return buf;
    }
    int held = carriedCount(g, d.inputIdx);
    int room = d.inCap - s.in;
    if (held > 0 && room > 0) {
        std::snprintf(buf, sizeof buf, "E: Put in %s", itemName(d.inputIdx, std::min(held, room)).c_str());
        return buf;
    }
    int waiting = s.in + (int)s.jobs.size();
    if (d.manual && waiting > 0 && s.out < d.outCap) {
        std::snprintf(buf, sizeof buf, "Hold E: %s (%d left)", d.verb.c_str(), waiting);
        return buf;
    }
    if (s.out > 0 && space > 0) {
        std::snprintf(buf, sizeof buf, "E: Take %s", itemName(d.outputIdx, std::min(space, s.out)).c_str());
        return buf;
    }
    if (s.out > 0) return "Hands full";
    if (!d.manual && waiting > 0) {
        float left = 0;
        for (float j : s.jobs) left = std::max(left, j);
        std::string verb = d.verb == "Fry" ? "Frying" : d.verb + "ing";
        std::snprintf(buf, sizeof buf, "%s... %.0f s", verb.c_str(), std::ceil(left));
        return buf;
    }
    std::snprintf(buf, sizeof buf, "%s: bring %s", d.name.c_str(), c.items[d.inputIdx].plural.c_str());
    return buf;
}

// ------------------------------------------------------------ handlingar
bool pick(Game& g) {
    if (g.pileLeft <= 0 || g.pickCooldown > 0.0f) return false;
    if ((int)g.carried.size() >= g.capacity) return false;
    if (!inReach(g, {TargetKind::Pile, -1})) return false;
    g.carried.push_back(0);
    g.pickCooldown = pickInterval(g);
    g.stats.picked++;
    emit(g, Msg::Picked, 0, -1, content().items[0].name);
    takeFromPile(g);
    return true;
}

bool deposit(Game& g, int st) {
    if (!isMachine(g, st) || !inReach(g, {TargetKind::Station, st})) return false;
    Station& s = g.stations[st];
    const StationDef& d = defOf(s.def);
    int put = 0;
    for (size_t i = 0; i < g.carried.size() && s.in < d.inCap;) {
        if (g.carried[i] == d.inputIdx) {
            g.carried.erase(g.carried.begin() + (long)i);
            s.in++;
            put++;
        } else {
            i++;
        }
    }
    if (put > 0) emit(g, Msg::Deposited, put, st, "");
    return put > 0;
}

bool takeOutput(Game& g, int st) {
    if (!hasOutput(g, st) || !inReach(g, {TargetKind::Station, st})) return false;
    Station& s = g.stations[st];
    const StationDef& d = defOf(s.def);
    int took = 0;
    while (s.out > 0 && (int)g.carried.size() < g.capacity) {
        g.carried.push_back(d.outputIdx);
        s.out--;
        took++;
    }
    if (took > 0) emit(g, Msg::Took, took, st, "");
    return took > 0;
}

bool sell(Game& g, int st) {
    if (st < 0 || st >= (int)g.stations.size()) return false;
    if (defOf(g.stations[st].def).kind != StationKind::Stand) return false;
    if (!inReach(g, {TargetKind::Station, st}) || g.carried.empty()) return false;
    int n = (int)g.carried.size();
    for (int it : g.carried) g.stats.soldBy[it]++;
    double exact = carriedExact(g);
    int64_t total = (int64_t)std::floor(exact + 1e-9);
    g.moneyFrac = std::clamp(exact - (double)total, 0.0, 0.999999);
    g.carried.clear();
    g.money += total;
    g.stats.sold += n;
    g.stats.earned += total;
    emit(g, Msg::Sold, (int)total, st, "+" + std::to_string(total));
    return true;
}

bool work(Game& g, int st) {
    if (!canWork(g, st)) return false;
    g.workStation = st;
    g.workHold = WORK_HOLD;
    return true;
}

bool interact(Game& g, Target t) {
    if (t.kind == TargetKind::Pile) return pick(g);
    if (t.kind == TargetKind::Find) return takeFind(g);
    if (t.kind == TargetKind::Belt) return putOnBelt(g, t.index, t.at);
    if (t.kind != TargetKind::Station || t.index < 0 || t.index >= (int)g.stations.size()) return false;
    StationKind kind = defOf(g.stations[t.index].def).kind;
    if (kind == StationKind::Stand) return sell(g, t.index);
    if (kind == StationKind::Scoop) return takeOutput(g, t.index);
    // Samma ordning som texten i siktet: lägga i, jobba, ta det färdiga.
    if (deposit(g, t.index)) return true;
    if (canWork(g, t.index)) return work(g, t.index);
    return takeOutput(g, t.index);
}

// ------------------------------------------------------------ uppgraderingar
bool canBuy(const Game& g, int u, std::string* why) {
    const Content& c = content();
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    if (u < 0 || u >= (int)c.upgrades.size()) return fail("Doesn't exist.");
    const UpgradeDef& d = c.upgrades[u];
    if (d.comingLater) return fail("Coming later.");
    if (g.owned[u]) return fail("Already bought.");
    for (int r : d.reqIdx)
        if (r >= 0 && !g.owned[r]) {
            if (why) *why = "Needs " + c.upgrades[r].name + ".";
            return false;
        }
    if (!builtOk(g, u, why)) return false;
    if (g.money < d.cost) return fail("Not enough coins.");
    return true;
}

bool builtOk(const Game& g, int u, std::string* why) {
    const Content& c = content();
    if (u < 0 || u >= (int)c.upgrades.size()) return false;
    for (int k : c.upgrades[u].builtIdx) {
        if (k < 0 || shopOwned(g, k)) continue;
        if (why) {
            int st = c.shop[k].station;
            *why = st < 0 ? "Needs a Conveyor Belt." : "Needs a " + c.stations[st].name + ".";
        }
        return false;
    }
    return true;
}

static void applyUpgrade(Game& g, int u) {
    const Content& c = content();
    for (auto& e : c.upgrades[u].effects) {
        bool ref = e.refIdx >= 0 && e.refIdx < (int)c.stations.size();
        switch (e.kind) {
            case UpFx::Carry: g.capacity = std::max(g.capacity, e.a); break;
            case UpFx::PickSpeed: g.pickPct += e.a; break;
            case UpFx::Walk: g.walkPct += e.a; break;
            case UpFx::Price: g.pricePct += e.a; break;
            case UpFx::MachineSpeed: if (ref) g.speedPct[e.refIdx] += e.a; break;
            case UpFx::MachineBatch: if (ref) g.batch[e.refIdx] = std::max(g.batch[e.refIdx], e.a); break;
            case UpFx::BeltSpeed: g.beltPct += e.a; break;
        }
    }
}

bool buy(Game& g, int u) {
    if (!canBuy(g, u)) return false;
    const Content& c = content();
    g.money -= c.upgrades[u].cost;
    g.owned[u] = 1;
    applyUpgrade(g, u);
    emit(g, Msg::Bought, u, -1, "Bought: " + c.upgrades[u].name);
    return true;
}

// ------------------------------------------------------------ bygga
bool buildable(int def) {
    const Content& c = content();
    return def >= 0 && def < (int)c.stations.size() && c.stations[def].kind != StationKind::Stand;
}

int stationCost(const Game& g, int def) {
    if (!buildable(def)) return 0;
    const StationDef& d = defOf(def);
    double cost = d.cost;
    for (int i = 0; i < g.bought[def]; i++) cost *= 1.0 + d.costStepPct / 100.0;
    return (int)std::lround(std::min(cost, 1e9));
}

bool shopOwned(const Game& g, int k) {
    const Content& c = content();
    if (k < 0 || k >= (int)c.shop.size()) return false;
    int st = c.shop[k].station;
    return st < 0 ? g.beltsBought > 0 : g.bought[st] > 0;
}

bool shopVisible(const Game& g, int k) {
    const Content& c = content();
    if (k < 0 || k >= (int)c.shop.size()) return false;
    return k == 0 || shopOwned(g, k) || shopOwned(g, k - 1);
}

int shopCost(const Game& g, int k) {
    const Content& c = content();
    if (k < 0 || k >= (int)c.shop.size()) return 0;
    return c.shop[k].station < 0 ? beltCost(g) : stationCost(g, c.shop[k].station);
}

static int shopOf(int def) {
    const Content& c = content();
    for (size_t k = 0; k < c.shop.size(); k++)
        if (c.shop[k].station == def) return (int)k;
    return -1;
}

bool canPlace(const Game& g, int def, float x, float z, int rot, int ignore, std::string* why) {
    const Content& c = content();
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    if (def < 0 || def >= (int)c.stations.size()) return fail("Doesn't exist.");
    if (!std::isfinite(x) || !std::isfinite(z)) return fail("Not a valid spot.");
    float hx, hz;
    stationHalf(def, rot & 3, hx, hz);
    float lim = placeOf(g).yardHalf - 0.4f;
    if (x - hx < -lim || x + hx > lim || z - hz < -lim || z + hz > lim) return fail("Outside the fence.");
    float toPile = distToBox(0.0f, 0.0f, x, z, hx, hz);
    if (c.stations[def].kind == StationKind::Scoop) {
        // Skopan ska stå vid bergets fot.
        if (g.pileLeft <= 0) return fail("There's no mountain left to scoop.");
        if (toPile < g.pileFootprint + 0.05f) return fail("Too close to the mountain.");
        if (toPile > g.pileFootprint + SCOOP_PLACE) return fail("Put it at the foot of the mountain.");
    } else if (g.pileLeft > 0 && toPile < g.pileFootprint + 0.3f) {
        return fail("Too close to the mountain.");
    }
    for (size_t i = 0; i < g.stations.size(); i++) {
        if ((int)i == ignore) continue;
        const Station& s = g.stations[i];
        float sx, sz;
        stationHalf(s.def, s.rot, sx, sz);
        if (std::fabs(s.x - x) < sx + hx + 0.2f && std::fabs(s.z - z) < sz + hz + 0.2f) return fail("Something is in the way.");
    }
    for (auto& b : g.belts)
        if (segToBox(b.ax, b.az, b.bx, b.bz, x, z, hx, hz) < BELT_CLEAR) return fail("A belt is in the way.");
    if (distToBox(g.px, g.pz, x, z, hx, hz) < PLAYER_RADIUS + 0.05f) return fail("You're standing there.");
    return true;
}

bool canAffordBuild(const Game& g, int def, std::string* why) {
    if (!buildable(def)) { if (why) *why = "Can't be built."; return false; }
    if (!shopVisible(g, shopOf(def))) { if (why) *why = "Buy the one before it first."; return false; }
    if (g.money < stationCost(g, def)) { if (why) *why = "Not enough coins."; return false; }
    return true;
}

bool buildStation(Game& g, int def, float x, float z, int rot) {
    const Content& c = content();
    if (!canAffordBuild(g, def) || !canPlace(g, def, x, z, rot)) return false;
    g.money -= stationCost(g, def);
    g.bought[def]++;
    Station s;
    s.def = def; s.x = x; s.z = z; s.rot = rot & 3;
    g.stations.push_back(s);
    connectBelts(g);
    emit(g, Msg::Built, def, (int)g.stations.size() - 1, "Placed: " + c.stations[def].name);
    return true;
}

bool canMove(const Game& g, int st, std::string* why) {
    if (st < 0 || st >= (int)g.stations.size()) { if (why) *why = "Doesn't exist."; return false; }
    if (defOf(g.stations[st].def).kind == StationKind::Stand) {
        if (why) *why = "The Farm Stand stays in its corner, where the customers come.";
        return false;
    }
    return true; // det som ligger i maskinen följer med
}

bool moveStation(Game& g, int st, float x, float z, int rot) {
    if (!canMove(g, st)) return false;
    Station& s = g.stations[st];
    if (!canPlace(g, s.def, x, z, rot, st)) return false;
    s.x = x; s.z = z; s.rot = rot & 3;
    s.jobs.resize(std::min(s.jobs.size(), (size_t)machineBatch(g, s.def)));
    connectBelts(g);
    emit(g, Msg::Moved, s.def, st, "");
    return true;
}

bool scoopReaches(const Game& g, int st) {
    if (st < 0 || st >= (int)g.stations.size() || g.pileLeft <= 0) return false;
    const Station& s = g.stations[st];
    float hx, hz;
    stationHalf(s.def, s.rot, hx, hz);
    return distToBox(0.0f, 0.0f, s.x, s.z, hx, hz) <= g.pileFootprint + SCOOP_REACH;
}

// ------------------------------------------------------------ band
float beltLength(float ax, float az, float bx, float bz) {
    return std::sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
}
float beltLength(const Belt& b) { return beltLength(b.ax, b.az, b.bx, b.bz); }

int beltCost(const Game& g) {
    double cost = BELT_PIECE_COST * std::pow(1.0 + BELT_COST_STEP / 100.0, (double)g.belts.size());
    return (int)std::lround(std::min(cost, 1e9));
}

int beltRefund(const Game& g) {
    if (g.belts.empty()) return 0;
    double cost = BELT_PIECE_COST * std::pow(1.0 + BELT_COST_STEP / 100.0, (double)g.belts.size() - 1);
    return (int)std::lround(std::min(cost, 1e9));
}

float beltSpeed(const Game& g) { return BELT_SPEED * (1.0f + g.beltPct / 100.0f); }

void beltPoint(const Belt& b, float pos, float& x, float& z) {
    float len = beltLength(b);
    float t = len > 1e-6f ? std::clamp(pos / len, 0.0f, 1.0f) : 0.0f;
    x = b.ax + (b.bx - b.ax) * t;
    z = b.az + (b.bz - b.az) * t;
}

static float pointDist(float ax, float az, float bx, float bz) { return beltLength(ax, az, bx, bz); }

// Två band som möts med flit: det ena börjar där det andra slutar, eller
// slutar på det andras sida.
// En ände som möter ett band mitt på sidan (inte vid dess ändar).
static bool endOnSide(float px, float pz, float ax, float az, float bx, float bz) {
    float t = 0;
    float d = distPointSeg(px, pz, ax, az, bx, bz, &t);
    float len = beltLength(ax, az, bx, bz), pos = t * len;
    return d <= BELT_JOIN && pos >= 0.3f && pos <= len - 0.3f;
}
static bool beltsJoined(float ax, float az, float bx, float bz, const Belt& o) {
    if (pointDist(bx, bz, o.ax, o.az) <= BELT_JOIN) return true;   // det nya slutar där det andra börjar
    if (pointDist(ax, az, o.bx, o.bz) <= BELT_JOIN) return true;   // det nya börjar där det andra slutar
    if (endOnSide(bx, bz, o.ax, o.az, o.bx, o.bz)) return true;   // det nya lägger på det andras sida
    if (endOnSide(o.bx, o.bz, ax, az, bx, bz)) return true;       // det andra lägger på det nyas sida
    return false;
}

bool canPlaceBelt(const Game& g, float ax, float az, float bx, float bz, std::string* why) {
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    if (!shopVisible(g, content().shopIndex("belt"))) return fail("Buy the one before it first.");
    if (!std::isfinite(ax) || !std::isfinite(az) || !std::isfinite(bx) || !std::isfinite(bz)) return fail("Not a valid spot.");
    float len = beltLength(ax, az, bx, bz);
    if (len < BELT_MIN - 1e-3f) return fail("Too short.");
    if (len > BELT_PIECE + 1e-3f) return fail("Too long. A piece is at most 2 m.");
    float lim = placeOf(g).yardHalf - 0.4f;
    if (std::fabs(ax) > lim || std::fabs(az) > lim || std::fabs(bx) > lim || std::fabs(bz) > lim) return fail("Outside the fence.");
    if (g.pileLeft > 0 && distPointSeg(0.0f, 0.0f, ax, az, bx, bz) < g.pileFootprint + BELT_CLEAR)
        return fail("Too close to the mountain.");
    for (auto& s : g.stations) {
        float hx, hz;
        stationHalf(s.def, s.rot, hx, hz);
        if (segToBox(ax, az, bx, bz, s.x, s.z, hx, hz) < BELT_CLEAR) return fail("A machine is in the way.");
    }
    for (auto& o : g.belts) {
        if (beltsJoined(ax, az, bx, bz, o)) continue;
        if (segToSeg(ax, az, bx, bz, o.ax, o.az, o.bx, o.bz) < 2.0f * BELT_HALF + 0.05f) return fail("Another belt is in the way.");
    }
    if (g.money < beltCost(g)) return fail("Not enough coins.");
    return true;
}

bool buildBelt(Game& g, float ax, float az, float bx, float bz) {
    if (!canPlaceBelt(g, ax, az, bx, bz)) return false;
    Belt b;
    b.ax = ax; b.az = az; b.bx = bx; b.bz = bz;
    g.money -= beltCost(g);
    g.belts.push_back(b);
    g.beltsBought++;
    connectBelts(g);
    emit(g, Msg::Built, (int)g.belts.size() - 1, -1, "Placed: Conveyor Belt");
    return true;
}

bool removeBelt(Game& g, int bi) {
    if (bi < 0 || bi >= (int)g.belts.size()) return false;
    int back = beltRefund(g);
    g.belts.erase(g.belts.begin() + bi);
    g.money += back;
    connectBelts(g);
    emit(g, Msg::Removed, bi, -1, "Belt piece removed (+" + std::to_string(back) + ")");
    return true;
}

int beltAt(const Game& g, float x, float z, float tol) {
    int best = -1;
    float bd = tol;
    for (size_t i = 0; i < g.belts.size(); i++) {
        const Belt& b = g.belts[i];
        float d = distPointSeg(x, z, b.ax, b.az, b.bx, b.bz);
        if (d <= bd) { bd = d; best = (int)i; }
    }
    return best;
}

// Närmaste station inom avståndet.
static int stationNear(const Game& g, float x, float z, float within) {
    int best = -1;
    float bd = within;
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        float hx, hz;
        stationHalf(s.def, s.rot, hx, hz);
        float d = distToBox(x, z, s.x, s.z, hx, hz);
        if (d <= bd) { bd = d; best = (int)i; }
    }
    return best;
}

void snapBeltEnd(const Game& g, bool isEnd, float ox, float oz, float& x, float& z) {
    // 1. Ett annat bands ände: fortsätt kedjan.
    float best = 0.7f;
    bool found = false;
    float nx = x, nz = z;
    for (auto& b : g.belts) {
        float tx = isEnd ? b.ax : b.bx, tz = isEnd ? b.az : b.bz;
        float d = pointDist(tx, tz, x, z);
        if (d < best) { best = d; nx = tx; nz = tz; found = true; }
    }
    if (found) { x = nx; z = nz; return; }
    // 2. En maskin: änden hamnar en bit utanför den sida man pekar mot.
    int st = stationNear(g, x, z, BELT_LINK + 0.4f);
    if (st >= 0) {
        const Station& s = g.stations[st];
        float hx, hz;
        stationHalf(s.def, s.rot, hx, hz);
        float rx = x - s.x, rz = z - s.z;
        bool useX;
        float sgn;
        if (std::fabs(rx) <= hx && std::fabs(rz) <= hz) {
            // Inne i maskinen: ta sidan som vetter mot bandets andra ände.
            float dx = ox - s.x, dz = oz - s.z;
            useX = std::fabs(dx) / (hx + 0.01f) >= std::fabs(dz) / (hz + 0.01f);
            sgn = useX ? (dx >= 0 ? 1.0f : -1.0f) : (dz >= 0 ? 1.0f : -1.0f);
        } else {
            useX = std::fabs(rx) - hx >= std::fabs(rz) - hz;
            sgn = useX ? (rx >= 0 ? 1.0f : -1.0f) : (rz >= 0 ? 1.0f : -1.0f);
        }
        // Längs sidan: närmast punkten, men inte där ett annat band redan har sin ände.
        float m = std::max(0.0f, (useX ? hz : hx) - 0.2f);
        float c = useX ? s.z : s.x;
        float want = std::clamp(useX ? z : x, c - m, c + m);
        auto taken = [&](float along) {
            float tx = useX ? s.x + sgn * (hx + BELT_SNAP) : along;
            float tz = useX ? along : s.z + sgn * (hz + BELT_SNAP);
            for (auto& b : g.belts)
                if (pointDist(b.ax, b.az, tx, tz) < 0.6f || pointDist(b.bx, b.bz, tx, tz) < 0.6f) return true;
            return false;
        };
        float along = want;
        for (int k = 0; k < 24 && taken(along); k++) {
            float step = 0.3f * (k / 2 + 1) * (k % 2 ? -1.0f : 1.0f);
            float cand = want + step;
            if (cand < c - m - 1e-3f || cand > c + m + 1e-3f) continue;
            along = cand;
        }
        if (useX) { x = s.x + sgn * (hx + BELT_SNAP); z = along; }
        else { z = s.z + sgn * (hz + BELT_SNAP); x = along; }
        return;
    }
    // 3. Sidan av ett annat band: lägg sakerna på det.
    if (!isEnd) return;
    best = 0.7f;
    found = false;
    for (auto& b : g.belts) {
        float t = 0;
        float d = distPointSeg(x, z, b.ax, b.az, b.bx, b.bz, &t);
        float len = beltLength(b);
        float pos = t * len;
        if (d < best && pos > 0.4f && pos < len - 0.4f && len > 1e-3f) {
            float cx = b.ax + (b.bx - b.ax) * t, cz = b.az + (b.bz - b.az) * t;
            // Normalen mot den sida man pekar på.
            float px = -(b.bz - b.az) / len, pz = (b.bx - b.ax) / len;
            if ((x - cx) * px + (z - cz) * pz < 0) { px = -px; pz = -pz; }
            nx = cx + px * (BELT_HALF + 0.05f);
            nz = cz + pz * (BELT_HALF + 0.05f);
            best = d;
            found = true;
        }
    }
    if (found) { x = nx; z = nz; }
}

void beltPieceEnd(const Game& g, float ax, float az, float aimX, float aimZ, float& bx, float& bz) {
    float dx = aimX - ax, dz = aimZ - az, d = std::sqrt(dx * dx + dz * dz);
    if (!(d > 1e-3f)) { dx = 1; dz = 0; d = 1; }
    float len = std::clamp(d, BELT_MIN, BELT_PIECE);
    // Fäst vid en maskin, ståndet eller ett band om siktet är nära, om biten räcker dit.
    float sx = ax + dx / d * len, sz = az + dz / d * len;
    float tx = sx, tz = sz;
    snapBeltEnd(g, true, ax, az, tx, tz);
    float tl = beltLength(ax, az, tx, tz);
    if ((tx != sx || tz != sz) && tl >= BELT_MIN - 1e-3f && tl <= BELT_PIECE + 1e-3f) { bx = tx; bz = tz; return; }
    // Annars rakt mot siktet, i steg om 15 grader så att linjerna blir raka.
    float ang = std::atan2(dz, dx);
    const float step = 3.14159265f / 12.0f;
    ang = std::round(ang / step) * step;
    bx = ax + std::cos(ang) * len;
    bz = az + std::sin(ang) * len;
}

void connectBelts(Game& g) {
    for (size_t i = 0; i < g.belts.size(); i++) {
        Belt& b = g.belts[i];
        b.from = b.to = b.next = -1;
        b.nextPos = 0;
        // Bandet går genom maskinerna: det tar det maskinen (eller skopan) gjort
        // där det börjar, och lägger i maskinen (eller säljer vid ståndet) där det slutar.
        int f = stationNear(g, b.ax, b.az, BELT_LINK);
        if (f >= 0 && hasOutput(g, f)) b.from = f;
        int t = stationNear(g, b.bx, b.bz, BELT_LINK);
        if (t >= 0 && t != b.from && (kindOf(g, t) == StationKind::Machine || kindOf(g, t) == StationKind::Stand)) b.to = t;
        if (b.to >= 0) continue;
        float best = BELT_JOIN;
        for (size_t k = 0; k < g.belts.size(); k++) {
            if (k == i) continue;
            float d = pointDist(b.bx, b.bz, g.belts[k].ax, g.belts[k].az);
            if (d <= best) { best = d; b.next = (int)k; b.nextPos = 0; }
        }
        if (b.next >= 0) continue;
        best = BELT_JOIN;
        for (size_t k = 0; k < g.belts.size(); k++) {
            if (k == i) continue;
            const Belt& o = g.belts[k];
            float tt = 0;
            float d = distPointSeg(b.bx, b.bz, o.ax, o.az, o.bx, o.bz, &tt);
            float pos = tt * beltLength(o);
            if (d <= best && pos > 0.2f && pos < beltLength(o) - 0.2f) { best = d; b.next = (int)k; b.nextPos = pos; }
        }
    }
}

static bool beltRoomAt(const Belt& b, float pos) {
    for (auto& it : b.items)
        if (std::fabs(it.pos - pos) < BELT_GAP - 1e-4f) return false;
    return true;
}

static void beltInsert(Belt& b, int item, float pos) {
    auto at = std::find_if(b.items.begin(), b.items.end(), [&](const BeltItem& it) { return it.pos < pos; });
    b.items.insert(at, BeltItem{item, pos});
}

static void sellOne(Game& g, int st, int item, int belt) {
    // st är ståndet, eller armen som släppte saken där.
    const Content& c = content();
    double exact = c.items[item].value * priceFactor(g) + g.moneyFrac;
    int64_t total = (int64_t)std::floor(exact + 1e-9);
    g.moneyFrac = std::clamp(exact - (double)total, 0.0, 0.999999);
    g.money += total;
    g.stats.sold++;
    g.stats.soldBy[item]++;
    g.stats.beltSold++;
    g.stats.earned += total;
    emit(g, Msg::Sold, (int)total, st, "+" + std::to_string(total), belt, item);
}

// Lämnar den främsta saken där bandet slutar. Falskt om det inte går just nu.
static bool beltDeliver(Game& g, int bi, int item) {
    Belt& b = g.belts[bi];
    if (b.to >= 0) {
        Station& s = g.stations[b.to];
        const StationDef& d = defOf(s.def);
        if (d.kind == StationKind::Stand) { sellOne(g, b.to, item, bi); return true; }
        if (d.kind == StationKind::Machine && item == d.inputIdx && s.in < d.inCap) {
            s.in++;
            emit(g, Msg::Fed, item, b.to, "", bi, item);
            return true;
        }
        return false;
    }
    if (b.next >= 0 && b.next != bi) {
        Belt& n = g.belts[b.next];
        if (beltRoomAt(n, b.nextPos)) {
            beltInsert(n, item, b.nextPos);
            emit(g, Msg::Passed, b.next, -1, "", bi, item, b.nextPos);
            return true;
        }
    }
    return false;
}

bool putOnBelt(Game& g, int bi, float at) {
    if (bi < 0 || bi >= (int)g.belts.size() || g.carried.empty()) return false;
    if (beltDistance(g, bi) > REACH) return false;
    Belt& b = g.belts[bi];
    float len = beltLength(b);
    if (!std::isfinite(at)) at = 0;
    at = std::clamp(at, 0.0f, len);
    // Från där man pekar och bakåt, sedan framåt, med plats emellan.
    std::vector<float> spots;
    for (float p = at; p >= -1e-4f; p -= BELT_GAP) spots.push_back(std::max(0.0f, p));
    for (float p = at + BELT_GAP; p <= len + 1e-4f; p += BELT_GAP) spots.push_back(std::min(len, p));
    int put = 0;
    for (float p : spots) {
        if (g.carried.empty()) break;
        if (!beltRoomAt(b, p)) continue;
        int item = g.carried.back();
        g.carried.pop_back();
        beltInsert(b, item, p);
        put++;
        emit(g, Msg::OnBelt, 1, -1, "", bi, item, p);
    }
    g.stats.onBelt += put;
    return put > 0;
}

static void updateBelts(Game& g, float dt) {
    const Content& c = content();
    float step = beltSpeed(g) * dt;
    for (size_t bi = 0; bi < g.belts.size(); bi++) {
        Belt& b = g.belts[bi];
        float len = beltLength(b);
        for (size_t k = 0; k < b.items.size();) {
            BeltItem& it = b.items[k];
            float limit = k == 0 ? len : b.items[k - 1].pos - BELT_GAP;
            it.pos = std::min(it.pos + step, std::max(it.pos, limit));
            if (k == 0 && it.pos >= len - 1e-4f) {
                it.pos = len;
                if (beltDeliver(g, (int)bi, it.item)) {
                    b.items.erase(b.items.begin());
                    continue;
                }
            }
            k++;
        }
        if (b.from >= 0 && b.from < (int)g.stations.size()) {
            Station& s = g.stations[b.from];
            if (s.out > 0 && (b.items.empty() || b.items.back().pos >= BELT_GAP)) {
                s.out--;
                int item = c.stations[s.def].outputIdx;
                b.items.push_back(BeltItem{item, 0.0f});
                emit(g, Msg::Loaded, item, b.from, "", (int)bi, item);
            }
        }
    }
}

// ------------------------------------------------------------ rörelse
bool blocked(const Game& g, float x, float z, float r) {
    float lim = placeOf(g).yardHalf - r;
    if (x < -lim || x > lim || z < -lim || z > lim) return true;
    if (g.pileLeft > 0 && std::sqrt(x * x + z * z) < g.pileFootprint + r) return true;
    for (auto& s : g.stations) {
        float hx, hz;
        stationHalf(s.def, s.rot, hx, hz);
        if (distToBox(x, z, s.x, s.z, hx, hz) < r) return true;
    }
    return false;
}

void movePlayer(Game& g, float dx, float dz) {
    // Små steg så att man inte går igenom tunna saker.
    float len = std::sqrt(dx * dx + dz * dz);
    int steps = std::max(1, (int)std::ceil(len / 0.1f));
    float sx = dx / steps, sz = dz / steps;
    for (int i = 0; i < steps; i++) {
        if (!blocked(g, g.px + sx, g.pz, PLAYER_RADIUS)) g.px += sx;
        if (!blocked(g, g.px, g.pz + sz, PLAYER_RADIUS)) g.pz += sz;
    }
}

// ------------------------------------------------------------ konstiga potatisar
int findCoins(const Game& g, int def) {
    const Content& c = content();
    if (def < 0 || def >= (int)c.finds.size() || c.finds[def].fx != FindFx::Coins) return 0;
    const FindDef& d = c.finds[def];
    return (int)std::max<double>(d.b, std::round(g.income * d.a));
}

static void scheduleFind(Game& g) {
    bool lucky = g.luckyTime > 0;
    float lo = lucky ? FIND_LUCKY_MIN : FIND_MIN, hi = lucky ? FIND_LUCKY_MAX : FIND_MAX;
    // Medelvärdet av två slumptal: oftast mitt emellan, sällan i kanterna.
    float u = (float)(g.rng.unit() + g.rng.unit()) * 0.5f;
    g.findClock = 0;
    g.findNext = lo + (hi - lo) * u;
}

static void spawnFind(Game& g) {
    const Content& c = content();
    // Ingen ny Lucky Potato medan en redan verkar, så att det inte blir en kedja.
    auto weight = [&](int i) { return g.luckyTime > 0 && c.finds[i].fx == FindFx::Lucky ? 0 : c.finds[i].weight; };
    int total = 0;
    for (size_t i = 0; i < c.finds.size(); i++) total += weight((int)i);
    int r = g.rng.below(total), def = 0;
    for (size_t i = 0; i < c.finds.size(); i++) {
        if (r < weight((int)i)) { def = (int)i; break; }
        r -= weight((int)i);
    }
    // Nära foten, så att man når den från marken.
    float a = (float)(g.rng.unit() * 6.283185307);
    float rad = g.pileFootprint * (0.80f + 0.12f * (float)g.rng.unit());
    g.find.def = def;
    g.find.x = std::cos(a) * rad;
    g.find.z = std::sin(a) * rad;
    g.find.life = FIND_LIFE;
    emit(g, Msg::FindAppeared, 0, -1, "Something glitters on the mountain!", -1, def);
}

bool takeFind(Game& g) {
    const Content& c = content();
    if (g.find.def < 0 || !inReach(g, {TargetKind::Find, -1})) return false;
    int def = g.find.def;
    const FindDef& d = c.finds[def];
    int coinsGot = 0;
    switch (d.fx) {
        case FindFx::Coins:
            coinsGot = findCoins(g, def);
            g.money += coinsGot;
            g.stats.earned += coinsGot;
            break;
        case FindFx::Lucky:
            g.luckyTime = (float)d.a;
            break;
        case FindFx::Twin:
            g.twinTime = (float)d.a;
            break;
        case FindFx::Rocket:
            g.rocketTime = (float)d.b;
            break;
    }
    g.find = PileFind();
    g.stats.finds++;
    takeFromPile(g); // den var en av potatisarna i berget
    scheduleFind(g);
    emit(g, Msg::FindTaken, coinsGot, -1, d.name, -1, def);
    return true;
}

static void updateFinds(Game& g, float dt) {
    g.luckyTime = std::max(0.0f, g.luckyTime - dt);
    g.twinTime = std::max(0.0f, g.twinTime - dt);
    g.rocketTime = std::max(0.0f, g.rocketTime - dt);
    // Inkomsten jämnas ut över ungefär två minuter.
    double rate = (double)(g.stats.earned - g.incomeSeen) / dt;
    g.incomeSeen = g.stats.earned;
    g.income += (rate - g.income) * std::min(1.0, (double)dt / 120.0);
    if (g.pileLeft <= 0) { g.find = PileFind(); return; }
    if (g.find.def >= 0) {
        g.find.life -= dt;
        // Berget krymper: fyndet följer med kanten.
        float r = std::sqrt(g.find.x * g.find.x + g.find.z * g.find.z);
        float most = g.pileFootprint * 0.93f;
        if (r > most && r > 1e-3f) { g.find.x *= most / r; g.find.z *= most / r; }
        if (g.find.life <= 0) {
            int def = g.find.def;
            g.find = PileFind();
            scheduleFind(g);
            emit(g, Msg::FindGone, 0, -1, "The " + content().finds[def].name + " sank back into the mountain.", -1, def);
        }
        return;
    }
    g.findClock += dt;
    // Med en Lucky Potato kommer nästa snart, även om den redan var planerad.
    if (g.luckyTime > 0 && g.findNext - g.findClock > FIND_LUCKY_MAX) g.findNext = g.findClock + FIND_LUCKY_MAX;
    if (g.findClock >= g.findNext) spawnFind(g);
}

// ------------------------------------------------------------ mål
int64_t goalProgress(const Game& g, int goal) {
    const Content& c = content();
    if (goal < 0 || goal >= (int)c.goals.size()) return 0;
    const GoalDef& d = c.goals[goal];
    auto at = [](const std::vector<int64_t>& v, int i) { return i >= 0 && i < (int)v.size() ? v[i] : 0; };
    int64_t v = 0;
    switch (d.kind) {
        case GoalKind::Pick: v = g.stats.picked; break;
        case GoalKind::Sell: v = g.stats.sold; break;
        case GoalKind::SellItem: v = at(g.stats.soldBy, d.refIdx); break;
        case GoalKind::Earn: v = g.stats.earned; break;
        case GoalKind::Own: v = d.refIdx >= 0 && d.refIdx < (int)g.owned.size() && g.owned[d.refIdx] ? 1 : 0; break;
        case GoalKind::Build: v = d.refIdx >= 0 && shopOwned(g, d.refIdx) ? 1 : 0; break;
        case GoalKind::Make: v = at(g.stats.madeBy, d.refIdx); break;
        case GoalKind::BeltSell: v = g.stats.beltSold; break;
        case GoalKind::Scoop: v = g.stats.scooped; break;
        case GoalKind::Dig: v = g.pileTotal - g.pileLeft; break;
    }
    return std::clamp<int64_t>(v, 0, d.target);
}

bool allGoalsDone(const Game& g) { return g.goal >= (int)content().goals.size(); }

void skipDoneGoals(Game& g) {
    const Content& c = content();
    while (!allGoalsDone(g) && goalProgress(g, g.goal) >= c.goals[g.goal].target) g.goal++;
}

// Högst ett mål per uppdatering, så att varje får sin egen notis.
static void checkGoals(Game& g) {
    const Content& c = content();
    if (allGoalsDone(g)) return;
    const GoalDef& d = c.goals[g.goal];
    if (goalProgress(g, g.goal) < d.target) return;
    g.money += d.reward;
    g.stats.earned += d.reward;
    emit(g, Msg::Goal, d.reward, -1, d.text, -1, g.goal);
    g.goal++;
}

// ------------------------------------------------------------ tid
void update(Game& g, float dt) {
    const Content& c = content();
    if (!(dt > 0.0f)) return;
    if (dt > 0.5f) dt = 0.5f;
    // Twin Potato: maskinerna och skoporna jobbar dubbelt så fort en stund.
    const float mdt = g.twinTime > 0 ? dt * 2.0f : dt;
    g.stats.time += dt;
    g.pickCooldown = std::max(0.0f, g.pickCooldown - dt);
    bool holding = g.workHold > 0.0f;
    g.workHold = std::max(0.0f, g.workHold - dt);
    if (!holding) g.workStation = -1;

    for (size_t si = 0; si < g.stations.size(); si++) {
        Station& s = g.stations[si];
        const StationDef& d = c.stations[s.def];
        if (d.kind == StationKind::Scoop) {
            if (g.pileLeft <= 0 || !scoopReaches(g, (int)si)) { s.jobs.clear(); continue; }
            if (s.jobs.empty()) {
                if (s.out >= d.outCap) continue;
                s.jobs.push_back(workTime(g, s.def));
            }
            s.jobs[0] -= mdt;
            while (!s.jobs.empty() && s.jobs[0] <= 0.0f) {
                float over = -s.jobs[0];
                s.jobs.clear();
                if (!takeFromPile(g)) break;
                s.out++;
                g.stats.scooped++;
                emit(g, Msg::Scooped, 0, (int)si, "");
                if (g.pileLeft > 0 && s.out < d.outCap) s.jobs.push_back(workTime(g, s.def) - over);
            }
            continue;
        }
        if (d.kind != StationKind::Machine) continue;
        int cap = machineBatch(g, s.def);
        while ((int)s.jobs.size() < cap && s.in > 0) {
            s.in--;
            s.jobs.push_back(workTime(g, s.def));
        }
        bool running = !d.manual || (holding && g.workStation == (int)si && inReach(g, {TargetKind::Station, (int)si}));
        if (!running) continue;
        for (size_t i = 0; i < s.jobs.size();) {
            s.jobs[i] = std::max(0.0f, s.jobs[i] - mdt);
            if (s.jobs[i] <= 0.0f && s.out < d.outCap) {
                s.out++;
                g.stats.made++;
                g.stats.madeBy[d.outputIdx]++;
                emit(g, Msg::Made, d.outputIdx, (int)si, c.items[d.outputIdx].name);
                s.jobs.erase(s.jobs.begin() + (long)i);
            } else {
                i++;
            }
        }
    }
    updateBelts(g, dt);
    updateFinds(g, dt);
    checkGoals(g);
}

// ------------------------------------------------------------ sparning
// Enkelt textformat: en nyckel per rad.
std::string saveGame(const Game& g) {
    const Content& c = content();
    std::ostringstream o;
    o.setf(std::ios::fixed);
    o.precision(4);
    o << "potatomountain 3\n";
    o << "seed " << g.seed << "\n";
    o << "place " << c.places[g.place].id << "\n";
    o << "pile " << g.pileLeft << " " << g.pileTotal << "\n";
    o << "player " << g.px << " " << g.pz << " " << g.yaw << " " << g.pitch << "\n";
    o << "money " << g.money << " " << g.moneyFrac << "\n";
    o << "cooldown " << g.pickCooldown << "\n";
    o << "cleared " << (g.cleared ? 1 : 0) << "\n";
    o << "stats " << g.stats.time << " " << g.stats.picked << " " << g.stats.made << " "
      << g.stats.sold << " " << g.stats.earned << " " << g.stats.clearedAt << " "
      << g.stats.scooped << " " << g.stats.beltSold << " " << g.stats.onBelt << "\n";
    o << "beltsbought " << g.beltsBought << "\n";
    o << "finds " << g.stats.finds << " " << g.findClock << " " << g.findNext << " " << g.luckyTime << " "
      << g.twinTime << " " << g.rocketTime << " " << g.income << " " << g.incomeSeen << "\n";
    if (g.find.def >= 0)
        o << "find " << c.finds[g.find.def].id << " " << g.find.x << " " << g.find.z << " " << g.find.life << "\n";
    o << "goal " << g.goal << " " << (allGoalsDone(g) ? std::string("done") : c.goals[g.goal].id) << "\n";
    for (size_t i = 0; i < c.items.size(); i++)
        if (g.stats.soldBy[i] || g.stats.madeBy[i])
            o << "itemstats " << c.items[i].id << " " << g.stats.soldBy[i] << " " << g.stats.madeBy[i] << "\n";
    for (int it : g.carried) o << "carry " << c.items[it].id << "\n";
    for (size_t i = 0; i < c.upgrades.size(); i++)
        if (g.owned[i]) o << "owned " << c.upgrades[i].id << "\n";
    for (size_t i = 0; i < c.stations.size(); i++)
        if (g.bought[i]) o << "bought " << c.stations[i].id << " " << g.bought[i] << "\n";
    for (auto& s : g.stations) {
        o << "station " << c.stations[s.def].id << " " << s.x << " " << s.z << " " << s.rot << " " << s.in << " " << s.out << "\n";
        for (float j : s.jobs) o << "job " << j << "\n";
    }
    for (auto& b : g.belts) {
        o << "belt " << b.ax << " " << b.az << " " << b.bx << " " << b.bz << "\n";
        for (auto& it : b.items) o << "bitem " << c.items[it.item].id << " " << it.pos << "\n";
    }
    o << "end\n";
    return o.str();
}

bool loadGame(Game& g, const std::string& text, std::string* err) {
    const Content& c = content();
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    std::istringstream in(text);
    std::string line, key;
    // Version 1 saknar band, och version 2 hade upplåsningar och fritt ritade
    // band. Båda går att läsa: de gamla banden ersätts med mynten de kostade.
    int version = 0;
    if (std::getline(in, line)) {
        if (line.rfind("potatomountain 1", 0) == 0) version = 1;
        else if (line.rfind("potatomountain 2", 0) == 0) version = 2;
        else if (line.rfind("potatomountain 3", 0) == 0) version = 3;
    }
    if (version == 0) return fail("Unknown save format.");

    uint64_t seed = 0;
    int place = 0;
    int64_t left = -1, total = -1;
    Game n;
    bool haveSeed = false, ended = false, haveGoal = false, haveFinds = false;
    std::vector<std::string> pending;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        if (!(ls >> key)) continue;
        if (key == "seed") { ls >> seed; haveSeed = true; }
        else if (key == "place") {
            std::string id; ls >> id;
            int p = -1;
            for (size_t i = 0; i < c.places.size(); i++) if (c.places[i].id == id) p = (int)i;
            if (p < 0) return fail("Unknown place " + id);
            place = p;
        }
        else if (key == "pile") ls >> left >> total;
        else if (key == "end") { ended = true; break; }
        else pending.push_back(line);
    }
    if (!haveSeed || left < 0 || total <= 0 || left > total || !ended) return fail("The save is incomplete.");

    newGame(n, seed, place, total);
    n.pileLeft = left;
    updateFootprint(n);
    n.stations.clear();
    Station* cur = nullptr;
    int oldBelts = 0;
    for (auto& l : pending) {
        std::istringstream ls(l);
        ls >> key;
        if (key == "player") ls >> n.px >> n.pz >> n.yaw >> n.pitch;
        else if (key == "money") {
            ls >> n.money;
            double f = 0;
            if (ls >> f && std::isfinite(f)) n.moneyFrac = std::clamp(f, 0.0, 0.999999);
        }
        else if (key == "cooldown") ls >> n.pickCooldown;
        else if (key == "cleared") { int v = 0; ls >> v; n.cleared = v != 0; }
        else if (key == "stats") {
            ls >> n.stats.time >> n.stats.picked >> n.stats.made >> n.stats.sold >> n.stats.earned >> n.stats.clearedAt;
            int64_t sc = 0, bs = 0, ob = 0;
            if (ls >> sc >> bs) { n.stats.scooped = std::max<int64_t>(0, sc); n.stats.beltSold = std::max<int64_t>(0, bs); }
            if (ls >> ob) n.stats.onBelt = std::max<int64_t>(0, ob);
        }
        else if (key == "beltsbought") { int v = 0; ls >> v; n.beltsBought = std::max(0, v); }
        else if (key == "goal") {
            haveGoal = true;
            // Id:t vinner över numret, så att en ändrad mållista inte ger mål två gånger.
            int idx = 0; std::string id; ls >> idx >> id;
            int byId = id == "done" ? (int)c.goals.size() : -1;
            for (size_t i = 0; i < c.goals.size() && byId < 0; i++) if (c.goals[i].id == id) byId = (int)i;
            n.goal = std::clamp(byId >= 0 ? byId : idx, 0, (int)c.goals.size());
        }
        else if (key == "finds") {
            haveFinds = true;
            int64_t nf = 0; float fc = 0, fn = FIND_MIN, lt = 0, tt = 0, rt = 0; double inc = 0; int64_t seen = 0;
            ls >> nf >> fc >> fn >> lt >> tt >> rt >> inc >> seen;
            auto ok = [](float v, float hi) { return std::isfinite(v) ? std::clamp(v, 0.0f, hi) : 0.0f; };
            n.stats.finds = std::max<int64_t>(0, nf);
            n.findClock = ok(fc, 1e6f);
            n.findNext = std::isfinite(fn) ? std::clamp(fn, FIND_LUCKY_MIN, FIND_MAX) : FIND_MIN;
            n.luckyTime = ok(lt, 3600); n.twinTime = ok(tt, 3600); n.rocketTime = ok(rt, 3600);
            n.income = std::isfinite(inc) ? std::max(0.0, inc) : 0.0;
            n.incomeSeen = std::max<int64_t>(0, seen);
        }
        else if (key == "find") {
            std::string id; PileFind f; ls >> id >> f.x >> f.z >> f.life;
            f.def = c.findIndex(id);
            if (f.def >= 0 && std::isfinite(f.x) && std::isfinite(f.z) && std::isfinite(f.life))
                { f.life = std::clamp(f.life, 0.0f, FIND_LIFE); n.find = f; }
        }
        else if (key == "itemstats") {
            std::string id; int64_t so = 0, ma = 0; ls >> id >> so >> ma;
            int it = c.itemIndex(id);
            if (it >= 0) { n.stats.soldBy[it] = std::max<int64_t>(0, so); n.stats.madeBy[it] = std::max<int64_t>(0, ma); }
        }
        else if (key == "carry") {
            std::string id; ls >> id;
            int it = c.itemIndex(id);
            if (it < 0) return fail("Unknown thing " + id);
            n.carried.push_back(it);
        }
        else if (key == "owned") {
            std::string id; ls >> id;
            int u = c.upgradeIndex(id);
            if (u < 0 && version < 3) continue; // upplåsningarna finns inte längre
            if (u < 0) return fail("Unknown upgrade " + id);
            if (!n.owned[u]) { n.owned[u] = 1; applyUpgrade(n, u); }
        }
        else if (key == "bought") {
            std::string id; int v = 0; ls >> id >> v;
            int s = c.stationIndex(id);
            if (s < 0) return fail("Unknown machine " + id);
            n.bought[s] = std::max(0, v);
        }
        else if (key == "station") {
            std::string id; Station s; ls >> id >> s.x >> s.z >> s.rot >> s.in >> s.out;
            s.def = c.stationIndex(id);
            if (s.def < 0) return fail("Unknown machine " + id);
            const StationDef& d = c.stations[s.def];
            s.rot &= 3;
            s.in = std::clamp(s.in, 0, d.inCap);
            s.out = std::clamp(s.out, 0, d.outCap);
            n.stations.push_back(s);
            cur = &n.stations.back();
        }
        else if (key == "job") {
            float j = 0; ls >> j;
            if (!cur || !std::isfinite(j)) return fail("Bad job in the save.");
            int most = machineBatch(n, cur->def);
            if ((int)cur->jobs.size() < most) cur->jobs.push_back(std::clamp(j, 0.0f, 1000.0f));
        }
        else if (key == "belt") {
            Belt b;
            ls >> b.ax >> b.az >> b.bx >> b.bz;
            float len = beltLength(b);
            if (version < 3) {
                // Ett gammalt band: mynten tillbaka i stället för bandet.
                int paid = 0;
                ls >> paid;
                n.money += std::max(0, paid);
                oldBelts++;
                continue;
            }
            if (!ls || !std::isfinite(len) || len < BELT_MIN - 0.01f || len > BELT_PIECE + 0.01f) return fail("Bad belt in the save.");
            n.belts.push_back(b);
        }
        else if (key == "bitem") {
            std::string id; float pos = 0;
            ls >> id >> pos;
            int it = c.itemIndex(id);
            if (version < 3) continue;
            if (n.belts.empty() || it < 0 || !std::isfinite(pos)) return fail("Bad belt item in the save.");
            Belt& b = n.belts.back();
            // Längden räknas från avrundade punkter, så lite marginal i änden.
            pos = std::clamp(pos, 0.0f, beltLength(b) + 1e-3f);
            // Bara saker som ligger i ordning och med plats emellan.
            if (b.items.empty() || b.items.back().pos - pos >= BELT_GAP - 1e-3f) b.items.push_back(BeltItem{it, pos});
        }
    }
    if (n.money < 0 || (int)n.carried.size() > n.capacity) return fail("The save has impossible values.");
    if (standIndex(n) < 0) return fail("The save has no Farm Stand.");
    if (version < 3) n.beltsBought = std::max(n.beltsBought, oldBelts);
    // Varje station räknas som köpt, också om sparningen säger något annat.
    for (auto& st : n.stations) {
        if (c.stations[st.def].kind == StationKind::Stand) continue;
        int have = 0;
        for (auto& o : n.stations) have += o.def == st.def;
        n.bought[st.def] = std::max(n.bought[st.def], have);
    }
    n.beltsBought = std::max(n.beltsBought, (int)n.belts.size());
    n.cleared = n.pileLeft <= 0;
    connectBelts(n);
    // En sparning från före målen: det man redan har gjort ger inga belöningar i efterhand.
    if (!haveGoal) skipDoneGoals(n);
    // Inkomsten räknas från nu, så att en gammal sparning inte ger en topp.
    if (!haveFinds || n.incomeSeen > n.stats.earned) n.incomeSeen = n.stats.earned;
    g = std::move(n);
    return true;
}

std::vector<std::string> checkInvariants(const Game& g) {
    const Content& c = content();
    std::vector<std::string> e;
    if (g.money < 0) e.push_back("negativa pengar");
    if ((int)g.carried.size() > g.capacity) e.push_back("bär mer än kapaciteten");
    for (int it : g.carried)
        if (it < 0 || it >= (int)c.items.size()) e.push_back("bär en okänd sak");
    if (g.pileLeft < 0 || g.pileLeft > g.pileTotal) e.push_back("berget har fel antal");
    if (g.cleared != (g.pileLeft <= 0)) e.push_back("cleared stämmer inte med berget");
    if (g.goal < 0 || g.goal > (int)c.goals.size()) e.push_back("målet är utanför listan");
    if (g.find.def < -1 || g.find.def >= (int)c.finds.size()) e.push_back("okänd konstig potatis");
    if (g.find.def >= 0 && (g.find.life < 0 || g.find.life > FIND_LIFE || g.pileLeft <= 0)) e.push_back("den konstiga potatisen har fel tid");
    if (g.luckyTime < 0 || g.twinTime < 0 || g.rocketTime < 0) e.push_back("negativ tid för en effekt");
    if (!std::isfinite(g.income) || g.income < 0) e.push_back("inkomsten är ogiltig");
    if (g.stats.soldBy.size() != c.items.size() || g.stats.madeBy.size() != c.items.size()) e.push_back("räknarna per sak har fel storlek");
    if (!std::isfinite(g.px) || !std::isfinite(g.pz)) e.push_back("spelarens position är ogiltig");
    float lim = placeOf(g).yardHalf;
    if (std::fabs(g.px) > lim || std::fabs(g.pz) > lim) e.push_back("spelaren är utanför gården");
    if (standIndex(g) < 0) e.push_back("gårdsståndet saknas");
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        if (s.def < 0 || s.def >= (int)c.stations.size()) { e.push_back("okänd station"); continue; }
        const StationDef& d = c.stations[s.def];
        if (s.in < 0 || s.in > d.inCap) e.push_back("fel antal i maskinens lager in");
        if (s.out < 0 || s.out > d.outCap) e.push_back("fel antal i maskinens lager ut");
        if ((int)s.jobs.size() > machineBatch(g, s.def)) e.push_back("för många saker i maskinen samtidigt");
        for (size_t k = i + 1; k < g.stations.size(); k++) {
            const Station& o = g.stations[k];
            float ax, az, bx, bz;
            stationHalf(s.def, s.rot, ax, az);
            stationHalf(o.def, o.rot, bx, bz);
            if (std::fabs(s.x - o.x) < ax + bx && std::fabs(s.z - o.z) < az + bz) e.push_back("stationer överlappar");
        }
        float hx, hz;
        stationHalf(s.def, s.rot, hx, hz);
        for (auto& b : g.belts)
            if (segToBox(b.ax, b.az, b.bx, b.bz, s.x, s.z, hx, hz) < BELT_CLEAR - 1e-3f) e.push_back("ett band går genom en station");
    }
    if ((int)g.belts.size() > g.beltsBought) e.push_back("fler band än som köpts");
    for (size_t d = 0; d < c.stations.size(); d++) {
        int have = 0;
        for (auto& s : g.stations) have += s.def == (int)d;
        if (c.stations[d].kind != StationKind::Stand && have > g.bought[d]) e.push_back("fler maskiner än som köpts");
    }
    for (size_t i = 0; i < g.belts.size(); i++) {
        const Belt& b = g.belts[i];
        float len = beltLength(b);
        if (!std::isfinite(len) || len < BELT_MIN - 0.01f || len > BELT_PIECE + 0.01f) e.push_back("bandet har fel längd");
        if (b.from >= (int)g.stations.size() || b.to >= (int)g.stations.size() || b.next >= (int)g.belts.size() || b.next == (int)i)
            e.push_back("bandet är kopplat till något som inte finns");
        for (size_t k = 0; k < b.items.size(); k++) {
            const BeltItem& it = b.items[k];
            if (it.item < 0 || it.item >= (int)c.items.size()) e.push_back("okänd sak på bandet");
            if (!(it.pos >= -1e-3f && it.pos <= len + 1e-3f)) e.push_back("sak utanför bandet");
            if (k > 0 && b.items[k - 1].pos - it.pos < BELT_GAP - 1e-3f) e.push_back("saker på bandet ligger för tätt eller i fel ordning");
        }
    }
    return e;
}

} // namespace sk
