// Enkla 2D-kontroller för menyer och HUD.
#pragma once
#include <string>
#include <vector>

#include "raylib.h"

namespace ui {

// Färger.
extern const Color ink, paper, accent, accentDark, good, bad, dim, shade;

float scale();                         // efter fönstrets höjd
void beginFrame();                     // nollställer klick för bildrutan
bool button(Rectangle r, const char* label, bool enabled = true, bool primary = false);
void panel(Rectangle r, Color fill = {58, 40, 27, 220}, Color border = {0, 0, 0, 0});
// Radbryter text så att den ryms i `width` pixlar.
std::vector<std::string> wrap(const Font& f, const std::string& text, float size, float width);
// Ritar radbruten text och returnerar höjden.
float paragraph(const Font& f, const std::string& text, float x, float y, float size, float width, Color c, float lineGap = 1.15f);
// Text med skugga.
void shadowText(const Font& f, const char* s, float x, float y, float size, Color c);
void shadowTextCentered(const Font& f, const char* s, float cx, float y, float size, Color c);

} // namespace ui
