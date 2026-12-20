#include "world.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "app/assets.h"
#include "raymath.h"
#include "rlgl.h"

using namespace sk;

static float smooth(float e0, float e1, float x) {
    float t = Clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
// Maskinerna och sakerna ritas med kod (farm/...); andra modeller kommer från Kenney.
static const ModelInfo& stationModel(int def) {
    const std::string& m = content().stations[def].model;
    return m.rfind("farm/", 0) == 0 ? assets::env(m) : assets::model(m);
}
static float stationHeight(int def) {
    const ModelInfo& mi = stationModel(def);
    return mi.ok ? mi.size.y : 1.2f;
}
// Skopan vänder sig alltid mot berget. Annat står som spelaren vridit det.
static float stationYaw(const Station& s) {
    if (content().stations[s.def].kind == StationKind::Scoop) {
        float dx = -s.x, dz = -s.z;
        if (dx * dx + dz * dz > 1e-4f) return std::atan2(dx, dz);
    }
    return s.rot * 90.0f * DEG2RAD;
}
static Matrix stationMatrix(const Station& s) {
    return MatrixMultiply(MatrixRotateY(stationYaw(s)), MatrixTranslate(s.x, 0, s.z));
}
// Oljans yta i chipsfritösen (samma som FRYER_OIL_Y i farm.cpp).
constexpr float FRYER_OIL_Y_W = 0.8f;
// Bandets yta (samma som BELT_TOP i farm.cpp).
constexpr float BELT_Y = 0.36f;
static Vector3 stationLocal(const Station& s, Vector3 local) { return Vector3Transform(local, stationMatrix(s)); }

static const ModelInfo& itemModel(int item) {
    static std::vector<std::string> names;
    if (names.empty()) {
        for (auto& it : content().items) {
            if (it.id == "potato") names.push_back("farm/potato");
            else if (it.id == "fries") names.push_back("farm/fries");
            else names.push_back("farm/potato_" + it.id);
        }
    }
    static const ModelInfo none;
    if (item < 0 || item >= (int)names.size()) return none;
    return assets::env(names[item]);
}

static void drawItem(int item, Matrix world, float scale = 1.0f) {
    assets::drawModel(itemModel(item), MatrixMultiply(MatrixScale(scale, scale, scale), world));
}

static void drawCoin(Matrix world) {
    Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(0.07f, 0.012f, 0.07f), MatrixRotateX(PI / 2)), world);
    assets::drawMesh(assets::cylinder, m, {240, 190, 60, 255});
}

static bool stationIs(const Station& s, const char* id) { return content().stations[s.def].id == id; }

// Var i maskinen saker ligger (lokalt, framsidan mot +z). in: saker som väntar
// eller görs nu, annars färdiga saker. Ger false om platsen inte ska ritas.
static bool contentSlot(const Station& s, bool in, int i, float time, Vector3& pos, float& yaw) {
    float h1 = std::sin(i * 12.9898f) * 43758.5453f;
    float rnd = h1 - std::floor(h1);
    yaw = rnd * 2 * PI;
    auto sunflower = [&](int k, int n, float rad) {
        float r = rad * std::sqrt((k + 0.5f) / n), a = k * 2.39996f;
        return Vector2{std::cos(a) * r, std::sin(a) * r};
    };
    if (stationIs(s, "wash_tub")) {
        if (in) {
            if (i >= 14) return false;
            Vector2 p = sunflower(i, 14, 0.33f);
            pos = {-0.12f + p.x, 0.775f + std::sin(time * 2.0f + i) * 0.006f, p.y};
            yaw += time * 0.3f;
        } else {
            if (i >= 27) return false;
            int layer = i / 9, k = i % 9;
            pos = {0.45f + (k % 3 - 1) * 0.095f, 0.095f + layer * 0.055f, 0.28f + (k / 3 - 1) * 0.1f};
        }
        return true;
    }
    if (stationIs(s, "peeler")) {
        if (in) {
            if (i >= 9) return false;
            Vector2 p = sunflower(i % 5, 5, 0.11f);
            pos = {p.x, 1.3f + (i / 5) * 0.05f, -0.1f + p.y};
        } else {
            if (i >= 20) return false;
            int layer = i / 10, k = i % 10;
            pos = {(k % 5 - 2) * 0.08f, 0.785f + layer * 0.05f, 0.18f + (k / 5) * 0.11f};
        }
        return true;
    }
    if (stationIs(s, "scoop")) {
        // Lådan bak: ett lager i botten och ett ovanpå i mitten.
        if (in || i >= 20) return false;
        if (i < 12) pos = {((i % 4) - 1.5f) * 0.17f, 0.2f, -0.52f + (i / 4) * 0.17f};
        else pos = {(((i - 12) % 4) - 1.5f) * 0.15f + 0.02f, 0.27f, -0.44f + ((i - 12) / 4) * 0.17f};
        return true;
    }
    if (stationIs(s, "wash_drum")) {
        if (in) {
            if (i >= 8) return false;
            Vector2 p = sunflower(i % 5, 5, 0.1f);
            pos = {-0.74f + p.x, 1.1f + (i / 5) * 0.05f, p.y};
        } else {
            if (i >= 20) return false;
            int layer = i / 10, k = i % 10;
            pos = {0.76f + ((k % 2) - 0.5f) * 0.1f, 0.075f + layer * 0.055f, ((k / 2) - 2) * 0.09f};
        }
        return true;
    }
    if (stationIs(s, "roller_peeler")) {
        // I tratten väntar de tvättade; de som skalas rullar över rullarna och
        // ritas för sig. Det skalade hamnar i backen vid rännan.
        if (in) {
            if (i >= 8) return false;
            Vector2 p = sunflower(i % 5, 5, 0.1f);
            pos = {-0.92f + p.x, 1.1f + (i / 5) * 0.05f, p.y};
        } else {
            if (i >= 20) return false;
            int layer = i / 10, k = i % 10;
            pos = {0.92f + ((k % 2) - 0.5f) * 0.1f, 0.075f + layer * 0.055f, ((k / 2) - 2) * 0.09f};
        }
        return true;
    }
    if (stationIs(s, "slicer") || stationIs(s, "chip_fryer")) {
        // Tratten ovanpå (skäraren) eller vid -x (fritösen), och backen vid +x.
        bool sl = stationIs(s, "slicer");
        float hx = sl ? 0.0f : -1.18f, hy = sl ? 1.24f : 1.1f, ox = sl ? 0.52f : 1.22f;
        if (in) {
            if (i >= 8) return false;
            Vector2 p = sunflower(i % 5, 5, sl ? 0.08f : 0.09f);
            pos = {hx + p.x, hy + (i / 5) * 0.05f, p.y};
        } else {
            if (i >= 20) return false;
            int layer = i / 10, k = i % 10;
            pos = {ox + ((k % 2) - 0.5f) * 0.09f, 0.075f + layer * 0.04f, ((k / 2) - 2) * 0.085f};
        }
        return true;
    }
    if (stationIs(s, "fry_pot")) {
        if (in) {
            if (i >= 12) return false;
            Vector2 p = sunflower(i, 12, 0.26f);
            pos = {p.x, 0.765f + std::sin(time * 9.0f + i * 1.7f) * 0.004f, p.y};
        } else {
            if (i >= 10) return false;
            pos = {(i % 5 - 2) * 0.115f, 0.515f, 0.46f + (i / 5) * 0.09f};
            yaw = (rnd - 0.5f) * 0.6f;
        }
        return true;
    }
    return false;
}

// ------------------------------------------------------------ var sakerna syns
// Tre listor per maskin: L_IN (det som väntar eller görs, där det syns), L_STOVE
// (det som väntar på spisen bakom grytan) och L_OUT (färdiga saker i backen).
enum { L_IN = 0, L_STOVE = 1, L_OUT = 2 };
constexpr float BELT_ITEM_SCALE = 1.35f;
// Potatisen har foten i origo; mitten ligger så här högt (gånger skalan).
constexpr float ITEM_MID = 0.03f;

static float itemScale(const Station& s, int list) { return list == L_OUT && stationIs(s, "scoop") ? 1.3f : 1.0f; }

static int listCount(const Station& s, int list) {
    const StationDef& d = content().stations[s.def];
    if (list == L_OUT) return (d.kind == StationKind::Machine || d.kind == StationKind::Scoop) ? s.out : 0;
    if (d.kind != StationKind::Machine) return 0;
    int jobs = (int)s.jobs.size();
    if (list == L_STOVE) return stationIs(s, "fry_pot") ? s.in : 0;
    if (stationIs(s, "fry_pot")) return jobs;   // i grytan
    if (stationIs(s, "wash_drum")) return s.in; // i tratten; det som tvättas är inne i trumman
    if (stationIs(s, "roller_peeler")) return s.in; // i tratten; det som skalas ligger på rullarna
    if (stationIs(s, "slicer") || stationIs(s, "chip_fryer")) return s.in; // i tratten
    return s.in + jobs;
}

// Var sak nummer k i listan ligger (lokalt, med foten). False om den inte ritas.
static bool slotLocal(const Station& s, int list, int k, float time, Vector3& pos, float& yaw) {
    if (k < 0) return false;
    if (list == L_STOVE) {
        if (!stationIs(s, "fry_pot") || k >= 8) return false;
        yaw = 0.4f + k * 0.5f;
        pos = {-0.28f + (k % 3) * 0.045f, 0.48f + (k / 3) * 0.04f, -0.31f + (k % 2) * 0.05f};
        return true;
    }
    return contentSlot(s, list == L_IN, k, time, pos, yaw);
}

// Sakens mitt i världen.
static bool slotWorld(const Station& s, int list, int k, float time, Vector3& out) {
    Vector3 pos;
    float yaw;
    if (!slotLocal(s, list, k, time, pos, yaw)) return false;
    out = stationLocal(s, {pos.x, pos.y + ITEM_MID * itemScale(s, list), pos.z});
    return true;
}

static int& arriving(World& w, int st, int list) {
    auto& v = w.arrive[list];
    if ((int)v.size() <= st) v.resize((size_t)st + 1, 0);
    return v[(size_t)st];
}
static int arrivingC(const World& w, int st, int list) {
    const auto& v = w.arrive[list];
    return st < (int)v.size() ? v[(size_t)st] : 0;
}

// Punkten där sakerna läggs i och tas ut, för effekterna.
// Potatisen som ligger framme i ståndets lådor (ståndets egna koordinater).
static const std::vector<Vector3>& standDisplay() {
    static std::vector<Vector3> pts;
    if (!pts.empty()) return pts;
    // Lådornas inre mått och hur högt potatisen når. Högen är lägre ut mot kanterna.
    struct Box { float x, top, z, w, d; };
    const Box boxes[] = {{-1.3f, 1.0f, -0.22f, 0.5f, 0.34f}, {-0.6f, 1.0f, -0.22f, 0.5f, 0.34f},
                         {-2.45f, 0.25f, 0.42f, 0.42f, 0.28f}, {-2.42f, 0.55f, -0.2f, 0.42f, 0.28f}};
    int seed = 0;
    for (const Box& b : boxes)
        for (int layer = 0; layer < 3; layer++) {
            float f = 1.0f - layer * 0.33f;
            int nx = std::max(1, (int)std::lround(b.w * f / 0.085f)), nz = std::max(1, (int)std::lround(b.d * f / 0.085f));
            for (int i = 0; i < nx; i++)
                for (int k = 0; k < nz; k++) {
                    float h1 = std::sin(++seed * 12.9898f) * 43758.5453f, h2 = std::sin(seed * 39.346f) * 24634.6345f;
                    float u = h1 - std::floor(h1) - 0.5f, v = h2 - std::floor(h2) - 0.5f;
                    float x = b.x + ((i + 0.5f) / nx - 0.5f) * b.w * f + u * 0.03f;
                    float z = b.z + ((k + 0.5f) / nz - 0.5f) * b.d * f + v * 0.03f;
                    pts.push_back({x, b.top + layer * 0.04f + u * 0.01f, z});
                }
        }
    return pts;
}

