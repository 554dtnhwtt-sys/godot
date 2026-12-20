// Utdrag ur Potato Mountain (src/app/farm.cpp): brus för texturer, en texturfunktion,
// materialtabellen, mesh-byggaren, några exempelmodeller och registreringen.
// Kräver raylib, raymath, gfx::MatParams (se gfx.h) och
// struct ModelInfo { Model model; std::vector<gfx::MatParams> mats; Vector3 min, size; bool ok; };
// Utdraget kompilerar inte som det står: det är en mall att kopiera ifrån.

#include "farm.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "app/assets.h"
#include "core/content.h"
#include "raymath.h"
#include "rlgl.h"

namespace farm {
namespace {

// ------------------------------------------------------------ brus för texturerna
uint32_t hash3(uint32_t x, uint32_t y, uint32_t s) {
    uint32_t h = x * 0x8da6b343u ^ y * 0xd8163841u ^ s * 0xcb1ab31fu;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return h;
}
float rnd01(uint32_t x, uint32_t y, uint32_t s) { return (hash3(x, y, s) & 0xffffff) / 16777215.0f; }

// Värdebrus som upprepas med perioden (px, py) celler, så att texturerna går
// att lägga kant i kant.
float vnoise(float x, float y, int px, int py, uint32_t seed) {
    int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
    float fx = x - x0, fy = y - y0;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    auto at = [&](int i, int j) {
        i = ((i % px) + px) % px;
        j = ((j % py) + py) % py;
        return rnd01((uint32_t)i, (uint32_t)j, seed);
    };
    float a = at(x0, y0), b = at(x0 + 1, y0), c = at(x0, y0 + 1), d = at(x0 + 1, y0 + 1);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}
// u, v i 0..1 över texturen. cx, cy: celler i första oktaven.
float fbm(float u, float v, int cx, int cy, int oct, uint32_t seed) {
    float sum = 0, amp = 1, norm = 0;
    for (int o = 0; o < oct; o++) {
        sum += vnoise(u * cx, v * cy, cx, cy, seed + 101u * o) * amp;
        norm += amp;
        amp *= 0.5f;
        cx *= 2;
        cy *= 2;
    }
    return sum / norm;
}
float sm(float e0, float e1, float x) {
    float t = Clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
float fractf(float x) { return x - std::floor(x); }

struct Rgb { float r, g, b; };
Rgb operator*(Rgb a, float k) { return {a.r * k, a.g * k, a.b * k}; }
Rgb lerp(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
Color toColor(Rgb c, float a = 1.0f) {
    auto ch = [](float v) { return (unsigned char)std::lround(Clamp(v, 0.0f, 255.0f)); };
    return {ch(c.r), ch(c.g), ch(c.b), ch(a * 255.0f)};
}

Image makeImage(int w, int h, const std::function<Color(float u, float v, int x, int y)>& f) {
    Image img = GenImageColor(w, h, WHITE);
    Color* px = (Color*)img.data;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) px[y * w + x] = f((x + 0.5f) / w, (y + 0.5f) / h, x, y);
    return img;
}

// ------------------------------------------------------------ texturerna
// Falu rödfärg: stående panel med lister över skarvarna.
Color redPlanks(float u, float v, int, int) {
    const int boards = 12;
    float bu = u * boards;
    int bi = (int)std::floor(bu);
    float f = bu - bi; // 0..1 över brädan
    Rgb base{122, 35, 26};
    base = base * (0.92f + 0.16f * rnd01((uint32_t)bi, 7, 3));
    float grain = fbm(u, v, boards * 2, 3, 4, 11);
    float streak = fbm(u, v, boards * 6, 2, 3, 19);
    Rgb c = base * (0.86f + 0.22f * grain + 0.1f * (streak - 0.5f));
    float weather = sm(0.45f, 0.85f, fbm(u, v, 3, 2, 4, 23));
    c = lerp(c, Rgb{150, 98, 86}, weather * 0.28f);
    // Kvistar.
    for (int k = 0; k < 2; k++) {
        float ku = (bi + 0.3f + 0.4f * rnd01((uint32_t)bi, (uint32_t)k, 5)) / boards;
        float kv = rnd01((uint32_t)bi, (uint32_t)k, 9);
        float du = (u - ku) * 512.0f, dv = (fractf(v - kv + 0.5f) - 0.5f) * 512.0f;
        float d = std::sqrt(du * du + dv * dv * 0.3f);
        c = lerp(c, Rgb{72, 22, 18}, (1.0f - sm(1.5f, 4.0f, d)) * 0.7f);
    }
    // Listen över skarven: ljus kant på ena sidan, skugga på den andra.
    float lw = 0.13f;
    float dl = std::min(f, 1.0f - f); // avstånd till skarven i bräder
    if (dl < lw) {
        float side = f < 0.5f ? 1.0f : -1.0f; // vänster eller höger om skarven
        float t = dl / lw;
        c = c * (1.04f + 0.04f * (rnd01((uint32_t)bi, 3, 13) - 0.5f));
        if (t > 0.78f) c = c * (side > 0 ? 0.62f : 1.18f);
    } else if (dl < lw + 0.04f) {
        c = c * 0.7f; // skugga intill listen
    }
    return toColor(c);
}

// ... fler texturfunktioner i originalet (tak, sten, betong, zink, olja, säckväv, ...)

// ------------------------------------------------------------ material
enum Mat {
    M_RED, M_YELLOW, M_WHITE, M_ROOF_METAL, M_ROOF_TILE, M_STONE, M_CONCRETE, M_GLASS_BARN, M_GLASS_HOUSE,
    M_WOOD, M_DOOR, M_BALE, M_STRAW, M_GREEN_METAL, M_SIGN, M_BLACK, M_GRASS, M_POTATO, M_SILO, M_PAINT_RED, M_PAINT_BLUE, M_CARDBOARD, M_POLE,
    M_ZINC, M_WATER, M_CRATE, M_OIL, M_IRON, M_EMBER, M_POTATO_WASHED, M_POTATO_PEELED, M_FRIES,
    M_CHALK, M_ROADSIGN, M_LEAVES, M_BUNTING, M_MACHINE, M_RUBBER, M_PERFORATED, M_BURLAP, M_CARBORUNDUM, M_CHIPBOAT, M_COUNT
};
struct MatDef {
    float meters = 1;    // så många meter som texturen täcker (0 = hela ytan, uv 0..1)
    bool twoSided = false;
    int kind = gfx::MAT_PLAIN;
    float wind = 0, windHeight = 1;
};
MatDef MATS[M_COUNT] = {
    {2.4f}, {2.4f}, {1.0f, true}, {2.4f, true}, {2.4f, true}, {2.0f}, {3.0f}, {0}, {0},
    {2.0f, true}, {0}, {0}, {1.2f}, {2.4f}, {0}, {1.0f, true},
    {0, true, gfx::MAT_GRASS, 0.1f, 0.45f}, {0}, {1.5f}, {1.0f}, {1.0f}, {0.6f}, {0.5f},
    {0.8f}, {0.6f}, {0.6f}, {0.5f}, {0.5f}, {0.3f}, {0}, {0}, {0},
    {0}, {0}, {0.5f}, {0, true}, {0.8f}, {0.5f}, {0.3f}, {0.25f, true}, {0.3f}, {0.1f},
};
Texture2D tex[M_COUNT];

void makeTextures() {
    auto up = [](Image img) {
        Texture2D t = LoadTextureFromImage(img);
        UnloadImage(img);
        GenTextureMipmaps(&t);
        SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
        SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_8X);
        SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
        return t;
    };
    tex[M_RED] = up(makeImage(512, 512, redPlanks));
    tex[M_YELLOW] = up(makeImage(512, 512, yellowBoards));
    tex[M_WHITE] = up(makeImage(128, 128, whitePaint));
    // ... en rad per material
}

// ------------------------------------------------------------ nät
struct Part {
    std::vector<float> p, n, t;
    std::vector<unsigned char> c;
    std::vector<unsigned short> i;
};

struct Builder {
    Part parts[M_COUNT];
    // Ljusare eller mörkare hörn: 1 = fullt ljus. Används som AO i shadern.
    std::function<float(Vector3)> ao = [](Vector3) { return 1.0f; };

