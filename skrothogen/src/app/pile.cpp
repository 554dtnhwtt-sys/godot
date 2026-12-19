#include "pile.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "app/assets.h"
#include "app/gfx.h"
#include "core/rng.h"
#include "raymath.h"
#include "rlgl.h"

const char* const PILE_FACTORY_DECOR[] = {"pipe-large-long", "pipe-large-bend", "pipe-large-valve", "cog-b", "cog-c",
                                          "box-wide", "piston-square", "screen-flat", "lever-double", "robot-arm-a"};
const int PILE_FACTORY_DECOR_COUNT = sizeof(PILE_FACTORY_DECOR) / sizeof(PILE_FACTORY_DECOR[0]);

namespace {

constexpr int RINGS = 44, SEGS = 150;
constexpr float EDGE = 1.2f;       // nätet går ut över foten och lite under marken
constexpr float TOE = 1.14f;       // där foten når marken
constexpr float TEX_METERS = 1.6f; // så många meter som texturen täcker
constexpr int SPILLED_POTATOES = 900;

// Rutnätet med potatisar (meter).
constexpr float CELL = 0.08f;         // en potatis per ruta och lager
constexpr int CHUNK = 16;             // rutor per bit och sida
constexpr float LAYER_D = 0.048f;     // lagrens tjocklek
constexpr float POTATO_SCALE = 1.25f; // potatisarna i berget är lite större än livs levande
constexpr float POTATO_H = 0.06f;     // modellens höjd vid skala 1
constexpr int GRID = 288;             // rutor per sida
constexpr float FIELD_HALF = GRID * CELL * 0.5f;
constexpr int NCHUNK = GRID / CHUNK;
constexpr float NEAR_FADE1 = 42.0f;   // som i shadern: längre bort syns bara texturen
constexpr float LOD_CLOSE = 2.5f;     // närmare än så ritas den finaste potatisen
constexpr float LOD_NEAR = 6.0f;      // och närmare än så den näst finaste
constexpr float MID_DIST = 7.0f;      // lagret under den översta ritas så här nära
constexpr float DEEP_DIST = 4.0f;     // och de två lagren under det så här nära
constexpr int DRAWN_LAYERS = 3;       // den översta och två lager under
constexpr int BUILD_BUDGET = 24;      // bitar som får byggas om per bild
constexpr int DIG_MAX = 6;            // så djupt ett hål blir (under ytnätets sänkning)

float smooth(float e0, float e1, float x) {
    float t = Clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Ojämn kant: radien varierar runt högen, med några utbuktningar.
float edgeWobble(float x, float z) {
    float a = std::atan2(z, x);
    float big = gfx::noise(1, 0.5f + std::cos(a) * 0.12f, 0.5f + std::sin(a) * 0.12f) - 0.5f;
    float small = gfx::noise(1, 0.3f + std::cos(a) * 0.4f, 0.7f + std::sin(a) * 0.4f) - 0.5f;
    return 1.0f + big * 0.2f + small * 0.06f;
}

// Mjukt maximum, så att foten och sluttningen möts utan skarp kant.
float smax(float a, float b, float k) { return 0.5f * (a + b + std::sqrt((a - b) * (a - b) + k * k)); }

uint32_t hash3(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a * 0x8da6b343u ^ b * 0xd8163841u ^ c * 0xcb1ab31fu;
    h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
    return h;
}
// Ett slumptal 0..1 ur en potatis hash och ett löpnummer.
float hf(uint32_t h, int k) { return (hash3(h, (uint32_t)k, 0x9e37u) & 0xffffffu) / 16777216.0f; }

// ------------------------------------------------------------ texturen
struct Px { float r, g, b; };

// Potatisar som ligger tätt, sedda uppifrån. Varje potatis är en kupol, och en
// potatis syns där den ligger högre än grannarna, så att de skär in i varandra
// som i en riktig hög. Alfa är höjden (0..1, ungefär 5 cm), som shadern gör om
// till relief. Ljuset bakas inte in, bara skuggan i springorna. Texturen
// upprepas sömlöst.
Texture2D makePotatoTexture(uint64_t seed) {
    const int N = 512;
    std::vector<Px> img((size_t)N * N);
    std::vector<float> top((size_t)N * N, 0.0f);
    sk::Rng r(seed);
    auto fr = [&](float a, float b) { return a + (float)r.unit() * (b - a); };
    // Mörk jord i springorna längst ner.
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float n = gfx::noise(2, x / (float)N, y / (float)N);
            img[(size_t)y * N + x] = {30 + 12 * n, 22 + 8 * n, 16 + 6 * n};
        }
    auto idx = [&](int x, int y) { return (size_t)(((y % N) + N) % N) * N + (size_t)(((x % N) + N) % N); };
    const float px = N / TEX_METERS; // pixlar per meter
    for (int i = 0; i < 2400; i++) {
        float cx = fr(0, N), cy = fr(0, N);
        float L = fr(0.075f, 0.115f) * POTATO_SCALE * px * 0.5f, W = L * fr(0.62f, 0.8f);
        float ang = fr(0, 2 * PI), ca = std::cos(ang), sa = std::sin(ang);
        // De flesta gyllenbruna, några jordiga och några ljusa.
        float pick = (float)r.unit();
        Px skin = {fr(144, 158), fr(114, 126), fr(78, 88)};
        if (pick < 0.25f) skin = {fr(114, 126), fr(90, 100), fr(62, 70)};
        else if (pick < 0.37f) skin = {fr(150, 162), fr(100, 110), fr(72, 80)}; // rödaktiga
        else if (pick > 0.92f) skin = {fr(166, 178), fr(138, 148), fr(98, 108)};
        float lift = fr(0.0f, 0.45f); // hur högt i högen potatisen ligger
        float dirtSeed = fr(0, 10);
        bool dirty = r.chance(0.35);
        int ext = (int)L + 2;
        for (int y = -ext; y <= ext; y++)
            for (int x = -ext; x <= ext; x++) {
                float lx = (x * ca + y * sa) / L, ly = (-x * sa + y * ca) / W;
                // Lite knölig kant.
                float wob = 1.0f + 0.08f * std::sin(std::atan2(ly, lx) * 3.0f + dirtSeed);
                float d = (lx * lx + ly * ly) * wob;
                if (d > 1.0f) continue;
                float dome = std::sqrt(1.0f - d);
                float hgt = lift + 0.55f * dome;
                size_t k = idx((int)cx + x, (int)cy + y);
                if (hgt <= top[k]) continue;
                top[k] = hgt;
                float spot = gfx::noise(1, (cx + x) / N * 4.0f, (cy + y) / N * 4.0f);
                Px c = {skin.r * (0.9f + 0.2f * spot), skin.g * (0.9f + 0.2f * spot), skin.b * (0.9f + 0.2f * spot)};
                // Jord som sitter kvar på skalet.
                if (dirty) {
                    float dn = gfx::noise(2, (cx + x) / N * 2.0f + dirtSeed, (cy + y) / N * 2.0f);
                    float m = smooth(0.5f, 0.75f, dn) * 0.7f;
                    c = {c.r + (96 - c.r) * m, c.g + (72 - c.g) * m, c.b + (50 - c.b) * m};
                }
                // Kanten mörknar lite mot springorna.
                float rim = 0.62f + 0.38f * std::min(1.0f, dome * 2.0f);
                img[k] = {c.r * rim, c.g * rim, c.b * rim};
            }
        // Några ögon.
        for (int e = 0; e < 3; e++) {
            float ex = fr(-0.6f, 0.6f) * L, ey = fr(-0.5f, 0.5f) * W;
            int bx = (int)(cx + ex * ca - ey * sa), by = (int)(cy + ex * sa + ey * ca);
            for (int oy = 0; oy < 2; oy++)
                for (int ox = 0; ox < 2; ox++) {
                    Px& d = img[idx(bx + ox, by + oy)];
                    d = {d.r * 0.62f, d.g * 0.56f, d.b * 0.5f};
                }
        }
    }
    // Skugga i springorna: mörkare där grannarna runt om ligger högre.
    std::vector<Px> out = img;
    const int DIRS = 8;
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float h0 = top[idx(x, y)], occ = 0;
            for (int dI = 0; dI < DIRS; dI++) {
                float a = dI * 2 * PI / DIRS;
                float best = 0;
                for (int k = 2; k <= 8; k += 2) {
                    float dh = top[idx(x + (int)std::lround(std::cos(a) * k), y + (int)std::lround(std::sin(a) * k))] - h0;
                    best = std::max(best, dh / (k * 0.06f));
                }
                occ += std::min(1.0f, best);
            }
            float f = 1.0f - 0.78f * occ / DIRS;
            Px& d = out[idx(x, y)];
            d = {d.r * f, d.g * f, d.b * f};
        }
    Image im = GenImageColor(N, N, BLACK);
    Color* o = (Color*)im.data;
    for (int i = 0; i < N * N; i++)
        o[i] = {(unsigned char)Clamp(out[i].r, 0, 255), (unsigned char)Clamp(out[i].g, 0, 255),
                (unsigned char)Clamp(out[i].b, 0, 255), (unsigned char)std::lround(Clamp(top[i], 0, 1) * 255)};
    ImageMipmaps(&im);
    Texture2D t = LoadTextureFromImage(im);
    UnloadImage(im);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_8X);
    SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    return t;
}