static Vector3 inPoint(const Station& s) {
    if (content().stations[s.def].kind == StationKind::Stand) return stationLocal(s, {0.25f, 1.0f, 0.05f});

    if (stationIs(s, "wash_tub")) return stationLocal(s, {-0.12f, 0.85f, 0});
    if (stationIs(s, "peeler")) return stationLocal(s, {0, 1.3f, -0.1f});
    if (stationIs(s, "fry_pot")) return stationLocal(s, {0, 0.85f, 0});
    if (stationIs(s, "wash_drum")) return stationLocal(s, {-0.74f, 1.2f, 0});
    if (stationIs(s, "roller_peeler")) return stationLocal(s, {-0.92f, 1.2f, 0});
    if (stationIs(s, "slicer")) return stationLocal(s, {0, 1.32f, 0});
    if (stationIs(s, "chip_fryer")) return stationLocal(s, {-1.18f, 1.2f, 0});
    return stationLocal(s, {0, stationHeight(s.def) * 0.6f, 0});
}
static Vector3 outPoint(const Station& s) {
    if (stationIs(s, "wash_tub")) return stationLocal(s, {0.45f, 0.2f, 0.28f});
    if (stationIs(s, "peeler")) return stationLocal(s, {0, 0.82f, 0.24f});
    if (stationIs(s, "fry_pot")) return stationLocal(s, {0, 0.55f, 0.5f});
    if (stationIs(s, "scoop")) return stationLocal(s, {0, 0.4f, -0.33f});
    if (stationIs(s, "wash_drum")) return stationLocal(s, {0.76f, 0.2f, 0});
    if (stationIs(s, "roller_peeler")) return stationLocal(s, {0.92f, 0.2f, 0});
    if (stationIs(s, "slicer")) return stationLocal(s, {0.52f, 0.2f, 0});
    if (stationIs(s, "chip_fryer")) return stationLocal(s, {1.22f, 0.2f, 0});
    return stationLocal(s, {0, stationHeight(s.def) * 0.6f, 0});
}

// ------------------------------------------------------------ flygande saker
// En sak flyger till nästa plats i en lista. Platsen syns först när den landat.
// Utan plats (listan är full i bilden) flyger den in i maskinen, om inte needSlot.
static void flyInto(World& w, const Game& g, int item, Vector3 from, int st, int list, float dur, float arc,
                    float delay = 0, bool needSlot = false) {
    const Station& s = g.stations[(size_t)st];
    int& n = arriving(w, st, list);
    int idx = std::max(0, listCount(s, list) - 1 - n);
    FlyFx f;
    f.item = item;
    f.from = from;
    f.dur = dur;
    f.arc = arc;
    f.delay = delay;
    f.scale = itemScale(s, list);
    Vector3 to;
    if (slotWorld(s, list, idx, w.time, to)) {
        f.slotSt = st;
        f.slotList = list;
        f.slotIdx = idx;
        f.to = to;
        n++;
    } else {
        if (needSlot) return;
        f.to = inPoint(s);
    }
    w.fly.push_back(f);
}

// En sak kommer till en maskin (från bandet, armen eller handen) och flyger dit
// den syns: grytan tar den på spisen om den inte får plats i grytan, trumman i tratten.
static void arriveAt(World& w, const Game& g, int item, Vector3 from, int st, float dur, float arc, float delay = 0) {
    if (st < 0 || st >= (int)g.stations.size()) return;
    const Station& s = g.stations[(size_t)st];
    const StationDef& d = content().stations[s.def];
    w.claimed.resize(g.stations.size(), 0);
    if (d.kind != StationKind::Machine) {
        FlyFx f;
        f.item = item; f.from = from; f.to = inPoint(s); f.dur = dur; f.arc = arc; f.delay = delay;
        w.fly.push_back(f);
        return;
    }
    if (stationIs(s, "fry_pot")) {
        if (s.in > 0) { flyInto(w, g, item, from, st, L_STOVE, dur, arc, delay); return; }
        w.claimed[(size_t)st]++; // gick rakt ner i grytan
        flyInto(w, g, item, from, st, L_IN, dur, arc, delay);
        return;
    }
    if ((stationIs(s, "wash_drum") || stationIs(s, "roller_peeler") || stationIs(s, "slicer") || stationIs(s, "chip_fryer")) && s.in == 0) {
        w.claimed[(size_t)st]++; // rakt in genom tratten
        FlyFx f;
        f.item = item; f.from = from; f.to = inPoint(s); f.to.y -= 0.08f; f.dur = dur; f.arc = arc; f.delay = delay;
        w.fly.push_back(f);
        return;
    }
    flyInto(w, g, item, from, st, L_IN, dur, arc, delay);
}

// En sak flyger till ett band och landar där saken ligger på bandet just nu.
static void flyToBelt(World& w, int item, Vector3 from, int belt, float pos, float dur, float arc, float delay = 0) {
    FlyFx f;
    f.item = item;
    f.from = from;
    f.to = from;
    f.belt = belt;
    f.beltPos = pos;
    f.dur = dur;
    f.arc = arc;
    f.delay = delay;
    f.scale = BELT_ITEM_SCALE;
    w.fly.push_back(f);
}

static Vector3 beltEnd(const Belt& b) { return {b.bx, BELT_Y + ITEM_MID * BELT_ITEM_SCALE, b.bz}; }

static void addFloatText(World& w, Vector3 pos, const char* s, Color col) {
    FloatText t;
    t.pos = pos;
    std::snprintf(t.text, sizeof t.text, "%s", s);
    t.c = col;
    w.texts.push_back(t);
}

// ------------------------------------------------------------ start
void worldInit(World& w, const Game& g) {
    worldFree(w);
    const PlaceDef& p = placeOf(g);
    w.half = p.yardHalf;
    w.shownClean = cleanFraction(g);
    sceneryInit(w.scenery, g);
    pileInit(w.pile, g.seed);
    w.fly.clear();
    w.puffs.clear();
    w.confetti.clear();
    w.texts.clear();
    w.puffTimer.clear();
    w.anim.clear();
    for (auto& a : w.arrive) a.assign(g.stations.size(), 0);
    w.prevJobs.clear();
    for (auto& st : g.stations) w.prevJobs.push_back((int)st.jobs.size());
    w.madeNow.assign(g.stations.size(), 0);
    w.claimed.assign(g.stations.size(), 0);
    w.beltHide.clear();
    w.onBeltNow = 0;
    w.butterflies.clear();
    w.birds.clear();
}

void worldFree(World& w) {
    sceneryFree(w.scenery);
    pileFree(w.pile);
}

static Vector3 lerp3(Vector3 a, Vector3 b, float t) { return Vector3Lerp(a, b, Clamp(t, 0.0f, 1.0f)); }

gfx::Frame worldFrame(const World& w, const Game& g) {
    const PlaceDef& p = placeOf(g);
    // Klar sommardag tills årstiderna kommer in.
    const float c = 1.0f, air = 1.0f;
    gfx::Frame f;
    f.sunDir = Vector3Normalize({-0.45f, 0.79f, 0.46f});
    f.sunColor = lerp3({2.1f, 1.75f, 1.3f}, {3.3f, 3.0f, 2.6f}, air);
    f.skyColor = lerp3({0.36f, 0.33f, 0.29f}, {0.34f, 0.44f, 0.62f}, air);
    f.groundColor = lerp3({0.16f, 0.14f, 0.11f}, {0.16f, 0.17f, 0.1f}, c);
    f.horizonColor = lerp3({0.5f, 0.42f, 0.31f}, {0.56f, 0.72f, 0.88f}, air);
    f.zenithColor = lerp3({0.2f, 0.24f, 0.3f}, {0.12f, 0.32f, 0.78f}, air);
    f.fogDensity = 0.0028f + 0.0075f * (1.0f - air);
    f.exposure = 1.0f;
    f.saturation = 0.92f + 0.13f * air;
    f.time = w.time;
    f.clean = c;
    f.lush = 0.2f + 0.8f * smooth(0.0f, 0.9f, c);
    f.pileRadius = g.pileLeft <= 0 ? 0.0f : p.pileRadius * pileShell(g) + 0.3f;
    f.yardHalf = p.yardHalf;
    f.wind = 1.0f;
    f.cloudCover = 0.75f - 0.35f * air;
    f.smog = 1.0f - air;
    return f;
}

Color skyColor(const World& /*w*/) { return {150, 196, 236, 255}; }

// ------------------------------------------------------------ liv
static float rnd(float a, float b) { return a + (b - a) * GetRandomValue(0, 10000) / 10000.0f; }

// En plats där det är grönt: ängen utanför eller den del av gården som grönskat.
static Vector3 greenSpot(const World& w, Vector3 near, float radius) {
    for (int tries = 0; tries < 12; tries++) {
        float a = rnd(0, 2 * PI), d = rnd(0.5f, radius);
        float x = near.x + std::cos(a) * d, z = near.z + std::sin(a) * d;
        float r = std::sqrt(x * x + z * z);
        if (r > 34.0f) continue;
        if (r < 9.5f) continue; // inte i berget
        return {x, terrainHeight(x, z, w.half) + rnd(0.35f, 1.3f), z};
    }
    float a = rnd(0, 2 * PI), d = rnd(w.half + 2.0f, w.half + 9.0f);
    float x = std::cos(a) * d, z = std::sin(a) * d;
    return {x, terrainHeight(x, z, w.half) + rnd(0.4f, 1.2f), z};
}

static void updateCritters(World& w, const Game& /*g*/, float dt) {
    static const Color wings[] = {{250, 236, 120, 255}, {250, 250, 245, 255}, {244, 150, 70, 255},
                                  {150, 190, 250, 255}, {240, 150, 200, 255}};
    // Fjärilar: fler ju grönare det är.
    const int want = 16;
    while ((int)w.butterflies.size() < want) {
        Critter c;
        c.pos = greenSpot(w, {rnd(-20, 20), 0, rnd(-20, 20)}, 12.0f);
        c.target = greenSpot(w, c.pos, 4.0f);
        c.phase = rnd(0, 10);
        c.speed = rnd(0.8f, 1.5f);
        c.c = wings[GetRandomValue(0, 4)];
        w.butterflies.push_back(c);
    }
    if ((int)w.butterflies.size() > want) w.butterflies.resize(want);
    for (auto& c : w.butterflies) {
        c.phase += dt;
        c.retarget -= dt;
        Vector3 to = Vector3Subtract(c.target, c.pos);
        if (c.retarget <= 0 || Vector3Length(to) < 0.3f) {
            c.target = greenSpot(w, c.pos, 4.0f);
            c.retarget = rnd(1.5f, 4.0f);
        }
        Vector3 want = Vector3Scale(Vector3Normalize(to), c.speed);
        want.y += std::sin(c.phase * 7.0f) * 0.9f; // fladdrigt
        c.vel = Vector3Lerp(c.vel, want, std::min(1.0f, dt * 2.5f));
        c.pos = Vector3Add(c.pos, Vector3Scale(c.vel, dt));
        float ground = terrainHeight(c.pos.x, c.pos.z, w.half) + 0.15f;
        c.pos.y = std::max(c.pos.y, ground);
    }
    // Fåglar som kretsar högt uppe.
    const int wantBirds = 7;
    while ((int)w.birds.size() < wantBirds) {
        Critter c;
        c.target = {rnd(-25, 25), rnd(20, 34), rnd(-35, 15)}; // mittpunkten de kretsar runt
        c.phase = rnd(0, 2 * PI);
        c.speed = rnd(0.12f, 0.22f) * (GetRandomValue(0, 1) ? 1.0f : -1.0f);
        c.retarget = rnd(14, 30); // radie
        w.birds.push_back(c);
    }
    if ((int)w.birds.size() > wantBirds) w.birds.resize(wantBirds);
    for (auto& c : w.birds) {
        c.phase += c.speed * dt;
        Vector3 prev = c.pos;
        c.pos = {c.target.x + std::cos(c.phase) * c.retarget, c.target.y + std::sin(c.phase * 2.3f) * 1.5f,
                 c.target.z + std::sin(c.phase) * c.retarget};
        if (dt > 0) c.vel = Vector3Scale(Vector3Subtract(c.pos, prev), 1.0f / dt);
    }
}

