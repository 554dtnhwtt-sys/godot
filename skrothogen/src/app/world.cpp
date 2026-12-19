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
    Rng r(g.seed * 7919 + 17);
    w.half = p.yardHalf;
    // Marken är ett rutnät med en punkt var halvmeter. Varje punkt har en egen
    // tröskel: när så stor del av högen är borta blir punkten grön. Kanterna
    // grönskar först och mitten sist, med mjuka fläckar av brus.
    int n = (int)std::lround(p.yardHalf * 4);
    int vn = n + 1;
    w.tilesPerSide = n;
    w.tileThreshold.assign((size_t)vn * vn, 0);
    w.tileDirt.assign((size_t)vn * vn, Color{});
    w.tileGrass.assign((size_t)vn * vn, Color{});
    float wav[6][4];
    for (auto& k : wav) {
        k[0] = 0.25f + (float)r.unit() * 0.5f;
        k[1] = 0.25f + (float)r.unit() * 0.5f;
        k[2] = (float)r.unit() * 6.28f;
        k[3] = (float)r.unit() * 6.28f;
    }
    auto noise = [&](float x, float z, int from) {
        float v = 0;
        for (int k = from; k < from + 3; k++) v += std::sin(wav[k][0] * x + wav[k][2]) * std::sin(wav[k][1] * z + wav[k][3]);
        return v / 3.0f; // ungefär -1..1
    };
    for (int j = 0; j < vn; j++)
        for (int i = 0; i < vn; i++) {
            float x = -w.half + i * 0.5f, z = -w.half + j * 0.5f;
            float edge = std::max(std::fabs(x), std::fabs(z)) / w.half; // 0 i mitten, 1 vid staketet
            float thr = 0.06f + (1.0f - edge) * 0.82f + noise(x, z, 0) * 0.2f + ((float)r.unit() - 0.5f) * 0.04f;
            size_t k = (size_t)j * vn + i;
            w.tileThreshold[k] = Clamp(thr, 0.03f, 0.95f);
            float d = noise(x * 1.7f, z * 1.7f, 3);
            float oil = Clamp((d - 0.35f) * 3.0f, 0.0f, 1.0f);
            int dv = (int)(d * 10) + r.range(-3, 3);
            Color dirt = {(unsigned char)(124 + dv), (unsigned char)(104 + dv), (unsigned char)(80 + dv), 255};
            w.tileDirt[k] = mix(dirt, {88, 78, 68, 255}, oil * 0.8f);
            int gv = (int)(noise(x * 2.3f, z * 2.3f, 1) * 16) + r.range(-4, 4);
            w.tileGrass[k] = {(unsigned char)(96 + gv / 2), (unsigned char)(162 + gv), (unsigned char)(72 + gv / 3), 255};
        }

    Mesh m{};
    m.vertexCount = vn * vn;
    m.triangleCount = n * n * 2;
    m.vertices = (float*)RL_CALLOC(m.vertexCount * 3, sizeof(float));
    m.normals = (float*)RL_CALLOC(m.vertexCount * 3, sizeof(float));
    m.texcoords = (float*)RL_CALLOC(m.vertexCount * 2, sizeof(float));
    m.colors = (unsigned char*)RL_CALLOC(m.vertexCount * 4, 1);
    m.indices = (unsigned short*)RL_CALLOC(m.triangleCount * 3, sizeof(unsigned short));
    for (int j = 0; j < vn; j++)
        for (int i = 0; i < vn; i++) {
            int v = j * vn + i;
            m.vertices[v * 3 + 0] = -w.half + i * 0.5f;
            m.vertices[v * 3 + 2] = -w.half + j * 0.5f;
            m.normals[v * 3 + 1] = 1.0f;
        }
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            int v = j * vn + i;
            unsigned short* id = m.indices + (j * n + i) * 6;
            id[0] = (unsigned short)v; id[1] = (unsigned short)(v + vn); id[2] = (unsigned short)(v + vn + 1);
            id[3] = (unsigned short)v; id[4] = (unsigned short)(v + vn + 1); id[5] = (unsigned short)(v + 1);
        }
    UploadMesh(&m, true);
    w.ground = m;
    w.groundLoaded = true;
    w.shownClean = cleanFraction(g);
    w.uploadedClean = -1;

    // Blommor dyker upp där marken blir grön.
    static const Color petals[] = {{250, 214, 60, 255}, {250, 250, 245, 255}, {240, 130, 170, 255},
                                   {170, 120, 220, 255}, {240, 110, 70, 255}, {120, 170, 250, 255}};
    w.flowers.clear();
    for (int i = 0; i < 140; i++) {
        Flower f;
        f.x = ((float)r.unit() * 2 - 1) * (w.half - 0.5f);
        f.z = ((float)r.unit() * 2 - 1) * (w.half - 0.5f);
        if (std::sqrt(f.x * f.x + f.z * f.z) < p.pileRadius + 0.6f) continue;
        int ti = std::clamp((int)std::lround((f.x + w.half) * 2), 0, n), tj = std::clamp((int)std::lround((f.z + w.half) * 2), 0, n);
        f.threshold = std::min(0.995f, w.tileThreshold[(size_t)tj * vn + ti] + 0.04f + (float)r.unit() * 0.08f);
        f.size = 0.8f + (float)r.unit() * 0.5f;
        f.c = petals[r.below(6)];
        w.flowers.push_back(f);
    }

    // Träd utanför staketet.
    w.trees.clear();
    for (int i = 0; i < 400 && (int)w.trees.size() < 34; i++) {
        Tree t;
        float a = (float)r.unit() * 2 * PI;
        float d = w.half + 2.5f + (float)r.unit() * 20.0f;
        t.x = std::cos(a) * d;
        t.z = std::sin(a) * d;
        if (std::fabs(t.x) < w.half + 1.5f && std::fabs(t.z) < w.half + 1.5f) continue;
        if (t.z < -w.half && t.z > -w.half - 10 && std::fabs(t.x + 2) < 8) continue; // huset
        bool close = false;
        for (auto& o : w.trees) close |= (o.x - t.x) * (o.x - t.x) + (o.z - t.z) * (o.z - t.z) < 9;
        if (close) continue;
        t.h = 3.5f + (float)r.unit() * 2.5f;
        t.r = 1.1f + (float)r.unit() * 0.7f;
        w.trees.push_back(t);
    }
    // Lådor utanför staketet, vid huset.
    w.crates = {{6.5f, 0, -w.half - 1.2f}, {7.7f, 0, -w.half - 1.3f}, {7.0f, 0.55f, -w.half - 1.25f},
                {-w.half - 1.4f, 0, 4.0f}, {-w.half - 1.3f, 0, 5.2f}};

    w.fly.clear();
    w.puffs.clear();
    w.confetti.clear();
    w.texts.clear();
    w.puffTimer.clear();
}

