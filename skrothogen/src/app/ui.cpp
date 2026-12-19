#include "ui.h"

#include <algorithm>

#include "app/assets.h"
#include "app/platform.h"

namespace ui {

const Color ink = {34, 30, 26, 255};
const Color paper = {246, 238, 222, 255};
const Color accent = {240, 178, 60, 255};
const Color accentDark = {196, 128, 34, 255};
const Color good = {120, 200, 110, 255};
const Color bad = {235, 100, 85, 255};
const Color dim = {160, 152, 140, 255};
const Color shade = {0, 0, 0, 150};

static bool clickTaken = false;

// Skalan räknas i CSS-pixlar och multipliceras sedan med pixeltätheten, så att
// knappar och text blir lika stora men skarpare på en tät skärm.
float scale() {
    float r = plat::pixelRatio();
    return std::clamp(GetScreenHeight() / r / 900.0f, 0.7f, 1.6f) * r;
}

void beginFrame() { clickTaken = false; }

bool button(Rectangle r, const char* label, bool enabled, bool primary) {
    Vector2 m = GetMousePosition();
    bool hover = enabled && CheckCollisionPointRec(m, r);
    Color fill = primary ? accent : Color{62, 56, 50, 235};
    Color text = primary ? ink : paper;
    if (!enabled) { fill = {60, 58, 56, 180}; text = dim; }
    else if (hover) fill = primary ? Color{255, 200, 90, 255} : Color{86, 78, 70, 245};
    float lift = hover ? 2.0f : 0.0f;
    DrawRectangleRounded({r.x, r.y + 4, r.width, r.height}, 0.3f, 8, {0, 0, 0, 90});
    DrawRectangleRounded({r.x, r.y - lift, r.width, r.height}, 0.3f, 8, fill);
    float fs = r.height * 0.48f;
    Vector2 ts = assets::measure(assets::bold, label, fs);
    assets::text(assets::bold, label, r.x + (r.width - ts.x) / 2, r.y - lift + (r.height - ts.y) / 2, fs, text);
    if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && !clickTaken) {
        clickTaken = true;
        return true;
    }
    return false;
}

void panel(Rectangle r, Color fill, Color border) {
    DrawRectangleRounded({r.x, r.y + 5, r.width, r.height}, 0.06f, 8, {0, 0, 0, 70});
    DrawRectangleRounded(r, 0.06f, 8, fill);
    if (border.a > 0) DrawRectangleRoundedLinesEx(r, 0.06f, 8, 2.0f, border);
}

std::vector<std::string> wrap(const Font& f, const std::string& text, float size, float width) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flushWord = [&]() {
        if (word.empty()) return;
        std::string tryLine = line.empty() ? word : line + " " + word;
        if (!line.empty() && assets::measure(f, tryLine.c_str(), size).x > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = tryLine;
        }
        word.clear();
    };
    for (char ch : text) {
        if (ch == ' ') flushWord();
        else if (ch == '\n') { flushWord(); lines.push_back(line); line.clear(); }
        else word += ch;
    }
    flushWord();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

float paragraph(const Font& f, const std::string& text, float x, float y, float size, float width, Color c, float lineGap) {
    auto lines = wrap(f, text, size, width);
    float yy = y;
    for (auto& l : lines) {
        assets::text(f, l.c_str(), x, yy, size, c);
        yy += size * lineGap;
    }
    return yy - y;
}

void shadowText(const Font& f, const char* s, float x, float y, float size, Color c) {
    float o = std::max(1.0f, size * 0.06f);
    assets::text(f, s, x + o, y + o, size, {0, 0, 0, (unsigned char)(c.a * 0.6f)});
    assets::text(f, s, x, y, size, c);
}

void shadowTextCentered(const Font& f, const char* s, float cx, float y, float size, Color c) {
    Vector2 m = assets::measure(f, s, size);
    shadowText(f, s, cx - m.x / 2, y, size, c);
}

} // namespace ui