// ------------------------------------------------------------ uppdatering
static Color findColor(int def) {
    const Content& c = content();
    uint32_t v = (def >= 0 && def < (int)c.finds.size()) ? c.finds[def].color : 0xFFFFFFFFu;
    return {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), 255};
}

// Den konstiga potatisen ligger på bergets yta: sök ytan uppifrån då och då,
// eftersom berget ändras när man plockar.
static void updateFind(World& w, const Game& g, float dt) {
    if (g.find.def < 0) { w.findDef = -1; return; }
    if (w.findDef != g.find.def) { w.findDef = g.find.def; w.findAge = 0; w.findProbe = 0; }
    w.findAge += dt;
    w.findProbe -= dt;
    if (w.findProbe > 0 && std::fabs(w.findPos.x - g.find.x) + std::fabs(w.findPos.z - g.find.z) < 0.01f) return;
    w.findProbe = 0.25f;
    Vector3 hit;
    float y = 0.15f;
    if (pileRaycast(w.pile, {g.find.x, 30.0f, g.find.z}, {0, -1, 0}, 40.0f, hit)) y = hit.y;
    w.findPos = {g.find.x, y, g.find.z};
}

bool worldFindHit(const World& w, const Game& g, Ray ray, float maxDist) {
    if (g.find.def < 0 || w.findDef < 0) return false;
    RayCollision rc = GetRayCollisionSphere(ray, {w.findPos.x, w.findPos.y + 0.12f, w.findPos.z}, 0.5f);
    return rc.hit && rc.distance < maxDist;
}

void worldUpdate(World& w, const Game& g, float dt) {
    w.time += dt;
    pileUpdate(w.pile, dt);
    updateFind(w, g, dt);
    float target = cleanFraction(g);
    w.shownClean += (target - w.shownClean) * std::min(1.0f, dt * 1.5f);

    sceneryUpdate(w.scenery, g, w.shownClean);

    // Flygande saker: målet följer platsen de ska till, så att de landar där saken syns.
    w.beltHide.resize(g.belts.size());
    for (size_t i = 0; i < g.belts.size(); i++) w.beltHide[i].assign(g.belts[i].items.size(), 0);
    for (auto& f : w.fly) {
        f.since += dt;
        if (f.delay > 0) f.delay -= dt;
        else f.t += dt;
        if (f.slotSt >= 0 && f.slotSt < (int)g.stations.size()) {
            Vector3 to;
            if (slotWorld(g.stations[(size_t)f.slotSt], f.slotList, f.slotIdx, w.time, to)) f.to = to;
        }
        if (f.belt >= 0 && f.belt < (int)g.belts.size()) {
            const Belt& b = g.belts[(size_t)f.belt];
            float want = std::min(beltLength(b), f.beltPos + beltSpeed(g) * f.since);
            int best = -1;
            float bd = 0.8f;
            for (size_t k = 0; k < b.items.size(); k++) {
                if (w.beltHide[(size_t)f.belt][k]) continue;
                float d = std::fabs(b.items[k].pos - want);
                if (d < bd) { bd = d; best = (int)k; }
            }
            if (best >= 0) {
                w.beltHide[(size_t)f.belt][(size_t)best] = 1;
                float x, z;
                beltPoint(b, b.items[(size_t)best].pos, x, z);
                f.to = {x, BELT_Y + ITEM_MID * BELT_ITEM_SCALE, z};
            }
        }
    }
    for (auto& f : w.fly)
        if (f.t >= f.dur && f.slotSt >= 0) {
            int& n = arriving(w, f.slotSt, f.slotList);
            n = std::max(0, n - 1);
        }
    w.fly.erase(std::remove_if(w.fly.begin(), w.fly.end(), [](const FlyFx& f) { return f.t >= f.dur; }), w.fly.end());
    w.onBeltNow = 0;

    // Jobb som börjar: grytan tar från spisen, trumman ur tratten.
    w.prevJobs.resize(g.stations.size(), 0);
    w.madeNow.resize(g.stations.size(), 0);
    w.claimed.resize(g.stations.size(), 0);
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        int jobs = (int)s.jobs.size();
        int starts = jobs - w.prevJobs[i] + w.madeNow[i] - w.claimed[i];
        w.prevJobs[i] = jobs;
        w.madeNow[i] = 0;
        w.claimed[i] = 0;
        if (starts <= 0 || content().stations[s.def].kind != StationKind::Machine) continue;
        int item = content().stations[s.def].inputIdx;
        for (int k = 0; k < starts && k < 6; k++) {
            if (stationIs(s, "fry_pot")) {
                Vector3 from;
                if (!slotWorld(s, L_STOVE, s.in + k, w.time, from)) from = stationLocal(s, {-0.25f, 0.55f, -0.28f});
                flyInto(w, g, item, from, (int)i, L_IN, 0.4f, 0.22f, k * 0.08f);
            } else if (stationIs(s, "wash_drum")) {
                Vector3 from;
                if (!slotWorld(s, L_IN, s.in + k, w.time, from)) continue;
                FlyFx f;
                f.item = item; f.from = from; f.to = stationLocal(s, {-0.62f, 0.98f, 0}); f.dur = 0.25f; f.arc = 0.02f; f.delay = k * 0.06f;
                w.fly.push_back(f);
            } else if (stationIs(s, "slicer") || stationIs(s, "chip_fryer")) {
                // Ur tratten ner i kåpan, eller ner i oljan där skivan tar över.
                Vector3 from;
                if (!slotWorld(s, L_IN, s.in + k, w.time, from)) continue;
                FlyFx f;
                bool sl = stationIs(s, "slicer");
                f.item = item; f.from = from; f.to = stationLocal(s, sl ? Vector3{0, 1.0f, 0} : Vector3{-0.82f, 0.84f, 0});
                f.dur = 0.22f; f.arc = 0.02f; f.delay = k * 0.06f;
                w.fly.push_back(f);
            } else if (stationIs(s, "roller_peeler")) {
                // Ur tratten ner på rullarna, där den rullande potatisen tar över.
                Vector3 from;
                if (!slotWorld(s, L_IN, s.in + k, w.time, from)) continue;
                FlyFx f;
                f.item = item; f.from = from; f.to = stationLocal(s, {-0.58f, 0.85f, 0}); f.dur = 0.22f; f.arc = 0.02f; f.delay = k * 0.06f;
                w.fly.push_back(f);
            }
        }
    }

    // Ånga från grytan, stänk från baljan och skal från skalaren.
    w.puffTimer.resize(g.stations.size(), 0.0f);
    w.anim.resize(g.stations.size(), 0.0f);
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        const StationDef& d = content().stations[s.def];
        if (d.kind == StationKind::Scoop) {
            if (s.jobs.empty()) continue;
            // Kedjan går en skopa (0,4 m) för varje potatis.
            w.anim[i] += dt * 0.4f / std::max(0.2f, workTime(g, s.def));
            w.puffTimer[i] -= dt;
            if (w.puffTimer[i] > 0) continue;
            w.puffTimer[i] = rnd(0.35f, 0.7f);
            Puff p;
            p.pos = stationLocal(s, {rnd(-0.15f, 0.15f), 0.15f, 1.4f});
            p.life = 1.0f; p.size = 0.08f; p.grow = 0.25f; p.rise = 0.15f; p.spin = rnd(0, 360);
            p.c = {130, 108, 84, 255}; p.alpha = 0.4f;
            w.puffs.push_back(p);
            continue;
        }
        if (d.kind != StationKind::Machine) continue;
        if (stationIs(s, "slicer")) {
            if (s.jobs.empty()) continue;
            w.puffTimer[i] -= dt;
            if (w.puffTimer[i] > 0) continue;
            w.puffTimer[i] = rnd(0.04f, 0.09f);
            // Skivor och stärkelsevatten som stänker ur rännan.
            Puff p;
            p.spin = rnd(0, 360);
            p.pos = stationLocal(s, {0.42f + rnd(-0.03f, 0.03f), 0.7f, rnd(-0.06f, 0.06f)});
            p.life = 0.4f; p.size = 0.026f; p.grow = 0.02f; p.rise = -1.1f;
            p.c = {238, 222, 160, 255}; p.alpha = 0.9f;
            w.puffs.push_back(p);
            continue;
        }
        if (stationIs(s, "chip_fryer")) {
            if (s.jobs.empty()) continue;
            w.anim[i] += dt * 0.25f;
            w.puffTimer[i] -= dt;
            if (w.puffTimer[i] > 0) continue;
            w.puffTimer[i] = rnd(0.08f, 0.18f);
            Puff p;
            p.spin = rnd(0, 360);
            if (rnd(0, 1) < 0.5f) {
                // Ånga ur skorstenen.
                p.pos = stationLocal(s, {0.15f + rnd(-0.04f, 0.04f), 2.1f, -0.05f});
                p.life = 2.8f; p.size = 0.14f; p.grow = 0.45f; p.rise = 0.7f;
            } else {
                // Ånga från oljan vid huvens kanter.
                float x = rnd(0, 1) < 0.5f ? rnd(-0.9f, -0.6f) : rnd(0.6f, 0.85f);
                p.pos = stationLocal(s, {x, 0.86f, rnd(-0.3f, 0.3f)});
                p.life = 1.6f; p.size = 0.08f; p.grow = 0.25f; p.rise = 0.5f;
            }
            p.c = {236, 234, 230, 255}; p.alpha = 0.32f;
            w.puffs.push_back(p);
            continue;
        }
        if (stationIs(s, "roller_peeler")) {
            if (s.jobs.empty()) continue;
            w.anim[i] += dt * 7.0f;
            w.puffTimer[i] -= dt;
            if (w.puffTimer[i] > 0) continue;
            w.puffTimer[i] = rnd(0.02f, 0.05f);
            Puff p;
            p.spin = rnd(0, 360);
            if (rnd(0, 1) < 0.75f) {
                // Vatten ur munstyckena.
                p.pos = stationLocal(s, {-0.5f + (float)(int)rnd(0, 5.99f) * 0.2f, 1.13f, -0.04f});
                p.life = 0.3f; p.size = 0.022f; p.grow = 0.04f; p.rise = -1.4f;
                p.c = {200, 226, 240, 255}; p.alpha = 0.8f;
            } else {
                // Skal som faller ner i baljan.
                p.pos = stationLocal(s, {0.15f + rnd(-0.05f, 0.05f), 0.55f, rnd(-0.05f, 0.05f)});
                p.life = 0.5f; p.size = 0.03f; p.grow = 0.0f; p.rise = -0.7f;
                p.c = {150, 112, 70, 255}; p.alpha = 0.9f;
            }
            w.puffs.push_back(p);
            continue;
        }
        if (stationIs(s, "wash_drum")) {
            if (s.jobs.empty()) continue;
            w.anim[i] += dt * 2.4f;
            w.puffTimer[i] -= dt;
            if (w.puffTimer[i] > 0) continue;
            w.puffTimer[i] = rnd(0.03f, 0.07f);
            Puff p;
            p.pos = stationLocal(s, {rnd(-0.42f, 0.42f), 1.28f, -0.1f});
            p.life = 0.45f; p.size = 0.025f; p.grow = 0.05f; p.rise = -1.2f; p.spin = rnd(0, 360);
            p.c = {200, 226, 240, 255}; p.alpha = 0.8f;
            w.puffs.push_back(p);
            continue;
        }
        bool worked = d.manual && g.workStation == (int)i && g.workHold > 0 && !s.jobs.empty();
        bool frying = !d.manual && !s.jobs.empty();
        if (worked) w.anim[i] += dt * 9.0f;
        if (!worked && !frying) continue;
        w.puffTimer[i] -= dt;
        if (w.puffTimer[i] > 0) continue;
        Puff p;
        p.spin = rnd(0, 360);
        if (frying) {
            w.puffTimer[i] = rnd(0.12f, 0.25f);
            p.pos = stationLocal(s, {rnd(-0.2f, 0.2f), 0.85f, rnd(-0.2f, 0.2f)});
            p.life = 2.6f; p.size = 0.12f; p.grow = 0.3f; p.rise = 0.55f;
            p.c = {236, 234, 230, 255}; p.alpha = 0.35f;
        } else if (stationIs(s, "wash_tub")) {
            w.puffTimer[i] = rnd(0.05f, 0.12f);
            p.pos = stationLocal(s, {-0.12f + rnd(-0.25f, 0.25f), 0.82f, rnd(-0.25f, 0.25f)});
            p.life = 0.5f; p.size = 0.04f; p.grow = 0.12f; p.rise = 0.5f;
            p.c = {210, 232, 240, 255}; p.alpha = 0.7f;
        } else {
            w.puffTimer[i] = rnd(0.06f, 0.14f);
            p.pos = stationLocal(s, {rnd(-0.1f, 0.1f), 0.85f, 0.12f});
            p.life = 0.6f; p.size = 0.03f; p.grow = 0.05f; p.rise = -0.4f;
            p.c = {200, 170, 120, 255}; p.alpha = 0.8f;
        }
        w.puffs.push_back(p);
    }
    for (auto& p : w.puffs) {
        p.age += dt;
        float slow = 1.0f / (1.0f + p.age * 0.6f); // röken saktar in och sprids
        p.pos.y += p.rise * slow * dt;
        p.pos.x += 0.8f * 0.25f * (1.0f - slow) * dt * 2.0f;
        p.pos.z += 0.6f * 0.25f * (1.0f - slow) * dt * 2.0f;
        p.size += p.grow * dt;
        p.spin += 12.0f * dt;
    }

    updateCritters(w, g, dt);
    w.puffs.erase(std::remove_if(w.puffs.begin(), w.puffs.end(), [](const Puff& p) { return p.age >= p.life; }), w.puffs.end());

    for (auto& c : w.confetti) {
        c.age += dt;
        c.vel.y -= 1.6f * dt;
        c.vel.y = std::max(c.vel.y, -1.1f);
        c.pos = Vector3Add(c.pos, Vector3Scale(c.vel, dt));
        c.pos.x += std::sin(c.age * 3 + c.spin) * 0.3f * dt;
        c.spin += dt * 4;
    }
    w.confetti.erase(std::remove_if(w.confetti.begin(), w.confetti.end(),
                                    [](const Confetti& c) { return c.age > 7 || c.pos.y < 0.02f; }),
                     w.confetti.end());

    // Banden: listerna går om bandet är tomt eller sakerna rör sig.
    w.beltPhase.resize(g.belts.size(), 0.0f);
    w.beltSum.resize(g.belts.size(), -1.0f);
    bool ticking = g.stats.time != w.beltTime;
    w.beltTime = g.stats.time;
    for (size_t i = 0; i < g.belts.size(); i++) {
        float sum = (float)g.belts[i].items.size() * 1000.0f;
        for (auto& it : g.belts[i].items) sum += it.pos;
        bool moving = ticking && (g.belts[i].items.empty() || std::fabs(sum - w.beltSum[i]) > 1e-4f);
        if (moving) w.beltPhase[i] += dt * BELT_SPEED;
        w.beltSum[i] = sum;
    }
    // Det banden säljer visas som en siffra i taget, inte en per potatis.
    w.beltCoinTimer += dt;
    if (w.beltCoins > 0 && w.beltCoinTimer >= 1.2f && w.beltCoinStation >= 0 && w.beltCoinStation < (int)g.stations.size()) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "+%d", w.beltCoins);
        addFloatText(w, stationLocal(g.stations[w.beltCoinStation], {0, 1.7f, 0.3f}), buf, {255, 225, 90, 255});
        w.beltCoins = 0;
        w.beltCoinTimer = 0;
    }

    for (auto& t : w.texts) {
        t.age += dt;
        t.pos.y += 0.6f * dt;
    }
    w.texts.erase(std::remove_if(w.texts.begin(), w.texts.end(), [](const FloatText& t) { return t.age > 1.6f; }), w.texts.end());
}

