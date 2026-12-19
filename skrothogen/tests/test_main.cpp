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
    int64_t bonus = g.money; // det första målet (plocka en potatis) har redan gett sin belöning
    CHECK(bonus == content().goals[0].reward, "första målet klart efter en plockning");
    CHECK(interact(g, {TargetKind::Station, stand}), "sälja");
    CHECK(g.money == bonus + 1 && g.carried.empty(), "fick ett mynt");
    CHECK(!sell(g, stand), "inget att sälja");
}

static void testMachines() {
    const Content& c = content();
    Game g;
    newGame(g, 2);
    g.money = 100000;
    int tub = c.stationIndex("wash_tub"), peeler = c.stationIndex("peeler"), pot = c.stationIndex("fry_pot");
    std::string why;
    CHECK(!canAffordBuild(g, peeler, &why), "skalaren syns inte förrän tvättbaljan är köpt");
    CHECK(shopVisible(g, c.shopIndex("wash_tub")) && !shopVisible(g, c.shopIndex("peeler")), "bara tvättbaljan syns från början");
    int64_t before = g.money;
    CHECK(buildStation(g, tub, 4, 14, 0), "köp och ställ ut tvättbaljan");
    CHECK(g.money == before - c.stations[tub].cost, "den första kostar fullt pris");
    CHECK(stationCost(g, tub) == 80, "nästa blir 60 % dyrare");
    CHECK(shopVisible(g, c.shopIndex("peeler")) && !shopVisible(g, c.shopIndex("fry_pot")), "nu syns skalaren men inte grytan");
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
    CHECK(buildStation(g, peeler, 8, 14, 0) && buildStation(g, pot, -5, -14, 0), "köp skalaren och grytan");
    int ps = (int)g.stations.size() - 1;
    g.stations[ps].in = 5;
    for (int i = 0; i < 200; i++) update(g, 0.05f);
    CHECK(g.stations[ps].out == 5, "grytan friterar av sig själv");
}

// Allt i bygglistan syns och mynten räcker.
static void openShop(Game& g) {
    for (auto& b : g.bought) b = std::max(b, 1);
    g.beltsBought = std::max(g.beltsBought, 1);
    g.money = 1000000;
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
    CHECK(!canBuy(g, c.upgradeIndex("scrub_brush"), &why) && why == "Needs a Wash Tub.", "Scrub Brush kräver en tvättbalja");
    CHECK(!canBuy(g, c.upgradeIndex("fast_belts"), &why) && why == "Needs a Conveyor Belt.", "Fast Belts kräver ett band");

    int tub = c.stationIndex("wash_tub"), peeler = c.stationIndex("peeler");
    CHECK(buildStation(g, tub, -8, 12, 0), "köp en tvättbalja");
    CHECK(canBuy(g, c.upgradeIndex("scrub_brush")), "nu går Scrub Brush att köpa");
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

// Bygger en linje av bandbitar genom punkterna, högst en hel bit åt gången.
static bool line(Game& g, std::vector<std::pair<float, float>> pts) {
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        float ax = pts[i].first, az = pts[i].second, bx = pts[i + 1].first, bz = pts[i + 1].second;
        int n = (int)std::ceil(beltLength(ax, az, bx, bz) / BELT_PIECE - 1e-4f);
        for (int k = 0; k < n; k++) {
            float t0 = (float)k / n, t1 = (float)(k + 1) / n;
            if (!buildBelt(g, ax + (bx - ax) * t0, az + (bz - az) * t0, ax + (bx - ax) * t1, az + (bz - az) * t1)) return false;
        }
    }
    return true;
}