    unsigned short vert(int m, Vector3 p, Vector3 n, Vector2 uv) {
        Part& q = parts[m];
        unsigned short idx = (unsigned short)(q.p.size() / 3);
        q.p.insert(q.p.end(), {p.x, p.y, p.z});
        q.n.insert(q.n.end(), {n.x, n.y, n.z});
        q.t.insert(q.t.end(), {uv.x, uv.y});
        unsigned char a = (unsigned char)std::lround(Clamp(ao(p), 0.0f, 1.0f) * 255.0f);
        q.c.insert(q.c.end(), {a, a, a, 255});
        return idx;
    }

    // En fyrhörning a-b-c-d, moturs sedd framifrån. Delas i nu x nv rutor.
    // uv: texturens meter för materialet, eller hela ytan om rect anges.
    void quad(int m, Vector3 a, Vector3 b, Vector3 c, Vector3 d, int nu = 1, int nv = 1, Rectangle rect = {0, 0, 0, 0}) {
        Vector3 nrm = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
        Vector3 U = Vector3Normalize(Vector3Subtract(b, a));
        Vector3 V = Vector3CrossProduct(nrm, U);
        float tm = MATS[m].meters;
        unsigned short base = 0;
        for (int j = 0; j <= nv; j++)
            for (int i = 0; i <= nu; i++) {
                float s = (float)i / nu, t = (float)j / nv;
                Vector3 p = Vector3Lerp(Vector3Lerp(a, b, s), Vector3Lerp(d, c, s), t);
                Vector2 uv;
                if (rect.width > 0 || tm <= 0) {
                    Rectangle r = rect.width > 0 ? rect : Rectangle{0, 0, 1, 1};
                    uv = {r.x + s * r.width, r.y + (1.0f - t) * r.height};
                } else {
                    Vector3 rel = Vector3Subtract(p, a);
                    uv = {Vector3DotProduct(rel, U) / tm, -Vector3DotProduct(rel, V) / tm};
                }
                unsigned short v = vert(m, p, nrm, uv);
                if (i == 0 && j == 0) base = v;
            }
        Part& q = parts[m];
        for (int j = 0; j < nv; j++)
            for (int i = 0; i < nu; i++) {
                unsigned short v00 = (unsigned short)(base + j * (nu + 1) + i), v10 = (unsigned short)(v00 + 1);
                unsigned short v01 = (unsigned short)(v00 + nu + 1), v11 = (unsigned short)(v01 + 1);
                q.i.insert(q.i.end(), {v00, v10, v11, v00, v11, v01});
            }
    }

