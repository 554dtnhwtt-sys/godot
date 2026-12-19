#include "bot.h"

#include <algorithm>
#include <cmath>

namespace sk {

// Ordning som boten köper i (billigast och mest nyttigt först).
static const char* BUY_ORDER[] = {
    "handskar", "balg", "skor", "skylt", "dubbelugn", "extra_saljlada", "ryggsack",
    "extra_ugn", "loparskor", "marknad", "skottkarra", "masugn",
};

static float stationDistance(const Game& g, int i) { return distanceTo(g, {TargetKind::Station, i}); }

static int nearestStation(const Game& g, StationKind kind, bool needFreeSlot, bool needOutput) {
    const Content& c = content();
    int best = -1;
    float bestD = 1e9f;
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        if (c.stations[s.def].kind != kind) continue;
        if (needFreeSlot && (int)s.jobs.size() >= g.furnaceSlots) continue;
        if (needOutput && s.output.empty()) continue;
        float d = stationDistance(g, (int)i);
        if (d < bestD) { bestD = d; best = (int)i; }
    }
    return best;
}

// Vart ska boten gå härnäst?
Target Bot::chooseTask(const Game& g) const {
    int ingots = carriedCount(g, true);
    int scrap = carriedCount(g, false);
    int space = g.capacity - (int)g.carried.size();

    if (ingots > 0 && (space == 0 || scrap == 0)) {
        int s = nearestStation(g, StationKind::SellBox, false, false);
        if (s >= 0) return {TargetKind::Station, s};
    }
    if (scrap > 0) {
        bool full = space == 0 || g.pile.empty();
        int f = nearestStation(g, StationKind::Furnace, true, false);
        if (f >= 0 && full) return {TargetKind::Station, f};
    }
    if (space > 0) {
        int f = nearestStation(g, StationKind::Furnace, false, true);
        if (f >= 0) return {TargetKind::Station, f};
    }
    if (space > 0 && !g.pile.empty()) return {TargetKind::Pile, -1};
    if (scrap > 0) {
        // Alla ugnar fulla: vänta vid närmaste ugn.
        int f = nearestStation(g, StationKind::Furnace, false, false);
        if (f >= 0) return {TargetKind::Station, f};
    }
    if (ingots > 0) {
        int s = nearestStation(g, StationKind::SellBox, false, false);
        if (s >= 0) return {TargetKind::Station, s};
    }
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
        // Fast mot högen eller en station: välj den sida som leder bort från högens mitt.
        float ax = -dz / len, az = dx / len;
        if (ax * g.px + az * g.pz < 0) { ax = -ax; az = -az; }
        sideX_ = ax;
        sideZ_ = az;
        sideTime_ = 0.5f;
        movePlayer(g, ax * stepLen, az * stepLen);
    }
    return inReach(g, t);
}

// Platser runt högen där boten gärna ställer stationer.
static bool placeNearPile(Game& g, int def, int stationIndex /* -1 = bygg ny */) {
    const PlaceDef& p = placeOf(g);
    for (float ring = p.pileRadius + 2.2f; ring < p.yardHalf - 1.0f; ring += 1.0f) {
        for (int k = 0; k < 16; k++) {
            float a = (float)k / 16.0f * 6.2831853f + 1.5707963f;
            float x = std::cos(a) * ring, z = std::sin(a) * ring;
            int rot = (k % 2) ? 1 : 0;
            if (stationIndex >= 0) {
                if (moveStation(g, stationIndex, x, z, rot)) return true;
            } else if (canPlace(g, def, x, z, rot)) {
                return buildStation(g, def, x, z, rot);
            }
        }
    }
    return false;
}

void Bot::manage(Game& g, BotResult* log) {
    const Content& c = content();
    if (cfg_.rearrange && !arranged_) {
        // Flytta startstationerna närmare högen.
        for (size_t i = 0; i < g.stations.size(); i++) placeNearPile(g, g.stations[i].def, (int)i);
        arranged_ = true;
    }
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
    if (cfg_.rearrange) {
        int ugn = c.stationIndex("ugn"), salj = c.stationIndex("saljlada");
        int furnaces = 0, boxes = 0;
        for (auto& s : g.stations) (s.def == ugn ? furnaces : boxes)++;
        // Bygg fler stationer när det finns pengar över.
        if (g.buildUnlocked[ugn] && furnaces < 3 && g.money >= stationCost(g, ugn) + 40)
            if (placeNearPile(g, ugn, -1) && log) log->stationsBuilt++;
        if (g.buildUnlocked[salj] && boxes < 2 && g.money >= stationCost(g, salj) + 40)
            if (placeNearPile(g, salj, -1) && log) log->stationsBuilt++;
    }
}

void Bot::step(Game& g, float dt, BotResult* log) {
    manage(g, log);
    if (wait_ > 0.0f) { wait_ -= dt; return; }
    Target t = chooseTask(g);
    if (t.kind == TargetKind::None) return;
    if (walkTo(g, t, dt)) {
        if (interact(g, t)) wait_ = cfg_.reactionTime;
    }
}

BotResult runBot(uint64_t seed, BotConfig cfg, double maxTime, float dt, bool checkEveryStep) {
    Game g;
    newGame(g, seed, 0);
    Bot bot(cfg);
    BotResult r;
    while (g.stats.time < maxTime && !g.cleared) {
        bot.step(g, dt, &r);
        update(g, dt);
        g.events.clear();
        if (checkEveryStep) {
            auto e = checkInvariants(g);
            if (!e.empty()) { r.invariantErrors = e; break; }
        }
    }
    r.cleared = g.cleared;
    r.clearTime = g.cleared ? g.stats.clearedAt : g.stats.time;
    r.moneyLeft = g.money;
    return r;
}

} // namespace sk
