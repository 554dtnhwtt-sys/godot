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

// Gul ockra: liggande fasspont med skuggstreck under varje bräda.
Color yellowBoards(float u, float v, int, int) {
    const int rows = 16;
    float bv = v * rows;
    int bi = (int)std::floor(bv);
    float f = bv - bi; // 0 = brädans överkant
    Rgb base{226, 186, 98};
    base = base * (0.95f + 0.08f * rnd01(5, (uint32_t)bi, 21));
    float grain = fbm(u, v, 3, rows * 2, 4, 31);
    Rgb c = base * (0.9f + 0.14f * grain);
    c = c * (0.86f + 0.14f * sm(0.0f, 0.35f, f)); // överkanten ligger i skuggan av brädan ovanför
    if (f < 0.07f) c = c * 0.55f;
    if (f > 0.93f) c = c * 1.08f;
    float weather = sm(0.55f, 0.9f, fbm(u, v, 2, 3, 3, 37));
    c = lerp(c, Rgb{205, 190, 160}, weather * 0.2f);
    return toColor(c);
}

Color whitePaint(float u, float v, int, int) {
    float g = fbm(u, v, 2, 8, 3, 41);
    Rgb c = Rgb{238, 236, 228} * (0.93f + 0.08f * g);
    return toColor(c);
}

// Profilerad plåt, mörkgrå.
Color roofMetal(float u, float v, int, int) {
    const int ribs = 12;
    float f = fractf(u * ribs);
    float prof = std::pow(std::fabs(std::cos(f * PI)), 12.0f); // smal ås
    Rgb c = Rgb{70, 72, 76} * (0.9f + 0.1f * fbm(u, v, 4, 2, 3, 51));
    c = c * (0.86f + 0.34f * prof);
    if (f > 0.02f && f < 0.08f) c = c * 0.75f;
    float rust = sm(0.62f, 0.85f, fbm(u, v, 6, 2, 4, 57)) * sm(0.4f, 0.9f, fbm(u, v, 24, 1, 2, 59));
    c = lerp(c, Rgb{96, 72, 58}, rust * 0.3f);
    if (fractf(v * 2.0f) < 0.012f) c = c * 0.7f; // skarv mellan plåtarna
    return toColor(c);
}

// Röda lertegelpannor i rader.
Color roofTile(float u, float v, int, int) {
    const int rows = 8, cols = 10;
    float rv = v * rows;
    int ri = (int)std::floor(rv);
    float fv = rv - ri; // 0 = radens överkant
    float cu = u * cols;
    int ci = (int)std::floor(cu);
    float fu = cu - ci;
    Rgb base{118, 52, 40};
    base = lerp(base, Rgb{96, 58, 48}, rnd01((uint32_t)ci, (uint32_t)ri, 63) * 0.5f);
    base = base * (0.84f + 0.2f * rnd01((uint32_t)ci, (uint32_t)ri, 61));
    float wave = 0.74f + 0.28f * std::sin(fu * PI); // rundad panna
    Rgb c = base * wave;
    c = c * (0.8f + 0.25f * sm(0.0f, 0.3f, fv)); // överlappet från raden ovanför
    if (fv > 0.9f) c = c * 0.55f;                // skuggan under pannans kant
    float moss = sm(0.7f, 0.9f, fbm(u, v, 4, 4, 4, 67)) * sm(0.6f, 1.0f, fv + 0.3f);
    c = lerp(c, Rgb{70, 74, 50}, moss * 0.4f);
    c = c * (0.92f + 0.12f * fbm(u, v, 16, 16, 2, 71));
    return toColor(c);
}

// Gråsten i en grund: celler med fog emellan.
Color stone(float u, float v, int, int) {
    const int n = 7;
    float x = u * n, y = v * n * 0.55f;
    int ny = (int)std::ceil(n * 0.55f);
    float best = 9, second = 9;
    int bx = 0, by = 0;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            int cx = (int)std::floor(x) + i, cy = (int)std::floor(y) + j;
            int wx = ((cx % n) + n) % n, wy = ((cy % ny) + ny) % ny;
            float px = cx + 0.15f + 0.7f * rnd01((uint32_t)wx, (uint32_t)wy, 73);
            float py = cy + 0.15f + 0.7f * rnd01((uint32_t)wx, (uint32_t)wy, 79);
            float d = std::sqrt((x - px) * (x - px) * 0.7f + (y - py) * (y - py));
            if (d < best) { second = best; best = d; bx = wx; by = wy; }
            else if (d < second) second = d;
        }
    float edge = second - best;
    float t = rnd01((uint32_t)bx, (uint32_t)by, 83);
    Rgb c = lerp(Rgb{128, 126, 120}, Rgb{150, 138, 120}, t) * (0.8f + 0.35f * rnd01((uint32_t)bx, (uint32_t)by, 89));
    c = c * (0.85f + 0.2f * fbm(u, v, 16, 16, 3, 97));
    c = c * (0.7f + 0.3f * sm(0.0f, 0.25f, edge));
    if (edge < 0.06f) c = Rgb{84, 82, 78} * (0.9f + 0.2f * fbm(u, v, 32, 32, 2, 101));
    return toColor(c);
}

Color concrete(float u, float v, int, int) {
    Rgb c = Rgb{182, 178, 168} * (0.88f + 0.16f * fbm(u, v, 6, 6, 5, 107));
    float drip = sm(0.55f, 0.9f, fbm(u, v, 18, 1, 3, 109)) * sm(0.2f, 1.0f, fbm(u, v, 2, 3, 2, 113));
    c = lerp(c, Rgb{120, 118, 110}, drip * 0.35f);
    float fv = fractf(v * 3.0f);
    if (fv < 0.01f) c = c * 0.72f; // gjutskarv
    if (fractf(u * 4.0f) < 0.004f) c = c * 0.85f;
    return toColor(c);
}

// Silons betongstavar: förskjutna block (0,75 x 0,25 m), grå med rinnspår.
Color siloStaves(float u, float v, int, int) {
    const int cols = 2, rows = 6;
    float rv = v * rows;
    int ri = (int)std::floor(rv);
    float cu = u * cols + (ri % 2) * 0.5f;
    int ci = (int)std::floor(cu);
    float fu = cu - ci, fv = rv - ri;
    Rgb c = Rgb{170, 167, 158} * (0.9f + 0.1f * rnd01((uint32_t)(ci % cols), (uint32_t)ri, 121));
    c = c * (0.9f + 0.14f * fbm(u, v, 8, 8, 4, 123));
    float drip = sm(0.5f, 0.85f, fbm(u, v, 24, 2, 3, 127)) * sm(0.3f, 0.9f, fbm(u, v, 3, 1, 2, 129));
    c = lerp(c, Rgb{112, 104, 92}, drip * 0.4f);
    float rust = sm(0.72f, 0.92f, fbm(u, v, 30, 2, 2, 131));
    c = lerp(c, Rgb{136, 96, 66}, rust * 0.25f);
    if (fu < 0.012f || fu > 0.988f || fv < 0.03f) c = c * 0.7f; // fogar
    return toColor(c);
}

// Fönsterglas: himlen speglas upptill, mörkt rum innanför.
Color glassBase(float u, float v) {
    Rgb top{120, 140, 158}, bottom{34, 40, 48};
    Rgb c = lerp(top, bottom, sm(0.0f, 0.75f, v));
    float streak = sm(0.04f, 0.0f, std::fabs((u + v * 0.6f) - 0.55f)) * 0.4f;
    c = lerp(c, Rgb{200, 214, 226}, streak);
    return toColor(c);
}
Color glassBarn(float u, float v, int, int) {
    Color g = glassBase(u, v);
    float dust = fbm(u, v, 4, 4, 3, 127);
    Rgb c{(float)g.r, (float)g.g, (float)g.b};
    c = lerp(c, Rgb{120, 112, 98}, dust * 0.35f);
    return toColor(c);
}
// Med vita gardiner på sidorna och en kappa upptill.
Color glassHouse(float u, float v, int, int) {
    Color g = glassBase(u, v);
    Rgb c{(float)g.r, (float)g.g, (float)g.b};
    float side = std::min(u, 1.0f - u);
    float curtain = 1.0f - sm(0.17f, 0.21f, side + 0.05f * v);
    float valance = 1.0f - sm(0.13f, 0.16f, v + 0.02f * std::sin(u * 40.0f));
    float folds = 0.82f + 0.18f * std::sin(u * 90.0f);
    Rgb cloth = Rgb{236, 232, 222} * folds * (0.85f + 0.15f * (1.0f - v));
    c = lerp(c, cloth, std::max(curtain, valance) * 0.95f);
    return toColor(c);
}

Color greyWood(float u, float v, int, int) {
    float grain = fbm(u, v, 3, 18, 4, 131);
    float lines = fbm(u, v, 2, 60, 2, 137);
    Rgb c = Rgb{122, 114, 102} * (0.82f + 0.25f * grain + 0.08f * (lines - 0.5f));
    if (fractf(v * 5.0f) < 0.012f) c = c * 0.6f; // skarv mellan brädorna
    return toColor(c);
}

// Mörkgrön ytterdörr med två speglar.
Color houseDoor(float u, float v, int, int) {
    Rgb c = Rgb{44, 74, 58} * (0.92f + 0.12f * fbm(u, v, 2, 6, 3, 141));
    auto panel = [&](float u0, float u1, float v0, float v1) {
        if (u > u0 && u < u1 && v > v0 && v < v1) {
            float e = std::min(std::min(u - u0, u1 - u), std::min(v - v0, v1 - v));
            c = c * (e < 0.02f ? (u - u0 < 0.02f || v - v0 < 0.02f ? 0.7f : 1.2f) : 0.94f);
        }
    };
    panel(0.14f, 0.86f, 0.08f, 0.46f);
    panel(0.14f, 0.86f, 0.54f, 0.92f);
    if (u > 0.08f && u < 0.14f && v > 0.5f && v < 0.56f) c = Rgb{200, 170, 90}; // handtaget
    return toColor(c);
}

// Inplastad rundbal: vit plast med lindningar.
Color balePlastic(float u, float v, int, int) {
    float band = fractf((u * 6.0f + v * 2.0f));
    Rgb c = Rgb{236, 238, 232} * (0.94f + 0.05f * std::sin(band * 6.2831f));
    if (band < 0.03f) c = c * 0.88f;
    c = c * (0.95f + 0.06f * fbm(u, v, 8, 8, 3, 151));
    return toColor(c);
}

Color straw(float u, float v, int x, int y) {
    float s = fbm(u, v, 24, 3, 3, 157);
    float t = rnd01((uint32_t)(x / 2), (uint32_t)(y / 9), 163);
    Rgb c = lerp(Rgb{186, 150, 74}, Rgb{226, 198, 118}, s * 0.6f + t * 0.4f);
    float tw = std::min(std::fabs(v - 0.3f), std::fabs(v - 0.7f));
    if (tw < 0.012f) c = Rgb{120, 96, 60};
    return toColor(c);
}

Color greenMetal(float u, float v, int, int) {
    const int ribs = 10;
    float f = fractf(u * ribs);
    float prof = 0.5f + 0.5f * std::cos(f * 2 * PI);
    Rgb c = Rgb{84, 104, 90} * (0.88f + 0.22f * prof) * (0.92f + 0.12f * fbm(u, v, 4, 3, 3, 167));
    return toColor(c);
}

