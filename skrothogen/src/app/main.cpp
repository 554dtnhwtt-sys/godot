// Potato Mountain: förstapersonsappen. Skärmarna är en tillståndsmaskin:
// Titel -> Spel <-> (Uppgraderingar | Paus | Hjälp) -> Vinst.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <deque>
#include <vector>

#include "app/assets.h"
#include "app/gfx.h"
#include "app/platform.h"
#include "app/sound.h"
#include "app/ui.h"
#include "app/world.h"
#include "core/bot.h"
#include "core/content.h"
#include "core/game.h"
#include "raylib.h"
#include "raymath.h"

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
EM_JS(int, js_hash_len, (), { return lengthBytesUTF8(window.location.hash || ""); });
EM_JS(void, js_hash, (char* buf, int cap), { stringToUTF8(window.location.hash || "", buf, cap); });
#endif

using namespace sk;

enum class Screen { Title, Help, Playing, Tree, Pause, Win };

struct Toast {
    std::string text;
    Color c{};
    float age = 0;
};

struct App {
    Screen screen = Screen::Title;
    Screen helpReturn = Screen::Title;
    Game g;
    World w;
    bool hasGame = false;   // en riktig omgång (inte bara bakgrunden på titelskärmen)
    bool saveExists = false;
    float confirmNew = 0;

    Camera3D cam{};
    float bobPhase = 0, bobAmount = 0;
    float titleAngle = 0.6f;

    bool wasLocked = false;
    int ignoreMouse = 0;
    // Om webbläsaren inte låter oss låsa musen: titta genom att dra med musen.
    bool noLock = false;
    float lockWait = 0;
    float dragDist = 0;

    Target target;
    bool targetInReach = false;

    bool build = false;
    int buildDef = -1;
    int moving = -1;
    int ghostRot = 0;
    Ghost ghost;
    bool beltTool = false;  // drar band i byggläget
    BeltGhost beltG;
    int beltHover = -1;     // bandet i siktet (X tar bort det)
    std::string buildWhy;

    std::vector<Toast> toasts;
    // Det senast klarade målet visas en stund innan nästa glider in.
    float goalFlash = 99;
    std::string goalDoneText;
    int goalDoneReward = 0;
    std::deque<std::pair<std::string, int>> goalQueue; // klarade mål som väntar på sin tur
    float saveTimer = 0;
    bool quit = false;

    // Skärmbildsläge för tester: --shot fil --scene namn --advance sekunder
    bool shotMode = false;
    std::string shotPath, shotScene = "play";
    double shotAdvance = 0;
    int shotFrames = 40, frame = 0;
    int shotDig = 0; // skärmbild: plocka så många potatisar runt siktet först
    int shotSeq = 0; // skärmbild: spara också var n:te bild före den sista (för en film)
    std::string shotFind;  // skärmbild: lägg en konstig potatis av den sorten framför spelaren
    int shotCap = 0, shotCarry = -1; // skärmbild: hur mycket man kan bära och bär
    bool shotCam = false;
    float shotCamV[4] = {0, 0, 0, 0};
    // Modellvisning: --model farm/barn --view yaw,pitch,avstånd (grader, gånger modellens storlek)
    std::string viewModel;
    float view[3] = {35, 18, 1.0f};
    int rowCount = 1;
    float rowStep = 0;     // --row N,steg: N kopier längs x
    std::string extra;     // --extra modell,x,z,vinkel: en modell till bredvid
    int winW = 1280, winH = 720;
    Mesh viewGround{};
};

static App app;

// ------------------------------------------------------------ hjälpfunktioner
// Mynt med mellanslag mellan tusentalen: "12 500".
static std::string coins(int64_t v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%lld", (long long)(v < 0 ? -v : v));
    std::string s = buf, out;
    int n = (int)s.size();
    for (int i = 0; i < n; i++) {
        out += s[i];
        if ((n - i - 1) % 3 == 0 && i < n - 1) out += ' ';
    }
    return (v < 0 ? "-" : "") + out;
}

static std::string clock(double t) {
    int s = (int)t;
    char buf[32];
    if (s >= 3600) std::snprintf(buf, sizeof buf, "%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
    else std::snprintf(buf, sizeof buf, "%d:%02d", s / 60, s % 60);
    return buf;
}

static void toast(const std::string& t, Color c = ui::paper) {
    app.toasts.push_back({t, c, 0});
    if (app.toasts.size() > 4) app.toasts.erase(app.toasts.begin());
}

static bool locked() { return app.shotMode || plat::pointerLocked(); }

// Ett klick: med låst mus när knappen trycks ned, annars när den släpps utan att man dragit.
static bool primaryClick() {
    if (!app.noLock) return IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    return IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && app.dragDist < 8;
}
static bool secondaryClick() {
    if (!app.noLock) return IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    return IsMouseButtonReleased(MOUSE_BUTTON_RIGHT) && app.dragDist < 8;
}

static void saveNow() {
    if (!app.hasGame || app.shotMode) return;
    plat::writeSave(saveGame(app.g));
    app.saveExists = true;
}

static void cancelBuild() {
    app.buildDef = -1;
    app.moving = -1;
    app.ghost.active = false;
    app.beltTool = false;
    app.beltG = BeltGhost{};
    app.beltHover = -1;
}

static void enterPlaying() {
    app.screen = Screen::Playing;
    if (!app.shotMode) plat::lockPointer();
    app.ignoreMouse = 4;
}

static void leavePlaying(Screen s) {
    app.screen = s;
    app.moving = -1;
    app.ghost.active = false;
    if (!app.shotMode) plat::unlockPointer();
}

static void lookAtPile() {
    float dx = -app.g.px, dz = -app.g.pz;
    if (dx * dx + dz * dz < 0.01f) return;
    app.g.yaw = std::atan2(dx, -dz);
    app.g.pitch = -0.18f;
}

static void startNewGame() {
    uint64_t seed = (uint64_t)std::time(nullptr) ^ ((uint64_t)GetRandomValue(1, 1 << 30) << 20);
    newGame(app.g, seed);
    lookAtPile();
    worldInit(app.w, app.g);
    app.hasGame = true;
    app.toasts.clear();
    app.goalQueue.clear();
    app.goalFlash = 99;
    cancelBuild();
    app.build = false;
    saveNow();
    enterPlaying();
}

static bool loadSaved(bool start) {
    std::string err;
    Game g;
    if (!loadGame(g, plat::loadSave(), &err)) {
        TraceLog(LOG_WARNING, "Sparningen gick inte att läsa: %s", err.c_str());
        return false;
    }
    app.g = g;
    worldInit(app.w, app.g);
    if (start) {
        app.hasGame = true;
        app.toasts.clear();
        app.goalQueue.clear();
        app.goalFlash = 99;
        cancelBuild();
        app.build = false;
        enterPlaying();
    }
    return true;
}

static Vector3 forward() {
    float cy = std::cos(app.g.pitch);
    return {std::sin(app.g.yaw) * cy, std::sin(app.g.pitch), -std::cos(app.g.yaw) * cy};
}

static void firstPersonCamera() {
    float bob = std::sin(app.bobPhase) * 0.035f * app.bobAmount;
    app.cam.position = {app.g.px, 1.62f + bob, app.g.pz};
    app.cam.target = Vector3Add(app.cam.position, forward());
    app.cam.up = {0, 1, 0};
    app.cam.fovy = 70.0f;
    app.cam.projection = CAMERA_PERSPECTIVE;
}

static void titleCamera(float dt) {
    app.titleAngle += dt * 0.07f;
    float r = 27.0f;
    app.cam.position = {std::cos(app.titleAngle) * r, 9.0f, std::sin(app.titleAngle) * r};
    // Titta lite till vänster om högen så att den hamnar till höger om menyn.
    Vector3 toPile = Vector3Normalize({-app.cam.position.x, 0, -app.cam.position.z});
    Vector3 right = Vector3CrossProduct(toPile, {0, 1, 0});
    app.cam.target = Vector3Add({0, 2.0f, 0}, Vector3Scale(right, -7.0f));
    app.cam.up = {0, 1, 0};
    app.cam.fovy = 55.0f;
    app.cam.projection = CAMERA_PERSPECTIVE;
}

// Tar hand om händelser från spellogiken: effekter, notiser och vinsten.
static void processEvents(Vector3 pickedFrom) {
    int coinsThisFrame = 0, madeThisFrame = 0;
    for (auto& e : app.g.events) {
        worldEvent(app.w, app.g, e, pickedFrom);
        // Ljud: banden säljer ofta, så mynten låter högst en gång per bild och svagare.
        switch (e.msg) {
        case Msg::Picked: sound::playPick(); break;
        case Msg::Deposited: case Msg::OnBelt: sound::play(sound::Drop, 0.6f, 0.9f + 0.2f * GetRandomValue(0, 100) / 100.0f); break;
        case Msg::Took: sound::play(sound::Drop, 0.5f, 1.25f); break;
        case Msg::Sold:
            if (coinsThisFrame++ == 0) sound::play(sound::Coin, e.belt >= 0 ? 0.25f : 0.7f, 0.96f + 0.08f * GetRandomValue(0, 100) / 100.0f);
            break;
        case Msg::Made: if (madeThisFrame++ == 0) sound::play(sound::Made, 0.35f, 0.95f + 0.1f * GetRandomValue(0, 100) / 100.0f); break;
        case Msg::Bought: case Msg::Built: case Msg::Moved: sound::play(sound::Buy, 0.7f); break;
        case Msg::Removed: sound::play(sound::Drop, 0.7f, 0.7f); break;
        case Msg::Fail: sound::play(sound::Fail, 0.5f); break;
        case Msg::Goal: sound::play(sound::Goal, 0.75f); break;
        case Msg::FindAppeared: sound::play(sound::Glitter, 0.6f); break;
        case Msg::FindTaken: sound::play(sound::Found, 0.8f); break;
        case Msg::Cleared: sound::play(sound::Goal, 1.0f, 0.75f); break;
        default: break;
        }
        switch (e.msg) {
        case Msg::Bought: toast(e.text, ui::good); break;
        case Msg::Built: if (e.station >= 0) toast(e.text, ui::good); break; // band får ingen notis
        case Msg::Removed: toast(e.text, ui::accent); break;
        case Msg::Fail: toast(e.text, ui::bad); break;
        case Msg::Goal: {
            if (app.goalFlash < 2.4f) app.goalQueue.push_back({e.text, e.a});
            else { app.goalFlash = 0; app.goalDoneText = e.text; app.goalDoneReward = e.a; }
            // Lite konfetti framför en, där man tittar.
            float fx = std::sin(app.g.yaw), fz = -std::cos(app.g.yaw);
            worldCelebrate(app.w, {app.g.px + fx * 2.5f, 0, app.g.pz + fz * 2.5f}, 70, 1.2f);
            saveNow();
            break;
        }
        case Msg::FindAppeared: toast(e.text, ui::accent); break;
        case Msg::FindGone: toast(e.text, ui::dim); break;
        case Msg::FindTaken: {
            const FindDef& d = content().finds[e.item];
            std::string t = d.name + "! " + (e.a > 0 ? "+" + coins(e.a) + " coins" : d.desc);
            uint32_t v = d.color;
            toast(t, {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), 255});
            saveNow();
            break;
        }
        case Msg::Cleared:
            worldCelebrate(app.w, {app.g.px, 0, app.g.pz});
            worldCelebrate(app.w, {0, 0, 0});
            saveNow();
            if (!app.shotMode) leavePlaying(Screen::Win);
            break;
        default: break;
        }
        if (e.msg == Msg::Bought || e.msg == Msg::Built || e.msg == Msg::Moved || e.msg == Msg::Removed) saveNow();
    }
    app.g.events.clear();
}