// Gropar och klumpar i högen (enhetsmått). Positivt är en klump.
float lumps(float x, float z) {
    float big = gfx::noise(3, x * 0.35f + 0.21f, z * 0.35f + 0.63f) - 0.5f;
    float mid = gfx::noise(1, x * 0.5f + 0.4f, z * 0.5f + 0.1f) - 0.5f;
    float fine = gfx::noise(1, x * 1.1f + 0.7f, z * 1.1f + 0.3f) - 0.5f;
    return big * 0.1f + mid * 0.05f + fine * 0.018f;
}

// Rännor där potatisar rasat ner längs sidan (positivt), och ryggar emellan.
float gullies(float x, float z, float d) {
    float a = std::atan2(z, x);
    float wig = (gfx::noise(3, x * 0.4f + 0.1f, z * 0.4f + 0.8f) - 0.5f) * 0.6f; // rännorna slingrar lite
    float gn = gfx::noise(0, 0.5f + std::cos(a + wig) * 0.42f, 0.5f + std::sin(a + wig) * 0.42f);
    float g = smooth(0.55f, 0.78f, gn) - smooth(0.2f, 0.4f, 1.0f - gn) * 0.6f;
    return g * smooth(0.18f, 0.5f, d) * (1.0f - smooth(0.82f, 1.02f, d));
}

} // namespace