static void testBelts() {
    const Content& c = content();
    Game g;
    newGame(g, 11);
    g.money = 100000;
    std::string why;
    CHECK(!canPlaceBelt(g, 10, 14, 10, 16, &why), "bandet syns inte förrän grytan är köpt");
    openShop(g);
    g.money = 100000;
    CHECK(canPlaceBelt(g, 10, 14, 10, 16), "en hel bit");
    CHECK(!canPlaceBelt(g, -1, 0, 1, 0, &why), "band i berget avvisas");
    CHECK(!canPlaceBelt(g, 10, 14, 10, 14.5f), "för kort bit avvisas");
    CHECK(!canPlaceBelt(g, 10, 14, 10, 17), "för lång bit avvisas");
    CHECK(!canPlaceBelt(g, 24.9f, 10, 24.9f, 12), "band utanför staketet avvisas");
    int64_t before = g.money;
    CHECK(beltCost(g) == BELT_PIECE_COST && buildBelt(g, 10, 14, 10, 16), "köp en bit");
    CHECK(g.money == before - BELT_PIECE_COST && beltCost(g) == 31, "den första kostar 30 och nästa 31");
    CHECK(!canPlaceBelt(g, 9, 15, 11, 15), "en bit som korsar en annan avvisas");
    CHECK(buildBelt(g, 10, 16, 10, 18), "nästa bit börjar där den förra slutar");
    CHECK(g.belts[0].next == 1 && g.belts[0].nextPos == 0.0f, "bitarna kopplas ihop");
    int tub = c.stationIndex("wash_tub");
    CHECK(!canPlace(g, tub, 10, 16, 0), "en maskin kan inte stå på ett band");
    before = g.money;
    CHECK(removeBelt(g, 1) && g.money == before + 31 && g.belts.size() == 1 && g.belts[0].next == -1,
          "ta bort en bit ger tillbaka vad nästa kostar");
    CHECK(beltCost(g) == 31, "och nästa kostar lika mycket igen");
    CHECK(!canPlaceBelt(g, 8, 16, 10, 16), "två bitar kan inte sluta i samma punkt");

    // Var nästa bit hamnar.
    float bx = 0, bz = 0;
    beltPieceEnd(g, 0, 20, 7, 20, bx, bz);
    CHECK(std::fabs(bx - 2) < 1e-3f && std::fabs(bz - 20) < 1e-3f, "en hel bit mot siktet");
    beltPieceEnd(g, 0, 20, 1.3f, 20, bx, bz);
    CHECK(std::fabs(bx - 1.3f) < 1e-3f, "kortare om man pekar nära");
    beltPieceEnd(g, 0, 20, 5, 22.1f, bx, bz);
    CHECK(std::fabs(std::atan2(bz - 20, bx) - 3.14159265f / 12 * 2) < 1e-3f, "riktningen går i steg om 15 grader");

    // En maskin vid bandets slut som inte tar saken: kön står still och inget försvinner.
    CHECK(buildStation(g, tub, 10, 16.0f + BELT_SNAP + 0.5f, 0), "tvättbalja vid bandets slut");
    CHECK(g.belts[0].to == (int)g.stations.size() - 1, "bandet lämnar till baljan");
    for (int i = 0; i < 6; i++) g.belts[0].items.push_back({c.itemIndex("fries"), 1.8f - i * 0.32f});
    for (int i = 0; i < 200; i++) update(g, 0.05f);
    CHECK(g.belts[0].items.size() == 6 && g.belts[0].items[0].pos == beltLength(g.belts[0]), "pommes stannar framför baljan");
    CHECK(checkInvariants(g).empty(), "kön håller avståndet");
    g.belts[0].items.clear();
    g.belts[0].items.push_back({0, 1.0f});
    for (int i = 0; i < 100; i++) update(g, 0.05f);
    CHECK(g.belts[0].items.empty() && g.stations.back().in + (int)g.stations.back().jobs.size() == 1, "potatisen hamnar i baljan");

    // Sidan av ett annat band.
    CHECK(buildBelt(g, 16, 10, 16, 12), "en bit");
    float ex = 15.8f, ez = 11.0f;
    snapBeltEnd(g, true, 14, 11, ex, ez);
    CHECK(std::fabs(ex - (16 - BELT_HALF - 0.05f)) < 1e-3f, "änden hamnar vid sidan av bandet");
    CHECK(buildBelt(g, 14, 11, ex, ez), "en bit som slutar på en annans sida");
    int last = (int)g.belts.size() - 1;
    CHECK(g.belts[last].next >= 0 && std::fabs(g.belts[last].nextPos - 1.0f) < 1e-3f, "sakerna går över mitt på biten");

    // För hand: lägg det man bär på bandet, som slutar vid ståndet.
    int stand = standIndex(g);
    const Station& sd = g.stations[stand];
    float hx, hz;
    stationHalf(sd.def, sd.rot, hx, hz);
    float endZ = sd.z + hz + BELT_SNAP;
    CHECK(buildBelt(g, sd.x, endZ + 2.0f, sd.x, endZ) && g.belts.back().to == stand, "en bit till ståndet");
    int sb = (int)g.belts.size() - 1;
    for (int i = 0; i < 20; i++) g.carried.push_back(0);
    g.capacity = 20;
    g.px = sd.x + 1.0f; g.pz = endZ + 1.0f;
    Target t{TargetKind::Belt, sb};
    t.at = 2.0f;
    CHECK(inReach(g, t) && prompt(g, t) == "E: Put 20 Potatoes on the belt", "texten vid bandet");
    CHECK(interact(g, t) && g.carried.size() == 13 && g.belts[sb].items.size() == 7, "sju får plats på en bit");
    CHECK(g.stats.onBelt == 7 && checkInvariants(g).empty(), "utspridda med plats emellan");
    before = g.money;
    for (int i = 0; i < 20 * 4; i++) update(g, 0.05f);
    CHECK(g.belts[sb].items.empty() && g.money > before && g.stats.beltSold == 7, "bandet säljer vid ståndet");
    g.px = 0; g.pz = 22;
    CHECK(!interact(g, t), "når inte bandet på avstånd");
}

