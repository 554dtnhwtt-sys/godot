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
constexpr float TEX_METERS = 1.6f; // så många meter som texturen täcker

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
float sm01(float x) { x = Clamp(x * 3.0f, 0.0f, 1.0f); return x * x * (3 - 2 * x); }

// Potatisar som ligger tätt, sedda uppifrån: ljusa knölar med skugga emellan.
// Senare potatisar läggs ovanpå tidigare. Texturen upprepas sömlöst.
Texture2D makePotatoTexture(uint64_t seed) {
    const int N = 512;
    std::vector<Px> img((size_t)N * N);
    std::vector<float> top((size_t)N * N, 0.0f); // hur högt ytan ligger, för skuggorna
    sk::Rng r(seed);
    auto fr = [&](float a, float b) { return a + (float)r.unit() * (b - a); };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float n = gfx::noise(2, x / (float)N, y / (float)N);
            img[(size_t)y * N + x] = {44 + 16 * n, 33 + 12 * n, 24 + 8 * n};
        }
    auto idx = [&](int x, int y) { return (size_t)(((y % N) + N) % N) * N + (size_t)(((x % N) + N) % N); };
    const float px = N / TEX_METERS; // pixlar per meter
    for (int i = 0; i < 2600; i++) {
        float cx = fr(0, N), cy = fr(0, N);
        float L = fr(0.065f, 0.105f) * px * 0.5f, W = L * fr(0.62f, 0.82f);
        float ang = fr(0, 2 * PI), ca = std::cos(ang), sa = std::sin(ang);
        Px skin = {fr(176, 206), fr(138, 162), fr(88, 108)};
        if (r.chance(0.08)) skin = {fr(150, 170), fr(110, 126), fr(70, 84)}; // jordigare
        float z0 = fr(0, 1);
        int ext = (int)L + 2;
        for (int y = -ext; y <= ext; y++)
            for (int x = -ext; x <= ext; x++) {
                float lx = (x * ca + y * sa) / L, ly = (-x * sa + y * ca) / W;
                float d = lx * lx + ly * ly;
                if (d > 1.0f) continue;
                float hgt = std::sqrt(1.0f - d);
                size_t k = idx((int)cx + x, (int)cy + y);
                // Ljus från nordväst (uppåt till vänster i bilden).
                float gx = x / L, gy = y / L;
                float lit = 0.62f + 0.38f * hgt - 0.22f * (gx * 0.7f + gy * 0.7f);
                float spot = gfx::noise(1, (cx + x) / N * 4.0f, (cy + y) / N * 4.0f);
                float sk = lit * (0.92f + 0.16f * spot);
                Px c = {skin.r * sk, skin.g * sk, skin.b * sk};
                // Kanten mörknar mot springorna.
                float rim = sm01(1.0f - d);
                c = {c.r * (0.55f + 0.45f * rim), c.g * (0.55f + 0.45f * rim), c.b * (0.55f + 0.45f * rim)};
                img[k] = c;
                top[k] = z0 + hgt * 0.3f;
            }
        // Ett par ögon och lite jord på skalet.
        for (int e = 0; e < 2; e++) {
            float ex = fr(-0.6f, 0.6f) * L, ey = fr(-0.5f, 0.5f) * W;
            int bx = (int)(cx + ex * ca - ey * sa), by = (int)(cy + ex * sa + ey * ca);
            Px& d = img[idx(bx, by)];
            d = {d.r * 0.6f, d.g * 0.55f, d.b * 0.5f};
        }
    }
    // Mjuk skugga i springorna: mörkare där grannen åt nordväst ligger högre.
    std::vector<Px> out = img;
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float h0 = top[idx(x, y)], occ = 0;
            for (int k = 1; k <= 4; k++) occ = std::max(occ, top[idx(x - k, y - k)] - h0 - k * 0.04f);
            float f = 1.0f - std::min(0.45f, occ * 1.6f);
            Px& d = out[idx(x, y)];
            d = {d.r * f, d.g * f, d.b * f};
        }
    Image im = GenImageColor(N, N, BLACK);
    Color* o = (Color*)im.data;
    for (int i = 0; i < N * N; i++)
        o[i] = {(unsigned char)Clamp(out[i].r, 0, 255), (unsigned char)Clamp(out[i].g, 0, 255),
                (unsigned char)Clamp(out[i].b, 0, 255), 255};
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
    h += (l1 * 0.07f + l2 * 0.03f) * (1.0f - smooth(0.8f, 1.0f, d)) * smooth(0.0f, 0.15f, d + 0.1f);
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
            m.vertices[v * 3 + 0] = x;
            m.vertices[v * 3 + 1] = y;
            m.vertices[v * 3 + 2] = z;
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
    p.tex = makePotatoTexture(seed ^ 0x5eed);
}

void pileFree(PileLook& p) {
    if (p.loaded) {
        UnloadMesh(p.mesh);
        UnloadTexture(p.tex);
    }
    p.loaded = false;
    p.mesh = Mesh{};
    p.unit.clear();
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
}