Color solid(Rgb c) { return toColor(c); }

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
    tex[M_ROOF_METAL] = up(makeImage(512, 512, roofMetal));
    tex[M_ROOF_TILE] = up(makeImage(512, 512, roofTile));
    tex[M_STONE] = up(makeImage(512, 512, stone));
    tex[M_CONCRETE] = up(makeImage(512, 512, concrete));
    tex[M_SILO] = up(makeImage(256, 256, siloStaves));
    tex[M_PAINT_RED] = up(makeImage(64, 64, [](float u, float v, int, int) {
        return toColor(Rgb{168, 40, 30} * (0.9f + 0.12f * fbm(u, v, 4, 4, 3, 221)));
    }));
    tex[M_PAINT_BLUE] = up(makeImage(64, 64, [](float u, float v, int, int) {
        return toColor(Rgb{44, 82, 140} * (0.88f + 0.14f * fbm(u, v, 4, 4, 3, 223)));
    }));
    // Rundvirke som stått ute länge: grått, med fibrer på längden, sprickor och lav.
    tex[M_POLE] = up(makeImage(128, 256, [](float u, float v, int, int) {
        float grain = fbm(u, v, 16, 2, 4, 241);
        Rgb c = lerp(Rgb{86, 82, 76}, Rgb{122, 116, 106}, grain);
        c = c * (0.9f + 0.15f * fbm(u, v, 4, 8, 3, 243));
        float crack = fbm(u, v, 48, 1, 2, 247) * sm(0.3f, 0.7f, fbm(u, v, 2, 3, 2, 249));
        c = c * (1.0f - 0.3f * sm(0.66f, 0.74f, crack));
        float lichen = sm(0.7f, 0.85f, fbm(u, v, 5, 10, 3, 251));
        c = lerp(c, Rgb{128, 136, 104}, lichen * 0.35f);
        return toColor(c);
    }));
    tex[M_CARDBOARD] = up(makeImage(64, 64, [](float u, float v, int, int) {
        Rgb c = Rgb{176, 138, 92} * (0.9f + 0.12f * fbm(u, v, 4, 4, 3, 227));
        if (std::fabs(v - 0.5f) < 0.04f) c = Rgb{196, 176, 140}; // tejp
        return toColor(c);
    }));
    tex[M_GLASS_BARN] = up(makeImage(128, 128, glassBarn));
    tex[M_GLASS_HOUSE] = up(makeImage(256, 256, glassHouse));
    tex[M_WOOD] = up(makeImage(256, 256, greyWood));
    tex[M_DOOR] = up(makeImage(128, 256, houseDoor));
    tex[M_BALE] = up(makeImage(256, 256, balePlastic));
    tex[M_STRAW] = up(makeImage(256, 256, straw));
    tex[M_GREEN_METAL] = up(makeImage(256, 256, greenMetal));
    tex[M_BLACK] = up(makeImage(4, 4, [](float, float, int, int) { return solid({44, 44, 46}); }));
    // Grässtrån: mörka vid roten och ljusa i toppen (rad 0 är toppen). Kolumnerna
    // ger olika nyanser, och strået väljer en kolumn.
    tex[M_GRASS] = up(makeImage(8, 64, [](float u, float v, int, int) {
        Rgb top = lerp(Rgb{104, 142, 52}, Rgb{126, 152, 62}, u);
        Rgb mid = lerp(Rgb{62, 104, 32}, Rgb{78, 112, 36}, u);
        Rgb base = Rgb{34, 60, 20};
        Rgb c = v < 0.5f ? lerp(top, mid, v * 2) : lerp(mid, base, (v - 0.5f) * 2);
        if (u > 0.8f) c = lerp(c, Rgb{168, 160, 92}, (1 - v) * 0.6f); // några torra strån
        return toColor(c);
    }));
    // Potatisskal: ljusbrunt med prickar och några ögon.
    tex[M_POTATO] = up(makeImage(128, 128, [](float u, float v, int, int) {
        float n = fbm(u, v, 6, 6, 4, 191);
        Rgb c = lerp(Rgb{150, 120, 84}, Rgb{120, 94, 64}, n);
        float dots = fbm(u, v, 24, 24, 2, 193);
        c = c * (1.0f - 0.12f * sm(0.62f, 0.75f, dots));
        float eye = fbm(u, v, 5, 5, 1, 197);
        if (eye > 0.8f) c = lerp(c, Rgb{110, 78, 50}, sm(0.8f, 0.86f, eye));
        return toColor(c);
    }));
    // Galvaniserad plåt: ljusgrå med zinkblommor och lite mörkare fläckar.
    tex[M_ZINC] = up(makeImage(256, 256, [](float u, float v, int, int) {
        float n = fbm(u, v, 8, 8, 3, 261);
        float spangle = fbm(u, v, 22, 22, 1, 263);
        Rgb c = lerp(Rgb{126, 132, 137}, Rgb{152, 157, 160}, n);
        c = c * (0.95f + 0.07f * sm(0.4f, 0.6f, spangle));
        c = c * (1.0f - 0.06f * sm(0.7f, 0.9f, fbm(u, v, 3, 3, 3, 265)));
        return toColor(c);
    }));
    // Vatten i baljan: grågrönt och lite grumligt, med ljusa krusningar.
    tex[M_WATER] = up(makeImage(128, 128, [](float u, float v, int, int) {
        float n = fbm(u, v, 4, 4, 3, 271);
        float ripple = fbm(u, v, 12, 12, 2, 273);
        Rgb c = lerp(Rgb{58, 82, 84}, Rgb{84, 110, 108}, n);
        c = lerp(c, Rgb{150, 170, 168}, sm(0.66f, 0.78f, ripple) * 0.5f);
        return toColor(c);
    }));
    // Ljus furu i liggande brädor, med mörka springor.
    tex[M_CRATE] = up(makeImage(128, 128, [](float u, float v, int, int) {
        float row = fractf(v * 4.0f);
        Rgb c = lerp(Rgb{186, 148, 100}, Rgb{208, 172, 122}, fbm(u, v, 2, 16, 4, 281));
        c = c * (0.92f + 0.12f * rnd01((uint32_t)(v * 4.0f), 7, 283));
        if (row < 0.06f) c = c * 0.45f;
        return toColor(c);
    }));
    // Frityrolja: gyllene med bubblor.
    tex[M_OIL] = up(makeImage(128, 128, [](float u, float v, int, int) {
        Rgb c = lerp(Rgb{112, 66, 16}, Rgb{164, 104, 28}, fbm(u, v, 4, 4, 3, 291));
        float bub = fbm(u, v, 20, 20, 1, 293);
        c = lerp(c, Rgb{230, 190, 100}, sm(0.72f, 0.8f, bub) * 0.6f);
        return toColor(c);
    }));
    // Gjutjärn: nästan svart och lite ojämnt.
    tex[M_IRON] = up(makeImage(128, 128, [](float u, float v, int, int) {
        float n = fbm(u, v, 6, 6, 4, 301);
        return toColor(lerp(Rgb{34, 33, 34}, Rgb{60, 58, 56}, n));
    }));
    // Glöd under grytan.
    tex[M_EMBER] = up(makeImage(64, 64, [](float u, float v, int, int) {
        float n = fbm(u, v, 5, 5, 3, 311);
        return toColor(lerp(Rgb{120, 30, 10}, Rgb{255, 150, 40}, sm(0.35f, 0.75f, n)));
    }));
    // Tvättad potatis: renare och ljusare skal.
    tex[M_POTATO_WASHED] = up(makeImage(128, 128, [](float u, float v, int, int) {
        float n = fbm(u, v, 6, 6, 4, 321);
        Rgb c = lerp(Rgb{204, 168, 112}, Rgb{178, 142, 94}, n);
        float eye = fbm(u, v, 5, 5, 1, 197);
        if (eye > 0.8f) c = lerp(c, Rgb{150, 110, 70}, sm(0.8f, 0.86f, eye));
        return toColor(c);
    }));
    // Skalad potatis: blekgul med skalrester och fasetter efter kniven.
    tex[M_POTATO_PEELED] = up(makeImage(128, 128, [](float u, float v, int, int) {
        float facet = fbm(u, v, 7, 5, 1, 331);
        Rgb c = lerp(Rgb{204, 174, 100}, Rgb{226, 200, 128}, sm(0.3f, 0.7f, facet));
        float skin = fbm(u, v, 9, 9, 2, 333);
        c = lerp(c, Rgb{176, 140, 92}, sm(0.78f, 0.84f, skin));
        return toColor(c);
    }));
    tex[M_FRIES] = up(makeImage(16, 64, [](float, float v, int, int) {
        return toColor(lerp(Rgb{246, 206, 104}, Rgb{214, 150, 54}, sm(0.7f, 1.0f, v)));
    }));
    {
        // Skylten på gårdsståndet.
        Image img = makeImage(512, 128, [](float u, float v, int, int) {
            Rgb c = Rgb{196, 166, 112} * (0.85f + 0.2f * fbm(u, v, 3, 12, 4, 171));
            if (std::min(std::min(u, 1 - u) * 4.0f, std::min(v, 1 - v)) < 0.06f) c = c * 0.7f;
            return toColor(c);
        });
        const char* label = "POTATOES";
        float size = 92;
        Vector2 m = MeasureTextEx(assets::bold, label, size, 4);
        ImageDrawTextEx(&img, assets::bold, label, {(512 - m.x) * 0.5f, (128 - m.y) * 0.5f + 4}, size, 4, {120, 40, 30, 255});
        tex[M_SIGN] = up(img);
    }
    {
        // Griffeltavlan vid ståndet: dagens priser, hämtade ur tabellen med saker.
        Image img = makeImage(256, 352, [](float u, float v, int, int) {
            Rgb c = lerp(Rgb{34, 44, 40}, Rgb{48, 58, 52}, fbm(u, v, 3, 4, 4, 401));
            return toColor(lerp(c, Rgb{90, 98, 92}, sm(0.62f, 0.9f, fbm(u, v, 5, 7, 3, 403)) * 0.35f)); // kritdamm
        });
        const Color chalk = {236, 234, 222, 235};
        const char* head = "TODAY";
        Vector2 hm = MeasureTextEx(assets::bold, head, 54, 3);
        ImageDrawTextEx(&img, assets::bold, head, {(256 - hm.x) * 0.5f, 16}, 54, 3, chalk);
        ImageDrawRectangle(&img, 40, 78, 176, 3, chalk);
        float y = 96;
        for (const sk::ItemDef& it : sk::content().items) {
            // "Washed Potatoes" blir "Washed", så att det får plats på tavlan.
            std::string name = it.plural.substr(0, it.plural.find(' ')), val = std::to_string(it.value);
            ImageDrawTextEx(&img, assets::body, name.c_str(), {22, y}, 34, 1, chalk);
            Vector2 vm = MeasureTextEx(assets::bold, val.c_str(), 38, 1);
            ImageDrawTextEx(&img, assets::bold, val.c_str(), {234 - vm.x, y - 2}, 38, 1, {250, 214, 120, 245});
            y += 58;
        }
        tex[M_CHALK] = up(img);
    }
    {
        // Vägskylten ut mot vägen till boningshuset.
        Image img = makeImage(1024, 400, [](float u, float v, int, int) {
            Rgb c = Rgb{238, 232, 214} * (0.9f + 0.12f * fbm(u, v, 4, 10, 4, 411));
            float edge = std::min(std::min(u, 1 - u) * 2.56f, std::min(v, 1 - v));
            if (edge < 0.07f) c = Rgb{168, 44, 36} * (0.9f + 0.1f * fbm(u, v, 8, 8, 2, 413));
            else if (edge < 0.085f) c = c * 0.8f;
            return toColor(c);
        });
        const char* l1 = "FRESH POTATOES";
        Vector2 m1 = MeasureTextEx(assets::bold, l1, 150, 6);
        float s1 = std::min(150.0f, 150.0f * 900 / m1.x);
        m1 = MeasureTextEx(assets::bold, l1, s1, 6);
        ImageDrawTextEx(&img, assets::bold, l1, {(1024 - m1.x) * 0.5f, 70}, s1, 6, {160, 40, 32, 255});
        const char* l2 = "FARM STAND - OPEN DAILY";
        Vector2 m2 = MeasureTextEx(assets::bold, l2, 64, 3);
        ImageDrawTextEx(&img, assets::bold, l2, {(1024 - m2.x) * 0.5f, 250}, 64, 3, {58, 92, 48, 255});
        tex[M_ROADSIGN] = up(img);
    }
    // Blad och blommor i tunnorna.
    tex[M_LEAVES] = up(makeImage(128, 128, [](float u, float v, int, int) {
        Rgb c = lerp(Rgb{46, 86, 34}, Rgb{92, 140, 52}, fbm(u, v, 10, 10, 3, 421));
        float f = fbm(u, v, 14, 14, 1, 423);
        uint32_t cell = hash3((uint32_t)(u * 14), (uint32_t)(v * 14), 425);
        Rgb flower = (cell % 3 == 0) ? Rgb{226, 62, 70} : (cell % 3 == 1) ? Rgb{250, 210, 70} : Rgb{246, 240, 236};
        return toColor(lerp(c, flower, sm(0.74f, 0.8f, f)));
    }));
    // Lantbruksmaskiner: orangeröd lack med repor, nötta fläckar och lite rost.
    tex[M_MACHINE] = up(makeImage(256, 256, [](float u, float v, int, int) {
        Rgb c = lerp(Rgb{148, 46, 26}, Rgb{174, 62, 32}, fbm(u, v, 4, 4, 4, 431));
        float scratch = fbm(u, v, 40, 3, 2, 433);
        c = lerp(c, Rgb{120, 104, 92}, sm(0.74f, 0.8f, scratch) * 0.5f);
        float rust = sm(0.68f, 0.82f, fbm(u, v, 6, 6, 3, 435));
        c = lerp(c, Rgb{110, 58, 32}, rust * 0.45f);
        return toColor(c);
    }));
    // Bandets gummi: nästan svart, med fina längsgående ränder och damm.
    // Jute: en grov väv i ljusbrunt, med trådar åt två håll och lite smuts.
    tex[M_BURLAP] = up(makeImage(128, 128, [](float u, float v, int, int) {
        float wu = std::sin(u * 2 * PI * 24), wv = std::sin(v * 2 * PI * 24);
        float weave = (fractf(u * 12) < 0.5f) == (fractf(v * 12) < 0.5f) ? 0.5f + 0.5f * wu : 0.5f + 0.5f * wv;
        Rgb c = lerp(Rgb{150, 118, 74}, Rgb{196, 162, 110}, weave * 0.7f + 0.3f * fbm(u, v, 6, 6, 3, 451));
        c = c * (1.0f - 0.25f * sm(0.65f, 0.9f, fbm(u, v, 3, 3, 3, 453)));
        return toColor(c);
    }));
    // Pappersbåten för chips: vit med röda ränder.
    tex[M_CHIPBOAT] = up(makeImage(64, 64, [](float u, float, int, int) {
        return toColor(fractf(u * 4) < 0.5f ? Rgb{204, 46, 40} : Rgb{242, 236, 224});
    }));
    // Karborundum: grå och sträv, med en ljusare spiral så att man ser rullen snurra.
    tex[M_CARBORUNDUM] = up(makeImage(128, 128, [](float u, float v, int x, int y) {
        float grain = rnd01((uint32_t)x, (uint32_t)y, 461) * 0.5f + 0.5f * fbm(u, v, 16, 16, 2, 463);
        Rgb c = lerp(Rgb{40, 42, 44}, Rgb{84, 86, 86}, grain);
        float helix = fractf(u * 2 + v * 2);
        c = lerp(c, Rgb{118, 120, 116}, 1.0f - sm(0.06f, 0.12f, std::fabs(helix - 0.5f)));
        return toColor(c);
    }));
    tex[M_RUBBER] = up(makeImage(64, 128, [](float u, float v, int, int) {
        float stripe = fbm(u, v, 24, 1, 2, 441);
        Rgb c = lerp(Rgb{34, 34, 36}, Rgb{52, 51, 50}, stripe);
        c = lerp(c, Rgb{104, 92, 76}, sm(0.6f, 0.85f, fbm(u, v, 5, 9, 3, 443)) * 0.35f); // jord från potatisen
        return toColor(c);
    }));
    // Hålad plåt till tvättrumman: zink med runda hål i rader.
    tex[M_PERFORATED] = up(makeImage(256, 256, [](float u, float v, int, int) {
        Rgb c = lerp(Rgb{128, 134, 138}, Rgb{150, 156, 158}, fbm(u, v, 6, 6, 3, 451));
        const float n = 14.0f;
        float fu = fractf(u * n + (((int)(v * n)) % 2) * 0.5f) - 0.5f, fv = fractf(v * n) - 0.5f;
        float d = std::sqrt(fu * fu + fv * fv);
        c = lerp(c, Rgb{70, 74, 74}, 1.0f - sm(0.14f, 0.2f, d));
        return toColor(c);
    }));
    // Vimplar: fyra färger i rader, var vimpel tar en rad.
    tex[M_BUNTING] = up(makeImage(16, 64, [](float, float v, int, int) {
        const Rgb cols[4] = {{204, 52, 44}, {244, 196, 60}, {56, 108, 176}, {240, 236, 226}};
        return toColor(cols[std::min(3, (int)(v * 4))]);
    }));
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

// ------------------------------------------------------------ fönster och dörrar
// En vägg sedd framifrån: origin är väggens nedre vänstra hörn, right och out är
// enhetsvektorer. Allt läggs som tunna lager utanpå väggen.
struct Wall {
    Vector3 origin, right, out;
    Vector3 at(float x, float y, float d) const {
        return Vector3Add(origin, Vector3Add(Vector3Scale(right, x), Vector3Add({0, y, 0}, Vector3Scale(out, d))));
    }
};