void worldCelebrate(World& w, Vector3 around, int count, float spread) {
    static const Color cols[] = {{250, 90, 90, 255}, {250, 210, 60, 255}, {90, 200, 120, 255},
                                 {90, 160, 250, 255}, {230, 120, 230, 255}, {250, 250, 250, 255}};
    for (int i = 0; i < count; i++) {
        Confetti c;
        float a = GetRandomValue(0, 6283) / 1000.0f, d = GetRandomValue(0, (int)(spread * 100)) / 100.0f;
        c.pos = {around.x + std::cos(a) * d, 3.0f + GetRandomValue(0, 300) / 100.0f, around.z + std::sin(a) * d};
        c.vel = {GetRandomValue(-50, 50) / 100.0f, GetRandomValue(0, 150) / 100.0f, GetRandomValue(-50, 50) / 100.0f};
        c.spin = GetRandomValue(0, 628) / 100.0f;
        c.c = cols[GetRandomValue(0, 5)];
        w.confetti.push_back(c);
    }
}

void worldEvent(World& w, const Game& g, const GameEvent& e, Vector3 pickedFrom) {
    const Content& c = content();
    auto addText = [&](Vector3 pos, const char* s, Color col) { addFloatText(w, pos, s, col); };
    const Station* st = (e.station >= 0 && e.station < (int)g.stations.size()) ? &g.stations[e.station] : nullptr;
    switch (e.msg) {
    case Msg::Picked: {
        FlyFx f;
        f.item = e.a;
        f.from = pickedFrom;
        f.toHand = true;
        f.dur = 0.22f;
        w.fly.push_back(f);
        // Lite jord där potatisen låg.
        for (int k = 0; k < 3; k++) {
            Puff p;
            p.pos = {pickedFrom.x + rnd(-0.12f, 0.12f), pickedFrom.y + rnd(-0.05f, 0.08f), pickedFrom.z + rnd(-0.12f, 0.12f)};
            p.life = rnd(0.7f, 1.2f);
            p.size = rnd(0.06f, 0.12f);
            p.grow = 0.25f;
            p.rise = 0.12f;
            p.spin = rnd(0, 360);
            p.c = {130, 108, 84, 255};
            p.alpha = 0.45f;
            w.puffs.push_back(p);
        }
        break;
    }
    case Msg::Deposited: {
        if (!st) break;
        const StationDef& d = c.stations[st->def];
        for (int k = 0; k < e.a && k < 8; k++) arriveAt(w, g, d.inputIdx, w.hand, e.station, 0.3f, 0.3f, k * 0.06f);
        break;
    }
    case Msg::Took: {
        if (!st) break;
        const StationDef& d = c.stations[st->def];
        for (int k = 0; k < e.a && k < 8; k++) {
            FlyFx f;
            f.item = d.outputIdx;
            if (!slotWorld(*st, L_OUT, st->out + k, w.time, f.from)) f.from = outPoint(*st);
            f.toHand = true;
            f.dur = 0.25f;
            f.arc = 0.3f;
            f.delay = k * 0.05f;
            w.fly.push_back(f);
        }
        break;
    }
    case Msg::Made: {
        if (!st) break;
        const StationDef& d = c.stations[st->def];
        w.madeNow.resize(g.stations.size(), 0);
        w.madeNow[(size_t)e.station]++;
        // Den färdiga saken går från där den gjordes till backen.
        Vector3 from;
        float dur = 0.4f, arc = 0.25f;
        if (stationIs(*st, "wash_tub")) {
            if (!slotWorld(*st, L_IN, listCount(*st, L_IN), w.time, from)) from = stationLocal(*st, {-0.12f, 0.8f, 0});
            dur = 0.45f; arc = 0.3f;
        } else if (stationIs(*st, "peeler")) {
            from = stationLocal(*st, {0, 0.9f, 0.08f}); // ur pipen
            dur = 0.3f; arc = 0.04f;
        } else if (stationIs(*st, "fry_pot")) {
            if (!slotWorld(*st, L_IN, listCount(*st, L_IN), w.time, from)) from = stationLocal(*st, {0, 0.8f, 0});
            dur = 0.5f; arc = 0.25f;
        } else if (stationIs(*st, "wash_drum")) {
            from = stationLocal(*st, {0.6f, 0.78f, 0}); // ur trummans ände, ner för rännan
            dur = 0.35f; arc = 0.03f;
        } else if (stationIs(*st, "roller_peeler")) {
            from = stationLocal(*st, {0.62f, 0.86f, 0}); // från rullarnas ände, ner för rännan
            dur = 0.35f; arc = 0.03f;
        } else if (stationIs(*st, "slicer")) {
            from = stationLocal(*st, {0.4f, 0.76f, 0}); // ur kåpan, ner för rännan
            dur = 0.3f; arc = 0.03f;
        } else if (stationIs(*st, "chip_fryer")) {
            from = stationLocal(*st, {1.12f, 1.06f, 0}); // överst på bandet ut, ner i backen
            dur = 0.35f; arc = 0.05f;
        } else {
            from = inPoint(*st);
        }
        flyInto(w, g, d.outputIdx, from, e.station, L_OUT, dur, arc);
        if (!stationIs(*st, "wash_tub")) break;
        // Ett stänk när en potatis blir ren.
        for (int k = 0; k < 4; k++) {
            Puff p;
            p.pos = stationLocal(*st, {-0.12f + rnd(-0.2f, 0.2f), 0.84f, rnd(-0.2f, 0.2f)});
            p.life = 0.45f;
            p.size = 0.03f;
            p.grow = 0.15f;
            p.rise = 0.7f;
            p.spin = rnd(0, 360);
            p.c = {220, 238, 244, 255};
            p.alpha = 0.75f;
            w.puffs.push_back(p);
        }
        break;
    }
    case Msg::Fed: {
        // Bandets ände kastar upp saken i maskinen.
        if (!st || e.belt < 0 || e.belt >= (int)g.belts.size() || e.item < 0) break;
        arriveAt(w, g, e.item, beltEnd(g.belts[(size_t)e.belt]), e.station, 0.42f, 0.32f);
        break;
    }
    case Msg::Loaded: {
        // Skopans låda: potatisen rullar ner på bandet.
        if (!st || e.belt < 0 || e.belt >= (int)g.belts.size() || e.item < 0) break;
        Vector3 from;
        if (!slotWorld(*st, L_OUT, st->out, w.time, from)) from = outPoint(*st);
        flyToBelt(w, e.item, from, e.belt, 0.0f, 0.3f, 0.12f);
        break;
    }
    case Msg::OnBelt: {
        if (e.belt < 0 || e.belt >= (int)g.belts.size() || e.item < 0) break;
        flyToBelt(w, e.item, w.hand, e.belt, e.pos, 0.3f, 0.3f, (w.onBeltNow++) * 0.05f);
        break;
    }
    case Msg::Passed: {
        // Från ett bands ände till nästa band. Ligger ändarna ihop syns ingen flygning.
        if (e.belt < 0 || e.belt >= (int)g.belts.size() || e.a < 0 || e.a >= (int)g.belts.size()) break;
        const Belt& b = g.belts[(size_t)e.belt];
        float x, z;
        beltPoint(g.belts[(size_t)e.a], e.pos, x, z);
        float dist = std::sqrt((x - b.bx) * (x - b.bx) + (z - b.bz) * (z - b.bz));
        if (dist < 0.05f) break;
        flyToBelt(w, e.item, beltEnd(b), e.a, e.pos, Clamp(dist / beltSpeed(g), 0.08f, 0.4f), 0.06f);
        break;
    }
    case Msg::Scooped: {
        if (!st) break;
        // Skopan gräver en grop vid bergets fot.
        Vector3 intake = stationLocal(*st, {0, 0.25f, 1.1f});
        Vector3 dir = Vector3Normalize({-intake.x, 0, -intake.z});
        Vector3 hit;
        if (pileRaycast(w.pile, intake, dir, 3.5f, hit)) pileDig(w.pile, hit);
        // Potatisen glider ner för rännan i lådan.
        if (e.a >= 0) flyInto(w, g, c.stations[st->def].outputIdx, stationLocal(*st, {0, 0.78f, -0.34f}), e.station, L_OUT, 0.22f, 0.02f, 0, true);
        break;
    }
    case Msg::FindTaken: {
        // Konfetti i fyndets färg, och mynten flyger till handen.
        Vector3 at = {w.findPos.x, w.findPos.y + 0.3f, w.findPos.z};
        size_t from = w.confetti.size();
        worldCelebrate(w, {at.x, 0, at.z}, 90, 0.9f);
        Color fc = findColor(e.item);
        for (size_t k = from; k < w.confetti.size(); k++) {
            w.confetti[k].pos.y = at.y + GetRandomValue(0, 80) / 100.0f;
            if (k % 2 == 0) w.confetti[k].c = fc;
        }
        char buf[48];
        if (e.a > 0) std::snprintf(buf, sizeof buf, "+%d", e.a);
        else std::snprintf(buf, sizeof buf, "%s!", c.finds[e.item].name.c_str());
        addText({at.x, at.y + 0.5f, at.z}, buf, fc);
        for (int k = 0; e.a > 0 && k < 6; k++) {
            FlyFx f;
            f.item = -1;
            f.from = {at.x + GetRandomValue(-20, 20) / 100.0f, at.y, at.z + GetRandomValue(-20, 20) / 100.0f};
            f.toHand = true;
            f.delay = k * 0.07f;
            f.dur = 0.55f;
            f.arc = 0.8f;
            w.fly.push_back(f);
        }
        break;
    }
    case Msg::Sold: {
        if (!st) break;
        if (e.belt >= 0 && e.belt < (int)g.belts.size()) {
            const Belt& b = g.belts[e.belt];
            FlyFx f;
            f.item = e.item;
            f.from = {b.bx, BELT_Y + 0.05f, b.bz};
            f.to = inPoint(*st);
            f.dur = 0.4f;
            w.fly.push_back(f);
            w.beltCoins += e.a;
            w.beltCoinStation = e.station;
            break;
        }
        Vector3 top = stationLocal(*st, {0, 1.1f, 0.3f});
        int coins = std::min(8, std::max(1, e.a / 4 + 1));
        for (int k = 0; k < coins; k++) {
            FlyFx f;
            f.item = -1;
            f.from = w.hand;
            f.to = Vector3Add(top, {rnd(-0.4f, 0.4f), 0, rnd(-0.1f, 0.1f)});
            f.dur = 0.3f;
            f.delay = k * 0.04f;
            w.fly.push_back(f);
        }
        addText(Vector3Add(top, {0, 0.5f, 0}), e.text.c_str(), {255, 225, 90, 255});
        break;
    }
    case Msg::Built:
    case Msg::Moved: {
        if (!st && e.msg == Msg::Built && e.station < 0 && e.a >= 0 && e.a < (int)g.belts.size()) {
            const Belt& b = g.belts[e.a];
            float len = beltLength(b);
            for (float t = 0.2f; t < len; t += 0.7f) {
                Puff p;
                float x, z;
                beltPoint(b, t, x, z);
                p.pos = {x + rnd(-0.3f, 0.3f), 0.12f, z + rnd(-0.3f, 0.3f)};
                p.life = 1.0f; p.size = 0.22f; p.grow = 0.4f; p.rise = 0.2f; p.spin = rnd(0, 360);
                p.c = {196, 178, 150, 255}; p.alpha = 0.5f;
                w.puffs.push_back(p);
            }
            break;
        }
        if (!st) break;
        for (int k = 0; k < 10; k++) {
            Puff p;
            float a = k * 0.628f;
            p.pos = {st->x + std::cos(a) * 0.8f, 0.15f, st->z + std::sin(a) * 0.8f};
            p.life = 1.2f;
            p.size = 0.3f;
            p.grow = 0.5f;
            p.rise = 0.25f;
            p.spin = k * 36.0f;
            p.c = {196, 178, 150, 255}; // damm från marken
            p.alpha = 0.6f;
            w.puffs.push_back(p);
        }
        break;
    }
    default:
        break;
    }
}