    // En konvex månghörning i ett plan, moturs sedd framifrån.
    void poly(int m, const std::vector<Vector3>& pts) {
        if (pts.size() < 3) return;
        Vector3 nrm = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(pts[1], pts[0]), Vector3Subtract(pts[2], pts[0])));
        Vector3 U = Vector3Normalize(Vector3Subtract(pts[1], pts[0]));
        Vector3 V = Vector3CrossProduct(nrm, U);
        float tm = MATS[m].meters > 0 ? MATS[m].meters : 1.0f;
        unsigned short base = 0;
        for (size_t k = 0; k < pts.size(); k++) {
            Vector3 rel = Vector3Subtract(pts[k], pts[0]);
            unsigned short v = vert(m, pts[k], nrm, {Vector3DotProduct(rel, U) / tm, -Vector3DotProduct(rel, V) / tm});
            if (k == 0) base = v;
        }
        Part& q = parts[m];
        for (size_t k = 1; k + 1 < pts.size(); k++)
            q.i.insert(q.i.end(), {base, (unsigned short)(base + k), (unsigned short)(base + k + 1)});
    }

    // En låda med mitten i c och storleken s, vriden yaw runt y. bottom: rita undersidan.
    void box(int m, Vector3 c, Vector3 s, float yaw = 0, bool bottom = false, int nv = 1) {
        float hx = s.x * 0.5f, hy = s.y * 0.5f, hz = s.z * 0.5f;
        Matrix r = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(c.x, c.y, c.z));
        auto P = [&](float x, float y, float z) { return Vector3Transform({x, y, z}, r); };
        quad(m, P(-hx, -hy, hz), P(hx, -hy, hz), P(hx, hy, hz), P(-hx, hy, hz), 1, nv);     // +z
        quad(m, P(hx, -hy, -hz), P(-hx, -hy, -hz), P(-hx, hy, -hz), P(hx, hy, -hz), 1, nv); // -z
        quad(m, P(hx, -hy, hz), P(hx, -hy, -hz), P(hx, hy, -hz), P(hx, hy, hz), 1, nv);     // +x
        quad(m, P(-hx, -hy, -hz), P(-hx, -hy, hz), P(-hx, hy, hz), P(-hx, hy, -hz), 1, nv); // -x
        quad(m, P(-hx, hy, hz), P(hx, hy, hz), P(hx, hy, -hz), P(-hx, hy, -hz));             // topp
        if (bottom) quad(m, P(-hx, -hy, -hz), P(hx, -hy, -hz), P(hx, -hy, hz), P(-hx, -hy, hz));
    }

    // En stående cylinder med foten i c. uvAround: meter runt om (0 = 0..1).
    void cylinder(int m, Vector3 c, float r, float h, int seg, bool top = true, float r2 = -1) {
        if (r2 < 0) r2 = r;
        float tm = MATS[m].meters > 0 ? MATS[m].meters : 2 * PI * r;
        float circ = 2 * PI * r;
        unsigned short base = 0;
        for (int k = 0; k <= seg; k++) {
            float a = (float)k / seg * 2 * PI;
            Vector3 n = {std::cos(a), (r - r2) / std::max(0.01f, h), std::sin(a)};
            n = Vector3Normalize(n);
            float u = (float)k / seg * circ / tm;
            unsigned short v0 = vert(m, {c.x + std::cos(a) * r, c.y, c.z + std::sin(a) * r}, n, {u, 0});
            vert(m, {c.x + std::cos(a) * r2, c.y + h, c.z + std::sin(a) * r2}, n, {u, -h / tm});
            if (k == 0) base = v0;
        }
        Part& q = parts[m];
        for (int k = 0; k < seg; k++) {
            unsigned short a0 = (unsigned short)(base + k * 2), a1 = (unsigned short)(a0 + 1);
            unsigned short b0 = (unsigned short)(a0 + 2), b1 = (unsigned short)(a0 + 3);
            q.i.insert(q.i.end(), {a0, a1, b1, a0, b1, b0});
        }
        if (top && r2 > 0.001f) {
            std::vector<Vector3> pts;
            for (int k = seg; k > 0; k--) {
                float a = (float)k / seg * 2 * PI;
                pts.push_back({c.x + std::cos(a) * r2, c.y + h, c.z + std::sin(a) * r2});
            }
            poly(m, pts);
        }
    }

    // Insidan av en cylinder (normalerna inåt), för baljor och grytor.
    void cylinderIn(int m, Vector3 c, float r, float h, int seg, float r2 = -1) {
        if (r2 < 0) r2 = r;
        float tm = MATS[m].meters > 0 ? MATS[m].meters : 2 * PI * r;
        unsigned short base = 0;
        for (int k = 0; k <= seg; k++) {
            float a = (float)k / seg * 2 * PI;
            Vector3 n = Vector3Normalize({-std::cos(a), -(r - r2) / std::max(0.01f, h), -std::sin(a)});
            float u = (float)k / seg * 2 * PI * r / tm;
            unsigned short v0 = vert(m, {c.x + std::cos(a) * r, c.y, c.z + std::sin(a) * r}, n, {u, 0});
            vert(m, {c.x + std::cos(a) * r2, c.y + h, c.z + std::sin(a) * r2}, n, {u, -h / tm});
            if (k == 0) base = v0;
        }
        Part& q = parts[m];
        for (int k = 0; k < seg; k++) {
            unsigned short a0 = (unsigned short)(base + k * 2), a1 = (unsigned short)(a0 + 1);
            unsigned short b0 = (unsigned short)(a0 + 2), b1 = (unsigned short)(a0 + 3);
            q.i.insert(q.i.end(), {a0, b1, a1, a0, b0, b1});
        }
    }

    // En platt ring som vetter uppåt, från radien r0 till r1.
    void annulus(int m, Vector3 c, float r0, float r1, int seg) {
        for (int k = 0; k < seg; k++) {
            float a0 = (float)k / seg * 2 * PI, a1 = (float)(k + 1) / seg * 2 * PI;
            Vector3 p00 = {c.x + std::cos(a0) * r0, c.y, c.z + std::sin(a0) * r0};
            Vector3 p01 = {c.x + std::cos(a1) * r0, c.y, c.z + std::sin(a1) * r0};
            Vector3 p10 = {c.x + std::cos(a0) * r1, c.y, c.z + std::sin(a0) * r1};
            Vector3 p11 = {c.x + std::cos(a1) * r1, c.y, c.z + std::sin(a1) * r1};
            poly(m, {p00, p01, p11, p10});
        }
    }

    // En rund skiva som vetter uppåt.
    void disc(int m, Vector3 c, float r, int seg) {
        std::vector<Vector3> pts;
        for (int k = seg; k > 0; k--) {
            float a = (float)k / seg * 2 * PI;
            pts.push_back({c.x + std::cos(a) * r, c.y, c.z + std::sin(a) * r});
        }
        poly(m, pts);
    }

    // En rund stång från a till b med radien r0 vid a och r1 vid b.
    void pole(int m, Vector3 a, Vector3 b, float r0, float r1, int seg, bool caps = true) {
        Vector3 dir = Vector3Normalize(Vector3Subtract(b, a));
        Vector3 up = std::fabs(dir.y) > 0.95f ? Vector3{1, 0, 0} : Vector3{0, 1, 0};
        Vector3 e1 = Vector3Normalize(Vector3CrossProduct(dir, up));
        Vector3 e2 = Vector3CrossProduct(e1, dir);
        float tm = MATS[m].meters > 0 ? MATS[m].meters : 1.0f;
        float len = Vector3Distance(a, b);
        float circ = 2 * PI * std::max(r0, r1);
        unsigned short base = 0;
        for (int k = 0; k <= seg; k++) {
            float t = (float)k / seg * 2 * PI;
            Vector3 n = Vector3Add(Vector3Scale(e1, std::cos(t)), Vector3Scale(e2, std::sin(t)));
            float u = (float)k / seg * circ / tm;
            unsigned short v0 = vert(m, Vector3Add(a, Vector3Scale(n, r0)), n, {u, 0});
            vert(m, Vector3Add(b, Vector3Scale(n, r1)), n, {u, len / tm});
            if (k == 0) base = v0;
        }
        Part& q = parts[m];
        for (int k = 0; k < seg; k++) {
            unsigned short a0 = (unsigned short)(base + k * 2), a1 = (unsigned short)(a0 + 1);
            unsigned short b0 = (unsigned short)(a0 + 2), b1 = (unsigned short)(a0 + 3);
            q.i.insert(q.i.end(), {a0, b1, b0, a0, a1, b1});
        }
        if (!caps) return;
        std::vector<Vector3> ca, cb;
        for (int k = 0; k < seg; k++) {
            float t = (float)k / seg * 2 * PI;
            Vector3 n = Vector3Add(Vector3Scale(e1, std::cos(t)), Vector3Scale(e2, std::sin(t)));
            ca.push_back(Vector3Add(a, Vector3Scale(n, r0)));
            cb.push_back(Vector3Add(b, Vector3Scale(n, r1)));
        }
        std::reverse(cb.begin(), cb.end());
        poly(m, ca);
        poly(m, cb);
    }

    // En fyrkantig balk från a till b, w bred och h hög.
    void beam(int m, Vector3 a, Vector3 b, float w, float h) {
        Vector3 dir = Vector3Normalize(Vector3Subtract(b, a));
        Vector3 up = std::fabs(dir.y) > 0.95f ? Vector3{1, 0, 0} : Vector3{0, 1, 0};
        Vector3 side = Vector3Normalize(Vector3CrossProduct(dir, up));
        Vector3 up2 = Vector3CrossProduct(side, dir);
        auto P = [&](float sx, float ty, int e) {
            return Vector3Add(e ? b : a, Vector3Add(Vector3Scale(side, sx * w * 0.5f), Vector3Scale(up2, ty * h * 0.5f)));
        };
        quad(m, P(-1, 1, 0), P(1, 1, 0), P(1, 1, 1), P(-1, 1, 1));
        quad(m, P(1, -1, 0), P(-1, -1, 0), P(-1, -1, 1), P(1, -1, 1));
        quad(m, P(1, -1, 0), P(1, -1, 1), P(1, 1, 1), P(1, 1, 0));
        quad(m, P(-1, -1, 1), P(-1, -1, 0), P(-1, 1, 0), P(-1, 1, 1));
        quad(m, P(-1, -1, 1), P(-1, 1, 1), P(1, 1, 1), P(1, -1, 1));
        quad(m, P(-1, -1, 0), P(1, -1, 0), P(1, 1, 0), P(-1, 1, 0));
    }

    ModelInfo finish() const {
        int count = 0;
        for (const Part& q : parts)
            if (!q.i.empty()) count++;
        ModelInfo mi;
        Model& md = mi.model;
        md.transform = MatrixIdentity();
        md.meshCount = count;
        md.materialCount = count;
        md.meshes = (Mesh*)RL_CALLOC(count, sizeof(Mesh));
        md.materials = (Material*)RL_CALLOC(count, sizeof(Material));
        md.meshMaterial = (int*)RL_CALLOC(count, sizeof(int));
        mi.mats.assign(count, gfx::MatParams{});
        int k = 0;
        for (int m = 0; m < M_COUNT; m++) {
            const Part& q = parts[m];
            if (q.i.empty()) continue;
            Mesh& mesh = md.meshes[k];
            mesh.vertexCount = (int)(q.p.size() / 3);
            mesh.triangleCount = (int)(q.i.size() / 3);
            mesh.vertices = (float*)RL_MALLOC(q.p.size() * sizeof(float));
            mesh.normals = (float*)RL_MALLOC(q.n.size() * sizeof(float));
            mesh.texcoords = (float*)RL_MALLOC(q.t.size() * sizeof(float));
            mesh.colors = (unsigned char*)RL_MALLOC(q.c.size());
            mesh.indices = (unsigned short*)RL_MALLOC(q.i.size() * sizeof(unsigned short));
            std::memcpy(mesh.vertices, q.p.data(), q.p.size() * sizeof(float));
            std::memcpy(mesh.normals, q.n.data(), q.n.size() * sizeof(float));
            std::memcpy(mesh.texcoords, q.t.data(), q.t.size() * sizeof(float));
            std::memcpy(mesh.colors, q.c.data(), q.c.size());
            std::memcpy(mesh.indices, q.i.data(), q.i.size() * sizeof(unsigned short));
            UploadMesh(&mesh, false);
            md.materials[k] = LoadMaterialDefault();
            md.materials[k].maps[MATERIAL_MAP_DIFFUSE].texture = tex[m];
            md.meshMaterial[k] = k;
            mi.mats[k].twoSided = MATS[m].twoSided;
            mi.mats[k].kind = MATS[m].kind;
            mi.mats[k].wind = MATS[m].wind;
            mi.mats[k].windHeight = MATS[m].windHeight;
            k++;
        }
        BoundingBox b = GetModelBoundingBox(md);
        mi.min = b.min;
        mi.size = Vector3Subtract(b.max, b.min);
        mi.ok = count > 0;
        return mi;
    }
};

