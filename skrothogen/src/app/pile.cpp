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

constexpr int RINGS = 28, SEGS = 80;
constexpr float EDGE = 1.08f; // kjolen går lite utanför radien och under marken
constexpr float TEX_METERS = 3.2f; // så många meter som texturen täcker

float smooth(float e0, float e1, float x) {
    float t = Clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Ojämn kant: radien varierar runt högen.
float edgeWobble(float x, float z) {
    float a = std::atan2(z, x);
    return 1.0f + 0.09f * (gfx::noise(1, 0.5f + std::cos(a) * 0.12f, 0.5f + std::sin(a) * 0.12f) - 0.5f) * 2.0f;
}

// ------------------------------------------------------------ texturen
struct Px { float r, g, b; };

// Packat skrot sett uppifrån: plåtar, rör, däck och bultar som ligger om
// varandra. Texturen upprepas sömlöst.
Texture2D makeJunkTexture(uint64_t seed) {
    const int N = 512;
    std::vector<Px> img((size_t)N * N);
    sk::Rng r(seed);
    auto fr = [&](float a, float b) { return a + (float)r.unit() * (b - a); };
    // Grund: mörk jord och smuts mellan sakerna.
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float n = gfx::noise(0, x / (float)N, y / (float)N) * 0.6f + gfx::noise(2, x / (float)N, y / (float)N) * 0.4f;
            float k = 0.7f + 0.5f * n;
            img[(size_t)y * N + x] = {66 * k, 57 * k, 47 * k};
        }
    static const Px palette[] = {
        {150, 84, 52},  {112, 66, 44},  {96, 58, 42},   // rost
        {132, 128, 120}, {98, 96, 94},  {72, 72, 74},   // stål
        {88, 104, 116}, {96, 112, 90},                  // blekt blå och grön lack
        {176, 104, 56}, {184, 150, 92},                 // orange och gul lack
        {168, 158, 140}, {60, 54, 50},                  // vitt och nästan svart
    };
    const int P = sizeof(palette) / sizeof(palette[0]);
    auto put = [&](int x, int y, Px c, float a) {
        Px& d = img[(size_t)(((y % N) + N) % N) * N + (((x % N) + N) % N)];
        d.r += (c.r - d.r) * a;
        d.g += (c.g - d.g) * a;
        d.b += (c.b - d.b) * a;
    };
    // Plåtar och brädor: vridna rektanglar med kant, skugga och ibland räfflor.
    for (int i = 0; i < 1500; i++) {
        float cx = fr(0, N), cy = fr(0, N);
        float big = r.chance(0.12) ? 2.2f : 1.0f;
        float w = fr(10, 46) * big, h = fr(5, 26) * big;
        float ang = fr(0, 2 * PI), ca = std::cos(ang), sa = std::sin(ang);
        Px c = palette[r.below(P)];
        float shade = fr(0.75f, 1.15f);
        c = {c.r * shade, c.g * shade, c.b * shade};
        bool ribs = r.chance(0.35);
        bool rusty = r.chance(0.5);
        int ext = (int)(std::max(w, h) * 0.75f) + 4;
        // Skugga under plåten (förskjuten åt sydost).
        for (int y = -ext; y <= ext; y++)
            for (int x = -ext; x <= ext; x++) {
                float lx = (x - 2.5f) * ca + (y - 2.5f) * sa, ly = -(x - 2.5f) * sa + (y - 2.5f) * ca;
                if (std::fabs(lx) < w * 0.5f && std::fabs(ly) < h * 0.5f)
                    put((int)cx + x, (int)cy + y, {20, 17, 15}, 0.45f);
            }
        for (int y = -ext; y <= ext; y++)
            for (int x = -ext; x <= ext; x++) {
                float lx = x * ca + y * sa, ly = -x * sa + y * ca;
                float ex = w * 0.5f - std::fabs(lx), ey = h * 0.5f - std::fabs(ly);
                if (ex < 0 || ey < 0) continue;
                float e = std::min(ex, ey);
                Px p = c;
                float k = 1.0f;
                if (ribs) k *= 0.88f + 0.12f * std::sin(lx * 1.3f);
                if (e < 1.2f) {
                    // Ljus kant mot norr och väster, mörk mot söder och öster.
                    float side = (ex < ey ? (lx * ca - ly * sa) : (lx * sa + ly * ca));
                    k *= side < 0 ? 1.25f : 0.62f;
                }
                if (rusty) {
                    float n = gfx::noise(2, (cx + x) / N * 2.0f, (cy + y) / N * 2.0f);
                    float t = smooth(0.55f, 0.75f, n);
                    p = {p.r + (128 - p.r) * t * 0.6f, p.g + (70 - p.g) * t * 0.6f, p.b + (42 - p.b) * t * 0.6f};
                }
                put((int)cx + x, (int)cy + y, {p.r * k, p.g * k, p.b * k}, 1.0f);
            }
        // Bultar i hörnen på en del plåtar.
        if (r.chance(0.3) && w > 14)
            for (int sx = -1; sx <= 1; sx += 2)
                for (int sy = -1; sy <= 1; sy += 2) {
                    float lx = sx * (w * 0.5f - 3), ly = sy * (h * 0.5f - 3);
                    int bx = (int)(cx + lx * ca - ly * sa), by = (int)(cy + lx * sa + ly * ca);
                    put(bx, by, {200, 196, 186}, 0.9f);
                    put(bx + 1, by + 1, {30, 28, 26}, 0.6f);
                }
    }
    // Däck och rörändar: mörka ringar.
    for (int i = 0; i < 70; i++) {
        float cx = fr(0, N), cy = fr(0, N), ro = fr(6, 18), ri = ro * fr(0.45f, 0.65f);
        bool tire = r.chance(0.6);
        Px c = tire ? Px{34, 33, 34} : palette[3 + r.below(3)];
        int ext = (int)ro + 3;
        for (int y = -ext; y <= ext; y++)
            for (int x = -ext; x <= ext; x++) {
                float d = std::sqrt((float)(x * x + y * y));
                if (d > ro || d < ri - 1) continue;
                float k = d < ri ? 0.35f : (1.0f - 0.35f * (y + x) / (2 * ro));
                if (tire && d > ri) k *= 0.85f + 0.15f * std::sin(std::atan2((float)y, (float)x) * 18);
                put((int)cx + x, (int)cy + y, {c.r * k, c.g * k, c.b * k}, 1.0f);
            }
    }
    // Damm över allt, tätast i små fläckar.
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float n = gfx::noise(3, x / (float)N * 2.0f, y / (float)N * 2.0f);
            float dust = smooth(0.45f, 0.8f, n) * 0.35f;
            Px& d = img[(size_t)y * N + x];
            d = {d.r + (118 - d.r) * dust, d.g + (102 - d.g) * dust, d.b + (84 - d.b) * dust};
        }
    Image im = GenImageColor(N, N, BLACK);
    Color* out = (Color*)im.data;
    for (int i = 0; i < N * N; i++)
        out[i] = {(unsigned char)Clamp(img[i].r, 0, 255), (unsigned char)Clamp(img[i].g, 0, 255),
                  (unsigned char)Clamp(img[i].b, 0, 255), 255};
    ImageMipmaps(&im);
    Texture2D t = LoadTextureFromImage(im);
    UnloadImage(im);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_8X);
    SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    return t;
}

} // namespace