namespace {
// Berget är flera lass som tippats ovanpå varandra: ett stort och några
// mindre som flyter ihop med det. Varje lass är en kon med rundad topp
// (enhetsmått: centrum, höjd och radie). Inget når längre ut än ungefär 1.
struct Load { float x, z, h, r; };
constexpr Load LOADS[] = {
    {0.05f, -0.03f, 1.0f, 1.0f},
    {0.36f, 0.24f, 0.80f, 0.66f},
    {-0.37f, 0.22f, 0.70f, 0.60f},
    {-0.16f, -0.42f, 0.76f, 0.59f},
    {0.33f, -0.33f, 0.60f, 0.55f},
    {-0.05f, 0.47f, 0.56f, 0.53f},
};

float cone(float d, float k) { return 1.0f - (std::sqrt(d * d + k * k) - k) / (std::sqrt(1.0f + k * k) - k); }
} // namespace

float pileUnitHeight(float x, float z) {
    float w = edgeWobble(x, z);
    float d = std::sqrt(x * x + z * z) / w;
    float ux = x / w, uz = z / w;
    float h = -1.0f;
    for (const Load& L : LOADS) {
        float dl = std::sqrt((ux - L.x) * (ux - L.x) + (uz - L.z) * (uz - L.z)) / L.r;
        float hl = L.h * cone(dl, 0.17f);
        h = h < -0.5f ? hl : smax(h, hl, 0.07f);
    }
    float inner = smooth(0.0f, 0.14f, d + 0.06f) * (1.0f - smooth(0.78f, 1.0f, d));
    h += lumps(x, z) * inner - gullies(x, z, d) * 0.045f;
    // Foten: potatisar som rullat ut och ligger flackt runt högen.
    float toe = 0.07f * (1.0f - smooth(0.8f, TOE, d)) + lumps(x * 2.0f, z * 2.0f) * 0.12f * (1.0f - smooth(0.9f, TOE, d));
    h = smax(h, toe, 0.04f);
    if (d > TOE) h = -0.02f * smooth(TOE, EDGE, d);
    return h;
}