// Mörkare nere vid marken och precis under takfoten.
std::function<float(Vector3)> wallAO(float eave) {
    return [eave](Vector3 p) {
        float a = 0.5f + 0.5f * sm(0.0f, 1.3f, p.y);
        a *= 1.0f - 0.3f * sm(eave - 0.9f, eave, p.y);
        return a;
    };
}
float flatAO(Vector3) { return 1.0f; }


ModelInfo buildPotatoMesh(int SEG, int RING, int mat = M_POTATO) {
    Builder b;
    const float rx = 0.048f, ry = 0.03f, rz = 0.034f;
    auto P = [&](int i, int j) {
        float a = (float)i / SEG * 2 * PI, t = (float)j / RING * PI;
        float bump = 1.0f + 0.16f * (rnd01((uint32_t)(i % SEG), (uint32_t)j, 211) - 0.5f);
        if (j == 0 || j == RING) bump = 1.0f;
        Vector3 d = {std::cos(a) * std::sin(t), std::cos(t), std::sin(a) * std::sin(t)};
        return Vector3{d.x * rx * bump, ry + d.y * ry * bump * 0.95f, d.z * rz * bump};
    };
    b.ao = [ry](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, ry * 2, p.y); };
    for (int j = 0; j < RING; j++)
        for (int i = 0; i < SEG; i++) {
            Vector3 p00 = P(i, j), p10 = P(i + 1, j), p01 = P(i, j + 1), p11 = P(i + 1, j + 1);
            auto nrm = [&](Vector3 p) {
                return Vector3Normalize({p.x / (rx * rx), (p.y - ry) / (ry * ry), p.z / (rz * rz)});
            };
            Vector2 uv00 = {(float)i / SEG, (float)j / RING}, uv11 = {(float)(i + 1) / SEG, (float)(j + 1) / RING};
            unsigned short a = b.vert(mat, p00, nrm(p00), uv00);
            unsigned short c = b.vert(mat, p10, nrm(p10), {uv11.x, uv00.y});
            unsigned short d = b.vert(mat, p11, nrm(p11), uv11);
            unsigned short e = b.vert(mat, p01, nrm(p01), {uv00.x, uv11.y});
            // Sett utifrån går a-c-d-e moturs.
            if (j > 0) b.parts[mat].i.insert(b.parts[mat].i.end(), {a, c, d});
            if (j < RING - 1) b.parts[mat].i.insert(b.parts[mat].i.end(), {a, d, e});
        }
    return b.finish();
}