// Bandet går genom maskinerna: ett band in i tvättbaljan och ett ut ur den till skalaren.
static void testThroughMachines() {
    const Content& c = content();
    Game g;
    newGame(g, 13);
    openShop(g);
    int tub = c.stationIndex("wash_tub"), peeler = c.stationIndex("peeler");
    CHECK(buildStation(g, tub, -10, 15, 0), "en tvättbalja");
    int tb = (int)g.stations.size() - 1;
    CHECK(buildStation(g, peeler, -5, 15, 0), "en skalare");
    int pl = (int)g.stations.size() - 1;
    float inX = -10.0f, inZ = 15.0f, outX = -10.0f, outZ = 15.0f, plX = -5.0f, plZ = 15.0f;
    snapBeltEnd(g, true, -14, 15, inX, inZ);
    CHECK(std::fabs(inX - (-10 - 0.65f - BELT_SNAP)) < 1e-3f, "bandet in slutar vid baljans sida");
    CHECK(line(g, {{-14, 15}, {inX, inZ}}), "band in i baljan");
    int in = (int)g.belts.size() - 1;
    CHECK(g.belts[in].to == tb && g.belts[in].from == -1, "bandet lämnar i baljan");
    snapBeltEnd(g, false, -5, 15, outX, outZ);
    snapBeltEnd(g, true, outX, outZ, plX, plZ);
    CHECK(line(g, {{outX, outZ}, {plX, plZ}}), "band ut ur baljan till skalaren");
    int out0 = (int)g.belts.size() - 2, out1 = (int)g.belts.size() - 1;
    CHECK(g.belts[out0].from == tb && g.belts[out1].to == pl, "bandet tar ur baljan och lämnar i skalaren");
    // Potatis på bandet in hamnar i baljan.
    for (int i = 0; i < 4; i++) g.belts[0].items.push_back({0, 1.2f - i * 0.4f});
    for (int i = 0; i < 20 * 6; i++) update(g, 0.05f);
    CHECK(g.stations[tb].in + (int)g.stations[tb].jobs.size() == 4, "fyra potatisar i baljan");
    // Det tvättade går själv vidare till skalaren.
    g.stations[tb].out = 5;
    for (int i = 0; i < 20 * 10; i++) update(g, 0.05f);
    CHECK(g.stations[tb].out == 0 && g.stations[pl].in + (int)g.stations[pl].jobs.size() == 5, "fem tvättade till skalaren");
    CHECK(checkInvariants(g).empty(), "linjen bryter inga invarianter");
    // Sparning: kopplingarna kommer tillbaka.
    std::string s1 = saveGame(g);
    Game h;
    std::string err;
    CHECK(loadGame(h, s1, &err) && saveGame(h) == s1, ("sparning med en linje: " + err).c_str());
    CHECK(h.belts[out0].from == tb && h.belts[in].to == tb, "linjen kopplas efter laddning");
    // En maskin som inte tar saken: bandet står still och inget försvinner.
    CHECK(moveStation(g, pl, -5, -15, 0), "flytta bort skalaren");
    CHECK(buildStation(g, tub, -4.85f, 15, 0), "en tvättbalja där skalaren stod");
    CHECK(g.belts[out1].to == (int)g.stations.size() - 1, "bandet slutar vid den nya baljan");
    g.stations[tb].out = 3;
    for (int i = 0; i < 20 * 8; i++) update(g, 0.05f);
    size_t onBelt = g.belts[out0].items.size() + g.belts[out1].items.size();
    CHECK(onBelt == 3 && g.stations.back().in == 0, "tvättade potatisar stannar framför baljan");
}