void worldFree(World& w) {
    if (w.groundLoaded) UnloadMesh(w.ground);
    w.groundLoaded = false;
    w.ground = Mesh{};
}

Color skyColor(const World& w) { return mix({164, 150, 132, 255}, {150, 200, 240, 255}, w.shownClean); }
float sunAmount(const World& w) { return w.shownClean; }

// ------------------------------------------------------------ uppdatering
void worldUpdate(World& w, const Game& g, float dt) {
    w.time += dt;
    float target = cleanFraction(g);
    w.shownClean += (target - w.shownClean) * std::min(1.0f, dt * 1.5f);

    if (w.groundLoaded && std::fabs(w.shownClean - w.uploadedClean) > 0.002f) {
        for (int t = 0; t < w.ground.vertexCount; t++) {
            float k = smooth(w.tileThreshold[t] - 0.07f, w.tileThreshold[t] + 0.02f, w.shownClean);
            Color c = mix(w.tileDirt[t], w.tileGrass[t], k);
            unsigned char* p = w.ground.colors + t * 4;
            p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = 255;
        }
        UpdateMeshBuffer(w.ground, 3, w.ground.colors, w.ground.vertexCount * 4, 0);
        w.uploadedClean = w.shownClean;
    }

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
            w.puffTimer[i] = 0.45f;
            Puff p;
            p.pos = stationLocal(s, {0.25f, stationHeight(s.def) + 0.05f, -0.2f});
            p.life = 1.8f;
            p.size = 0.1f;
            w.puffs.push_back(p);
        }
    }
    for (auto& p : w.puffs) {
        p.age += dt;
        p.pos.y += 0.55f * dt;
        p.pos.x += 0.12f * dt;
        p.size += 0.11f * dt;
    }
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
            p.pos = {s.x + std::cos(a) * 0.8f, 0.1f, s.z + std::sin(a) * 0.8f};
            p.life = 1.0f;
            p.size = 0.25f;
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

