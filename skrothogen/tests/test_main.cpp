// Tester för spellogiken. Körs med -fsanitize=address,undefined via `make test`.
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

static void testContent() {
    auto errs = validateContent();
    for (auto& e : errs) std::printf("  innehåll: %s\n", e.c_str());
    CHECK(errs.empty(), "innehållstabellerna har fel");
    const Content& c = content();
    CHECK(!c.scrap.empty() && !c.ingots.empty() && !c.upgrades.empty(), "innehåll saknas");
}

static void testDeterminism() {
    Game a, b, d;
    newGame(a, 42);
    newGame(b, 42);
    newGame(d, 43);
    bool same = a.pile.size() == b.pile.size();
    for (size_t i = 0; same && i < a.pile.size(); i++)
        same = a.pile[i].scrap == b.pile[i].scrap && a.pile[i].x == b.pile[i].x;
    CHECK(same, "samma seed ska ge samma hög");
    bool differs = false;
    for (size_t i = 0; i < a.pile.size() && i < d.pile.size(); i++)
        if (a.pile[i].scrap != d.pile[i].scrap) differs = true;
    CHECK(differs, "olika seeds ska ge olika högar");

    BotResult r1 = runBot(7, BotConfig());
    BotResult r2 = runBot(7, BotConfig());
    CHECK(r1.clearTime == r2.clearTime && r1.moneyLeft == r2.moneyLeft, "boten ska ge samma resultat med samma seed");
}

static void testBasicLoop() {
    const Content& c = content();
    Game g;
    newGame(g, 1);
    CHECK(g.money == 0 && g.capacity == 1, "startvärden");
    CHECK(!pick(g), "ska inte nå högen från start");
    // Gå till högen.
    g.px = 0; g.pz = g.pileFootprint + 1.0f;
    CHECK(pick(g), "plocka från högen");
    CHECK((int)g.carried.size() == 1, "bär en sak");
    CHECK(!pick(g), "kan bara bära en sak från start");
    // Lägg i ugnen.
    int ugn = -1, salj = -1;
    for (size_t i = 0; i < g.stations.size(); i++)
        (c.stations[g.stations[i].def].kind == StationKind::Furnace ? ugn : salj) = (int)i;
    CHECK(ugn >= 0 && salj >= 0, "startstationer finns");
    CHECK(!deposit(g, ugn), "når inte ugnen på avstånd");
    g.px = g.stations[ugn].x - 1.4f; g.pz = g.stations[ugn].z;
    CHECK(interact(g, {TargetKind::Station, ugn}), "lägga i ugnen");
    CHECK(g.carried.empty() && g.stations[ugn].jobs.size() == 1, "skrotet ligger i ugnen");
    for (int i = 0; i < 400; i++) update(g, 0.05f);
    CHECK(!g.stations[ugn].output.empty(), "ugnen har gjort en tacka");
    CHECK(interact(g, {TargetKind::Station, ugn}), "ta tackan");
    CHECK(carriedCount(g, true) == 1, "bär en tacka");
    g.px = g.stations[salj].x + 1.3f; g.pz = g.stations[salj].z;
    int before = g.money;
    CHECK(interact(g, {TargetKind::Station, salj}), "sälja");
    CHECK(g.money > before && g.carried.empty(), "fick betalt");
}

static void testUpgradesAndBuilding() {
    const Content& c = content();
    Game g;
    newGame(g, 3);
    int handskar = c.upgradeIndex("handskar");
    int ryggsack = c.upgradeIndex("ryggsack");
    std::string why;
    CHECK(!canBuy(g, handskar, &why), "inte råd från start");
    g.money = 1000;
    CHECK(!canBuy(g, ryggsack, &why), "ryggsäck kräver handskar");
    CHECK(buy(g, handskar) && g.capacity == 2, "handskar ger 2 platser");
    CHECK(!buy(g, handskar), "kan inte köpa två gånger");
    CHECK(buy(g, ryggsack) && g.capacity == 4, "ryggsäck ger 4 platser");
    int later = c.upgradeIndex("gripklo");
    CHECK(!canBuy(g, later), "automatik går inte att köpa i prototypen");

    int ugn = c.stationIndex("ugn");
    CHECK(!buildStation(g, ugn, 0, 8, 0), "kan inte bygga ugn utan upplåsning");
    g.money = 10000;
    CHECK(buy(g, c.upgradeIndex("balg")) && buy(g, c.upgradeIndex("dubbelugn")) && buy(g, c.upgradeIndex("extra_ugn")), "lås upp ugnar");
    CHECK(!canPlace(g, ugn, 0, 0, 0), "kan inte bygga i högen");
    CHECK(!canPlace(g, ugn, 50, 0, 0), "kan inte bygga utanför gården");
    CHECK(!canPlace(g, ugn, g.stations[0].x, g.stations[0].z, 0), "kan inte bygga i en annan station");
    int cost1 = stationCost(g, ugn);
    CHECK(buildStation(g, ugn, -8, -8, 1), "bygga en ugn");
    CHECK(stationCost(g, ugn) > cost1, "nästa ugn blir dyrare");
    int last = (int)g.stations.size() - 1;
    CHECK(moveStation(g, last, 8, -8, 0), "flytta en tom ugn");
    g.stations[last].output.push_back(0);
    CHECK(!moveStation(g, last, -8, -8, 0), "kan inte flytta en ugn med tackor i");
}

