// Tester för spellogiken. Körs med -fsanitize=address,undefined via `make test`.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/bot.h"
#include "core/content.h"
#include "core/game.h"

using namespace sk;

static int failures = 0;
#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::printf("FEL: %s (%s:%d)\n", msg, __FILE__, __LINE__);         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static void standNear(Game& g, int st) {
    float hx, hz;
    const Station& s = g.stations[st];
    stationHalf(s.def, s.rot, hx, hz);
    g.px = s.x;
    g.pz = s.z + hz + 0.9f;
    if (blocked(g, g.px, g.pz, PLAYER_RADIUS)) g.pz = s.z - hz - 0.9f;
}

static void standAtPile(Game& g) {
    g.px = 0;
    g.pz = g.pileFootprint + 1.0f;
}


static void testDeterminism() {
    BotResult r1 = runBot(7, BotConfig());
    BotResult r2 = runBot(7, BotConfig());
    CHECK(r1.allBoughtAt == r2.allBoughtAt && r1.moneyLeft == r2.moneyLeft && r1.picked == r2.picked,
          "boten ska ge samma resultat med samma seed");
}


static void testSaveLoad() {
    for (uint64_t seed = 1; seed <= 20; seed++) {
        Game g;
        newGame(g, seed);
        Bot bot;
        double stopAt = 30.0 + (double)seed * 97.0;
        while (g.stats.time < stopAt && !g.cleared) { bot.step(g, 0.05f); update(g, 0.05f); }
        g.events.clear();
        std::string s1 = saveGame(g);
        Game h;
        std::string err;
        bool ok = loadGame(h, s1, &err);
        CHECK(ok, ("ladda sparning: " + err).c_str());
        CHECK(saveGame(h) == s1, "sparning och laddning ska ge samma tillstånd");
    }
    Game h;
    CHECK(!loadGame(h, "skräp"), "ogiltig sparning ska avvisas");
    CHECK(!loadGame(h, "gammaltspel 1\nseed 1\npile 240\nend\n"), "sparning från ett annat spel ska avvisas");
    CHECK(!loadGame(h, "mittspel 1\nseed 1\n"), "ofullständig sparning ska avvisas");
}

static void testBotBuysTree() {
    const float reactions[] = {0.0f, 0.25f, 0.5f};
    for (float rt : reactions) {
        BotConfig cfg;
        cfg.reactionTime = rt;
        BotResult r = runBot(1, cfg, 3.0 * 3600.0, 0.05f, rt == 0.0f);
        if (!r.invariantErrors.empty()) std::printf("  invariant: %s\n", r.invariantErrors[0].c_str());
        CHECK(r.invariantErrors.empty(), "invarianter bryts under botspel");
        std::printf("  bot (paus %.2f s): hela trädet köpt efter %d:%02d, %lld föremål plockade\n", rt,
                    (int)r.allBoughtAt / 60, (int)r.allBoughtAt % 60, (long long)r.picked);
        CHECK(r.allBought, "boten ska kunna köpa hela trädet");
    }
}

static void testGoals() {
    const Content& c = content();
    Game g;
    newGame(g, 3);
    CHECK(g.goal == 0 && !c.goals.empty(), "första målet är aktivt från start");
    standAtPile(g);
    CHECK(pick(g), "plocka för första målet");
    int64_t before = g.money;
    update(g, 0.05f);
    CHECK(g.goal == 1 && g.money == before + c.goals[0].reward, "målet klaras och ger sin belöning");
    bool sawGoal = false;
    for (auto& e : g.events) sawGoal |= e.msg == Msg::Goal && e.item == 0;
    CHECK(sawGoal, "ett klarat mål ger en händelse");
    // Sparningen behåller målet och räknarna.
    g.events.clear();
    std::string s1 = saveGame(g);
    Game h;
    CHECK(loadGame(h, s1) && h.goal == 1 && saveGame(h) == s1, "målet sparas");
    // Boten ska klara alla mål utom de sista om högen, och i ordning.
    BotResult r = runBot(1, BotConfig(), 80.0 * 60.0, 0.05f, false, -1, false);
    int lastBuild = -1;
    for (size_t i = 0; i < c.goals.size(); i++)
        if (c.goals[i].kind != GoalKind::Dig) lastBuild = (int)i;
    CHECK(r.goalsDone > lastBuild, "boten klarar alla mål som inte gäller högen");
    double prev = 0, longest = 0;
    std::string slow;
    for (auto& [id, t] : r.goalLog) {
        if (t - prev > longest) { longest = t - prev; slow = id; }
        prev = t;
    }
    std::printf("  mål: %d av %d klara, längsta väntan %d:%02d (före %s)\n", r.goalsDone, (int)c.goals.size(),
                (int)longest / 60, (int)longest % 60, slow.c_str());
    CHECK(longest < 15 * 60, "inget mål ska ta mer än en kvart för boten");
}