// Platt list (låda) på väggen, från (x0,y0) till (x1,y1), d tjock.
void trim(Builder& b, const Wall& w, int m, float x0, float y0, float x1, float y1, float d) {
    Vector3 c = w.at((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, d * 0.5f);
    float yaw = std::atan2(w.right.z, w.right.x) * -1.0f;
    b.box(m, c, {x1 - x0, y1 - y0, d}, yaw, true);
}

void window(Builder& b, const Wall& w, int glass, float cx, float y0, float wd, float ht, int vbars, int hbars, bool sill) {
    float x0 = cx - wd * 0.5f, x1 = cx + wd * 0.5f, y1 = y0 + ht;
    b.quad(glass, w.at(x0, y0, 0.012f), w.at(x1, y0, 0.012f), w.at(x1, y1, 0.012f), w.at(x0, y1, 0.012f));
    float f = 0.11f, d = 0.06f;
    trim(b, w, M_WHITE, x0 - f, y0 - f, x1 + f, y0, d);       // nedre
    trim(b, w, M_WHITE, x0 - f, y1, x1 + f, y1 + f * 1.2f, d); // övre
    trim(b, w, M_WHITE, x0 - f, y0, x0, y1, d);
    trim(b, w, M_WHITE, x1, y0, x1 + f, y1, d);
    for (int i = 1; i <= vbars; i++) {
        float x = x0 + wd * i / (vbars + 1);
        trim(b, w, M_WHITE, x - 0.025f, y0, x + 0.025f, y1, 0.035f);
    }
    for (int i = 1; i <= hbars; i++) {
        float y = y0 + ht * i / (hbars + 1);
        trim(b, w, M_WHITE, x0, y - 0.022f, x1, y + 0.022f, 0.035f);
    }
    if (sill) trim(b, w, M_WHITE, x0 - f - 0.04f, y0 - f - 0.05f, x1 + f + 0.04f, y0 - f, 0.13f);
}

// Ladans stora port: två dörrblad med vita ramar och kryss.
void barnDoor(Builder& b, const Wall& w, float cx, float y0, float wd, float ht) {
    float x0 = cx - wd * 0.5f, x1 = cx + wd * 0.5f, y1 = y0 + ht;
    b.quad(M_RED, w.at(x0, y0, 0.03f), w.at(x1, y0, 0.03f), w.at(x1, y1, 0.03f), w.at(x0, y1, 0.03f), 1, 3);
    float f = 0.16f, d = 0.08f;
    trim(b, w, M_WHITE, x0 - f, y1, x1 + f, y1 + f, d);
    trim(b, w, M_WHITE, x0 - f, y0, x0, y1, d);
    trim(b, w, M_WHITE, x1, y0, x1 + f, y1, d);
    trim(b, w, M_WHITE, cx - 0.06f, y0, cx + 0.06f, y1, d);
    for (int side = 0; side < 2; side++) {
        float a0 = side == 0 ? x0 : cx, a1 = side == 0 ? cx : x1;
        trim(b, w, M_WHITE, a0, y0, a1, y0 + 0.14f, d);
        trim(b, w, M_WHITE, a0, (y0 + y1) * 0.5f - 0.07f, a1, (y0 + y1) * 0.5f + 0.07f, d);
        // Kryss: två snedställda lister i varje fält.
        for (int half = 0; half < 2; half++) {
            float b0 = half == 0 ? y0 + 0.14f : (y0 + y1) * 0.5f + 0.07f;
            float b1 = half == 0 ? (y0 + y1) * 0.5f - 0.07f : y1;
            for (int diag = 0; diag < 2; diag++) {
                Vector3 p0 = w.at(diag ? a1 : a0, b0, 0.0f), p1 = w.at(diag ? a0 : a1, b1, 0.0f);
                Vector3 mid = Vector3Scale(Vector3Add(p0, p1), 0.5f);
                mid = Vector3Add(mid, Vector3Scale(w.out, 0.05f));
                float len = Vector3Distance(p0, p1);
                float ang = std::atan2(b1 - b0, (diag ? -1.0f : 1.0f) * (a1 - a0));
                // Listen ligger i väggens plan: vrid runt väggens normal.
                Matrix rot = MatrixMultiply(MatrixRotateZ(ang), MatrixIdentity());
                Vector3 R = w.right, U = {0, 1, 0}, O = w.out;
                Matrix basis = {R.x, U.x, O.x, 0, R.y, U.y, O.y, 0, R.z, U.z, O.z, 0, 0, 0, 0, 1};
                Matrix full = MatrixMultiply(MatrixMultiply(rot, basis), MatrixTranslate(mid.x, mid.y, mid.z));
                float hx = len * 0.5f - 0.05f, hy = 0.07f, hz = 0.04f;
                auto P = [&](float x, float y, float z) { return Vector3Transform({x, y, z}, full); };
                b.quad(M_WHITE, P(-hx, -hy, hz), P(hx, -hy, hz), P(hx, hy, hz), P(-hx, hy, hz));
                b.quad(M_WHITE, P(-hx, hy, -hz), P(-hx, hy, hz), P(hx, hy, hz), P(hx, hy, -hz));
                b.quad(M_WHITE, P(hx, -hy, -hz), P(hx, -hy, hz), P(-hx, -hy, hz), P(-hx, -hy, -hz));
            }
        }
    }
}

// ------------------------------------------------------------ ladan
// 24 x 12 m, röd med vita knutar, mansardtak av plåt.
ModelInfo buildBarn() {
    Builder b;
    const float W = 24, D = 12, EAVE = 5.2f, FOUND = 0.7f;
    const float hx = W * 0.5f, hz = D * 0.5f;
    // Takprofilen (z, y) från takfoten till nocken.
    Vector2 E = {hz, EAVE}, K = {4.3f, 8.4f}, R = {0, 10.4f};
    Vector2 dir = Vector2Normalize(Vector2Subtract(E, K));
    Vector2 E2 = Vector2Add(E, Vector2Scale(dir, 0.55f)); // takfoten sticker ut
    const float X = hx + 0.38f;

    // Grunden.
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.9f, p.y); };
    b.box(M_STONE, {0, FOUND * 0.5f, 0}, {W + 0.14f, FOUND, D + 0.14f});

    // Väggarna.
    b.ao = wallAO(EAVE);
    b.quad(M_RED, {-hx, FOUND - 0.05f, hz}, {hx, FOUND - 0.05f, hz}, {hx, EAVE, hz}, {-hx, EAVE, hz}, 8, 4);
    b.quad(M_RED, {hx, FOUND - 0.05f, -hz}, {-hx, FOUND - 0.05f, -hz}, {-hx, EAVE, -hz}, {hx, EAVE, -hz}, 8, 4);
    for (int s = -1; s <= 1; s += 2) {
        float x = s * hx;
        Vector3 a = {x, FOUND - 0.05f, s * hz}, bb = {x, FOUND - 0.05f, -s * hz};
        b.quad(M_RED, a, bb, {x, EAVE, -s * hz}, {x, EAVE, s * hz}, 4, 4);
        b.ao = flatAO;
        b.poly(M_RED, {{x, EAVE, s * E.x}, {x, EAVE, -s * E.x}, {x, K.y, -s * K.x}, {x, R.y, 0}, {x, K.y, s * K.x}});
        b.ao = wallAO(EAVE);
    }
    // Knutbrädor och list under takfoten.
    b.ao = wallAO(EAVE);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            b.box(M_WHITE, {sx * (hx - 0.06f), (FOUND + EAVE) * 0.5f, sz * (hz - 0.06f)}, {0.3f, EAVE - FOUND, 0.3f});
    b.box(M_WHITE, {0, EAVE - 0.35f, hz + 0.03f}, {W, 0.3f, 0.08f});
    b.box(M_WHITE, {0, EAVE - 0.35f, -hz - 0.03f}, {W, 0.3f, 0.08f});

    // Taket: fyra plåtfält, takfotsbräda och vindskivor.
    b.ao = flatAO;
    for (int s = -1; s <= 1; s += 2) {
        Vector2 pts[3] = {E2, K, R};
        for (int k = 0; k < 2; k++) {
            Vector2 p0 = pts[k], p1 = pts[k + 1];
            if (s > 0)
                b.quad(M_ROOF_METAL, {-X, p0.y, p0.x}, {X, p0.y, p0.x}, {X, p1.y, p1.x}, {-X, p1.y, p1.x}, 6, 2);
            else
                b.quad(M_ROOF_METAL, {X, p0.y, -p0.x}, {-X, p0.y, -p0.x}, {-X, p1.y, -p1.x}, {X, p1.y, -p1.x}, 6, 2);
        }
        b.box(M_WHITE, {0, E2.y - 0.12f, s * (E2.x + 0.02f)}, {2 * X, 0.26f, 0.06f});
        // Vindskivor längs gavlarnas takkant.
        for (int g = -1; g <= 1; g += 2) {
            float x = g * (X - 0.02f);
            for (int k = 0; k < 2; k++) {
                Vector2 p0 = pts[k], p1 = pts[k + 1];
                Vector3 a = {x, p0.y - 0.3f, s * p0.x}, c = {x, p1.y, s * p1.x};
                Vector3 bb = {x, p1.y - 0.3f, s * p1.x}, d = {x, p0.y, s * p0.x};
                if (g * s > 0) b.quad(M_WHITE, a, bb, c, d);
                else b.quad(M_WHITE, bb, a, d, c);
            }
        }
    }
    b.box(M_ROOF_METAL, {0, R.y + 0.05f, 0}, {2 * X, 0.14f, 0.5f}); // nockplåt
    // Två ventilationshuvar på nocken med luckor av snedställda ribbor, och
    // en vindflöjel på den östra.
    for (int s = -1; s <= 1; s += 2) {
        float cx = s * 5.0f, y0 = R.y + 1.05f, hw = 0.55f;
        b.box(M_WHITE, {cx, R.y + 0.35f, 0}, {1.1f, 1.4f, 1.1f});
        for (int side = 0; side < 4; side++) {
            float yaw = side * PI / 2;
            Vector3 out = {std::sin(yaw), 0, std::cos(yaw)};
            Vector3 c = {cx + out.x * (hw + 0.005f), R.y + 0.6f, out.z * (hw + 0.005f)};
            b.box(M_BLACK, c, {0.74f, 0.62f, 0.02f}, yaw);
            for (int k = 0; k < 5; k++) {
                Vector3 sc = {c.x + out.x * 0.03f, R.y + 0.36f + k * 0.12f, c.z + out.z * 0.03f};
                b.box(M_WHITE, sc, {0.74f, 0.035f, 0.05f}, yaw);
            }
        }
        b.box(M_WHITE, {cx, y0 + 0.02f, 0}, {1.3f, 0.08f, 1.3f});
        b.poly(M_ROOF_METAL, {{cx - 0.75f, y0 + 0.06f, 0.75f}, {cx + 0.75f, y0 + 0.06f, 0.75f}, {cx, y0 + 0.66f, 0}});
        b.poly(M_ROOF_METAL, {{cx + 0.75f, y0 + 0.06f, -0.75f}, {cx - 0.75f, y0 + 0.06f, -0.75f}, {cx, y0 + 0.66f, 0}});
        b.poly(M_ROOF_METAL, {{cx + 0.75f, y0 + 0.06f, 0.75f}, {cx + 0.75f, y0 + 0.06f, -0.75f}, {cx, y0 + 0.66f, 0}});
        b.poly(M_ROOF_METAL, {{cx - 0.75f, y0 + 0.06f, -0.75f}, {cx - 0.75f, y0 + 0.06f, 0.75f}, {cx, y0 + 0.66f, 0}});
        if (s > 0) {
            float vy = y0 + 0.66f;
            b.cylinder(M_BLACK, {cx, vy - 0.05f, 0}, 0.025f, 1.3f, 6);
            b.box(M_BLACK, {cx, vy + 0.75f, 0}, {0.9f, 0.025f, 0.025f});        // öst-väst
            b.box(M_BLACK, {cx, vy + 0.75f, 0}, {0.025f, 0.025f, 0.9f});        // nord-syd
            b.box(M_BLACK, {cx, vy + 1.08f, 0}, {1.0f, 0.035f, 0.035f}, 0.6f); // pilen
            b.poly(M_BLACK, {{cx + 0.42f * std::cos(0.6f), vy + 1.0f, -0.42f * std::sin(0.6f)},
                             {cx + 0.62f * std::cos(0.6f), vy + 1.08f, -0.62f * std::sin(0.6f)},
                             {cx + 0.42f * std::cos(0.6f), vy + 1.16f, -0.42f * std::sin(0.6f)}});
            b.poly(M_BLACK, {{cx + 0.42f * std::cos(0.6f), vy + 1.16f, -0.42f * std::sin(0.6f)},
                             {cx + 0.62f * std::cos(0.6f), vy + 1.08f, -0.62f * std::sin(0.6f)},
                             {cx + 0.42f * std::cos(0.6f), vy + 1.0f, -0.42f * std::sin(0.6f)}});
            b.box(M_BLACK, {cx - 0.4f * std::cos(0.6f), vy + 1.08f, 0.4f * std::sin(0.6f)}, {0.26f, 0.22f, 0.015f}, 0.6f + PI / 2);
            b.cylinder(M_BLACK, {cx, vy + 1.25f, 0}, 0.05f, 0.08f, 6);
        }
    }
    // Hängrännor längs takfoten och stuprör i hörnen.
    for (int s = -1; s <= 1; s += 2) {
        b.box(M_ROOF_METAL, {0, E2.y - 0.3f, s * (E2.x + 0.1f)}, {2 * X, 0.14f, 0.16f});
        for (int g = -1; g <= 1; g += 2) {
            Vector3 top = {g * (hx - 0.35f), E2.y - 0.3f, s * (E2.x + 0.1f)};
            b.box(M_ROOF_METAL, {top.x, (top.y + FOUND) * 0.5f - 0.05f, s * (hz + 0.12f)}, {0.1f, top.y - FOUND + 0.1f, 0.1f});
            b.box(M_ROOF_METAL, {top.x, top.y - 0.1f, s * ((hz + E2.x) * 0.5f + 0.1f)}, {0.1f, 0.1f, E2.x - hz});
            b.box(M_ROOF_METAL, {top.x, 0.08f, s * (hz + 0.28f)}, {0.12f, 0.08f, 0.4f}); // utkastare
        }
    }

    // Framsidan: port i mitten och fönster.
    b.ao = wallAO(EAVE);
    Wall front{{-hx, 0, hz}, {1, 0, 0}, {0, 0, 1}};
    barnDoor(b, front, hx, FOUND, 4.2f, 3.9f);
    for (float x : {1.6f, 4.4f, 7.2f, 18.0f, 20.4f, 22.6f}) window(b, front, M_GLASS_BARN, x, 2.2f, 1.0f, 0.8f, 1, 1, false);
    // En vanlig dörr till höger om porten.
    b.quad(M_RED, front.at(15.2f, FOUND, 0.03f), front.at(16.2f, FOUND, 0.03f), front.at(16.2f, FOUND + 2.1f, 0.03f),
           front.at(15.2f, FOUND + 2.1f, 0.03f));
    trim(b, front, M_WHITE, 15.08f, FOUND, 15.2f, FOUND + 2.1f, 0.07f);
    trim(b, front, M_WHITE, 16.2f, FOUND, 16.32f, FOUND + 2.1f, 0.07f);
    trim(b, front, M_WHITE, 15.08f, FOUND + 2.1f, 16.32f, FOUND + 2.24f, 0.07f);
    // Lampor bredvid porten och över dörren.
    for (float x : {hx + 2.65f, 15.7f}) {
        float y = x > 15.0f ? FOUND + 2.55f : FOUND + 3.4f;
        b.box(M_BLACK, front.at(x, y, 0.12f), {0.06f, 0.06f, 0.24f});
        b.poly(M_BLACK, {front.at(x - 0.16f, y - 0.16f, 0.36f), front.at(x + 0.16f, y - 0.16f, 0.36f), front.at(x, y - 0.02f, 0.24f)});
        b.cylinder(M_BLACK, front.at(x, y - 0.2f, 0.24f), 0.18f, 0.14f, 10, false, 0.05f);
        b.cylinder(M_WHITE, front.at(x, y - 0.22f, 0.24f), 0.07f, 0.06f, 8, true);
    }
    // Baksidan.
    Wall back{{hx, 0, -hz}, {-1, 0, 0}, {0, 0, -1}};
    for (float x : {3.0f, 7.0f, 11.0f, 15.0f, 19.0f, 22.0f}) window(b, back, M_GLASS_BARN, x, 2.2f, 1.0f, 0.8f, 1, 1, false);
    // Gavlarna: höluckor och fönster.
    for (int s = -1; s <= 1; s += 2) {
        Wall g{{s * hx, 0, s * hz}, {0, 0, (float)-s}, {(float)s, 0, 0}};
        window(b, g, M_GLASS_BARN, 3.0f, 2.2f, 1.0f, 0.8f, 1, 1, false);
        window(b, g, M_GLASS_BARN, 9.0f, 2.2f, 1.0f, 0.8f, 1, 1, false);
        float cx = hz, y0 = 5.9f, wd = 2.4f, ht = 2.1f;
        b.quad(M_RED, g.at(cx - wd / 2, y0, 0.03f), g.at(cx + wd / 2, y0, 0.03f), g.at(cx + wd / 2, y0 + ht, 0.03f),
               g.at(cx - wd / 2, y0 + ht, 0.03f));
        trim(b, g, M_WHITE, cx - wd / 2 - 0.14f, y0 - 0.14f, cx + wd / 2 + 0.14f, y0, 0.07f);
        trim(b, g, M_WHITE, cx - wd / 2 - 0.14f, y0 + ht, cx + wd / 2 + 0.14f, y0 + ht + 0.14f, 0.07f);
        trim(b, g, M_WHITE, cx - wd / 2 - 0.14f, y0, cx - wd / 2, y0 + ht, 0.07f);
        trim(b, g, M_WHITE, cx + wd / 2, y0, cx + wd / 2 + 0.14f, y0 + ht, 0.07f);
        trim(b, g, M_WHITE, cx - 0.05f, y0, cx + 0.05f, y0 + ht, 0.07f);
        window(b, g, M_GLASS_BARN, cx, 8.6f, 0.8f, 0.6f, 1, 0, false);
    }
    return b.finish();
}

// ------------------------------------------------------------ boningshuset
// Två våningar, gul panel, vita knutar och fönster med gardiner, tegeltak.
ModelInfo buildHouse() {
    Builder b;
    const float W = 11, D = 8.4f, EAVE = 5.8f, FOUND = 0.6f;
    const float hx = W * 0.5f, hz = D * 0.5f;
    const float pitch = 38 * DEG2RAD;
    const float RIDGE = EAVE + hz * std::tan(pitch);
    const float OH = 0.5f; // takfot
    const float X = hx + 0.35f;

    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.8f, p.y); };
    b.box(M_STONE, {0, FOUND * 0.5f, 0}, {W + 0.12f, FOUND, D + 0.12f});

    b.ao = wallAO(EAVE);
    b.quad(M_YELLOW, {-hx, FOUND - 0.05f, hz}, {hx, FOUND - 0.05f, hz}, {hx, EAVE, hz}, {-hx, EAVE, hz}, 4, 4);
    b.quad(M_YELLOW, {hx, FOUND - 0.05f, -hz}, {-hx, FOUND - 0.05f, -hz}, {-hx, EAVE, -hz}, {hx, EAVE, -hz}, 4, 4);
    for (int s = -1; s <= 1; s += 2) {
        float x = s * hx;
        b.quad(M_YELLOW, {x, FOUND - 0.05f, s * hz}, {x, FOUND - 0.05f, -s * hz}, {x, EAVE, -s * hz}, {x, EAVE, s * hz}, 3, 4);
        b.ao = flatAO;
        b.poly(M_YELLOW, {{x, EAVE, s * hz}, {x, EAVE, -s * hz}, {x, RIDGE, 0}});
        b.ao = wallAO(EAVE);
    }
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            b.box(M_WHITE, {sx * (hx - 0.05f), (FOUND + EAVE) * 0.5f, sz * (hz - 0.05f)}, {0.24f, EAVE - FOUND, 0.24f});
    b.box(M_WHITE, {0, EAVE - 0.25f, hz + 0.03f}, {W, 0.36f, 0.07f});
    b.box(M_WHITE, {0, EAVE - 0.25f, -hz - 0.03f}, {W, 0.36f, 0.07f});
    // Mellan våningarna.
    b.box(M_WHITE, {0, 3.2f, hz + 0.025f}, {W, 0.14f, 0.06f});
    b.box(M_WHITE, {0, 3.2f, -hz - 0.025f}, {W, 0.14f, 0.06f});

    // Tegeltaket.
    b.ao = flatAO;
    float ct = std::cos(pitch), st = std::sin(pitch);
    Vector2 E2 = {hz + OH * ct, EAVE - OH * st};
    b.quad(M_ROOF_TILE, {-X, E2.y, E2.x}, {X, E2.y, E2.x}, {X, RIDGE, 0}, {-X, RIDGE, 0}, 4, 2);
    b.quad(M_ROOF_TILE, {X, E2.y, -E2.x}, {-X, E2.y, -E2.x}, {-X, RIDGE, 0}, {X, RIDGE, 0}, 4, 2);
    for (int s = -1; s <= 1; s += 2) {
        b.box(M_WHITE, {0, E2.y - 0.12f, s * (E2.x + 0.02f)}, {2 * X, 0.24f, 0.06f});
        for (int g = -1; g <= 1; g += 2) {
            float x = g * (X - 0.02f);
            Vector3 a = {x, E2.y - 0.28f, s * E2.x}, c = {x, RIDGE, 0}, bb = {x, RIDGE - 0.28f, 0}, d = {x, E2.y, s * E2.x};
            if (g * s > 0) b.quad(M_WHITE, a, bb, c, d);
            else b.quad(M_WHITE, bb, a, d, c);
        }
    }
    b.box(M_ROOF_TILE, {0, RIDGE + 0.06f, 0}, {2 * X, 0.16f, 0.42f});
    // Skorstenen med plåthuv.
    b.box(M_WHITE, {1.8f, RIDGE + 0.2f, -0.4f}, {0.75f, 2.4f, 0.75f});
    b.box(M_WHITE, {1.8f, RIDGE + 1.32f, -0.4f}, {0.85f, 0.12f, 0.85f});
    b.box(M_BLACK, {1.8f, RIDGE + 1.62f, -0.4f}, {0.95f, 0.05f, 0.95f});
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) b.box(M_BLACK, {1.8f + sx * 0.36f, RIDGE + 1.48f, -0.4f + sz * 0.36f}, {0.05f, 0.26f, 0.05f});
    // Hängrännor och stuprör.
    for (int s = -1; s <= 1; s += 2) {
        b.box(M_ROOF_METAL, {0, E2.y - 0.3f, s * (E2.x + 0.1f)}, {2 * X, 0.13f, 0.15f});
        for (int g = -1; g <= 1; g += 2) {
            float x = g * (hx - 0.32f);
            float top = E2.y - 0.3f;
            b.box(M_ROOF_METAL, {x, (top + FOUND) * 0.5f, s * (hz + 0.1f)}, {0.09f, top - FOUND, 0.09f});
            b.box(M_ROOF_METAL, {x, top - 0.08f, s * ((hz + E2.x) * 0.5f + 0.1f)}, {0.09f, 0.09f, E2.x - hz});
            b.box(M_ROOF_METAL, {x, FOUND + 0.06f, s * (hz + 0.25f)}, {0.11f, 0.07f, 0.35f});
        }
    }

    // Fönster och dörr på framsidan.
    b.ao = wallAO(EAVE);
    Wall front{{-hx, 0, hz}, {1, 0, 0}, {0, 0, 1}};
    for (float x : {1.6f, 3.6f, 7.4f, 9.4f}) window(b, front, M_GLASS_HOUSE, x, 1.35f, 1.0f, 1.35f, 1, 2, true);
    for (float x : {1.6f, 3.6f, 5.5f, 7.4f, 9.4f}) window(b, front, M_GLASS_HOUSE, x, 3.75f, 1.0f, 1.25f, 1, 2, true);
    // Dörren med farstukvist.
    float dx = hx, dw = 1.1f, dh = 2.2f;
    b.quad(M_DOOR, front.at(dx - dw / 2, FOUND + 0.3f, 0.02f), front.at(dx + dw / 2, FOUND + 0.3f, 0.02f),
           front.at(dx + dw / 2, FOUND + 0.3f + dh, 0.02f), front.at(dx - dw / 2, FOUND + 0.3f + dh, 0.02f));
    trim(b, front, M_WHITE, dx - dw / 2 - 0.14f, FOUND + 0.3f, dx - dw / 2, FOUND + 0.3f + dh, 0.07f);
    trim(b, front, M_WHITE, dx + dw / 2, FOUND + 0.3f, dx + dw / 2 + 0.14f, FOUND + 0.3f + dh, 0.07f);
    trim(b, front, M_WHITE, dx - dw / 2 - 0.14f, FOUND + 0.3f + dh, dx + dw / 2 + 0.14f, FOUND + 0.48f + dh, 0.07f);
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.0f, 0.6f, p.y); };
    b.box(M_STONE, {0, 0.15f, hz + 0.75f}, {2.4f, 0.3f, 1.5f});
    b.box(M_STONE, {0, 0.45f, hz + 0.45f}, {2.0f, 0.3f, 0.9f});
    b.box(M_STONE, {0, 0.75f, hz + 0.18f}, {1.8f, 0.3f, 0.36f});
    b.ao = flatAO;
    for (int s = -1; s <= 1; s += 2) b.box(M_WHITE, {s * 0.85f, 1.85f, hz + 1.25f}, {0.14f, 3.1f, 0.14f});
    {
        // Farstukvisten: ett litet sadeltak med gaveln mot gården.
        float y0 = 3.45f, y1 = 4.1f, z0 = hz, z1 = hz + 1.45f;
        b.quad(M_ROOF_TILE, {1.2f, y0, z1}, {1.2f, y0, z0}, {0, y1, z0}, {0, y1, z1});
        b.quad(M_ROOF_TILE, {-1.2f, y0, z0}, {-1.2f, y0, z1}, {0, y1, z1}, {0, y1, z0});
        b.poly(M_WHITE, {{-1.0f, y0, z1 - 0.03f}, {1.0f, y0, z1 - 0.03f}, {0, y1 - 0.06f, z1 - 0.03f}});
        b.box(M_WHITE, {0, y0 - 0.08f, z1 - 0.05f}, {2.1f, 0.16f, 0.08f});
    }
    // Baksidan och gavlarna.
    b.ao = wallAO(EAVE);
    Wall back{{hx, 0, -hz}, {-1, 0, 0}, {0, 0, -1}};
    for (float x : {1.6f, 4.5f, 7.4f, 9.4f}) {
        window(b, back, M_GLASS_HOUSE, x, 1.35f, 1.0f, 1.35f, 1, 2, true);
        window(b, back, M_GLASS_HOUSE, x, 3.75f, 1.0f, 1.25f, 1, 2, true);
    }
    for (int s = -1; s <= 1; s += 2) {
        Wall g{{s * hx, 0, s * hz}, {0, 0, (float)-s}, {(float)s, 0, 0}};
        window(b, g, M_GLASS_HOUSE, 2.6f, 1.35f, 1.0f, 1.35f, 1, 2, true);
        window(b, g, M_GLASS_HOUSE, 5.8f, 1.35f, 1.0f, 1.35f, 1, 2, true);
        window(b, g, M_GLASS_HOUSE, 2.6f, 3.75f, 1.0f, 1.25f, 1, 2, true);
        window(b, g, M_GLASS_HOUSE, 5.8f, 3.75f, 1.0f, 1.25f, 1, 2, true);
        window(b, g, M_GLASS_HOUSE, hz, 6.3f, 0.8f, 0.9f, 1, 1, true);
    }
    return b.finish();
}

