// Kör boten utan grafik och skriver ut när den köper varje uppgradering och
// hur lång tid det tar att köpa hela trädet. Används för balansering.
//
//   build/sim/skrothogen-sim [--reaction S] [--nobuy] [--pile N] [--minutes M]
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

#include "core/bot.h"
#include "core/content.h"

using namespace sk;

int main(int argc, char** argv) {
    BotConfig cfg;
    int64_t pile = -1;
    double minutes = 180;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--reaction") && i + 1 < argc) cfg.reactionTime = (float)std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--nobuy")) { cfg.buyUpgrades = false; cfg.build = false; }
        else if (!std::strcmp(argv[i], "--pile") && i + 1 < argc) pile = std::atoll(argv[++i]);
        else if (!std::strcmp(argv[i], "--minutes") && i + 1 < argc) minutes = std::atof(argv[++i]);
    }
    auto errs = validateContent();
    for (auto& e : errs) std::printf("INNEHÅLLSFEL: %s\n", e.c_str());
    if (!errs.empty()) return 1;

    // Spelet har ingen slump än, så en omgång räcker.
    BotResult r = runBot(1, cfg, minutes * 60.0, 0.05f, false, pile, pile < 0);
    auto mmss = [](double t) { static char b[32]; std::snprintf(b, sizeof b, "%d:%02d", (int)t / 60, (int)t % 60); return std::string(b); };
    // Fyller ut till 16 tecken räknat i bokstäver, inte i byte.
    auto pad = [](const std::string& t) {
        int chars = 0;
        for (unsigned char ch : t) if ((ch & 0xC0) != 0x80) chars++;
        return t + std::string(chars < 16 ? 16 - chars : 0, ' ');
    };
    std::printf("Paus efter handling: %.2f s\n", cfg.reactionTime);
    if (r.allBought) std::printf("Hela trädet köpt efter %s\n", mmss(r.allBoughtAt).c_str());
    else std::printf("Trädet blev inte klart på %s\n", mmss(r.endTime).c_str());
    if (pile > 0) std::printf("Berget (%lld) %s efter %s\n", (long long)pile, r.cleared ? "tömt" : "inte tömt", mmss(r.clearTime).c_str());
    std::printf("Plockade %lld potatisar, tjänade %lld mynt, %lld kvar, %d maskiner\n", (long long)r.picked,
                (long long)r.earned, (long long)r.moneyLeft, r.stationsBuilt);
    std::printf("Ur berget med skopan: %lld, banden sålde %lld saker, för hand på bandet %lld, %d bandbitar\n",
                (long long)r.scooped, (long long)r.beltSold, (long long)r.onBelt, r.belts);
    std::printf("Köp:\n");
    double prev = 0;
    for (auto& b : r.buyLog) {
        const Content& c = content();
        std::string name = b.first;
        int cost = 0;
        int u = c.upgradeIndex(b.first);
        if (u >= 0) { name = c.upgrades[u].name; cost = c.upgrades[u].cost; }
        else if (!name.empty() && name[0] == '+') {
            int st = c.stationIndex(name.substr(1));
            name = st >= 0 ? "+ " + c.stations[st].name : name;
            if (st >= 0) cost = c.stations[st].cost;
        }
        std::printf("  %s %5d mynt  %s  (+%s)\n", pad(name).c_str(), cost, mmss(b.second).c_str(), mmss(b.second - prev).c_str());
        prev = b.second;
    }
    return 0;
}
