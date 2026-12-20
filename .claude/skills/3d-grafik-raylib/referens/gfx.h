// Renderaren: ljus, solskuggor, himmel, mark och instanser.
//
// All 3D ritas i linjärt ljus och tonmappas i shadern, så att bilden får
// mjuka övergångar utan en extra renderingspass. Solen kastar skuggor via en
// skuggkarta som ritas först varje bild.
#pragma once
#include <vector>

#include "raylib.h"

namespace gfx {

// Ljuset och luften för en bild. Färgerna är linjära.
struct Frame {
    Vector3 sunDir{0.45f, 0.75f, 0.35f}; // riktning mot solen
    Vector3 sunColor{3.0f, 2.8f, 2.5f};
    Vector3 skyColor{0.45f, 0.6f, 0.85f};     // omgivningsljus uppifrån
    Vector3 groundColor{0.22f, 0.2f, 0.16f};  // omgivningsljus nerifrån
    Vector3 horizonColor{0.75f, 0.85f, 0.95f}; // himlen vid horisonten och dimman
    Vector3 zenithColor{0.25f, 0.45f, 0.85f};
    float fogDensity = 0.008f;
    float exposure = 1.0f;
    float saturation = 1.08f;
    float time = 0;
    float clean = 0;       // hur ren gården är, 0..1
    float lush = 0;        // hur frodig naturen utanför är, 0..1
    float pileRadius = 0;  // högens fot: inget gräs innanför
    float yardHalf = 12;
    float wind = 1;
    float cloudCover = 0.45f;
    float smog = 0;        // 0..1, gulbrun dis
};

// Hur ett material ritas.
// MAT_PILE: texturens alfa är en höjdkarta som ger ytan relief, och ytan
// sjunker undan nära kameran (potatisberget). MAT_TUBER: en potatis i berget
// (instans) som lutar efter ytan och krymper in i den på avstånd.
enum MatKind { MAT_PLAIN = 0, MAT_FOLIAGE = 1, MAT_GRASS = 2, MAT_PILE = 3, MAT_TUBER = 4 };
struct MatParams {
    int kind = MAT_PLAIN;
    float alphaCut = 0;   // > 0: pixlar med lägre alfa slängs (löv, gräs)
    float wind = 0;       // hur mycket vinden rör materialet
    float windHeight = 1; // höjden där vinden tar fullt (modellens höjd)
    bool twoSided = false;
    bool castShadow = true;
};

void init();
void shutdown();

// Sätts en gång per bild, innan något ritas.
void setFrame(const Frame& f, const Camera3D& cam);
const Frame& frame();

// Skuggkartan: allt som ritas mellan begin och end kastar skugga.
void beginShadowPass(Vector3 center);
void endShadowPass();
bool shadowPass();

// Himlen ritas först, i 2D, innan BeginMode3D.
void drawSky(const Camera3D& cam);

// Mark med egen shader. Kartan säger var det är jord (r), grus (g),
// potatisåker (b) och vete (a); den täcker size meter från (x0, z0).
void setGroundMap(Texture2D tex, float x0, float z0, float size);
void drawGround(const Mesh& mesh);
// Halva bredden på området som skuggkartan täcker.
float shadowHalf();

// En mesh med ljus och skuggor. I skuggpasset ritas den bara som djup.
void drawMesh(const Mesh& mesh, Texture2D tex, Color tint, Matrix world, const MatParams& mp);
void drawModel(const Model& model, const std::vector<MatParams>& mats, Matrix world, Color tint);

// Många kopior av samma modell, ritade i ett anrop per material.
struct Inst {
    float x = 0, y = 0, z = 0, yaw = 0;
    float scale = 1;
    float threshold = 0; // > 0: växer fram när gården är så ren
    float phase = 0;     // vindens fas
    float tint = 0.5f;   // färgvariation 0..1
};
struct Batch {
    const Model* model = nullptr;
    const std::vector<MatParams>* mats = nullptr;
    unsigned vbo = 0;
    int count = 0;
    int capacity = 0;
    bool castShadow = true;
};
void batchSet(Batch& b, const Model& model, const std::vector<MatParams>& mats, const std::vector<Inst>& inst);
void batchDraw(const Batch& b);
void batchFree(Batch& b);
// Instanser i en egen buffert som kan ritas med vilken modell som helst, och i
// delar. Bufferten kopplas in vid varje ritning, så en modell som ritas så här
// får inte samtidigt användas i en Batch med batchSet.
void instUpload(Batch& b, const std::vector<Inst>& inst);
void instDraw(const Batch& b, const Model& model, const std::vector<MatParams>& mats, int first, int count);

// Brus i en textur (fyra kanaler, upprepas var 256:e texel). Samma data kan
// läsas på processorn, så att gräset hamnar där marken blir grön.
Texture2D noiseTexture();
// En mjuk, molnig prick för rök och damm (vit, med alfa).
Texture2D softTexture();
float noise(int channel, float u, float v); // u, v i texturkoordinater
// Tröskeln där marken på gården blir grön (samma formel som i markshadern).
float greenThreshold(float x, float z, float yardHalf);

} // namespace gfx