// ------------------------------------------------------------ silon
ModelInfo buildSilo() {
    Builder b;
    const float R = 2.4f, H = 11.5f;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 2.0f, p.y); };
    b.cylinder(M_CONCRETE, {0, 0, 0}, R + 0.25f, 0.5f, 28, true);
    b.cylinder(M_SILO, {0, 0.5f, 0}, R, H - 0.5f, 28, false);
    // Stålband runt silon, tätare nertill där trycket är störst.
    b.ao = flatAO;
    for (float y = 1.0f; y < H - 0.2f; y += y < 5.0f ? 0.55f : 0.8f)
        b.cylinder(M_BLACK, {0, y, 0}, R + 0.025f, 0.05f, 28, false);
    // Kupolen med en lucka i toppen.
    float prevR = R + 0.12f, prevY = H;
    for (int k = 1; k <= 6; k++) {
        float a = (float)k / 6 * PI * 0.5f;
        float r = (R + 0.12f) * std::cos(a), yy = H + 1.6f * std::sin(a);
        b.cylinder(M_ROOF_METAL, {0, prevY, 0}, prevR, yy - prevY, 28, k == 6, r);
        prevR = r;
        prevY = yy;
    }
    b.cylinder(M_ROOF_METAL, {0, H - 0.12f, 0}, R + 0.14f, 0.16f, 28, false); // takfot
    b.cylinder(M_BLACK, {0, H + 1.5f, 0}, 0.35f, 0.25f, 10, true);
    b.cylinder(M_ROOF_METAL, {0, H + 1.75f, 0}, 0.45f, 0.12f, 10, true, 0.1f);
    // Schaktet framför luckorna (mot +z), rött som ladan, med ett litet tak.
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 1.5f, p.y); };
    const float cw = 1.0f, cz0 = R - 0.25f, cz1 = R + 0.6f, ctop = H + 0.4f;
    b.quad(M_RED, {-cw / 2, 0.5f, cz1}, {cw / 2, 0.5f, cz1}, {cw / 2, ctop, cz1}, {-cw / 2, ctop, cz1}, 1, 8);
    for (int sx = -1; sx <= 1; sx += 2) {
        float x = sx * cw / 2;
        if (sx > 0) b.quad(M_RED, {x, 0.5f, cz1}, {x, 0.5f, cz0}, {x, ctop, cz0}, {x, ctop, cz1}, 1, 8);
        else b.quad(M_RED, {x, 0.5f, cz0}, {x, 0.5f, cz1}, {x, ctop, cz1}, {x, ctop, cz0}, 1, 8);
        b.box(M_WHITE, {x, (0.5f + ctop) * 0.5f, cz1 - 0.02f}, {0.08f, ctop - 0.5f, 0.08f});
    }
    b.ao = flatAO;
    b.quad(M_ROOF_METAL, {-cw / 2 - 0.08f, ctop + 0.02f, cz1 + 0.12f}, {cw / 2 + 0.08f, ctop + 0.02f, cz1 + 0.12f},
           {cw / 2 + 0.08f, ctop + 0.45f, cz0}, {-cw / 2 - 0.08f, ctop + 0.45f, cz0});
    for (int sx = -1; sx <= 1; sx += 2) {
        float x = sx * (cw / 2 + 0.08f);
        std::vector<Vector3> tri = {{x, ctop + 0.02f, cz1 + 0.12f}, {x, ctop + 0.02f, cz0}, {x, ctop + 0.45f, cz0}};
        if (sx < 0) std::swap(tri[0], tri[1]);
        b.poly(M_RED, tri);
    }
    // En lucka längst ner i schaktet.
    b.quad(M_WOOD, {-0.32f, 0.6f, cz1 + 0.02f}, {0.32f, 0.6f, cz1 + 0.02f}, {0.32f, 2.2f, cz1 + 0.02f}, {-0.32f, 2.2f, cz1 + 0.02f});
    // Stegen bredvid schaktet.
    const float la = 0.5f;
    Vector3 lo = {std::sin(la), 0, std::cos(la)}, lt = {std::cos(la), 0, -std::sin(la)};
    float lr = R + 0.2f;
    for (int sx = -1; sx <= 1; sx += 2) {
        Vector3 c = Vector3Add(Vector3Scale(lo, lr), Vector3Scale(lt, sx * 0.22f));
        b.box(M_BLACK, {c.x, H * 0.5f + 0.25f, c.z}, {0.05f, H - 0.3f, 0.05f}, la);
    }
    for (float yy = 0.9f; yy < H; yy += 0.32f) b.box(M_BLACK, {lo.x * lr, yy, lo.z * lr}, {0.44f, 0.03f, 0.03f}, la);
    for (float yy = 1.5f; yy < H; yy += 2.0f)
        b.box(M_BLACK, {lo.x * (R + 0.1f), yy, lo.z * (R + 0.1f)}, {0.05f, 0.04f, 0.22f}, la); // fästen
    // Fyllnadsröret från marken upp i kupolen, med en tratt nertill.
    const float pa = -1.2f;
    Vector3 po = {std::sin(pa), 0, std::cos(pa)};
    float pr = R + 0.22f;
    b.cylinder(M_ROOF_METAL, {po.x * pr, 0.0f, po.z * pr}, 0.11f, 0.5f, 10, false);
    b.cylinder(M_ROOF_METAL, {po.x * pr, 0.5f, po.z * pr}, 0.11f, 0.5f, 10, false, 0.24f);
    b.cylinder(M_ROOF_METAL, {po.x * pr, 1.0f, po.z * pr}, 0.11f, H - 0.2f, 10, false);
    float top = H + 0.8f;
    b.box(M_ROOF_METAL, {po.x * (pr - 0.55f), top, po.z * (pr - 0.55f)}, {0.2f, 0.2f, 1.3f}, pa);
    b.cylinder(M_ROOF_METAL, {po.x * pr, top - 0.1f, po.z * pr}, 0.11f, 0.2f, 10, true);
    for (float yy = 2.0f; yy < H; yy += 2.5f)
        b.box(M_BLACK, {po.x * (R + 0.1f), yy, po.z * (R + 0.1f)}, {0.05f, 0.05f, 0.24f}, pa);
    return b.finish();
}

// ------------------------------------------------------------ maskinhallen
ModelInfo buildShed() {
    Builder b;
    const float W = 11, D = 7, HF = 4.4f, HB = 3.4f;
    const float hx = W * 0.5f, hz = D * 0.5f;
    auto roofY = [&](float z) { return HB + (HF - HB) * (z + hz) / D; };
    // Golvet: en betongplatta som sticker ut lite framför.
    b.ao = [](Vector3) { return 0.8f; };
    b.box(M_CONCRETE, {0, 0.06f, 0.4f}, {W + 0.1f, 0.12f, D + 0.8f});
    // Väggarna, ut- och insida.
    b.ao = wallAO(HB);
    b.quad(M_GREEN_METAL, {hx, 0, -hz}, {-hx, 0, -hz}, {-hx, HB, -hz}, {hx, HB, -hz}, 4, 3);
    b.quad(M_GREEN_METAL, {-hx, 0.12f, -hz + 0.02f}, {hx, 0.12f, -hz + 0.02f}, {hx, HB, -hz + 0.02f}, {-hx, HB, -hz + 0.02f}, 4, 3);
    for (int s = -1; s <= 1; s += 2) {
        float x = s * hx;
        std::vector<Vector3> one = {{x, 0, -hz}, {x, 0, hz}, {x, HF, hz}, {x, HB, -hz}};
        std::vector<Vector3> two = {{x - s * 0.02f, 0.12f, hz}, {x - s * 0.02f, 0.12f, -hz}, {x - s * 0.02f, HB, -hz}, {x - s * 0.02f, HF, hz}};
        if (s < 0) { std::reverse(one.begin(), one.end()); std::reverse(two.begin(), two.end()); }
        b.poly(M_GREEN_METAL, one);
        b.poly(M_GREEN_METAL, two);
    }
    // Ett fönster högt upp på baksidan.
    Wall back{{hx, 0, -hz}, {-1, 0, 0}, {0, 0, -1}};
    window(b, back, M_GLASS_BARN, 3.0f, 1.9f, 1.4f, 0.7f, 2, 0, false);
    window(b, back, M_GLASS_BARN, 8.0f, 1.9f, 1.4f, 0.7f, 2, 0, false);
    // Beslag i hörnen och längs takkanterna.
    b.ao = flatAO;
    for (int s = -1; s <= 1; s += 2) b.box(M_WHITE, {s * (hx + 0.02f), HB * 0.5f, -hz - 0.02f}, {0.12f, HB, 0.12f});
    b.quad(M_ROOF_METAL, {-hx - 0.3f, HF + 0.05f, hz + 0.5f}, {hx + 0.3f, HF + 0.05f, hz + 0.5f}, {hx + 0.3f, HB + 0.05f, -hz - 0.3f},
           {-hx - 0.3f, HB + 0.05f, -hz - 0.3f}, 4, 2);
    b.box(M_WHITE, {0, HF - 0.02f, hz + 0.52f}, {W + 0.64f, 0.22f, 0.05f});
    for (int s = -1; s <= 1; s += 2)
        b.beam(M_WHITE, {s * (hx + 0.32f), HF - 0.02f, hz + 0.5f}, {s * (hx + 0.32f), HB - 0.02f, -hz - 0.3f}, 0.05f, 0.2f);
    b.box(M_ROOF_METAL, {0, HB - 0.12f, -hz - 0.4f}, {W + 0.6f, 0.13f, 0.15f}); // hängränna
    for (int s = -1; s <= 1; s += 2) b.box(M_ROOF_METAL, {s * (hx - 0.3f), (HB - 0.12f) * 0.5f, -hz - 0.32f}, {0.09f, HB - 0.12f, 0.09f});
    // Stålstolpar och bärbalk framtill, takbalkar inuti.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.0f, 1.0f, p.y); };
    for (float x : {-hx + 0.1f, -hx / 3, hx / 3, hx - 0.1f}) b.box(M_BLACK, {x, HF * 0.5f, hz - 0.1f}, {0.16f, HF, 0.16f});
    b.box(M_BLACK, {0, HF - 0.17f, hz - 0.1f}, {W, 0.3f, 0.2f});
    for (float x = -hx + 1.1f; x < hx - 0.5f; x += 1.1f)
        b.beam(M_WOOD, {x, roofY(hz - 0.2f) - 0.1f, hz - 0.2f}, {x, roofY(-hz) - 0.1f, -hz}, 0.07f, 0.16f);
    b.box(M_WOOD, {0, roofY(0) - 0.25f, 0}, {W - 0.1f, 0.14f, 0.1f});

    // Inredning längs bakväggen: arbetsbänk, verktygstavla och hyllor.
    float bz = -hz + 0.42f;
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.1f, 1.0f, p.y); };
    b.box(M_WOOD, {-3.0f, 0.93f, bz}, {2.4f, 0.06f, 0.72f});
    b.box(M_WOOD, {-3.0f, 0.35f, bz}, {2.3f, 0.04f, 0.66f});
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) b.box(M_WOOD, {-3.0f + sx * 1.12f, 0.5f, bz + sz * 0.3f}, {0.07f, 0.88f, 0.07f});
    b.box(M_BLACK, {-3.8f, 1.03f, bz + 0.1f}, {0.24f, 0.14f, 0.18f});  // skruvstäd
    b.box(M_PAINT_RED, {-2.4f, 1.06f, bz}, {0.5f, 0.2f, 0.25f});        // verktygslåda
    b.box(M_WOOD, {-3.0f, 1.75f, -hz + 0.05f}, {2.2f, 1.1f, 0.03f});    // verktygstavla
    for (int k = 0; k < 9; k++) {
        float x = -3.9f + k * 0.22f, h = 0.18f + 0.22f * rnd01(k, 1, 233);
        b.box(M_BLACK, {x, 1.95f - h * 0.5f, -hz + 0.08f}, {0.04f + 0.05f * rnd01(k, 2, 233), h, 0.02f});
    }
    b.cylinder(M_BLACK, {-3.0f, 1.42f, -hz + 0.1f}, 0.17f, 0.04f, 10, true); // slangvinda
    // Hyllställ i stål med kartonger och dunkar.
    float sx0 = 1.2f;
    for (int i = 0; i < 2; i++)
        for (int k = 0; k < 2; k++) b.box(M_BLACK, {sx0 + i * 2.2f, 1.1f, bz - 0.25f + k * 0.5f}, {0.05f, 2.2f, 0.05f});
    for (float y : {0.15f, 0.8f, 1.45f, 2.1f}) b.box(M_WOOD, {sx0 + 1.1f, y, bz}, {2.3f, 0.04f, 0.56f});
    for (int k = 0; k < 7; k++) {
        float y = k < 3 ? 0.17f : k < 5 ? 0.82f : 1.47f;
        float x = sx0 + 0.3f + (k % 3) * 0.75f + 0.1f * rnd01(k, 3, 239);
        float w = 0.4f + 0.2f * rnd01(k, 4, 239), h = 0.25f + 0.2f * rnd01(k, 5, 239);
        b.box(M_CARDBOARD, {x, y + h * 0.5f, bz + 0.02f}, {w, h, 0.42f}, 0.1f * (rnd01(k, 6, 239) - 0.5f));
    }
    for (int k = 0; k < 2; k++) b.box(M_PAINT_RED, {sx0 + 1.6f + k * 0.4f, 1.47f + 0.23f, bz}, {0.17f, 0.45f, 0.34f});
    // Däck staplade vid vänstra väggen och ett par oljefat.
    for (int k = 0; k < 3; k++) {
        float tx = -hx + 0.65f, tz = -0.6f;
        b.cylinder(M_BLACK, {tx, 0.12f + k * 0.27f, tz}, 0.42f, 0.26f, 16, true);
    }
    b.cylinder(M_BLACK, {-hx + 0.6f, 0.12f, 0.6f}, 0.42f, 0.26f, 16, true);
    b.cylinder(M_PAINT_BLUE, {hx - 0.55f, 0.12f, -1.6f}, 0.29f, 0.88f, 14, true);
    b.cylinder(M_PAINT_RED, {hx - 0.6f, 0.12f, -0.9f}, 0.29f, 0.88f, 14, true);
    for (float y : {0.32f, 0.72f}) {
        b.cylinder(M_BLACK, {hx - 0.55f, y, -1.6f}, 0.3f, 0.03f, 14, false);
        b.cylinder(M_BLACK, {hx - 0.6f, y, -0.9f}, 0.3f, 0.03f, 14, false);
    }
    // En lampa som hänger från taket.
    b.ao = flatAO;
    b.box(M_BLACK, {0, roofY(0) - 0.65f, 0}, {0.02f, 0.8f, 0.02f});
    b.cylinder(M_BLACK, {0, roofY(0) - 1.2f, 0}, 0.3f, 0.18f, 12, false, 0.06f);
    b.cylinder(M_WHITE, {0, roofY(0) - 1.2f, 0}, 0.08f, 0.06f, 8, true);
    return b.finish();
}

// ------------------------------------------------------------ balar
// Inplastad rundbal som ligger på sidan längs x.
ModelInfo buildBale() {
    Builder b;
    const float R = 0.62f, L = 1.2f;
    const int seg = 18;
    // Profilen (x, radie) från ena gaveln till den andra.
    const float prof[][2] = {{-L / 2, 0}, {-L / 2, R * 0.82f}, {-L / 2 + 0.07f, R * 0.97f}, {-L / 2 + 0.16f, R},
                             {L / 2 - 0.16f, R}, {L / 2 - 0.07f, R * 0.97f}, {L / 2, R * 0.82f}, {L / 2, 0}};
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.0f, 0.5f, p.y); };
    for (int k = 0; k + 1 < 8; k++) {
        for (int i = 0; i < seg; i++) {
            float a0 = (float)i / seg * 2 * PI, a1 = (float)(i + 1) / seg * 2 * PI;
            auto P = [&](float x, float r, float a) { return Vector3{x, R + std::sin(a) * r, std::cos(a) * r}; };
            Vector3 p00 = P(prof[k][0], prof[k][1], a0), p01 = P(prof[k][0], prof[k][1], a1);
            Vector3 p10 = P(prof[k + 1][0], prof[k + 1][1], a0), p11 = P(prof[k + 1][0], prof[k + 1][1], a1);
            if (k == 0) { b.poly(M_BALE, {p00, p10, p11}); continue; }
            if (k == 6) { b.poly(M_BALE, {p00, p10, p01}); continue; }
            b.quad(M_BALE, p00, p10, p11, p01, 1, 1, {(float)i / seg, (float)k / 7, 1.0f / seg, 1.0f / 7});
        }
    }
    return b.finish();
}

