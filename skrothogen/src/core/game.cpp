// Spellogiken för Potato Mountain. Text som syns i spelet är på engelska.
#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace sk {

static void emit(Game& g, Msg m, int a, int station, std::string text) {
    GameEvent e;
    e.msg = m; e.a = a; e.station = station; e.text = std::move(text);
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
    g.owned.assign(c.upgrades.size(), 0);
    g.buildUnlocked.assign(c.stations.size(), 0);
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
float walkSpeed(const Game& g) { return BASE_SPEED * (1.0f + g.walkPct / 100.0f); }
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

static float distToBox(float px, float pz, float cx, float cz, float hx, float hz) {
    float dx = std::max(0.0f, std::fabs(px - cx) - hx);
    float dz = std::max(0.0f, std::fabs(pz - cz) - hz);
    return std::sqrt(dx * dx + dz * dz);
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
    return 1e9f;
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
    if (t.kind != TargetKind::Station || t.index < 0 || t.index >= (int)g.stations.size()) return "";
    const Station& s = g.stations[t.index];
    const StationDef& d = defOf(s.def);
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
    g.pileLeft--;
    g.carried.push_back(0);
    g.pickCooldown = pickInterval(g);
    g.stats.picked++;
    updateFootprint(g);
    emit(g, Msg::Picked, 0, -1, content().items[0].name);
    if (g.pileLeft <= 0 && !g.cleared) {
        g.cleared = true;
        g.stats.clearedAt = g.stats.time;
        emit(g, Msg::Cleared, 0, -1, "The mountain is gone!");
    }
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
    if (!isMachine(g, st) || !inReach(g, {TargetKind::Station, st})) return false;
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
    if (t.kind != TargetKind::Station || t.index < 0 || t.index >= (int)g.stations.size()) return false;
    if (defOf(g.stations[t.index].def).kind == StationKind::Stand) return sell(g, t.index);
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
    if (g.money < d.cost) return fail("Not enough coins.");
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
            case UpFx::UnlockBuild: if (ref) g.buildUnlocked[e.refIdx] = 1; break;
            case UpFx::MachineSpeed: if (ref) g.speedPct[e.refIdx] += e.a; break;
            case UpFx::MachineBatch: if (ref) g.batch[e.refIdx] = std::max(g.batch[e.refIdx], e.a); break;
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
    return def >= 0 && def < (int)c.stations.size() && c.stations[def].kind == StationKind::Machine &&
           c.stations[def].unlockIdx >= 0;
}

int stationCost(const Game& g, int def) {
    if (!buildable(def)) return 0;
    const StationDef& d = defOf(def);
    int paid = g.bought[def] - d.freeFirst;
    if (paid < 0) return 0;
    double cost = d.cost;
    for (int i = 0; i < paid; i++) cost *= 1.0 + d.costStepPct / 100.0;
    return (int)std::lround(cost);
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
    if (g.pileLeft > 0) {
        float d = distToBox(0.0f, 0.0f, x, z, hx, hz);
        if (d < g.pileFootprint + 0.3f) return fail("Too close to the mountain.");
    }
    for (size_t i = 0; i < g.stations.size(); i++) {
        if ((int)i == ignore) continue;
        const Station& s = g.stations[i];
        float sx, sz;
        stationHalf(s.def, s.rot, sx, sz);
        if (std::fabs(s.x - x) < sx + hx + 0.2f && std::fabs(s.z - z) < sz + hz + 0.2f) return fail("Something is in the way.");
    }
    if (distToBox(g.px, g.pz, x, z, hx, hz) < PLAYER_RADIUS + 0.05f) return fail("You're standing there.");
    return true;
}

bool canAffordBuild(const Game& g, int def, std::string* why) {
    const Content& c = content();
    if (!buildable(def)) { if (why) *why = "Can't be built."; return false; }
    if (!g.buildUnlocked[def]) {
        if (why) *why = "Unlock " + c.upgrades[c.stations[def].unlockIdx].name + " first.";
        return false;
    }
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
    emit(g, Msg::Moved, s.def, st, "");
    return true;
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

// ------------------------------------------------------------ tid
void update(Game& g, float dt) {
    const Content& c = content();
    if (!(dt > 0.0f)) return;
    if (dt > 0.5f) dt = 0.5f;
    g.stats.time += dt;
    g.pickCooldown = std::max(0.0f, g.pickCooldown - dt);
    bool holding = g.workHold > 0.0f;
    g.workHold = std::max(0.0f, g.workHold - dt);
    if (!holding) g.workStation = -1;

    for (size_t si = 0; si < g.stations.size(); si++) {
        Station& s = g.stations[si];
        const StationDef& d = c.stations[s.def];
        if (d.kind != StationKind::Machine) continue;
        int cap = machineBatch(g, s.def);
        while ((int)s.jobs.size() < cap && s.in > 0) {
            s.in--;
            s.jobs.push_back(workTime(g, s.def));
        }
        bool running = !d.manual || (holding && g.workStation == (int)si && inReach(g, {TargetKind::Station, (int)si}));
        if (!running) continue;
        for (size_t i = 0; i < s.jobs.size();) {
            s.jobs[i] = std::max(0.0f, s.jobs[i] - dt);
            if (s.jobs[i] <= 0.0f && s.out < d.outCap) {
                s.out++;
                g.stats.made++;
                emit(g, Msg::Made, d.outputIdx, (int)si, c.items[d.outputIdx].name);
                s.jobs.erase(s.jobs.begin() + (long)i);
            } else {
                i++;
            }
        }
    }
}

// ------------------------------------------------------------ sparning
// Enkelt textformat: en nyckel per rad.
std::string saveGame(const Game& g) {
    const Content& c = content();
    std::ostringstream o;
    o.setf(std::ios::fixed);
    o.precision(4);
    o << "potatomountain 1\n";
    o << "seed " << g.seed << "\n";
    o << "place " << c.places[g.place].id << "\n";
    o << "pile " << g.pileLeft << " " << g.pileTotal << "\n";
    o << "player " << g.px << " " << g.pz << " " << g.yaw << " " << g.pitch << "\n";
    o << "money " << g.money << " " << g.moneyFrac << "\n";
    o << "cooldown " << g.pickCooldown << "\n";
    o << "cleared " << (g.cleared ? 1 : 0) << "\n";
    o << "stats " << g.stats.time << " " << g.stats.picked << " " << g.stats.made << " "
      << g.stats.sold << " " << g.stats.earned << " " << g.stats.clearedAt << "\n";
    for (int it : g.carried) o << "carry " << c.items[it].id << "\n";
    for (size_t i = 0; i < c.upgrades.size(); i++)
        if (g.owned[i]) o << "owned " << c.upgrades[i].id << "\n";
    for (size_t i = 0; i < c.stations.size(); i++)
        if (g.bought[i]) o << "bought " << c.stations[i].id << " " << g.bought[i] << "\n";
    for (auto& s : g.stations) {
        o << "station " << c.stations[s.def].id << " " << s.x << " " << s.z << " " << s.rot << " " << s.in << " " << s.out << "\n";
        for (float j : s.jobs) o << "job " << j << "\n";
    }
    o << "end\n";
    return o.str();
}

bool loadGame(Game& g, const std::string& text, std::string* err) {
    const Content& c = content();
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    std::istringstream in(text);
    std::string line, key;
    if (!std::getline(in, line) || line.rfind("potatomountain 1", 0) != 0) return fail("Unknown save format.");

    uint64_t seed = 0;
    int place = 0;
    int64_t left = -1, total = -1;
    Game n;
    bool haveSeed = false, ended = false;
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
        else if (key == "stats") ls >> n.stats.time >> n.stats.picked >> n.stats.made >> n.stats.sold >> n.stats.earned >> n.stats.clearedAt;
        else if (key == "carry") {
            std::string id; ls >> id;
            int it = c.itemIndex(id);
            if (it < 0) return fail("Unknown thing " + id);
            n.carried.push_back(it);
        }
        else if (key == "owned") {
            std::string id; ls >> id;
            int u = c.upgradeIndex(id);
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
            if ((int)cur->jobs.size() < machineBatch(n, cur->def)) cur->jobs.push_back(std::max(0.0f, j));
        }
    }
    if (n.money < 0 || (int)n.carried.size() > n.capacity) return fail("The save has impossible values.");
    if (standIndex(n) < 0) return fail("The save has no Farm Stand.");
    n.cleared = n.pileLeft <= 0;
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
    }
    return e;
}

} // namespace sk