static void testFinds() {

static void testFuzz() {
    const Content& c = content();
    for (uint64_t seed = 1; seed <= 300; seed++) {
        Game g;
        newGame(g, seed, 0, seed % 3 == 0 ? 50 : -1);
        Rng r(seed * 977 + 1);
        for (int step = 0; step < 1500; step++) {
            int a = r.below(15);
            int ns = (int)g.stations.size();
            if (a == 0) g.money += r.range(0, 400);
            if (a <= 2) movePlayer(g, (float)(r.unit() * 4 - 2), (float)(r.unit() * 4 - 2));
            if (a == 3) pick(g);
            if (a == 4 && ns) interact(g, {TargetKind::Station, r.below(ns)});
            if (a == 5) buy(g, r.below((int)c.upgrades.size()));
            if (a == 6) buildStation(g, r.below((int)c.stations.size()), (float)(r.unit() * 44 - 22), (float)(r.unit() * 44 - 22), r.below(4));
            if (a == 7 && ns) moveStation(g, r.below(ns), (float)(r.unit() * 44 - 22), (float)(r.unit() * 44 - 22), r.below(4));
            if (a == 8) {
                g.px = (float)(r.unit() * 40 - 20);
                g.pz = (float)(r.unit() * 40 - 20);
                if (blocked(g, g.px, g.pz, PLAYER_RADIUS)) { g.px = 0.5f; g.pz = 21; }
                if (blocked(g, g.px, g.pz, PLAYER_RADIUS)) { g.px = 20; g.pz = 20; }
            }
            if (a == 9) interact(g, {TargetKind::Pile, -1});
            if (a == 10 && ns) for (int k = 0; k < 10; k++) { work(g, r.below(ns)); update(g, 0.05f); }
            if (a == 11 && ns) { int s = r.below(ns); g.px = g.stations[s].x; g.pz = g.stations[s].z + 1.5f; if (blocked(g, g.px, g.pz, PLAYER_RADIUS)) { g.px = 20; g.pz = 20; } }
            if (a == 12) {
                // Bandbitar nära maskinerna eller bandändarna, så att de ofta kopplas.
                if (r.below(3) == 0) g.beltsBought = std::max(g.beltsBought, 1);
                float ax = (float)(r.unit() * 44 - 22), az = (float)(r.unit() * 44 - 22);
                if (ns && r.below(2)) { const Station& s = g.stations[r.below(ns)]; ax = s.x; az = s.z; }
                else if (!g.belts.empty() && r.below(2)) { const Belt& b = g.belts[r.below((int)g.belts.size())]; ax = b.bx; az = b.bz; }
                float ang = (float)(r.unit() * 6.2832), len = (float)(0.5 + r.unit() * 4);
                float aimX = ax + std::cos(ang) * len, aimZ = az + std::sin(ang) * len, bx = 0, bz = 0;
                snapBeltEnd(g, false, aimX, aimZ, ax, az);
                beltPieceEnd(g, ax, az, aimX, aimZ, bx, bz);
                buildBelt(g, ax, az, bx, bz);
            }
            if (a == 13 && !g.belts.empty()) removeBelt(g, r.below((int)g.belts.size()));
            if (a == 14 && !g.belts.empty()) {
                int b = r.below((int)g.belts.size());
                Target t{TargetKind::Belt, b};
                t.at = (float)(r.unit() * 3 - 0.5);
                if (r.below(2)) { g.px = g.belts[b].ax + 0.6f; g.pz = g.belts[b].az; if (blocked(g, g.px, g.pz, PLAYER_RADIUS)) { g.px = 20; g.pz = 20; } }
                prompt(g, t);
                interact(g, t);
            }
            if (a == 6 && r.below(2)) for (auto& b : g.bought) b = std::max(b, (int)r.below(2));
            update(g, (float)(r.unit() * 0.3));
            prompt(g, {TargetKind::Pile, -1});
            if (ns) { int k = r.below(ns); prompt(g, {TargetKind::Station, k}); }
            g.events.clear();
        }
        auto e = checkInvariants(g);
        if (!e.empty()) std::printf("  fuzz seed %llu: %s\n", (unsigned long long)seed, e[0].c_str());
        CHECK(e.empty(), "fuzz: invarianter bryts");
        std::string s = saveGame(g);
        Game h;
        bool same = loadGame(h, s) && saveGame(h) == s;
        if (!same) {
            // Visa första raden som skiljer, så att felet går att hitta.
            std::string t = saveGame(h);
            size_t i = 0;
            while (i < s.size() && i < t.size() && s[i] == t[i]) i++;
            size_t ls = s.rfind('\n', i), lt = t.rfind('\n', i);
            ls = ls == std::string::npos ? 0 : ls + 1;
            lt = lt == std::string::npos ? 0 : lt + 1;
            std::printf("  fuzz seed %llu: '%s' blev '%s'\n", (unsigned long long)seed, s.substr(ls, s.find('\n', ls) - ls).c_str(),
                        t.substr(lt, t.find('\n', lt) - lt).c_str());
        }
        CHECK(same, "fuzz: sparning går fram och tillbaka");
    }
}

