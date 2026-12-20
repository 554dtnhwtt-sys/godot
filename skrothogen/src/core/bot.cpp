#include "bot.h"

#include <algorithm>
#include <cmath>

namespace sk {

// Ordning som boten köper i (billigt och nyttigt först). "+id" köper och
// ställer ut något ur bygglistan; "+belt" är bandet från bergets fot till
// tvättbaljan och "+pot_line" bandet från frityrgrytan till ståndet.
static const char* BUY_ORDER[] = {
    "bucket", "+wash_tub", "price_sign", "gloves", "rubber_boots", "scrub_brush", "sack", "+peeler",
    "bigger_stand", "sharp_blade", "running_boots", "+fry_pot", "wheelbarrow", "big_pot", "+belt",
    "painted_sign", "fast_belts", "+pot_line", "+scoop", "+wash_drum", "big_scoop",
    "+roller_peeler", "water_jets", "+slicer", "+chip_fryer", "slicer_blades", "long_fryer",
};

bool allBought(const Game& g) {
    const Content& c = content();
    for (size_t i = 0; i < c.upgrades.size(); i++)
        if (!c.upgrades[i].comingLater && !g.owned[i]) return false;
    for (size_t k = 0; k < c.shop.size(); k++)
        if (!shopOwned(g, (int)k)) return false;
    return true;
}

static const StationDef& defAt(const Game& g, int st) { return content().stations[g.stations[st].def]; }

// Närmaste maskin som tar emot saken och har plats.
static int machineFor(const Game& g, int item) {
    int best = -1;
    float bestD = 1e9f;
    for (size_t i = 0; i < g.stations.size(); i++) {
        const StationDef& d = defAt(g, (int)i);
        if (d.kind != StationKind::Machine || d.inputIdx != item) continue;
        if (g.stations[i].in >= d.inCap) continue;
        float dd = distanceTo(g, {TargetKind::Station, (int)i});
        if (dd < bestD) { bestD = dd; best = (int)i; }
    }
    return best;
}

// Ett band hämtar redan det färdiga från stationen.
static bool autoPulls(const Game& g, int st) {
    for (auto& b : g.belts)
        if (b.from == st) return true;
    return false;
}

// Bandbiten som börjar i punkten, eller -1.
static int beltStartingAt(const Game& g, float x, float z) {
    for (size_t i = 0; i < g.belts.size(); i++)
        if (std::fabs(g.belts[i].ax - x) < 0.05f && std::fabs(g.belts[i].az - z) < 0.05f) return (int)i;
    return -1;
}

// Följer bandet från biten och svarar om det slutar vid stationen.
static bool chainReaches(const Game& g, int belt, int to) {
    for (int hop = 0; hop < 80 && belt >= 0; hop++) {
        if (g.belts[belt].to == to) return true;
        belt = g.belts[belt].next;
    }
    return false;
}

static bool hasMachineFor(const Game& g, int item) {
    for (size_t i = 0; i < g.stations.size(); i++) {
        const StationDef& d = defAt(g, (int)i);
        if (d.kind == StationKind::Machine && d.inputIdx == item) return true;
    }
    return false;
}

// Vart ska boten gå härnäst?
Target Bot::chooseTask(const Game& g) const {
    int space = g.capacity - (int)g.carried.size();
    int stand = standIndex(g);

    // Står boten vid en manuell maskin som har jobb: fortsätt veva.
    for (size_t i = 0; i < g.stations.size(); i++)
        if (canWork(g, (int)i)) return {TargetKind::Station, (int)i};

    // En konstig potatis på berget: hämta den innan den försvinner.
    if (cfg_.takeFinds && g.find.def >= 0) return {TargetKind::Find, -1};

    // Fulla händer med råpotatis: töm dem på bandet till tvättbaljan om det har plats.
    bool onlyRaw = !g.carried.empty() && std::all_of(g.carried.begin(), g.carried.end(), [](int it) { return it == 0; });
    if (onlyRaw && (space == 0 || g.pileLeft <= 0) && hasRaw_) {
        int b = beltStartingAt(g, rawX_, rawZ_);
        if (b >= 0 && g.belts[b].items.size() + 1 < (size_t)(beltLength(g.belts[b]) / BELT_GAP)) {
            Target t{TargetKind::Belt, b};
            t.at = beltLength(g.belts[b]);
            return t;
        }
    }
    // Bär den något som en maskin tar emot? Råpotatis bärs dit när händerna är fulla.
    for (int it : g.carried) {
        if (it == 0 && space > 0 && g.pileLeft > 0) continue;
        int m = machineFor(g, it);
        if (m >= 0) return {TargetKind::Station, m};
    }
    // En manuell maskin har saker som väntar.
    {
        int best = -1;
        float bestD = 1e9f;
        for (size_t i = 0; i < g.stations.size(); i++) {
            const Station& s = g.stations[i];
            const StationDef& d = defAt(g, (int)i);
            if (d.kind != StationKind::Machine || !d.manual) continue;
            if ((s.in == 0 && s.jobs.empty()) || s.out >= d.outCap) continue;
            float dd = distanceTo(g, {TargetKind::Station, (int)i});
            if (dd < bestD) { bestD = dd; best = (int)i; }
        }
        if (best >= 0) return {TargetKind::Station, best};
    }
    // Bär den något färdigt (som ingen maskin tar emot): sälj det, utom
    // råpotatis när det finns plats kvar i händerna.
    bool rawOnly = true, anyFinal = false;
    for (int it : g.carried) {
        if (it != 0) rawOnly = false;
        if (!hasMachineFor(g, it) && it != 0) anyFinal = true;
    }
    // Fulla händer som ingen maskin tar emot just nu: sälj hellre än att stå still.
    if (space == 0 && stand >= 0) return {TargetKind::Station, stand};
    // Hämta det maskinerna har gjort, om händerna inte är fulla av sådant som ska vidare.
    if (space > 0 && (g.carried.empty() || !rawOnly)) {
        int best = -1;
        float bestD = 1e9f;
        // Det som kommit längst i kedjan först, så att inget lager blir stående fullt.
        int bestV = -1;
        for (size_t i = 0; i < g.stations.size(); i++) {
            const StationDef& d = defAt(g, (int)i);
            if (d.kind != StationKind::Machine || g.stations[i].out == 0 || autoPulls(g, (int)i)) continue;
            int v = content().items[d.outputIdx].value;
            float dd = distanceTo(g, {TargetKind::Station, (int)i});
            if (v > bestV || (v == bestV && dd < bestD)) { bestV = v; bestD = dd; best = (int)i; }
        }
        if (best >= 0) return {TargetKind::Station, best};
    }
    if (anyFinal && stand >= 0) return {TargetKind::Station, stand};
    if (space > 0 && g.pileLeft > 0) return {TargetKind::Pile, -1};
    if (!g.carried.empty() && stand >= 0) return {TargetKind::Station, stand};
    return {};
}

// Söker en väg runt hindren på ett rutnät, från spelaren till en plats där
// målet når. Används bara när boten har kört fast, så det får ta en stund.
bool Bot::findPath(Game& g, Target t) {
    path_.clear();
    const float cell = 0.4f;
    float lim = placeOf(g).yardHalf;
    int n = (int)(2 * lim / cell);
    auto toX = [&](int i) { return -lim + (i + 0.5f) * cell; };
    auto toI = [&](float x) { return std::clamp((int)((x + lim) / cell), 0, n - 1); };
    std::vector<int> prev(n * n, -1);
    std::vector<uint8_t> state(n * n, 0); // 0 okänd, 1 fri, 2 blockerad
    float ox = g.px, oz = g.pz;
    auto freeCell = [&](int id) {
        if (state[id] == 0) state[id] = blocked(g, toX(id % n), toX(id / n), PLAYER_RADIUS + 0.05f) ? 2 : 1;
        return state[id] == 1;
    };
    auto goal = [&](int id) {
        g.px = toX(id % n); g.pz = toX(id / n);
        bool ok = distanceTo(g, t) <= REACH - 0.15f;
        g.px = ox; g.pz = oz;
        return ok;
    };
    int start = toI(oz) * n + toI(ox);
    std::vector<int> queue = {start};
    prev[start] = start;
    int found = -1;
    for (size_t q = 0; q < queue.size() && found < 0; q++) {
        int id = queue[q];
        if (id != start && goal(id)) { found = id; break; }
        int ix = id % n, iz = id / n;
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                int jx = ix + dx, jz = iz + dz;
                if ((dx == 0 && dz == 0) || jx < 0 || jz < 0 || jx >= n || jz >= n) continue;
                int j = jz * n + jx;
                if (prev[j] >= 0 || !freeCell(j)) continue;
                if (dx != 0 && dz != 0 && (!freeCell(iz * n + jx) || !freeCell(jz * n + ix))) continue;
                prev[j] = id;
                queue.push_back(j);
            }
    }
    if (found < 0) return false;
    for (int id = found; id != start; id = prev[id]) path_.push_back({toX(id % n), toX(id / n)});
    std::reverse(path_.begin(), path_.end());
    pathFor_ = t;
    return true;
}

