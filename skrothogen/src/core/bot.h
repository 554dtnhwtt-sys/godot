// En datorstyrd spelare som spelar Potato Mountain utan grafik. Används för
// att hitta krascher och mäta hur lång tid det tar att köpa hela trädet.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "game.h"

namespace sk {

struct BotConfig {
    bool buyUpgrades = true;   // köper uppgraderingar när den har råd
    bool build = true;         // placerar maskiner och drar band
    float reactionTime = 0.0f; // paus i sekunder efter varje handling (människolik)
};

struct BotResult {
    bool cleared = false;
    double clearTime = 0;      // sekunder tills berget var borta
    bool allBought = false;    // allt som går att köpa i trädet är köpt
    double allBoughtAt = 0;
    double endTime = 0;
    int64_t moneyLeft = 0;
    int64_t earned = 0;
    int64_t picked = 0;
    int64_t scooped = 0;       // potatisar som skoporna tog
    int64_t beltSold = 0;      // saker som banden sålde
    int belts = 0;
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
    void automate(Game& g); // band, skopa och tvättrumma

    BotConfig cfg_;
    float wait_ = 0.0f;
    float sideTime_ = 0.0f, sideX_ = 0.0f, sideZ_ = 0.0f; // när boten går runt ett hinder
    float nextAuto_ = 0.0f;   // nästa gång boten ser över banden
};

// Spelar en omgång och returnerar resultatet. Slutar när berget är borta,
// när allt i trädet är köpt (om stopWhenAllBought) eller vid maxTime.
// pileSize < 0 ger platsens berg.
BotResult runBot(uint64_t seed, BotConfig cfg, double maxTime = 3600.0, float dt = 0.05f,
                 bool checkEveryStep = false, int64_t pileSize = -1, bool stopWhenAllBought = true);

// Allt som går att köpa i trädet är köpt.
bool allBought(const Game& g);

} // namespace sk