static const char* targetName(Target t) {
    if (t.kind == TargetKind::Pile) return "Potato Mountain";
    if (t.kind == TargetKind::Station) return content().stations[app.g.stations[t.index].def].name.c_str();
    if (t.kind == TargetKind::Belt) return "Conveyor Belt";
    if (t.kind == TargetKind::Find && app.g.find.def >= 0) return content().finds[app.g.find.def].name.c_str();
    return "";
}

static bool anyAffordable() {
    const Content& c = content();
    for (size_t u = 0; u < c.upgrades.size(); u++)
        if (canBuy(app.g, (int)u)) return true;
    return false;
}

// Bygglistan: det som syns i butiken (Content::shop), i den ordning sifferknapparna
// väljer dem. Nästa sak syns först när den före är köpt.
static std::vector<int> buildList() {
    std::vector<int> out;
    for (int k = 0; k < (int)content().shop.size(); k++)
        if (shopVisible(app.g, k)) out.push_back(k);
    return out;
}
static bool shopIsBelt(int k) { return content().shop[k].station < 0; }
static std::string shopName(int k) {
    int st = content().shop[k].station;
    return st < 0 ? std::string("Conveyor Belt") : content().stations[st].name;
}

// Där siktet träffar marken, högst BUILD_RANGE bort.
static Vector3 buildAim(Ray ray) {
    const Game& g = app.g;
    Vector3 hit;
    Vector3 flat = Vector3Normalize({ray.direction.x, 0, ray.direction.z});
    if (!groundPoint(ray, BUILD_RANGE + 4, hit)) hit = {g.px + flat.x * 4, 0, g.pz + flat.z * 4};
    float dx = hit.x - g.px, dz = hit.z - g.pz, d = std::sqrt(dx * dx + dz * dz);
    if (d > BUILD_RANGE) { hit.x = g.px + dx / d * BUILD_RANGE; hit.z = g.pz + dz / d * BUILD_RANGE; }
    return hit;
}

// Bandverktyget: första klicket väljer var linjen börjar. Sedan köper varje klick
// en bit (upp till 2 m) mot siktet, och nästa bit börjar där den förra slutade,
// tills en bit når en maskin, ståndet eller ett annat band.
static void updateBeltTool(Ray ray) {
    Game& g = app.g;
    BeltGhost& bg = app.beltG;
    bool click = app.ignoreMouse <= 0 && primaryClick();
    Vector3 aim = buildAim(ray);
    float px = aim.x, pz = aim.z;
    bg.active = true;
    if (!bg.started) {
        snapBeltEnd(g, false, g.px, g.pz, px, pz);
        bg.ax = bg.bx = px;
        bg.az = bg.bz = pz;
        bg.ok = true;
        app.buildWhy.clear();
        if (click) bg.started = true;
        return;
    }
    beltPieceEnd(g, bg.ax, bg.az, px, pz, bg.bx, bg.bz);
    std::string why;
    bg.ok = canPlaceBelt(g, bg.ax, bg.az, bg.bx, bg.bz, &why);
    app.buildWhy = bg.ok ? "" : why;
    if (!click) return;
    if (!bg.ok) { toast(why, ui::bad); return; }
    if (buildBelt(g, bg.ax, bg.az, bg.bx, bg.bz)) {
        const Belt& nb = g.belts.back();
        if (nb.to >= 0 || nb.next >= 0) bg.started = false;
        else { bg.ax = bg.bx; bg.az = bg.bz; }
    }
}

// ------------------------------------------------------------ spelet
static void updateBuild(Ray ray) {
    const Content& c = content();
    Game& g = app.g;
    bool mouseOK = app.ignoreMouse <= 0;

    std::vector<int> list = buildList();
    for (int k = 0; k < (int)list.size() && k < 9; k++) {
        if (!IsKeyPressed(KEY_ONE + k)) continue;
        int sh = list[k];
        std::string why;
        if (shopIsBelt(sh)) {
            if (g.money < beltCost(g)) {
                toast("Not enough coins for a belt piece.", ui::bad);
            } else {
                cancelBuild();
                app.beltTool = true;
            }
            continue;
        }
        int d = c.shop[sh].station;
        if (!canAffordBuild(g, d, &why)) {
            toast(why, ui::bad);
        } else {
            cancelBuild();
            app.buildDef = d;
        }
    }
    if (IsKeyPressed(KEY_R)) app.ghostRot = (app.ghostRot + 1) % 4;

    // Bandet i siktet kan tas bort med X.
    {
        Vector3 aim = buildAim(ray);
        app.beltHover = (app.buildDef < 0 && app.moving < 0) ? beltAt(g, aim.x, aim.z, 0.45f) : -1;
        if (app.beltTool && app.beltG.started) app.beltHover = -1;
        if (IsKeyPressed(KEY_X) && app.beltHover >= 0) {
            removeBelt(g, app.beltHover);
            app.beltHover = -1;
        }
    }
    if (app.beltTool) { updateBeltTool(ray); return; }

    bool startMove = IsKeyPressed(KEY_F) || (mouseOK && primaryClick() && app.buildDef < 0 && app.moving < 0);
    if (startMove && app.moving < 0) {
        Target t = pickTarget(g, ray, 7.0f);
        if (t.kind == TargetKind::Station) {
            std::string why;
            if (canMove(g, t.index, &why)) {
                app.moving = t.index;
                app.buildDef = -1;
                app.ghostRot = g.stations[t.index].rot;
            } else {
                toast(why, ui::bad);
            }
        }
        return;
    }

    int def = app.moving >= 0 ? g.stations[app.moving].def : app.buildDef;
    app.ghost.active = def >= 0;
    if (def < 0) return;

    Vector3 hit = buildAim(ray);
    app.ghost.def = def;
    app.ghost.x = std::round(hit.x * 4) / 4;
    app.ghost.z = std::round(hit.z * 4) / 4;
    app.ghost.rot = app.ghostRot;
    std::string why;
    app.ghost.ok = canPlace(g, def, app.ghost.x, app.ghost.z, app.ghost.rot, app.moving, &why);
    if (app.ghost.ok && app.moving < 0) app.ghost.ok = canAffordBuild(g, def, &why);
    app.buildWhy = app.ghost.ok ? "" : why;

    if (mouseOK && primaryClick()) {
        if (!app.ghost.ok) {
            toast(app.buildWhy.empty() ? "Can't place it there." : app.buildWhy, ui::bad);
        } else if (app.moving >= 0) {
            if (moveStation(g, app.moving, app.ghost.x, app.ghost.z, app.ghost.rot)) app.moving = -1;
        } else if (buildStation(g, def, app.ghost.x, app.ghost.z, app.ghost.rot)) {
            app.buildDef = -1;
        }
    }
}