ModelInfo buildPotato() { return buildPotatoMesh(9, 6); }
ModelInfo buildPotatoLo() { return buildPotatoMesh(7, 4); }
ModelInfo buildPotatoVlo() { return buildPotatoMesh(5, 3); }
ModelInfo buildPotatoWashed() { return buildPotatoMesh(9, 6, M_POTATO_WASHED); }
ModelInfo buildPotatoPeeled() { return buildPotatoMesh(9, 6, M_POTATO_PEELED); }

// En strut pommes frites: röd pappersstrut med stavar som sticker upp.
ModelInfo buildFries() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.7f + 0.3f * sm(0.0f, 0.08f, p.y); };
    b.cylinder(M_PAINT_RED, {0, 0, 0}, 0.026f, 0.075f, 10, false, 0.04f);
    b.cylinderIn(M_PAINT_RED, {0, 0.01f, 0}, 0.024f, 0.065f, 10, 0.038f);
    b.disc(M_PAINT_RED, {0, 0.012f, 0}, 0.025f, 10);
    for (int i = 0; i < 14; i++) {
        float a = rnd01(i, 1, 341) * 2 * PI, r = 0.006f + 0.022f * rnd01(i, 2, 341);
        float h = 0.075f + 0.03f * rnd01(i, 3, 341);
        float tx = (rnd01(i, 4, 341) - 0.5f) * 0.25f, tz = (rnd01(i, 5, 341) - 0.5f) * 0.25f;
        Vector3 base = {std::cos(a) * r * 0.7f, 0.02f, std::sin(a) * r * 0.7f};
        Vector3 top = {base.x + tx * h + std::cos(a) * 0.01f, h + 0.015f, base.z + tz * h + std::sin(a) * 0.01f};
        b.beam(M_FRIES, base, top, 0.008f, 0.008f);
    }
    return b.finish();
}