float pileUnitHeight(float x, float z) {
    float d = std::sqrt(x * x + z * z) / edgeWobble(x, z);
    // En kon med rundad topp, så att skrotet i kärnan (r/R + y/H <= 1) täcks.
    float h = 1.0f - d;
    h -= 0.07f * (1.0f - smooth(0.0f, 0.3f, d));
    // Klumpar: stora och små.
    float l1 = gfx::noise(3, x * 0.3f + 0.21f, z * 0.3f + 0.63f) - 0.5f;
    float l2 = gfx::noise(1, x * 0.3f + 0.4f, z * 0.3f + 0.1f) - 0.5f;
    h += (l1 * 0.16f + l2 * 0.06f) * (1.0f - smooth(0.8f, 1.0f, d)) * smooth(0.0f, 0.15f, d + 0.1f);
    if (d > 1.0f) h = -0.05f * smooth(1.0f, EDGE, d);
    return h;
}

float pileScale(float shell) { return std::max(0.0f, shell - 0.06f); }

void pileInit(PileLook& p, uint64_t seed) {
    pileFree(p);
    // Enhetshögen som ett polärt nät.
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
            float d = EDGE * j / RINGS;
            float a = (float)i / SEGS * 2 * PI;
            float x = std::cos(a) * d, z = std::sin(a) * d;
            float w = edgeWobble(x, z);
            x *= w;
            z *= w;
            float y = pileUnitHeight(x, z);
            int v = j * vn + i;
            p.unit[v] = {x, y, z};
            float e = 0.02f;
            float hx = pileUnitHeight(x + e, z) - pileUnitHeight(x - e, z);
            float hz = pileUnitHeight(x, z + e) - pileUnitHeight(x, z - e);
            Vector3 n = Vector3Normalize({-hx, 2 * e, -hz});
            m.normals[v * 3 + 0] = n.x;
            m.normals[v * 3 + 1] = n.y;
            m.normals[v * 3 + 2] = n.z;
            // Mörkare i gropar och nere vid marken.
            float lump = gfx::noise(3, x * 0.3f + 0.21f, z * 0.3f + 0.63f);
            float ao = Clamp(0.55f + 0.7f * (lump - 0.3f), 0.3f, 1.0f) * (0.55f + 0.45f * smooth(EDGE, 0.75f, d));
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
    p.tex = makeJunkTexture(seed ^ 0x5eed);

    // Dekor: rör, plåtar, tunnor och lådor som sticker ut ur högen.
    sk::Rng r(seed * 13 + 5);
    auto fr = [&](float a, float b) { return a + (float)r.unit() * (b - a); };
    // flat: plåtar och brädor ligger längs sluttningen i stället för att sticka ut.
    struct Kind { std::string name; bool env; float size; bool flat; };
    std::vector<Kind> kinds;
    for (int i = 0; i < PILE_FACTORY_DECOR_COUNT; i++) kinds.push_back({PILE_FACTORY_DECOR[i], false, 0.5f, false});
    for (const char* n : {"barrel", "barrel-open", "box", "bucket", "tool-shovel"})
        kinds.push_back({std::string("k-survival/") + n, true, 0.6f, false});
    for (const char* n : {"metal-panel", "metal-panel-screws", "metal-panel", "resource-planks"})
        kinds.push_back({std::string("k-survival/") + n, true, 0.85f, true});
    for (int i = 0; i < 70; i++) {
        const Kind& kd = kinds[r.below((int)kinds.size())];
        const ModelInfo& mi = kd.env ? assets::env(kd.name) : assets::model(kd.name);
        if (!mi.ok) continue;
        PileLook::Decor dc;
        dc.mi = &mi;
        float a = fr(0, 2 * PI), d = std::sqrt((float)r.unit()) * 0.93f;
        float x = std::cos(a) * d, z = std::sin(a) * d;
        dc.unit = {x, pileUnitHeight(x, z), z};
        float biggest = std::max(mi.size.x, std::max(mi.size.y, mi.size.z));
        dc.scale = kd.size * fr(0.55f, 1.15f) / std::max(0.01f, biggest);
        dc.sink = biggest * dc.scale * (kd.flat ? fr(0.05f, 0.12f) : fr(0.2f, 0.45f));
        dc.spin = fr(0, 2 * PI);
        // Sluttningen lutar ungefär 0,7 radianer. Plåtar följer den, annat lutar friare.
        dc.lean = kd.flat ? 0.7f + fr(-0.15f, 0.15f) : 0.5f + fr(-0.5f, 0.5f);
        dc.flat = kd.flat;
        if (kd.flat) dc.spin = fr(-0.5f, 0.5f);
        dc.dirYaw = std::atan2(std::cos(a), std::sin(a));
        // Väderbitet: lite mörkare och gråare.
        float k = fr(0.55f, 0.82f);
        dc.tint = {(unsigned char)(255 * k), (unsigned char)(228 * k), (unsigned char)(200 * k), 255};
        p.decor.push_back(dc);
    }
}