float pileScale(float shell) { return std::max(0.0f, shell - 0.06f); }

void pileInit(PileLook& p, uint64_t seed) {
    pileFree(p);
    // Enhetshögen som ett polärt nät, lite tätare ytterst.
    int vn = SEGS + 1;
    Mesh m{};
    m.vertexCount = (RINGS + 1) * vn;
    m.triangleCount = RINGS * SEGS * 2;
    m.vertices = (float*)RL_CALLOC(m.vertexCount * 3, sizeof(float));
    m.normals = (float*)RL_CALLOC(m.vertexCount * 3, sizeof(float));
    m.texcoords = (float*)RL_CALLOC(m.vertexCount * 2, sizeof(float));
    m.colors = (unsigned char*)RL_CALLOC(m.vertexCount * 4, 1);
    m.indices = (unsigned short*)RL_CALLOC(m.triangleCount * 3, sizeof(unsigned short));
    p.unit.resize(m.vertexCount);
    for (int j = 0; j <= RINGS; j++)
        for (int i = 0; i < vn; i++) {
            float t = (float)j / RINGS;
            float d = EDGE * (t * (1.25f - 0.25f * t));
            float a = (float)i / SEGS * 2 * PI;
            float x = std::cos(a) * d, z = std::sin(a) * d;
            float w = edgeWobble(x, z);
            x *= w;
            z *= w;
            float y = pileUnitHeight(x, z);
            int v = j * vn + i;
            p.unit[v] = {x, y, z};
            m.vertices[v * 3 + 0] = x;
            m.vertices[v * 3 + 1] = y;
            m.vertices[v * 3 + 2] = z;
            float e = 0.01f;
            float hx = pileUnitHeight(x + e, z) - pileUnitHeight(x - e, z);
            float hz = pileUnitHeight(x, z + e) - pileUnitHeight(x, z - e);
            Vector3 n = Vector3Normalize({-hx, 2 * e, -hz});
            m.normals[v * 3 + 0] = n.x;
            m.normals[v * 3 + 1] = n.y;
            m.normals[v * 3 + 2] = n.z;
            // Mörkare i gropar och rännor, och nere vid marken.
            float cav = lumps(x, z) * 3.0f - gullies(x, z, d) * 0.3f;
            float ao = Clamp(0.86f + cav, 0.55f, 1.0f) * (0.62f + 0.38f * smooth(TOE, 0.7f, d));
            unsigned char c = (unsigned char)(255 * ao);
            m.colors[v * 4 + 0] = c;
            m.colors[v * 4 + 1] = c;
            m.colors[v * 4 + 2] = c;
            m.colors[v * 4 + 3] = 255;
        }
    int k = 0;
    for (int j = 0; j < RINGS; j++)
        for (int i = 0; i < SEGS; i++) {
            unsigned short a = (unsigned short)(j * vn + i), b = (unsigned short)(j * vn + i + 1);
            unsigned short c = (unsigned short)((j + 1) * vn + i), d = (unsigned short)((j + 1) * vn + i + 1);
            m.indices[k++] = a; m.indices[k++] = b; m.indices[k++] = c;
            m.indices[k++] = b; m.indices[k++] = d; m.indices[k++] = c;
        }
    UploadMesh(&m, true);
    p.mesh = m;
    p.loaded = true;
    p.uvScale = -1;
    p.tex = makePotatoTexture(seed ^ 0x5eed);

    p.seed = (uint32_t)(seed ^ (seed >> 32));
    p.dig.assign((size_t)GRID * GRID, 0);
    p.chunks.assign((size_t)NCHUNK * NCHUNK, PotatoChunk{});
    p.sxz = p.sy = 0;

    // Lösa potatisar som rullat ut runt foten.
    sk::Rng r(seed ^ 0x707a70);
    p.loose.clear();
    for (int i = 0; i < SPILLED_POTATOES; i++) {
        LoosePotato lp;
        float a = (float)r.unit() * 2 * PI;
        float d = 0.98f + std::pow((float)r.unit(), 2.2f) * 0.38f;
        lp.x = std::cos(a) * d;
        lp.z = std::sin(a) * d;
        float w = edgeWobble(lp.x, lp.z);
        lp.x *= w;
        lp.z *= w;
        lp.yaw = (float)r.unit() * 2 * PI;
        lp.scale = (0.85f + 0.4f * (float)r.unit()) * POTATO_SCALE;
        lp.tint = (float)r.unit();
        p.loose.push_back(lp);
    }
    p.looseScale = -1;
}

