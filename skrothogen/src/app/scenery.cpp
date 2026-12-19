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

// ------------------------------------------------------------ gårdens karta
// x är österut och z söderut. Spelaren börjar söder om berget och tittar
// norrut, mot grinden och gårdsbyggnaderna bakom berget.

// Gårdsplanen med grus framför byggnaderna, norr om staketet.
constexpr float COURT_X0 = -46, COURT_X1 = 30, COURT_Z0 = -57, COURT_Z1 = -29;
// Gräsmattan runt boningshuset, öster om gårdsplanen.
constexpr float LAWN_X0 = 30, LAWN_X1 = 50, LAWN_Z0 = -57, LAWN_Z1 = -29;
// Det plana området: spelytan, gårdsplanen och lite till. Utanför börjar kullarna.
constexpr float FLAT_X0 = -58, FLAT_X1 = 60, FLAT_Z0 = -66, FLAT_Z1 = 32;

struct Building {
    const char* model;
    float x, z, yaw;
    float hx, hz; // halva storleken i x och z (för att hålla gräs och träd borta)
};
const Building BUILDINGS[] = {
    {"farm/barn", -26, -45, 0, 12.6f, 6.6f},
    {"farm/silo", -9, -48, 0, 3.2f, 3.4f},
    {"farm/shed", 8, -50, 0, 6.0f, 4.4f},
    {"farm/house", 38, -45, 0, 6.2f, 6.2f},
};

// Markkartan täcker MAP_SIZE meter från (MAP_X0, MAP_Z0).
constexpr int MAP_N = 512;
constexpr float MAP_X0 = -64, MAP_Z0 = -68, MAP_SIZE = 128;