static void updatePlaying(float dt) {
    Game& g = app.g;
    bool isLocked = locked();

    // På webben släpper webbläsaren musen när man trycker Esc: visa pausmenyn.
    if (app.wasLocked && !isLocked && !app.noLock) {
        app.wasLocked = false;
        leavePlaying(Screen::Pause);
        return;
    }
    if (isLocked && !app.wasLocked) app.ignoreMouse = std::max(app.ignoreMouse, 3);
    app.wasLocked = isLocked;

    if (IsKeyPressed(KEY_TAB)) { sound::play(sound::Click, 0.6f); leavePlaying(Screen::Tree); return; }
    if (IsKeyPressed(KEY_M)) {
        sound::setMuted(!sound::muted());
        toast(sound::muted() ? "Sound off (M)" : "Sound on (M)", ui::dim);
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (app.build) { app.build = false; cancelBuild(); }
        else { leavePlaying(Screen::Pause); return; }
    }

    if (isLocked && app.noLock) app.noLock = false; // låsningen fungerade till slut
    if (!isLocked && !app.noLock) {
        // Väntar på klick för att låsa musen (webben).
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { plat::lockPointer(); app.ignoreMouse = 6; app.lockWait = 1.5f; }
        if (app.lockWait > 0) {
            app.lockWait -= dt;
            if (app.lockWait <= 0) {
                app.noLock = true;
                toast("The mouse couldn't be locked here. Drag the mouse to look around.", ui::accent);
            }
        }
        return;
    }

    if (app.ignoreMouse > 0) {
        app.ignoreMouse--;
        GetMouseDelta();
    } else if (!app.noLock) {
        Vector2 md = GetMouseDelta();
        // Vissa webbläsare ger ibland ett jättehopp när musen låses: hoppa över det.
        if (std::fabs(md.x) > 250 || std::fabs(md.y) > 250) md = {0, 0};
        const float sens = 0.0024f;
        g.yaw += md.x * sens;
        g.pitch = Clamp(g.pitch - md.y * sens, -1.45f, 1.45f);
    } else {
        // Reservläget: dra med musen, eller använd piltangenterna.
        Vector2 md = GetMouseDelta();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) app.dragDist = 0;
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            app.dragDist += std::fabs(md.x) + std::fabs(md.y);
            if (app.dragDist >= 8) {
                g.yaw += md.x * 0.005f / plat::pixelRatio();
                g.pitch = Clamp(g.pitch - md.y * 0.005f / plat::pixelRatio(), -1.45f, 1.45f);
            }
        }
    }
    if (app.noLock) {
        if (IsKeyDown(KEY_LEFT)) g.yaw -= 2.0f * dt;
        if (IsKeyDown(KEY_RIGHT)) g.yaw += 2.0f * dt;
        if (IsKeyDown(KEY_UP)) g.pitch = std::min(1.45f, g.pitch + 1.5f * dt);
        if (IsKeyDown(KEY_DOWN)) g.pitch = std::max(-1.45f, g.pitch - 1.5f * dt);
    }

    Vector3 fw = {std::sin(g.yaw), 0, -std::cos(g.yaw)};
    Vector3 rt = {std::cos(g.yaw), 0, std::sin(g.yaw)};
    Vector3 mv = {0, 0, 0};
    bool arrowsMove = !app.noLock;
    if (IsKeyDown(KEY_W) || (arrowsMove && IsKeyDown(KEY_UP))) mv = Vector3Add(mv, fw);
    if (IsKeyDown(KEY_S) || (arrowsMove && IsKeyDown(KEY_DOWN))) mv = Vector3Subtract(mv, fw);
    if (IsKeyDown(KEY_D) || (arrowsMove && IsKeyDown(KEY_RIGHT))) mv = Vector3Add(mv, rt);
    if (IsKeyDown(KEY_A) || (arrowsMove && IsKeyDown(KEY_LEFT))) mv = Vector3Subtract(mv, rt);
    float len = Vector3Length(mv);
    if (len > 0.01f) {
        mv = Vector3Scale(mv, walkSpeed(g) * dt / len);
        movePlayer(g, mv.x, mv.z);
        {
            // Ett fotsteg varje gång gungningen vänder nedåt (två per varv).
            float before = app.bobPhase;
            app.bobPhase += dt * walkSpeed(g) * 2.4f;
            if (std::floor(before / PI) != std::floor(app.bobPhase / PI))
                sound::play(sound::Step, 0.32f, 0.85f + 0.3f * GetRandomValue(0, 100) / 100.0f);
        }
        app.bobAmount = std::min(1.0f, app.bobAmount + dt * 5);
    } else {
        app.bobAmount = std::max(0.0f, app.bobAmount - dt * 4);
    }

    firstPersonCamera();
    Ray ray = {app.cam.position, forward()};

    if (IsKeyPressed(KEY_B)) {
        app.build = !app.build;
        cancelBuild();
        if (app.build) toast("Build mode: number keys pick a machine or a belt, F moves a machine.", ui::accent);
    }

    bool mouseOK = app.ignoreMouse <= 0;
    if (app.build) {
        if (secondaryClick()) {
            if (app.beltTool && app.beltG.started) app.beltG.started = false;
            else if (app.buildDef >= 0 || app.moving >= 0 || app.beltTool) cancelBuild();
            else app.build = false;
        }
        if (app.build) updateBuild(ray);
    }

    app.target = pickTarget(g, ray, 5.0f, app.moving);
    if (!app.build && worldFindHit(app.w, g, ray, 6.0f)) app.target = {TargetKind::Find, -1};
    app.targetInReach = app.target.kind != TargetKind::None && inReach(g, app.target);

    bool clickUse = !app.build && mouseOK && primaryClick();
    bool use = IsKeyPressed(KEY_E) || clickUse;
    bool hold = IsKeyDown(KEY_E) || (!app.build && !app.noLock && mouseOK && IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    // Om man inte träffar berget med siktet flyger potatisen från bergets sida mot en.
    Vector3 pickedFrom = {0, 1, 0};
    {
        const PlaceDef& p = placeOf(g);
        float shell = pileShell(g), dl = std::sqrt(g.px * g.px + g.pz * g.pz);
        if (dl > 0.01f) pickedFrom = {g.px / dl * p.pileRadius * shell * 0.7f, p.pileHeight * shell * 0.3f, g.pz / dl * p.pileRadius * shell * 0.7f};
    }
    if (app.target.kind != TargetKind::None) {
        bool atStation = app.target.kind == TargetKind::Station;
        if (use && !app.targetInReach) toast("Move closer.", ui::dim);
        else if (app.targetInReach) {
            int64_t before = g.pileLeft;
            // Ett tryck gör det som står i siktet. Håller man inne fortsätter man
            // plocka vid berget, eller jobba vid en maskin man vevar för hand.
            if (use || (hold && !atStation)) interact(g, app.target);
            else if (hold && canWork(g, app.target.index)) work(g, app.target.index);
            // Den potatis man siktade på försvinner ur berget, och den under syns.
            Vector3 hit;
            if (g.pileLeft < before && worldDigPile(app.w, ray, 6.0f, hit)) pickedFrom = hit;
        }
    }

    update(g, dt);
    processEvents(pickedFrom);
}

// Skärmbild: plockar en potatis var femte bild på slumpade ställen runt
// siktet, ungefär lika fort som när man håller inne E, så att lagren under
// syns och potatisarna ovanför rasar.
static void shotDig() {
    Ray ray{app.cam.position, Vector3Normalize(Vector3Subtract(app.cam.target, app.cam.position))};
    Vector3 hit;
    if (!pileRaycast(app.w.pile, ray.position, ray.direction, 12.0f, hit)) return;
    float a = GetRandomValue(0, 10000) / 10000.0f * 2 * PI, r = std::sqrt(GetRandomValue(0, 10000) / 10000.0f) * 0.3f;
    pileDig(app.w.pile, {hit.x + std::cos(a) * r, hit.y, hit.z + std::sin(a) * r});
}

// ------------------------------------------------------------ HUD
static float keycap(float x, float y, const char* key, float s) {
    float fs = 20 * s;
    Vector2 m = assets::measure(assets::bold, key, fs);
    float w = std::max(m.x + 14 * s, 28 * s);
    DrawRectangleRounded({x, y, w, 28 * s}, 0.3f, 6, {240, 232, 216, 230});
    DrawRectangleRounded({x, y + 24 * s, w, 4 * s}, 0.3f, 6, {160, 150, 130, 230});
    assets::text(assets::bold, key, x + (w - m.x) / 2, y + 3 * s, fs, ui::ink);
    return w;
}

static float hint(float x, float y, const char* key, const char* what, float s) {
    float w = keycap(x, y, key, s);
    ui::shadowText(assets::body, what, x + w + 6 * s, y + 1 * s, 22 * s, ui::paper);
    return w + 12 * s + assets::measure(assets::body, what, 22 * s).x + 16 * s;
}

static std::string currentTip() {
    const Game& g = app.g;
    const Content& c = content();
    if (g.stats.picked == 0) return "Walk up to the potato mountain and press E (or click) to pick.";
    if (g.stats.sold == 0 && !g.carried.empty()) return "Carry the potato to the Farm Stand and press E to sell it.";
    bool ownsAny = false;
    for (auto o : g.owned) ownsAny |= o != 0;
    if (!ownsAny && anyAffordable()) return "You can afford an upgrade! Press Tab.";
    // Nästa sak i butiken som man har råd med men aldrig köpt.
    if (!app.build)
        for (int k = 0; k < (int)c.shop.size(); k++)
            if (shopVisible(g, k) && !shopOwned(g, k) && g.money >= shopCost(g, k))
                return "You can afford a " + shopName(k) + "! Press B to build it.";
    // Det första bandet: man lägger på det själv tills skopan gör det.
    if (!g.belts.empty() && g.stats.onBelt == 0 && g.stats.scooped == 0 && !app.build)
        return "Carry potatoes to the belt and press E to put them on it.";
    for (size_t i = 0; i < g.stations.size(); i++) {
        const Station& s = g.stations[i];
        const StationDef& d = c.stations[s.def];
        if (d.kind != StationKind::Machine || g.stats.made >= 3) continue;
        if (carriedCount(g, d.inputIdx) > 0 && s.in == 0 && s.jobs.empty()) return "Put the " + c.items[d.inputIdx].plural + " in the " + d.name + " (E).";
        if (d.manual && (s.in > 0 || !s.jobs.empty())) return "Hold E at the " + d.name + " to " + d.verb + " them.";
        if (s.out > 0) return "Take the " + c.items[d.outputIdx].plural + " (E) and sell them at the stand.";
    }
    return "";
}

static Color itemColor(int item) {
    uint32_t h = content().items[item].color;
    return {(unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), 255};
}

// En liten ritad bild av saken i en ruta.
static void drawItemIcon(int item, float x, float y, float size) {
    Color col = itemColor(item);
    float cx = x + size / 2, cy = y + size / 2;
    if (content().items[item].id == "fries") {
        // En röd strut med gula stavar.
        for (int k = 0; k < 5; k++)
            DrawRectangleRec({cx - size * 0.22f + k * size * 0.1f, cy - size * 0.34f + (k % 2) * size * 0.06f, size * 0.07f, size * 0.36f}, {244, 200, 80, 255});
        DrawRectangleRec({cx - size * 0.26f, cy - size * 0.04f, size * 0.52f, size * 0.36f}, {200, 40, 36, 255});
        DrawRectangleRec({cx - size * 0.26f, cy - size * 0.04f, size * 0.52f, size * 0.06f}, {230, 70, 60, 255});
        return;
    }
    DrawEllipse((int)cx, (int)(cy + size * 0.04f), size * 0.36f, size * 0.27f, ColorBrightness(col, -0.4f));
    DrawEllipse((int)cx, (int)cy, size * 0.33f, size * 0.24f, col);
    DrawEllipse((int)(cx - size * 0.1f), (int)(cy - size * 0.08f), size * 0.1f, size * 0.05f, ColorBrightness(col, 0.35f));
}

// Vad man bär: en kompakt träpanel med ikonen för det man håller, texten
// "Carrying n/cap" och en tunn stapel. Behållaren i handen (hink, säck,
// skottkärra) visar redan själva potatisarna, så rutorna behövs inte.
static void drawCarry(float cx, float y, float s) {
    const Game& g = app.g;
    int n = (int)g.carried.size();
    char buf[48];
    std::snprintf(buf, sizeof buf, "Carrying %d/%d", n, g.capacity);
    float fs = 20 * s;
    Vector2 ts = assets::measure(assets::bold, buf, fs);
    float icon = 34 * s, pad = 12 * s;
    float pw = pad + icon + 8 * s + std::max(ts.x, 120 * s) + pad, ph = 50 * s;
    Rectangle r = {cx - pw / 2, y - 4 * s, pw, ph};
    bool full = n >= g.capacity;
    ui::panel(r, {58, 40, 27, 205}, full ? ui::accent : Color{150, 112, 72, 200});
    float ix = r.x + pad, iy = r.y + (ph - icon) / 2;
    if (n > 0) drawItemIcon(g.carried.back(), ix, iy, icon);
    else DrawCircleLinesV({ix + icon / 2, iy + icon / 2}, icon * 0.32f, {255, 255, 255, 70});
    float tx = ix + icon + 8 * s;
    ui::shadowText(assets::bold, buf, tx, r.y + 7 * s, fs, full ? ui::accent : ui::paper);
    Rectangle bar = {tx, r.y + ph - 15 * s, r.x + pw - pad - tx, 6 * s};
    DrawRectangleRounded(bar, 1.0f, 6, {20, 14, 10, 170});
    float f = g.capacity > 0 ? std::min(1.0f, n / (float)g.capacity) : 0.0f;
    if (f > 0) DrawRectangleRounded({bar.x, bar.y, std::max(bar.height, bar.width * f), bar.height}, 1.0f, 6,
                                     full ? ui::accent : Color{232, 196, 110, 255});
}

