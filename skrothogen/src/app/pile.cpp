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
    p.topSeed.assign((size_t)GRID * GRID, 0);
    p.surf.assign((size_t)GRID * GRID, CellSurf{});
    p.surfVer = 1;
    p.fx.clear();
    p.fxAt.assign((size_t)GRID * GRID, -1);
    p.clock = 0;
    p.picks = 0;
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
    gfx::batchFree(p.fxBuf);
    p.loaded = false;
    p.mesh = Mesh{};
    p.unit.clear();
    p.loose.clear();
    p.chunks.clear();
    p.dig.clear();
    p.topSeed.clear();
    p.surf.clear();
    p.fx.clear();
    p.fxAt.clear();
    p.looseScale = -1;
}

// ------------------------------------------------------------ potatisarna i rutnätet
namespace {

// Hur potatisarna ligger på varandra.
constexpr int STACK = 3;              // lager under den översta som vilar på varandra; djupare ligger de efter ytan
constexpr float RC = 0.033f;          // en potatis radie i sidled när de ligger an mot varandra (per skala)
constexpr float RV = 0.024f;          // och i höjdled
constexpr float FLOOR_LIFT = -0.03f;  // var en potatis ligger utan stöd, räknat från sitt lager (per skala)
constexpr float DEEP_LIFT = -0.008f;   // där de djupaste ligger (per skala)
constexpr int STACK_BORDER = 4;       // rutor runt en bit som räknas med
// Ras.
constexpr float UPHILL = 0.025f;      // en granne så här mycket högre ligger uppför
constexpr int SLIDE_MAX = 12;         // så långt uppifrån (i rutor) en potatis kan rasa
constexpr float SLIDE_GO_ON = 0.8f;   // chansen att raset når en ruta längre upp
constexpr float CENTER = 0.03f;       // potatisens mitt över modellens botten (per skala)

float surfaceY(const PileLook& p, float x, float z) { return pileUnitHeight(x / p.sxz, z / p.sxz) * p.sy; }
int cellOf(float v) { return (int)std::floor((v + FIELD_HALF) / CELL); }
float cellMid(int i) { return -FIELD_HALF + (i + 0.5f) * CELL; }
bool inGrid(int i, int j) { return i >= 0 && j >= 0 && i < GRID && j < GRID; }
size_t cellIdx(int i, int j) { return (size_t)j * GRID + (size_t)i; }

// Ytan vid en ruta, sparad tills högen byter storlek.
const CellSurf& surfAt(const PileLook& p, int i, int j) {
    static const CellSurf outside = {-1.0f, {0, 1, 0}, 0};
    if (!inGrid(i, j)) return outside;
    CellSurf& s = p.surf[cellIdx(i, j)];
    if (s.ver != p.surfVer) {
        float cx = cellMid(i), cz = cellMid(j);
        const float e = 0.12f;
        s.s0 = surfaceY(p, cx, cz);
        float hx = surfaceY(p, cx + e, cz) - surfaceY(p, cx - e, cz);
        float hz = surfaceY(p, cx, cz + e) - surfaceY(p, cx, cz - e);
        s.n = Vector3Normalize({-hx, 2 * e, -hz});
        s.ver = p.surfVer;
    }
    return s;
}
bool inPile(const PileLook& p, int i, int j) { return surfAt(p, i, j).s0 >= -0.01f; }

int digAt(const PileLook& p, int i, int j) { return inGrid(i, j) ? p.dig[cellIdx(i, j)] : 0; }

// Fröet för potatisen i ruta (i, j) och lager a. Den översta kan ha rullat dit
// från en annan ruta och har då kvar sitt frö.
uint32_t seedOf(const PileLook& p, int i, int j, int a) {
    if (inGrid(i, j) && a == p.dig[cellIdx(i, j)] && p.topSeed[cellIdx(i, j)] != 0) return p.topSeed[cellIdx(i, j)];
    uint32_t h = hash3((uint32_t)i, (uint32_t)j, (uint32_t)a ^ p.seed);
    return h ? h : 1u;
}

// Hur en potatis ser ut: läget i rutan, storlek, vridning, lutning och nyans.
struct Look { float x, z, sc, yaw, tint, tx, tz; };
Look lookOf(const PileLook& p, int i, int j, int a) {
    uint32_t h = seedOf(p, i, j, a);
    Look L;
    L.x = cellMid(i) + (hf(h, 0) - 0.5f) * CELL * 0.95f;
    L.z = cellMid(j) + (hf(h, 1) - 0.5f) * CELL * 0.95f;
    L.sc = (0.8f + 0.42f * hf(h, 2)) * POTATO_SCALE;
    L.tx = (hf(h, 3) - 0.5f) * 0.55f;
    L.tz = (hf(h, 4) - 0.5f) * 0.55f;
    L.yaw = hf(h, 5) * 2 * PI;
    L.tint = hf(h, 6);
    return L;
}

// Var potatisarna ligger när de vilar på varandra. Varje potatis faller rakt
// ner (längs ytans normal) tills den når en potatis i lagret under, i sin
// egen ruta eller hos grannarna, eller sitt golv. Höjden räknas som mitten
// över rutans plan. Svaren sparas för ett område med rutor.
class Stack {
public:
    Stack(const PileLook& p, int i0, int j0, int i1, int j1)
        : p_(p), i0_(i0), j0_(j0), w_(i1 - i0 + 1), h_(j1 - j0 + 1),
          memo_((size_t)w_ * h_ * STACK, std::nanf("")) {}