void pileFree(PileLook& p) {
    if (p.loaded) {
        UnloadMesh(p.mesh);
        UnloadTexture(p.tex);
    }
    for (auto& c : p.chunks) gfx::batchFree(c.buf);
    gfx::batchFree(p.looseBuf);
    p.loaded = false;
    p.mesh = Mesh{};
    p.unit.clear();
    p.loose.clear();
    p.chunks.clear();
    p.dig.clear();
    p.looseScale = -1;
}

// ------------------------------------------------------------ potatisarna i rutnätet
namespace {

float surfaceY(const PileLook& p, float x, float z) { return pileUnitHeight(x / p.sxz, z / p.sxz) * p.sy; }
int cellOf(float v) { return (int)std::floor((v + FIELD_HALF) / CELL); }
float cellMid(int i) { return -FIELD_HALF + (i + 0.5f) * CELL; }

// Ytans lutning vid en ruta.
Vector3 surfaceNormal(const PileLook& p, float x, float z) {
    const float e = 0.12f;
    float hx = surfaceY(p, x + e, z) - surfaceY(p, x - e, z);
    float hz = surfaceY(p, x, z + e) - surfaceY(p, x, z - e);
    return Vector3Normalize({-hx, 2 * e, -hz});
}

// En potatis i ruta (i, j) och lager `layer`, räknad ur rutan, lagret och
// högens frö. Ger false om den ligger under marken.
// `rise` (0..1) säger hur högt den ligger: 0 är nedsjunken mellan grannarna
// och 1 ligger ovanpå dem.
bool potatoAt(const PileLook& p, int i, int j, int layer, float s0, Vector3 n, gfx::Inst& in, float* rise = nullptr) {
    uint32_t h = hash3((uint32_t)i, (uint32_t)j, (uint32_t)layer ^ p.seed);
    float cx = cellMid(i), cz = cellMid(j);
    float x = cx + (hf(h, 0) - 0.5f) * CELL * 0.95f, z = cz + (hf(h, 1) - 0.5f) * CELL * 0.95f;
    float sc = (0.8f + 0.42f * hf(h, 2)) * POTATO_SCALE;
    // Ytan som ett plan genom rutans mitt. Varje lager ligger lite under det
    // förra, och potatisarna sticker upp olika mycket, så att de ser ut att
    // ligga på varandra.
    float r = hf(h, 7);
    r = r * r * (3.0f - 2.0f * r);
    float y = s0 - ((x - cx) * n.x + (z - cz) * n.z) / n.y - layer * LAYER_D - POTATO_H * sc * (0.66f - 0.5f * r);
    if (y < -0.035f) return false;
    if (rise) *rise = r;
    // Den som ligger högt lutar mer, som om den rullat upp på grannarna.
    float tilt = 0.75f + 0.5f * r;
    Vector3 up = Vector3Normalize({n.x + (hf(h, 3) - 0.5f) * tilt, n.y, n.z + (hf(h, 4) - 0.5f) * tilt});
    in.x = x;
    in.y = y;
    in.z = z;
    in.yaw = hf(h, 5) * 2 * PI;
    in.scale = sc;
    in.threshold = up.x; // MAT_TUBER läser normalen härifrån
    in.phase = up.z;
    in.tint = hf(h, 6);
    return true;
}

int digAt(const PileLook& p, int i, int j) {
    if (i < 0 || j < 0 || i >= GRID || j >= GRID) return 0;
    return p.dig[(size_t)j * GRID + i];
}

// Hur mycket grannarna skuggar en potatis på djupet d (i lager): mer ju
// djupare den ligger under potatisarna runt om, och mer för den som ligger
// lågt i sitt lager (`rise` nära 0). `k` är lagret räknat från ytan. Ger 0-15.
int occlusionLevel(const PileLook& p, int i, int j, int d, int k, float rise) {
    float s = 0;
    for (int dj = -2; dj <= 2; dj++)
        for (int di = -2; di <= 2; di++) {
            if (di == 0 && dj == 0) continue;
            float w = (std::abs(di) <= 1 && std::abs(dj) <= 1) ? 1.0f : 0.5f;
            s += w * (float)std::max(0, d - digAt(p, i + di, j + dj));
        }
    float occ = s / 16.0f * 0.55f + (1.0f - rise) * 0.22f + k * 0.26f;
    return (int)std::lround(std::min(1.0f, occ) * 15.0f);
}

void buildChunk(PileLook& p, int ci, int cj) {
    PotatoChunk& ch = p.chunks[(size_t)cj * NCHUNK + ci];
    ch.dirty = false;
    static std::vector<gfx::Inst> top, mid, deep;
    top.clear();
    mid.clear();
    deep.clear();
    Vector3 sum{}, nsum{};
    float ymin = 1e9f, ymax = -1e9f;
    for (int j = cj * CHUNK; j < (cj + 1) * CHUNK; j++)
        for (int i = ci * CHUNK; i < (ci + 1) * CHUNK; i++) {
            float cx = cellMid(i), cz = cellMid(j);
            float s0 = surfaceY(p, cx, cz);
            if (s0 < -0.01f) continue;
            Vector3 n = surfaceNormal(p, cx, cz);
            int L = p.dig[(size_t)j * GRID + i];
            for (int k = 0; k < DRAWN_LAYERS; k++) {
                gfx::Inst in;
                float rise = 0;
                if (!potatoAt(p, i, j, L + k, s0, n, in, &rise)) continue;
                in.tint += (float)occlusionLevel(p, i, j, L + k, k, rise); // läses i MAT_TUBER
                if (k == 0) {
                    top.push_back(in);
                    sum = Vector3Add(sum, {in.x, in.y, in.z});
                    nsum = Vector3Add(nsum, n);
                    ymin = std::min(ymin, in.y);
                    ymax = std::max(ymax, in.y);
                } else if (k == 1) {
                    mid.push_back(in);
                } else {
                    deep.push_back(in);
                }
            }
        }
    ch.top = (int)top.size();
    ch.mid = (int)mid.size();
    ch.deep = (int)deep.size();
    ch.empty = ch.top + ch.mid + ch.deep == 0;
    if (ch.empty) return;
    top.insert(top.end(), mid.begin(), mid.end());
    top.insert(top.end(), deep.begin(), deep.end());
    gfx::instUpload(ch.buf, top);
    ch.buf.castShadow = false;
    if (ch.top > 0) {
        ch.center = Vector3Scale(sum, 1.0f / ch.top);
        ch.normal = Vector3Normalize(nsum);
        ch.radius = CHUNK * CELL * 0.75f + (ymax - ymin) * 0.5f + 0.1f;
    }
}

} // namespace