// Målet i övre högra hörnet. När ett mål klaras blir rutan grön en stund
// ("Goal complete! +25"), och sedan glider nästa mål in från höger.
static void drawGoal(int sw, float s) {
    const Game& g = app.g;
    const Content& c = content();
    const float pw = 360 * s, ph = 70 * s, y = 16 * s;
    const float showDone = 2.4f, slide = 0.35f;
    bool done = app.goalFlash < showDone;
    if (!done && allGoalsDone(g)) return;
    float t = done ? 0.0f : Clamp((app.goalFlash - showDone) / slide, 0.0f, 1.0f);
    if (app.goalFlash > 90) t = 1.0f;
    float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    float x = sw - 16 * s - pw + (done ? 0.0f : (1.0f - ease) * (pw + 30 * s));
    // Ett litet hopp när målet klaras.
    float pop = done ? 1.0f + 0.08f * std::sin(Clamp(app.goalFlash / 0.25f, 0.0f, 1.0f) * PI) : 1.0f;
    Rectangle r = {x - (pop - 1) * pw / 2, y - (pop - 1) * ph / 2, pw * pop, ph * pop};
    Color fill = done ? Color{46, 92, 52, 225} : Color{58, 40, 27, 200};
    ui::panel(r, fill, done ? ui::good : Color{150, 112, 72, 255});
    float lx = r.x + 14 * s, ly = r.y + 8 * s;
    if (done) {
        assets::text(assets::bold, "GOAL COMPLETE!", lx, ly, 18 * s, {190, 240, 170, 255});
        std::string rew = "+" + coins(app.goalDoneReward);
        Vector2 m = assets::measure(assets::bold, rew.c_str(), 30 * s);
        float cxr = r.x + r.width - 14 * s - m.x;
        DrawCircle((int)(cxr - 16 * s), (int)(ly + 15 * s), 11 * s, ui::accentDark);
        DrawCircle((int)(cxr - 16 * s), (int)(ly + 15 * s), 8.5f * s, ui::accent);
        assets::text(assets::bold, rew.c_str(), cxr, ly, 30 * s, ui::paper);
        std::string txt = app.goalDoneText;
        while (txt.size() > 4 && assets::measure(assets::body, txt.c_str(), 21 * s).x > pw - 28 * s) txt.pop_back();
        assets::text(assets::body, txt.c_str(), lx, ly + 30 * s, 21 * s, ui::paper);
        return;
    }
    const GoalDef& d = c.goals[g.goal];
    char head[48];
    std::snprintf(head, sizeof head, "GOAL %d OF %d", g.goal + 1, (int)c.goals.size());
    assets::text(assets::bold, head, lx, ly, 16 * s, ui::accent);
    std::string rew = "+" + coins(d.reward);
    Vector2 m = assets::measure(assets::bold, rew.c_str(), 18 * s);
    float cxr = r.x + r.width - 14 * s - m.x;
    DrawCircle((int)(cxr - 11 * s), (int)(ly + 9 * s), 7 * s, ui::accentDark);
    DrawCircle((int)(cxr - 11 * s), (int)(ly + 9 * s), 5.5f * s, ui::accent);
    assets::text(assets::bold, rew.c_str(), cxr, ly, 18 * s, ui::paper);
    assets::text(assets::bold, d.text.c_str(), lx, ly + 20 * s, 22 * s, ui::paper);
    // Köpmål visar mynten mot priset; räknemål hur långt man har kommit.
    int64_t price = -1;
    if (d.kind == GoalKind::Own && d.refIdx >= 0) price = c.upgrades[d.refIdx].cost;
    if (d.kind == GoalKind::Build && d.refIdx >= 0) price = shopCost(g, d.refIdx);
    if (price > 0) {
        bool ready = g.money >= price;
        float f = ready ? 1.0f : (float)g.money / (float)price;
        Rectangle bar = {lx, ly + 47 * s, pw - 150 * s, 8 * s};
        DrawRectangleRounded(bar, 0.5f, 6, {30, 20, 13, 200});
        if (f > 0) DrawRectangleRounded({bar.x + 1, bar.y + 1, (bar.width - 2) * f, bar.height - 2}, 0.5f, 6, ready ? ui::good : ui::accent);
        std::string n = ready ? std::string(d.kind == GoalKind::Own ? "Press Tab!" : "Press B!") : coins(g.money) + " / " + coins(price);
        assets::text(assets::body, n.c_str(), bar.x + bar.width + 10 * s, ly + 41 * s, 18 * s, ready ? ui::good : ui::dim);
    } else if (d.target > 1) {
        int64_t have = goalProgress(g, g.goal);
        float f = (float)have / (float)d.target;
        Rectangle bar = {lx, ly + 47 * s, pw - 150 * s, 8 * s};
        DrawRectangleRounded(bar, 0.5f, 6, {30, 20, 13, 200});
        if (f > 0) DrawRectangleRounded({bar.x + 1, bar.y + 1, (bar.width - 2) * f, bar.height - 2}, 0.5f, 6, ui::good);
        std::string n = coins(have) + " / " + coins(d.target);
        assets::text(assets::body, n.c_str(), bar.x + bar.width + 10 * s, ly + 41 * s, 18 * s, ui::dim);
    }
}