ModelInfo buildStrawBale() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.0f, 0.4f, p.y); };
    b.box(M_STRAW, {0, 0.24f, 0}, {1.1f, 0.48f, 0.5f});
    return b.finish();
}

// ------------------------------------------------------------ gårdsståndet
// Hela försäljningshörnet: ståndet på ett trägolv, lådor med potatis, en
// säck, griffeltavla med priser, blomtunnor, en bänk, en lykta och vimplar.
// Framsidan vetter mot +z. Ytan är 6 x 2,2 m med mitten i origo.
namespace stand {
constexpr float SX = -0.55f, SZ = -0.2f; // själva ståndets mitt
constexpr float W = 2.4f, D = 0.9f;
} // namespace stand

static void crate(Builder& b, Vector3 c, float w, float d, float h, float yaw) {
    const float t = 0.018f;
    Matrix r = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(c.x, c.y, c.z));
    auto B = [&](Vector3 at, Vector3 size) {
        Vector3 p = Vector3Transform(at, r);
        b.box(M_CRATE, p, size, yaw);
    };
    B({0, 0.012f, 0}, {w, 0.024f, d});
    B({0, h / 2, d / 2 - t / 2}, {w, h, t});
    B({0, h / 2, -d / 2 + t / 2}, {w, h, t});
    B({w / 2 - t / 2, h / 2, 0}, {t, h, d - 2 * t});
    B({-w / 2 + t / 2, h / 2, 0}, {t, h, d - 2 * t});
}

static void barrelPlanter(Builder& b, Vector3 c) {
    b.cylinder(M_WOOD, c, 0.25f, 0.52f, 14, false, 0.27f);
    for (float y : {0.08f, 0.42f}) b.cylinder(M_IRON, {c.x, c.y + y, c.z}, 0.262f + y * 0.03f, 0.035f, 14, false);
    b.cylinder(M_LEAVES, {c.x, c.y + 0.5f, c.z}, 0.3f, 0.14f, 12, false, 0.26f);
    b.cylinder(M_LEAVES, {c.x, c.y + 0.64f, c.z}, 0.26f, 0.1f, 12, false, 0.16f);
    b.cylinder(M_LEAVES, {c.x, c.y + 0.74f, c.z}, 0.16f, 0.05f, 12, true, 0.04f);
}

// Vimplar längs ett snöre som hänger mellan a och b.
static void bunting(Builder& b, Vector3 a, Vector3 c, float sag) {
    const int n = 12;
    Vector3 prev = a;
    Vector3 along = Vector3Normalize(Vector3Subtract(c, a));
    for (int k = 1; k <= n; k++) {
        float t = (float)k / n;
        Vector3 p = Vector3Lerp(a, c, t);
        p.y -= sag * 4 * t * (1 - t);
        b.pole(M_BLACK, prev, p, 0.006f, 0.006f, 4, false);
        if (k < n) {
            float hw = 0.075f;
            Vector3 l = Vector3Subtract(p, Vector3Scale(along, hw)), r = Vector3Add(p, Vector3Scale(along, hw));
            Vector3 tip = {p.x, p.y - 0.19f, p.z};
            int col = k % 4;
            Rectangle rect = {0, col * 0.25f + 0.02f, 1, 0.2f};
            b.quad(M_BUNTING, l, r, tip, tip, 1, 1, rect);
        }
        prev = p;
    }
}

ModelInfo buildStand() {
    using namespace stand;
    Builder b;
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.7f, p.y); };
    // Trägolvet.
    b.box(M_WOOD, {SX, 0.04f, SZ - 0.05f}, {W + 0.7f, 0.08f, D + 0.75f});
    // Stolpar, disk, framsida och hylla.
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            b.box(M_WOOD, {SX + sx * (W / 2 - 0.06f), sz > 0 ? 1.05f : 1.2f, SZ + sz * (D / 2 - 0.06f)}, {0.1f, sz > 0 ? 2.1f : 2.4f, 0.1f});
    b.box(M_WOOD, {SX, 0.9f, SZ}, {W + 0.08f, 0.06f, D + 0.06f});
    b.quad(M_WOOD, {SX - W / 2, 0.1f, SZ + D / 2 + 0.01f}, {SX + W / 2, 0.1f, SZ + D / 2 + 0.01f}, {SX + W / 2, 0.87f, SZ + D / 2 + 0.01f},
           {SX - W / 2, 0.87f, SZ + D / 2 + 0.01f});
    // Ett rött band med vita kanter över framsidan.
    b.box(M_PAINT_RED, {SX, 0.62f, SZ + D / 2 + 0.02f}, {W - 0.1f, 0.16f, 0.02f});
    b.box(M_WHITE, {SX, 0.71f, SZ + D / 2 + 0.025f}, {W - 0.1f, 0.025f, 0.02f});
    b.box(M_WHITE, {SX, 0.53f, SZ + D / 2 + 0.025f}, {W - 0.1f, 0.025f, 0.02f});
    b.box(M_WOOD, {SX, 0.32f, SZ}, {W - 0.1f, 0.04f, D - 0.1f});
    // Lådor på disken (potatisen läggs i dem när spelet ritar) och en plåtkassa.
    crate(b, {SX - 0.75f, 0.93f, SZ - 0.02f}, 0.62f, 0.44f, 0.12f, 0.03f);
    crate(b, {SX - 0.05f, 0.93f, SZ - 0.02f}, 0.62f, 0.44f, 0.12f, -0.04f);
    b.box(M_PAINT_BLUE, {SX + 0.82f, 0.985f, SZ - 0.18f}, {0.26f, 0.11f, 0.18f}, 0.2f);
    b.box(M_BLACK, {SX + 0.82f, 1.042f, SZ - 0.18f}, {0.12f, 0.01f, 0.03f}, 0.2f);
    b.ao = flatAO;
    // Pulpettak och skylt.
    b.quad(M_ROOF_TILE, {SX - W / 2 - 0.2f, 2.12f, SZ + D / 2 + 0.35f}, {SX + W / 2 + 0.2f, 2.12f, SZ + D / 2 + 0.35f},
           {SX + W / 2 + 0.2f, 2.45f, SZ - D / 2 - 0.2f}, {SX - W / 2 - 0.2f, 2.45f, SZ - D / 2 - 0.2f});
    float fz = SZ + D / 2 + 0.38f;
    b.quad(M_SIGN, {SX - W / 2, 2.2f, fz}, {SX + W / 2, 2.2f, fz}, {SX + W / 2, 2.8f, fz}, {SX - W / 2, 2.8f, fz});
    b.quad(M_WOOD, {SX + W / 2, 2.2f, fz - 0.02f}, {SX - W / 2, 2.2f, fz - 0.02f}, {SX - W / 2, 2.8f, fz - 0.02f}, {SX + W / 2, 2.8f, fz - 0.02f});
    for (int k = -1; k <= 1; k += 2) b.box(M_WOOD, {SX + k * (W / 2 - 0.15f), 2.3f, fz - 0.08f}, {0.06f, 0.3f, 0.08f});

    // Vänster om ståndet: lådor med potatis och en säck.
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.3f, p.y); };
    crate(b, {-2.45f, 0, 0.42f}, 0.52f, 0.38f, 0.3f, 0.12f);
    crate(b, {-2.4f, 0, -0.22f}, 0.52f, 0.38f, 0.3f, -0.06f);
    crate(b, {-2.42f, 0.3f, -0.2f}, 0.52f, 0.38f, 0.3f, 0.16f);
    b.cylinder(M_CARDBOARD, {-2.62f, 0, -0.82f}, 0.2f, 0.42f, 10, false, 0.22f);
    b.cylinder(M_CARDBOARD, {-2.62f, 0.42f, -0.82f}, 0.22f, 0.12f, 10, false, 0.07f);
    b.cylinder(M_CARDBOARD, {-2.62f, 0.54f, -0.82f}, 0.05f, 0.08f, 6, true, 0.09f);

    // Höger om ståndet: griffeltavla, blomtunnor och en bänk.
    {
        Matrix r = MatrixMultiply(MatrixRotateY(-0.3f), MatrixTranslate(1.12f, 0, 0.62f));
        auto P = [&](float x, float y, float z) { return Vector3Transform({x, y, z}, r); };
        const float bw = 0.56f, bh = 0.74f, lean = 0.2f;
        // Tavlan lutar bakåt; en ram runt om och två ben bak.
        Vector3 a = P(-bw / 2, 0.12f, 0.0f), c = P(bw / 2, 0.12f, 0.0f);
        Vector3 d = P(-bw / 2, 0.12f + bh, -lean), e = P(bw / 2, 0.12f + bh, -lean);
        b.quad(M_CHALK, a, c, e, d);
        b.quad(M_WOOD, c, a, d, e);
        b.beam(M_WOOD, P(-bw / 2 - 0.03f, 0, 0.03f), P(-bw / 2 - 0.03f, 0.12f + bh + 0.04f, -lean - 0.01f), 0.05f, 0.04f);
        b.beam(M_WOOD, P(bw / 2 + 0.03f, 0, 0.03f), P(bw / 2 + 0.03f, 0.12f + bh + 0.04f, -lean - 0.01f), 0.05f, 0.04f);
        b.beam(M_WOOD, P(-bw / 2, 0.12f + bh + 0.03f, -lean - 0.005f), P(bw / 2, 0.12f + bh + 0.03f, -lean - 0.005f), 0.05f, 0.04f);
        b.beam(M_WOOD, P(-bw / 2, 0.1f, 0.0f), P(bw / 2, 0.1f, 0.0f), 0.05f, 0.04f);
        for (int k = -1; k <= 1; k += 2) b.beam(M_WOOD, P(k * (bw / 2 - 0.02f), 0.12f + bh, -lean - 0.03f), P(k * (bw / 2 - 0.02f), 0, -0.62f), 0.04f, 0.04f);
    }
    barrelPlanter(b, {1.3f, 0, -0.62f});
    barrelPlanter(b, {2.6f, 0, 0.78f});
    {
        // Bänken står mot östra staketet och vetter mot väster.
        const float bx = 2.58f, bz = -0.42f, len = 1.25f;
        b.box(M_WOOD, {bx, 0.45f, bz}, {0.4f, 0.05f, len});
        for (int k = -1; k <= 1; k += 2) {
            b.box(M_WOOD, {bx - 0.14f, 0.22f, bz + k * (len / 2 - 0.08f)}, {0.06f, 0.44f, 0.06f});
            b.box(M_WOOD, {bx + 0.16f, 0.45f, bz + k * (len / 2 - 0.08f)}, {0.06f, 0.9f, 0.06f});
        }
        b.box(M_WOOD, {bx + 0.17f, 0.72f, bz}, {0.04f, 0.12f, len});
        b.box(M_WOOD, {bx + 0.17f, 0.87f, bz}, {0.04f, 0.1f, len});
    }

    // Lyktstolpen i främre vänstra hörnet och en stolpe till höger för vimplarna.
    b.ao = flatAO;
    b.box(M_WOOD, {-2.86f, 1.15f, 0.96f}, {0.1f, 2.3f, 0.1f});
    b.box(M_WOOD, {2.86f, 1.15f, 0.96f}, {0.1f, 2.3f, 0.1f});
    b.beam(M_BLACK, {-2.86f, 2.18f, 0.96f}, {-2.5f, 2.18f, 0.96f}, 0.03f, 0.03f);
    b.box(M_BLACK, {-2.52f, 2.12f, 0.96f}, {0.02f, 0.1f, 0.02f});
    b.box(M_BLACK, {-2.52f, 2.06f, 0.96f}, {0.18f, 0.03f, 0.18f});
    b.box(M_BLACK, {-2.52f, 1.83f, 0.96f}, {0.2f, 0.03f, 0.2f});
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) b.box(M_BLACK, {-2.52f + sx * 0.075f, 1.945f, 0.96f + sz * 0.075f}, {0.02f, 0.2f, 0.02f});
    b.box(M_EMBER, {-2.52f, 1.945f, 0.96f}, {0.12f, 0.17f, 0.12f});
    bunting(b, {SX - W / 2 - 0.15f, 2.1f, SZ + D / 2 + 0.33f}, {-2.86f, 2.28f, 0.96f}, 0.2f);
    bunting(b, {SX + W / 2 + 0.15f, 2.1f, SZ + D / 2 + 0.33f}, {2.86f, 2.28f, 0.96f}, 0.25f);
    return b.finish();
}

// Vägskylten vid grusfickan, med text på båda sidor.
ModelInfo buildRoadSign() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.0f, 0.8f, p.y); };
    const float W = 2.3f, H = 0.9f, y0 = 1.0f, t = 0.05f;
    for (int k = -1; k <= 1; k += 2) b.box(M_WOOD, {k * (W / 2 - 0.12f), 1.0f, 0}, {0.1f, 2.0f, 0.1f});
    b.ao = flatAO;
    b.box(M_WOOD, {0, y0 + H / 2, 0}, {W + 0.08f, H + 0.08f, t});
    b.quad(M_ROADSIGN, {-W / 2, y0, t / 2 + 0.004f}, {W / 2, y0, t / 2 + 0.004f}, {W / 2, y0 + H, t / 2 + 0.004f}, {-W / 2, y0 + H, t / 2 + 0.004f});
    b.quad(M_ROADSIGN, {W / 2, y0, -t / 2 - 0.004f}, {-W / 2, y0, -t / 2 - 0.004f}, {-W / 2, y0 + H, -t / 2 - 0.004f}, {W / 2, y0 + H, -t / 2 - 0.004f});
    // Ett litet tak över skylten.
    b.quad(M_ROOF_TILE, {-W / 2 - 0.15f, y0 + H + 0.06f, 0.2f}, {W / 2 + 0.15f, y0 + H + 0.06f, 0.2f}, {W / 2 + 0.15f, y0 + H + 0.2f, 0},
           {-W / 2 - 0.15f, y0 + H + 0.2f, 0});
    b.quad(M_ROOF_TILE, {W / 2 + 0.15f, y0 + H + 0.06f, -0.2f}, {-W / 2 - 0.15f, y0 + H + 0.06f, -0.2f}, {-W / 2 - 0.15f, y0 + H + 0.2f, 0},
           {W / 2 + 0.15f, y0 + H + 0.2f, 0});
    return b.finish();
}

// ------------------------------------------------------------ stolpar
ModelInfo buildPole() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.0f, 0.8f, p.y); };
    b.cylinder(M_WOOD, {0, 0, 0}, 0.13f, 8.0f, 8, true, 0.1f);
    b.ao = flatAO;
    b.box(M_WOOD, {0, 7.45f, 0}, {1.7f, 0.12f, 0.12f});
    for (float x : {-0.7f, -0.25f, 0.25f, 0.7f}) b.cylinder(M_WHITE, {x, 7.51f, 0}, 0.04f, 0.16f, 6, true);
    return b.finish();
}

// Brevlåda på en stolpe.
ModelInfo buildMailbox() {
    Builder b;
    b.box(M_WOOD, {0, 0.55f, 0}, {0.09f, 1.1f, 0.09f});
    b.box(M_BLACK, {0, 1.2f, 0.05f}, {0.26f, 0.24f, 0.46f});
    return b.finish();
}

// ------------------------------------------------------------ gräs och potatis
// En grästuva: strån i två led som böjer sig utåt. Billig nog för tiotusentals.
ModelInfo buildGrass(int blades, float hMin, float hMax, uint32_t seed) {
    Builder b;
    for (int i = 0; i < blades; i++) {
        float a = rnd01(i, 1, seed) * 2 * PI;
        float r0 = rnd01(i, 2, seed) * 0.09f;
        float h = hMin + (hMax - hMin) * rnd01(i, 3, seed);
        float lean = 0.15f + 0.35f * rnd01(i, 4, seed);
        float w = 0.018f + 0.012f * rnd01(i, 5, seed);
        float col = (std::floor(rnd01(i, 6, seed) * 8) + 0.5f) / 8;
        Vector3 dir = {std::cos(a), 0, std::sin(a)};
        Vector3 side = {-dir.z, 0, dir.x};
        Vector3 base = Vector3Scale(dir, r0);
        auto P = [&](float t, float off) {
            Vector3 p = Vector3Add(base, Vector3Scale(dir, lean * h * t * t));
            p.y = h * t * (1.0f - 0.15f * t * t * lean);
            return Vector3Add(p, Vector3Scale(side, off));
        };
        Vector3 n = Vector3Normalize(Vector3Add(Vector3Scale(dir, 0.6f), {0, 1, 0}));
        b.ao = [h](Vector3 p) { return 0.35f + 0.65f * sm(0.0f, h, p.y); };
        unsigned short v0 = b.vert(M_GRASS, P(0, -w), n, {col, 1.0f});
        unsigned short v1 = b.vert(M_GRASS, P(0, w), n, {col, 1.0f});
        unsigned short v2 = b.vert(M_GRASS, P(0.55f, -w * 0.7f), n, {col, 0.45f});
        unsigned short v3 = b.vert(M_GRASS, P(0.55f, w * 0.7f), n, {col, 0.45f});
        unsigned short v4 = b.vert(M_GRASS, P(1.0f, 0), n, {col, 0.02f});
        b.parts[M_GRASS].i.insert(b.parts[M_GRASS].i.end(), {v0, v1, v3, v0, v3, v2, v2, v3, v4});
    }
    return b.finish();
}

// En potatis: en tillplattad, knölig ellipsoid ungefär 9 cm lång. Den enklare
// varianten används för de tusentals potatisar som ligger löst på berget.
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