float smooth(float e0, float e1, float x) {
    float t = Clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float frand(Rng& r, float a, float b) { return a + (float)r.unit() * (b - a); }

Matrix place(float x, float y, float z, float yaw, float s = 1.0f) {
    return MatrixMultiply(MatrixMultiply(MatrixScale(s, s, s), MatrixRotateY(yaw)), MatrixTranslate(x, y, z));
}

bool inRect(float x, float z, float x0, float x1, float z0, float z1, float margin = 0) {
    return x > x0 - margin && x < x1 + margin && z > z0 - margin && z < z1 + margin;
}

bool nearBuilding(float x, float z, float margin) {
    for (const Building& b : BUILDINGS)
        if (std::fabs(x - b.x) < b.hx + margin && std::fabs(z - b.z) < b.hz + margin) return true;
    return false;
}

// Hur långt utanför det plana området en punkt ligger.
float outsideFlat(float x, float z) {
    float dx = std::max({FLAT_X0 - x, 0.0f, x - FLAT_X1});
    float dz = std::max({FLAT_Z0 - z, 0.0f, z - FLAT_Z1});
    return std::sqrt(dx * dx + dz * dz);
}

// ------------------------------------------------------------ markkartan
float segDist(float px, float pz, float ax, float az, float bx, float bz) {
    float dx = bx - ax, dz = bz - az;
    float t = Clamp(((px - ax) * dx + (pz - az) * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
    float ex = px - (ax + dx * t), ez = pz - (az + dz * t);
    return std::sqrt(ex * ex + ez * ez);
}

// Vägarna över gårdsplanen, som sträckor. Hjulspåren går 0,9 m från mitten.
struct Seg { float ax, az, bx, bz; };
const Seg ROADS[] = {
    {0, -24, 0, -33},           // in genom grinden
    {0, -33, -6, -36.5f},       // böjen mot ladan
    {-6, -36.5f, -26, -36.5f},  // fram till ladans port
    {0, -33, 6, -40},           // till maskinhallen
    {6, -40, 6, -46},
    {-26, -36.5f, -41, -36.5f}, // förbi ladan mot balarna
    {0, -33, 22, -33},          // mot boningshuset
    {22, -33, 29, -37},
    {14.5f, -33, 17.5f, -28.6f}, // in i grusfickan vid gårdsståndet
    {24.5f, -28.6f, 26.5f, -34.4f},
};
float roadDist(float x, float z) {
    float d = 1e9f;
    for (const Seg& s : ROADS) d = std::min(d, segDist(x, z, s.ax, s.az, s.bx, s.bz));
    return d;
}
// Grusplanerna framför (och under) byggnaderna.
struct Apron { float x0, x1, z0, z1; };
const Apron APRONS[] = {
    {-44, -11, -52, -34}, // ladan och balarna
    {-13, 15, -55, -42},  // silon och maskinhallen
    {17, 25, -29.4f, -26.5f}, // grusfickan utanför gårdsståndet, där kunderna stannar
};

// r: upptrampad jord, g: grus. Kanterna bryts upp av brus.
void paintGround(Scenery& s, const PlaceDef& p) {
    const float pileR = p.pileRadius;
    s.groundData.assign((size_t)MAP_N * MAP_N * 4, 0);
    const float F = FENCE_HALF;
    for (int j = 0; j < MAP_N; j++)
        for (int i = 0; i < MAP_N; i++) {
            float x = MAP_X0 + (i + 0.5f) * MAP_SIZE / MAP_N;
            float z = MAP_Z0 + (j + 0.5f) * MAP_SIZE / MAP_N;
            float n1 = gfx::noise(3, x * 0.035f, z * 0.035f);
            float n2 = gfx::noise(1, x * 0.11f, z * 0.11f);
            float worn = 0, gravel = 0;
            bool yard = std::fabs(x) < F && std::fabs(z) < F;
            if (yard) {
                // Runt berget är marken upptrampad, och jorden går ut i fläckar.
                float rp = std::sqrt(x * x + z * z) + (n2 - 0.5f) * 2.5f;
                worn = 1.0f - smooth(pileR + 1.0f, pileR + 5.5f, rp);
                // Hjulspår och en stig från berget till grinden i norr.
                if (z < -pileR + 2.0f) {
                    float wob = (gfx::noise(0, 0.3f, z * 0.02f) - 0.5f) * 1.2f;
                    float ruts = std::max(1.0f - smooth(0.2f, 0.5f, std::fabs(x - wob - 0.9f)),
                                          1.0f - smooth(0.2f, 0.5f, std::fabs(x - wob + 0.9f)));
                    float path = 0.55f * (1.0f - smooth(1.0f, 2.2f, std::fabs(x - wob)));
                    worn = std::max(worn, std::max(ruts, path) * smooth(-pileR + 2.0f, -pileR - 1.0f, z));
                }
                // Slitna fläckar här och var, och en stig runt berget.
                worn = std::max(worn, smooth(0.66f, 0.8f, n1) * 0.7f);
                // En upptrampad stig från berget till gårdsståndet.
                {
                    float sl = std::sqrt(p.standX * p.standX + p.standZ * p.standZ);
                    float ux = p.standX / sl, uz = p.standZ / sl;
                    float wob = (gfx::noise(0, x * 0.05f, z * 0.05f) - 0.5f) * 1.4f;
                    float d = segDist(x, z, ux * (pileR + 1.0f), uz * (pileR + 1.0f), p.standX - 1.5f, p.standZ + 2.0f) + wob * 0.5f;
                    worn = std::max(worn, 0.75f * (1.0f - smooth(0.5f, 1.4f, d)));
                }
                float ring = std::fabs(std::sqrt(x * x + z * z) - (pileR + 8.0f) - (n2 - 0.5f) * 2.0f);
                worn = std::max(worn, (1.0f - smooth(0.35f, 1.0f, ring)) * 0.45f);
                // Närmast staketet får gräset vara i fred.
                worn *= smooth(0.6f, 3.0f, F - std::max(std::fabs(x), std::fabs(z)));
                // Grus framför och under gårdsståndet i hörnet.
                float gx = std::fabs(x - p.standX) - 3.4f, gz = std::fabs(z - (p.standZ + 0.8f)) - 2.0f;
                float gd = std::max(gx, gz) + (n2 - 0.5f) * 1.2f;
                gravel = std::max(gravel, 1.0f - smooth(-0.3f, 0.5f, gd));
            }
            // Genom grinden och ut på gårdsplanen.
            if (std::fabs(x) < 2.4f && z < -F + 3.0f && z > COURT_Z1 - 1.0f) {
                worn = std::max(worn, 1.0f - smooth(1.2f, 2.4f, std::fabs(x)));
                gravel = std::max(gravel, (1.0f - smooth(1.0f, 2.2f, std::fabs(x))) * smooth(-F + 1.5f, -F - 1.0f, z));
            }
            // Gårdsplanen: grus framför byggnaderna och grusvägar med hjulspår
            // från grinden. Gräs däremellan.
            float edge = (n2 - 0.5f) * 1.6f;
            float court = 0;
            for (const Apron& a : APRONS)
                if (inRect(x, z, a.x0 - edge, a.x1 + edge, a.z0 - edge, a.z1 + edge)) court = 1;
            float rd = roadDist(x, z) + edge * 0.6f;
            court = std::max(court, 1.0f - smooth(1.9f, 2.5f, rd));
            if (court > 0 && !yard) {
                gravel = std::max(gravel, court);
                worn = std::max(worn, smooth(0.62f, 0.8f, n1) * 0.45f);
                float d = roadDist(x, z);
                float rut = 1.0f - smooth(0.15f, 0.45f, std::fabs(d - 0.9f));
                worn = std::max(worn, std::max(rut * 0.9f, 0.3f * (1.0f - smooth(0.6f, 1.4f, d))));
            }
            // En grusgång från husets dörr till gårdsplanen.
            if (std::fabs(x - 38) < 0.8f && z > -41.0f && z < -36.0f) gravel = 1.0f;
            if (std::fabs(z + 37.0f) < 0.8f && x > COURT_X1 - 1 && x < 38.8f) gravel = 1.0f;
            // Slitet gräs runt husgrunderna.
            for (const Building& b : BUILDINGS) {
                float dx = std::max(0.0f, std::fabs(x - b.x) - b.hx), dz = std::max(0.0f, std::fabs(z - b.z) - b.hz);
                worn = std::max(worn, (1.0f - smooth(0.0f, 1.2f, std::sqrt(dx * dx + dz * dz))) * 0.7f);
            }
            size_t k = ((size_t)j * MAP_N + i) * 4;
            s.groundData[k + 0] = (unsigned char)std::lround(Clamp(worn, 0, 1) * 255);
            s.groundData[k + 1] = (unsigned char)std::lround(Clamp(gravel, 0, 1) * 255);
        }
    Image img{s.groundData.data(), MAP_N, MAP_N, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    s.groundMap = LoadTextureFromImage(img);
    SetTextureFilter(s.groundMap, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(s.groundMap, TEXTURE_WRAP_CLAMP);
    gfx::setGroundMap(s.groundMap, MAP_X0, MAP_Z0, MAP_SIZE);
}

// Kartans värde (0..1) i en kanal, med närmsta texel.
float groundAt(const Scenery& s, float x, float z, int ch) {
    int i = (int)std::floor((x - MAP_X0) / MAP_SIZE * MAP_N), j = (int)std::floor((z - MAP_Z0) / MAP_SIZE * MAP_N);
    if (i < 0 || j < 0 || i >= MAP_N || j >= MAP_N || s.groundData.empty()) return 0;
    return s.groundData[((size_t)j * MAP_N + i) * 4 + ch] / 255.0f;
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

// ------------------------------------------------------------ terräng
void buildTerrain(Scenery& s) {
    const int seg = 240;
    std::vector<float> radii;
    for (float r = 0; r < 40.0f; r += 1.0f) radii.push_back(r);
    for (float r = 40.0f; r < 470.0f; r *= 1.06f) radii.push_back(r);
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

// ------------------------------------------------------------ staketet
// Sektioner på 3 m runt spelytan, med slanorna på utsidan. Grinden står
// öppen mitt på norra sidan.
void buildFence(Builder& b) {
    const float F = FENCE_HALF;
    const int n = (int)std::lround(2 * F / 3.0f); // 17 sektioner per sida
    Rng r(4242);
    for (int side = 0; side < 4; side++)
        for (int k = 0; k < n; k++) {
            float t = -F + 1.5f + k * 3.0f;
            if (side == 1 && k == n / 2) continue; // grinden
            float x, z, yaw;
            switch (side) {
            case 0: x = t; z = F; yaw = 0; break;           // söder, slanorna mot +z
            case 1: x = t; z = -F; yaw = PI; break;         // norr
            case 2: x = F; z = t; yaw = PI / 2; break;      // öster
            default: x = -F; z = t; yaw = -PI / 2; break;   // väster
            }
            gfx::Inst in;
            in.x = x;
            in.z = z;
            in.y = 0;
            in.yaw = yaw + frand(r, -0.01f, 0.01f);
            in.scale = 1.0f;
            in.tint = frand(r, 0.3f, 0.7f);
            b.list(r.chance(0.5) ? "farm/fence" : "farm/fence_b", false).push_back(in);
        }
    // Grinden: gångjärnen vid östra stolpen, och den står öppen utåt.
    b.piece("farm/gate", place(1.5f, 0, -F, 100 * DEG2RAD));
}

// ------------------------------------------------------------ gården
void buildFarm(Builder& b) {
    for (const Building& bd : BUILDINGS) b.piece(bd.model, place(bd.x, 0, bd.z, bd.yaw));
    // Rundbalar vid ladans västra gavel: tre i botten och två ovanpå.
    for (int k = 0; k < 3; k++) b.piece("farm/bale", place(-42.5f, 0, -41.5f - k * 1.3f, 0));
    for (int k = 0; k < 2; k++) b.piece("farm/bale", place(-42.5f, 1.08f, -42.15f - k * 1.3f, 0));
    b.piece("farm/bale", place(-44.6f, 0, -48.5f, 0.6f));
    // Traktorn står i maskinhallen.
    b.piece("k-car/tractor", place(5.0f, 0.12f, -50.5f, 0, 1.6f));
}

// Runt gårdsståndet: vägskylten och brevlådan vid grusfickan utanför staketet,
// och blommor. Ståndet själv är en station i spelet.
void buildStandCorner(Builder& b, const PlaceDef& p) {
    const float F = FENCE_HALF;
    b.piece("farm/roadsign", place(p.standX - 5.4f, 0, -F - 0.9f, PI));
    b.piece("farm/mailbox", place(p.standX + 2.4f, 0, -F - 1.4f, PI));
    const float fl[][3] = {{p.standX - 6.0f, -F - 0.8f, 0.45f}, {p.standX - 2.8f, -F - 0.8f, 0.4f}, {F - 0.6f, p.standZ + 2.4f, 0.35f},
                           {F - 0.55f, p.standZ + 3.6f, 0.3f}, {p.standX - 3.6f, -F + 0.6f, 0.5f}};
    for (auto& f : fl) b.add("q-nature/Bush_Common_Flowers", f[0], f[1], f[0] * 1.7f, f[2], 0, 0.6f, 0.05f);
}

// ------------------------------------------------------------ växter
void buildNature(Builder& b, uint64_t seed, float pileR) {
    Rng r(seed);
    const float F = FENCE_HALF;
    Scenery& sc = b.s;
    struct P { float x, z, r; };
    std::vector<P> trees;
    auto free = [&](float x, float z, float minD) {
        for (auto& t : trees)
            if ((t.x - x) * (t.x - x) + (t.z - z) * (t.z - z) < minD * minD) return false;
        return true;
    };
    auto blocked = [&](float x, float z, float margin) {
        if (std::max(std::fabs(x), std::fabs(z)) < F + margin) return true;
        if (inRect(x, z, COURT_X0, COURT_X1, COURT_Z0, COURT_Z1, margin)) return true;
        return nearBuilding(x, z, margin);
    };
    // Skogen: tät utanför det plana området, glesare dungar närmare.
    const char* near[] = {"q-nature/CommonTree_1", "q-nature/CommonTree_2", "q-nature/CommonTree_3",
                          "q-nature/CommonTree_3", "q-nature/Pine_2", "q-nature/Pine_3"};
    const char* far[] = {"q-nature/CommonTree_5", "q-nature/Pine_5"};
    for (int i = 0; i < 9000 && trees.size() < 95; i++) {
        float x = frand(r, -110, 110), z = frand(r, -120, 95);
        float d = outsideFlat(x, z);
        if (blocked(x, z, 6.0f) || inRect(x, z, LAWN_X0, LAWN_X1, LAWN_Z0, LAWN_Z1, 2.0f)) continue;
        float dens = d > 0 ? 0.32f : 0.5f;
        if (gfx::noise(3, x * 0.02f, z * 0.02f) < dens) continue;
        if (d > 70.0f) continue;
        if (!free(x, z, 4.0f)) continue;
        trees.push_back({x, z, 4.0f});
        b.add(near[r.below(6)], x, z, frand(r, 0, 2 * PI), frand(r, 0.9f, 1.35f), 0, frand(r, 0.2f, 0.9f), 0.1f);
    }
    // Träd vid boningshuset.
    const float houseTrees[][3] = {{48.0f, -35.0f, 1.2f}, {47.0f, -55.0f, 1.0f}, {31.5f, -55.5f, 0.9f}};
    for (auto& t : houseTrees) {
        trees.push_back({t[0], t[1], 4.0f});
        b.add("q-nature/CommonTree_2", t[0], t[1], t[0], t[2], 0, 0.6f, 0.1f);
    }
    b.add("q-nature/CommonTree_1", -50.0f, -33.0f, 0.8f, 1.1f, 0, 0.6f, 0.1f);
    for (int i = 0; i < 6000 && trees.size() < 320; i++) {
        float a = frand(r, 0, 2 * PI), d = frand(r, 90.0f, 200.0f);
        float x = std::cos(a) * d, z = std::sin(a) * d - 15.0f;
        if (outsideFlat(x, z) < 25.0f) continue;
        if (gfx::noise(3, x * 0.012f, z * 0.012f) < 0.4f) continue;
        if (!free(x, z, 5.5f)) continue;
        trees.push_back({x, z, 5.5f});
        b.add(far[r.below(2)], x, z, frand(r, 0, 2 * PI), frand(r, 1.2f, 1.9f), 0, frand(r, 0.2f, 0.9f), 0.2f);
    }
    for (const char* m : far) {
        b.list(m, false);
        sc.batches[b.index[m]].far = true;
    }
    // Buskar längs staketet på utsidan och vid huset.
    for (int i = 0; i < 70; i++) {
        float t = frand(r, -F, F);
        int side = r.below(4);
        float off = F + frand(r, 1.0f, 4.0f);
        float x = side < 2 ? t : (side == 2 ? -off : off);
        float z = side < 2 ? (side == 0 ? -off : off) : t;
        if (side == 0 && std::fabs(x) < 6.0f) continue; // framför grinden
        if (side == 0 && x > 13.0f) continue;            // grusfickan vid ståndet
        if (inRect(x, z, COURT_X0, COURT_X1, COURT_Z0, COURT_Z1, 1.0f) || nearBuilding(x, z, 1.5f)) continue;
        b.add(r.chance(0.12) ? "q-nature/Bush_Common_Flowers" : "q-nature/Bush_Common", x, z, frand(r, 0, 2 * PI),
              frand(r, 0.5f, 0.9f), 0, frand(r, 0.2f, 0.9f), 0.05f);
    }
    for (int i = 0; i < 8; i++) {
        float x = frand(r, LAWN_X0 + 1, LAWN_X1 - 1), z = r.chance(0.5) ? -39.8f : -50.6f;
        if (std::fabs(x - 38) < 1.5f || nearBuilding(x, z, 0.2f)) continue;
        b.add("q-nature/Bush_Common_Flowers", x, z, frand(r, 0, 2 * PI), frand(r, 0.4f, 0.55f), 0, frand(r, 0.2f, 0.9f));
    }
    // Ormbunkar och svamp under träden, stenar här och var.
    for (auto& t : trees) {
        if (t.r > 4.5f) continue;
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
    }
    for (int i = 0; i < 30; i++) {
        float x = frand(r, -80, 80), z = frand(r, -85, 70);
        if (blocked(x, z, 2.0f) || inRect(x, z, LAWN_X0, LAWN_X1, LAWN_Z0, LAWN_Z1)) continue;
        const char* m[] = {"q-nature/Rock_Medium_1", "q-nature/Rock_Medium_2", "q-nature/Rock_Medium_3"};
        b.add(m[r.below(3)], x, z, frand(r, 0, 2 * PI), frand(r, 0.3f, 0.85f), 0, 0.5f, 0.15f);
    }

    // Gräs på spelytan: tuvor där marken inte är upptrampad. Tröskeln 0,001
    // gör att tuvorna under berget göms (shadern jämför med bergets radie).
    // Glest ute på ytan, tätare i en smal remsa längs staketet.
    for (int i = 0; i < 4000; i++) {
        float x = frand(r, -F + 0.2f, F - 0.2f), z = frand(r, -F + 0.2f, F - 0.2f);
        if (i % 4 == 0) { // remsan längs staketet
            float t = frand(r, -F + 0.2f, F - 0.2f), off = F - frand(r, 0.2f, 1.4f);
            int side = r.below(4);
            x = side < 2 ? t : (side == 2 ? -off : off);
            z = side < 2 ? (side == 0 ? -off : off) : t;
        }
        float worn = groundAt(sc, x, z, 0) + groundAt(sc, x, z, 1);
        if (worn > 0.15f + 0.25f * (float)r.unit()) continue;
        if (std::sqrt(x * x + z * z) < pileR + 0.3f) continue;
        float edge = std::max(std::fabs(x), std::fabs(z));
        bool tall = edge > F - 1.4f && r.chance(0.7);
        b.add(tall ? "farm/grass_tall" : "farm/grass", x, z, frand(r, 0, 2 * PI), frand(r, 0.55f, 1.0f), 0.001f,
              frand(r, 0.0f, 1.0f), 0, true);
    }
    for (int i = 0; i < 140; i++) {
        float x = frand(r, -F + 0.4f, F - 0.4f), z = frand(r, -F + 0.4f, F - 0.4f);
        if (groundAt(sc, x, z, 0) > 0.1f || std::max(std::fabs(x), std::fabs(z)) < F - 6.0f) continue;
        b.add(r.chance(0.5) ? "q-nature/Flower_3_Single" : "q-nature/Flower_4_Single", x, z, frand(r, 0, 2 * PI),
              frand(r, 0.16f, 0.24f), 0.001f, frand(r, 0.2f, 0.9f), 0, true);
    }
    // Ogräs i gruset, mest vid kanterna och där ingen kör.
    for (int i = 0; i < 900; i++) {
        float x = frand(r, COURT_X0, COURT_X1), z = frand(r, COURT_Z0, COURT_Z1);
        float g = groundAt(sc, x, z, 1);
        if (g < 0.3f || groundAt(sc, x, z, 0) > 0.25f || nearBuilding(x, z, 0.1f)) continue;
        // Tätare där gruset tar slut.
        if (r.unit() > 1.15f - g * 0.95f) continue;
        b.add("farm/grass", x, z, frand(r, 0, 2 * PI), frand(r, 0.5f, 0.9f), 0, frand(r, 0.4f, 1.0f));
    }
    // Gräsplättarna mellan grusvägarna.
    for (int i = 0; i < 1300; i++) {
        float x = frand(r, COURT_X0, COURT_X1 + 2), z = frand(r, COURT_Z0, -F - 0.3f);
        if (groundAt(sc, x, z, 1) > 0.15f || groundAt(sc, x, z, 0) > 0.3f || nearBuilding(x, z, 0.4f)) continue;
        bool tall = r.chance(0.3);
        b.add(tall ? "farm/grass_tall" : "farm/grass", x, z, frand(r, 0, 2 * PI), frand(r, 0.6f, 1.1f), 0,
              frand(r, 0.0f, 1.0f));
    }
    // Utanför: högt gräs längs staketet och en äng runt omkring.
    for (int i = 0; i < 5000; i++) {
        float x = frand(r, -70, 70), z = frand(r, -70, 60);
        float d = std::max(std::fabs(x), std::fabs(z));
        if (d < F + 0.25f) continue;
        // Tätast nära staketet, glesare längre ut.
        if (r.unit() > 1.15f - (d - F) / 45.0f && d > F + 2.0f) continue;
        if (groundAt(sc, x, z, 1) > 0.2f || groundAt(sc, x, z, 0) > 0.4f || nearBuilding(x, z, 0.3f)) continue;
        if (terrainHeight(x, z, b.half) > 0.5f && r.chance(0.5)) continue;
        bool lawn = inRect(x, z, LAWN_X0, LAWN_X1, LAWN_Z0, LAWN_Z1);
        bool tall = !lawn && (d < F + 1.5f || r.chance(0.45));
        b.add(tall ? "farm/grass_tall" : "farm/grass", x, z, frand(r, 0, 2 * PI), frand(r, 0.8f, 1.3f), 0,
              frand(r, 0.0f, 1.0f));
    }
    for (int c = 0; c < 30; c++) {
        float cx = frand(r, -60, 60), cz = frand(r, -65, 55);
        if (std::max(std::fabs(cx), std::fabs(cz)) < F + 2.0f || blocked(cx, cz, 2.0f)) continue;
        const char* m = r.chance(0.75) ? "q-nature/Flower_3_Group" : "q-nature/Flower_4_Group";
        for (int k = 0; k < 5; k++) {
            float x = cx + frand(r, -1.6f, 1.6f), z = cz + frand(r, -1.6f, 1.6f);
            if (std::max(std::fabs(x), std::fabs(z)) < F + 0.6f) continue;
            b.add(m, x, z, frand(r, 0, 2 * PI), frand(r, 0.22f, 0.34f), 0, frand(r, 0.2f, 0.9f));
        }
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

// Laddar upp en sats. Gårdens satser tar inte med det som står under en station.
void upload(SceneryBatch& b, const Game& g) {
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
float terrainHeight(float x, float z, float /*half*/) {
    float d = outsideFlat(x, z);
    if (d <= 0) return 0;
    float n1 = gfx::noise(0, x * 0.009f + 0.37f, z * 0.009f + 0.11f);
    float n2 = gfx::noise(1, x * 0.04f, z * 0.04f);
    float hills = smooth(0.0f, 45.0f, d) * (1.0f + std::max(0.0f, n1 - 0.25f) * 16.0f + (n2 - 0.5f) * 2.0f);
    float r = std::sqrt(x * x + z * z);
    float far = smooth(120.0f, 300.0f, r) * (12.0f + gfx::noise(0, x * 0.0035f + 0.5f, z * 0.0035f + 0.2f) * 70.0f);
    return (hills + far) * smooth(0.0f, 12.0f, d);
}

void sceneryInit(Scenery& s, const Game& g) {
    sceneryFree(s);
    const PlaceDef& p = placeOf(g);
    s.half = p.yardHalf;
    buildTerrain(s);
    paintGround(s, p);
    Builder b{s, s.half, {}};
    buildFarm(b);
    buildStandCorner(b, p);
    buildFence(b);
    buildNature(b, g.seed * 31 + 7, p.pileRadius);
    for (auto& bt : s.batches) upload(bt, g);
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
    if (s.groundMap.id) {
        gfx::setGroundMap(Texture2D{}, 0, 0, 0);
        UnloadTexture(s.groundMap);
    }
    s.groundMap = Texture2D{};
    s.groundData.clear();
}

void sceneryUpdate(Scenery& s, const Game& g, float /*clean*/) {
    unsigned h = hashStations(g);
    if (h == s.stationHash) return;
    s.stationHash = h;
    for (auto& b : s.batches)
        if (b.yard) upload(b, g);
}

void sceneryDraw(const Scenery& s) {
    if (s.terrainLoaded) gfx::drawGround(s.terrain);
    for (const auto& b : s.batches) gfx::batchDraw(b.gpu);
    for (const auto& p : s.pieces) assets::drawModel(*p.mi, p.world, p.tint);
}