static void drawHUD() {
    const Game& g = app.g;
    const Content& c = content();
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float s = ui::scale();

    // Mynten.
    std::string money = coins(g.money);
    float mw = std::max(210 * s, 84 * s + assets::measure(assets::bold, money.c_str(), 36 * s).x);
    ui::panel({16 * s, 16 * s, mw, 58 * s}, {58, 40, 27, 200});
    DrawCircle((int)(44 * s), (int)(45 * s), 15 * s, ui::accentDark);
    DrawCircle((int)(44 * s), (int)(45 * s), 12 * s, ui::accent);
    DrawRing({44 * s, 45 * s}, 7 * s, 8.5f * s, 0, 360, 24, ui::accentDark);
    assets::text(assets::bold, money.c_str(), 68 * s, 26 * s, 36 * s, ui::paper);

    // Effekter från konstiga potatisar som verkar just nu, med tid kvar.
    {
        struct Fx { const char* id; float t; };
        Fx fx[] = {{"twin", g.twinTime}, {"lucky", g.luckyTime}, {"rocket", g.rocketTime}};
        float ey = 84 * s;
        for (auto& f : fx) {
            int def = c.findIndex(f.id);
            if (def < 0 || f.t <= 0) continue;
            const FindDef& d = c.finds[def];
            uint32_t v = d.color;
            Color col = {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), 255};
            const char* what = d.fx == FindFx::Twin ? "Machines x2" : d.fx == FindFx::Lucky ? "Lucky!" : "Fast feet";
            std::string line = std::string(what) + "  " + clock(f.t + 0.99);
            Vector2 m = assets::measure(assets::bold, line.c_str(), 20 * s);
            float pw = m.x + 46 * s;
            bool blink = f.t < 5 && std::fmod(f.t, 0.5f) < 0.25f;
            ui::panel({16 * s, ey, pw, 32 * s}, {58, 40, 27, (unsigned char)(blink ? 120 : 200)});
            DrawCircle((int)(34 * s), (int)(ey + 16 * s), 7 * s, col);
            assets::text(assets::bold, line.c_str(), 48 * s, ey + 5 * s, 20 * s, ui::paper);
            ey += 38 * s;
        }
    }

    // Högen.
    float bw = std::min(520 * s, sw * 0.42f);
    float bx = (sw - bw) / 2, by = 18 * s;
    char buf[160];
    std::snprintf(buf, sizeof buf, "%s: %s potatoes left", placeOf(g).name.c_str(), coins(pileLeft(g)).c_str());
    ui::panel({bx - 14 * s, by - 8 * s, bw + 28 * s, 64 * s}, {58, 40, 27, 190});
    ui::shadowTextCentered(assets::bold, buf, sw / 2.0f, by, 24 * s, ui::paper);
    Rectangle bar = {bx, by + 30 * s, bw, 14 * s};
    DrawRectangleRounded(bar, 0.5f, 6, {44, 30, 20, 170});
    float f = cleanFraction(g);
    if (f > 0) DrawRectangleRounded({bar.x + 2, bar.y + 2, (bar.width - 4) * f, bar.height - 4}, 0.5f, 6, ui::good);

    drawGoal(sw, s);

    // Notiser.
    float ty = by + 56 * s;
    for (auto& t : app.toasts) {
        float a = 1.0f - Clamp((t.age - 2.2f) / 0.6f, 0.0f, 1.0f);
        Color col = t.c;
        col.a = (unsigned char)(255 * a);
        Vector2 m = assets::measure(assets::bold, t.text.c_str(), 24 * s);
        DrawRectangleRounded({sw / 2.0f - m.x / 2 - 12 * s, ty - 2 * s, m.x + 24 * s, 30 * s}, 0.4f, 6, {44, 30, 20, (unsigned char)(170 * a)});
        assets::text(assets::bold, t.text.c_str(), sw / 2.0f - m.x / 2, ty, 24 * s, col);
        ty += 36 * s;
    }

    // Sikte och vad man tittar på.
    float cx = sw / 2.0f, cy = sh / 2.0f;
    bool placing = app.build && (app.ghost.active || app.beltTool);
    if (!placing) {
        bool on = app.target.kind != TargetKind::None && app.targetInReach;
        DrawCircle((int)cx, (int)cy, on ? 4.5f * s : 3 * s, {0, 0, 0, 120});
        DrawCircle((int)cx, (int)cy, on ? 3.0f * s : 2 * s, on ? ui::accent : Color{255, 255, 255, 220});
        if (on) DrawRing({cx, cy}, 9 * s, 11 * s, 0, 360, 24, {255, 210, 90, 200});
    }
    if (app.target.kind != TargetKind::None && !placing) {
        std::string p = app.targetInReach ? prompt(g, app.target) : std::string(targetName(app.target)) + "  (move closer)";
        Vector2 m = assets::measure(assets::bold, p.c_str(), 26 * s);
        DrawRectangleRounded({cx - m.x / 2 - 12 * s, cy + 26 * s, m.x + 24 * s, 34 * s}, 0.4f, 6, {44, 30, 20, 170});
        assets::text(assets::bold, p.c_str(), cx - m.x / 2, cy + 30 * s, 26 * s, app.targetInReach ? ui::paper : ui::dim);
    }

    // Det man bär.
    drawCarry(sw / 2.0f, sh - 66 * s, s);

    // Tips för nya spelare.
    std::string tip = currentTip();
    if (!tip.empty() && !app.build) {
        float pulse = 0.85f + 0.15f * std::sin((float)GetTime() * 3);
        Vector2 m = assets::measure(assets::bold, tip.c_str(), 26 * s);
        float y = sh * 0.68f;
        DrawRectangleRounded({cx - m.x / 2 - 16 * s, y - 6 * s, m.x + 32 * s, 40 * s}, 0.4f, 6, {240, 178, 60, (unsigned char)(220 * pulse)});
        assets::text(assets::bold, tip.c_str(), cx - m.x / 2, y, 26 * s, ui::ink);
    } else if (!app.build && anyAffordable()) {
        float x = sw - 300 * s, y = 92 * s;
        float pulse = 0.6f + 0.4f * std::sin((float)GetTime() * 4);
        DrawRectangleRounded({x - 10 * s, y - 6 * s, 290 * s, 40 * s}, 0.4f, 6, {240, 178, 60, (unsigned char)(200 * pulse)});
        float w = keycap(x, y, "Tab", s);
        assets::text(assets::bold, "You can afford an upgrade!", x + w + 8 * s, y + 2 * s, 22 * s, ui::ink);
    }

    // Byggläget.
    if (app.build) {
        float pw = std::min(1080 * s, sw - 40.0f);
        std::vector<int> list = buildList();
        // Valen bryts till fler rader om de inte får plats.
        auto itemLabel = [&](int k) {
            std::string price = coins(shopCost(g, k));
            return shopName(k) + "  " + price + (shopIsBelt(k) ? " a piece" : "");
        };
        int rowsNeeded = 1;
        {
            float xx = 110 * s;
            for (int k : list) {
                float iw = 28 * s + 34 * s + assets::measure(assets::bold, itemLabel(k).c_str(), 22 * s).x;
                if (xx + iw > pw - 12 * s) { rowsNeeded++; xx = 110 * s; }
                xx += iw;
            }
        }
        float ph = 128 * s + (rowsNeeded - 1) * 36 * s;
        Rectangle pr = {(sw - pw) / 2, sh - ph - 120 * s, pw, ph};
        ui::panel(pr, {58, 40, 27, 215}, ui::accent);
        ui::shadowText(assets::bold, "Build", pr.x + 16 * s, pr.y + 10 * s, 28 * s, ui::accent);
        float x = pr.x + 110 * s, y = pr.y + 14 * s;
        for (size_t n = 0; n < list.size(); n++) {
            int k = list[n];
            char key[12];
            std::snprintf(key, sizeof key, "%d", (int)n + 1);
            bool belt = shopIsBelt(k);
            int cost = shopCost(g, k);
            std::string label = itemLabel(k);
            bool sel = belt ? app.beltTool : app.buildDef == c.shop[k].station;
            float iw = 28 * s + 34 * s + assets::measure(assets::bold, label.c_str(), 22 * s).x;
            if (x + iw > pr.x + pw - 12 * s) { x = pr.x + 110 * s; y += 36 * s; }
            float w = keycap(x, y, key, s);
            Color col = sel ? ui::accent : (g.money >= cost ? ui::paper : ui::bad);
            assets::text(assets::bold, label.c_str(), x + w + 8 * s, y + 1 * s, 22 * s, col);
            x += w + 26 * s + assets::measure(assets::bold, label.c_str(), 22 * s).x;
        }
        // Det som kommer härnäst syns som ett frågetecken.
        if (!list.empty() && list.back() + 1 < (int)c.shop.size()) {
            const char* more = "?  Buy one to see what's next";
            if (x + assets::measure(assets::body, more, 22 * s).x > pr.x + pw - 12 * s) { x = pr.x + 110 * s; y += 36 * s; }
            assets::text(assets::body, more, x, y + 1 * s, 22 * s, ui::dim);
        }
        float hx = pr.x + 16 * s, hy = y + 42 * s;
        if (app.beltTool) {
            hx += hint(hx, hy, "Click", app.beltG.started ? "buy this piece" : "start the line here", s);
            hx += hint(hx, hy, "X", "remove a piece", s);
            hint(hx, hy, "Right-click", app.beltG.started ? "stop" : "cancel", s);
        } else {
            hx += hint(hx, hy, "F", "move what you look at", s);
            hx += hint(hx, hy, "R", "rotate", s);
            hx += hint(hx, hy, "Click", "place", s);
            if (!g.belts.empty()) hx += hint(hx, hy, "X", "remove a piece", s);
            hint(hx, hy, "Right-click", "cancel", s);
        }
        std::string status;
        char lenBuf[96];
        if (app.beltTool && !app.beltG.started) status = "Click where the line starts. Each click after that buys one piece.";
        else if (app.beltTool) {
            float len = beltLength(app.beltG.ax, app.beltG.az, app.beltG.bx, app.beltG.bz);
            std::snprintf(lenBuf, sizeof lenBuf, "Piece %.1f m for %d coins. ", len, beltCost(g));
            status = std::string(lenBuf) + (app.beltG.ok ? "End the line at a machine, the Farm Stand or another belt." : "");
        } else if (app.beltHover >= 0 && app.beltHover < (int)g.belts.size() && app.buildDef < 0 && app.moving < 0)
            status = "Press X to take this piece away and get " + coins(beltRefund(g)) + " coins back.";
        else if (app.moving >= 0) status = "Moving the " + c.stations[g.stations[app.moving].def].name + ".";
        else if (app.buildDef >= 0) {
            int cost = stationCost(g, app.buildDef);
            status = "Placing a " + c.stations[app.buildDef].name + " for " + coins(cost) + " coins.";
        } else status = "Pick something to build, or look at a machine and press F.";
        if (!app.buildWhy.empty() && (app.ghost.active || app.beltTool)) status += "  " + app.buildWhy;
        bool bad = (app.ghost.active && !app.ghost.ok) || (app.beltTool && !app.beltG.ok);
        assets::text(assets::body, status.c_str(), pr.x + 16 * s, hy + 38 * s, 22 * s, bad ? ui::bad : ui::paper);
    }

    if (app.noLock)
        ui::shadowTextCentered(assets::body, "Drag the mouse or use the arrow keys to look around.", sw / 2.0f, sh - 112 * s, 22 * s, ui::paper);

    // Tangenter.
    float hx = 18 * s, hy = sh - 44 * s;
    hx += hint(hx, hy, "E", "use", s);
    hx += hint(hx, hy, "Tab", "upgrades", s);
    hx += hint(hx, hy, "B", app.build ? "stop building" : "build", s);
    hint(hx, hy, "Esc", "menu", s);
}

// ------------------------------------------------------------ uppgraderingsträdet
static void drawTree() {
    const Content& c = content();
    Game& g = app.g;
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    int cols = (int)c.branches.size(), rows = 0;
    float s = std::min(ui::scale(), sw / (cols * 258.0f + 60.0f));
    float ts = std::max(s, ui::scale() * 0.8f); // rubriker får vara lite större än korten
    DrawRectangle(0, 0, sw, sh, {16, 14, 12, 200});

    for (auto& u : c.upgrades) rows = std::max(rows, u.row + 1);
    float cw = 236 * s, ch = 118 * s, gx = 22 * s, gy = 40 * s;
    float totalW = cols * cw + (cols - 1) * gx;
    float x0 = (sw - totalW) / 2, y0 = 130 * ts + 52 * s;
    auto cardRect = [&](const UpgradeDef& u) { return Rectangle{x0 + u.col * (cw + gx), y0 + u.row * (ch + gy), cw, ch}; };

    ui::shadowTextCentered(assets::title, "Upgrades", sw / 2.0f, 20 * ts, 52 * ts, ui::accent);
    std::string money = "You have " + coins(g.money) + " coins";
    ui::shadowTextCentered(assets::bold, money.c_str(), sw / 2.0f, 84 * ts, 28 * ts, ui::paper);

    for (int i = 0; i < cols; i++)
        ui::shadowTextCentered(assets::bold, c.branches[i].name.c_str(), x0 + i * (cw + gx) + cw / 2, y0 - 34 * s, 26 * s,
                               i == cols - 1 ? ui::dim : ui::paper);

    // Linjer mellan kraven.
    for (auto& u : c.upgrades) {
        Rectangle r = cardRect(u);
        for (int q : u.reqIdx) {
            if (q < 0) continue;
            Rectangle a = cardRect(c.upgrades[q]);
            Color lc = g.owned[q] ? Color{140, 210, 120, 220} : Color{120, 112, 100, 200};
            Vector2 p0 = {a.x + a.width / 2, a.y + a.height}, p3 = {r.x + r.width / 2, r.y};
            if (std::fabs(p0.x - p3.x) < 1) {
                DrawLineEx(p0, p3, 3 * s, lc);
            } else {
                float my = p3.y - gy / 2;
                DrawLineEx(p0, {p0.x, my}, 3 * s, lc);
                DrawLineEx({p0.x, my}, {p3.x, my}, 3 * s, lc);
                DrawLineEx({p3.x, my}, p3, 3 * s, lc);
            }
        }
    }

    Vector2 mouse = GetMousePosition();
    for (size_t i = 0; i < c.upgrades.size(); i++) {
        const UpgradeDef& u = c.upgrades[i];
        Rectangle r = cardRect(u);
        bool owned = g.owned[i] != 0;
        bool reqOK = true;
        for (int q : u.reqIdx) reqOK &= q >= 0 && g.owned[q] != 0;
        bool afford = g.money >= u.cost;
        bool buyable = canBuy(g, (int)i);
        bool hover = CheckCollisionPointRec(mouse, r);

        Color fill = {64, 45, 31, 240}, border = {0, 0, 0, 0}, name = ui::paper;
        if (u.comingLater) { fill = {40, 38, 42, 220}; name = ui::dim; }
        else if (owned) { fill = {50, 80, 48, 240}; border = ui::good; }
        else if (!reqOK) { fill = {46, 34, 26, 230}; name = ui::dim; }
        else if (afford) { fill = hover ? Color{120, 88, 44, 250} : Color{98, 72, 38, 245}; border = ui::accent; }
        ui::panel(r, fill, border);
        if (buyable && hover) DrawRectangleRoundedLinesEx(r, 0.12f, 6, 3.0f, ui::accent);

        assets::text(assets::bold, u.name.c_str(), r.x + 12 * s, r.y + 8 * s, 25 * s, name);
        std::string cost = u.comingLater ? "Soon" : owned ? "Bought" : coins(u.cost);
        Color costCol = u.comingLater ? ui::dim : owned ? ui::good : afford ? ui::accent : ui::bad;
        Vector2 cm = assets::measure(assets::bold, cost.c_str(), 22 * s);
        assets::text(assets::bold, cost.c_str(), r.x + r.width - cm.x - 12 * s, r.y + 10 * s, 22 * s, costCol);

        std::string desc = u.desc;
        if (!owned && !reqOK && !u.comingLater) {
            desc = "Needs ";
            for (size_t k = 0; k < u.reqIdx.size(); k++) {
                if (k) desc += k + 1 == u.reqIdx.size() ? " and " : ", ";
                desc += c.upgrades[u.reqIdx[k]].name;
            }
            desc += ".";
        }
        auto lines = ui::wrap(assets::body, desc, 20 * s, r.width - 24 * s);
        float ly = r.y + 42 * s;
        for (size_t k = 0; k < lines.size() && k < 3; k++) {
            assets::text(assets::body, lines[k].c_str(), r.x + 12 * s, ly, 20 * s, u.comingLater || !reqOK ? ui::dim : Color{230, 222, 208, 255});
            ly += 22 * s;
        }
        if (buyable && hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            buy(g, (int)i);
            processEvents({0, 0, 0});
        }
    }

    float by = y0 + rows * (ch + gy) + 6 * s;
    ui::paragraph(assets::body, "Peeling machines, fryer lines and bigger diggers come later.", (sw - 760 * ts) / 2, by, 22 * ts, 760 * ts, ui::dim);
    float hx = sw / 2.0f - 190 * ts, hy = sh - 56 * ts;
    hx += hint(hx, hy, "Click", "buy", ts);
    hint(hx, hy, "Tab", "back to the game", ts);
}