bool Bot::walkTo(Game& g, Target t, float dt) {
    if (inReach(g, t)) { path_.clear(); return true; }
    float tx = 0, tz = 0;
    if (t.kind == TargetKind::Station) {
        tx = g.stations[t.index].x;
        tz = g.stations[t.index].z;
    }
    if (t.kind == TargetKind::Belt) beltPoint(g.belts[t.index], t.at, tx, tz);
    if (t.kind == TargetKind::Find) { tx = g.find.x; tz = g.find.z; }
    if (!path_.empty() && !(pathFor_ == t)) path_.clear();
    if (!path_.empty()) {
        tx = path_.front().first;
        tz = path_.front().second;
    }
    float dx = tx - g.px, dz = tz - g.pz;
    float len = std::sqrt(dx * dx + dz * dz);
    if (!path_.empty() && len < 0.25f) {
        path_.erase(path_.begin());
        return inReach(g, t);
    }
    if (len < 1e-4f) return inReach(g, t);
    float stepLen = std::min(len, walkSpeed(g) * dt);
    float bx = g.px, bz = g.pz;
    movePlayer(g, dx / len * stepLen, dz / len * stepLen);
    if (std::fabs(g.px - bx) + std::fabs(g.pz - bz) < stepLen * 0.3f) {
        // Fast mot berget eller en maskin: sök en väg runt.
        if (!findPath(g, t)) path_.clear();
    }
    return inReach(g, t);
}