static void drawTree(const Tree& t, float clean) {
    Color trunk = {110, 80, 55, 255};
    Color leaf = mix({112, 122, 84, 255}, {64, 140, 70, 255}, clean);
    Color leaf2 = mix({122, 130, 90, 255}, {80, 158, 78, 255}, clean);
    assets::drawMesh(assets::cylinder, MatrixMultiply(MatrixScale(0.35f, t.h * 0.45f, 0.35f), MatrixTranslate(t.x, 0, t.z)), trunk);
    assets::drawMesh(assets::cone, MatrixMultiply(MatrixScale(t.r, t.h * 0.5f, t.r), MatrixTranslate(t.x, t.h * 0.3f, t.z)), leaf);
    assets::drawMesh(assets::cone, MatrixMultiply(MatrixScale(t.r * 0.75f, t.h * 0.42f, t.r * 0.75f), MatrixTranslate(t.x, t.h * 0.58f, t.z)), leaf2);
}

static void drawHouse(float half) {
    float z = -half - 5.0f, x = -2.0f;
    Color wall = {222, 196, 160, 255}, roof = {150, 70, 60, 255}, trim = {245, 240, 230, 255}, glass = {90, 120, 150, 255};
    assets::drawBox({x, 1.8f, z}, {10, 3.6f, 6}, wall);
    // Taket: två lutande skivor.
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(10.8f, 0.2f, 3.9f), MatrixRotateX(sgn * 0.62f)),
                                  MatrixTranslate(x, 4.55f, z + sgn * 1.55f));
        assets::drawMesh(assets::cube, m, roof);
    }
    // Gavlar fylls med en vriden låda.
    Matrix gable = MatrixMultiply(MatrixMultiply(MatrixScale(9.9f, 2.45f, 2.45f), MatrixRotateX(PI / 4)), MatrixTranslate(x, 3.6f, z));
    assets::drawMesh(assets::cube, gable, wall);
    assets::drawBox({x, 3.6f, z}, {9.95f, 0.1f, 6.05f}, trim);
    float front = z + 3.02f;
    assets::drawBox({x + 1.0f, 1.0f, front}, {1.1f, 2.0f, 0.08f}, {120, 80, 60, 255});
    for (float wx : {-5.0f, -2.8f, 3.2f}) {
        assets::drawBox({x + wx + 1.5f, 2.0f, front}, {1.3f, 1.1f, 0.06f}, trim);
        assets::drawBox({x + wx + 1.5f, 2.0f, front + 0.02f}, {1.1f, 0.9f, 0.06f}, glass);
    }
    assets::drawBox({x + 3.0f, 4.6f, z - 1.0f}, {0.6f, 1.6f, 0.6f}, {140, 100, 90, 255}); // skorsten
}

static void drawFence(float half) {
    Color wood = {146, 108, 72, 255}, post = {120, 88, 60, 255};
    float h = half + 0.15f;
    for (int side = 0; side < 4; side++) {
        for (float t = -h; t <= h + 0.01f; t += 2.0f) {
            Vector3 p = side == 0 ? Vector3{t, 0.6f, -h} : side == 1 ? Vector3{t, 0.6f, h} : side == 2 ? Vector3{-h, 0.6f, t} : Vector3{h, 0.6f, t};
            assets::drawBox(p, {0.14f, 1.2f, 0.14f}, post);
        }
        for (float y : {0.45f, 0.9f}) {
            if (side < 2) assets::drawBox({0, y, side == 0 ? -h : h}, {h * 2, 0.1f, 0.05f}, wood);
            else assets::drawBox({side == 2 ? -h : h, y, 0}, {0.05f, 0.1f, h * 2}, wood);
        }
    }
}

