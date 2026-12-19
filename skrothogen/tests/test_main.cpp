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

static void testContent() {
    auto errs = validateContent();
    for (auto& e : errs) std::printf("  innehåll: %s\n", e.c_str());
    CHECK(errs.empty(), "innehållstabellerna har fel");
    const Content& c = content();
    CHECK(!c.items.empty() && !c.upgrades.empty() && !c.stations.empty(), "innehåll saknas");
    CHECK(c.places[0].pileSize == 2000000, "berget ska ha 2 miljoner potatisar");
}

static void testDeterminism() {
    BotResult r1 = runBot(7, BotConfig());
    BotResult r2 = runBot(7, BotConfig());
    CHECK(r1.allBoughtAt == r2.allBoughtAt && r1.moneyLeft == r2.moneyLeft && r1.picked == r2.picked,
          "boten ska ge samma resultat med samma seed");
}

static void testBasicLoop() {
    Game g;
    newGame(g, 1);
    CHECK(g.money == 0 && g.capacity == 1 && g.pileLeft == 2000000, "startvärden");
    CHECK(pileShell(g) > 0.999f, "berget är helt från start");
    CHECK(!pick(g), "ska inte nå berget från start");
    standAtPile(g);
    CHECK(pick(g), "plocka från berget");
    CHECK(g.carried.size() == 1 && g.pileLeft == 1999999, "bär en potatis och berget har en mindre");
    for (int i = 0; i < 20; i++) update(g, 0.05f);
    CHECK(!pick(g), "kan bara bära en potatis från start");
    int stand = standIndex(g);
    CHECK(stand >= 0, "gårdsståndet finns");
    CHECK(!sell(g, stand), "når inte ståndet på avstånd");
    standNear(g, stand);
    CHECK(interact(g, {TargetKind::Station, stand}), "sälja");
    CHECK(g.money == 1 && g.carried.empty(), "fick ett mynt");
    CHECK(!sell(g, stand), "inget att sälja");
}

static void testMachines() {
    const Content& c = content();
    Game g;
    newGame(g, 2);
    g.money = 100000;
    int tub = c.stationIndex("wash_tub"), pot = c.stationIndex("fry_pot");
    CHECK(!buildStation(g, tub, 0, 14, 0), "kan inte bygga tvättbalja utan upplåsning");
    CHECK(buy(g, c.upgradeIndex("wash_tub")), "lås upp tvättbaljan");
    CHECK(stationCost(g, tub) == 0, "första tvättbaljan är gratis");
    int64_t before = g.money;
    CHECK(buildStation(g, tub, 4, 14, 0), "ställ ut tvättbaljan");
    CHECK(g.money == before, "den första kostade inget");
    CHECK(stationCost(g, tub) == c.stations[tub].cost, "den andra kostar fullt pris");
    int st = (int)g.stations.size() - 1;

    // Plocka 5 och tvätta dem.
    CHECK(buy(g, c.upgradeIndex("bucket")) && g.capacity == 5, "hinken bär 5");
    standAtPile(g);
    for (int i = 0; i < 200 && (int)g.carried.size() < 5; i++) { pick(g); update(g, 0.05f); }
    CHECK(carriedCount(g, 0) == 5, "plockade 5");
    standNear(g, st);
    CHECK(interact(g, {TargetKind::Station, st}) && g.stations[st].in == 5 && g.carried.empty(), "lägg i tvättbaljan");
    for (int i = 0; i < 100; i++) update(g, 0.05f);
    CHECK(g.stations[st].out == 0, "tvättbaljan jobbar inte av sig själv");
    for (int i = 0; i < 100; i++) { work(g, st); interact(g, {TargetKind::Station, st}); update(g, 0.05f); }
    CHECK(carriedCount(g, c.itemIndex("washed")) == 5, "tvättade potatisar hamnar i händerna");
    standNear(g, standIndex(g));
    before = g.money;
    CHECK(sell(g, standIndex(g)) && g.money == before + 15, "tvättade potatisar ger 3 mynt styck");

    // Frityrgrytan jobbar själv.
    CHECK(buy(g, c.upgradeIndex("peeler")) && buy(g, c.upgradeIndex("fry_pot")), "lås upp grytan");
    CHECK(buildStation(g, pot, -5, -14, 0), "ställ ut grytan");
    int ps = (int)g.stations.size() - 1;
    g.stations[ps].in = 5;
    for (int i = 0; i < 200; i++) update(g, 0.05f);
    CHECK(g.stations[ps].out == 5, "grytan friterar av sig själv");
}