// ------------------------------------------------------------ maskinerna
// Alla står med framsidan mot +z och foten i y = 0.

// Tvättbaljan: en zinkbalja på en träbock, med vatten i, och en back för de
// tvättade potatisarna framför. Borsten ritas för sig, så att den kan röra sig.
ModelInfo buildWashTub() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.6f, p.y); };
    const float tx = -0.12f;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) b.box(M_WOOD, {tx + sx * 0.36f, 0.26f, sz * 0.3f}, {0.06f, 0.52f, 0.06f});
    for (int sz = -1; sz <= 1; sz += 2) b.box(M_WOOD, {tx, 0.5f, sz * 0.3f}, {0.9f, 0.05f, 0.09f});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_WOOD, {tx + sx * 0.36f, 0.14f, 0}, {0.05f, 0.05f, 0.6f});
    // Baljan.
    b.ao = [](Vector3 p) { return 0.65f + 0.35f * sm(0.5f, 0.9f, p.y); };
    const float y0 = 0.525f, h = 0.36f;
    b.cylinder(M_ZINC, {tx, y0, 0}, 0.4f, h, 24, false, 0.46f);
    b.disc(M_ZINC, {tx, y0 + 0.002f, 0}, 0.4f, 24);
    b.cylinderIn(M_ZINC, {tx, y0 + 0.24f, 0}, 0.435f, h - 0.24f, 24, 0.455f);
    b.cylinder(M_ZINC, {tx, y0 + h - 0.012f, 0}, 0.475f, 0.03f, 24, false);
    b.annulus(M_ZINC, {tx, y0 + h + 0.018f, 0}, 0.455f, 0.475f, 24);
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_ZINC, {tx + sx * 0.5f, y0 + h - 0.04f, 0}, {0.06f, 0.03f, 0.14f});
    b.ao = flatAO;
    b.disc(M_WATER, {tx, y0 + 0.27f, 0}, 0.44f, 24);
    // Backen.
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.25f, p.y); };
    const float cx = 0.45f, cz = 0.28f, cw = 0.34f, cd = 0.36f, ch = 0.2f, t = 0.02f;
    b.box(M_CRATE, {cx, 0.015f, cz}, {cw, 0.03f, cd});
    b.box(M_CRATE, {cx, 0.065f, cz}, {cw - 2 * t, 0.02f, cd - 2 * t}); // halm i botten, så att det syns vad som ligger där
    b.box(M_CRATE, {cx, ch / 2, cz - cd / 2 + t / 2}, {cw, ch, t});
    b.box(M_CRATE, {cx, ch / 2, cz + cd / 2 - t / 2}, {cw, ch, t});
    b.box(M_CRATE, {cx - cw / 2 + t / 2, ch / 2, cz}, {t, ch, cd - 2 * t});
    b.box(M_CRATE, {cx + cw / 2 - t / 2, ch / 2, cz}, {t, ch, cd - 2 * t});
    return b.finish();
}

const char* NAMES[] = {"farm/potato", "farm/fries", "farm/wash_tub"};

} // namespace

void load() {
    makeTextures();
    ModelInfo (*builders[])() = {buildPotato, buildFries, buildWashTub};
    for (size_t i = 0; i < sizeof(builders) / sizeof(builders[0]); i++) {
        ModelInfo mi = builders[i]();
        long tris = 0;
        for (int k = 0; k < mi.model.meshCount; k++) tris += mi.model.meshes[k].triangleCount;
        TraceLog(LOG_INFO, "FARM: %-16s %5ld trianglar, %.1f x %.1f x %.1f m", NAMES[i], tris, mi.size.x, mi.size.y, mi.size.z);
        assets::registerEnv(NAMES[i], mi);
    }
}

void unload() {
    for (Texture2D& t : tex) {
        if (t.id) UnloadTexture(t);
        t = Texture2D{};
    }
}

} // namespace farm