static Vector3 flyPos(const World& w, const FlyFx& f) {
    float t = Clamp(f.t / f.dur, 0.0f, 1.0f);
    Vector3 to = f.toHand ? w.hand : f.to;
    Vector3 p = Vector3Lerp(f.from, to, t);
    p.y += std::sin(t * PI) * 0.45f;
    return p;
}

void worldDraw(World& w, const Game& g, const Camera3D& cam, const WorldView& v) {
    const Content& c = content();
    const PlaceDef& p = placeOf(g);
    Color sky = skyColor(w);
    float clean = w.shownClean;
    assets::setLighting(cam.position, sky, 22.0f + 18.0f * clean, 55.0f + 45.0f * clean, sunAmount(w));

    // Marken utanför och inne på gården.
    Color meadow = mix({118, 124, 86, 255}, {104, 164, 82, 255}, clean);
    assets::drawBox({0, -0.06f, 0}, {160, 0.1f, 160}, meadow);
    if (w.groundLoaded) assets::drawMesh(w.ground, MatrixIdentity(), WHITE);

    drawHouse(w.half);
    for (auto& t : w.trees) drawTree(t, clean);
    drawFence(w.half);
    ModelInfo crate = assets::model("box-large");
    for (auto& cp : w.crates) assets::drawModel(crate, MatrixTranslate(cp.x, cp.y, cp.z), {200, 180, 150, 255});
    ModelInfo cone = assets::model("warning-traffic");
    for (float x : {3.0f, 4.2f}) assets::drawModel(cone, MatrixTranslate(x, 0, w.half + 1.0f));

    // Blommor och tuvor där marken blivit grön.
    for (auto& f : w.flowers) {
        float k = smooth(f.threshold, f.threshold + 0.04f, clean);
        if (k <= 0.01f) continue;
        float s = f.size * k;
        float sway = std::sin(w.time * 1.7f + f.x * 0.8f) * 0.05f;
        assets::drawBox({f.x, 0.12f * s, f.z}, {0.03f, 0.24f * s, 0.03f}, {70, 130, 60, 255});
        assets::drawBox({f.x + sway * s, 0.26f * s, f.z}, {0.1f * s, 0.07f * s, 0.1f * s}, f.c, 45.0f);
        assets::drawBox({f.x + sway * s, 0.27f * s, f.z}, {0.04f * s, 0.08f * s, 0.04f * s}, {250, 220, 90, 255}, 45.0f);
    }

    // Skrothögen: en kon av grus med saker utanpå.
    if (!g.pile.empty()) {
        float s = g.pile.back().shell;
        float coneS = std::max(0.0f, s - 0.1f);
        if (coneS > 0.02f)
            assets::drawMesh(assets::cone, MatrixScale(coneS * p.pileRadius + 0.2f, coneS * p.pileHeight, coneS * p.pileRadius + 0.2f), {86, 76, 68, 255});
        for (size_t i = 0; i < g.pile.size(); i++) {
            const PilePiece& pc = g.pile[i];
            if (pc.shell < s - 0.32f) continue; // inuti konen syns den inte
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
        assets::drawMesh(assets::cylinder, MatrixMultiply(MatrixScale(d.sizeX * 1.15f, 0.01f, d.sizeZ * 1.15f), MatrixTranslate(s.x, 0.005f, s.z)),
                         {0, 0, 0, 60}, false);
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
    rlDisableDepthMask();
    for (auto& pf : w.puffs) {
        float k = pf.age / pf.life;
        unsigned char a = (unsigned char)(120 * (1.0f - k));
        assets::drawMesh(assets::sphere, MatrixMultiply(MatrixScale(pf.size * 2, pf.size * 2, pf.size * 2), MatrixTranslate(pf.pos.x, pf.pos.y, pf.pos.z)),
                         {200, 196, 190, a});
    }
    rlEnableDepthMask();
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
