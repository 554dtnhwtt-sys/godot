// Laddar inbäddade tillgångar: Kenney-modeller, typsnitt, belysningsshader
// och enkla former som ritas med kod.
#pragma once
#include <string>

#include "raylib.h"

struct ModelInfo {
    Model model{};
    Vector3 size{1, 1, 1}; // storlek i meter efter centrering
    bool ok = false;
};

namespace assets {

void install();        // före InitWindow: läs filer ur binären
void load();           // efter InitWindow
void unload();

const ModelInfo& model(const std::string& name);

extern Font body, bold, title;
extern Shader lit;
extern Material litMat;    // belyst, vit textur: färgen sätts per anrop
extern Material unlitMat;  // utan ljus (glöd, markeringar)
extern Mesh cube, cylinder, cone, sphere, arrow;

// Belysning och dimma, sätts en gång per bildruta.
void setLighting(Vector3 viewPos, Color sky, float fogNear, float fogFar, float sun);

// Ritar en mesh med färg. `world` flyttar från lokala koordinater till världen.
void drawMesh(const Mesh& m, Matrix world, Color c, bool lit = true);
// En låda med mitten i `center`, vriden `yawDeg` runt y-axeln.
void drawBox(Vector3 center, Vector3 size, Color c, float yawDeg = 0.0f, bool lit = true);
// En Kenney-modell. Modellen är centrerad i x/z och står på y = 0.
void drawModel(const ModelInfo& mi, Matrix world, Color tint = WHITE);

// Text med typsnitt. `size` i pixlar.
void text(const Font& f, const char* s, float x, float y, float size, Color c);
Vector2 measure(const Font& f, const char* s, float size);
void textCentered(const Font& f, const char* s, float cx, float y, float size, Color c);

} // namespace assets