void pileFree(PileLook& p) {
    if (p.loaded) {
        UnloadMesh(p.mesh);
        UnloadTexture(p.tex);
    }
    p.loaded = false;
    p.mesh = Mesh{};
    p.unit.clear();
    p.decor.clear();
}

void pileDraw(PileLook& p, float shell, float R, float H) {
    if (!p.loaded) return;
    float s = pileScale(shell);
    if (s < 0.02f) return;
    float sxz = s * R + 0.2f, sy = s * H;
    // Texturen ska ha samma storlek i meter hur stor högen än är.
    if (std::fabs(sxz - p.uvScale) > 0.01f && !gfx::shadowPass()) {
        for (size_t v = 0; v < p.unit.size(); v++) {
            p.mesh.texcoords[v * 2 + 0] = p.unit[v].x * sxz / TEX_METERS;
            // Sluttningen sträcks ut lite mindre om höjden räknas in.
            p.mesh.texcoords[v * 2 + 1] = (p.unit[v].z * sxz + p.unit[v].y * sy * 0.6f) / TEX_METERS;
        }
        UpdateMeshBuffer(p.mesh, 1, p.mesh.texcoords, (int)(p.unit.size() * 2 * sizeof(float)), 0);
        p.uvScale = sxz;
    }
    static const gfx::MatParams plain;
    gfx::drawMesh(p.mesh, p.tex, WHITE, MatrixScale(sxz, sy, sxz), plain);

    // Dekoren följer ytan, blir färre och lite mindre när högen krymper.
    int show = (int)(p.decor.size() * std::min(1.0f, std::pow(s, 1.5f) * 1.1f));
    float shrink = 0.6f + 0.4f * s;
    for (int i = 0; i < show; i++) {
        const PileLook::Decor& d = p.decor[i];
        Vector3 pos = {d.unit.x * sxz, d.unit.y * sy - d.sink * shrink, d.unit.z * sxz};
        float sc = d.scale * shrink;
        Matrix m;
        if (d.flat) {
            // Plåten står upp med framsidan mot +z. Den vrids i sitt eget plan,
            // vänds utåt och fälls bakåt tills den ligger på sluttningen.
            m = MatrixMultiply(MatrixScale(sc, sc, sc), MatrixRotateZ(d.spin));
            m = MatrixMultiply(m, MatrixRotateX(-(PI / 2 - d.lean)));
        } else {
            m = MatrixMultiply(MatrixScale(sc, sc, sc), MatrixRotateY(d.spin));
            m = MatrixMultiply(m, MatrixRotateX(d.lean));
        }
        m = MatrixMultiply(m, MatrixRotateY(d.dirYaw));
        m = MatrixMultiply(m, MatrixTranslate(pos.x, pos.y, pos.z));
        assets::drawModel(*d.mi, m, d.tint);
    }
}
