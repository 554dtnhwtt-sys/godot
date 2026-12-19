// Miljön runt gården: terräng, skog, ängar, gräs som växer fram, staket, hus
// och rekvisita. Allt som finns i många exemplar ritas som instanser.
#pragma once
#include <string>
#include <vector>

#include "app/gfx.h"
#include "core/game.h"
#include "raylib.h"

struct ModelInfo;

struct SceneryPiece {
    const ModelInfo* mi = nullptr; // miljömodell, t.ex. "q-village/Wall_Plaster_Straight"
    Matrix world{};
    Color tint{255, 255, 255, 255};
};

struct SceneryBatch {
    std::string model;
    std::vector<gfx::Inst> all;  // alla instanser
    bool yard = false;           // på gården: göms under stationer och laddas upp när det växer
    bool far = false;            // långt bort: ingen skugga
    gfx::Batch gpu;
};

struct Scenery {
    Mesh terrain{};
    bool terrainLoaded = false;
    float half = 12;
    std::vector<SceneryBatch> batches;
    std::vector<SceneryPiece> pieces; // huset och rekvisitan
    unsigned stationHash = 0;
    float uploadedClean = -1;  // gården laddas om när grönskan ändrats så mycket
};

void sceneryInit(Scenery& s, const sk::Game& g);
void sceneryFree(Scenery& s);
// Gräs och blommor på gården: bara det som börjat växa laddas upp, och inget
// som står under en station. `clean` är grönskan som visas (0..1).
void sceneryUpdate(Scenery& s, const sk::Game& g, float clean);
// Ritas både i skuggpasset och i huvudpasset.
void sceneryDraw(const Scenery& s);

// Markens höjd. Gården och platsen för huset är plana (y = 0).
float terrainHeight(float x, float z, float half);
