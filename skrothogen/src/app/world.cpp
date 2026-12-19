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

static Color hexColor(uint32_t h) {
    return {(unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h};
}
static Color mix(Color a, Color b, float t) {
    t = Clamp(t, 0.0f, 1.0f);
    return {(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
            (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t)};
}
static float smooth(float e0, float e1, float x) {
    float t = Clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
static float stationHeight(int def) {
    const ModelInfo& mi = assets::model(content().stations[def].model);
    return mi.ok ? mi.size.y : 1.2f;
}
static Matrix stationMatrix(const Station& s) {
    return MatrixMultiply(MatrixRotateY(s.rot * 90.0f * DEG2RAD), MatrixTranslate(s.x, 0, s.z));
}
static Vector3 stationLocal(const Station& s, Vector3 local) { return Vector3Transform(local, stationMatrix(s)); }

// Hyllan framför ugnen där tackorna hamnar.
static Vector3 trayPos(const Station& s, int i) {
    float hz = content().stations[s.def].sizeZ * 0.5f;
    int col = i % 3, row = i / 3;
    return stationLocal(s, {-0.2f + col * 0.2f, 0.62f + row * 0.055f, hz + 0.22f});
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
    float c = w.shownClean;
    // Smogen lättar snabbt i början och himlen blir blå långt innan högen är borta.
    float air = smooth(0.0f, 0.75f, c);
    gfx::Frame f;
    f.sunDir = Vector3Normalize({-0.55f, 0.62f, 0.56f});
    f.sunColor = lerp3({2.1f, 1.75f, 1.3f}, {3.3f, 3.0f, 2.6f}, air);
    f.skyColor = lerp3({0.36f, 0.33f, 0.29f}, {0.34f, 0.44f, 0.62f}, air);
    f.groundColor = lerp3({0.16f, 0.14f, 0.11f}, {0.16f, 0.17f, 0.1f}, c);
    f.horizonColor = lerp3({0.5f, 0.42f, 0.31f}, {0.56f, 0.72f, 0.88f}, air);
    f.zenithColor = lerp3({0.2f, 0.24f, 0.3f}, {0.12f, 0.32f, 0.78f}, air);
    f.fogDensity = 0.0045f + 0.0075f * (1.0f - air);
    f.exposure = 1.0f;
    f.saturation = 0.92f + 0.13f * air;
    f.time = w.time;
    f.clean = c;
    f.lush = 0.2f + 0.8f * smooth(0.0f, 0.9f, c);
    f.pileRadius = g.pile.empty() ? 0.0f : p.pileRadius * std::max(0.0f, g.pile.back().shell) + 0.3f;
    f.yardHalf = p.yardHalf;
    f.wind = 1.0f;
    f.cloudCover = 0.75f - 0.35f * air;
    f.smog = 1.0f - air;
    return f;
}

Color skyColor(const World& w) { return mix({150, 132, 110, 255}, {150, 196, 236, 255}, w.shownClean); }

// ------------------------------------------------------------ liv
static float rnd(float a, float b) { return a + (b - a) * GetRandomValue(0, 10000) / 10000.0f; }

// En plats där det är grönt: ängen utanför eller den del av gården som grönskat.
static Vector3 greenSpot(const World& w, Vector3 near, float radius) {
    for (int tries = 0; tries < 12; tries++) {
        float a = rnd(0, 2 * PI), d = rnd(0.5f, radius);
        float x = near.x + std::cos(a) * d, z = near.z + std::sin(a) * d;
        float r = std::sqrt(x * x + z * z);
        if (r > 34.0f) continue;
        bool yard = std::max(std::fabs(x), std::fabs(z)) < w.half;
        if (yard && gfx::greenThreshold(x, z, w.half) > w.shownClean - 0.02f) continue;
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
    int want = (int)std::lround(16 * smooth(0.2f, 0.85f, w.shownClean));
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
    int wantBirds = (int)std::lround(7 * smooth(0.35f, 0.8f, w.shownClean));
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
void worldUpdate(World& w, const Game& g, float dt) {
    w.time += dt;
    float target = cleanFraction(g);
    w.shownClean += (target - w.shownClean) * std::min(1.0f, dt * 1.5f);

    sceneryUpdate(w.scenery, g, w.shownClean);

    for (auto& f : w.fly) {
        if (f.delay > 0) f.delay -= dt;
        else f.t += dt;
    }
    w.fly.erase(std::remove_if(w.fly.begin(), w.fly.end(), [](const FlyFx& f) { return f.t >= f.dur; }), w.fly.end());

    // Rök från ugnar som smälter.
    w.puffTimer.resize(g.stations.size(), 0.0f);
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        if (s.jobs.empty() || (int)s.output.size() >= OUTPUT_CAP) continue;
        w.puffTimer[i] -= dt;
        if (w.puffTimer[i] <= 0) {
            w.puffTimer[i] = 0.22f + GetRandomValue(0, 10) / 100.0f;
            Puff p;
            p.pos = stationLocal(s, {0.25f, stationHeight(s.def) + 0.05f, -0.2f});
            p.life = 3.2f;
            p.size = 0.16f;
            p.grow = 0.32f;
            p.rise = 0.6f;
            p.spin = (float)GetRandomValue(0, 360);
            // Smogig rök i början, ljusare när luften blivit ren.
            unsigned char gv = (unsigned char)(130 + 70 * w.shownClean);
            p.c = {gv, (unsigned char)(gv - 4), (unsigned char)(gv - 10), 255};
            p.alpha = 0.5f;
            w.puffs.push_back(p);
        }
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

    for (auto& t : w.texts) {
        t.age += dt;
        t.pos.y += 0.6f * dt;
    }
    w.texts.erase(std::remove_if(w.texts.begin(), w.texts.end(), [](const FloatText& t) { return t.age > 1.6f; }), w.texts.end());
}

void worldCelebrate(World& w, Vector3 around) {
    static const Color cols[] = {{250, 90, 90, 255}, {250, 210, 60, 255}, {90, 200, 120, 255},
                                 {90, 160, 250, 255}, {230, 120, 230, 255}, {250, 250, 250, 255}};
    for (int i = 0; i < 260; i++) {
        Confetti c;
        float a = GetRandomValue(0, 6283) / 1000.0f, d = GetRandomValue(0, 600) / 100.0f;
        c.pos = {around.x + std::cos(a) * d, 3.0f + GetRandomValue(0, 300) / 100.0f, around.z + std::sin(a) * d};
        c.vel = {GetRandomValue(-50, 50) / 100.0f, GetRandomValue(0, 150) / 100.0f, GetRandomValue(-50, 50) / 100.0f};
        c.spin = GetRandomValue(0, 628) / 100.0f;
        c.c = cols[GetRandomValue(0, 5)];
        w.confetti.push_back(c);
    }
}

void worldEvent(World& w, const Game& g, const GameEvent& e, Vector3 pickedFrom) {
    const Content& c = content();
    auto addText = [&](Vector3 pos, const char* s, Color col) {
        FloatText t;
        t.pos = pos;
        std::snprintf(t.text, sizeof t.text, "%s", s);
        t.c = col;
        w.texts.push_back(t);
    };
    switch (e.msg) {
    case Msg::Picked: {
        FlyFx f;
        f.type = e.a;
        f.from = pickedFrom;
        f.toHand = true;
        f.dur = 0.22f;
        w.fly.push_back(f);
        // Lite damm där biten satt.
        for (int k = 0; k < 4; k++) {
            Puff p;
            p.pos = {pickedFrom.x + rnd(-0.25f, 0.25f), pickedFrom.y + rnd(-0.1f, 0.15f), pickedFrom.z + rnd(-0.25f, 0.25f)};
            p.life = rnd(0.9f, 1.5f);
            p.size = rnd(0.12f, 0.22f);
            p.grow = 0.45f;
            p.rise = 0.18f;
            p.spin = rnd(0, 360);
            p.c = {150, 128, 104, 255};
            p.alpha = 0.55f;
            w.puffs.push_back(p);
        }
        break;
    }
    case Msg::Deposited: {
        if (e.station < 0 || e.station >= (int)g.stations.size()) break;
        const Station& s = g.stations[e.station];
        for (int k = 0; k < e.a && k < (int)s.jobs.size(); k++) {
            FlyFx f;
            f.type = s.jobs[s.jobs.size() - 1 - k].scrap;
            f.from = w.hand;
            f.to = stationLocal(s, {0, stationHeight(s.def) * 0.7f, 0});
            f.dur = 0.28f;
            f.delay = k * 0.06f;
            w.fly.push_back(f);
        }
        break;
    }
    case Msg::Took: {
        if (e.station < 0 || e.station >= (int)g.stations.size()) break;
        const Station& s = g.stations[e.station];
        for (int k = 0; k < e.a && k < (int)g.carried.size(); k++) {
            FlyFx f;
            f.ingot = true;
            f.type = g.carried[g.carried.size() - 1 - k].type;
            f.from = trayPos(s, k);
            f.toHand = true;
            f.dur = 0.25f;
            f.delay = k * 0.05f;
            w.fly.push_back(f);
        }
        break;
    }
    case Msg::Sold: {
        if (e.station < 0 || e.station >= (int)g.stations.size()) break;
        const Station& s = g.stations[e.station];
        Vector3 top = stationLocal(s, {0, stationHeight(s.def) + 0.1f, 0});
        for (int k = 0; k < 4; k++) {
            FlyFx f;
            f.ingot = true;
            f.type = std::min(k, (int)c.ingots.size() - 1);
            f.from = w.hand;
            f.to = top;
            f.dur = 0.3f;
            f.delay = k * 0.05f;
            w.fly.push_back(f);
        }
        addText(Vector3Add(top, {0, 0.3f, 0}), e.text.c_str(), {255, 225, 90, 255});
        break;
    }
    case Msg::Built:
    case Msg::Moved: {
        if (e.station < 0 || e.station >= (int)g.stations.size()) break;
        const Station& s = g.stations[e.station];
        for (int k = 0; k < 10; k++) {
            Puff p;
            float a = k * 0.628f;
            p.pos = {s.x + std::cos(a) * 0.8f, 0.15f, s.z + std::sin(a) * 0.8f};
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
    if (!g.pile.empty()) {
        // Högen är en kon: gå längs strålen och se om vi hamnar i den.
        float s = g.pile.back().shell;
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

static void drawIngot(Matrix world, Color c) {
    assets::drawMesh(assets::cube, MatrixMultiply(MatrixMultiply(MatrixScale(0.16f, 0.035f, 0.075f), MatrixTranslate(0, 0.0175f, 0)), world), c);
    Color top = {(unsigned char)std::min(255, c.r + 25), (unsigned char)std::min(255, c.g + 25), (unsigned char)std::min(255, c.b + 25), c.a};
    assets::drawMesh(assets::cube, MatrixMultiply(MatrixMultiply(MatrixScale(0.13f, 0.02f, 0.055f), MatrixTranslate(0, 0.045f, 0)), world), top);
}

static void drawScrap(int type, Matrix world, float scaleMul = 1.0f) {
    const ScrapDef& d = content().scrap[type];
    float s = d.scale * scaleMul;
    assets::drawModel(assets::model(d.model), MatrixMultiply(MatrixScale(s, s, s), world), hexColor(d.tint));
}

static Vector3 flyPos(const World& w, const FlyFx& f) {
    float t = Clamp(f.t / f.dur, 0.0f, 1.0f);
    Vector3 to = f.toHand ? w.hand : f.to;
    Vector3 p = Vector3Lerp(f.from, to, t);
    p.y += std::sin(t * PI) * 0.45f;
    return p;
}

static void drawCritters(const World& w);

void worldDraw(World& w, const Game& g, const Camera3D& cam, const WorldView& v) {
    const Content& c = content();
    const PlaceDef& p = placeOf(g);
    bool shadow = gfx::shadowPass();

    sceneryDraw(w.scenery);

    // Skrothögen: en kon av grus med saker utanpå.
    if (!g.pile.empty()) {
        float s = g.pile.back().shell;
        pileDraw(w.pile, s, p.pileRadius, p.pileHeight);
        for (size_t i = 0; i < g.pile.size(); i++) {
            const PilePiece& pc = g.pile[i];
            if (pc.shell < s - 0.22f) continue; // så djupt in i högen syns den inte
            Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateX(pc.tilt * DEG2RAD), MatrixRotateY(pc.yaw * DEG2RAD)),
                                      MatrixTranslate(pc.x, pc.y, pc.z));
            drawScrap(pc.scrap, m, 1.25f);
        }
        if (v.highlight.kind == TargetKind::Pile && v.highlightInReach && (int)g.carried.size() < g.capacity) {
            const PilePiece& top = g.pile.back();
            float bob = std::sin(w.time * 5) * 0.06f;
            Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(0.12f, 0.2f, 0.12f), MatrixRotateX(PI)),
                                      MatrixMultiply(MatrixRotateY(w.time * 2), MatrixTranslate(top.x, top.y + 0.75f + bob, top.z)));
            assets::drawMesh(assets::cone, m, {255, 220, 80, 255}, false);
        }
    }

    // Stationerna.
    for (size_t i = 0; i < g.stations.size(); i++) {
        if ((int)i == v.hiddenStation) continue;
        const Station& s = g.stations[i];
        const StationDef& d = c.stations[s.def];
        Matrix sm = stationMatrix(s);
        assets::drawModel(assets::model(d.model), sm);
        if (d.kind == StationKind::Furnace) {
            float hz = d.sizeZ * 0.5f;
            // Hyllan med färdiga tackor.
            assets::drawMesh(assets::cube, MatrixMultiply(MatrixMultiply(MatrixScale(0.75f, 0.05f, 0.34f), MatrixTranslate(0, 0.575f, hz + 0.22f)), sm), {90, 94, 100, 255});
            for (float lx : {-0.33f, 0.33f})
                assets::drawMesh(assets::cube, MatrixMultiply(MatrixMultiply(MatrixScale(0.05f, 0.56f, 0.05f), MatrixTranslate(lx, 0.28f, hz + 0.22f)), sm), {70, 74, 80, 255});
            for (size_t k = 0; k < s.output.size(); k++) {
                Vector3 tp = trayPos(s, (int)k);
                drawIngot(MatrixMultiply(MatrixRotateY(s.rot * 90.0f * DEG2RAD), MatrixTranslate(tp.x, tp.y, tp.z)), hexColor(c.ingots[s.output[k]].color));
            }
            if (!s.jobs.empty()) {
                bool stalled = (int)s.output.size() >= OUTPUT_CAP;
                float pulse = 0.75f + 0.25f * std::sin(w.time * 6 + i);
                Color glow = stalled ? Color{160, 70, 40, 255}
                                     : Color{255, (unsigned char)(140 + 60 * pulse), (unsigned char)(40 * pulse), 255};
                assets::drawMesh(assets::cube, MatrixMultiply(MatrixMultiply(MatrixScale(1.0f, 0.42f, 0.9f), MatrixTranslate(0, 0.22f, 0)), sm), glow, false);
            }
        }
        if (d.kind == StationKind::SellBox) {
            float bob = std::sin(w.time * 2 + i) * 0.06f;
            Matrix coin = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(0.34f, 0.06f, 0.34f), MatrixRotateX(PI / 2)), MatrixRotateY(w.time * 1.8f)),
                                         MatrixTranslate(s.x, stationHeight(s.def) + 0.55f + bob, s.z));
            assets::drawMesh(assets::cylinder, coin, {240, 190, 60, 255});
            Matrix inner = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(0.22f, 0.07f, 0.22f), MatrixRotateX(PI / 2)), MatrixRotateY(w.time * 1.8f)),
                                          MatrixTranslate(s.x, stationHeight(s.def) + 0.55f + bob, s.z));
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

    // Resten kastar ingen skugga värd att rita.
    if (shadow) return;

    // Saker som flyger mellan högen, handen och stationerna.
    for (auto& f : w.fly) {
        if (f.delay > 0) continue;
        Vector3 pos = flyPos(w, f);
        float spin = f.t * 9.0f;
        Matrix m = MatrixMultiply(MatrixRotateY(spin), MatrixTranslate(pos.x, pos.y, pos.z));
        if (f.ingot) drawIngot(m, hexColor(c.ingots[f.type].color));
        else drawScrap(f.type, m, 0.55f);
    }

    for (auto& cf : w.confetti) {
        Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(0.08f, 0.01f, 0.05f), MatrixRotateXYZ({cf.spin, cf.spin * 0.7f, 0})),
                                  MatrixTranslate(cf.pos.x, cf.pos.y, cf.pos.z));
        assets::drawMesh(assets::cube, m, cf.c, false);
    }

    drawCritters(w);

    // Genomskinligt sist: spöket i byggläget och rök.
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
        assets::drawModel(assets::model(d.model), stationMatrix(gs), tint);
        // En pil som visar framsidan.
        Vector3 a = stationLocal(gs, {0, 0.03f, d.sizeZ * 0.5f + 0.3f});
        assets::drawMesh(assets::arrow, MatrixMultiply(MatrixMultiply(MatrixScale(0.3f, 1.0f, 0.3f), MatrixRotateY(gs.rot * PI / 2)), MatrixTranslate(a.x, a.y, a.z)),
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

void worldDrawHeld(World& w, const Game& g, const Camera3D& cam, float bob) {
    const Content& c = content();
    // Det man bär ritas ovanpå allt annat, så att det inte försvinner in i högen.
    rlDrawRenderBatchActive();
    glClear(0x00000100); // GL_DEPTH_BUFFER_BIT
    Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 r = Vector3Normalize(Vector3CrossProduct(f, {0, 1, 0}));
    Vector3 u = Vector3CrossProduct(r, f);
    Vector3 base = Vector3Add(cam.position, Vector3Add(Vector3Scale(f, 0.5f), Vector3Add(Vector3Scale(r, 0.23f), Vector3Scale(u, -0.27f + bob))));
    w.hand = base;
    // Lokala axlar: x = höger, y = upp, z = mot kameran.
    Matrix basis = MatrixIdentity();
    basis.m0 = r.x; basis.m1 = r.y; basis.m2 = r.z;
    basis.m4 = u.x; basis.m5 = u.y; basis.m6 = u.z;
    basis.m8 = -f.x; basis.m9 = -f.y; basis.m10 = -f.z;
    int n = (int)g.carried.size();
    for (int i = 0; i < n; i++) {
        const CarryItem& it = g.carried[i];
        int col = n > 1 ? i % 2 : 0, row = n > 1 ? i / 2 : 0;
        Vector3 off = {col * 0.062f - (n > 1 ? 0.03f : 0.0f), row * 0.034f, 0};
        Matrix local = MatrixTranslate(off.x, off.y, off.z);
        Matrix world = MatrixMultiply(MatrixMultiply(local, basis), MatrixTranslate(base.x, base.y, base.z));
        if (it.ingot) {
            drawIngot(MatrixMultiply(MatrixMultiply(MatrixScale(0.36f, 0.36f, 0.36f), MatrixRotateY(0.3f)), world), hexColor(c.ingots[it.type].color));
        } else {
            const ScrapDef& d = c.scrap[it.type];
            const ModelInfo& mi = assets::model(d.model);
            float biggest = std::max(mi.size.x, std::max(mi.size.y, mi.size.z));
            float s = 0.052f / std::max(0.01f, biggest);
            assets::drawModel(mi, MatrixMultiply(MatrixMultiply(MatrixScale(s, s, s), MatrixRotateY(0.5f)), world), hexColor(d.tint));
        }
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
        if (c.stations[s.def].kind != StationKind::Furnace) continue;
        Vector3 top = {s.x, stationHeight(s.def) + 0.45f, s.z};
        if (!visible(top, 16.0f)) continue;
        if (s.jobs.empty() && s.output.empty()) continue;
        Vector2 sp = GetWorldToScreen(top, cam);
        if (sp.x < -100 || sp.x > sw + 100 || sp.y < -50 || sp.y > sh + 50) continue;
        float dist = Vector3Distance(top, cam.position);
        float scale = Clamp(6.0f / dist, 0.55f, 1.2f);
        float bw = 90 * scale, bh = 9 * scale;
        int rows = (int)s.jobs.size();
        float y = sp.y - (rows * (bh + 3)) - 22 * scale;
        bool stalled = (int)s.output.size() >= OUTPUT_CAP;
        for (int k = 0; k < rows; k++) {
            const SmeltJob& j = s.jobs[k];
            float t = 1.0f - j.left / std::max(0.01f, j.total);
            Rectangle r = {sp.x - bw / 2, y + k * (bh + 3), bw, bh};
            DrawRectangleRec(r, {20, 20, 24, 170});
            DrawRectangleRec({r.x + 1, r.y + 1, (r.width - 2) * t, r.height - 2}, stalled ? Color{200, 80, 60, 255} : Color{255, 170, 60, 255});
        }
        char buf[48];
        std::snprintf(buf, sizeof buf, stalled ? "%d/%d  Full!" : "%d/%d tackor", (int)s.output.size(), OUTPUT_CAP);
        float fs = 20 * scale;
        Vector2 m = assets::measure(assets::bold, buf, fs);
        float ty = y + rows * (bh + 3) + 2;
        DrawRectangleRounded({sp.x - m.x / 2 - 6, ty - 1, m.x + 12, fs + 2}, 0.4f, 6, {20, 20, 24, 150});
        assets::text(assets::bold, buf, sp.x - m.x / 2, ty, fs, stalled ? Color{255, 120, 100, 255} : Color{240, 236, 228, 255});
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