static void testSaveLoad() {
    for (uint64_t seed = 1; seed <= 20; seed++) {
        Game g;
        newGame(g, seed);
        Bot bot;
        double stopAt = 30.0 + (double)seed * 37.0;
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
    CHECK(!loadGame(h, "skrothogen 1\nseed 1\n"), "ofullständig sparning ska avvisas");
}

static void testBotClearsPile() {
    int cleared = 0;
    double worst = 0;
    for (uint64_t seed = 1; seed <= 100; seed++) {
        BotResult r = runBot(seed, BotConfig(), 7200.0, 0.05f, seed <= 10);
        if (!r.invariantErrors.empty()) std::printf("  seed %llu: %s\n", (unsigned long long)seed, r.invariantErrors[0].c_str());
        CHECK(r.invariantErrors.empty(), "invarianter bryts under botspel");
        if (r.cleared) cleared++;
        worst = std::max(worst, r.clearTime);
    }
    std::printf("  smart bot: %d/100 tömde högen, längsta tid %.0f s\n", cleared, worst);
    CHECK(cleared == 100, "smarta boten ska alltid tömma högen");

    BotConfig naive;
    naive.rearrange = false;
    naive.buyUpgrades = false;
    BotResult r = runBot(5, naive, 7200.0, 0.05f, true);
    CHECK(r.cleared, "även utan uppgraderingar ska högen gå att tömma");
}

// Slumpmässiga handlingar för att hitta krascher och trasiga tillstånd.
static void testFuzz() {
    const Content& c = content();
    for (uint64_t seed = 1; seed <= 300; seed++) {
        Game g;
        newGame(g, seed);
        Rng r(seed * 977 + 1);
        for (int step = 0; step < 1500; step++) {
            int a = r.below(10);
            if (a == 0) g.money += r.range(0, 120);
            if (a <= 2) movePlayer(g, (float)(r.unit() * 4 - 2), (float)(r.unit() * 4 - 2));
            if (a == 3) pick(g);
            if (a == 4 && !g.stations.empty()) interact(g, {TargetKind::Station, r.below((int)g.stations.size())});
            if (a == 5) buy(g, r.below((int)c.upgrades.size()));
            if (a == 6) buildStation(g, r.below((int)c.stations.size()), (float)(r.unit() * 26 - 13), (float)(r.unit() * 26 - 13), r.below(4));
            if (a == 7 && !g.stations.empty())
                moveStation(g, r.below((int)g.stations.size()), (float)(r.unit() * 26 - 13), (float)(r.unit() * 26 - 13), r.below(4));
            if (a == 8) { g.px = (float)(r.unit() * 20 - 10); g.pz = (float)(r.unit() * 20 - 10); if (blocked(g, g.px, g.pz, PLAYER_RADIUS)) { g.px = 0; g.pz = 11; } }
            if (a == 9) interact(g, {TargetKind::Pile, -1});
            update(g, (float)(r.unit() * 0.3));
            prompt(g, {TargetKind::Pile, -1});
            if (!g.stations.empty()) prompt(g, {TargetKind::Station, r.below((int)g.stations.size())});
            g.events.clear();
        }
        auto e = checkInvariants(g);
        if (!e.empty()) std::printf("  fuzz seed %llu: %s\n", (unsigned long long)seed, e[0].c_str());
        CHECK(e.empty(), "fuzz: invarianter bryts");
        std::string s = saveGame(g);
        Game h;
        CHECK(loadGame(h, s) && saveGame(h) == s, "fuzz: sparning går fram och tillbaka");
    }
}

int main() {
    std::printf("Skrothögen: tester\n");
    testContent();
    testDeterminism();
    testBasicLoop();
    testUpgradesAndBuilding();
    testSaveLoad();
    testBotClearsPile();
    testFuzz();
    if (failures == 0) std::printf("Alla tester gick igenom.\n");
    else std::printf("%d fel.\n", failures);
    return failures == 0 ? 0 : 1;
}
