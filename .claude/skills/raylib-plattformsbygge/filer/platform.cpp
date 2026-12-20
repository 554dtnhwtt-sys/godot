#include "platform.h"
// MALL från Potato Mountain. Nyckeln 'skrothogen_save' och filnamnet ska bytas mot ditt spels.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "raylib.h"

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>

EM_JS_DEPS(skrothogen, "$stringToUTF8,$lengthBytesUTF8,$UTF8ToString");

EM_JS(int, js_save_len, (), {
    try {
        var s = localStorage.getItem('skrothogen_save');
        return s ? lengthBytesUTF8(s) : -1;
    } catch (e) { return -1; }
});
EM_JS(void, js_save_read, (char* buf, int cap), {
    try {
        var s = localStorage.getItem('skrothogen_save') || "";
        stringToUTF8(s, buf, cap);
    } catch (e) {}
});
EM_JS(void, js_save_write, (const char* text), {
    try { localStorage.setItem('skrothogen_save', UTF8ToString(text)); } catch (e) {}
});
EM_JS(void, js_save_delete, (), {
    try { localStorage.removeItem('skrothogen_save'); } catch (e) {}
});
EM_JS(int, js_pointer_locked, (), { return document.pointerLockElement ? 1 : 0; });
EM_JS(int, js_width, (), { return window.innerWidth; });
EM_JS(int, js_height, (), { return window.innerHeight; });
EM_JS(double, js_dpr, (), { return window.devicePixelRatio || 1; });
#endif

namespace plat {

#if defined(PLATFORM_WEB)
bool isWeb() { return true; }
bool saveExists() { return js_save_len() > 0; }
std::string loadSave() {
    int n = js_save_len();
    if (n <= 0) return "";
    std::vector<char> buf((size_t)n + 1, 0);
    js_save_read(buf.data(), n + 1);
    return std::string(buf.data());
}
void writeSave(const std::string& text) { js_save_write(text.c_str()); }
void deleteSave() { js_save_delete(); }
bool pointerLocked() { return js_pointer_locked() != 0; }
int webWidth() { return js_width(); }
int webHeight() { return js_height(); }
float pixelRatio() { return (float)std::min(2.0, std::max(1.0, js_dpr())); }
void syncCanvasSize() {
    float r = pixelRatio();
    int w = (int)std::lround(js_width() * r), h = (int)std::lround(js_height() * r);
    if (w > 0 && h > 0 && (w != GetScreenWidth() || h != GetScreenHeight())) SetWindowSize(w, h);
}
#else
static const char* SAVE_FILE = "skrothogen_save.txt";
bool isWeb() { return false; }
float pixelRatio() { return 1.0f; }
void syncCanvasSize() {}
bool saveExists() {
    FILE* f = std::fopen(SAVE_FILE, "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
}
std::string loadSave() {
    FILE* f = std::fopen(SAVE_FILE, "rb");
    if (!f) return "";
    std::string s;
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
    std::fclose(f);
    return s;
}
void writeSave(const std::string& text) {
    // Skriv först till en tillfällig fil så att en krasch inte förstör sparningen.
    std::string tmp = std::string(SAVE_FILE) + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    std::remove(SAVE_FILE);
    std::rename(tmp.c_str(), SAVE_FILE);
}
void deleteSave() { std::remove(SAVE_FILE); }
bool pointerLocked() { return IsCursorHidden(); }
int webWidth() { return 0; }
int webHeight() { return 0; }
#endif

void lockPointer() { DisableCursor(); }
void unlockPointer() { EnableCursor(); }

} // namespace plat