void pileDraw(PileLook& p, float shell, float R, float H, const Camera3D& cam) {
    if (!p.loaded) return;
    float s = pileScale(shell);
    if (s < 0.02f) return;
    float sxz = s * R + 0.2f, sy = s * H;
    static const std::string closeName = "farm/potato", nearName = "farm/potato_lo", midName = "farm/potato_vlo";
    const ModelInfo& closeM = assets::env(closeName);
    const ModelInfo& nearM = assets::env(nearName);
    const ModelInfo& midM = assets::env(midName);
    if (!gfx::shadowPass()) {
        // Högen har ändrat storlek: alla bitar byggs om, de närmaste först.
        if (std::fabs(sxz - p.sxz) > 0.0005f || std::fabs(sy - p.sy) > 0.0005f) {
            p.sxz = sxz;
            p.sy = sy;
            for (int cj = 0; cj < NCHUNK; cj++)
                for (int ci = 0; ci < NCHUNK; ci++) {
                    PotatoChunk& ch = p.chunks[(size_t)cj * NCHUNK + ci];
                    ch.dirty = true;
                    float cx = cellMid(ci * CHUNK) + (CHUNK - 1) * CELL * 0.5f;
                    float cz = cellMid(cj * CHUNK) + (CHUNK - 1) * CELL * 0.5f;
                    if (ch.top == 0) ch.center = {cx, std::max(0.0f, surfaceY(p, cx, cz)), cz};
                }
        }
        // Texturen ska ha samma storlek i meter hur stor högen än är. Sluttningen
        // sträcks ut lika mycket åt båda hållen (utåt och runt om).
        if (std::fabs(sxz - p.uvScale) > 0.01f) {
            float slant = std::sqrt(1.0f + (sy / sxz) * (sy / sxz));
            float k = sxz * std::sqrt(slant) / TEX_METERS;
            for (size_t v = 0; v < p.unit.size(); v++) {
                p.mesh.texcoords[v * 2 + 0] = p.unit[v].x * k;
                p.mesh.texcoords[v * 2 + 1] = p.unit[v].z * k;
            }
            UpdateMeshBuffer(p.mesh, 1, p.mesh.texcoords, (int)(p.unit.size() * 2 * sizeof(float)), 0);
            p.uvScale = sxz;
        }
        // De lösa potatisarna flyttas med när högen krymper.
        if (std::fabs(sxz - p.looseScale) > 0.02f) {
            std::vector<gfx::Inst> inst;
            inst.reserve(p.loose.size());
            for (const LoosePotato& lp : p.loose) {
                gfx::Inst in;
                in.x = lp.x * sxz;
                in.z = lp.z * sxz;
                in.y = std::max(0.0f, pileUnitHeight(lp.x, lp.z) * sy) - 0.004f;
                in.yaw = lp.yaw;
                in.scale = lp.scale;
                in.tint = lp.tint;
                inst.push_back(in);
            }
            gfx::instUpload(p.looseBuf, inst);
            p.looseBuf.castShadow = false;
            p.looseScale = sxz;
        }
    }
    static gfx::MatParams mat;
    mat.kind = gfx::MAT_PILE;
    gfx::drawMesh(p.mesh, p.tex, WHITE, MatrixScale(sxz, sy, sxz), mat);
    if (gfx::shadowPass() || !closeM.ok || !nearM.ok || !midM.ok) return;
    gfx::instDraw(p.looseBuf, nearM.model, nearM.mats, 0, p.looseBuf.count);
    if (p.tuberMats.empty()) {
        p.tuberMats = nearM.mats;
        for (auto& m : p.tuberMats) m.kind = gfx::MAT_TUBER;
    }

    // Bitarna som syns: nära nog, framför kameran och inte på andra sidan
    // högen. De närmaste byggs om först.
    Vector3 eye = cam.position;
    Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    struct Cand { int idx; float d; };
    static std::vector<Cand> cand;
    cand.clear();
    for (int c = 0; c < NCHUNK * NCHUNK; c++) {
        const PotatoChunk& ch = p.chunks[c];
        if (ch.empty && !ch.dirty) continue;
        Vector3 to = Vector3Subtract(ch.center, eye);
        float len = Vector3Length(to);
        float d = len - ch.radius;
        if (d > NEAR_FADE1) continue;
        if (len > ch.radius) {
            Vector3 dir = Vector3Scale(to, 1.0f / len);
            float spread = std::asin(std::min(1.0f, ch.radius / len));
            if (Vector3DotProduct(dir, fwd) < std::cos(std::min(PI, 62.0f * DEG2RAD + spread))) continue;
            if (ch.top > 0 && Vector3DotProduct(ch.normal, dir) > 0.6f) continue;
        }
        cand.push_back({c, d});
    }
    std::sort(cand.begin(), cand.end(), [](const Cand& a, const Cand& b) { return a.d < b.d; });
    int budget = BUILD_BUDGET;
    int drawn = 0;
    for (const Cand& cd : cand) {
        PotatoChunk& ch = p.chunks[cd.idx];
        if (ch.dirty) {
            bool never = ch.buf.vbo == 0;
            if (budget > 0 || never) {
                buildChunk(p, cd.idx % NCHUNK, cd.idx / NCHUNK);
                budget--;
            }
        }
        if (ch.empty) continue;
        const ModelInfo& m = cd.d < LOD_CLOSE ? closeM : cd.d < LOD_NEAR ? nearM : midM;
        gfx::instDraw(ch.buf, m.model, p.tuberMats, 0, ch.top);
        drawn += ch.top;
        if (cd.d < MID_DIST && ch.mid > 0) {
            gfx::instDraw(ch.buf, cd.d < DEEP_DIST ? nearM.model : midM.model, p.tuberMats, ch.top, ch.mid);
            drawn += ch.mid;
        }
        if (cd.d < DEEP_DIST && ch.deep > 0) {
            gfx::instDraw(ch.buf, midM.model, p.tuberMats, ch.top + ch.mid, ch.deep);
            drawn += ch.deep;
        }
    }
    p.drawnPotatoes = drawn;
}

