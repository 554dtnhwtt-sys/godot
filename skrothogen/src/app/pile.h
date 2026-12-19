// Potatisberget som grafik.
//
// Varje potatis ska se ut att finnas. Berget är flera lass som flyter ihop, med en
// potatisyta (en textur med höjdkarta), och nära kameran ritas potatisarna
// som egna 3D-modeller: de som syns och två lager under dem. Ytan delas i ett
// rutnät med en potatis per ruta och lager. Varje potatis räknas fram ur sin
// ruta och sitt lager, så det enda som sparas är hur många lager som plockats
// bort i varje ruta. Potatisarna ligger på varandra: var och en vilar på dem
// under sig. Plockar man en potatis faller de som låg på den ner, och blir det
// för brant rullar potatisen ovanför ner i hålet. Långt bort, där en potatis
// bara är några pixlar, krymper de in i ytan och texturen tar över.
#pragma once
#include <cstdint>
#include <vector>

#include "app/gfx.h"
#include "raylib.h"

struct ModelInfo;

// En lös potatis som rullat ut runt foten, i enhetsmått.
struct LoosePotato {
    float x = 0, z = 0, yaw = 0, scale = 1, tint = 0.5f;
};

// En bit av rutnätet (ungefär 1 x 1 m) med sina potatisar som instanser.
struct PotatoChunk {
    gfx::Batch buf;           // ytans potatisar först, sedan lagret under och sist de djupare
    int top = 0, mid = 0, deep = 0; // antal i varje del
    bool dirty = true;        // ska byggas om (högen krympte eller någon plockade)
    bool empty = false;       // utanför högen
    Vector3 center{};         // mitt på ytan
    Vector3 normal{0, 1, 0};  // ytans riktning i snitt
    float radius = 1;         // för att gallra bort bitar som inte syns
};

// En potatis som faller eller rullar till en ny plats i berget. Den syns här
// tills den landat, och är gömd i sin bit så länge.
struct PotatoFx {
    int cell = 0;                 // rutan den landar i (j * rutor + i)
    int layer = 0;                // och lagret
    gfx::Inst from, to;           // var den syns i början och i slutet
    float t0 = 0, dur = 0.3f;     // start (bergets klocka) och längd
    float hop = 0;                // hur högt den lyfter på vägen
    int bounces = 0;              // studsar när den rullar
    bool fall = false;            // faller rakt ner (annars rullar den)
    bool done = false;            // har landat; tas bort när biten byggts om
};

// Ytan vid en ruta: höjden i mitten och lutningen.
struct CellSurf {
    float s0 = 0;
    Vector3 n{0, 1, 0};
    uint32_t ver = 0;             // högens storlek som värdena gäller för
};

struct PileLook {
    Mesh mesh{};
    bool loaded = false;
    std::vector<Vector3> unit;  // högen med radie 1 och höjd 1
    Texture2D tex{};            // potatisytan: färg och höjd (alfa)
    float uvScale = -1;         // skalan som texturkoordinaterna gäller för
    uint32_t seed = 0;
    // Potatisarna i rutnätet.
    std::vector<uint8_t> dig;   // bortplockade lager per ruta
    std::vector<uint32_t> topSeed; // den översta potatisens frö om den rullat dit (0: rutans egen)
    mutable std::vector<CellSurf> surf; // ytan per ruta, räknas när den behövs
    uint32_t surfVer = 1;
    // Potatisar som faller eller rullar just nu.
    std::vector<PotatoFx> fx;
    std::vector<int> fxAt;      // per ruta: vilken av dem som landar där (-1: ingen)
    gfx::Batch fxBuf;
    float clock = 0;
    uint32_t picks = 0;         // plockade potatisar, för slumpen i rasen
    std::vector<PotatoChunk> chunks;
    float sxz = 0, sy = 0;      // högens mått just nu (meter)
    std::vector<gfx::MatParams> tuberMats;
    // Lösa potatisar runt foten.
    std::vector<LoosePotato> loose;
    gfx::Batch looseBuf;
    float looseScale = -1;      // skalan som de lösa potatisarna gäller för
    int drawnPotatoes = 0;      // senaste bilden, för loggen
};

// Fabriksmodeller som bara är dekor i högen (måste finnas i DECOR_MODELS i Makefile).
extern const char* const PILE_FACTORY_DECOR[];
extern const int PILE_FACTORY_DECOR_COUNT;

void pileInit(PileLook& p, uint64_t seed);
void pileFree(PileLook& p);
// Högens yta i enhetsmått: höjden (0..1) vid (x, z) med radie 1.
float pileUnitHeight(float x, float z);
// `shell` är högens yttersta skal (0..1). R och H är högens fulla radie och höjd.
// Potatisarna nära kameran ritas för sig.
void pileDraw(PileLook& p, float shell, float R, float H, const Camera3D& cam);
// Skalan som högen ritas med just nu (samma som pileDraw använder).
float pileScale(float shell);
// Var en stråle träffar potatisytan (med det som plockats bort). Gäller för
// måtten från senaste pileDraw.
bool pileRaycast(const PileLook& p, Vector3 from, Vector3 dir, float maxDist, Vector3& hit);
// Plockar den översta potatisen vid en punkt på ytan, så att den under syns.
// De som låg på den faller ner, och potatisen ovanför kan rulla ner i hålet.
// `picked` får mitten på den potatis som togs. Ger false om ingen fanns.
bool pileDig(PileLook& p, Vector3 at, Vector3* picked = nullptr);
// Flyttar fram potatisarna som faller.
void pileUpdate(PileLook& p, float dt);