static void testAutomation() {
    const Content& c = content();
    Game g;
    newGame(g, 12);
    openShop(g);
    int scoop = c.stationIndex("scoop"), drum = c.stationIndex("wash_drum");
    std::string why;
    CHECK(!canPlace(g, scoop, 0, 16, 0, -1, &why), "skopan måste stå vid berget");
    CHECK(!canPlace(g, scoop, 0, 0, 0), "skopan kan inte stå i berget");
    float sz = g.pileFootprint + 0.9f;
    CHECK(buildStation(g, scoop, 0, sz, 0), "ställ ut skopan");
    int sc = (int)g.stations.size() - 1;
    CHECK(scoopReaches(g, sc), "skopan når berget");
    CHECK(buildStation(g, drum, 0, sz + 4.0f, 0), "ställ ut tvättrumman");
    int dm = (int)g.stations.size() - 1;
    float ax = g.stations[sc].x, az = g.stations[sc].z, bx = g.stations[dm].x, bz = g.stations[dm].z;
    snapBeltEnd(g, false, bx, bz, ax, az);
    snapBeltEnd(g, true, ax, az, bx, bz);
    CHECK(line(g, {{ax, az}, {bx, bz}}), "band från skopans ränna till trumman");
    CHECK(g.belts[0].from == sc && g.belts.back().to == dm, "bandet kopplas till skopan och trumman");
    // Ett band från trummans sida tar det tvättade hela vägen till ståndet.
    int stand = standIndex(g);
    float hx, hz;
    stationHalf(drum, 0, hx, hz);
    float sx = g.stations[dm].x + hx + BELT_SNAP, s2 = g.stations[dm].z;
    const Station& sd = g.stations[stand];
    float tx = sd.x - 2.0f, tz = sd.z + 1.1f + BELT_SNAP;
    int first = (int)g.belts.size();
    CHECK(line(g, {{sx, s2}, {tx, s2}, {tx, tz}}), "band hela vägen till ståndet");
    CHECK(g.belts[first].from == dm && g.belts.back().to == stand, "bandet tar ur trumman och slutar vid ståndet");
    g.px = -15; g.pz = 15;
    int64_t money = g.money, left = g.pileLeft;
    for (int i = 0; i < 20 * 120; i++) {
        update(g, 0.05f);
        if (i % 100 == 0) { auto e = checkInvariants(g); if (!e.empty()) { std::printf("  %s\n", e[0].c_str()); break; } }
    }
    CHECK(g.stats.scooped >= 90 && g.pileLeft == left - g.stats.scooped, "skopan gräver ur berget");
    CHECK(g.stats.beltSold > 40 && g.money > money + 40 * 3 - 1, "tvättade potatisar säljs utan spelaren");
    CHECK(checkInvariants(g).empty(), "automatiken bryter inga invarianter");

    // Sparning med band och saker på banden.
    std::string s1 = saveGame(g);
    Game h;
    std::string err;
    CHECK(loadGame(h, s1, &err) && saveGame(h) == s1, ("sparning med band: " + err).c_str());
    CHECK(h.belts.size() == g.belts.size() && h.belts[0].from == g.belts[0].from && h.belts.back().to == stand,
          "banden kopplas ihop efter laddning");
    // Version 1 utan band går fortfarande att läsa.
    Game v1;
    newGame(v1, 3);
    std::string old = saveGame(v1);
    old.replace(0, 16, "potatomountain 1");
    CHECK(loadGame(h, old, &err), "sparning av version 1 går att läsa");
    // Version 2 med upplåsningar och fritt ritade band: banden blir mynt.
    std::string v2 = "potatomountain 2\nseed 3\nplace farm\npile 1000 2000000\nplayer 0 20 0 0\nmoney 100 0\n"
                     "owned bucket\nowned conveyor\nstation stand 21.5 -23.4 0 0 0\nbelt 10 14 10 18 32\nbitem potato 1.0\nend\n";
    CHECK(loadGame(h, v2, &err) && h.belts.empty() && h.money == 132 && h.capacity == 5 && h.beltsBought == 1,
          ("sparning av version 2 går att läsa: " + err).c_str());

    // Big Scoop gör skopan dubbelt så snabb.
    float slow = workTime(g, scoop);
    CHECK(buy(g, c.upgradeIndex("big_scoop")) && workTime(g, scoop) < slow * 0.51f, "Big Scoop");
    float speed = beltSpeed(g);
    CHECK(buy(g, c.upgradeIndex("fast_belts")) && beltSpeed(g) > speed * 1.49f, "Fast Belts");
}

