// Spellogiken för Skrothögen.
#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace sk {

static const float PI_F = 3.14159265358979f;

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

// ------------------------------------------------------------ högen
static void updateFootprint(Game& g) {
    const PlaceDef& p = placeOf(g);
    float s = g.pile.empty() ? 0.0f : g.pile.back().shell;
    g.pileFootprint = g.pile.empty() ? 0.0f : std::max(0.6f, s * p.pileRadius + 0.25f);
}

static void generatePile(Game& g) {
    const Content& c = content();
    const PlaceDef& p = placeOf(g);
    int totalWeight = 0;
    for (auto& s : c.scrap) totalWeight += s.weight;
    g.pile.clear();
    g.pile.reserve(p.pileSize);
    for (int i = 0; i < p.pileSize; i++) {
        PilePiece pc;
        // Välj skrot efter vikt.
        int r = g.rng.below(totalWeight);
        for (size_t k = 0; k < c.scrap.size(); k++) {
            r -= c.scrap[k].weight;
            if (r < 0) { pc.scrap = (int)k; break; }
        }
        // En punkt i konen: r/R + y/H <= 1.
        float rr = 0, yy = 0;
        for (int tries = 0; tries < 64; tries++) {
            rr = std::sqrt((float)g.rng.unit());
            yy = (float)g.rng.unit();
            if (rr + yy <= 1.0f) break;
        }
        float ang = (float)g.rng.unit() * 2.0f * PI_F;
        pc.x = std::cos(ang) * rr * p.pileRadius;
        pc.z = std::sin(ang) * rr * p.pileRadius;
        pc.y = yy * p.pileHeight;
        pc.shell = std::min(1.0f, rr + yy);
        pc.yaw = (float)g.rng.unit() * 360.0f;
        pc.tilt = ((float)g.rng.unit() - 0.5f) * 70.0f;
        g.pile.push_back(pc);
    }
    // Inifrån och ut, så att back() är längst ut och högen krymper jämnt.
    std::stable_sort(g.pile.begin(), g.pile.end(),
                     [](const PilePiece& a, const PilePiece& b) { return a.shell < b.shell; });
    g.pileTotal = (int)g.pile.size();
    updateFootprint(g);
}

void newGame(Game& g, uint64_t seed, int place) {
    const Content& c = content();
    g = Game();
    g.seed = seed;
    g.place = place;
    g.rng.reseed(seed);
    generatePile(g);

    const PlaceDef& p = placeOf(g);
    g.px = 0.0f;
    g.pz = p.pileRadius + 5.3f;
    g.yaw = 0.0f;
    g.money = 0;
    g.owned.assign(c.upgrades.size(), 0);
    g.buildUnlocked.assign(c.stations.size(), 0);
    g.bought.assign(c.stations.size(), 0);

    // Startstationer: en ugn och en säljlåda på var sin sida om högen, nära
    // där spelaren börjar.
    Station ugn;
    ugn.def = c.stationIndex("ugn");
    ugn.x = p.pileRadius + 3.0f; ugn.z = 5.0f; ugn.rot = 0;
    Station salj;
    salj.def = c.stationIndex("saljlada");
    salj.x = -(p.pileRadius + 3.0f); salj.z = 5.5f; salj.rot = 0;
    g.stations.push_back(ugn);
    g.stations.push_back(salj);
}

// ------------------------------------------------------------ frågor
float walkSpeed(const Game& g) { return BASE_SPEED * (1.0f + g.speedPct / 100.0f); }

int sellPrice(const Game& g, int ingot) {
    const Content& c = content();
    if (ingot < 0 || ingot >= (int)c.ingots.size()) return 0;
    return (c.ingots[ingot].value * (100 + g.pricePct) + 50) / 100;
}

float smeltTime(const Game& g, int scrap) {
    const Content& c = content();
    if (scrap < 0 || scrap >= (int)c.scrap.size()) return 1.0f;
    return c.scrap[scrap].smeltTime / (1.0f + g.smeltPct / 100.0f);
}

int carriedCount(const Game& g, bool ingot) {
    int n = 0;
    for (auto& it : g.carried) if (it.ingot == ingot) n++;
    return n;
}

int carriedValue(const Game& g) {
    int v = 0;
    for (auto& it : g.carried) if (it.ingot) v += sellPrice(g, it.type);
    return v;
}

float cleanFraction(const Game& g) {
    if (g.pileTotal <= 0) return 1.0f;
    return 1.0f - (float)g.pile.size() / (float)g.pileTotal;
}

int pileLeft(const Game& g) { return (int)g.pile.size(); }

