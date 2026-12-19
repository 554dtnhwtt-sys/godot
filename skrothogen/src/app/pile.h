// Skrothögen som grafik: en ojämn hög med en yta av packat skrot (en textur
// som ritas med kod), småbitar som sticker ut och följer högen när den krymper.
// Skrotet man kan plocka ritas för sig i world.cpp.
#pragma once
#include <cstdint>
#include <vector>

#include "raylib.h"

struct ModelInfo;

struct PileLook {
    Mesh mesh{};
    bool loaded = false;
    std::vector<Vector3> unit;  // högen med radie 1 och höjd 1
    Texture2D tex{};
    float uvScale = -1;         // skalan som texturkoordinaterna gäller för

    struct Decor {
        const ModelInfo* mi = nullptr;
        Vector3 unit{};          // platsen på enhetshögen
        float spin = 0, lean = 0, dirYaw = 0, scale = 1, sink = 0;
        bool flat = false;       // stående plåt som läggs ner längs sluttningen
        Color tint{255, 255, 255, 255};
    };
    std::vector<Decor> decor;
};

// Fabriksmodeller som bara är dekor i högen (måste finnas i DECOR_MODELS i Makefile).
extern const char* const PILE_FACTORY_DECOR[];
extern const int PILE_FACTORY_DECOR_COUNT;

void pileInit(PileLook& p, uint64_t seed);
void pileFree(PileLook& p);
// Högens yta i enhetsmått: höjden (0..1) vid (x, z) med radie 1.
float pileUnitHeight(float x, float z);
// `shell` är högens yttersta skal (0..1). R och H är högens fulla radie och höjd.
void pileDraw(PileLook& p, float shell, float R, float H);
// Skalan som högen ritas med just nu (samma som pileDraw använder).
float pileScale(float shell);