// Glappet mellan en tänkt maskin och de som redan står där.
static bool roomAround(const Game& g, int def, float x, float z, float gap) {
    float hx, hz;
    stationHalf(def, 0, hx, hz);
    for (const Station& s : g.stations) {
        float sx, sz;
        stationHalf(s.def, s.rot, sx, sz);
        float dx = std::fabs(x - s.x) - hx - sx, dz = std::fabs(z - s.z) - hz - sz;
        if (dx < gap && dz < gap) return false;
    }
    return true;
}

// Ställer en maskin bredvid vägen mellan berget och ståndet, med plats att gå
// runt den, så att vägen dit förblir fri.
static bool placeNearStand(Game& g, int def) {
    const PlaceDef& p = placeOf(g);
    int stand = standIndex(g);
    float base = stand >= 0 ? std::atan2(g.stations[stand].z, g.stations[stand].x) : 1.5707963f;
    float dx = std::cos(base), dz = std::sin(base);
    for (float d = p.pileRadius + 2.6f; d < p.yardHalf - 1.0f; d += 0.8f)
        for (float side : {2.4f, -2.4f, 3.8f, -3.8f}) {
            float x = dx * d - dz * side, z = dz * d + dx * side;
            if (canPlace(g, def, x, z, 0) && roomAround(g, def, x, z, 1.3f)) return buildStation(g, def, x, z, 0);
        }
    return false;
}

// ------------------------------------------------------------ band och automatik
static int firstOf(const Game& g, const char* id) {
    int def = content().stationIndex(id);
    for (size_t i = 0; i < g.stations.size(); i++)
        if (g.stations[i].def == def) return (int)i;
    return -1;
}

static const float AXX[4] = {0, 1, 0, -1}, AXZ[4] = {1, 0, -1, 0}; // de fyra hållen

// Bygger bandbitar längs en bruten linje, högst en hel bit åt gången.
static bool buildPath(Game& g, const std::vector<std::pair<float, float>>& pts) {
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        float ax = pts[i].first, az = pts[i].second, bx = pts[i + 1].first, bz = pts[i + 1].second;
        float len = beltLength(ax, az, bx, bz);
        if (len < 1e-3f) continue;
        if (len < BELT_MIN) return false;
        int n = (int)std::ceil(len / BELT_PIECE - 1e-4f);
        for (int k = 0; k < n; k++) {
            float t0 = (float)k / n, t1 = (float)(k + 1) / n;
            if (!buildBelt(g, ax + (bx - ax) * t0, az + (bz - az) * t0, ax + (bx - ax) * t1, az + (bz - az) * t1)) return false;
        }
    }
    return true;
}