// ------------------------------------------------------------ menyer
static void drawToasts() {
    // Notiser syns även i menyerna (t.ex. köp i trädet).
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float s = ui::scale(), ty = sh - 150 * s;
    for (auto& t : app.toasts) {
        float a = 1.0f - Clamp((t.age - 2.2f) / 0.6f, 0.0f, 1.0f);
        Color col = t.c;
        col.a = (unsigned char)(255 * a);
        Vector2 m = assets::measure(assets::bold, t.text.c_str(), 24 * s);
        DrawRectangleRounded({sw / 2.0f - m.x / 2 - 12 * s, ty - 2 * s, m.x + 24 * s, 30 * s}, 0.4f, 6, {44, 30, 20, (unsigned char)(200 * a)});
        assets::text(assets::bold, t.text.c_str(), sw / 2.0f - m.x / 2, ty, 24 * s, col);
        ty -= 36 * s;
    }
}

static void drawTitle() {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float s = ui::scale();
    float left = std::max(30.0f, sw * 0.07f);
    DrawRectangleGradientH(0, 0, (int)(sw * 0.62f), sh, {30, 20, 13, 200}, {30, 20, 13, 0});
    ui::shadowText(assets::title, "POTATO MOUNTAIN", left, sh * 0.12f, 96 * s, {250, 236, 210, 255});
    ui::shadowText(assets::bold, "Two million potatoes. Pick, wash, peel and fry them all.", left + 4 * s, sh * 0.12f + 106 * s, 30 * s, ui::paper);

    float bw = 340 * s, bh = 60 * s, x = left + 4 * s, y = sh * 0.40f;
    if (app.saveExists) {
        if (ui::button({x, y, bw, bh}, "Continue", true, true)) {
            if (!loadSaved(true)) { toast("The saved game couldn't be read.", ui::bad); app.saveExists = false; }
        }
        y += bh + 14 * s;
    }
    const char* newLabel = app.confirmNew > 0 ? "Sure? Click again" : "New Game";
    if (ui::button({x, y, bw, bh}, newLabel, true, !app.saveExists)) {
        if (app.saveExists && app.confirmNew <= 0) app.confirmNew = 3.0f;
        else { app.confirmNew = 0; startNewGame(); }
    }
    y += bh + 14 * s;
    if (ui::button({x, y, bw, bh}, "How to Play")) { app.helpReturn = Screen::Title; app.screen = Screen::Help; }
    y += bh + 14 * s;
    if (!plat::isWeb() && ui::button({x, y, bw, bh}, "Quit")) app.quit = true;
    if (app.confirmNew > 0)
        assets::text(assets::body, "The saved game will be overwritten.", x + bw + 16 * s, sh * 0.40f + (app.saveExists ? bh + 14 * s : 0) + 16 * s, 22 * s, ui::accent);

    ui::shadowText(assets::body, "Prototype: The Farm  ·  3D models: Kenney and Quaternius (CC0)  ·  Made in C++ with raylib", left, sh - 44 * s, 20 * s,
                   {230, 222, 208, 220});
    drawToasts();
}

static void drawHelp() {
    const Content& c = content();
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float s = std::min(ui::scale(), sw / 1100.0f);
    DrawRectangle(0, 0, sw, sh, {16, 14, 12, 190});
    float pw = 980 * s, ph = std::min(760 * s, sh - 40.0f);
    Rectangle pr = {(sw - pw) / 2, (sh - ph) / 2, pw, ph};
    ui::panel(pr, {60, 43, 30, 240}, {150, 112, 72, 255});
    float x = pr.x + 36 * s, y = pr.y + 24 * s;
    ui::shadowText(assets::title, "How to Play", x, y, 46 * s, ui::accent);
    y += 70 * s;
    y += ui::paragraph(assets::body,
                       "Someone dumped a mountain of potatoes on the farm: two million of them. Pick them by hand and sell "
                       "them at the Farm Stand. Coins buy upgrades: carry more, walk faster and get better prices. Then buy "
                       "machines, one at a time: wash potatoes in the tub, peel them with the crank peeler and fry them in the pot. "
                       "Every step makes them worth more. Run conveyor belts through your machines, and let a scoop and a wash "
                       "drum do the work while you fry. "
                       "Now and then an odd potato glitters on the mountain: grab it before it sinks back in. "
                       "Goals in the corner show what to do next. The goal is to make the whole mountain disappear.",
                       x, y, 24 * s, pw - 72 * s, ui::paper);
    y += 18 * s;
    struct K { const char* key; const char* what; };
    const K keys[] = {{"W A S D", "walk"},
                      {"Mouse", "look around"},
                      {"E", "pick, put in, take, sell, put on a belt"},
                      {"Hold E", "keep picking, or work a machine"},
                      {"Tab", "upgrades"},
                      {"B", "build mode: number keys pick a machine or a belt"},
                      {"F / R / X", "move / rotate / remove a belt piece (in build mode)"},
                      {"M", "sound on / off"},
                      {"Esc", "menu"}};
    float colW = (pw - 72 * s) / 2;
    for (int i = 0; i < 8; i++) {
        float kx = x + (i % 2) * colW, ky = y + (i / 2) * 40 * s;
        float w = keycap(kx, ky, keys[i].key, s);
        assets::text(assets::body, keys[i].what, kx + w + 10 * s, ky + 1 * s, 22 * s, ui::paper);
    }
    y += 4 * 40 * s + 14 * s;
    ui::shadowText(assets::bold, "Tips", x, y, 28 * s, ui::accent);
    y += 36 * s;
    for (size_t i = 0; i < c.tips.size() && y < pr.y + ph - 110 * s; i++) {
        std::string t = "•  " + c.tips[i];
        y += ui::paragraph(assets::body, t, x, y, 22 * s, pw - 72 * s, {230, 222, 208, 255});
    }
    y += 8 * s;
    ui::paragraph(assets::body, "This is a prototype. Bigger machines, seasons, strange potatoes and helpers come later.", x, y, 20 * s,
                  pw - 72 * s, ui::dim);
    float bw = 240 * s, bh = 54 * s;
    bool back = ui::button({pr.x + pw - bw - 30 * s, pr.y + ph - bh - 22 * s, bw, bh}, "Back", true, true);
    if (back || IsKeyPressed(KEY_ESCAPE)) app.screen = app.helpReturn;
}

static void drawPause() {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float s = ui::scale();
    DrawRectangle(0, 0, sw, sh, {16, 14, 12, 170});
    ui::shadowTextCentered(assets::title, "Paused", sw / 2.0f, sh * 0.18f, 72 * s, ui::accent);
    std::string info = placeOf(app.g).name + "  ·  played " + clock(app.g.stats.time) + "  ·  " + coins(app.g.money) + " coins";
    ui::shadowTextCentered(assets::bold, info.c_str(), sw / 2.0f, sh * 0.18f + 86 * s, 26 * s, ui::paper);
    float bw = 360 * s, bh = 60 * s, x = (sw - bw) / 2, y = sh * 0.42f;
    if (ui::button({x, y, bw, bh}, "Continue", true, true) || IsKeyPressed(KEY_ESCAPE)) enterPlaying();
    y += bh + 14 * s;
    if (ui::button({x, y, bw, bh}, "How to Play")) { app.helpReturn = Screen::Pause; app.screen = Screen::Help; }
    y += bh + 14 * s;
    if (ui::button({x, y, bw, bh}, "Save and go to title")) {
        saveNow();
        app.build = false;
        cancelBuild();
        app.screen = Screen::Title;
    }
    y += bh + 14 * s;
    if (!plat::isWeb() && ui::button({x, y, bw, bh}, "Save and quit")) { saveNow(); app.quit = true; }
    ui::shadowTextCentered(assets::body, "The game saves by itself.", sw / 2.0f, sh - 50 * s, 22 * s, ui::dim);
}

static void drawWin() {
    const Game& g = app.g;
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float s = ui::scale();
    DrawRectangleGradientV(0, 0, sw, sh, {0, 0, 0, 40}, {0, 0, 0, 160});
    float pw = std::min(720 * s, sw - 40.0f), ph = 520 * s;
    Rectangle pr = {(sw - pw) / 2, (sh - ph) / 2, pw, ph};
    ui::panel(pr, {60, 43, 30, 235}, ui::good);
    float cx = sw / 2.0f, y = pr.y + 28 * s;
    ui::shadowTextCentered(assets::title, "The mountain is gone!", cx, y, 54 * s, ui::good);
    y += 80 * s;
    ui::shadowTextCentered(assets::bold, "Every potato on the farm found a use.", cx, y, 28 * s, ui::paper);
    y += 54 * s;
    struct Row { const char* k; std::string v; };
    Row rows[] = {{"Time", clock(g.stats.clearedAt > 0 ? g.stats.clearedAt : g.stats.time)},
                  {"Potatoes picked", coins(g.stats.picked)},
                  {"Things made", coins(g.stats.made)},
                  {"Things sold", coins(g.stats.sold)},
                  {"Coins earned", coins(g.stats.earned)}};
    for (auto& r : rows) {
        assets::text(assets::body, r.k, pr.x + 90 * s, y, 26 * s, ui::dim);
        Vector2 m = assets::measure(assets::bold, r.v.c_str(), 26 * s);
        assets::text(assets::bold, r.v.c_str(), pr.x + pw - 90 * s - m.x, y, 26 * s, ui::paper);
        y += 34 * s;
    }
    y += 10 * s;
    ui::shadowTextCentered(assets::body, "A new place and prestige come in a later step.", cx, y, 22 * s, ui::accent);
    float bw = 280 * s, bh = 56 * s;
    if (ui::button({cx - bw - 10 * s, pr.y + ph - bh - 24 * s, bw, bh}, "Walk around the farm", true, true)) enterPlaying();
    if (ui::button({cx + 10 * s, pr.y + ph - bh - 24 * s, bw, bh}, "To the title screen")) {
        app.build = false;
        cancelBuild();
        app.screen = Screen::Title;
    }
}

