#include "ui.h"

#include <algorithm>

#include "app/assets.h"
#include "app/platform.h"
#include "app/sound.h"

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
    Color fill = primary ? accent : Color{92, 64, 42, 235};
    Color text = primary ? ink : paper;
    if (!enabled) { fill = {70, 56, 46, 180}; text = dim; }
    else if (hover) fill = primary ? Color{255, 200, 90, 255} : Color{122, 86, 56, 245};
    float lift = hover ? 2.0f : 0.0f;
    DrawRectangleRounded({r.x, r.y + 4, r.width, r.height}, 0.3f, 8, {0, 0, 0, 90});
    DrawRectangleRounded({r.x, r.y - lift, r.width, r.height}, 0.3f, 8, fill);
    float fs = r.height * 0.48f;
    Vector2 ts = assets::measure(assets::bold, label, fs);
    assets::text(assets::bold, label, r.x + (r.width - ts.x) / 2, r.y - lift + (r.height - ts.y) / 2, fs, text);
    if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && !clickTaken) {
        clickTaken = true;
        sound::play(sound::Click, 0.6f);
        return true;
    }
    return false;
}

// Rutorna ser ut som små träskyltar: en mörk ram, en bräda med svaga
// ådror, en ljus kant upptill och spikar i hörnen på stora rutor.
void panel(Rectangle r, Color fill, Color border) {
    float s = scale();
    float corner = 9.0f * s;
    auto round = [&](Rectangle q) { return std::min(1.0f, 2.0f * corner / std::max(1.0f, std::min(q.width, q.height))); };
    unsigned char a = fill.a;
    DrawRectangleRounded({r.x + 2 * s, r.y + 5 * s, r.width, r.height}, round(r), 8, {0, 0, 0, (unsigned char)(a * 0.4f)});
    DrawRectangleRounded(r, round(r), 8, {74, 50, 32, a});
    float in = std::max(2.0f, 3.0f * s);
    Rectangle b = {r.x + in, r.y + in, r.width - 2 * in, r.height - 2 * in};
    DrawRectangleRounded(b, round(b), 8, fill);
    // Ådror: några svaga linjer, alltid på samma ställen för samma ruta.
    unsigned h = (unsigned)(r.x * 7.0f + r.y * 13.0f + r.width * 3.0f);
    float gap = 17.0f * s;
    for (float y = b.y + gap * 0.7f; y < b.y + b.height - 6 * s; y += gap) {
        h = h * 1664525u + 1013904223u;
        float x0 = b.x + 8 * s + (float)(h >> 24) / 255.0f * b.width * 0.25f;
        float x1 = b.x + b.width - 8 * s - (float)((h >> 16) & 255) / 255.0f * b.width * 0.3f;
        if (x1 > x0) DrawLineEx({x0, y}, {x1, y}, std::max(1.0f, 1.2f * s), {0, 0, 0, (unsigned char)(a * 0.09f)});
    }
    DrawRectangleRounded({b.x + 4 * s, b.y + 1.5f * s, b.width - 8 * s, std::max(1.0f, 1.5f * s)}, 1.0f, 4, {255, 226, 180, (unsigned char)(a * 0.16f)});
    if (border.a > 0) DrawRectangleRoundedLinesEx(b, round(b), 8, std::max(1.5f, 2.0f * s), border);
    if (r.height > 50 * s && r.width > 120 * s) {
        float d = 8.5f * s;
        Vector2 nails[4] = {{r.x + d, r.y + d}, {r.x + r.width - d, r.y + d}, {r.x + d, r.y + r.height - d}, {r.x + r.width - d, r.y + r.height - d}};
        for (auto& n : nails) {
            DrawCircleV({n.x, n.y + 0.8f * s}, 2.6f * s, {20, 12, 6, (unsigned char)(a * 0.6f)});
            DrawCircleV(n, 2.2f * s, {176, 150, 116, a});
            DrawCircleV({n.x - 0.6f * s, n.y - 0.6f * s}, 0.9f * s, {236, 220, 190, a});
        }
    }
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