// ------------------------------------------------------------ träff
bool groundPoint(Ray ray, float maxDist, Vector3& out) {
    if (ray.direction.y > -0.02f) return false;
    float t = -ray.position.y / ray.direction.y;
    if (t > maxDist) return false;
    out = Vector3Add(ray.position, Vector3Scale(ray.direction, t));
    return true;
}

Target pickTarget(const Game& g, Ray ray, float maxDist, int ignoreStation) {
    const PlaceDef& p = placeOf(g);
    Target best;
    float bestDist = maxDist;
    for (size_t i = 0; i < g.stations.size(); i++) {
        if ((int)i == ignoreStation) continue;
        const Station& s = g.stations[i];
        float hx, hz;
        stationHalf(s.def, s.rot, hx, hz);
        BoundingBox b = {{s.x - hx, 0, s.z - hz}, {s.x + hx, stationHeight(s.def), s.z + hz}};
        RayCollision rc = GetRayCollisionBox(ray, b);
        if (rc.hit && rc.distance < bestDist) {
            bestDist = rc.distance;
            best = {TargetKind::Station, (int)i};
        }
    }
    // Banden: där strålen går genom bandets yta.
    if (ray.direction.y < -1e-3f) {
        float t = (BELT_Y - ray.position.y) / ray.direction.y;
        if (t > 0 && t < bestDist) {
            Vector3 q = Vector3Add(ray.position, Vector3Scale(ray.direction, t));
            int bi = beltAt(g, q.x, q.z, BELT_HALF + 0.06f);
            if (bi >= 0) {
                const Belt& b = g.belts[(size_t)bi];
                float dx = b.bx - b.ax, dz = b.bz - b.az, len = std::sqrt(dx * dx + dz * dz);
                float at = len > 1e-4f ? ((q.x - b.ax) * dx + (q.z - b.az) * dz) / len : 0.0f;
                best = {TargetKind::Belt, bi, Clamp(at, 0.0f, len)};
                bestDist = t;
            }
        }
    }
    if (g.pileLeft > 0) {
        // Berget är ungefär en kon: gå längs strålen och se om vi hamnar i den.
        float s = pileShell(g);
        float r0 = g.pileFootprint + 0.15f, h = s * p.pileHeight + 0.35f;
        for (float t = 0; t < bestDist; t += 0.05f) {
            Vector3 q = Vector3Add(ray.position, Vector3Scale(ray.direction, t));
            if (q.y < -0.05f) break;
            float y = std::max(0.0f, q.y);
            if (y > h) continue;
            float rr = std::sqrt(q.x * q.x + q.z * q.z);
            if (rr <= r0 * (1.0f - y / h)) {
                best = {TargetKind::Pile, -1};
                break;
            }
        }
    }
    return best;
}

// ------------------------------------------------------------ ritning
static void drawFrame(float cx, float cz, float hx, float hz, Color c) {
    float t = 0.06f, y = 0.02f;
    assets::drawBox({cx, y, cz - hz}, {hx * 2 + t, 0.02f, t}, c, 0, false);
    assets::drawBox({cx, y, cz + hz}, {hx * 2 + t, 0.02f, t}, c, 0, false);
    assets::drawBox({cx - hx, y, cz}, {t, 0.02f, hz * 2 + t}, c, 0, false);
    assets::drawBox({cx + hx, y, cz}, {t, 0.02f, hz * 2 + t}, c, 0, false);
}

static Vector3 flyPos(const World& w, const FlyFx& f) {
    float t = Clamp(f.t / f.dur, 0.0f, 1.0f);
    Vector3 to = f.toHand ? w.hand : f.to;
    Vector3 p = Vector3Lerp(f.from, to, t);
    p.y += std::sin(t * PI) * f.arc;
    return p;
}

static void drawCritters(const World& w);

// Ett band: raka bitar om 1 m, ben, valsar i ändarna, lister som rör sig och
// sakerna som ligger på det.
static void drawBelt(const Belt& b, float phase, bool shadow, Color tint = WHITE, bool withItems = true,
                     const std::vector<char>* hidden = nullptr) {
    float dx = b.bx - b.ax, dz = b.bz - b.az, len = std::sqrt(dx * dx + dz * dz);
    if (len < 0.01f) return;
    Matrix M = MatrixMultiply(MatrixRotateY(std::atan2(dx, dz)), MatrixTranslate(b.ax, 0, b.az));
    static const std::string SEC = "farm/belt", LEG = "farm/belt_leg", END = "farm/belt_end";
    const ModelInfo& sec = assets::env(SEC);
    const ModelInfo& leg = assets::env(LEG);
    const ModelInfo& end = assets::env(END);
    int n = (int)std::floor(len);
    for (int k = 0; k < n; k++) assets::drawModel(sec, MatrixMultiply(MatrixTranslate(0, 0, (float)k), M), tint);
    float rem = len - n;
    if (rem > 0.005f) assets::drawModel(sec, MatrixMultiply(MatrixMultiply(MatrixScale(1, 1, rem), MatrixTranslate(0, 0, (float)n)), M), tint);
    int legs = std::max(2, (int)std::ceil((len - 0.3f) / 1.6f) + 1);
    for (int k = 0; k < legs; k++) {
        float z = 0.15f + (len - 0.3f) * k / (legs - 1);
        assets::drawModel(leg, MatrixMultiply(MatrixTranslate(0, 0, z), M), tint);
    }
    assets::drawModel(end, M, tint);
    assets::drawModel(end, MatrixMultiply(MatrixMultiply(MatrixRotateY(PI), MatrixTranslate(0, 0, len)), M), tint);
    if (shadow || !withItems) return;
    // Lister på bandet, så att man ser att det går.
    for (float z = std::fmod(phase, 0.5f); z < len; z += 0.5f)
        assets::drawMesh(assets::cube, MatrixMultiply(MatrixMultiply(MatrixScale(0.4f, 0.014f, 0.03f), MatrixTranslate(0, BELT_Y + 0.007f, z)), M), {28, 28, 30, 255});
    for (size_t k = 0; k < b.items.size(); k++) {
        // Det som flyger hit just nu syns när det landat.
        if (hidden && k < hidden->size() && (*hidden)[k]) continue;
        const BeltItem& it = b.items[k];
        drawItem(it.item, MatrixMultiply(MatrixMultiply(MatrixRotateY(0.35f), MatrixTranslate(0, BELT_Y, it.pos)), M), BELT_ITEM_SCALE);
    }
}