static void drawClickToPlay() {
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    float s = ui::scale();
    DrawRectangle(0, 0, sw, sh, {16, 14, 12, 120});
    float pulse = 0.85f + 0.15f * std::sin((float)GetTime() * 3);
    ui::shadowTextCentered(assets::title, "Click to play", sw / 2.0f, sh * 0.42f, 54 * s * pulse, ui::paper);
    ui::shadowTextCentered(assets::body, "The mouse is locked to the game. Esc lets it go.", sw / 2.0f, sh * 0.42f + 76 * s, 24 * s, ui::dim);
}

// ------------------------------------------------------------ bildrutan
// Visar en enda modell på en gräsplätt i sommarljus, för att granska den.
static void modelFrame() {
    const ModelInfo& mi = assets::env(app.viewModel);
    Vector3 size = mi.ok ? mi.size : Vector3{2, 2, 2};
    Vector3 center = mi.ok ? Vector3Add(mi.min, Vector3Scale(size, 0.5f)) : Vector3{0, 1, 0};
    int n = std::max(1, app.rowCount);
    float span = (n - 1) * app.rowStep;
    if (n > 1) size.x += span;
    // Fler kopior och en extra modell (t.ex. en grind i slutet av en staketrad).
    std::vector<std::pair<const ModelInfo*, Matrix>> draws;
    for (int i = 0; i < n; i++) draws.push_back({&mi, MatrixTranslate(i * app.rowStep - span * 0.5f, 0, 0)});
    if (!app.extra.empty()) {
        char name[128] = {0};
        float ex = 0, ez = 0, ea = 0;
        if (std::sscanf(app.extra.c_str(), "%127[^,],%f,%f,%f", name, &ex, &ez, &ea) >= 1) {
            const std::string nm = name;
            const ModelInfo& em = assets::env(nm);
            if (em.ok) draws.push_back({&em, MatrixMultiply(MatrixRotateY(ea * DEG2RAD), MatrixTranslate(ex - span * 0.5f, 0, ez))});
        }
    }
    float r = std::max(Vector3Length(size) * 0.5f, 0.3f);
    float yaw = app.view[0] * DEG2RAD, pitch = app.view[1] * DEG2RAD;
    float dist = r * 2.6f * app.view[2];
    app.cam.target = center;
    app.cam.position = Vector3Add(center, {std::sin(yaw) * std::cos(pitch) * dist, std::sin(pitch) * dist,
                                           std::cos(yaw) * std::cos(pitch) * dist});
    if (app.cam.position.y < 0.3f) app.cam.position.y = 0.3f;
    app.cam.up = {0, 1, 0};
    app.cam.fovy = 40.0f;
    app.cam.projection = CAMERA_PERSPECTIVE;

    gfx::Frame f;
    f.sunDir = Vector3Normalize({-0.45f, 0.79f, 0.46f});
    f.sunColor = {3.3f, 3.0f, 2.6f};
    f.skyColor = {0.34f, 0.44f, 0.62f};
    f.groundColor = {0.16f, 0.17f, 0.1f};
    f.horizonColor = {0.56f, 0.72f, 0.88f};
    f.zenithColor = {0.12f, 0.32f, 0.78f};
    f.fogDensity = 0.002f;
    f.saturation = 1.05f;
    f.time = (float)GetTime();
    f.clean = 1;
    f.lush = 1;
    f.cloudCover = 0.35f;
    gfx::setFrame(f, app.cam);

    if (app.viewGround.vertexCount == 0) app.viewGround = GenMeshPlane(400, 400, 40, 40);
    BeginDrawing();
    gfx::beginShadowPass({center.x, 0, center.z});
    for (auto& d : draws)
        if (d.first->ok) assets::drawModel(*d.first, d.second);
    gfx::endShadowPass();
    ClearBackground({150, 196, 236, 255});
    gfx::drawSky(app.cam);
    BeginMode3D(app.cam);
    gfx::drawGround(app.viewGround);
    for (auto& d : draws)
        if (d.first->ok) assets::drawModel(*d.first, d.second);
    EndMode3D();
    EndDrawing();
    if (++app.frame == app.shotFrames) {
        if (!app.shotPath.empty() && !plat::isWeb()) TakeScreenshot(app.shotPath.c_str());
        if (!plat::isWeb()) app.quit = true;
    }
}

static void frame() {
    if (!app.viewModel.empty()) { modelFrame(); return; }
    plat::syncCanvasSize();
    float dt = std::min(GetFrameTime(), 0.1f);
    if (app.shotMode) dt = 1.0f / 60.0f;
    ui::beginFrame();
    app.confirmNew = std::max(0.0f, app.confirmNew - dt);
    for (auto& t : app.toasts) t.age += dt;
    app.goalFlash += dt;
    sound::update(dt);
    // Flera mål i rad: varje får synas en stund, de som väntar lite kortare.
    if (!app.goalQueue.empty() && app.goalFlash >= 1.5f) {
        app.goalDoneText = app.goalQueue.front().first;
        app.goalDoneReward = app.goalQueue.front().second;
        app.goalQueue.pop_front();
        app.goalFlash = 0;
    }
    app.toasts.erase(std::remove_if(app.toasts.begin(), app.toasts.end(), [](const Toast& t) { return t.age > 2.8f; }), app.toasts.end());

    switch (app.screen) {
    case Screen::Playing:
        updatePlaying(dt);
        firstPersonCamera();
        break;
    case Screen::Tree:
        if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_ESCAPE)) enterPlaying();
        update(app.g, dt);
        processEvents({0, 0, 0});
        firstPersonCamera();
        break;
    case Screen::Win:
        update(app.g, dt);
        processEvents({0, 0, 0});
        firstPersonCamera();
        break;
    case Screen::Pause:
        firstPersonCamera();
        break;
    case Screen::Title:
        titleCamera(dt);
        break;
    case Screen::Help:
        if (app.helpReturn == Screen::Title) titleCamera(dt);
        else firstPersonCamera();
        break;
    }
    worldUpdate(app.w, app.g, dt);

    if (app.hasGame && app.screen != Screen::Title) {
        app.saveTimer += dt;
        if (app.saveTimer > (plat::isWeb() ? 5.0f : 20.0f)) { app.saveTimer = 0; saveNow(); }
    }

    WorldView v;
    bool fp = app.screen != Screen::Title && !(app.screen == Screen::Help && app.helpReturn == Screen::Title);
    if (app.screen == Screen::Playing) {
        v.highlight = app.target;
        v.highlightInReach = app.targetInReach;
        v.ghost = app.build ? app.ghost : Ghost{};
        v.belt = app.build && app.beltTool ? app.beltG : BeltGhost{};
        v.beltHighlight = app.build ? app.beltHover : -1;
        v.hiddenStation = app.build ? app.moving : -1;
    }
    gfx::setFrame(worldFrame(app.w, app.g), app.cam);

    BeginDrawing();
    // Först solens skuggkarta, sedan himlen och sist världen.
    // Skuggkartan täcker det som syns närmast framför kameran.
    Vector3 look = Vector3Subtract(app.cam.target, app.cam.position);
    look.y = 0;
    look = Vector3Length(look) > 0.001f ? Vector3Normalize(look) : Vector3{0, 0, -1};
    float reach = gfx::shadowHalf() * 0.55f;
    gfx::beginShadowPass({app.cam.position.x + look.x * reach, 0, app.cam.position.z + look.z * reach});
    worldDraw(app.w, app.g, app.cam, v);
    gfx::endShadowPass();
    ClearBackground(skyColor(app.w));
    gfx::drawSky(app.cam);
    BeginMode3D(app.cam);
    worldDraw(app.w, app.g, app.cam, v);
    if (fp) worldDrawHeld(app.w, app.g, app.cam, std::sin(app.bobPhase * 0.5f) * 0.012f * app.bobAmount);
    EndMode3D();
    worldDrawLabels(app.w, app.g, app.cam, GetScreenWidth(), GetScreenHeight());

    switch (app.screen) {
    case Screen::Playing:
        drawHUD();
        if (!locked() && !app.noLock) drawClickToPlay();
        break;
    case Screen::Tree: drawTree(); drawToasts(); break;
    case Screen::Pause: drawPause(); break;
    case Screen::Win: drawWin(); break;
    case Screen::Title: drawTitle(); break;
    case Screen::Help: drawHelp(); break;
    }
    EndDrawing();

    if (app.shotMode && app.frame >= 2 && (app.frame - 2) % 5 == 0 && (app.frame - 2) / 5 < app.shotDig) shotDig();
    // Skärmbild av ett klarat mål: plocka den första potatisen på riktigt.
    if (app.shotMode && app.shotScene == "goal" && app.frame == 2) {
        app.g.px = 0; app.g.pz = app.g.pileFootprint + 1.0f;
        pick(app.g);
    }
    if (app.shotMode && (app.shotScene == "auto" || app.shotScene == "belttool") && app.frame == 2) {
        // Gropen som skopan grävt medan boten spolade fram.
        for (size_t i = 0; i < app.g.stations.size(); i++) {
            if (content().stations[app.g.stations[i].def].kind != StationKind::Scoop) continue;
            GameEvent e;
            e.msg = Msg::Scooped;
            e.station = (int)i;
            e.a = -1; // bara gropen, ingen potatis som flyger
            for (int k = 0; k < std::min<int64_t>(400, app.g.stats.scooped); k++) worldEvent(app.w, app.g, e, {0, 0, 0});
        }
    }
    if (app.shotMode && app.shotSeq > 0 && !app.shotPath.empty() && !plat::isWeb() && app.frame >= 2 && app.frame % app.shotSeq == 0) {
        std::string path = app.shotPath;
        size_t dot = path.rfind('.');
        char num[16];
        std::snprintf(num, sizeof num, "_%04d", app.frame);
        path.insert(dot == std::string::npos ? path.size() : dot, num);
        TakeScreenshot(path.c_str());
    }
    if (app.shotMode && ++app.frame == app.shotFrames) {
        TraceLog(LOG_INFO, "SHOT: %d potatisar ritade i berget", app.w.pile.drawnPotatoes);
        if (!app.shotPath.empty() && !plat::isWeb()) TakeScreenshot(app.shotPath.c_str());
        if (!plat::isWeb()) app.quit = true;
    }
}

