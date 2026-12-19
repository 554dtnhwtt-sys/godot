// 3D-världen: gården, högen, stationerna, effekterna och det man bär.
#pragma once
#include <vector>

#include "core/game.h"
#include "raylib.h"

struct Ghost {
    bool active = false;
    int def = 0;
    float x = 0, z = 0;
    int rot = 0;
    bool ok = false;
};

struct WorldView {
    sk::Target highlight;      // det man tittar på
    bool highlightInReach = false;
    Ghost ghost;               // byggläget
    int hiddenStation = -1;    // stationen som flyttas
    bool drawHeld = true;
};

struct FlyFx {
    bool ingot = false;
    int type = 0;
    Vector3 from{}, to{};
    float t = 0, dur = 0.3f, delay = 0;
    bool toHand = false;       // målet följer handen
};

struct Puff {
    Vector3 pos{};
    float age = 0, life = 2.0f, size = 0.3f;
};

struct Confetti {
    Vector3 pos{}, vel{};
    float spin = 0, age = 0;
    Color c{};
};

struct FloatText {
    Vector3 pos{};
    char text[48] = {0};
    Color c{};
    float age = 0;
};

struct Flower {
    float x = 0, z = 0, threshold = 0, size = 1;
    Color c{};
};

struct Tree {
    float x = 0, z = 0, h = 4, r = 1.4f;
};

struct World {
    Mesh ground{};
    bool groundLoaded = false;
    int tilesPerSide = 0;
    float half = 12;
    std::vector<float> tileThreshold;
    std::vector<Color> tileDirt, tileGrass;
    float shownClean = 0;      // grönskan följer högen mjukt
    float uploadedClean = -1;
    std::vector<Flower> flowers;
    std::vector<Tree> trees;
    std::vector<Vector3> crates;
    std::vector<FlyFx> fly;
    std::vector<Puff> puffs;
    std::vector<Confetti> confetti;
    std::vector<FloatText> texts;
    std::vector<float> puffTimer;  // per station
    float time = 0;
    Vector3 hand{};            // där handen är i världen just nu
};

void worldInit(World& w, const sk::Game& g);
void worldFree(World& w);
void worldUpdate(World& w, const sk::Game& g, float dt);
void worldEvent(World& w, const sk::Game& g, const sk::GameEvent& e, Vector3 pickedFrom);
void worldCelebrate(World& w, Vector3 around);

Color skyColor(const World& w);
float sunAmount(const World& w);

void worldDraw(World& w, const sk::Game& g, const Camera3D& cam, const WorldView& v);
void worldDrawHeld(World& w, const sk::Game& g, const Camera3D& cam, float bob);
// Text och staplar ovanför stationer (anropas efter EndMode3D).
void worldDrawLabels(World& w, const sk::Game& g, const Camera3D& cam, int screenW, int screenH);

// Var spelaren tittar: närmaste station eller högen längs strålen.
sk::Target pickTarget(const sk::Game& g, Ray ray, float maxDist, int ignoreStation = -1);
// Var strålen träffar marken (y = 0). Returnerar false om den inte gör det.
bool groundPoint(Ray ray, float maxDist, Vector3& out);