// En ram på marken runt ett band.
static void drawBeltFrame(float ax, float az, float bx, float bz, Color c) {
    float dx = bx - ax, dz = bz - az, len = std::sqrt(dx * dx + dz * dz);
    if (len < 0.01f) return;
    float yaw = std::atan2(dx, dz) * RAD2DEG;
    float nx = dz / len, nz = -dx / len;
    float mx = (ax + bx) / 2, mz = (az + bz) / 2;
    for (int sgn = -1; sgn <= 1; sgn += 2)
        assets::drawBox({mx + nx * 0.34f * sgn, 0.03f, mz + nz * 0.34f * sgn}, {0.05f, 0.03f, len + 0.2f}, c, yaw, false);
    assets::drawBox({ax - dx / len * 0.1f, 0.03f, az - dz / len * 0.1f}, {0.73f, 0.03f, 0.05f}, c, yaw, false);
    assets::drawBox({bx + dx / len * 0.1f, 0.03f, bz + dz / len * 0.1f}, {0.73f, 0.03f, 0.05f}, c, yaw, false);
}

bool worldDigPile(World& w, Ray ray, float maxDist, Vector3& hit) {
    if (!pileRaycast(w.pile, ray.position, ray.direction, maxDist, hit)) return false;
    // Potatisen flyger från där den låg.
    Vector3 picked;
    if (pileDig(w.pile, hit, &picked)) hit = picked;
    return true;
}