// ------------------------------------------------------------ testlägen
static void parseOption(const std::string& key, const std::string& val) {
    if (key == "shot") { app.shotMode = true; app.shotPath = val; }
    else if (key == "scene") { app.shotMode = true; app.shotScene = val; }
    else if (key == "find") app.shotFind = val;
    else if (key == "carry") std::sscanf(val.c_str(), "%d,%d", &app.shotCap, &app.shotCarry);
    else if (key == "sounds") { sound::dump(val.c_str()); std::exit(0); }
    else if (key == "advance") app.shotAdvance = std::atof(val.c_str());
    else if (key == "frames") app.shotFrames = std::max(2, std::atoi(val.c_str()));
    else if (key == "dig") app.shotDig = std::max(0, std::atoi(val.c_str()));
    else if (key == "seq") app.shotSeq = std::max(0, std::atoi(val.c_str()));
    else if (key == "model") { app.shotMode = true; app.viewModel = val; }
    else if (key == "row") std::sscanf(val.c_str(), "%d,%f", &app.rowCount, &app.rowStep);
    else if (key == "extra") app.extra = val;
    else if (key == "view") std::sscanf(val.c_str(), "%f,%f,%f", &app.view[0], &app.view[1], &app.view[2]);
    else if (key == "size") std::sscanf(val.c_str(), "%dx%d", &app.winW, &app.winH);
    else if (key == "cam") {
        // x,z,yaw,pitch (grader) för att titta på något särskilt i skärmbilden.
        float x, z, yaw, pitch;
        if (std::sscanf(val.c_str(), "%f,%f,%f,%f", &x, &z, &yaw, &pitch) == 4) {
            app.shotCam = true;
            app.shotCamV[0] = x; app.shotCamV[1] = z; app.shotCamV[2] = yaw; app.shotCamV[3] = pitch;
        }
    }
}

// Spolar fram en omgång med boten så att skärmbilden visar ett läge mitt i spelet.
static void setupShotScene() {
    const std::string& sc = app.shotScene;
    if (sc == "title") {
        newGame(app.g, 2024);
        worldInit(app.w, app.g);
        return;
    }
    // Vinstskärmen behöver ett litet berg för att boten ska hinna klart.
    newGame(app.g, 12345, 0, sc == "win" ? 600 : -1);
    app.hasGame = true;
    if (sc == "win" || app.shotAdvance > 0) {
        Bot bot;
        double until = sc == "win" ? 7200 : app.shotAdvance;
        while (app.g.stats.time < until && !app.g.cleared) {
            bot.step(app.g, 0.05f);
            update(app.g, 0.05f);
            app.g.events.clear();
        }
    }
    lookAtPile();
    if (sc == "machines") {
        // Alla maskiner på rad framför ståndet, med saker i, för att granska dem.
        const Content& c = content();
        Game& g = app.g;
        g.money = 100000;
        for (auto& sh : c.shop) {
            if (sh.station >= 0) g.bought[sh.station] = std::max(g.bought[sh.station], 1);
            else g.beltsBought = std::max(g.beltsBought, 1);
        }
        const char* ids[] = {"wash_tub", "peeler", "fry_pot", "wash_drum", "scoop"};
        float xs[] = {-1.6f, 0.4f, 2.4f, 4.8f, -3.3f}, zs[] = {13.4f, 13.4f, 13.4f, 13.4f, 8.8f};
        for (int k = 0; k < 5; k++) buildStation(g, c.stationIndex(ids[k]), xs[k], zs[k], 0);
        for (auto& st : g.stations) {
            const std::string& id = c.stations[st.def].id;
            if (id == "wash_tub") { st.in = 9; st.out = 12; }
            if (id == "peeler") { st.in = 4; st.out = 7; st.jobs = {0.4f}; }
            if (id == "fry_pot") { st.in = 3; st.out = 6; st.jobs = {4, 4, 4, 4, 4}; }
            if (id == "wash_drum") { st.in = 6; st.out = 14; st.jobs = {1.5f, 1.5f, 1.5f}; }
            if (id == "scoop") { st.out = 20; }
        }
        g.events.clear();
        g.stats.picked = g.stats.sold = g.stats.made = 50; // inga nybörjartips i bilden
        g.px = 0.4f; g.pz = 16.2f; g.yaw = 0; g.pitch = -0.42f;
    }
    if (sc == "auto" || sc == "belttool") {
        // Boten får gott om mynt och bygger allt, med skopa, trumma och band.
        Game& g = app.g;
        g.money = 1000000;
        Bot bot;
        while (g.stats.time < (app.shotAdvance > 0 ? app.shotAdvance + 100 : 100)) { bot.step(g, 0.05f); update(g, 0.05f); g.events.clear(); }
        g.money = 23456;
        g.carried.clear();
        g.stats.picked = std::max<int64_t>(g.stats.picked, 50);
        g.stats.sold = std::max<int64_t>(g.stats.sold, 50);
        g.stats.made = std::max<int64_t>(g.stats.made, 50);
        for (auto& st : g.stations)
            TraceLog(LOG_INFO, "SHOT: station %s %.2f %.2f rot %d", content().stations[st.def].id.c_str(), st.x, st.z, st.rot);
        for (auto& b : g.belts)
            TraceLog(LOG_INFO, "SHOT: band %.2f %.2f -> %.2f %.2f, %d saker, från %d till %d nästa %d", b.ax, b.az, b.bx, b.bz,
                     (int)b.items.size(), b.from, b.to, b.next);
    }
    skipDoneGoals(app.g);
    if (app.shotCap > 0) {
        // Kan bära shotCap, bär shotCarry: blandat tvättat och otvättat om det finns.
        app.g.capacity = app.shotCap;
        app.g.carried.clear();
        int washed = content().itemIndex("washed");
        for (int i = 0; i < std::min(app.shotCarry, app.shotCap); i++) app.g.carried.push_back(i % 3 == 2 && washed >= 0 ? washed : 0);
    }
    if (!app.shotFind.empty() && app.shotCam) {
        // Mitt i bilden: där siktet träffar bergets fot.
        int def = content().findIndex(app.shotFind);
        if (def >= 0) {
            float yaw = app.shotCamV[2] * DEG2RAD, px = app.shotCamV[0], pz = app.shotCamV[1];
            float fx = std::sin(yaw), fz = -std::cos(yaw);
            // Gå framåt tills punkten är innanför 86 % av foten.
            float x = px, z = pz;
            for (int k = 0; k < 400 && std::sqrt(x * x + z * z) > app.g.pileFootprint * 0.86f; k++) { x += fx * 0.1f; z += fz * 0.1f; }
            app.g.find.def = def; app.g.find.x = x; app.g.find.z = z; app.g.find.life = FIND_LIFE;
            app.g.twinTime = 21; app.g.luckyTime = 64; // så att rutorna för effekterna syns
        }
    }
    if (app.shotCam) {
        app.g.px = app.shotCamV[0];
        app.g.pz = app.shotCamV[1];
        app.g.yaw = app.shotCamV[2] * DEG2RAD;
        app.g.pitch = app.shotCamV[3] * DEG2RAD;
    }
    worldInit(app.w, app.g);
    app.w.shownClean = cleanFraction(app.g);
    for (auto& st : app.g.stations)
        TraceLog(LOG_INFO, "SHOT: %s vid %.2f %.2f vriden %d, in %d ut %d", content().stations[st.def].id.c_str(), st.x, st.z, st.rot, st.in, st.out);
    if (sc == "help") { app.screen = Screen::Help; app.helpReturn = Screen::Pause; }
    else if (sc == "tree") app.screen = Screen::Tree;
    else if (sc == "pause") app.screen = Screen::Pause;
    else if (sc == "win") { app.screen = Screen::Win; worldCelebrate(app.w, {app.g.px, 0, app.g.pz}); }
    else {
        app.screen = Screen::Playing;
        if (sc == "belttool" && !app.g.stations.empty()) {
            // Ett band på väg från tvättrumman: slutet följer siktet.
            app.build = true;
            app.beltTool = true;
            int drum = -1;
            for (size_t i = 0; i < app.g.stations.size(); i++)
                if (content().stations[app.g.stations[i].def].id == "wash_drum") drum = (int)i;
            if (drum >= 0) {
                const Station& d = app.g.stations[drum];
                float ax = d.x + 3, az = d.z;
                snapBeltEnd(app.g, false, ax, az, ax, az);
                app.beltG.started = true;
                app.beltG.ax = ax;
                app.beltG.az = az;
            }
        }
        if (sc == "build") {
            app.build = true;
            const Content& c = content();
            app.g.money = std::max<int64_t>(app.g.money, 500);
            std::vector<int> list = buildList();
            app.buildDef = list.empty() ? -1 : c.shop[list[0]].station;
            app.g.pitch = -0.45f;
        }
    }
}

int main(int argc, char** argv) {
    for (int i = 1; i + 1 < argc; i += 2)
        if (std::strncmp(argv[i], "--", 2) == 0) parseOption(argv[i] + 2, argv[i + 1]);
#if defined(PLATFORM_WEB)
    {
        // #scene=play&advance=300 i adressen styr skärmbildsläget.
        int n = js_hash_len();
        std::vector<char> buf((size_t)n + 1, 0);
        js_hash(buf.data(), n + 1);
        std::string h = buf.data();
        if (!h.empty() && h[0] == '#') h = h.substr(1);
        size_t pos = 0;
        while (pos < h.size()) {
            size_t amp = h.find('&', pos);
            std::string kv = h.substr(pos, amp == std::string::npos ? std::string::npos : amp - pos);
            size_t eq = kv.find('=');
            if (eq != std::string::npos) parseOption(kv.substr(0, eq), kv.substr(eq + 1));
            if (amp == std::string::npos) break;
            pos = amp + 1;
        }
    }
#endif

    auto errs = validateContent();
    for (auto& e : errs) std::fprintf(stderr, "INNEHÅLLSFEL: %s\n", e.c_str());

    assets::install();
    if (app.shotMode) SetTraceLogLevel(LOG_DEBUG);
    // På webben sköter syncCanvasSize storleken i skärmpixlar; raylibs egen
    // storleksändring (FLAG_WINDOW_RESIZABLE) skulle sätta den i CSS-pixlar.
    SetConfigFlags((plat::isWeb() ? 0 : FLAG_WINDOW_RESIZABLE) | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    int w = app.winW, h = app.winH;
    if (plat::isWeb() && plat::webWidth() > 0) {
        w = (int)std::lround(plat::webWidth() * plat::pixelRatio());
        h = (int)std::lround(plat::webHeight() * plat::pixelRatio());
    }
    InitWindow(w, h, "Potato Mountain");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    assets::load();
    if (!app.shotMode) sound::init();

    app.saveExists = plat::saveExists();
    if (!app.viewModel.empty()) {
        // Bara modellen visas.
    } else if (app.shotMode) {
        setupShotScene();
    } else if (!(app.saveExists && loadSaved(false))) {
        newGame(app.g, 2024);
        worldInit(app.w, app.g);
    }

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop(frame, 0, 1);
#else
    while (!app.quit && !WindowShouldClose()) frame();
    saveNow();
    worldFree(app.w);
    assets::unload();
    sound::shutdown();
    CloseWindow();
#endif
    return 0;
}