// Skalaren: en grön trumma med tratt på ett träbord. Potatisen går in i
// tratten och kommer ut på plåten framför. Veven ritas för sig.
ModelInfo buildPeeler() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.7f, p.y); };
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) b.box(M_WOOD, {sx * 0.3f, 0.36f, sz * 0.33f}, {0.07f, 0.72f, 0.07f});
    b.box(M_WOOD, {0, 0.745f, 0}, {0.74f, 0.05f, 0.82f});
    b.box(M_WOOD, {0, 0.2f, 0}, {0.6f, 0.03f, 0.66f});
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.75f, 1.2f, p.y); };
    // Trumman ligger längs x.
    const float dz = -0.1f, dy = 0.99f;
    b.pole(M_GREEN_METAL, {-0.2f, dy, dz}, {0.2f, dy, dz}, 0.2f, 0.2f, 18);
    for (int sx = -1; sx <= 1; sx += 2) {
        b.box(M_GREEN_METAL, {sx * 0.16f, 0.83f, dz}, {0.05f, 0.12f, 0.3f});
        b.pole(M_BLACK, {sx * 0.2f, dy, dz}, {sx * 0.215f, dy, dz}, 0.205f, 0.205f, 18); // band
    }
    b.pole(M_BLACK, {0.2f, dy, dz}, {0.26f, dy, dz}, 0.03f, 0.03f, 8); // axeln
    // Tratten.
    b.cylinder(M_GREEN_METAL, {0, 1.16f, dz}, 0.09f, 0.2f, 16, false, 0.21f);
    b.cylinderIn(M_GREEN_METAL, {0, 1.16f, dz}, 0.085f, 0.2f, 16, 0.205f);
    b.disc(M_BLACK, {0, 1.17f, dz}, 0.09f, 16);
    // Rännan och plåten där de skalade hamnar.
    b.beam(M_ZINC, {0, 0.93f, dz + 0.17f}, {0, 0.8f, 0.12f}, 0.14f, 0.015f);
    b.ao = [](Vector3 p) { return 0.7f + 0.3f * sm(0.77f, 0.83f, p.y); };
    b.box(M_ZINC, {0, 0.775f, 0.24f}, {0.44f, 0.01f, 0.3f});
    b.box(M_ZINC, {0, 0.8f, 0.39f}, {0.44f, 0.05f, 0.01f});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_ZINC, {sx * 0.22f, 0.8f, 0.24f}, {0.01f, 0.05f, 0.3f});
    return b.finish();
}

// Frityrgrytan: en gjutjärnsgryta med olja på en stenspis med glöd, och en
// hylla framför där pommesen ställs.
ModelInfo buildFryPot() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.5f, p.y); };
    b.box(M_STONE, {0, 0.24f, 0}, {0.78f, 0.48f, 0.78f});
    b.ao = flatAO;
    b.box(M_BLACK, {0, 0.17f, 0.37f}, {0.4f, 0.22f, 0.05f});
    b.quad(M_EMBER, {-0.17f, 0.08f, 0.396f}, {0.17f, 0.08f, 0.396f}, {0.17f, 0.2f, 0.396f}, {-0.17f, 0.2f, 0.396f});
    // Grytan.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.48f, 0.9f, p.y); };
    b.cylinder(M_IRON, {0, 0.48f, 0}, 0.28f, 0.12f, 22, false, 0.36f);
    b.cylinder(M_IRON, {0, 0.6f, 0}, 0.36f, 0.24f, 22, false, 0.34f);
    b.cylinder(M_IRON, {0, 0.83f, 0}, 0.355f, 0.03f, 22, false);
    b.annulus(M_IRON, {0, 0.86f, 0}, 0.32f, 0.355f, 22);
    b.cylinderIn(M_IRON, {0, 0.76f, 0}, 0.32f, 0.1f, 22);
    for (int sx = -1; sx <= 1; sx += 2) b.pole(M_IRON, {sx * 0.34f, 0.8f, 0}, {sx * 0.42f, 0.8f, 0}, 0.018f, 0.018f, 6);
    b.ao = flatAO;
    b.disc(M_OIL, {0, 0.77f, 0}, 0.322f, 22);
    // Korgens handtag.
    b.pole(M_IRON, {0.16f, 0.8f, -0.1f}, {0.52f, 0.98f, -0.22f}, 0.012f, 0.012f, 6);
    b.pole(M_WOOD, {0.44f, 0.94f, -0.19f}, {0.56f, 1.0f, -0.23f}, 0.022f, 0.022f, 8);
    // Hyllan.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.3f, 0.55f, p.y); };
    b.box(M_CRATE, {0, 0.5f, 0.5f}, {0.62f, 0.03f, 0.22f});
    for (int sx = -1; sx <= 1; sx += 2) b.beam(M_WOOD, {sx * 0.26f, 0.32f, 0.395f}, {sx * 0.26f, 0.49f, 0.58f}, 0.03f, 0.03f);
    return b.finish();
}
// ------------------------------------------------------------ rullskalaren
// Tvättad potatis faller ner i tratten (-x) och rullar över sex rullar av
// karborundum som nöter bort skalet medan vatten sprutar ovanifrån. Det skalade
// rinner ut i backen (+x), och skalet hamnar i baljan under. Rullarna ritas för
// sig (farm/peel_roller) så att de kan snurra.
constexpr float PEEL_ROLL_Y = 0.74f;
ModelInfo buildRollerPeeler() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.7f, p.y); };
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            b.beam(M_MACHINE, {sx * 0.62f, 0.0f, sz * 0.36f}, {sx * 0.62f, 0.64f, sz * 0.36f}, 0.06f, 0.06f);
            b.box(M_IRON, {sx * 0.62f, 0.01f, sz * 0.36f}, {0.14f, 0.02f, 0.14f});
        }
    for (int sz = -1; sz <= 1; sz += 2) b.beam(M_MACHINE, {-0.68f, 0.3f, sz * 0.36f}, {0.68f, 0.3f, sz * 0.36f}, 0.05f, 0.05f);
    // Kammaren: ett tråg av rostfri plåt över rullarna.
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.6f, 1.0f, p.y); };
    const float cx = 0.68f, cz = 0.34f, y0 = 0.62f, y1 = 0.98f, t = 0.02f;
    b.box(M_ZINC, {0, y0, 0}, {cx * 2, 0.03f, cz * 2});
    // Bakväggen är hög mot stänket; framväggen når bara över rullarna så att
    // man ser potatisen rulla.
    for (int sz = -1; sz <= 1; sz += 2) {
        float top = sz < 0 ? y1 : 0.86f;
        b.box(M_ZINC, {0, (y0 + top) / 2, sz * (cz - t / 2)}, {cx * 2, top - y0, t});
        b.pole(M_ZINC, {-cx, top, sz * cz}, {cx, top, sz * cz}, 0.016f, 0.016f, 8);
    }
    b.box(M_ZINC, {-cx + t / 2, (y0 + y1) / 2, 0}, {t, y1 - y0, cz * 2 - 2 * t});
    b.box(M_ZINC, {cx - t / 2, (y0 + 0.8f) / 2, 0}, {t, 0.8f - y0, cz * 2 - 2 * t});
    // Lagren vid rullarnas ändar.
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_MACHINE, {sx * (cx - 0.05f), PEEL_ROLL_Y, 0}, {0.05f, 0.1f, cz * 2 - 0.06f});
    // Kugghjulslådan vid tratten och motorn under den.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.1f, 0.9f, p.y); };
    b.box(M_MACHINE, {-cx - 0.06f, 0.6f, 0}, {0.1f, 0.4f, 0.62f});
    b.box(M_MACHINE, {-0.42f, 0.38f, 0.0f}, {0.36f, 0.22f, 0.26f});
    b.pole(M_MACHINE, {-0.6f, 0.38f, 0}, {-0.24f, 0.38f, 0}, 0.11f, 0.11f, 14);
    for (int k = 0; k < 6; k++) b.pole(M_BLACK, {-0.56f + k * 0.06f, 0.38f, 0}, {-0.55f + k * 0.06f, 0.38f, 0}, 0.115f, 0.115f, 14);
    b.box(M_PAINT_RED, {-cx - 0.06f, 0.48f, 0.32f}, {0.12f, 0.36f, 0.04f}); // remskydd
    // Tratten in, som på tvättrumman.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.9f, 1.4f, p.y); };
    const Vector3 hp = {-0.92f, 1.0f, 0};
    b.cylinder(M_ZINC, hp, 0.1f, 0.3f, 16, false, 0.26f);
    b.cylinderIn(M_ZINC, hp, 0.095f, 0.3f, 16, 0.255f);
    b.disc(M_BLACK, {hp.x, hp.y + 0.01f, hp.z}, 0.1f, 16);
    b.beam(M_ZINC, {hp.x + 0.02f, hp.y + 0.02f, 0}, {-0.55f, PEEL_ROLL_Y + 0.12f, 0}, 0.2f, 0.02f);
    for (int sz = -1; sz <= 1; sz += 2) b.beam(M_MACHINE, {-0.62f, 0.64f, sz * 0.36f}, {hp.x, hp.y + 0.05f, sz * 0.18f}, 0.04f, 0.04f);
    // Rännan ut och backen för det skalade.
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.3f, p.y); };
    b.beam(M_ZINC, {cx - 0.04f, PEEL_ROLL_Y + 0.02f, 0}, {0.9f, 0.32f, 0}, 0.24f, 0.02f);
    for (int sz = -1; sz <= 1; sz += 2)
        b.beam(M_ZINC, {cx - 0.04f, PEEL_ROLL_Y + 0.06f, sz * 0.12f}, {0.9f, 0.36f, sz * 0.12f}, 0.015f, 0.06f);
    const float ox = 0.92f, ow = 0.26f, od = 0.5f, oh = 0.22f;
    b.box(M_CRATE, {ox, 0.015f, 0}, {ow, 0.03f, od});
    b.box(M_CRATE, {ox, 0.065f, 0}, {ow - 2 * t, 0.02f, od - 2 * t});
    for (int sz = -1; sz <= 1; sz += 2) b.box(M_CRATE, {ox, oh / 2, sz * (od / 2 - t / 2)}, {ow, oh, t});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_CRATE, {ox + sx * (ow / 2 - t / 2), oh / 2, 0}, {t, oh, od - 2 * t});
    // Baljan för skalet under kammaren, halvfull med brunt skal.
    b.cylinder(M_BLACK, {0.15f, 0.0f, 0}, 0.24f, 0.2f, 18, false, 0.27f);
    b.cylinderIn(M_BLACK, {0.15f, 0.02f, 0}, 0.23f, 0.18f, 18, 0.26f);
    b.disc(M_POTATO, {0.15f, 0.13f, 0}, 0.25f, 18);
    b.pole(M_ZINC, {0.15f, 0.62f, 0}, {0.15f, 0.36f, 0}, 0.06f, 0.09f, 10, false);
    // Spolröret ovanför rullarna, med munstycken, och röret ner bakom.
    b.ao = [](Vector3 p) { return 0.65f + 0.35f * sm(0.4f, 1.3f, p.y); };
    const float sy = 1.2f, szp = -0.05f;
    b.pole(M_PAINT_BLUE, {-0.6f, sy, szp}, {0.6f, sy, szp}, 0.025f, 0.025f, 8);
    for (int k = 0; k < 6; k++) {
        float x = -0.5f + k * 0.2f;
        b.pole(M_BLACK, {x, sy, szp}, {x, sy - 0.05f, szp + 0.01f}, 0.012f, 0.008f, 6);
    }
    b.pole(M_PAINT_BLUE, {0.6f, sy, szp}, {0.6f, sy, -0.44f}, 0.025f, 0.025f, 8);
    b.pole(M_PAINT_BLUE, {0.6f, sy, -0.44f}, {0.6f, 0.3f, -0.44f}, 0.025f, 0.025f, 8);
    b.pole(M_PAINT_BLUE, {-0.6f, sy, szp}, {-0.6f, sy, -0.3f}, 0.02f, 0.02f, 8);
    b.pole(M_MACHINE, {-0.6f, y1, -0.3f}, {-0.6f, sy, -0.3f}, 0.02f, 0.02f, 8);
    // En liten skylt på bakväggen.
    b.box(M_PAINT_RED, {0.2f, 0.9f, -cz - 0.012f}, {0.36f, 0.12f, 0.01f});
    return b.finish();
}
// En rulle, axeln längs x genom origo.
ModelInfo buildPeelRoller() {
    Builder b;
    b.ao = flatAO;
    b.pole(M_CARBORUNDUM, {-0.6f, 0, 0}, {0.6f, 0, 0}, 0.045f, 0.045f, 12, true);
    b.pole(M_IRON, {-0.64f, 0, 0}, {0.64f, 0, 0}, 0.015f, 0.015f, 6, true);
    return b.finish();
}

// ------------------------------------------------------------ chipslinjen
// Skivor: en liten trave tunna, skalade skivor som glider isär.
ModelInfo buildPotatoSlices() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.75f + 0.25f * sm(0.0f, 0.03f, p.y); };
    for (int k = 0; k < 5; k++) {
        float ox = (rnd01(k, 1, 471) - 0.5f) * 0.014f, oz = (rnd01(k, 2, 471) - 0.5f) * 0.014f;
        float r = 0.026f + 0.004f * rnd01(k, 3, 471), y = k * 0.0055f;
        b.cylinder(M_POTATO_PEELED, {ox, y, oz}, r, 0.004f, 12, true);
    }
    return b.finish();
}
// Chips: en pappersbåt med röda ränder, full av gyllene chips.
ModelInfo buildChips() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.7f + 0.3f * sm(0.0f, 0.04f, p.y); };
    const float w = 0.08f, d = 0.055f, h = 0.022f, t = 0.002f;
    b.box(M_CHIPBOAT, {0, 0.0f, 0}, {w, t, d});
    for (int sz = -1; sz <= 1; sz += 2) b.box(M_CHIPBOAT, {0, h / 2, sz * (d / 2 - t / 2)}, {w, h, t});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_CHIPBOAT, {sx * (w / 2 - t / 2), h / 2, 0}, {t, h, d - 2 * t});
    // Chipsen: tunna, böjda skivor som lutar åt olika håll i en hög.
    for (int i = 0; i < 16; i++) {
        float x = (rnd01(i, 1, 481) - 0.5f) * (w - 0.02f), z = (rnd01(i, 2, 481) - 0.5f) * (d - 0.016f);
        float hill = 1.0f - 1.6f * (x * x / (w * w) + z * z / (d * d));
        float y = 0.01f + 0.022f * std::max(0.2f, hill) + 0.004f * rnd01(i, 3, 481);
        float a = rnd01(i, 4, 481) * 2 * PI, tilt = 0.4f + 0.6f * rnd01(i, 5, 481);
        Vector3 n = {std::cos(a) * tilt, 1.0f, std::sin(a) * tilt};
        n = Vector3Normalize(n);
        Vector3 u = Vector3Normalize(Vector3CrossProduct(n, {0.3f, 0, 1}));
        Vector3 v = Vector3CrossProduct(n, u);
        const float r = 0.017f;
        Vector3 c = {x, y, z};
        // En böjd chip: fyra trianglar runt mitten, kanterna lite uppåt.
        Vector3 pts[6];
        for (int k = 0; k < 6; k++) {
            float ang = k * PI / 3;
            Vector3 e = Vector3Add(Vector3Scale(u, std::cos(ang) * r), Vector3Scale(v, std::sin(ang) * r * 0.85f));
            pts[k] = Vector3Add(Vector3Add(c, e), Vector3Scale(n, 0.004f * std::cos(2 * ang)));
        }
        b.poly(M_FRIES, {c, pts[0], pts[1], pts[2], pts[3], pts[4], pts[5]});
        b.poly(M_FRIES, {c, pts[5], pts[4], pts[3], pts[2], pts[1], pts[0]});
    }
    return b.finish();
}