void worldDraw(World& w, const Game& g, const Camera3D& cam, const WorldView& v) {
    const Content& c = content();
    const PlaceDef& p = placeOf(g);
    bool shadow = gfx::shadowPass();

    sceneryDraw(w.scenery);

    // Berget.
    if (g.pileLeft > 0) pileDraw(w.pile, pileShell(g), p.pileRadius, p.pileHeight, cam);

    // Ståndet och maskinerna, med det som ligger i dem.
    w.anim.resize(g.stations.size(), 0.0f);
    for (size_t i = 0; i < g.stations.size(); i++) {
        if ((int)i == v.hiddenStation) continue;
        const Station& s = g.stations[i];
        const StationDef& d = c.stations[s.def];
        Matrix sm = stationMatrix(s);
        assets::drawModel(stationModel(s.def), sm);
        // Det som ligger i maskinen: det som väntar, det som görs och det som är klart.
        // Saker som flyger dit syns först när de landat.
        if ((d.kind == StationKind::Machine || d.kind == StationKind::Scoop) && !shadow) {
            for (int list = 0; list < 3; list++) {
                int item = list == L_OUT ? d.outputIdx : d.inputIdx;
                if (item < 0) continue;
                int n = listCount(s, list) - arrivingC(w, (int)i, list);
                Vector3 pos;
                float yaw;
                for (int k = 0; k < n; k++)
                    if (slotLocal(s, list, k, w.time, pos, yaw))
                        drawItem(item, MatrixMultiply(MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(pos.x, pos.y, pos.z)), sm), itemScale(s, list));
            }
        }
        if (d.kind == StationKind::Scoop) {
            // Skoporna på kedjan: uppåt ovanpå balkarna med en potatis i, tomma tillbaka under.
            const Vector3 T = {0, 0.14f, 1.32f}, H = {0, 1.3f, -0.12f};
            Vector3 dir = Vector3Subtract(H, T);
            float run = Vector3Length(dir);
            dir = Vector3Scale(dir, 1.0f / run);
            Vector3 up = {0, -dir.z, dir.y}; // vinkelrätt mot balkarna, uppåt
            float pitch = std::atan2(dir.y, -dir.z); // lokal y blir "upp" vinkelrätt mot balkarna
            bool working = !s.jobs.empty() && g.pileLeft > 0;
            for (int side = 0; side < 2; side++)
                for (float u = std::fmod(w.anim[i], 0.4f); u < run; u += 0.4f) {
                    float along = side == 0 ? u : run - u;
                    Vector3 p = Vector3Add(Vector3Add(T, Vector3Scale(dir, along)), Vector3Scale(up, side == 0 ? 0.14f : -0.14f));
                    Matrix bm = MatrixMultiply(MatrixMultiply(MatrixRotateX(pitch), MatrixTranslate(p.x, p.y, p.z)), sm);
                    // En skopa: botten och en kant bak, i mörk plåt.
                    assets::drawMesh(assets::cube, MatrixMultiply(MatrixScale(0.28f, 0.025f, 0.13f), bm), {84, 88, 90, 255});
                    assets::drawMesh(assets::cube, MatrixMultiply(MatrixMultiply(MatrixScale(0.28f, 0.08f, 0.02f), MatrixTranslate(0, 0.03f, -0.065f)), bm), {96, 100, 102, 255});
                    if (side == 0 && working && !shadow && along > 0.15f && along < run - 0.2f)
                        drawItem(0, MatrixMultiply(MatrixMultiply(MatrixRotateY(u * 7.0f), MatrixTranslate(0, 0.035f, 0)), bm));
                }
        }
        if (stationIs(s, "chip_fryer")) {
            // Paddlarna som trycker skivorna genom oljan, och skivorna själva.
            float run = 1.7f, step = 0.26f;
            for (float u = std::fmod(w.anim[i], step); u < run; u += step) {
                float x = -0.88f + u;
                Matrix pm = MatrixMultiply(MatrixMultiply(MatrixScale(0.025f, 0.05f, 0.74f), MatrixTranslate(x, 0.82f, 0)), sm);
                assets::drawMesh(assets::cube, pm, {58, 58, 60, 255});
            }
            if (!shadow) {
                float T = std::max(0.1f, workTime(g, s.def));
                for (size_t j = 0; j < s.jobs.size(); j++) {
                    float prog = Clamp(1.0f - s.jobs[j] / T, 0.0f, 1.0f);
                    float x, y, z = -0.28f + (float)(j % 7) * 0.093f;
                    if (prog < 0.85f) {
                        x = -0.8f + 1.58f * (prog / 0.85f) + (float)(j / 7) * 0.05f;
                        y = FRYER_OIL_Y_W - 0.006f + std::sin(w.time * 6.0f + j) * 0.003f;
                    } else {
                        float q = (prog - 0.85f) / 0.15f;
                        x = 0.8f + 0.32f * q;
                        y = FRYER_OIL_Y_W - 0.02f + 0.25f * q;
                        z *= 0.6f;
                    }
                    Matrix im = MatrixMultiply(MatrixRotateY(j * 1.9f), MatrixTranslate(x, y, z));
                    drawItem(d.inputIdx, MatrixMultiply(im, sm));
                }
            }
        }
        if (stationIs(s, "roller_peeler")) {
            // Sex rullar som snurrar, och potatisen som rullar längs dem medan den skalas.
            static const std::string ROLLER = "farm/peel_roller";
            const ModelInfo& rm = assets::env(ROLLER);
            for (int k = 0; k < 6; k++) {
                Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateX(w.anim[i] + k * 0.7f), MatrixTranslate(0, 0.74f, -0.25f + k * 0.1f)), sm);
                assets::drawModel(rm, m);
            }
            if (!shadow) {
                float T = std::max(0.1f, workTime(g, s.def));
                for (size_t j = 0; j < s.jobs.size(); j++) {
                    float prog = Clamp(1.0f - s.jobs[j] / T, 0.0f, 1.0f);
                    float x = -0.55f + 1.1f * prog, z = -0.2f + (float)(j % 5) * 0.1f;
                    int item = prog > 0.65f ? d.outputIdx : d.inputIdx;
                    Matrix im = MatrixMultiply(MatrixMultiply(MatrixRotateX(prog * 24.0f + j), MatrixRotateY(j * 1.3f)),
                                               MatrixTranslate(x, 0.775f, z));
                    drawItem(item, MatrixMultiply(im, sm));
                }
            }
        }
        if (stationIs(s, "wash_drum")) {
            Matrix dm = MatrixMultiply(MatrixMultiply(MatrixRotateX(w.anim[i]), MatrixTranslate(0, 0.92f, 0)), sm);
            static const std::string BARREL = "farm/drum_barrel";
            assets::drawModel(assets::env(BARREL), dm);
        }
        // Borsten i baljan och veven på skalaren rör sig när man jobbar.
        if (stationIs(s, "wash_tub")) {
            float a = w.anim[i];
            bool busy = g.workStation == (int)i && g.workHold > 0;
            Vector3 bp = busy ? Vector3{-0.12f + std::cos(a) * 0.16f, 0.81f, std::sin(a) * 0.16f} : Vector3{0.2f, 0.905f, -0.18f};
            float byaw = busy ? -a : 0.9f;
            Matrix bm = MatrixMultiply(MatrixRotateY(byaw), MatrixMultiply(MatrixTranslate(bp.x, bp.y, bp.z), sm));
            assets::drawMesh(assets::cube, MatrixMultiply(MatrixScale(0.2f, 0.035f, 0.07f), bm), {150, 104, 60, 255});
            assets::drawMesh(assets::cube, MatrixMultiply(MatrixMultiply(MatrixScale(0.18f, 0.025f, 0.055f), MatrixTranslate(0, -0.028f, 0)), bm), {230, 214, 170, 255});
        }
        if (stationIs(s, "peeler")) {
            float a = w.anim[i];
            Vector3 axle = {0.27f, 0.99f, -0.1f};
            Vector3 end = {0.285f, axle.y + std::sin(a) * 0.15f, axle.z + std::cos(a) * 0.15f};
            Vector3 mid = Vector3Scale(Vector3Add(axle, end), 0.5f);
            Matrix arm = MatrixMultiply(MatrixMultiply(MatrixScale(0.025f, 0.17f, 0.035f), MatrixRotateX(-a + PI / 2)), MatrixMultiply(MatrixTranslate(mid.x, mid.y, mid.z), sm));
            assets::drawMesh(assets::cube, arm, {40, 40, 42, 255});
            Matrix grip = MatrixMultiply(MatrixMultiply(MatrixScale(0.04f, 0.11f, 0.04f), MatrixRotateZ(PI / 2)), MatrixMultiply(MatrixTranslate(end.x + 0.06f, end.y, end.z), sm));
            assets::drawMesh(assets::cylinder, grip, {150, 104, 60, 255});
        }
        if (d.kind == StationKind::Stand) {
            int k = 0;
            for (const Vector3& q : standDisplay())
                drawItem(0, MatrixMultiply(MatrixMultiply(MatrixRotateY(k++ * 2.1f), MatrixTranslate(q.x, q.y, q.z)), sm), 0.9f);
        }
        if (d.kind == StationKind::Stand && !shadow) {
            // Ett mynt som snurrar ovanför ståndet: här säljer man.
            float bob = std::sin(w.time * 2 + i) * 0.06f;
            Vector3 cp = stationLocal(s, {-0.55f, 3.25f + bob, 0.15f});
            Matrix coin = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(0.34f, 0.06f, 0.34f), MatrixRotateX(PI / 2)), MatrixRotateY(w.time * 1.8f)),
                                         MatrixTranslate(cp.x, cp.y, cp.z));
            assets::drawMesh(assets::cylinder, coin, {240, 190, 60, 255});
            Matrix inner = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(0.22f, 0.07f, 0.22f), MatrixRotateX(PI / 2)), MatrixRotateY(w.time * 1.8f)),
                                          MatrixTranslate(cp.x, cp.y, cp.z));
            assets::drawMesh(assets::cylinder, inner, {255, 214, 100, 255});
        }
        if (v.highlight.kind == TargetKind::Station && v.highlight.index == (int)i) {
            float hx, hz;
            stationHalf(s.def, s.rot, hx, hz);
            float pulse = 0.5f + 0.5f * std::sin(w.time * 6);
            Color fc = v.highlightInReach ? Color{255, (unsigned char)(200 + 40 * pulse), 70, 255} : Color{220, 220, 220, 160};
            drawFrame(s.x, s.z, hx + 0.12f, hz + 0.12f, fc);
        }
    }

    // Banden.
    w.beltPhase.resize(g.belts.size(), 0.0f);
    w.beltHide.resize(g.belts.size());
    for (size_t i = 0; i < g.belts.size(); i++) drawBelt(g.belts[i], w.beltPhase[i], shadow, WHITE, true, &w.beltHide[i]);

    // Den konstiga potatisen: större än de andra, i sin färg, och den gungar lite.
    if (w.findDef >= 0 && g.pileLeft > 0) {
        const std::string& id = c.finds[w.findDef].id;
        Color tint = findColor(w.findDef);
        float pop = std::min(1.0f, w.findAge / 0.6f);
        float sc = 3.2f * (pop < 1 ? 0.3f + 0.7f * pop + 0.25f * std::sin(pop * PI) : 1.0f);
        float bob = 0.04f * std::sin(w.time * 2.6f);
        Vector3 p = {w.findPos.x, w.findPos.y - 0.02f + bob, w.findPos.z};
        Matrix base = MatrixMultiply(MatrixMultiply(MatrixRotateZ(0.25f), MatrixRotateY(w.time * 0.7f)), MatrixTranslate(p.x, p.y, p.z));
        // Hela skalet i sin färg, med ljus och skugga som allt annat.
        const ModelInfo& pm = itemModel(0);
        auto drawShell = [&](Matrix m) {
            if (pm.ok && pm.model.meshCount > 0) assets::drawMesh(pm.model.meshes[0], m, tint);
            else assets::drawModel(pm, m, tint);
        };
        drawShell(MatrixMultiply(MatrixScale(sc, sc, sc), base));
        if (id == "twin")
            drawShell(MatrixMultiply(MatrixScale(sc * 0.85f, sc * 0.85f, sc * 0.85f),
                                     MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixRotateZ(-0.5f), MatrixTranslate(0.16f, 0.04f, 0.03f)), MatrixRotateY(w.time * 0.7f)),
                                                    MatrixTranslate(p.x, p.y, p.z))));
        if (!shadow) {
            if (id == "rocket") {
                // Tre små fenor bak.
                for (int k = 0; k < 3; k++) {
                    Matrix fin = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(0.018f, 0.09f, 0.08f), MatrixTranslate(0, 0.05f, -0.11f)),
                                                               MatrixRotateZ(k * 2.094f)), MatrixRotateY(w.time * 0.7f));
                    assets::drawMesh(assets::cube, MatrixMultiply(fin, MatrixTranslate(p.x, p.y + 0.09f, p.z)), {230, 70, 60, 255});
                }
            }
        }
    }

    // Resten kastar ingen skugga värd att rita.
    if (shadow) return;

    if (v.highlight.kind == TargetKind::Belt && v.highlight.index >= 0 && v.highlight.index < (int)g.belts.size()) {
        const Belt& b = g.belts[(size_t)v.highlight.index];
        float pulse = 0.5f + 0.5f * std::sin(w.time * 6);
        Color fc = v.highlightInReach ? Color{255, (unsigned char)(200 + 40 * pulse), 70, 255} : Color{220, 220, 220, 160};
        drawBeltFrame(b.ax, b.az, b.bx, b.bz, fc);
    }
    if (v.beltHighlight >= 0 && v.beltHighlight < (int)g.belts.size()) {
        const Belt& b = g.belts[v.beltHighlight];
        float pulse = 0.5f + 0.5f * std::sin(w.time * 6);
        drawBeltFrame(b.ax, b.az, b.bx, b.bz, {255, (unsigned char)(110 + 60 * pulse), 80, 255});
    }

    // Saker som flyger mellan högen, handen och stationerna.
    for (auto& f : w.fly) {
        if (f.delay > 0) continue;
        Vector3 pos = flyPos(w, f);
        float spin = f.t * 9.0f;
        if (f.item < 0) {
            drawCoin(MatrixMultiply(MatrixRotateZ(spin), MatrixTranslate(pos.x, pos.y, pos.z)));
            continue;
        }
        // Positionen är sakens mitt; modellen har foten i origo.
        float sc = f.toHand ? 1.0f : f.scale;
        Matrix m = MatrixMultiply(MatrixMultiply(MatrixTranslate(0, -ITEM_MID * sc, 0), MatrixRotateY(spin)), MatrixTranslate(pos.x, pos.y, pos.z));
        drawItem(f.item, m, sc);
    }

    for (auto& cf : w.confetti) {
        Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(0.08f, 0.01f, 0.05f), MatrixRotateXYZ({cf.spin, cf.spin * 0.7f, 0})),
                                  MatrixTranslate(cf.pos.x, cf.pos.y, cf.pos.z));
        assets::drawMesh(assets::cube, m, cf.c, false);
    }

    drawCritters(w);

    // Genomskinligt sist: spöket i byggläget och rök.
    if (v.belt.active) {
        Color fc = v.belt.ok ? Color{110, 240, 120, 255} : Color{250, 90, 80, 255};
        Color tint = v.belt.ok ? Color{170, 255, 170, 150} : Color{255, 140, 130, 150};
        if (v.belt.started) {
            Belt gb;
            gb.ax = v.belt.ax; gb.az = v.belt.az; gb.bx = v.belt.bx; gb.bz = v.belt.bz;
            drawBelt(gb, w.time * BELT_SPEED, false, tint, false);
            drawBeltFrame(gb.ax, gb.az, gb.bx, gb.bz, fc);
        }
        float mx = v.belt.started ? v.belt.bx : v.belt.ax, mz = v.belt.started ? v.belt.bz : v.belt.az;
        assets::drawMesh(assets::cylinder, MatrixMultiply(MatrixScale(0.22f, 0.03f, 0.22f), MatrixTranslate(mx, 0.02f, mz)), fc, false);
        assets::drawMesh(assets::cylinder, MatrixMultiply(MatrixScale(0.04f, 0.9f, 0.04f), MatrixTranslate(mx, 0.02f, mz)), fc, false);
    }
    if (v.ghost.active) {
        const StationDef& d = c.stations[v.ghost.def];
        Station gs;
        gs.def = v.ghost.def;
        gs.x = v.ghost.x;
        gs.z = v.ghost.z;
        gs.rot = v.ghost.rot;
        float hx, hz;
        stationHalf(gs.def, gs.rot, hx, hz);
        Color fc = v.ghost.ok ? Color{110, 240, 120, 255} : Color{250, 90, 80, 255};
        drawFrame(gs.x, gs.z, hx + 0.05f, hz + 0.05f, fc);
        Color tint = v.ghost.ok ? Color{170, 255, 170, 150} : Color{255, 140, 130, 150};
        assets::drawModel(stationModel(gs.def), stationMatrix(gs), tint);
        // En pil som visar framsidan (skopan vänder sig själv mot berget).
        Vector3 a = stationLocal(gs, {0, 0.03f, d.sizeZ * 0.5f + 0.3f});
        if (d.kind != StationKind::Scoop) assets::drawMesh(assets::arrow, MatrixMultiply(MatrixMultiply(MatrixScale(0.3f, 1.0f, 0.3f), MatrixRotateY(gs.rot * PI / 2)), MatrixTranslate(a.x, a.y, a.z)),
                         fc, false);
    }
    // Rök och damm: mjuka prickar som vänder sig mot kameran.
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    Texture2D soft = gfx::softTexture();
    Rectangle src = {0, 0, (float)soft.width, (float)soft.height};
    for (auto& pf : w.puffs) {
        float k = pf.age / pf.life;
        float a = pf.alpha * smooth(0.0f, 0.12f, k) * (1.0f - smooth(0.45f, 1.0f, k));
        Color col = pf.c;
        col.a = (unsigned char)(255 * a);
        float sz = pf.size * 2.0f;
        DrawBillboardPro(cam, soft, src, pf.pos, {0, 1, 0}, {sz, sz}, {sz / 2, sz / 2}, pf.spin, col);
    }
    // Glöd, en ljuspelare och gnistor runt den konstiga potatisen, så att den syns på håll.
    if (w.findDef >= 0 && g.pileLeft > 0) {
        rlDrawRenderBatchActive();
        BeginBlendMode(BLEND_ADDITIVE);
        Color fc = findColor(w.findDef);
        float fade = std::min(1.0f, w.findAge / 0.8f) * std::min(1.0f, std::max(0.0f, g.find.life) / 6.0f);
        float pulse = 0.75f + 0.25f * std::sin(w.time * 4.0f);
        auto withA = [](Color c, float a) { c.a = (unsigned char)std::clamp(255.0f * a, 0.0f, 255.0f); return c; };
        Vector3 at = {w.findPos.x, w.findPos.y + 0.1f, w.findPos.z};
        float glow = 1.9f * pulse;
        DrawBillboardPro(cam, soft, src, at, {0, 1, 0}, {glow, glow}, {glow / 2, glow / 2}, 0, withA(fc, 0.7f * fade));
        // En blank fläck mot solen, så att skalet ser glansigt ut.
        Vector3 sun = Vector3Normalize({-0.55f, 0.62f, 0.56f});
        Vector3 toCam = Vector3Normalize(Vector3Subtract(cam.position, at));
        Vector3 half = Vector3Normalize(Vector3Add(sun, toCam));
        Vector3 gloss = Vector3Add({at.x, at.y + 0.02f, at.z}, Vector3Scale(half, 0.1f));
        DrawBillboardPro(cam, soft, src, gloss, {0, 1, 0}, {0.16f, 0.12f}, {0.08f, 0.06f}, 0, withA({255, 255, 240, 255}, 0.85f * fade));
        // Pelaren: en smal, hög och mjuk strimma som alltid står upprätt.
        float beamH = 9.0f;
        Vector3 bottom = {at.x, at.y - 0.2f, at.z};
        DrawBillboardPro(cam, soft, {0, (float)soft.height * 0.5f, (float)soft.width, (float)soft.height * 0.5f}, bottom, {0, 1, 0}, {1.1f, beamH},
                         {0.55f, 0}, 0, withA(fc, 0.45f * fade * pulse));
        DrawBillboardPro(cam, soft, {0, (float)soft.height * 0.5f, (float)soft.width, (float)soft.height * 0.5f}, bottom, {0, 1, 0}, {0.3f, beamH * 0.85f},
                         {0.15f, 0}, 0, withA({255, 255, 240, 255}, 0.4f * fade));
        // Gnistor: små ljusa prickar som blinkar och stiger.
        for (int k = 0; k < 10; k++) {
            float ph = w.time * 0.6f + k * 0.37f;
            float life = ph - std::floor(ph);
            float ang = k * 2.39996f + std::floor(ph) * 1.3f;
            float rad = 0.25f + 0.3f * ((k * 37) % 10) / 10.0f;
            Vector3 sp = {at.x + std::cos(ang) * rad, at.y + life * 1.1f, at.z + std::sin(ang) * rad};
            float tw = std::sin(life * PI);
            // En stjärna: två smala strimmor i kors och en prick i mitten.
            float sz = 0.32f * tw;
            Color sc4 = withA({255, 250, 220, 255}, 0.9f * tw * fade);
            DrawBillboardPro(cam, soft, src, sp, {0, 1, 0}, {sz, sz * 0.18f}, {sz / 2, sz * 0.09f}, 0, sc4);
            DrawBillboardPro(cam, soft, src, sp, {0, 1, 0}, {sz * 0.18f, sz}, {sz * 0.09f, sz / 2}, 0, sc4);
            DrawBillboardPro(cam, soft, src, sp, {0, 1, 0}, {sz * 0.35f, sz * 0.35f}, {sz * 0.175f, sz * 0.175f}, 0, sc4);
        }
        rlDrawRenderBatchActive();
        EndBlendMode();
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

// Fjärilar och fåglar ritas med ljus, så att de får skugga och dis.
static void drawCritters(const World& w) {
    for (const auto& c : w.butterflies) {
        float yaw = std::atan2(c.vel.x, c.vel.z);
        float flap = std::sin(c.phase * 22.0f) * 1.1f;
        Matrix at = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(c.pos.x, c.pos.y, c.pos.z));
        assets::drawMesh(assets::cube, MatrixMultiply(MatrixScale(0.012f, 0.012f, 0.06f), at), {60, 50, 45, 255});
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            Matrix wing = MatrixMultiply(MatrixMultiply(MatrixScale(0.07f, 0.004f, 0.06f), MatrixTranslate(sgn * 0.037f, 0, 0)),
                                         MatrixRotateZ(sgn * flap));
            assets::drawMesh(assets::cube, MatrixMultiply(wing, at), c.c);
        }
    }
    for (const auto& c : w.birds) {
        float yaw = std::atan2(c.vel.x, c.vel.z);
        float flap = 0.25f + std::sin(w.time * 7.0f + c.retarget) * 0.4f;
        Matrix at = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(c.pos.x, c.pos.y, c.pos.z));
        assets::drawMesh(assets::cube, MatrixMultiply(MatrixScale(0.08f, 0.08f, 0.35f), at), {52, 50, 54, 255});
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            Matrix wing = MatrixMultiply(MatrixMultiply(MatrixScale(0.6f, 0.03f, 0.16f), MatrixTranslate(sgn * 0.3f, 0, 0)),
                                         MatrixRotateZ(sgn * flap));
            assets::drawMesh(assets::cube, MatrixMultiply(wing, at), {52, 50, 54, 255});
        }
    }
}