// Bygger band från en punkt till en station: rakt, eller med en sväng. Prövas
// på en kopia; bara det som når fram blir kvar.
static bool lineFrom(Game& g, float sx, float sz, int to) {
    const Station& b = g.stations[to];
    float ex = b.x, ez = b.z;
    snapBeltEnd(g, true, sx, sz, ex, ez);
    std::vector<std::vector<std::pair<float, float>>> paths = {
        {{sx, sz}, {ex, ez}},
        {{sx, sz}, {ex, sz}, {ex, ez}},
        {{sx, sz}, {sx, ez}, {ex, ez}},
    };
    for (auto& path : paths) {
        Game t = g;
        if (buildPath(t, path) && chainReaches(t, beltStartingAt(t, sx, sz), to)) {
            t.events.clear();
            g = std::move(t);
            return true;
        }
    }
    return false;
}

// Riktningarna i den ordning som pekar mest mot målet.
static std::vector<int> axesToward(float dx, float dz) {
    std::vector<int> r = {0, 1, 2, 3};
    std::sort(r.begin(), r.end(), [&](int a, int b) { return AXX[a] * dx + AXZ[a] * dz > AXX[b] * dx + AXZ[b] * dz; });
    return r;
}

// Bandet från bergets fot till målet. Boten tömmer skottkärran på det.
bool Bot::pileLine(Game& g, int target) {
    const Station& tg = g.stations[target];
    for (int r : axesToward(tg.x, tg.z)) {
        float ax = AXX[r], az = AXZ[r], qx = -az, qz = ax;
        for (float side : {0.0f, 1.0f, -1.0f, 2.0f, -2.0f})
            for (float d = g.pileFootprint + 0.5f; d < g.pileFootprint + 1.2f; d += 0.1f) {
                float x = ax * d + qx * side, z = az * d + qz * side;
                Game t = g;
                if (!lineFrom(t, x, z, target)) continue;
                g = std::move(t);
                hasRaw_ = true;
                rawX_ = x;
                rawZ_ = z;
                return true;
            }
    }
    return false;
}

// Tar bort alla band som börjar vid stationen, och de band de leder vidare till.
static void removeLineFrom(Game& g, int from) {
    std::vector<int> gone;
    for (size_t i = 0; i < g.belts.size(); i++) {
        if (g.belts[i].from != from) continue;
        int cur = (int)i;
        for (int hop = 0; hop < 80 && cur >= 0; hop++) {
            if (std::find(gone.begin(), gone.end(), cur) != gone.end()) break;
            gone.push_back(cur);
            cur = g.belts[cur].next;
        }
    }
    std::sort(gone.rbegin(), gone.rend());
    for (int i : gone) removeBelt(g, i);
}

// Band från en maskin (eller skopans ränna) till en station: bandet tar det
// maskinen gör där det börjar.
static bool machineLine(Game& g, int from, int to) {
    const Station& b = g.stations[to];
    float sx = g.stations[from].x, sz = g.stations[from].z;
    snapBeltEnd(g, false, b.x, b.z, sx, sz);
    Game t = g;
    if (!lineFrom(t, sx, sz, to)) return false;
    int first = beltStartingAt(t, sx, sz);
    if (first < 0 || t.belts[first].from != from) return false;
    g = std::move(t);
    return true;
}

static float pileAngleToStand(const Game& g) {
    int stand = standIndex(g);
    return stand >= 0 ? std::atan2(g.stations[stand].z, g.stations[stand].x) : 1.5707963f;
}

// Skopan vid bergets fot, lite vid sidan av vägen till ståndet, med band dit.
static bool placeScoop(Game& g, int target) {
    int def = content().stationIndex("scoop");
    float base = pileAngleToStand(g);
    for (float off : {0.45f, -0.45f, 0.7f, -0.7f, 0.95f, -0.95f, 1.2f, -1.2f, 1.6f, -1.6f, 2.0f, -2.0f}) {
        float ang = base + off;
        for (float r = g.pileFootprint + 0.6f; r < g.pileFootprint + 1.8f; r += 0.1f) {
            float x = std::cos(ang) * r, z = std::sin(ang) * r;
            if (!canPlace(g, def, x, z, 0)) continue;
            Game t = g;
            if (!buildStation(t, def, x, z, 0)) continue;
            int sc = (int)t.stations.size() - 1;
            if (machineLine(t, sc, target)) { t.events.clear(); g = std::move(t); return true; }
            break; // samma vinkel längre ut hjälper inte bandet
        }
    }
    return false;
}

