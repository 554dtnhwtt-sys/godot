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

// Storleken på webbläsarfönstret (bara webben; 0 annars).
int webWidth();
int webHeight();

} // namespace plat
