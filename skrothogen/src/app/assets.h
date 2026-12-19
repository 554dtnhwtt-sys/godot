// Laddar inbäddade tillgångar: modeller (Kenney och Quaternius), texturer,
// typsnitt och enkla former som ritas med kod.
#pragma once
#include <string>
#include <vector>

#include "app/gfx.h"
#include "raylib.h"

struct ModelInfo {
    Model model{};
    Vector3 size{1, 1, 1};  // storlek i meter
    Vector3 min{0, 0, 0};   // lägsta hörnet (miljömodellerna är inte centrerade)
    std::vector<gfx::MatParams> mats; // per raylib-material (index 0 är standard)
    bool ok = false;
};

namespace assets {

void install();        // före InitWindow: läs filer ur binären
void load();           // efter InitWindow
void unload();

// Kenney Factory Kit, centrerad i x/z och stående på y = 0.
const ModelInfo& model(const std::string& name);
// Miljömodeller från assets/env, t.ex. "q-nature/CommonTree_1". Inte centrerade.
const ModelInfo& env(const std::string& name);
// Lägger till en modell som ritats med kod bland miljömodellerna (t.ex. "farm/barn").
void registerEnv(const std::string& name, const ModelInfo& mi);

extern Font body, bold, title;
extern Material unlitMat;  // utan ljus (glöd, markeringar)
extern Mesh cube, cylinder, cone, sphere, arrow;

// Ritar en mesh med färg. `world` flyttar från lokala koordinater till världen.
void drawMesh(const Mesh& m, Matrix world, Color c, bool lit = true);
// En låda med mitten i `center`, vriden `yawDeg` runt y-axeln.
void drawBox(Vector3 center, Vector3 size, Color c, float yawDeg = 0.0f, bool lit = true);
// En modell med sina material.
void drawModel(const ModelInfo& mi, Matrix world, Color tint = WHITE);

// Text med typsnitt. `size` i pixlar.
void text(const Font& f, const char* s, float x, float y, float size, Color c);
Vector2 measure(const Font& f, const char* s, float size);
void textCentered(const Font& f, const char* s, float cx, float y, float size, Color c);

} // namespace assets
