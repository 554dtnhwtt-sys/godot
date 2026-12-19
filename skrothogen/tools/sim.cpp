// Kör boten över många seeds utan grafik och skriver ut hur lång tid det tar
// att få bort skrothögen. Används för balansering.
//
//   build/sim/skrothogen-sim [--games N] [--reaction S] [--naive]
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
    int games = 100;
    BotConfig cfg;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--games") && i + 1 < argc) games = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--reaction") && i + 1 < argc) cfg.reactionTime = (float)std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--naive")) { cfg.rearrange = false; }
        else if (!std::strcmp(argv[i], "--nobuy")) { cfg.buyUpgrades = false; cfg.rearrange = false; }
    }
    auto errs = validateContent();
    for (auto& e : errs) std::printf("INNEHÅLLSFEL: %s\n", e.c_str());
    if (!errs.empty()) return 1;

    std::vector<double> times;
    std::map<std::string, std::vector<double>> buyTimes;
    int cleared = 0;
    double money = 0, ups = 0, built = 0;
    for (int s = 1; s <= games; s++) {
        BotResult r = runBot((uint64_t)s, cfg, 7200.0, 0.05f);
        if (r.cleared) cleared++;
        times.push_back(r.clearTime);
        money += r.moneyLeft;
        ups += r.upgradesBought;
        built += r.stationsBuilt;
        for (auto& b : r.buyLog) buyTimes[b.first].push_back(b.second);
    }
    std::sort(times.begin(), times.end());
    // Fyller ut till 16 tecken räknat i bokstäver, inte i byte (å, ä, ö är två byte).
    auto pad = [](const std::string& t) {
        int chars = 0;
        for (unsigned char ch : t) if ((ch & 0xC0) != 0x80) chars++;
        return t + std::string(chars < 16 ? 16 - chars : 0, ' ');
    };
    auto mmss = [](double t) { static char b[32]; std::snprintf(b, sizeof b, "%d:%02d", (int)t / 60, (int)t % 60); return std::string(b); };
    std::printf("Omgångar: %d, högen borta i %d\n", games, cleared);
    std::printf("Tid till tom hög: min %s, median %s, max %s\n", mmss(times.front()).c_str(),
                mmss(times[times.size() / 2]).c_str(), mmss(times.back()).c_str());
    std::printf("Snitt: %.1f uppgraderingar, %.1f byggda stationer, %.0f kr kvar\n", ups / games, built / games, money / games);
    std::printf("Uppgraderingar (andel omgångar, mediantid):\n");
    const Content& c = content();
    for (auto& u : c.upgrades) {
        auto it = buyTimes.find(u.id);
        if (it == buyTimes.end()) { if (!u.comingLater) std::printf("  %s aldrig\n", pad(u.name).c_str()); continue; }
        auto v = it->second;
        std::sort(v.begin(), v.end());
        std::printf("  %s %3d%%  %s\n", pad(u.name).c_str(), (int)(100 * v.size() / games), mmss(v[v.size() / 2]).c_str());
    }
    return 0;
}