bool pileRaycast(const PileLook& p, Vector3 from, Vector3 dir, float maxDist, Vector3& hit) {
    if (!p.loaded || p.sxz <= 0) return false;
    auto inside = [&](float t) {
        Vector3 q = Vector3Add(from, Vector3Scale(dir, t));
        float s0 = surfaceY(p, q.x, q.z);
        if (s0 < 0.01f) return false;
        int i = cellOf(q.x), j = cellOf(q.z);
        float dug = 0;
        if (i >= 0 && j >= 0 && i < GRID && j < GRID) dug = p.dig[(size_t)j * GRID + i] * LAYER_D;
        return q.y <= s0 - dug + 0.02f;
    };
    float prev = 0;
    for (float t = 0; t <= maxDist; t += 0.04f) {
        if (inside(t)) {
            float a = prev, b = t;
            for (int k = 0; k < 10; k++) {
                float m = 0.5f * (a + b);
                if (inside(m)) b = m;
                else a = m;
            }
            hit = Vector3Add(from, Vector3Scale(dir, b));
            return true;
        }
        prev = t;
    }
    return false;
}

void pileDig(PileLook& p, Vector3 at) {
    if (!p.loaded || p.sxz <= 0) return;
    // Den översta potatis vars mitt ligger närmast punkten, bland rutorna runt om.
    int ci = cellOf(at.x), cj = cellOf(at.z);
    int bi = -1, bj = -1;
    float best = 1e9f;
    for (int j = cj - 1; j <= cj + 1; j++)
        for (int i = ci - 1; i <= ci + 1; i++) {
            if (i < 0 || j < 0 || i >= GRID || j >= GRID) continue;
            float cx = cellMid(i), cz = cellMid(j);
            float s0 = surfaceY(p, cx, cz);
            if (s0 < -0.01f) continue;
            gfx::Inst in;
            if (!potatoAt(p, i, j, p.dig[(size_t)j * GRID + i], s0, surfaceNormal(p, cx, cz), in)) continue;
            float d = Vector3Distance({in.x, in.y + 0.03f * in.scale, in.z}, at);
            if (d < best) {
                best = d;
                bi = i;
                bj = j;
            }
        }
    if (bi < 0) return;
    // Potatisarna rullar ner i hålet. Ligger rutan redan lägre än en granne
    // rullar grannens potatis ner, så det är grannens som försvinner. Hålet
    // blir en grop med sluttande kanter (högst ett lager per ruta).
    for (int step = 0; step < 64; step++) {
        int L = digAt(p, bi, bj), ni = -1, nj = -1, lmin = L;
        float nd = 1e9f;
        for (int j = bj - 1; j <= bj + 1; j++)
            for (int i = bi - 1; i <= bi + 1; i++) {
                if ((i == bi && j == bj) || i < 0 || j < 0 || i >= GRID || j >= GRID) continue;
                int Ln = digAt(p, i, j);
                if (Ln > lmin) continue;
                float cx = cellMid(i), cz = cellMid(j);
                float s0 = surfaceY(p, cx, cz);
                gfx::Inst in;
                if (s0 < -0.01f || !potatoAt(p, i, j, Ln, s0, surfaceNormal(p, cx, cz), in)) continue;
                float d = (cx - at.x) * (cx - at.x) + (cz - at.z) * (cz - at.z);
                if (Ln < lmin || d < nd) {
                    lmin = Ln;
                    nd = d;
                    ni = i;
                    nj = j;
                }
            }
        if (ni < 0 || lmin >= L) break;
        bi = ni;
        bj = nj;
    }
    uint8_t& L = p.dig[(size_t)bj * GRID + bi];
    if (L >= DIG_MAX) return;
    L++;
    // Skuggan når två rutor bort, så bitarna runt om byggs också om.
    for (int j = bj - 2; j <= bj + 2; j++)
        for (int i = bi - 2; i <= bi + 2; i++)
            if (i >= 0 && j >= 0 && i < GRID && j < GRID) p.chunks[(size_t)(j / CHUNK) * NCHUNK + i / CHUNK].dirty = true;
}