// Rullskalaren skalar själv, och ett band tar det skalade vidare till grytan.
static void testRollerPeeler() {
    const Content& c = content();
    Game g;
    newGame(g, 21);
    openShop(g);
    int rp = c.stationIndex("roller_peeler"), pot = c.stationIndex("fry_pot");
    CHECK(rp >= 0 && !c.stations[rp].manual, "rullskalaren går själv");
    CHECK(buildStation(g, rp, -8, 15, 0), "ställ ut rullskalaren");
    int r = (int)g.stations.size() - 1;
    CHECK(buildStation(g, pot, -1, 15, 0), "ställ ut grytan");
    int p = (int)g.stations.size() - 1;
    float ax = g.stations[r].x, az = g.stations[r].z, bx = g.stations[p].x, bz = g.stations[p].z;
    snapBeltEnd(g, false, bx, bz, ax, az);
    snapBeltEnd(g, true, ax, az, bx, bz);
    int first = (int)g.belts.size();
    CHECK(line(g, {{ax, az}, {bx, bz}}), "band från rullskalaren till grytan");
    CHECK(g.belts[first].from == r && g.belts.back().to == p, "bandet tar ur skalaren och slutar vid grytan");
    g.stations[r].in = 15;
    g.px = -15; g.pz = -15;
    int peeled = c.itemIndex("peeled"), fries = c.itemIndex("fries");
    for (int i = 0; i < 20 * 60; i++) update(g, 0.05f);
    CHECK(g.stats.madeBy[peeled] == 15, "rullskalaren skalar alla femton själv");
    CHECK(g.stats.madeBy[fries] >= 8, "grytan steker det skalade som bandet ger den");
    CHECK(checkInvariants(g).empty(), "rullskalaren bryter inga invarianter");
    float slow = workTime(g, rp);
    CHECK(buy(g, c.upgradeIndex("water_jets")) && workTime(g, rp) < slow * 0.51f, "Water Jets");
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
    // Boten ska klara alla mål utom de sista om berget, och i ordning.
    BotResult r = runBot(1, BotConfig(), 80.0 * 60.0, 0.05f, false, -1, false);
    int lastBuild = -1;
    for (size_t i = 0; i < c.goals.size(); i++)
        if (c.goals[i].kind != GoalKind::Dig) lastBuild = (int)i;
    CHECK(r.goalsDone > lastBuild, "boten klarar alla mål som inte gäller berget");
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
    const Content& c = content();
    Game g;
    newGame(g, 11);
    CHECK(g.find.def < 0, "ingen konstig potatis från start");
    // Utan att göra något: en dyker upp inom FIND_MAX sekunder och sjunker sedan tillbaka.
    int appeared = 0, gone = 0;
    for (int i = 0; i < (int)((FIND_MAX + FIND_LIFE + 5) / 0.05f); i++) {
        update(g, 0.05f);
        for (auto& e : g.events) { appeared += e.msg == Msg::FindAppeared; gone += e.msg == Msg::FindGone; }
        g.events.clear();
    }
    CHECK(appeared >= 1 && gone >= 1, "en konstig potatis dyker upp och sjunker tillbaka");
    // Fram till en och ta den.
    while (g.find.def < 0) { update(g, 0.05f); g.events.clear(); }
    float r = std::sqrt(g.find.x * g.find.x + g.find.z * g.find.z);
    CHECK(r < g.pileFootprint && r > g.pileFootprint * 0.7f, "den ligger nära bergets fot");
    g.px = g.find.x / r * (g.pileFootprint + 0.4f);
    g.pz = g.find.z / r * (g.pileFootprint + 0.4f);
    CHECK(inReach(g, {TargetKind::Find, -1}), "man når den från marken");
    int64_t left = g.pileLeft, money = g.money;
    int def = g.find.def;
    CHECK(interact(g, {TargetKind::Find, -1}), "ta den konstiga potatisen");
    CHECK(g.find.def < 0 && g.pileLeft == left - 1 && g.stats.finds == 1, "den är tagen och var en av potatisarna");
    const FindDef& d = c.finds[def];
    if (d.fx == FindFx::Coins) CHECK(g.money >= money + d.b, "guldpotatisen ger mynt");
    if (d.fx == FindFx::Twin) CHECK(g.twinTime > 0, "tvillingpotatisen sätter igång");
    if (d.fx == FindFx::Lucky) CHECK(g.luckyTime > 0, "turpotatisen sätter igång");
    if (d.fx == FindFx::Rocket) CHECK(g.rocketTime > 0 && walkSpeed(g) > BASE_SPEED * 1.3f, "raketpotatisen ger fart");
    // Varje effekt för sig.
    g.twinTime = 10;
    float before = workTime(g, 1);
    CHECK(before > 0, "maskinen har en arbetstid");
    g.luckyTime = 100;
    g.find = PileFind();
    g.findClock = 0; g.findNext = FIND_MAX;
    for (int i = 0; i < (int)((FIND_LUCKY_MAX + 1) / 0.05f) && g.find.def < 0; i++) { update(g, 0.05f); g.events.clear(); }
    CHECK(g.find.def >= 0, "med turpotatisen kommer nästa snart");
    // Sparas.
    std::string s1 = saveGame(g);
    Game h;
    CHECK(loadGame(h, s1) && saveGame(h) == s1 && h.find.def == g.find.def, "den konstiga potatisen sparas");
    // Boten hämtar dem.
    BotResult br = runBot(2, BotConfig(), 40.0 * 60.0, 0.05f, true, -1, false);
    CHECK(br.invariantErrors.empty(), "invarianter med konstiga potatisar");
    std::printf("  konstiga potatisar: boten tog %lld, %d sjönk tillbaka\n", (long long)br.finds, br.findsMissed);
    CHECK(br.finds >= 5, "boten hittar konstiga potatisar");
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

int main() {
    std::printf("Potato Mountain: tester\n");
    testContent();
    testDeterminism();
    testBasicLoop();
    testMachines();
    testUpgradesAndBuilding();
    testPrices();
    testBelts();
    testThroughMachines();
    testAutomation();
    testRollerPeeler();
    testSaveLoad();
    testBotBuysTree();
    testGoals();
    testFinds();
    testSmallPile();
    testFuzz();
    if (failures == 0) std::printf("Alla tester gick igenom.\n");
    else std::printf("%d fel.\n", failures);
    return failures == 0 ? 0 : 1;
}