// Tvättrumman en bit ut från skopan. Bandet från skopan går sedan till trumman,
// och ett band från trumman tar det tvättade till ståndet.
static bool placeDrum(Game& g, int scoop, int stand) {
    int def = content().stationIndex("wash_drum");
    const Station& sc = g.stations[scoop];
    float ang = std::atan2(sc.z, sc.x);
    float r0 = std::sqrt(sc.x * sc.x + sc.z * sc.z);
    for (float dr = 3.2f; dr < 9.0f; dr += 0.6f)
        for (float off : {0.0f, 0.12f, -0.12f, 0.24f, -0.24f}) {
            float x = std::cos(ang + off) * (r0 + dr), z = std::sin(ang + off) * (r0 + dr);
            for (int rot : {0, 1}) {
                if (!canPlace(g, def, x, z, rot) || !roomAround(g, def, x, z, 1.0f)) continue;
                Game t = g;
                removeLineFrom(t, scoop);
                if (!buildStation(t, def, x, z, rot)) continue;
                int dm = (int)t.stations.size() - 1;
                if (machineLine(t, scoop, dm) && machineLine(t, dm, stand)) { t.events.clear(); g = std::move(t); return true; }
            }
        }
    return false;
}

// En ny maskin (def) efter maskinen from, på väg mot to: banden från from tas
// bort, ett band går från from till den nya och ett från den nya till to. Så
// kommer rullskalaren in mellan trumman och grytan, och chipslinjen efter den.
static bool placeAfter(Game& g, int drum, int to, int def) {
    const Station& dm = g.stations[drum];
    const Station& tg = g.stations[to];
    float dx = tg.x - dm.x, dz = tg.z - dm.z, len = std::sqrt(dx * dx + dz * dz);
    if (len < 1e-3f) return false;
    float ux = dx / len, uz = dz / len, px = -uz, pz = ux;
    for (float along : {3.5f, 4.5f, 5.5f, 3.0f, 6.5f, 2.6f, 7.5f})
        for (float side : {0.0f, 2.0f, -2.0f, 3.5f, -3.5f}) {
            float x = dm.x + ux * along + px * side, z = dm.z + uz * along + pz * side;
            for (int rot : {0, 1}) {
                if (!canPlace(g, def, x, z, rot) || !roomAround(g, def, x, z, 1.0f)) continue;
                Game t = g;
                removeLineFrom(t, drum);
                if (!buildStation(t, def, x, z, rot)) continue;
                int rp = (int)t.stations.size() - 1;
                if (machineLine(t, drum, rp) && machineLine(t, rp, to)) { t.events.clear(); g = std::move(t); return true; }
            }
        }
    return false;
}

// Ett steg i köpordningen som ställer ut något. Sant när det är gjort.
bool Bot::buildStep(Game& g, const std::string& what) {
    const Content& c = content();
    int stand = standIndex(g);
    if (what == "belt") {
        int tub = firstOf(g, "wash_tub");
        if (tub < 0) return true;
        if (g.money < beltCost(g) * 16) return false; // hela linjen på en gång
        return pileLine(g, tub) || ++fails_ > 5;
    }
    if (what == "pot_line") {
        int pot = firstOf(g, "fry_pot");
        if (pot < 0) return true;
        if (g.money < beltCost(g) * 12) return false;
        return machineLine(g, pot, stand) || ++fails_ > 5;
    }
    if (what == "scoop") {
        int def = c.stationIndex("scoop");
        if (g.money < stationCost(g, def) + beltCost(g) * 16) return false;
        return placeScoop(g, stand) || ++fails_ > 5;
    }
    if (what == "wash_drum") {
        int def = c.stationIndex("wash_drum");
        int scoop = firstOf(g, "scoop");
        if (g.money < stationCost(g, def) + beltCost(g) * 24) return false;
        if (scoop < 0) return true;
        return placeDrum(g, scoop, stand) || ++fails_ > 5;
    }
    if (what == "slicer") {
        // Skäraren tar det skalade från rullskalaren i stället för grytan;
        // banden från skäraren går till ståndet tills fritösen finns.
        int def = c.stationIndex("slicer");
        int rp = firstOf(g, "roller_peeler");
        // Vänta tills fritösen också går att köpa, så att skivorna inte säljs billigt.
        if (g.money < stationCost(g, def) + stationCost(g, c.stationIndex("chip_fryer")) + beltCost(g) * 40) return false;
        if (rp < 0) return true;
        return placeAfter(g, rp, stand, def) || ++fails_ > 5;
    }
    if (what == "chip_fryer") {
        int def = c.stationIndex("chip_fryer");
        int sl = firstOf(g, "slicer");
        if (g.money < stationCost(g, def) + beltCost(g) * 24) return false;
        if (sl < 0) return true;
        return placeAfter(g, sl, stand, def) || ++fails_ > 5;
    }
    if (what == "roller_peeler") {
        int def = c.stationIndex("roller_peeler");
        int drum = firstOf(g, "wash_drum");
        if (g.money < stationCost(g, def) + beltCost(g) * 24) return false;
        if (drum < 0) return true;
        int pot = firstOf(g, "fry_pot");
        int def2 = c.stationIndex("roller_peeler");
        return placeAfter(g, drum, pot >= 0 ? pot : stand, def2) || placeAfter(g, drum, stand, def2) || ++fails_ > 5;
    }
    int def = c.stationIndex(what);
    if (def < 0) return true;
    if (!canAffordBuild(g, def)) return false;
    return placeNearStand(g, def) || ++fails_ > 5;
}

