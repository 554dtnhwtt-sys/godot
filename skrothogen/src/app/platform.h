// Det som skiljer mellan webben och skrivbordet: sparning och muslåsning.
#pragma once
#include <string>

namespace plat {

bool isWeb();
bool saveExists();
std::string loadSave();
void writeSave(const std::string& text);
void deleteSave();

// Om musen är låst till fönstret (förstapersonsvy).
bool pointerLocked();
void lockPointer();
void unlockPointer();

// Storleken på webbläsarfönstret i CSS-pixlar (bara webben; 0 annars).
int webWidth();
int webHeight();
// Hur många skärmpixlar en CSS-pixel är (2 på de flesta nya laptops och
// mobiler, högst 2 för att orka rita). 1 på datorn.
float pixelRatio();
// Webben: håll ritytan i skärmpixlar, så att bilden och texten blir skarpa i
// stället för att webbläsaren förstorar en bild i halv upplösning.
void syncCanvasSize();

} // namespace plat