void stationHalf(int def, int rot, float& hx, float& hz) {
    const Content& c = content();
    const StationDef& d = c.stations[(def >= 0 && def < (int)c.stations.size()) ? def : 0];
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
        if (g.pile.empty()) return 1e9f;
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

static int freeSlots(const Game& g, const Station& s) {
    return std::max(0, g.furnaceSlots - (int)s.jobs.size());
}

std::string prompt(const Game& g, Target t) {
    const Content& c = content();
    char buf[160];
    if (t.kind == TargetKind::Pile) {
        if (g.pile.empty()) return "Högen är borta!";
        if ((int)g.carried.size() >= g.capacity) {
            std::snprintf(buf, sizeof buf, "Händerna är fulla (%d/%d)", (int)g.carried.size(), g.capacity);
            return buf;
        }
        const ScrapDef& top = c.scrap[g.pile.back().scrap];
        std::snprintf(buf, sizeof buf, "E: Plocka %s", top.name.c_str());
        return buf;
    }
    if (t.kind != TargetKind::Station || t.index < 0 || t.index >= (int)g.stations.size()) return "";
    const Station& s = g.stations[t.index];
    const StationDef& d = c.stations[s.def];
    int space = g.capacity - (int)g.carried.size();
    if (d.kind == StationKind::Furnace) {
        int scrapHeld = carriedCount(g, false);
        if (!s.output.empty() && space > 0) {
            int n = std::min(space, (int)s.output.size());
            std::snprintf(buf, sizeof buf, "E: Ta %d %s", n, n == 1 ? "tacka" : "tackor");
            return buf;
        }
        if (scrapHeld > 0 && freeSlots(g, s) > 0) {
            int n = std::min(scrapHeld, freeSlots(g, s));
            std::snprintf(buf, sizeof buf, "E: Lägg i %d i ugnen (%d/%d platser)", n, (int)s.jobs.size(), g.furnaceSlots);
            return buf;
        }
        if (!s.output.empty() && space <= 0) return "Händerna är fulla";
        if (!s.jobs.empty()) {
            float left = 0;
            for (auto& j : s.jobs) left = std::max(left, j.left);
            if ((int)s.output.size() >= OUTPUT_CAP) return "Ugnen är full: ta tackorna";
            std::snprintf(buf, sizeof buf, "Smälter... %.0f s", std::ceil(left));
            return buf;
        }
        return "Ugn: bär hit skrot";
    }
    // Säljlåda
    int ingots = carriedCount(g, true);
    if (ingots > 0) {
        std::snprintf(buf, sizeof buf, "E: Sälj %d %s (+%d kr)", ingots, ingots == 1 ? "tacka" : "tackor", carriedValue(g));
        return buf;
    }
    return "Säljlåda: bär hit tackor";
}

// ------------------------------------------------------------ handlingar
bool pick(Game& g) {
    const Content& c = content();
    if (g.pile.empty() || g.pickCooldown > 0.0f) return false;
    if ((int)g.carried.size() >= g.capacity) return false;
    if (!inReach(g, {TargetKind::Pile, -1})) return false;
    PilePiece pc = g.pile.back();
    g.pile.pop_back();
    g.carried.push_back({false, pc.scrap});
    g.pickCooldown = PICK_COOLDOWN;
    g.stats.picked++;
    updateFootprint(g);
    emit(g, Msg::Picked, pc.scrap, -1, c.scrap[pc.scrap].name);
    if (g.pile.empty() && !g.cleared) {
        g.cleared = true;
        g.stats.clearedAt = g.stats.time;
        emit(g, Msg::Cleared, 0, -1, placeOf(g).name + " är ren!");
    }
    return true;
}

bool deposit(Game& g, int st) {
    const Content& c = content();
    if (st < 0 || st >= (int)g.stations.size()) return false;
    Station& s = g.stations[st];
    if (c.stations[s.def].kind != StationKind::Furnace) return false;
    if (!inReach(g, {TargetKind::Station, st})) return false;
    int put = 0;
    for (size_t i = 0; i < g.carried.size() && freeSlots(g, s) > 0;) {
        if (!g.carried[i].ingot) {
            SmeltJob j;
            j.scrap = g.carried[i].type;
            j.total = smeltTime(g, j.scrap);
            j.left = j.total;
            s.jobs.push_back(j);
            g.carried.erase(g.carried.begin() + (long)i);
            put++;
        } else {
            i++;
        }
    }
    if (put > 0) emit(g, Msg::Deposited, put, st, "");
    return put > 0;
}

bool takeOutput(Game& g, int st) {
    const Content& c = content();
    if (st < 0 || st >= (int)g.stations.size()) return false;
    Station& s = g.stations[st];
    if (c.stations[s.def].kind != StationKind::Furnace) return false;
    if (!inReach(g, {TargetKind::Station, st})) return false;
    int took = 0;
    while (!s.output.empty() && (int)g.carried.size() < g.capacity) {
        g.carried.push_back({true, s.output.front()});
        s.output.erase(s.output.begin());
        took++;
    }
    if (took > 0) emit(g, Msg::Took, took, st, "");
    return took > 0;
}

bool sell(Game& g, int st) {
    const Content& c = content();
    if (st < 0 || st >= (int)g.stations.size()) return false;
    if (c.stations[g.stations[st].def].kind != StationKind::SellBox) return false;
    if (!inReach(g, {TargetKind::Station, st})) return false;
    int total = 0, n = 0;
    for (size_t i = 0; i < g.carried.size();) {
        if (g.carried[i].ingot) {
            total += sellPrice(g, g.carried[i].type);
            n++;
            g.carried.erase(g.carried.begin() + (long)i);
        } else {
            i++;
        }
    }
    if (n == 0) return false;
    g.money += total;
    g.stats.ingotsSold += n;
    g.stats.earned += total;
    emit(g, Msg::Sold, total, st, "+" + std::to_string(total) + " kr");
    return true;
}

bool interact(Game& g, Target t) {
    const Content& c = content();
    if (t.kind == TargetKind::Pile) return pick(g);
    if (t.kind != TargetKind::Station || t.index < 0 || t.index >= (int)g.stations.size()) return false;
    const Station& s = g.stations[t.index];
    if (c.stations[s.def].kind == StationKind::Furnace) {
        // Först ta färdiga tackor, annars lägga i skrot.
        if (takeOutput(g, t.index)) return true;
        return deposit(g, t.index);
    }
    return sell(g, t.index);
}

// ------------------------------------------------------------ uppgraderingar
bool canBuy(const Game& g, int u, std::string* why) {
    const Content& c = content();
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    if (u < 0 || u >= (int)c.upgrades.size()) return fail("Finns inte.");
    const UpgradeDef& d = c.upgrades[u];
    if (d.comingLater) return fail("Kommer i nästa steg.");
    if (g.owned[u]) return fail("Redan köpt.");
    for (int r : d.reqIdx)
        if (r >= 0 && !g.owned[r]) {
            if (why) *why = "Kräver " + c.upgrades[r].name + ".";
            return false;
        }
    if (g.money < d.cost) return fail("Inte råd.");
    return true;
}

static void applyUpgrade(Game& g, int u) {
    const Content& c = content();
    for (auto& e : c.upgrades[u].effects) {
        switch (e.kind) {
            case UpFx::Carry: g.capacity = std::max(g.capacity, e.a); break;
            case UpFx::Speed: g.speedPct += e.a; break;
            case UpFx::SmeltSpeed: g.smeltPct += e.a; break;
            case UpFx::FurnaceSlots: g.furnaceSlots = std::max(g.furnaceSlots, e.a); break;
            case UpFx::Price: g.pricePct += e.a; break;
            case UpFx::UnlockBuild:
                if (e.refIdx >= 0 && e.refIdx < (int)g.buildUnlocked.size()) g.buildUnlocked[e.refIdx] = 1;
                break;
        }
    }
}

bool buy(Game& g, int u) {
    if (!canBuy(g, u)) return false;
    const Content& c = content();
    g.money -= c.upgrades[u].cost;
    g.owned[u] = 1;
    applyUpgrade(g, u);
    emit(g, Msg::Bought, u, -1, "Köpt: " + c.upgrades[u].name);
    return true;
}

// ------------------------------------------------------------ bygga
int stationCost(const Game& g, int def) {
    const Content& c = content();
    if (def < 0 || def >= (int)c.stations.size()) return 0;
    double cost = c.stations[def].cost;
    for (int i = 0; i < g.bought[def]; i++) cost *= 1.0 + c.stations[def].costStepPct / 100.0;
    return (int)std::lround(cost);
}

bool canPlace(const Game& g, int def, float x, float z, int rot, int ignore, std::string* why) {
    const Content& c = content();
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    if (def < 0 || def >= (int)c.stations.size()) return fail("Finns inte.");
    if (!std::isfinite(x) || !std::isfinite(z)) return fail("Ogiltig plats.");
    float hx, hz;
    stationHalf(def, rot & 3, hx, hz);
    float lim = placeOf(g).yardHalf - 0.4f;
    if (x - hx < -lim || x + hx > lim || z - hz < -lim || z + hz > lim) return fail("Utanför gården.");
    // Inte i högen.
    if (!g.pile.empty()) {
        float d = distToBox(0.0f, 0.0f, x, z, hx, hz);
        if (d < g.pileFootprint + 0.3f) return fail("För nära högen.");
    }
    // Inte i andra stationer.
    for (size_t i = 0; i < g.stations.size(); i++) {
        if ((int)i == ignore) continue;
        const Station& s = g.stations[i];
        float sx, sz;
        stationHalf(s.def, s.rot, sx, sz);
        if (std::fabs(s.x - x) < sx + hx + 0.2f && std::fabs(s.z - z) < sz + hz + 0.2f) return fail("Krockar med något.");
    }
    // Inte där spelaren står.
    if (distToBox(g.px, g.pz, x, z, hx, hz) < PLAYER_RADIUS + 0.05f) return fail("Du står i vägen.");
    return true;
}

bool canAffordBuild(const Game& g, int def, std::string* why) {
    const Content& c = content();
    if (def < 0 || def >= (int)c.stations.size()) { if (why) *why = "Finns inte."; return false; }
    if (!g.buildUnlocked[def]) {
        if (why) *why = "Lås upp " + c.upgrades[c.stations[def].unlockIdx].name + " först.";
        return false;
    }
    if (g.money < stationCost(g, def)) { if (why) *why = "Inte råd."; return false; }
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
    emit(g, Msg::Built, def, (int)g.stations.size() - 1, "Byggt: " + c.stations[def].name);
    return true;
}

bool canMove(const Game& g, int st, std::string* why) {
    const Content& c = content();
    if (st < 0 || st >= (int)g.stations.size()) { if (why) *why = "Finns inte."; return false; }
    const Station& s = g.stations[st];
    if (c.stations[s.def].kind == StationKind::Furnace && (!s.jobs.empty() || !s.output.empty())) {
        if (why) *why = "Töm ugnen först.";
        return false;
    }
    return true;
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
    if (!g.pile.empty() && std::sqrt(x * x + z * z) < g.pileFootprint + r) return true;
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
    for (size_t si = 0; si < g.stations.size(); si++) {
        Station& s = g.stations[si];
        if (c.stations[s.def].kind != StationKind::Furnace) continue;
        for (size_t i = 0; i < s.jobs.size();) {
            SmeltJob& j = s.jobs[i];
            j.left = std::max(0.0f, j.left - dt);
            const ScrapDef& sd = c.scrap[j.scrap];
            if (j.left <= 0.0f && (int)s.output.size() + sd.ingotCount <= OUTPUT_CAP) {
                for (int k = 0; k < sd.ingotCount; k++) s.output.push_back(sd.ingotIdx);
                g.stats.smelted++;
                emit(g, Msg::Smelted, sd.ingotIdx, (int)si, c.ingots[sd.ingotIdx].name);
                s.jobs.erase(s.jobs.begin() + (long)i);
            } else {
                i++;
            }
        }
    }
}

// ------------------------------------------------------------ sparning
// Enkelt textformat: en nyckel per rad. Högen återskapas från seed.
std::string saveGame(const Game& g) {
    const Content& c = content();
    std::ostringstream o;
    o.setf(std::ios::fixed);
    o.precision(4);
    o << "skrothogen 1\n";
    o << "seed " << g.seed << "\n";
    o << "place " << c.places[g.place].id << "\n";
    o << "pile " << g.pile.size() << "\n";
    o << "player " << g.px << " " << g.pz << " " << g.yaw << " " << g.pitch << "\n";
    o << "money " << g.money << "\n";
    o << "cooldown " << g.pickCooldown << "\n";
    o << "cleared " << (g.cleared ? 1 : 0) << "\n";
    o << "stats " << g.stats.time << " " << g.stats.picked << " " << g.stats.smelted << " "
      << g.stats.ingotsSold << " " << g.stats.earned << " " << g.stats.clearedAt << "\n";
    for (auto& it : g.carried)
        o << "carry " << (it.ingot ? "tacka " + c.ingots[it.type].id : "skrot " + c.scrap[it.type].id) << "\n";
    for (size_t i = 0; i < c.upgrades.size(); i++)
        if (g.owned[i]) o << "owned " << c.upgrades[i].id << "\n";
    for (size_t i = 0; i < c.stations.size(); i++)
        o << "bought " << c.stations[i].id << " " << g.bought[i] << "\n";
    for (auto& s : g.stations) {
        o << "station " << c.stations[s.def].id << " " << s.x << " " << s.z << " " << s.rot << "\n";
        for (auto& j : s.jobs) o << "job " << c.scrap[j.scrap].id << " " << j.left << " " << j.total << "\n";
        for (int t : s.output) o << "out " << c.ingots[t].id << "\n";
    }
    o << "end\n";
    return o.str();
}

bool loadGame(Game& g, const std::string& text, std::string* err) {
    const Content& c = content();
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    std::istringstream in(text);
    std::string line, key;
    if (!std::getline(in, line) || line.rfind("skrothogen 1", 0) != 0) return fail("Okänt sparformat.");

    uint64_t seed = 0;
    int place = 0, pileCount = -1;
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
            if (p < 0) return fail("Okänd plats " + id);
            place = p;
        }
        else if (key == "pile") ls >> pileCount;
        else if (key == "end") { ended = true; break; }
        else pending.push_back(line);
    }
    if (!haveSeed || pileCount < 0 || !ended) return fail("Sparfilen är ofullständig.");

    newGame(n, seed, place);
    if (pileCount > (int)n.pile.size()) return fail("Fel antal i högen.");
    n.pile.resize((size_t)pileCount);
    updateFootprint(n);
    n.stations.clear();
    Station* cur = nullptr;
    for (auto& l : pending) {
        std::istringstream ls(l);
        ls >> key;
        if (key == "player") ls >> n.px >> n.pz >> n.yaw >> n.pitch;
        else if (key == "money") ls >> n.money;
        else if (key == "cooldown") ls >> n.pickCooldown;
        else if (key == "cleared") { int v = 0; ls >> v; n.cleared = v != 0; }
        else if (key == "stats") ls >> n.stats.time >> n.stats.picked >> n.stats.smelted >> n.stats.ingotsSold >> n.stats.earned >> n.stats.clearedAt;
        else if (key == "carry") {
            std::string kind, id; ls >> kind >> id;
            CarryItem it;
            it.ingot = kind == "tacka";
            it.type = it.ingot ? c.ingotIndex(id) : c.scrapIndex(id);
            if (it.type < 0) return fail("Okänd sak " + id);
            n.carried.push_back(it);
        }
        else if (key == "owned") {
            std::string id; ls >> id;
            int u = c.upgradeIndex(id);
            if (u < 0) return fail("Okänd uppgradering " + id);
            if (!n.owned[u]) { n.owned[u] = 1; applyUpgrade(n, u); }
        }
        else if (key == "bought") {
            std::string id; int v = 0; ls >> id >> v;
            int s = c.stationIndex(id);
            if (s < 0) return fail("Okänd station " + id);
            n.bought[s] = std::max(0, v);
        }
        else if (key == "station") {
            std::string id; Station s; ls >> id >> s.x >> s.z >> s.rot;
            s.def = c.stationIndex(id);
            if (s.def < 0) return fail("Okänd station " + id);
            s.rot &= 3;
            n.stations.push_back(s);
            cur = &n.stations.back();
        }
        else if (key == "job") {
            std::string id; SmeltJob j; ls >> id >> j.left >> j.total;
            j.scrap = c.scrapIndex(id);
            if (!cur || j.scrap < 0) return fail("Felaktigt jobb i sparfilen.");
            cur->jobs.push_back(j);
        }
        else if (key == "out") {
            std::string id; ls >> id;
            int t = c.ingotIndex(id);
            if (!cur || t < 0) return fail("Felaktig tacka i sparfilen.");
            cur->output.push_back(t);
        }
    }
    if (n.money < 0 || (int)n.carried.size() > n.capacity) return fail("Sparfilen har orimliga värden.");
    g = std::move(n);
    return true;
}

std::vector<std::string> checkInvariants(const Game& g) {
    const Content& c = content();
    std::vector<std::string> e;
    if (g.money < 0) e.push_back("negativa pengar");
    if ((int)g.carried.size() > g.capacity) e.push_back("bär mer än kapaciteten");
    if ((int)g.pile.size() > g.pileTotal) e.push_back("högen har växt");
    if (g.cleared != g.pile.empty()) e.push_back("cleared stämmer inte med högen");
    if (!std::isfinite(g.px) || !std::isfinite(g.pz)) e.push_back("spelarens position är ogiltig");
    float lim = placeOf(g).yardHalf;
    if (std::fabs(g.px) > lim || std::fabs(g.pz) > lim) e.push_back("spelaren är utanför gården");
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        if (s.def < 0 || s.def >= (int)c.stations.size()) { e.push_back("okänd station"); continue; }
        if ((int)s.jobs.size() > g.furnaceSlots) e.push_back("för många jobb i ugnen");
        if ((int)s.output.size() > OUTPUT_CAP) e.push_back("för många tackor i ugnen");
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