void Bot::manage(Game& g, BotResult* log) {
    const Content& c = content();
    if (!cfg_.buyUpgrades) return;
    if (g.stats.time < nextAuto_) return;
    nextAuto_ = (float)g.stats.time + 0.5f;
    const int n = (int)(sizeof BUY_ORDER / sizeof BUY_ORDER[0]);
    while (next_ < n) {
        std::string id = BUY_ORDER[next_];
        if (id[0] == '+') {
            if (!cfg_.build) { next_++; continue; }
            size_t stations = g.stations.size();
            if (!buildStep(g, id.substr(1))) return; // spara till den
            if (log) {
                log->stationsBuilt += (int)(g.stations.size() - stations);
                log->buyLog.push_back({id, g.stats.time});
            }
            fails_ = 0;
            next_++;
            continue;
        }
        int u = c.upgradeIndex(id);
        if (u < 0 || g.owned[u]) { next_++; continue; }
        if (!canBuy(g, u)) return; // köp i ordning: spara till nästa i listan
        buy(g, u);
        if (log) { log->upgradesBought++; log->buyLog.push_back({id, g.stats.time}); }
        next_++;
    }
    // En andra frityrgryta när allt är köpt.
    int pot = c.stationIndex("fry_pot");
    if (cfg_.build && pot >= 0 && allBought(g) && g.bought[pot] < 2 && g.money >= stationCost(g, pot))
        if (placeNearStand(g, pot) && log) log->stationsBuilt++;
}

void Bot::step(Game& g, float dt, BotResult* log) {
    manage(g, log);
    if (wait_ > 0.0f) { wait_ -= dt; return; }
    Target t = chooseTask(g);
    if (t.kind == TargetKind::None) return;
    if (walkTo(g, t, dt)) {
        bool did = interact(g, t);
        if (t.kind == TargetKind::Station) did |= work(g, t.index);
        if (did && t.kind != TargetKind::Station) wait_ = cfg_.reactionTime;
        else if (did && g.workStation != t.index) wait_ = cfg_.reactionTime;
    }
}

BotResult runBot(uint64_t seed, BotConfig cfg, double maxTime, float dt, bool checkEveryStep, int64_t pileSize,
                 bool stopWhenAllBought) {
    Game g;
    newGame(g, seed, 0, pileSize);
    Bot bot(cfg);
    BotResult r;
    while (g.stats.time < maxTime && !g.cleared) {
        bot.step(g, dt, &r);
        update(g, dt);
        for (auto& e : g.events)
        {
            if (e.msg == Msg::Goal && e.item >= 0 && e.item < (int)content().goals.size())
                r.goalLog.push_back({content().goals[e.item].id, g.stats.time});
            if (e.msg == Msg::FindGone) r.findsMissed++;
        }
        g.events.clear();
        if (!r.allBought && allBought(g)) {
            r.allBought = true;
            r.allBoughtAt = g.stats.time;
            if (stopWhenAllBought) break;
        }
        if (checkEveryStep) {
            auto e = checkInvariants(g);
            if (!e.empty()) { r.invariantErrors = e; break; }
        }
    }
    r.cleared = g.cleared;
    r.clearTime = g.cleared ? g.stats.clearedAt : g.stats.time;
    r.endTime = g.stats.time;
    r.moneyLeft = g.money;
    r.earned = g.stats.earned;
    r.picked = g.stats.picked;
    r.scooped = g.stats.scooped;
    r.beltSold = g.stats.beltSold;
    r.onBelt = g.stats.onBelt;
    r.belts = (int)g.belts.size();
    r.goalsDone = g.goal;
    r.finds = g.stats.finds;
    return r;
}

} // namespace sk
