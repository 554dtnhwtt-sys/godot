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
    bool takeFinds = true;     // hämtar konstiga potatisar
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
    int64_t onBelt = 0;        // saker som boten lade på banden själv
    int belts = 0;
    int upgradesBought = 0;
    int stationsBuilt = 0;
    std::vector<std::pair<std::string, double>> buyLog; // uppgradering, tidpunkt
    std::vector<std::pair<std::string, double>> goalLog; // mål, tidpunkt
    int goalsDone = 0;
    int64_t finds = 0;         // konstiga potatisar som boten tog
    int findsMissed = 0;       // som sjönk tillbaka
    std::vector<std::string> invariantErrors;
};

class Bot {
public:
    explicit Bot(BotConfig cfg = BotConfig()) : cfg_(cfg) {}
    // Kör boten ett tidssteg. Anropa update(g, dt) separat.
    void step(Game& g, float dt, BotResult* log = nullptr);

private:
    bool walkTo(Game& g, Target t, float dt);
    bool findPath(Game& g, Target t);
    void manage(Game& g, BotResult* log);
    Target chooseTask(const Game& g) const;
    bool buildStep(Game& g, const std::string& what); // band, skopa och tvättrumma
    bool pileLine(Game& g, int target);

    BotConfig cfg_;
    float wait_ = 0.0f;
    std::vector<std::pair<float, float>> path_; // vägen runt ett hinder
    Target pathFor_;
    float nextAuto_ = 0.0f;   // nästa gång boten ser över köpen
    int next_ = 0;            // var i köpordningen boten är
    int fails_ = 0;           // misslyckade försök att ställa ut nästa sak
    // Bandet från bergets fot till tvättbaljan.
    bool hasRaw_ = false;
    float rawX_ = 0, rawZ_ = 0;
};

// Spelar en omgång och returnerar resultatet. Slutar när berget är borta,
// när allt i trädet är köpt (om stopWhenAllBought) eller vid maxTime.
// pileSize < 0 ger platsens berg.
BotResult runBot(uint64_t seed, BotConfig cfg, double maxTime = 3600.0, float dt = 0.05f,
                 bool checkEveryStep = false, int64_t pileSize = -1, bool stopWhenAllBought = true);

// Allt i trädet är köpt, och minst en av varje sak i bygglistan.
bool allBought(const Game& g);

} // namespace sk
