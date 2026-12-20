// Utdrag ur Potato Mountain (src/app/main.cpp): testläget för skärmbilder.
// 1) fälten i App, 2) tolkningen av flaggor (samma kod för --flaggor och #hash på webben),
// 3) slutet av en bildruta: spara bilden efter N bildrutor och avsluta, 4) modellvisningen,
// 5) main: flaggor och adressens hash. Kopiera mönstret, inte koden rakt av.

// ---- 1) fält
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

// ---- 2) flaggor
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

// ---- 3) slutet av frame()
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


// ---- 4) en modell ensam på en gräsplätt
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


// ---- 5) main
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
    // ... InitWindow, assets, sedan: om viewModel -> modelFrame(), om shotMode -> setupShotScene()
}
