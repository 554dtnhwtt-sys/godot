#include "scenery.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

#include "app/assets.h"
#include "core/content.h"
#include "core/rng.h"
#include "raymath.h"

using namespace sk;

namespace {

// Huset står norr om gården med framsidan mot grinden.
constexpr float HOUSE_X = -1.0f;
constexpr float HOUSE_W = 6.0f;  // x
constexpr float HOUSE_D = 8.0f;  // z
constexpr float WALL_H = 3.12f;

float smooth(float e0, float e1, float x) {
    float t = Clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float houseFront(float half) { return -half - 4.6f; }

float frand(Rng& r, float a, float b) { return a + (float)r.unit() * (b - a); }

// Matris: skala, vrid runt y, flytta.
Matrix place(float x, float y, float z, float yaw, float s = 1.0f) {
    return MatrixMultiply(MatrixMultiply(MatrixScale(s, s, s), MatrixRotateY(yaw)), MatrixTranslate(x, y, z));
}

struct Builder {
    Scenery& s;
    float half;
    std::map<std::string, size_t> index;

    // En modell har bara en sats (instansdatan sitter i modellens VAO). Satsen
    // räknas som gårdens om någon kopia står på gården, så att den kan döljas
    // under stationerna.
    std::vector<gfx::Inst>& list(const std::string& model, bool yard) {
        auto it = index.find(model);
        if (it == index.end()) {
            it = index.emplace(model, s.batches.size()).first;
            SceneryBatch b;
            b.model = model;
            s.batches.push_back(b);
        }
        SceneryBatch& b = s.batches[it->second];
        if (yard) b.yard = true;
        return b.all;
    }
    void add(const std::string& model, float x, float z, float yaw, float scale, float thr = 0, float tint = 0.5f,
             float sink = 0.0f, bool yard = false) {
        gfx::Inst in;
        in.x = x;
        in.z = z;
        in.y = terrainHeight(x, z, half) - sink;
        in.yaw = yaw;
        in.scale = scale;
        in.threshold = thr;
        in.phase = (float)std::fmod(x * 1.7f + z * 2.3f, 6.2831f);
        in.tint = tint;
        list(model, yard).push_back(in);
    }
    void piece(const std::string& model, Matrix m, Color tint = WHITE) {
        const ModelInfo& mi = assets::env(model);
        if (!mi.ok) return;
        s.pieces.push_back({&mi, m, tint});
    }
};

bool inHousePlot(float x, float z, float half) {
    float f = houseFront(half);
    return x > HOUSE_X - HOUSE_W * 0.5f - 4.5f && x < HOUSE_X + HOUSE_W * 0.5f + 7.5f && z < f + 3.5f &&
           z > f - HOUSE_D - 3.5f;
}

bool nearPath(float x, float z, float half) {
    return std::fabs(x - HOUSE_X) < 1.6f && z < -half && z > houseFront(half) - 0.5f;
}

// ------------------------------------------------------------ terräng
void buildTerrain(Scenery& s) {
    const int seg = 240;
    std::vector<float> radii;
    for (float r = 0; r < 45.0f; r += 0.75f) radii.push_back(r);
    for (float r = 45.0f; r < 470.0f; r *= 1.07f) radii.push_back(r);
    int rings = (int)radii.size();
    int vn = seg + 1;
    Mesh m{};
    m.vertexCount = rings * vn;
    m.triangleCount = (rings - 1) * seg * 2;
    m.vertices = (float*)RL_CALLOC(m.vertexCount * 3, sizeof(float));
    m.normals = (float*)RL_CALLOC(m.vertexCount * 3, sizeof(float));
    m.texcoords = (float*)RL_CALLOC(m.vertexCount * 2, sizeof(float));
    m.indices = (unsigned short*)RL_CALLOC(m.triangleCount * 3, sizeof(unsigned short));
    for (int j = 0; j < rings; j++)
        for (int i = 0; i < vn; i++) {
            float a = (float)i / seg * 2.0f * PI;
            float x = std::cos(a) * radii[j], z = std::sin(a) * radii[j];
            int v = j * vn + i;
            float h = terrainHeight(x, z, s.half);
            m.vertices[v * 3 + 0] = x;
            m.vertices[v * 3 + 1] = h;
            m.vertices[v * 3 + 2] = z;
            float e = std::max(0.5f, radii[j] * 0.02f);
            float hx = terrainHeight(x + e, z, s.half) - terrainHeight(x - e, z, s.half);
            float hz = terrainHeight(x, z + e, s.half) - terrainHeight(x, z - e, s.half);
            Vector3 n = Vector3Normalize({-hx, 2.0f * e, -hz});
            m.normals[v * 3 + 0] = n.x;
            m.normals[v * 3 + 1] = n.y;
            m.normals[v * 3 + 2] = n.z;
        }
    int k = 0;
    for (int j = 0; j < rings - 1; j++)
        for (int i = 0; i < seg; i++) {
            unsigned short a = (unsigned short)(j * vn + i), b = (unsigned short)(j * vn + i + 1);
            unsigned short c = (unsigned short)((j + 1) * vn + i), d = (unsigned short)((j + 1) * vn + i + 1);
            // Moturs sett ovanifrån, så att framsidan pekar upp.
            m.indices[k++] = a; m.indices[k++] = b; m.indices[k++] = c;
            m.indices[k++] = b; m.indices[k++] = d; m.indices[k++] = c;
        }
    UploadMesh(&m, false);
    s.terrain = m;
    s.terrainLoaded = true;
}

// ------------------------------------------------------------ huset
void buildHouse(Builder& b) {
    float f = houseFront(b.half);
    float x0 = HOUSE_X - HOUSE_W * 0.5f, x1 = HOUSE_X + HOUSE_W * 0.5f;
    float z0 = f, z1 = f - HOUSE_D;
    const std::string V = "q-village/";
    // Framsidan (mot +z): fönster, dörr, fönster.
    for (int i = 0; i < 3; i++) {
        float x = x0 + 1.0f + i * 2.0f;
        Matrix m = place(x, 0, z0, 0);
        if (i == 1) {
            b.piece(V + "Wall_Plaster_Door_Round", m);
            b.piece(V + "Door_1_Round", place(x - 0.53f, 0, z0 - 0.08f, 0));
        } else {
            b.piece(V + "Wall_Plaster_Window_Wide_Round", m);
            b.piece(V + "Window_Wide_Round1", m);
            b.piece(V + "WindowShutters_Wide_Round_Open", m);
        }
        b.piece(V + "Prop_ExteriorBorder_Straight1", place(x, 0, z0 + 0.09f, 0));
    }
    // Baksidan.
    for (int i = 0; i < 3; i++) {
        float x = x0 + 1.0f + i * 2.0f;
        b.piece(V + (i == 1 ? "Wall_Plaster_WoodGrid" : "Wall_Plaster_Straight"), place(x, 0, z1, PI));
    }
    // Sidorna.
    for (int i = 0; i < 4; i++) {
        float z = z0 - 1.0f - i * 2.0f;
        bool win = i == 1 || i == 2;
        Matrix l = place(x0, 0, z, -PI / 2), r = place(x1, 0, z, PI / 2);
        b.piece(V + (win ? "Wall_Plaster_Window_Thin_Round" : "Wall_Plaster_Straight"), l);
        b.piece(V + (win ? "Wall_Plaster_Window_Thin_Round" : "Wall_Plaster_WoodGrid"), r);
        if (win) {
            b.piece(V + "Window_Thin_Round1", l);
            b.piece(V + "Window_Thin_Round1", r);
            b.piece(V + "WindowShutters_Thin_Round_Open", l);
            b.piece(V + "WindowShutters_Thin_Round_Open", r);
        }
        b.piece(V + "Prop_ExteriorBorder_Straight2", place(x0 - 0.09f, 0, z, -PI / 2));
        b.piece(V + "Prop_ExteriorBorder_Straight2", place(x1 + 0.09f, 0, z, PI / 2));
    }
    for (float x : {x0, x1})
        for (float z : {z0, z1}) b.piece(V + "Corner_Exterior_Wood", place(x, 0, z, 0));
    // Tak med gavlar och skorsten.
    float cz = (z0 + z1) * 0.5f;
    b.piece(V + "Roof_RoundTiles_6x8", place(HOUSE_X, WALL_H, cz, 0));
    b.piece(V + "Roof_Front_Brick6", place(HOUSE_X, WALL_H, z0, 0));
    b.piece(V + "Roof_Front_Brick6", place(HOUSE_X, WALL_H, z1, PI));
    b.piece(V + "Prop_Chimney", place(x1 - 1.4f, WALL_H + 1.6f, cz - 1.6f, 0));
    b.piece(V + "Prop_Vine2", place(x0 + 0.35f, 2.9f, z0 + 0.12f, 0));
    b.piece(V + "Prop_Vine9", place(x1 + 0.1f, 2.4f, z0 - 4.0f, PI / 2));
    // Gården runt huset.
    b.piece(V + "Prop_Wagon", place(x1 + 3.2f, 0, z0 - 1.5f, 0.35f));
    b.piece(V + "Prop_Crate", place(x0 - 1.2f, 0, z0 - 0.8f, 0.3f));
    b.piece(V + "Prop_Crate", place(x0 - 1.0f, 1.06f, z0 - 0.9f, 0.9f, 0.85f));
    b.piece(V + "Prop_Crate", place(x0 - 2.3f, 0, z0 - 1.2f, -0.2f));
    const std::string K = "k-survival/";
    b.piece(K + "barrel", place(x1 + 0.7f, 0, z0 - 0.6f, 0, 2.8f));
    b.piece(K + "barrel", place(x1 + 1.4f, 0, z0 - 0.4f, 1, 2.8f));
    b.piece(K + "barrel-open", place(x1 + 1.0f, 0, z0 + 0.3f, 2, 2.8f));
    b.piece(K + "workbench", place(x1 + 1.0f, 0, z0 - 5.5f, PI / 2, 2.6f));
    b.piece(K + "resource-wood", place(x0 - 1.5f, 0, z0 - 4.5f, 0.3f, 2.6f));
    b.piece("k-nature/log_stackLarge", place(x0 - 1.4f, 0, z0 - 6.5f, PI / 2, 2.4f));
}

// ------------------------------------------------------------ staketet
void buildFence(Builder& b) {
    const char* kinds[3] = {"q-village/Prop_WoodenFence_Single", "q-village/Prop_WoodenFence_Extension1",
                            "q-village/Prop_WoodenFence_Extension2"};
    float h = b.half + 0.15f;
    Rng r(4242);
    int n = (int)std::lround(b.half);
    for (int side = 0; side < 4; side++)
        for (int i = 0; i < n; i++) {
            float t = -b.half + 1.0f + i * 2.0f;
            // Grinden mot huset.
            if (side == 0 && std::fabs(t - HOUSE_X) < 0.1f) continue;
            float x = side < 2 ? t : (side == 2 ? -h : h);
            float z = side < 2 ? (side == 0 ? -h : h) : t;
            float yaw = side < 2 ? 0.0f : PI / 2;
            if (r.chance(0.5)) yaw += PI;
            gfx::Inst in;
            in.x = x;
            in.z = z;
            in.y = -0.02f;
            in.yaw = yaw + frand(r, -0.015f, 0.015f);
            in.scale = 1.0f;
            in.tint = frand(r, 0.3f, 0.7f);
            b.list(kinds[r.below(3)], false).push_back(in);
        }
    // Lite skrot och plåtar som lutar mot staketet på utsidan.
    const std::string K = "k-survival/";
    b.piece(K + "metal-panel", MatrixMultiply(MatrixMultiply(MatrixScale(2.6f, 2.6f, 2.6f), MatrixRotateX(-0.25f)),
                                              MatrixTranslate(-7.5f, 0, h + 0.45f)));
    b.piece(K + "metal-panel-screws", MatrixMultiply(MatrixMultiply(MatrixScale(2.6f, 2.6f, 2.6f), MatrixRotateX(-0.3f)),
                                                     MatrixTranslate(-6.4f, 0, h + 0.5f)));
    b.piece(K + "resource-planks", place(h + 1.4f, 0, 5.0f, 0.4f, 2.6f));
    b.piece(K + "box-large", place(h + 1.2f, 0, 7.0f, 0.2f, 2.6f));
    b.piece(K + "box", place(h + 1.3f, 0.65f, 7.1f, 0.9f, 2.6f));
    b.piece(K + "bucket", place(-h - 0.9f, 0, -3.0f, 0, 2.6f));
    b.piece("k-nature/stump_old", place(-h - 3.5f, 0, 6.0f, 0.5f, 2.2f));
}

// ------------------------------------------------------------ växter
void buildNature(Builder& b, uint64_t seed) {
    Rng r(seed);
    float half = b.half;
    // Träd: ett skogsbryn runt gården och skog på kullarna längre bort.
    struct P { float x, z, r; };
    std::vector<P> trees;
    auto free = [&](float x, float z, float minD) {
        for (auto& t : trees)
            if ((t.x - x) * (t.x - x) + (t.z - z) * (t.z - z) < minD * minD) return false;
        return true;
    };
    const char* near[] = {"q-nature/CommonTree_1", "q-nature/CommonTree_2", "q-nature/CommonTree_3",
                          "q-nature/CommonTree_3", "q-nature/Pine_2", "q-nature/Pine_3"};
    // Skogen långt bort har egna, enklare modeller och kastar ingen skugga.
    const char* far[] = {"q-nature/CommonTree_5", "q-nature/Pine_5"};
    for (int i = 0; i < 6000 && trees.size() < 110; i++) {
        float a = frand(r, 0, 2 * PI);
        float d = 17.0f + std::pow((float)r.unit(), 1.3f) * 60.0f;
        float x = std::cos(a) * d, z = std::sin(a) * d;
        if (std::max(std::fabs(x), std::fabs(z)) < half + 4.5f) continue;
        if (inHousePlot(x, z, half) || nearPath(x, z, half)) continue;
        // Gläntor: bara där bruset säger skog.
        if (gfx::noise(3, x * 0.02f, z * 0.02f) < 0.38f && d < 40.0f) continue;
        if (!free(x, z, 3.6f)) continue;
        trees.push_back({x, z, 3.6f});
        const char* m = near[r.below(6)];
        b.add(m, x, z, frand(r, 0, 2 * PI), frand(r, 0.85f, 1.3f), 0, frand(r, 0.2f, 0.9f), 0.1f);
    }
    for (int i = 0; i < 4000 && trees.size() < 210; i++) {
        float a = frand(r, 0, 2 * PI);
        float d = frand(r, 70.0f, 170.0f);
        float x = std::cos(a) * d, z = std::sin(a) * d;
        if (gfx::noise(3, x * 0.012f, z * 0.012f) < 0.42f) continue;
        if (!free(x, z, 5.0f)) continue;
        trees.push_back({x, z, 5.0f});
        b.add(far[r.below(2)], x, z, frand(r, 0, 2 * PI), frand(r, 1.2f, 1.9f), 0, frand(r, 0.2f, 0.9f), 0.2f);
    }
    for (const char* m : far) {
        b.list(m, false);
        b.s.batches[b.index[m]].far = true;
    }
    // Ett stort, krokigt träd bredvid huset.
    b.add("q-nature/TwistedTree_1", HOUSE_X - 10.0f, houseFront(half) - 6.0f, 0.8f, 0.75f, 0, 0.6f, 0.2f);

    // Buskar längs staketet och vid skogsbrynet.
    for (int i = 0; i < 46; i++) {
        float t = frand(r, -half, half);
        int side = r.below(4);
        float off = half + frand(r, 1.4f, 3.5f);
        float x = side < 2 ? t : (side == 2 ? -off : off);
        float z = side < 2 ? (side == 0 ? -off : off) : t;
        if (inHousePlot(x, z, half) || nearPath(x, z, half)) continue;
        b.add(r.chance(0.35) ? "q-nature/Bush_Common_Flowers" : "q-nature/Bush_Common", x, z, frand(r, 0, 2 * PI),
              frand(r, 0.55f, 0.95f), 0, frand(r, 0.2f, 0.9f), 0.05f);
    }
    for (auto& t : trees) {
        if (t.r > 4.0f) continue;
        if (r.chance(0.45)) {
            float a = frand(r, 0, 2 * PI);
            b.add("q-nature/Fern_1", t.x + std::cos(a) * 1.6f, t.z + std::sin(a) * 1.6f, frand(r, 0, 2 * PI),
                  frand(r, 0.12f, 0.18f), 0, frand(r, 0.2f, 0.9f));
        }
        if (r.chance(0.3)) {
            float a = frand(r, 0, 2 * PI);
            b.add("q-nature/Mushroom_Common", t.x + std::cos(a) * 1.1f, t.z + std::sin(a) * 1.1f, frand(r, 0, 2 * PI),
                  frand(r, 0.4f, 0.7f), 0, 0.5f);
        }
        if (r.chance(0.25)) {
            float a = frand(r, 0, 2 * PI);
            b.add("q-nature/Plant_1_Big", t.x + std::cos(a) * 2.0f, t.z + std::sin(a) * 2.0f, frand(r, 0, 2 * PI),
                  frand(r, 0.25f, 0.4f), 0, frand(r, 0.2f, 0.9f));
        }
    }
    // Stenar.
    for (int i = 0; i < 26; i++) {
        float a = frand(r, 0, 2 * PI), d = frand(r, half + 4.0f, 45.0f);
        float x = std::cos(a) * d, z = std::sin(a) * d;
        if (inHousePlot(x, z, half) || nearPath(x, z, half)) continue;
        const char* m[] = {"q-nature/Rock_Medium_1", "q-nature/Rock_Medium_2", "q-nature/Rock_Medium_3"};
        b.add(m[r.below(3)], x, z, frand(r, 0, 2 * PI), frand(r, 0.3f, 0.85f), 0, 0.5f, 0.15f);
    }
    // Ängen utanför: högt gräs och blommor, tätast nära staketet.
    for (int i = 0; i < 2300; i++) {
        float a = frand(r, 0, 2 * PI);
        float d = half + 0.6f + std::pow((float)r.unit(), 1.8f) * 26.0f;
        float x = std::cos(a) * d * 1.15f, z = std::sin(a) * d * 1.15f;
        if (std::max(std::fabs(x), std::fabs(z)) < half + 0.5f) continue;
        if (nearPath(x, z, half)) continue;
        if (inHousePlot(x, z, half) && r.chance(0.7)) continue;
        float pick = (float)r.unit();
        // Vippgräset är vackrast men dyrast (600 trianglar), så det blir en del av fem.
        const char* m = pick < 0.2f ? "q-nature/Grass_Wispy_Tall" : pick < 0.65f ? "q-nature/Grass_Common_Tall"
                      : "q-nature/Grass_Common_Short";
        b.add(m, x, z, frand(r, 0, 2 * PI), frand(r, 0.36f, 0.6f), 0, frand(r, 0.0f, 1.0f));
    }
    for (int c = 0; c < 26; c++) {
        float a = frand(r, 0, 2 * PI), d = frand(r, half + 2.0f, 30.0f);
        float cx = std::cos(a) * d, cz = std::sin(a) * d;
        const char* m = r.chance(0.75) ? "q-nature/Flower_3_Group" : "q-nature/Flower_4_Group"; // 4 kostar dubbelt
        for (int k = 0; k < 6; k++) {
            float x = cx + frand(r, -1.8f, 1.8f), z = cz + frand(r, -1.8f, 1.8f);
            if (std::max(std::fabs(x), std::fabs(z)) < half + 0.6f || nearPath(x, z, half)) continue;
            b.add(m, x, z, frand(r, 0, 2 * PI), frand(r, 0.25f, 0.38f), 0, frand(r, 0.2f, 0.9f));
        }
    }
    // Stenar längs stigen.
    for (int i = 0; i < 14; i++) {
        float z = -half - 0.6f - i * 0.36f;
        if (z < houseFront(half) + 0.4f) break;
        float x = HOUSE_X + (i % 2 ? 0.95f : -0.95f) + frand(r, -0.15f, 0.15f);
        const char* m[] = {"q-nature/Pebble_Round_1", "q-nature/Pebble_Round_2", "q-nature/Pebble_Round_3"};
        b.add(m[r.below(3)], x, z, frand(r, 0, 2 * PI), frand(r, 0.6f, 1.0f), 0, 0.5f);
    }

    // Gården: gräs, klöver och blommor som växer fram där marken blir grön.
    for (int i = 0; i < 2600; i++) {
        float x = frand(r, -half + 0.3f, half - 0.3f), z = frand(r, -half + 0.3f, half - 0.3f);
        float thr = gfx::greenThreshold(x, z, half) + frand(r, 0.01f, 0.05f);
        float pick = (float)r.unit();
        const char* m = pick < 0.74f ? "q-nature/Grass_Common_Short" : pick < 0.82f ? "q-nature/Grass_Wispy_Short"
                      : pick < 0.9f ? "q-nature/Clover_1" : pick < 0.93f ? "q-nature/Clover_2" : "q-nature/Plant_7";
        float sc = pick < 0.82f ? frand(r, 0.2f, 0.32f) : frand(r, 0.16f, 0.24f);
        b.add(m, x, z, frand(r, 0, 2 * PI), sc, std::min(thr, 0.99f), frand(r, 0.0f, 1.0f), 0, true);
    }
    for (int i = 0; i < 160; i++) {
        float x = frand(r, -half + 0.4f, half - 0.4f), z = frand(r, -half + 0.4f, half - 0.4f);
        float thr = gfx::greenThreshold(x, z, half) + frand(r, 0.04f, 0.1f);
        b.add(r.chance(0.5) ? "q-nature/Flower_3_Single" : "q-nature/Flower_4_Single", x, z, frand(r, 0, 2 * PI),
              frand(r, 0.17f, 0.25f), std::min(thr, 0.995f), frand(r, 0.2f, 0.9f), 0, true);
    }
    // Torrt ogräs längs kanterna, synligt från början. Det blir grönt med resten.
    for (int i = 0; i < 260; i++) {
        float x = frand(r, -half + 0.3f, half - 0.3f), z = frand(r, -half + 0.3f, half - 0.3f);
        float edge = std::max(std::fabs(x), std::fabs(z)) / half;
        if (edge < 0.55f || r.unit() > (edge - 0.55f) * 2.6f) continue;
        b.add(r.chance(0.25) ? "q-nature/Grass_Wispy_Short" : "q-nature/Grass_Common_Short", x, z, frand(r, 0, 2 * PI),
              frand(r, 0.18f, 0.3f), 0, frand(r, 0.0f, 1.0f), 0, true);
    }
    // Småsten i jorden, synliga från början.
    for (int i = 0; i < 50; i++) {
        float x = frand(r, -half + 0.4f, half - 0.4f), z = frand(r, -half + 0.4f, half - 0.4f);
        if (std::sqrt(x * x + z * z) < 4.0f) continue;
        const char* m[] = {"q-nature/Pebble_Square_1", "q-nature/Pebble_Square_2", "q-nature/Pebble_Round_2"};
        b.add(m[r.below(3)], x, z, frand(r, 0, 2 * PI), frand(r, 0.4f, 0.75f), 0, 0.5f, 0.02f, true);
    }
}

unsigned hashStations(const Game& g) {
    unsigned h = 2166136261u;
    for (const Station& st : g.stations) {
        int v[4] = {st.def, (int)std::lround(st.x * 100), (int)std::lround(st.z * 100), st.rot};
        for (int k : v) h = (h ^ (unsigned)k) * 16777619u;
    }
    return h ^ (unsigned)g.stations.size();
}

// Laddar upp en sats. Gårdens satser tar bara med det som börjat växa och
// inget som står under en station.
void upload(SceneryBatch& b, const Game& g, float clean) {
    const ModelInfo& mi = assets::env(b.model);
    if (!mi.ok) return;
    b.gpu.castShadow = !b.far;
    if (!b.yard) {
        gfx::batchSet(b.gpu, mi.model, mi.mats, b.all);
        return;
    }
    std::vector<gfx::Inst> vis;
    vis.reserve(b.all.size());
    for (const gfx::Inst& in : b.all) {
        if (in.threshold > clean + 0.02f) continue;
        bool inYard = std::max(std::fabs(in.x), std::fabs(in.z)) < placeOf(g).yardHalf + 0.5f;
        bool under = false;
        for (size_t k = 0; inYard && k < g.stations.size() && !under; k++) {
            const Station& st = g.stations[k];
            float hx, hz;
            stationHalf(st.def, st.rot, hx, hz);
            under = std::fabs(in.x - st.x) < hx + 0.15f && std::fabs(in.z - st.z) < hz + 0.15f;
        }
        if (!under) vis.push_back(in);
    }
    gfx::batchSet(b.gpu, mi.model, mi.mats, vis);
}

} // namespace

// ------------------------------------------------------------ allmänt
float terrainHeight(float x, float z, float half) {
    float d = std::max(std::fabs(x), std::fabs(z));
    float r = std::sqrt(x * x + z * z);
    float t = smooth(half + 3.0f, half + 24.0f, d);
    float n1 = gfx::noise(0, x * 0.011f + 0.37f, z * 0.011f + 0.11f);
    float n2 = gfx::noise(1, x * 0.045f, z * 0.045f);
    float hills = t * (0.6f + std::max(0.0f, n1 - 0.25f) * 11.0f + (n2 - 0.5f) * 1.6f);
    float far = smooth(80.0f, 260.0f, r) * (12.0f + gfx::noise(0, x * 0.0035f + 0.5f, z * 0.0035f + 0.2f) * 70.0f);
    float h = hills + far;
    // Huset står på plan mark.
    float f = houseFront(half);
    float hx = std::max(0.0f, std::fabs(x - HOUSE_X) - 7.0f);
    float hz = std::max(0.0f, std::fabs(z - (f - HOUSE_D * 0.5f)) - 7.5f);
    return h * smooth(0.0f, 9.0f, std::sqrt(hx * hx + hz * hz));
}

void sceneryInit(Scenery& s, const Game& g) {
    sceneryFree(s);
    s.half = placeOf(g).yardHalf;
    buildTerrain(s);
    Builder b{s, s.half, {}};
    buildHouse(b);
    buildFence(b);
    buildNature(b, g.seed * 31 + 7);
    s.uploadedClean = cleanFraction(g);
    for (auto& bt : s.batches) upload(bt, g, s.uploadedClean);
    s.stationHash = hashStations(g);
    long tris = 0, inst = 0;
    for (auto& bt : s.batches) {
        const ModelInfo& mi = assets::env(bt.model);
        long t = 0;
        for (int i = 0; i < mi.model.meshCount; i++) t += mi.model.meshes[i].triangleCount;
        tris += t * bt.gpu.count;
        inst += bt.gpu.count;
        TraceLog(LOG_DEBUG, "SCENERY: %-36s %5d st x %5ld tri (av %d)", bt.model.c_str(), bt.gpu.count, t,
                 (int)bt.all.size());
    }
    TraceLog(LOG_INFO, "SCENERY: %d satser, %ld kopior, %ld trianglar uppladdade, %d delar", (int)s.batches.size(), inst, tris,
             (int)s.pieces.size());
}

void sceneryFree(Scenery& s) {
    if (s.terrainLoaded) UnloadMesh(s.terrain);
    s.terrainLoaded = false;
    for (auto& b : s.batches) gfx::batchFree(b.gpu);
    s.batches.clear();
    s.pieces.clear();
}

void sceneryUpdate(Scenery& s, const Game& g, float clean) {
    unsigned h = hashStations(g);
    if (h == s.stationHash && std::fabs(clean - s.uploadedClean) < 0.01f) return;
    s.stationHash = h;
    s.uploadedClean = clean;
    for (auto& b : s.batches)
        if (b.yard) upload(b, g, clean);
}

void sceneryDraw(const Scenery& s) {
    if (s.terrainLoaded) gfx::drawGround(s.terrain);
    for (const auto& b : s.batches) gfx::batchDraw(b.gpu);
    for (const auto& p : s.pieces) assets::drawModel(*p.mi, p.world, p.tint);
}