// glClear finns i alla OpenGL-bibliotek vi länkar mot (libGL, opengl32, WebGL).
extern "C" void glClear(unsigned int mask);

// En hög av det man bär i en behållare. Lagren börjar på en falsk botten
// (base) som är mörk som skugga, så att behållaren ser full ut när den är full
// och de nedersta potatisarna inte behöver ritas.
struct HeldHeap {
    float base, lh;      // botten och höjden per lager
    float rx, rz;        // halva storleken på ytan
    int per;             // saker per lager
    bool round;
    float scale;
    float cz = 0;        // ytans mitt längs z
};

static void drawHeldHeap(const Game& g, Matrix at, const HeldHeap& h) {
    int n = (int)g.carried.size();
    // Botten: en låg kupol i potatisens skuggfärg.
    Matrix bedM = h.round ? MatrixMultiply(MatrixScale(h.rx * 1.9f, h.lh * 1.2f, h.rz * 1.9f), MatrixTranslate(0, h.base - 0.02f, h.cz))
                          : MatrixMultiply(MatrixScale(h.rx * 2.0f, 0.02f, h.rz * 2.0f), MatrixTranslate(0, h.base - 0.04f, h.cz));
    assets::drawMesh(h.round ? assets::sphere : assets::cube, MatrixMultiply(bedM, at), {84, 62, 40, 255});
    for (int i = 0; i < n; i++) {
        int L = i / h.per, j = i % h.per;
        float hs = std::sin(i * 12.9898f) * 43758.5453f, rnd = hs - std::floor(hs);
        float shrink = 1.0f - 0.2f * L;
        float x, z;
        if (h.round) {
            // Solrosmönster: jämnt fördelat i en cirkel, vridet per lager.
            float rr = std::sqrt((j + 0.5f) / h.per) * 0.8f * shrink, a = j * 2.39996f + L * 1.1f;
            x = std::cos(a) * rr * h.rx;
            z = std::sin(a) * rr * h.rz;
        } else {
            int cols = 3, rows = (h.per + cols - 1) / cols;
            x = (((j % cols) + 0.5f) / cols - 0.5f) * 1.8f * h.rx * shrink + (L % 2) * 0.04f;
            z = (((j / cols) + 0.5f) / rows - 0.5f) * 1.8f * h.rz * shrink + (L % 2) * 0.04f;
        }
        x += (rnd - 0.5f) * 0.03f;
        float y = h.base + L * h.lh + rnd * 0.01f;
        Matrix local = MatrixMultiply(MatrixRotateXYZ({rnd * 2.0f, 0.5f + i * 1.3f, rnd * 4.0f}), MatrixTranslate(x, y, z + h.cz));
        drawItem(g.carried[i], MatrixMultiply(local, at), h.scale);
    }
}

void worldDrawHeld(World& w, const Game& g, const Camera3D& cam, float bob) {
    // Det man bär ritas ovanpå allt annat, så att det inte försvinner in i högen.
    rlDrawRenderBatchActive();
    glClear(0x00000100); // GL_DEPTH_BUFFER_BIT
    Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 r = Vector3Normalize(Vector3CrossProduct(f, {0, 1, 0}));
    Vector3 u = Vector3CrossProduct(r, f);
    // Lokala axlar: x = höger, y = upp, z = mot kameran.
    Matrix basis = MatrixIdentity();
    basis.m0 = r.x; basis.m1 = r.y; basis.m2 = r.z;
    basis.m4 = u.x; basis.m5 = u.y; basis.m6 = u.z;
    basis.m8 = -f.x; basis.m9 = -f.y; basis.m10 = -f.z;
    auto toWorld = [&](Vector3 p) {
        return Vector3Add(cam.position, Vector3Add(Vector3Scale(r, p.x), Vector3Add(Vector3Scale(u, p.y), Vector3Scale(f, -p.z))));
    };
    auto place = [&](Matrix local) { return MatrixMultiply(MatrixMultiply(local, basis), MatrixTranslate(cam.position.x, cam.position.y, cam.position.z)); };
    int n = (int)g.carried.size();
    // Med tomma händer syns ingen behållare; den tas fram vid första plocket.
    if (n == 0) {
        w.hand = toWorld({0.23f, -0.27f + bob, -0.5f});
        return;
    }
    // Vad man bär i beror på hur mycket man kan bära: hink, säck, skottkärra.
    if (g.capacity >= 20) {
        // Skottkärran: flaket mitt framför, hjulet bort från kameran och
        // handtagen in under skärmens nederkant. Den lutar lite framåt.
        float sway = bob * 2.0f;
        Matrix local = MatrixMultiply(MatrixMultiply(MatrixRotateX(0.12f), MatrixRotateZ(sway)), MatrixTranslate(0.02f, -1.34f + bob, -1.85f));
        Matrix at = place(local);
        assets::drawModel(assets::env("farm/wheelbarrow"), at);
        HeldHeap h{0.48f, 0.09f, 0.25f, 0.3f, 12, false, 1.9f, -0.07f};
        drawHeldHeap(g, at, h);
        w.hand = toWorld({0.02f, -0.75f, -1.9f});
        return;
    }
    if (g.capacity >= 10) {
        // Säcken: hålls i högra handen och lutar mot kameran så att man ser i den.
        Matrix local = MatrixMultiply(MatrixMultiply(MatrixRotateX(0.42f), MatrixRotateY(-0.3f)), MatrixTranslate(0.44f, -0.8f + bob, -1.08f));
        Matrix at = place(local);
        assets::drawModel(assets::env("farm/sack"), at);
        HeldHeap h{0.3f, 0.06f, 0.15f, 0.15f, 5, true, 1.3f};
        drawHeldHeap(g, at, h);
        w.hand = toWorld({0.44f, -0.45f, -1.0f});
        return;
    }
    if (g.capacity >= 5) {
        // Hinken: hänger i bygeln och lutar lite mot kameran.
        Matrix local = MatrixMultiply(MatrixMultiply(MatrixRotateX(0.3f), MatrixRotateY(-0.2f)), MatrixTranslate(0.33f, -0.56f + bob, -0.9f));
        Matrix at = place(local);
        assets::drawModel(assets::env("farm/bucket"), at);
        HeldHeap h{0.17f, 0.055f, 0.11f, 0.11f, 4, true, 1.15f};
        drawHeldHeap(g, at, h);
        w.hand = toWorld({0.33f, -0.34f, -0.88f});
        return;
    }
    // Bara händerna: en potatis i taget.
    Vector3 base = toWorld({0.23f, -0.27f + bob, -0.5f});
    w.hand = base;
    for (int i = 0; i < n; i++) {
        float yaw = 0.5f + i * 1.3f;
        Matrix local = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(0, i * 0.038f, 0));
        Matrix world = MatrixMultiply(MatrixMultiply(local, basis), MatrixTranslate(base.x, base.y, base.z));
        drawItem(g.carried[i], world, 0.85f);
    }
}

void worldDrawLabels(World& w, const Game& g, const Camera3D& cam, int sw, int sh) {
    const Content& c = content();
    Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    auto visible = [&](Vector3 p, float maxDist) {
        Vector3 d = Vector3Subtract(p, cam.position);
        float dist = Vector3Length(d);
        return dist < maxDist && Vector3DotProduct(d, fwd) > 0.2f * dist;
    };
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        const StationDef& d = c.stations[s.def];
        if (d.kind == StationKind::Stand) continue;
        bool scoop = d.kind == StationKind::Scoop;
        bool far = scoop && g.pileLeft > 0 && !scoopReaches(g, (int)i);
        int waiting = s.in + (int)s.jobs.size();
        if (waiting == 0 && s.out == 0 && !far) continue;
        Vector3 top = {s.x, stationHeight(s.def) + 0.35f, s.z};
        if (!visible(top, 14.0f)) continue;
        Vector2 sp = GetWorldToScreen(top, cam);
        if (sp.x < -100 || sp.x > sw + 100 || sp.y < -50 || sp.y > sh + 50) continue;
        float dist = Vector3Distance(top, cam.position);
        float scale = Clamp(5.0f / dist, 0.55f, 1.15f);
        bool full = s.out >= d.outCap;
        float y = sp.y - 34 * scale;
        // Hur långt den har kommit med det den gör nu.
        if (!s.jobs.empty()) {
            float total = std::max(0.01f, workTime(g, s.def));
            float left = s.jobs[0];
            for (float j : s.jobs) left = std::min(left, j);
            float t = Clamp(1.0f - left / total, 0.0f, 1.0f);
            float bw = 90 * scale, bh = 9 * scale;
            Rectangle r = {sp.x - bw / 2, y, bw, bh};
            DrawRectangleRec(r, {20, 20, 24, 170});
            DrawRectangleRec({r.x + 1, r.y + 1, (r.width - 2) * t, r.height - 2}, full ? Color{200, 80, 60, 255} : Color{255, 170, 60, 255});
        }
        char buf[64];
        if (far) std::snprintf(buf, sizeof buf, "Can't reach the mountain");
        else if (full) std::snprintf(buf, sizeof buf, "Full! %d/%d", s.out, d.outCap);
        else if (scoop) std::snprintf(buf, sizeof buf, "Out %d", s.out);
        else std::snprintf(buf, sizeof buf, "In %d   Out %d", waiting, s.out);
        full = full || far;
        float fs = 20 * scale;
        Vector2 m = assets::measure(assets::bold, buf, fs);
        float ty = y + 13 * scale;
        DrawRectangleRounded({sp.x - m.x / 2 - 6, ty - 1, m.x + 12, fs + 2}, 0.4f, 6, {20, 20, 24, 150});
        assets::text(assets::bold, buf, sp.x - m.x / 2, ty, fs, full ? Color{255, 120, 100, 255} : Color{240, 236, 228, 255});
    }
    for (auto& t : w.texts) {
        if (!visible(t.pos, 30.0f)) continue;
        Vector2 sp = GetWorldToScreen(t.pos, cam);
        float a = 1.0f - Clamp((t.age - 1.0f) / 0.6f, 0.0f, 1.0f);
        Color col = t.c;
        col.a = (unsigned char)(255 * a);
        Color sh2 = {0, 0, 0, (unsigned char)(160 * a)};
        float fs = 34;
        Vector2 m = assets::measure(assets::bold, t.text, fs);
        assets::text(assets::bold, t.text, sp.x - m.x / 2 + 2, sp.y + 2, fs, sh2);
        assets::text(assets::bold, t.text, sp.x - m.x / 2, sp.y, fs, col);
    }
}