// Chipsskäraren: en rund kåpa av plåt där ett hjul slungar potatisen mot
// knivar. Tratten ovanpå, motorn under och en ränna ner i backen (+x).
ModelInfo buildSlicer() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.7f, p.y); };
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            b.beam(M_MACHINE, {sx * 0.28f, 0.0f, sz * 0.28f}, {sx * 0.24f, 0.72f, sz * 0.24f}, 0.05f, 0.05f);
            b.box(M_IRON, {sx * 0.28f, 0.01f, sz * 0.28f}, {0.12f, 0.02f, 0.12f});
        }
    for (int sx = -1; sx <= 1; sx += 2) b.beam(M_MACHINE, {sx * 0.26f, 0.3f, -0.26f}, {sx * 0.26f, 0.3f, 0.26f}, 0.04f, 0.04f);
    // Motorn under kåpan, med kylflänsar.
    b.cylinder(M_MACHINE, {0, 0.42f, 0}, 0.13f, 0.28f, 16, false);
    for (int k = 0; k < 5; k++) b.cylinder(M_BLACK, {0, 0.45f + k * 0.05f, 0}, 0.137f, 0.012f, 16, false);
    b.disc(M_BLACK, {0, 0.42f, 0}, 0.13f, 16);
    // Kåpan: en låg cylinder av plåt med en vulst och ett lock.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.7f, 1.05f, p.y); };
    b.cylinder(M_ZINC, {0, 0.7f, 0}, 0.34f, 0.3f, 24, false);
    b.cylinder(M_ZINC, {0, 0.98f, 0}, 0.355f, 0.03f, 24, false);
    b.disc(M_ZINC, {0, 1.01f, 0}, 0.355f, 24);
    b.disc(M_ZINC, {0, 0.7f, 0}, 0.34f, 24);
    // Bultar runt locket.
    for (int k = 0; k < 10; k++) {
        float a = k * 2 * PI / 10;
        b.cylinder(M_IRON, {std::cos(a) * 0.32f, 1.01f, std::sin(a) * 0.32f}, 0.012f, 0.012f, 6, true);
    }
    // Tratten in.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(1.0f, 1.35f, p.y); };
    b.cylinder(M_ZINC, {0, 1.01f, 0}, 0.07f, 0.12f, 14, false);
    b.cylinder(M_ZINC, {0, 1.13f, 0}, 0.07f, 0.22f, 16, false, 0.22f);
    b.cylinderIn(M_ZINC, {0, 1.13f, 0}, 0.066f, 0.22f, 16, 0.215f);
    b.disc(M_BLACK, {0, 1.14f, 0}, 0.07f, 14);
    // Rännan ut och backen för skivorna.
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.3f, p.y); };
    b.box(M_ZINC, {0.36f, 0.76f, 0}, {0.1f, 0.12f, 0.2f});
    b.beam(M_ZINC, {0.38f, 0.74f, 0}, {0.52f, 0.3f, 0}, 0.2f, 0.02f);
    for (int sz = -1; sz <= 1; sz += 2) b.beam(M_ZINC, {0.38f, 0.78f, sz * 0.1f}, {0.52f, 0.34f, sz * 0.1f}, 0.015f, 0.06f);
    const float ox = 0.52f, ow = 0.24f, od = 0.46f, oh = 0.2f, t = 0.02f;
    b.box(M_CRATE, {ox, 0.015f, 0}, {ow, 0.03f, od});
    b.box(M_CRATE, {ox, 0.065f, 0}, {ow - 2 * t, 0.02f, od - 2 * t});
    for (int sz = -1; sz <= 1; sz += 2) b.box(M_CRATE, {ox, oh / 2, sz * (od / 2 - t / 2)}, {ow, oh, t});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_CRATE, {ox + sx * (ow / 2 - t / 2), oh / 2, 0}, {t, oh, od - 2 * t});
    // Strömbrytaren på framsidan.
    b.box(M_MACHINE, {-0.2f, 0.62f, 0.3f}, {0.12f, 0.16f, 0.07f});
    b.box(M_PAINT_RED, {-0.2f, 0.64f, 0.34f}, {0.04f, 0.04f, 0.02f});
    return b.finish();
}
// Chipsfritösen: ett långt tråg med het olja, en huv med skorsten över mitten
// och ett band av galler som drar skivorna genom oljan. In vid -x, ut vid +x
// där ett lutande band lyfter chipsen upp och ner i backen.
constexpr float FRYER_OIL_Y = 0.8f;
ModelInfo buildChipFryer() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.6f, p.y); };
    const float px = 1.0f, pz = 0.4f, y0 = 0.52f, y1 = 0.88f, t = 0.02f;
    for (float x : {-0.92f, 0.0f, 0.92f})
        for (int sz = -1; sz <= 1; sz += 2) {
            b.beam(M_MACHINE, {x, 0.0f, sz * 0.36f}, {x, y0, sz * 0.36f}, 0.06f, 0.06f);
            b.box(M_IRON, {x, 0.01f, sz * 0.36f}, {0.14f, 0.02f, 0.14f});
        }
    // Brännaren under tråget, med glöd i springorna.
    b.box(M_BLACK, {0, 0.3f, 0}, {1.7f, 0.24f, 0.6f});
    for (int k = 0; k < 7; k++) b.box(M_EMBER, {-0.72f + k * 0.24f, 0.3f, 0.302f}, {0.12f, 0.03f, 0.01f});
    // Tråget och oljan.
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.5f, 0.9f, p.y); };
    b.box(M_ZINC, {0, y0, 0}, {px * 2, 0.03f, pz * 2});
    for (int sz = -1; sz <= 1; sz += 2) {
        b.box(M_ZINC, {0, (y0 + y1) / 2, sz * (pz - t / 2)}, {px * 2, y1 - y0, t});
        b.pole(M_ZINC, {-px, y1, sz * pz}, {px, y1, sz * pz}, 0.016f, 0.016f, 8);
    }
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_ZINC, {sx * (px - t / 2), (y0 + y1) / 2, 0}, {t, y1 - y0, pz * 2 - 2 * t});
    b.ao = flatAO;
    b.quad(M_OIL, {-px + t, FRYER_OIL_Y, pz - t}, {px - t, FRYER_OIL_Y, pz - t}, {px - t, FRYER_OIL_Y, -pz + t}, {-px + t, FRYER_OIL_Y, -pz + t});
    // Huven: en låda med sneda sidor över mitten och en skorsten.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.9f, 1.6f, p.y); };
    const float hx = 0.55f, hy0 = 1.18f, hy1 = 1.42f, hz0 = 0.44f, hz1 = 0.2f;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) b.beam(M_ZINC, {sx * (hx - 0.04f), y1, sz * (pz - 0.03f)}, {sx * (hx - 0.04f), hy0, sz * (pz - 0.03f)}, 0.04f, 0.04f);
    auto Q = [&](Vector3 a, Vector3 c2, Vector3 d, Vector3 e) { b.quad(M_ZINC, a, c2, d, e); b.quad(M_ZINC, a, e, d, c2); };
    Q({-hx, hy0, hz0}, {hx, hy0, hz0}, {hx, hy1, hz1}, {-hx, hy1, hz1});
    Q({-hx, hy0, -hz0}, {-hx, hy1, -hz1}, {hx, hy1, -hz1}, {hx, hy0, -hz0});
    Q({-hx, hy1, hz1}, {hx, hy1, hz1}, {hx, hy1, -hz1}, {-hx, hy1, -hz1});
    for (int sx = -1; sx <= 1; sx += 2) b.poly(M_ZINC, {{sx * hx, hy0, hz0}, {sx * hx, hy1, hz1}, {sx * hx, hy1, -hz1}, {sx * hx, hy0, -hz0}});
    for (int sx = -1; sx <= 1; sx += 2) b.poly(M_ZINC, {{sx * hx, hy0, -hz0}, {sx * hx, hy1, -hz1}, {sx * hx, hy1, hz1}, {sx * hx, hy0, hz0}});
    b.cylinder(M_ZINC, {0.15f, hy1, -0.05f}, 0.1f, 0.6f, 14, false);
    b.cylinder(M_ZINC, {0.15f, hy1 + 0.6f, -0.05f}, 0.15f, 0.06f, 14, true, 0.04f);
    // Inmatningen vid -x: en tratt och en ränna ner i oljan.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.9f, 1.4f, p.y); };
    const Vector3 hp = {-1.18f, 0.98f, 0};
    b.cylinder(M_ZINC, hp, 0.09f, 0.26f, 16, false, 0.24f);
    b.cylinderIn(M_ZINC, hp, 0.085f, 0.26f, 16, 0.235f);
    b.disc(M_BLACK, {hp.x, hp.y + 0.01f, hp.z}, 0.09f, 16);
    b.beam(M_ZINC, {hp.x + 0.02f, hp.y + 0.02f, 0}, {-0.85f, FRYER_OIL_Y + 0.05f, 0}, 0.2f, 0.02f);
    b.beam(M_MACHINE, {-0.92f, y0, -0.36f}, {hp.x, hp.y, -0.16f}, 0.04f, 0.04f);
    b.beam(M_MACHINE, {-0.92f, y0, 0.36f}, {hp.x, hp.y, 0.16f}, 0.04f, 0.04f);
    // Det lutande bandet ut vid +x och backen.
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.5f, p.y); };
    for (int sz = -1; sz <= 1; sz += 2) b.beam(M_MACHINE, {0.8f, FRYER_OIL_Y - 0.05f, sz * 0.2f}, {1.12f, 1.02f, sz * 0.2f}, 0.03f, 0.08f);
    b.beam(M_PERFORATED, {0.8f, FRYER_OIL_Y - 0.03f, 0}, {1.12f, 1.04f, 0}, 0.38f, 0.01f);
    b.beam(M_ZINC, {1.12f, 1.0f, 0}, {1.22f, 0.32f, 0}, 0.2f, 0.02f);
    b.beam(M_MACHINE, {1.12f, 0.0f, -0.2f}, {1.12f, 1.0f, -0.2f}, 0.04f, 0.04f);
    b.beam(M_MACHINE, {1.12f, 0.0f, 0.2f}, {1.12f, 1.0f, 0.2f}, 0.04f, 0.04f);
    const float ox = 1.22f, ow = 0.22f, od = 0.46f, oh = 0.2f;
    b.box(M_CRATE, {ox, 0.015f, 0}, {ow, 0.03f, od});
    b.box(M_CRATE, {ox, 0.065f, 0}, {ow - 2 * t, 0.02f, od - 2 * t});
    for (int sz = -1; sz <= 1; sz += 2) b.box(M_CRATE, {ox, oh / 2, sz * (od / 2 - t / 2)}, {ow, oh, t});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_CRATE, {ox + sx * (ow / 2 - t / 2), oh / 2, 0}, {t, oh, od - 2 * t});
    // Termometern och reglaget på framsidan.
    b.box(M_MACHINE, {-0.4f, 0.72f, pz + 0.05f}, {0.22f, 0.2f, 0.06f});
    b.cylinder(M_BLACK, {-0.4f, 0.75f, pz + 0.08f}, 0.05f, 0.01f, 12, true);
    return b.finish();
}

// ------------------------------------------------------------ det man bär
// Hinken: zink, smalare i botten, med en vulst upptill och en bygel av tråd.
// Foten i origo; 0,26 m hög.
ModelInfo buildBucket() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.0f, 0.26f, p.y); };
    const float h = 0.26f, r0 = 0.105f, r1 = 0.145f;
    b.cylinder(M_ZINC, {0, 0, 0}, r0, h, 20, false, r1);
    b.cylinderIn(M_ZINC, {0, 0.01f, 0}, r0 - 0.004f, h - 0.01f, 20, r1 - 0.004f);
    b.disc(M_ZINC, {0, 0.012f, 0}, r0 - 0.004f, 20);
    for (float y : {0.07f, 0.16f}) b.cylinder(M_ZINC, {0, y, 0}, r0 + (r1 - r0) * y / h + 0.003f, 0.012f, 20, false);
    b.cylinder(M_ZINC, {0, h - 0.008f, 0}, r1 + 0.006f, 0.016f, 20, false);
    b.annulus(M_ZINC, {0, h + 0.008f, 0}, r1 - 0.004f, r1 + 0.006f, 20);
    // Bygeln: en båge av korta raka bitar, och ett handtag av trä i mitten.
    Vector3 prev{};
    for (int k = 0; k <= 10; k++) {
        float a = PI * k / 10.0f;
        Vector3 q = {std::cos(a) * (r1 + 0.008f), h + std::sin(a) * 0.15f, 0};
        if (k > 0) b.pole(M_IRON, prev, q, 0.0035f, 0.0035f, 5, false);
        prev = q;
    }
    b.pole(M_WOOD, {-0.04f, h + 0.15f, 0}, {0.04f, h + 0.15f, 0}, 0.011f, 0.011f, 8);
    return b.finish();
}

// Säcken: jute som buktar ut, med ett ombrett kant upptill där man ser in.
// Foten i origo; 0,42 m hög. Profilen är stapelvis koner.
ModelInfo buildSack() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.4f, p.y); };
    const float prof[][2] = {{0.0f, 0.13f}, {0.05f, 0.175f}, {0.15f, 0.2f}, {0.26f, 0.195f}, {0.34f, 0.17f}, {0.4f, 0.165f}};
    const int n = sizeof(prof) / sizeof(prof[0]);
    b.disc(M_BURLAP, {0, 0.002f, 0}, prof[0][1], 18);
    for (int k = 0; k + 1 < n; k++)
        b.cylinder(M_BURLAP, {0, prof[k][0], 0}, prof[k][1], prof[k + 1][0] - prof[k][0], 18, false, prof[k + 1][1]);
    b.cylinderIn(M_BURLAP, {0, 0.2f, 0}, 0.19f, 0.2f, 18, 0.162f);
    // Den ombrutna kanten.
    b.cylinder(M_BURLAP, {0, 0.37f, 0}, 0.172f, 0.05f, 18, false, 0.178f);
    b.annulus(M_BURLAP, {0, 0.42f, 0}, 0.158f, 0.178f, 18);
    // Ett snöre runt halsen.
    b.cylinder(M_STRAW, {0, 0.335f, 0}, 0.172f, 0.012f, 18, false);
    return b.finish();
}

// Skottkärran: ett rött flak av plåt, två trähandtag, ett hjul fram och två
// ben bak. Flaket ligger runt origo, hjulet åt -z, handtagen åt +z. Foten på y = 0.
ModelInfo buildWheelbarrow() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.6f, p.y); };
    // Flaket: botten och fyra sidor som lutar utåt.
    const float y0 = 0.32f, y1 = 0.6f;
    const float bx = 0.2f, bz0 = -0.28f, bz1 = 0.2f;     // botten
    const float tx = 0.33f, tz0 = -0.5f, tz1 = 0.32f;    // kanten upptill
    auto Q = [&](Vector3 a, Vector3 c, Vector3 d, Vector3 e) { b.quad(M_PAINT_RED, a, c, d, e); b.quad(M_PAINT_RED, a, e, d, c); };
    Vector3 B00 = {-bx, y0, bz0}, B10 = {bx, y0, bz0}, B11 = {bx, y0, bz1}, B01 = {-bx, y0, bz1};
    Vector3 T00 = {-tx, y1, tz0}, T10 = {tx, y1, tz0}, T11 = {tx, y1, tz1}, T01 = {-tx, y1, tz1};
    Q(B00, B10, B11, B01);
    Q(B00, T00, T10, B10);   // fram
    Q(B01, B11, T11, T01);   // bak
    Q(B00, B01, T01, T00);   // vänster
    Q(B10, T10, T11, B11);   // höger
    // Kanten: en rund list runt om.
    b.pole(M_PAINT_RED, T00, T10, 0.012f, 0.012f, 6);
    b.pole(M_PAINT_RED, T10, T11, 0.012f, 0.012f, 6);
    b.pole(M_PAINT_RED, T11, T01, 0.012f, 0.012f, 6);
    b.pole(M_PAINT_RED, T01, T00, 0.012f, 0.012f, 6);
    // Handtagen: från hjulets axel, under flaket och bakåt till greppen.
    const float wz = -0.62f, wr = 0.17f;
    for (int sx = -1; sx <= 1; sx += 2) {
        Vector3 a = {sx * 0.12f, wr, wz}, m = {sx * 0.2f, y0 - 0.02f, bz1}, e = {sx * 0.27f, 0.62f, 0.95f};
        b.beam(M_WOOD, a, m, 0.04f, 0.045f);
        b.beam(M_WOOD, m, e, 0.04f, 0.045f);
        b.pole(M_RUBBER, Vector3Lerp(m, e, 0.72f), e, 0.019f, 0.019f, 8);
        // Benen bak.
        b.beam(M_IRON, {sx * 0.18f, y0 - 0.01f, 0.08f}, {sx * 0.2f, 0.0f, 0.12f}, 0.025f, 0.025f);
        b.box(M_IRON, {sx * 0.2f, 0.01f, 0.12f}, {0.03f, 0.02f, 0.09f});
        // Stöttor från flaket till handtagen.
        b.beam(M_IRON, {sx * 0.17f, y0, bz0 + 0.02f}, {sx * 0.15f, wr + 0.04f, wz + 0.1f}, 0.02f, 0.02f);
    }
    // Hjulet: däck, fälg och nav på en axel längs x.
    b.pole(M_RUBBER, {-0.05f, wr, wz}, {0.05f, wr, wz}, wr, wr, 20);
    b.pole(M_ZINC, {-0.052f, wr, wz}, {0.052f, wr, wz}, wr * 0.62f, wr * 0.62f, 16);
    b.pole(M_IRON, {-0.13f, wr, wz}, {0.13f, wr, wz}, 0.014f, 0.014f, 8);
    return b.finish();
}

// ------------------------------------------------------------ automatiken
// Ett band är raka bitar om 1 m längs +z, med benen och ändarna för sig, så
// att det kan bli hur långt som helst. Ytan ligger på BELT_TOP.
constexpr float BELT_TOP = 0.36f;
ModelInfo buildBeltSection() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.1f, BELT_TOP, p.y); };
    b.box(M_RUBBER, {0, BELT_TOP - 0.015f, 0.5f}, {0.42f, 0.03f, 1.0f});
    b.box(M_RUBBER, {0, 0.17f, 0.5f}, {0.4f, 0.012f, 1.0f}); // returen under
    for (int sx = -1; sx <= 1; sx += 2) {
        b.box(M_MACHINE, {sx * 0.235f, 0.33f, 0.5f}, {0.03f, 0.16f, 1.0f});
        b.box(M_MACHINE, {sx * 0.222f, 0.416f, 0.5f}, {0.056f, 0.012f, 1.0f});
    }
    for (float z : {0.25f, 0.75f}) b.pole(M_ZINC, {-0.215f, 0.31f, z}, {0.215f, 0.31f, z}, 0.022f, 0.022f, 8);
    return b.finish();
}
ModelInfo buildBeltLeg() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.3f, p.y); };
    for (int sx = -1; sx <= 1; sx += 2) {
        b.beam(M_MACHINE, {sx * 0.235f, 0.0f, 0}, {sx * 0.235f, 0.26f, 0}, 0.035f, 0.035f);
        b.box(M_IRON, {sx * 0.235f, 0.008f, 0}, {0.1f, 0.016f, 0.1f});
    }
    b.beam(M_MACHINE, {-0.235f, 0.12f, 0}, {0.235f, 0.12f, 0}, 0.025f, 0.025f);
    b.beam(M_MACHINE, {-0.235f, 0.04f, 0}, {0.235f, 0.22f, 0}, 0.02f, 0.02f);
    return b.finish();
}
// Valsen där bandet vänder. Står vid z = 0 och sticker ut mot -z.
ModelInfo buildBeltEnd() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.15f, BELT_TOP, p.y); };
    b.pole(M_RUBBER, {-0.21f, BELT_TOP - 0.06f, 0}, {0.21f, BELT_TOP - 0.06f, 0}, 0.062f, 0.062f, 14);
    for (int sx = -1; sx <= 1; sx += 2) {
        b.box(M_MACHINE, {sx * 0.235f, 0.33f, -0.03f}, {0.03f, 0.16f, 0.1f});
        b.pole(M_BLACK, {sx * 0.25f, BELT_TOP - 0.06f, 0}, {sx * 0.27f, BELT_TOP - 0.06f, 0}, 0.025f, 0.025f, 8);
    }
    return b.finish();
}