    float rel(int i, int j, int a) {
        int r = a - digAt(p_, i, j);
        Look L = lookOf(p_, i, j, a);
        float floor = -a * LAYER_D + FLOOR_LIFT * L.sc;
        bool inside = i >= i0_ && j >= j0_ && i < i0_ + w_ && j < j0_ + h_;
        if (r < 0 || r >= STACK || !inside) return -a * LAYER_D + DEEP_LIFT * L.sc;
        float& m = memo_[((size_t)(j - j0_) * w_ + (size_t)(i - i0_)) * STACK + (size_t)r];
        if (!std::isnan(m)) return m;
        const CellSurf& S = surfAt(p_, i, j);
        float best = floor;
        for (int dj = -1; dj <= 1; dj++)
            for (int di = -1; di <= 1; di++) {
                int ni = i + di, nj = j + dj;
                if (!inPile(p_, ni, nj)) continue;
                int as = std::max(a + 1, digAt(p_, ni, nj));
                Look Ls = lookOf(p_, ni, nj, as);
                float dx = Ls.x - L.x, dz = Ls.z - L.z;
                float along = (S.n.x * dx + S.n.z * dz) / S.n.y;
                float dd = dx * dx + dz * dz + along * along;
                float R = RC * (L.sc + Ls.sc);
                if (dd >= R * R) continue;
                best = std::max(best, rel(ni, nj, as) + (RV / RC) * std::sqrt(R * R - dd));
            }
        m = best;
        return best;
    }

private:
    const PileLook& p_;
    int i0_, j0_, w_, h_;
    std::vector<float> memo_;
};

// Potatisen i ruta (i, j) och lager a som instans. `rel` är höjden från Stack.
// Ger false om den ligger under marken.
bool makeInst(const PileLook& p, int i, int j, int a, float rel, gfx::Inst& in) {
    const CellSurf& S = surfAt(p, i, j);
    Look L = lookOf(p, i, j, a);
    float plane = S.s0 - ((L.x - cellMid(i)) * S.n.x + (L.z - cellMid(j)) * S.n.z) / S.n.y;
    float y = plane + rel - CENTER * L.sc;
    if (y < -0.035f) return false;
    Vector3 up = Vector3Normalize({S.n.x + L.tx, S.n.y, S.n.z + L.tz});
    in.x = L.x;
    in.y = y;
    in.z = L.z;
    in.yaw = L.yaw;
    in.scale = L.sc;
    in.threshold = up.x; // MAT_TUBER läser normalen härifrån
    in.phase = up.z;
    in.tint = L.tint;
    return true;
}

Vector3 centerOf(const gfx::Inst& in) { return {in.x, in.y + CENTER * in.scale, in.z}; }

// Hur mycket grannarna skuggar en potatis på djupet d (i lager): mer ju
// djupare den ligger under potatisarna runt om, och mer för den som ligger
// lågt (`rise` nära 0). `k` är lagret räknat från ytan. Ger 0-15.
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

// Hur högt en potatis ligger jämfört med sitt lager, 0..1.
float riseOf(int a, float rel, float sc) { return Clamp((rel + a * LAYER_D - FLOOR_LIFT * sc) / 0.035f, 0.0f, 1.0f); }

// En fallande potatis just nu.
gfx::Inst fxNow(const PileLook& p, const PotatoFx& f) {
    float t = Clamp((p.clock - f.t0) / f.dur, 0.0f, 1.0f);
    // Faller: snabbare och snabbare. Rullar: tar fart och bromsar lite i hålet.
    float s = f.fall ? t * t : t * t * (2.2f - 1.2f * t);
    gfx::Inst in = f.to;
    in.x = Lerp(f.from.x, f.to.x, s);
    in.y = Lerp(f.from.y, f.to.y, s) + f.hop * 4.0f * t * (1.0f - t);
    in.z = Lerp(f.from.z, f.to.z, s);
    if (!f.fall) {
        // Den rullar ovanpå de andra, inte genom dem, och studsar lite.
        auto sm = [](float a, float b, float x) { float k = Clamp((x - a) / (b - a), 0.0f, 1.0f); return k * k * (3 - 2 * k); };
        in.y += 0.04f * in.scale * sm(0.0f, 0.12f, t) * sm(1.0f, 0.88f, t);
        in.y += 0.022f * std::fabs(std::sin(s * PI * f.bounces)) * (1.0f - t);
    }
    in.scale = Lerp(f.from.scale, f.to.scale, s);
    // Den som rullar tumlar och snurrar på vägen.
    float dx = f.to.x - f.from.x, dz = f.to.z - f.from.z, dl = std::sqrt(dx * dx + dz * dz);
    float roll = f.fall ? 0.0f : std::sin(s * PI * (1 + 2 * f.bounces)) * 0.8f * (1.0f - t * t);
    in.yaw = f.to.yaw + (1.0f - s) * 1.3f * f.bounces;
    float ux = Lerp(f.from.threshold, f.to.threshold, s), uz = Lerp(f.from.phase, f.to.phase, s);
    if (dl > 1e-4f) {
        ux += dx / dl * roll;
        uz += dz / dl * roll;
    }
    float ul = std::sqrt(ux * ux + uz * uz);
    if (ul > 0.95f) {
        ux *= 0.95f / ul;
        uz *= 0.95f / ul;
    }
    in.threshold = ux;
    in.phase = uz;
    return in;
}

// Den översta potatisen i en ruta som den syns just nu (mitt i ett fall om den faller).
bool shownTop(const PileLook& p, Stack& st, int i, int j, gfx::Inst& in) {
    size_t c = cellIdx(i, j);
    int f = p.fxAt[c];
    if (f >= 0 && !p.fx[(size_t)f].done && p.fx[(size_t)f].layer == p.dig[c]) {
        in = fxNow(p, p.fx[(size_t)f]);
        return true;
    }
    int a = p.dig[c];
    float rel = st.rel(i, j, a);
    if (!makeInst(p, i, j, a, rel, in)) return false;
    in.tint += (float)occlusionLevel(p, i, j, a, 0, riseOf(a, rel, in.scale));
    return true;
}

void markDirty(PileLook& p, int i0, int j0, int i1, int j1) {
    for (int j = std::max(0, j0); j <= std::min(GRID - 1, j1); j++)
        for (int i = std::max(0, i0); i <= std::min(GRID - 1, i1); i++)
            p.chunks[(size_t)(j / CHUNK) * NCHUNK + (size_t)(i / CHUNK)].dirty = true;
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
    int i0 = ci * CHUNK, j0 = cj * CHUNK;
    Stack st(p, i0 - STACK_BORDER, j0 - STACK_BORDER, i0 + CHUNK - 1 + STACK_BORDER, j0 + CHUNK - 1 + STACK_BORDER);
    for (int j = j0; j < j0 + CHUNK; j++)
        for (int i = i0; i < i0 + CHUNK; i++) {
            if (!inPile(p, i, j)) continue;
            size_t c = cellIdx(i, j);
            int L = p.dig[c];
            // En potatis som är på väg hit syns bara som fallande tills den landat.
            int f = p.fxAt[c];
            bool hideTop = f >= 0 && !p.fx[(size_t)f].done && p.fx[(size_t)f].layer == L;
            for (int k = 0; k < DRAWN_LAYERS; k++) {
                if (k == 0 && hideTop) continue;
                gfx::Inst in;
                float rel = st.rel(i, j, L + k);
                if (!makeInst(p, i, j, L + k, rel, in)) continue;
                in.tint += (float)occlusionLevel(p, i, j, L + k, k, riseOf(L + k, rel, in.scale)); // läses i MAT_TUBER
                if (k == 0) {
                    top.push_back(in);
                    sum = Vector3Add(sum, {in.x, in.y, in.z});
                    nsum = Vector3Add(nsum, surfAt(p, i, j).n);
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

void pileUpdate(PileLook& p, float dt) {
    p.clock += dt;
    for (PotatoFx& f : p.fx)
        if (!f.done && p.clock >= f.t0 + f.dur) {
            f.done = true;
            int i = f.cell % GRID, j = f.cell / GRID;
            markDirty(p, i, j, i, j);
        }
}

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
            p.surfVer++;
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
    // högen. De närmaste byggs om först, så länge tiden räcker.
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
    double start = GetTime();
    int built = 0;
    int drawn = 0;
    for (const Cand& cd : cand) {
        PotatoChunk& ch = p.chunks[cd.idx];
        if (ch.dirty) {
            bool never = ch.buf.vbo == 0;
            if (never || built < 2 || (built < BUILD_BUDGET && GetTime() - start < 0.004)) {
                buildChunk(p, cd.idx % NCHUNK, cd.idx / NCHUNK);
                built++;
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

    // De som faller. En som landat ritas tills dess bit byggts om och visar den.
    static std::vector<gfx::Inst> falling;
    falling.clear();
    size_t keep = 0;
    for (size_t k = 0; k < p.fx.size(); k++) {
        PotatoFx& f = p.fx[k];
        int i = f.cell % GRID, j = f.cell / GRID;
        bool chunkReady = !p.chunks[(size_t)(j / CHUNK) * NCHUNK + (size_t)(i / CHUNK)].dirty;
        if (f.done && chunkReady) continue;
        falling.push_back(fxNow(p, f));
        p.fx[keep++] = f;
    }
    p.fx.resize(keep);
    std::fill(p.fxAt.begin(), p.fxAt.end(), -1);
    for (size_t k = 0; k < p.fx.size(); k++) p.fxAt[(size_t)p.fx[k].cell] = (int)k;
    if (!falling.empty()) {
        gfx::instUpload(p.fxBuf, falling);
        p.fxBuf.castShadow = false;
        float d = Vector3Distance(eye, {falling[0].x, falling[0].y, falling[0].z});
        gfx::instDraw(p.fxBuf, (d < LOD_CLOSE * 2 ? closeM : nearM).model, p.tuberMats, 0, (int)falling.size());
        drawn += (int)falling.size();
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
        float dug = digAt(p, i, j) * LAYER_D;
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

bool pileDig(PileLook& p, Vector3 at, Vector3* picked) {
    if (!p.loaded || p.sxz <= 0) return false;
    // Den översta potatis vars mitt ligger närmast punkten, bland rutorna runt om.
    int ci = cellOf(at.x), cj = cellOf(at.z);
    int bi = -1, bj = -1;
    float best = 1e9f;
    gfx::Inst pickedInst;
    {
        Stack st(p, ci - 1 - STACK_BORDER, cj - 1 - STACK_BORDER, ci + 1 + STACK_BORDER, cj + 1 + STACK_BORDER);
        for (int j = cj - 1; j <= cj + 1; j++)
            for (int i = ci - 1; i <= ci + 1; i++) {
                if (!inPile(p, i, j) || digAt(p, i, j) >= DIG_MAX) continue;
                gfx::Inst in;
                if (!shownTop(p, st, i, j, in)) continue;
                float d = Vector3Distance(centerOf(in), at);
                if (d < best) {
                    best = d;
                    bi = i;
                    bj = j;
                    pickedInst = in;
                }
            }
    }
    if (bi < 0) return false;
    if (picked) *picked = centerOf(pickedInst);
    p.picks++;

    // Det som ändras: rutornas lager och frön som de var innan.
    struct Old { size_t c; uint8_t dig; uint32_t seed; };
    std::vector<Old> old;
    auto touch = [&](int i, int j) {
        size_t c = cellIdx(i, j);
        for (const Old& o : old)
            if (o.c == c) return;
        old.push_back({c, p.dig[c], p.topSeed[c]});
    };
    touch(bi, bj);
    p.dig[cellIdx(bi, bj)]++;
    p.topSeed[cellIdx(bi, bj)] = 0;

    // Ras: blir det för brant rullar potatisen ovanför ner i hålet. Hålet
    // flyttar uppåt så länge det är brant nog (uppför räcker ett lager, åt
    // sidan behövs två). Alla potatisar ser olika ut, så det räcker att den
    // översta i raset rullar hela vägen ner: de emellan ligger kvar.
    struct Slide { int fi, fj, ti, tj, cells; };
    std::vector<Slide> slides;
    {
        std::vector<size_t> chain;
        int hi = bi, hj = bj, hd = p.dig[cellIdx(bi, bj)];
        for (int step = 0; step < SLIDE_MAX; step++) {
            size_t hc = cellIdx(hi, hj);
            if (step > 0 && hf(hash3((uint32_t)hc, (uint32_t)hd ^ (p.picks << 4), p.seed ^ 0x51de5u), 0) > SLIDE_GO_ON) break;
            float hs = surfAt(p, hi, hj).s0;
            int ni = -1, nj = -1;
            float top = -1e9f;
            for (int dj = -1; dj <= 1; dj++)
                for (int di = -1; di <= 1; di++) {
                    int i = hi + di, j = hj + dj;
                    if ((di == 0 && dj == 0) || !inPile(p, i, j) || (i == bi && j == bj)) continue;
                    if (std::find(chain.begin(), chain.end(), cellIdx(i, j)) != chain.end()) continue;
                    if (digAt(p, i, j) >= DIG_MAX) continue;
                    float ns = surfAt(p, i, j).s0;
                    int need = ns - hs > UPHILL ? 1 : 2;
                    if (hd - digAt(p, i, j) < need) continue;
                    float h = ns - digAt(p, i, j) * LAYER_D;
                    if (h > top) {
                        top = h;
                        ni = i;
                        nj = j;
                    }
                }
            if (ni < 0) break;
            chain.push_back(cellIdx(ni, nj));
            hi = ni;
            hj = nj;
            hd = digAt(p, ni, nj) + 1;
        }
        if (!chain.empty()) {
            size_t kc = chain.back(), bc = cellIdx(bi, bj);
            int ki = (int)(kc % GRID), kj = (int)(kc / GRID);
            uint32_t seed = seedOf(p, ki, kj, p.dig[kc]);
            touch(ki, kj);
            p.dig[kc]++;
            p.topSeed[kc] = 0;
            p.dig[bc]--;
            p.topSeed[bc] = seed;
            slides.push_back({ki, kj, bi, bj, (int)chain.size()});
        }
    }

    // Området där något kan ha flyttat.
    int i0 = bi, i1 = bi, j0 = bj, j1 = bj;
    for (const Old& o : old) {
        int i = (int)(o.c % GRID), j = (int)(o.c / GRID);
        i0 = std::min(i0, i); i1 = std::max(i1, i);
        j0 = std::min(j0, j); j1 = std::max(j1, j);
    }
    i0 -= 2; j0 -= 2; i1 += 2; j1 += 2;
    int w = i1 - i0 + 1, h = j1 - j0 + 1;
    auto slot = [&](int i, int j) { return (size_t)(j - j0) * w + (size_t)(i - i0); };

    // Var potatisarna ligger nu.
    std::vector<gfx::Inst> after((size_t)w * h);
    std::vector<char> hasAfter((size_t)w * h, 0);
    {
        Stack st(p, i0 - STACK_BORDER, j0 - STACK_BORDER, i1 + STACK_BORDER, j1 + STACK_BORDER);
        for (int j = j0; j <= j1; j++)
            for (int i = i0; i <= i1; i++) {
                if (!inPile(p, i, j)) continue;
                int a = p.dig[cellIdx(i, j)];
                float rel = st.rel(i, j, a);
                gfx::Inst in;
                if (!makeInst(p, i, j, a, rel, in)) continue;
                in.tint += (float)occlusionLevel(p, i, j, a, 0, riseOf(a, rel, in.scale));
                after[slot(i, j)] = in;
                hasAfter[slot(i, j)] = 1;
            }
    }
    // Var de låg innan: samma potatis (ruta och lager) som syns nu, eller den
    // som syntes överst om den rullat bort.
    std::vector<uint8_t> newDig(old.size());
    std::vector<uint32_t> newSeed(old.size());
    for (size_t k = 0; k < old.size(); k++) {
        newDig[k] = p.dig[old[k].c];
        newSeed[k] = p.topSeed[old[k].c];
        p.dig[old[k].c] = old[k].dig;
        p.topSeed[old[k].c] = old[k].seed;
    }
    std::vector<gfx::Inst> before((size_t)w * h), shown((size_t)w * h);
    std::vector<char> hasBefore((size_t)w * h, 0), hasShown((size_t)w * h, 0);
    {
        Stack st(p, i0 - STACK_BORDER, j0 - STACK_BORDER, i1 + STACK_BORDER, j1 + STACK_BORDER);
        for (int j = j0; j <= j1; j++)
            for (int i = i0; i <= i1; i++) {
                if (!inPile(p, i, j)) continue;
                size_t c = cellIdx(i, j);
                hasShown[slot(i, j)] = shownTop(p, st, i, j, shown[slot(i, j)]);
                // Samma potatis som överst efteråt, om den fanns här (inte rullat hit).
                int a = p.dig[c];
                for (size_t k = 0; k < old.size(); k++)
                    if (old[k].c == c) a = newDig[k];
                if (a == p.dig[c]) {
                    before[slot(i, j)] = shown[slot(i, j)];
                    hasBefore[slot(i, j)] = hasShown[slot(i, j)];
                } else {
                    float rel = st.rel(i, j, a);
                    hasBefore[slot(i, j)] = makeInst(p, i, j, a, rel, before[slot(i, j)]);
                }
            }
    }
    for (size_t k = 0; k < old.size(); k++) {
        p.dig[old[k].c] = newDig[k];
        p.topSeed[old[k].c] = newSeed[k];
    }

    auto addFx = [&](int i, int j, const gfx::Inst& from, const gfx::Inst& to, float delay, int cells) {
        PotatoFx f;
        f.cell = (int)cellIdx(i, j);
        f.layer = p.dig[(size_t)f.cell];
        f.from = from;
        f.to = to;
        f.t0 = p.clock + delay;
        f.fall = cells == 0;
        if (f.fall) {
            f.dur = Clamp(std::sqrt(2.0f * std::max(0.0f, from.y - to.y) / 9.81f) * 2.2f, 0.1f, 0.3f);
        } else {
            // En potatis som rullar nerför: lite längre tid ju längre den rullar.
            f.dur = Clamp(0.3f + 0.07f * cells, 0.35f, 1.1f);
            f.hop = 0.015f;
            f.bounces = std::max(1, cells / 2);
        }
        int prev = p.fxAt[(size_t)f.cell];
        if (prev >= 0) {
            p.fx[(size_t)prev] = f;
        } else {
            p.fxAt[(size_t)f.cell] = (int)p.fx.size();
            p.fx.push_back(f);
        }
    };
    // Potatisen som rullar ner. Den släpper strax efter att den under plockats.
    std::vector<char> moved((size_t)w * h, 0);
    for (const Slide& s : slides) {
        if (!hasShown[slot(s.fi, s.fj)] || !hasAfter[slot(s.ti, s.tj)]) continue;
        addFx(s.ti, s.tj, shown[slot(s.fi, s.fj)], after[slot(s.ti, s.tj)], 0.06f, s.cells);
        moved[slot(s.ti, s.tj)] = 1;
    }
    // Potatisar som tappat stödet faller ner.
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            size_t sl = slot(i, j);
            if (moved[sl] || !hasBefore[sl] || !hasAfter[sl]) continue;
            const gfx::Inst& a = before[sl];
            const gfx::Inst& b = after[sl];
            float d = std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.z - b.z);
            if (d > 0.006f) addFx(i, j, a, b, 0.0f, 0);
        }
    // Skuggan når två rutor bort, så bitarna runt om byggs också om.
    markDirty(p, i0, j0, i1, j1);
    return true;
}
