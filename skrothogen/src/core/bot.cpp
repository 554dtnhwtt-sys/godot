#include "bot.h"

#include <algorithm>
#include <cmath>

namespace sk {

// Ordning som boten köper i (billigt och nyttigt först).
static const char* BUY_ORDER[] = {
    "bucket", "wash_tub", "price_sign", "gloves", "rubber_boots", "scrub_brush", "sack", "peeler",
    "bigger_stand", "sharp_blade", "running_boots", "fry_pot", "wheelbarrow", "big_pot", "painted_sign",
};

bool allBought(const Game& g) {
    const Content& c = content();
    for (size_t i = 0; i < c.upgrades.size(); i++)
        if (!c.upgrades[i].comingLater && !g.owned[i]) return false;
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
    // Hämta det maskinerna har gjort, om händerna inte är fulla av sådant som ska vidare.
    if (space > 0 && (g.carried.empty() || !rawOnly)) {
        int best = -1;
        float bestD = 1e9f;
        for (size_t i = 0; i < g.stations.size(); i++) {
            const StationDef& d = defAt(g, (int)i);
            if (d.kind != StationKind::Machine || g.stations[i].out == 0) continue;
            float dd = distanceTo(g, {TargetKind::Station, (int)i});
            if (dd < bestD) { bestD = dd; best = (int)i; }
        }
        if (best >= 0) return {TargetKind::Station, best};
    }
    if (anyFinal && stand >= 0) return {TargetKind::Station, stand};
    if (space > 0 && g.pileLeft > 0) return {TargetKind::Pile, -1};
    if (!g.carried.empty() && stand >= 0) return {TargetKind::Station, stand};
    return {};
}

bool Bot::walkTo(Game& g, Target t, float dt) {
    if (inReach(g, t)) return true;
    float tx = 0, tz = 0;
    if (t.kind == TargetKind::Station) {
        tx = g.stations[t.index].x;
        tz = g.stations[t.index].z;
    }
    float dx = tx - g.px, dz = tz - g.pz;
    float len = std::sqrt(dx * dx + dz * dz);
    if (len < 1e-4f) return inReach(g, t);
    float stepLen = std::min(len, walkSpeed(g) * dt);
    float mx = dx / len * stepLen, mz = dz / len * stepLen;
    // Går runt ett hinder: håll samma sida en stund så att boten inte pendlar.
    if (sideTime_ > 0.0f) {
        sideTime_ -= dt;
        movePlayer(g, sideX_ * stepLen, sideZ_ * stepLen);
        movePlayer(g, mx * 0.25f, mz * 0.25f);
        return inReach(g, t);
    }
    float bx = g.px, bz = g.pz;
    movePlayer(g, mx, mz);
    if (std::fabs(g.px - bx) + std::fabs(g.pz - bz) < stepLen * 0.3f) {
        // Fast mot berget eller en maskin: välj den sida som leder bort från bergets mitt.
        float ax = -dz / len, az = dx / len;
        if (ax * g.px + az * g.pz < 0) { ax = -ax; az = -az; }
        sideX_ = ax;
        sideZ_ = az;
        sideTime_ = 0.5f;
        movePlayer(g, ax * stepLen, az * stepLen);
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

void Bot::manage(Game& g, BotResult* log) {
    const Content& c = content();
    if (cfg_.buyUpgrades) {
        for (const char* id : BUY_ORDER) {
            int u = c.upgradeIndex(id);
            if (u < 0 || g.owned[u]) continue;
            if (canBuy(g, u)) {
                buy(g, u);
                if (log) { log->upgradesBought++; log->buyLog.push_back({id, g.stats.time}); }
            }
            break; // köp i ordning: spara till nästa i listan
        }
    }
    if (cfg_.build) {
        // Den första maskinen av varje sort är gratis: ställ ut den direkt.
        for (size_t d = 0; d < c.stations.size(); d++) {
            if (!buildable((int)d) || !g.buildUnlocked[d] || g.bought[d] > 0) continue;
            if (placeNearStand(g, (int)d) && log) log->stationsBuilt++;
        }
        // En andra frityrgryta när trädet är klart.
        int pot = c.stationIndex("fry_pot");
        if (pot >= 0 && allBought(g) && g.bought[pot] < 2 && g.money >= stationCost(g, pot))
            if (placeNearStand(g, pot) && log) log->stationsBuilt++;
    }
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
    return r;
}

} // namespace sk