// Skopan: en liten elevator med skopor på en kedja. Den nedre änden når in i
// bergets fot (+z), skoporna går upp längs balkarna och tippar potatisen i
// lådan bak. Skoporna ritas för sig, så att de kan röra sig.
ModelInfo buildScoop() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.5f, p.y); };
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_IRON, {sx * 0.48f, 0.05f, -0.05f}, {0.1f, 0.1f, 1.3f});
    b.box(M_MACHINE, {0, 0.14f, -0.05f}, {1.1f, 0.08f, 1.2f});
    // Lådan för det skopan tagit.
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.18f, 0.62f, p.y); };
    const float bx = 0.42f, z0 = -0.62f, z1 = -0.04f, y0 = 0.18f, y1 = 0.42f, t = 0.02f;
    b.box(M_ZINC, {0, y0 + 0.01f, (z0 + z1) / 2}, {bx * 2, 0.02f, z1 - z0});
    b.box(M_ZINC, {0, (y0 + y1) / 2, z0 + t / 2}, {bx * 2, y1 - y0, t});
    b.box(M_ZINC, {0, (y0 + y1) / 2 - 0.03f, z1 - t / 2}, {bx * 2, y1 - y0 - 0.06f, t});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_ZINC, {sx * (bx - t / 2), (y0 + y1) / 2, (z0 + z1) / 2}, {t, y1 - y0, z1 - z0 - 2 * t});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_MACHINE, {sx * bx, y1 + 0.01f, (z0 + z1) / 2}, {0.04f, 0.03f, z1 - z0 + 0.03f});
    b.box(M_MACHINE, {0, y1 + 0.01f, z0}, {bx * 2 + 0.03f, 0.03f, 0.04f});
    // Elevatorn: från foten av berget upp till huven över lådan.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.1f, 1.0f, p.y); };
    const Vector3 T = {0, 0.14f, 1.32f}, H = {0, 1.3f, -0.12f};
    for (int sx = -1; sx <= 1; sx += 2) {
        Vector3 o = {sx * 0.19f, 0, 0};
        b.beam(M_MACHINE, Vector3Add(T, o), Vector3Add(H, o), 0.03f, 0.2f);
    }
    // Ben upp till balkarna.
    auto at = [&](float z) { float k = (z - T.z) / (H.z - T.z); return T.y + k * (H.y - T.y); };
    for (float z : {0.25f, 0.68f})
        for (int sx = -1; sx <= 1; sx += 2)
            b.beam(M_MACHINE, {sx * 0.32f, 0.18f, z}, {sx * 0.2f, at(z) - 0.08f, z}, 0.04f, 0.04f);
    b.beam(M_MACHINE, {-0.2f, at(0.25f) - 0.12f, 0.25f}, {0.2f, at(0.25f) - 0.12f, 0.25f}, 0.03f, 0.03f);
    b.pole(M_IRON, {-0.17f, T.y, T.z}, {0.17f, T.y, T.z}, 0.07f, 0.07f, 12);
    // Huven och rännan ner i lådan.
    b.box(M_MACHINE, {0, H.y, H.z}, {0.44f, 0.26f, 0.3f});
    b.box(M_MACHINE, {0, H.y + 0.14f, H.z}, {0.48f, 0.03f, 0.34f});
    {
        // En sluttande plåt från huven ner i lådan, synlig från båda håll.
        Vector3 a = {-0.13f, H.y - 0.12f, H.z - 0.08f}, c = {0.13f, H.y - 0.12f, H.z - 0.08f};
        Vector3 d = {0.13f, 0.74f, -0.36f}, e = {-0.13f, 0.74f, -0.36f};
        b.quad(M_ZINC, a, c, d, e);
        b.quad(M_ZINC, c, a, e, d);
        for (int sx = -1; sx <= 1; sx += 2)
            b.beam(M_ZINC, {sx * 0.13f, H.y - 0.1f, H.z - 0.08f}, {sx * 0.13f, 0.76f, -0.36f}, 0.012f, 0.05f);
    }
    // Motorn på sidan, med ett avgasrör.
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.18f, 0.6f, p.y); };
    b.box(M_MACHINE, {0.42f, 0.33f, 0.42f}, {0.2f, 0.3f, 0.32f});
    b.box(M_BLACK, {0.42f, 0.5f, 0.42f}, {0.16f, 0.04f, 0.26f});
    b.pole(M_BLACK, {0.46f, 0.52f, 0.52f}, {0.46f, 0.82f, 0.52f}, 0.022f, 0.02f, 8);
    b.cylinder(M_BLACK, {0.46f, 0.82f, 0.52f}, 0.03f, 0.03f, 8, true);
    b.pole(M_BLACK, {0.31f, 0.4f, 0.42f}, {0.2f, at(0.42f) - 0.02f, 0.42f}, 0.012f, 0.012f, 6); // drivremmen
    return b.finish();
}

// Tvättrumman: en hålad trumma som snurrar över ett tråg med vatten. In i
// tratten till vänster (-x), ut i backen till höger (+x). Trumman ritas för sig.
constexpr float DRUM_Y = 0.92f;
ModelInfo buildWashDrum() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.7f, p.y); };
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            b.beam(M_MACHINE, {sx * 0.56f, 0.0f, sz * 0.4f}, {sx * 0.56f, 0.62f, sz * 0.4f}, 0.06f, 0.06f);
            b.box(M_IRON, {sx * 0.56f, 0.01f, sz * 0.4f}, {0.14f, 0.02f, 0.14f});
        }
    for (int sz = -1; sz <= 1; sz += 2) b.beam(M_MACHINE, {-0.62f, 0.6f, sz * 0.4f}, {0.62f, 0.6f, sz * 0.4f}, 0.06f, 0.08f);
    for (int sx = -1; sx <= 1; sx += 2) b.beam(M_MACHINE, {sx * 0.56f, 0.6f, -0.43f}, {sx * 0.56f, 0.6f, 0.43f}, 0.06f, 0.06f);
    // Tråget med vatten.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.3f, 0.6f, p.y); };
    const float tx = 0.52f, tz = 0.34f, ty0 = 0.3f, ty1 = 0.56f, t = 0.02f;
    b.box(M_ZINC, {0, ty0, 0}, {tx * 2, 0.02f, tz * 2});
    for (int sz = -1; sz <= 1; sz += 2) b.box(M_ZINC, {0, (ty0 + ty1) / 2, sz * (tz - t / 2)}, {tx * 2, ty1 - ty0, t});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_ZINC, {sx * (tx - t / 2), (ty0 + ty1) / 2, 0}, {t, ty1 - ty0, tz * 2 - 2 * t});
    b.ao = flatAO;
    b.quad(M_WATER, {-tx + t, 0.5f, tz - t}, {tx - t, 0.5f, tz - t}, {tx - t, 0.5f, -tz + t}, {-tx + t, 0.5f, -tz + t});
    // Rullarna som trumman vilar på.
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            b.pole(M_IRON, {sx * 0.48f - 0.04f, 0.63f, sz * 0.23f}, {sx * 0.48f + 0.04f, 0.63f, sz * 0.23f}, 0.05f, 0.05f, 10);
    // Tratten in.
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.9f, 1.4f, p.y); };
    const Vector3 hp = {-0.74f, 1.08f, 0};
    b.cylinder(M_ZINC, hp, 0.1f, 0.3f, 16, false, 0.26f);
    b.cylinderIn(M_ZINC, hp, 0.095f, 0.3f, 16, 0.255f);
    b.disc(M_BLACK, {hp.x, hp.y + 0.01f, hp.z}, 0.1f, 16);
    b.beam(M_ZINC, {hp.x + 0.02f, hp.y + 0.02f, 0}, {-0.55f, DRUM_Y + 0.05f, 0}, 0.18f, 0.02f);
    b.beam(M_MACHINE, {-0.62f, 0.62f, -0.4f}, {hp.x, hp.y + 0.05f, -0.18f}, 0.04f, 0.04f);
    b.beam(M_MACHINE, {-0.62f, 0.62f, 0.4f}, {hp.x, hp.y + 0.05f, 0.18f}, 0.04f, 0.04f);
    // Rännan ut och backen för de tvättade.
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.3f, p.y); };
    b.beam(M_ZINC, {0.58f, DRUM_Y - 0.15f, 0}, {0.74f, 0.3f, 0}, 0.22f, 0.02f);
    const float cx = 0.76f, cw = 0.26f, cd = 0.5f, ch = 0.22f;
    b.box(M_CRATE, {cx, 0.015f, 0}, {cw, 0.03f, cd});
    b.box(M_CRATE, {cx, 0.065f, 0}, {cw - 2 * t, 0.02f, cd - 2 * t});
    for (int sz = -1; sz <= 1; sz += 2) b.box(M_CRATE, {cx, ch / 2, sz * (cd / 2 - t / 2)}, {cw, ch, t});
    for (int sx = -1; sx <= 1; sx += 2) b.box(M_CRATE, {cx + sx * (cw / 2 - t / 2), ch / 2, 0}, {t, ch, cd - 2 * t});
    // Spolröret ovanför trumman, och pumpen bak.
    b.ao = [](Vector3 p) { return 0.65f + 0.35f * sm(0.4f, 1.3f, p.y); };
    b.pole(M_PAINT_BLUE, {-0.5f, DRUM_Y + 0.42f, -0.12f}, {0.5f, DRUM_Y + 0.42f, -0.12f}, 0.025f, 0.025f, 8);
    for (int k = 0; k < 5; k++) {
        float x = -0.4f + k * 0.2f;
        b.pole(M_BLACK, {x, DRUM_Y + 0.42f, -0.12f}, {x, DRUM_Y + 0.37f, -0.1f}, 0.012f, 0.008f, 6);
    }
    b.pole(M_PAINT_BLUE, {0.5f, DRUM_Y + 0.42f, -0.12f}, {0.5f, DRUM_Y + 0.42f, -0.48f}, 0.025f, 0.025f, 8);
    b.pole(M_PAINT_BLUE, {0.5f, DRUM_Y + 0.42f, -0.48f}, {0.5f, 0.42f, -0.48f}, 0.025f, 0.025f, 8);
    b.box(M_MACHINE, {0.3f, 0.36f, -0.5f}, {0.36f, 0.24f, 0.18f});
    b.box(M_BLACK, {0.3f, 0.5f, -0.5f}, {0.3f, 0.04f, 0.14f});
    return b.finish();
}
// Själva trumman, med axeln längs x genom origo.
ModelInfo buildDrumBarrel() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(-0.34f, 0.3f, p.y); };
    b.pole(M_PERFORATED, {-0.6f, 0, 0}, {0.6f, 0, 0}, 0.34f, 0.34f, 22, true);
    for (float x : {-0.48f, 0.48f}) b.pole(M_MACHINE, {x - 0.035f, 0, 0}, {x + 0.035f, 0, 0}, 0.365f, 0.365f, 22, true);
    // Lister på längden, så att man ser att den snurrar.
    for (int k = 0; k < 4; k++) {
        float a = k * PI / 2;
        Vector3 o = {0, std::cos(a) * 0.35f, std::sin(a) * 0.35f};
        b.beam(M_MACHINE, Vector3Add({-0.6f, 0, 0}, o), Vector3Add({0.6f, 0, 0}, o), 0.035f, 0.035f);
    }
    return b.finish();
}


ModelInfo buildGrassShort() { return buildGrass(10, 0.22f, 0.42f, 301); }
ModelInfo buildGrassTall() { return buildGrass(14, 0.45f, 0.8f, 307); }

// ------------------------------------------------------------ staket
// Gärdsgårdsliknande trästaket av rundvirke: en stolpe och tre slanor som
// spikats på utsidan (+z). En sektion är 3 m och går från x = -1,5 till 1,5;
// nästa sektions stolpe står vid x = 1,5. Varianterna skiljer sig i slanorna.
constexpr float FENCE_LEN = 3.0f;
ModelInfo buildFence(uint32_t seed) {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.7f, p.y); };
    const float x0 = -FENCE_LEN * 0.5f;
    float lean = (rnd01(1, 1, seed) - 0.5f) * 0.06f;
    float ph = 1.28f + 0.08f * rnd01(1, 2, seed);
    b.pole(M_POLE, {x0, -0.15f, 0}, {x0 + lean, ph, 0}, 0.08f, 0.07f, 9);
    b.ao = [](Vector3 p) { return 0.55f + 0.45f * sm(0.0f, 0.9f, p.y); };
    const float hs[3] = {0.36f, 0.72f, 1.08f};
    for (int k = 0; k < 3; k++) {
        float r = 0.045f + 0.012f * rnd01(k, 3, seed);
        float y0 = hs[k] + (rnd01(k, 4, seed) - 0.5f) * 0.06f;
        float y1 = hs[k] + (rnd01(k, 5, seed) - 0.5f) * 0.06f;
        float sag = 0.01f + 0.015f * rnd01(k, 6, seed);
        float a = x0 - 0.12f - 0.1f * rnd01(k, 7, seed), c = -x0 + 0.1f + 0.1f * rnd01(k, 8, seed);
        float z = 0.08f + r;
        // Två delar så att slanan hänger lite i mitten.
        Vector3 pa = {a, y0, z}, pm = {(a + c) * 0.5f, (y0 + y1) * 0.5f - sag, z}, pc = {c, y1, z};
        b.pole(M_POLE, pa, pm, r, r * 0.95f, 7, false);
        b.pole(M_POLE, pm, pc, r * 0.95f, r * 0.9f, 7, false);
        // Ändarna.
        auto cap = [&](Vector3 p, Vector3 d, float rr) {
            Vector3 e1 = {0, 1, 0}, e2 = Vector3CrossProduct(d, e1);
            std::vector<Vector3> pts;
            for (int i = 0; i < 7; i++) {
                float t = (float)i / 7 * 2 * PI;
                pts.push_back(Vector3Add(p, Vector3Add(Vector3Scale(e1, std::cos(t) * rr), Vector3Scale(e2, std::sin(t) * rr))));
            }
            b.poly(M_POLE, pts);
        };
        cap(pa, {-1, 0, 0}, r);
        cap(pc, {1, 0, 0}, r * 0.9f);
        // Spik: en liten mörk bricka där slanan möter stolpen.
        b.box(M_ROOF_METAL, {x0 + lean * hs[k] / ph, y0, z + r + 0.002f}, {0.016f, 0.016f, 0.005f});
    }
    return b.finish();
}
ModelInfo buildFenceA() { return buildFence(401); }
ModelInfo buildFenceB() { return buildFence(409); }
// Den sista stolpen i en rad (och grindens låsstolpe).
ModelInfo buildFencePost() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.7f, p.y); };
    b.pole(M_POLE, {0, -0.15f, 0}, {0, 1.34f, 0}, 0.085f, 0.075f, 9);
    return b.finish();
}
// En grind av gråa brädor med snedsträva. Gångjärnen sitter vid x = 0 och
// grinden går mot +x, så att den kan vridas upp runt sin grindstolpe.
constexpr float GATE_LEN = 3.0f;
ModelInfo buildGate() {
    Builder b;
    b.ao = [](Vector3 p) { return 0.5f + 0.5f * sm(0.0f, 0.7f, p.y); };
    b.pole(M_POLE, {0, -0.15f, 0}, {0, 1.5f, 0}, 0.11f, 0.1f, 10);
    b.cylinder(M_POLE, {0, 1.5f, 0}, 0.1f, 0.04f, 10, true, 0.04f);
    b.ao = [](Vector3 p) { return 0.6f + 0.4f * sm(0.0f, 0.9f, p.y); };
    const float x0 = 0.16f, x1 = GATE_LEN - 0.08f, y0 = 0.18f, y1 = 1.22f;
    const float t = 0.09f, d = 0.06f;
    b.beam(M_POLE, {x0, y0, 0}, {x0, y1, 0}, d, t);        // vid gångjärnen
    b.beam(M_POLE, {x1, y0, 0}, {x1, y1, 0}, d, t);        // fria änden
    for (int k = 0; k < 4; k++) {
        float y = y0 + 0.05f + k * (y1 - y0 - 0.1f) / 3.0f;
        b.beam(M_POLE, {x0 - 0.05f, y, 0.0f}, {x1 + 0.05f, y, 0.0f}, 0.11f, d);
    }
    b.beam(M_POLE, {x0 + 0.05f, y0 + 0.08f, 0.055f}, {x1 - 0.05f, y1 - 0.08f, 0.055f}, 0.1f, 0.05f); // snedsträvan
    // Gångjärn och regel.
    b.ao = flatAO;
    for (float y : {y0 + 0.12f, y1 - 0.12f}) {
        b.box(M_BLACK, {0.35f, y, 0.0f}, {0.5f, 0.05f, 0.075f});
        b.cylinder(M_BLACK, {0.0f, y - 0.06f, 0.0f}, 0.12f, 0.12f, 8, true);
    }
    b.box(M_BLACK, {x1 - 0.12f, 0.8f, 0.05f}, {0.28f, 0.05f, 0.03f});
    return b.finish();
}

const char* NAMES[] = {"farm/barn", "farm/house", "farm/silo", "farm/shed", "farm/bale", "farm/strawbale",
                       "farm/stand", "farm/pole", "farm/mailbox", "farm/grass", "farm/grass_tall", "farm/potato",
                       "farm/potato_lo", "farm/potato_vlo", "farm/fence", "farm/fence_b", "farm/fence_post", "farm/gate",
                       "farm/potato_washed", "farm/potato_peeled", "farm/fries", "farm/wash_tub", "farm/peeler", "farm/fry_pot", "farm/roadsign",
                       "farm/belt", "farm/belt_leg", "farm/belt_end", "farm/scoop", "farm/wash_drum", "farm/drum_barrel",
                       "farm/bucket", "farm/sack", "farm/wheelbarrow", "farm/roller_peeler", "farm/peel_roller",
                       "farm/potato_slices", "farm/potato_chips", "farm/slicer", "farm/chip_fryer"};

} // namespace

void load() {
    makeTextures();
    ModelInfo (*builders[])() = {buildBarn, buildHouse, buildSilo, buildShed, buildBale, buildStrawBale,
                                 buildStand, buildPole, buildMailbox, buildGrassShort, buildGrassTall, buildPotato,
                                 buildPotatoLo, buildPotatoVlo, buildFenceA, buildFenceB, buildFencePost, buildGate,
                                 buildPotatoWashed, buildPotatoPeeled, buildFries, buildWashTub, buildPeeler, buildFryPot, buildRoadSign,
                                 buildBeltSection, buildBeltLeg, buildBeltEnd, buildScoop, buildWashDrum, buildDrumBarrel,
                                 buildBucket, buildSack, buildWheelbarrow, buildRollerPeeler, buildPeelRoller,
                                 buildPotatoSlices, buildChips, buildSlicer, buildChipFryer};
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