static void testUpgradesAndBuilding() {
    const Content& c = content();
    Game g;
    newGame(g, 3);
    int bucket = c.upgradeIndex("bucket"), gloves = c.upgradeIndex("gloves");
    std::string why;
    CHECK(!canBuy(g, bucket, &why), "inte råd från start");
    g.money = 100000;
    CHECK(!canBuy(g, gloves, &why), "handskar kräver hink");
    CHECK(buy(g, bucket) && g.capacity == 5, "hinken ger 5 platser");
    CHECK(!buy(g, bucket), "kan inte köpa två gånger");
    float slow = pickInterval(g);
    CHECK(buy(g, gloves) && pickInterval(g) < slow, "handskar plockar fortare");
    CHECK(!canBuy(g, c.upgradeIndex("conveyor")), "automatik går inte att köpa än");

    int peeler = c.stationIndex("peeler");
    CHECK(buy(g, c.upgradeIndex("wash_tub")) && buy(g, c.upgradeIndex("peeler")), "lås upp skalaren");
    CHECK(!canPlace(g, peeler, 0, 0, 0), "kan inte bygga i berget");
    CHECK(!canPlace(g, peeler, 50, 0, 0), "kan inte bygga utanför staketet");
    CHECK(!canPlace(g, peeler, g.stations[0].x, g.stations[0].z, 0), "kan inte bygga i ståndet");
    CHECK(buildStation(g, peeler, -8, -12, 1), "bygga en skalare");
    int c2 = stationCost(g, peeler);
    CHECK(buildStation(g, peeler, 8, -12, 0), "bygga en till");
    CHECK(stationCost(g, peeler) > c2, "nästa blir dyrare");
    int last = (int)g.stations.size() - 1;
    g.stations[last].in = 3;
    CHECK(moveStation(g, last, 10, -14, 0) && g.stations[last].in == 3, "flytta en maskin med saker i");
    CHECK(!canMove(g, standIndex(g)) && !moveStation(g, standIndex(g), 3, 18, 0), "ståndet står kvar i hörnet");
}

static void testPrices() {
    const Content& c = content();
    Game g;
    newGame(g, 4);
    g.money = 40;
    CHECK(buy(g, c.upgradeIndex("price_sign")) && g.money == 0, "köp prisskylten");
    int stand = standIndex(g);
    // Fem potatisar en i taget ger 6 mynt med 20 % högre pris.
    for (int i = 0; i < 5; i++) {
        g.carried.push_back(0);
        standNear(g, stand);
        CHECK(sell(g, stand), "sälja en potatis");
    }
    CHECK(g.money == 6, "bråkdelarna sparas mellan försäljningarna");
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
    CHECK(!loadGame(h, "skrothogen 1\nseed 1\npile 240\nend\n"), "gammal sparning ska avvisas");
    CHECK(!loadGame(h, "potatomountain 1\nseed 1\n"), "ofullständig sparning ska avvisas");
}

static void testBotBuysTree() {
    const float reactions[] = {0.0f, 0.25f, 0.5f};
    for (float rt : reactions) {
        BotConfig cfg;
        cfg.reactionTime = rt;
        BotResult r = runBot(1, cfg, 3.0 * 3600.0, 0.05f, rt == 0.0f);
        if (!r.invariantErrors.empty()) std::printf("  invariant: %s\n", r.invariantErrors[0].c_str());
        CHECK(r.invariantErrors.empty(), "invarianter bryts under botspel");
        std::printf("  bot (paus %.2f s): hela trädet köpt efter %d:%02d, %lld potatisar plockade\n", rt,
                    (int)r.allBoughtAt / 60, (int)r.allBoughtAt % 60, (long long)r.picked);
        CHECK(r.allBought, "boten ska kunna köpa hela trädet");
    }
}

static void testSmallPile() {
    // Ett litet berg ska gå att tömma, med och utan uppgraderingar.
    BotResult r = runBot(5, BotConfig(), 7200.0, 0.05f, true, 600, false);
    if (!r.invariantErrors.empty()) std::printf("  invariant: %s\n", r.invariantErrors[0].c_str());
    CHECK(r.invariantErrors.empty() && r.cleared, "boten tömmer ett litet berg");
    BotConfig naive;
    naive.build = false;
    naive.buyUpgrades = false;
    BotResult n = runBot(6, naive, 7200.0, 0.05f, true, 120, false);
    CHECK(n.cleared, "även utan uppgraderingar ska ett litet berg gå att tömma");
}

// Slumpmässiga handlingar för att hitta krascher och trasiga tillstånd.
static void testFuzz() {
    const Content& c = content();
    for (uint64_t seed = 1; seed <= 300; seed++) {
        Game g;
        newGame(g, seed, 0, seed % 3 == 0 ? 50 : -1);
        Rng r(seed * 977 + 1);
        for (int step = 0; step < 1500; step++) {
            int a = r.below(12);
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
            update(g, (float)(r.unit() * 0.3));
            prompt(g, {TargetKind::Pile, -1});
            if (ns) prompt(g, {TargetKind::Station, r.below(ns)});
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
    std::printf("Potato Mountain: tester\n");
    testContent();
    testDeterminism();
    testBasicLoop();
    testMachines();
    testUpgradesAndBuilding();
    testPrices();
    testSaveLoad();
    testBotBuysTree();
    testSmallPile();
    testFuzz();
    if (failures == 0) std::printf("Alla tester gick igenom.\n");
    else std::printf("%d fel.\n", failures);
    return failures == 0 ? 0 : 1;
}
