// En datorstyrd spelare som spelar Skrothögen utan grafik. Används för att
// hitta krascher och mäta hur lång tid det tar att få bort högen.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "game.h"

namespace sk {

struct BotConfig {
    bool buyUpgrades = true;   // köper uppgraderingar när den har råd
    bool rearrange = true;     // flyttar och bygger stationer nära högen
    float reactionTime = 0.0f; // paus i sekunder efter varje handling (människolik)
};

struct BotResult {
    bool cleared = false;
    double clearTime = 0;      // sekunder tills högen var borta
    int moneyLeft = 0;
    int upgradesBought = 0;
    int stationsBuilt = 0;
    std::vector<std::pair<std::string, double>> buyLog; // uppgradering, tidpunkt
    std::vector<std::string> invariantErrors;
};

class Bot {
public:
    explicit Bot(BotConfig cfg = BotConfig()) : cfg_(cfg) {}
    // Kör boten ett tidssteg. Anropa update(g, dt) separat.
    void step(Game& g, float dt, BotResult* log = nullptr);

private:
    bool walkTo(Game& g, Target t, float dt);
    void manage(Game& g, BotResult* log);
    Target chooseTask(const Game& g) const;

    BotConfig cfg_;
    float wait_ = 0.0f;
    bool arranged_ = false;
    float sideTime_ = 0.0f, sideX_ = 0.0f, sideZ_ = 0.0f; // när boten går runt ett hinder
};

// Spelar en hel omgång och returnerar resultatet.
BotResult runBot(uint64_t seed, BotConfig cfg, double maxTime = 3600.0, float dt = 0.05f, bool checkEveryStep = false);

} // namespace sk
