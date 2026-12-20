// Utdrag ur Potato Mountain (src/app/world.cpp): det man håller ritas i kamerans
// koordinater ovanpå allt annat (djupbufferten töms först). Behållaren väljs efter hur
// mycket man kan bära, och innehållet ritas som en hög som växer.

struct HeldHeap {
    float base, lh;      // botten och höjden per lager
    float rx, rz;        // halva storleken på ytan
    int per;             // saker per lager
    bool round;
    float scale;
    float cz = 0;        // ytans mitt längs z
};

static void drawHeldHeap(const Game& g, Matrix at, const HeldHeap& h) {
    int n = (int)g.carried.size();
    // Botten: en låg kupol i potatisens skuggfärg.
    Matrix bedM = h.round ? MatrixMultiply(MatrixScale(h.rx * 1.9f, h.lh * 1.2f, h.rz * 1.9f), MatrixTranslate(0, h.base - 0.02f, h.cz))
                          : MatrixMultiply(MatrixScale(h.rx * 2.0f, 0.02f, h.rz * 2.0f), MatrixTranslate(0, h.base - 0.04f, h.cz));
    assets::drawMesh(h.round ? assets::sphere : assets::cube, MatrixMultiply(bedM, at), {84, 62, 40, 255});
    for (int i = 0; i < n; i++) {
        int L = i / h.per, j = i % h.per;
        float hs = std::sin(i * 12.9898f) * 43758.5453f, rnd = hs - std::floor(hs);
        float shrink = 1.0f - 0.2f * L;
        float x, z;
        if (h.round) {
            // Solrosmönster: jämnt fördelat i en cirkel, vridet per lager.
            float rr = std::sqrt((j + 0.5f) / h.per) * 0.8f * shrink, a = j * 2.39996f + L * 1.1f;
            x = std::cos(a) * rr * h.rx;
            z = std::sin(a) * rr * h.rz;
        } else {
            int cols = 3, rows = (h.per + cols - 1) / cols;
            x = (((j % cols) + 0.5f) / cols - 0.5f) * 1.8f * h.rx * shrink + (L % 2) * 0.04f;
            z = (((j / cols) + 0.5f) / rows - 0.5f) * 1.8f * h.rz * shrink + (L % 2) * 0.04f;
        }
        x += (rnd - 0.5f) * 0.03f;
        float y = h.base + L * h.lh + rnd * 0.01f;
        Matrix local = MatrixMultiply(MatrixRotateXYZ({rnd * 2.0f, 0.5f + i * 1.3f, rnd * 4.0f}), MatrixTranslate(x, y, z + h.cz));
        drawItem(g.carried[i], MatrixMultiply(local, at), h.scale);
    }
}

void worldDrawHeld(World& w, const Game& g, const Camera3D& cam, float bob) {
    // Det man bär ritas ovanpå allt annat, så att det inte försvinner in i högen.
    rlDrawRenderBatchActive();
    glClear(0x00000100); // GL_DEPTH_BUFFER_BIT
    Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 r = Vector3Normalize(Vector3CrossProduct(f, {0, 1, 0}));
    Vector3 u = Vector3CrossProduct(r, f);
    // Lokala axlar: x = höger, y = upp, z = mot kameran.
    Matrix basis = MatrixIdentity();
    basis.m0 = r.x; basis.m1 = r.y; basis.m2 = r.z;
    basis.m4 = u.x; basis.m5 = u.y; basis.m6 = u.z;
    basis.m8 = -f.x; basis.m9 = -f.y; basis.m10 = -f.z;
    auto toWorld = [&](Vector3 p) {
        return Vector3Add(cam.position, Vector3Add(Vector3Scale(r, p.x), Vector3Add(Vector3Scale(u, p.y), Vector3Scale(f, -p.z))));
    };
    auto place = [&](Matrix local) { return MatrixMultiply(MatrixMultiply(local, basis), MatrixTranslate(cam.position.x, cam.position.y, cam.position.z)); };
    int n = (int)g.carried.size();
    // Med tomma händer syns ingen behållare; den tas fram vid första plocket.
    if (n == 0) {
        w.hand = toWorld({0.23f, -0.27f + bob, -0.5f});
        return;
    }
    // Vad man bär i beror på hur mycket man kan bära: hink, säck, skottkärra.
    if (g.capacity >= 20) {
// ...

void worldDrawHeld(World& w, const Game& g, const Camera3D& cam, float bob) {
    // Det man bär ritas ovanpå allt annat, så att det inte försvinner in i högen.
    rlDrawRenderBatchActive();
    glClear(0x00000100); // GL_DEPTH_BUFFER_BIT
    Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 r = Vector3Normalize(Vector3CrossProduct(f, {0, 1, 0}));
    Vector3 u = Vector3CrossProduct(r, f);
    // Lokala axlar: x = höger, y = upp, z = mot kameran.
    Matrix basis = MatrixIdentity();
    basis.m0 = r.x; basis.m1 = r.y; basis.m2 = r.z;
    basis.m4 = u.x; basis.m5 = u.y; basis.m6 = u.z;
    basis.m8 = -f.x; basis.m9 = -f.y; basis.m10 = -f.z;
    auto toWorld = [&](Vector3 p) {
        return Vector3Add(cam.position, Vector3Add(Vector3Scale(r, p.x), Vector3Add(Vector3Scale(u, p.y), Vector3Scale(f, -p.z))));
    };
    auto place = [&](Matrix local) { return MatrixMultiply(MatrixMultiply(local, basis), MatrixTranslate(cam.position.x, cam.position.y, cam.position.z)); };
    int n = (int)g.carried.size();
    // Med tomma händer syns ingen behållare; den tas fram vid första plocket.
    if (n == 0) {
        w.hand = toWorld({0.23f, -0.27f + bob, -0.5f});
        return;
    }
    // Vad man bär i beror på hur mycket man kan bära: hink, säck, skottkärra.
    if (g.capacity >= 20) {
        // Skottkärran: flaket mitt framför, hjulet bort från kameran och
        // handtagen in under skärmens nederkant. Den lutar lite framåt.
        float sway = bob * 2.0f;
        Matrix local = MatrixMultiply(MatrixMultiply(MatrixRotateX(0.12f), MatrixRotateZ(sway)), MatrixTranslate(0.02f, -1.34f + bob, -1.85f));
        Matrix at = place(local);
        assets::drawModel(assets::env("farm/wheelbarrow"), at);
        HeldHeap h{0.48f, 0.09f, 0.25f, 0.3f, 12, false, 1.9f, -0.07f};
        drawHeldHeap(g, at, h);
        w.hand = toWorld({0.02f, -0.75f, -1.9f});
        return;
    }
    if (g.capacity >= 10) {
        // Säcken: hålls i högra handen och lutar mot kameran så att man ser i den.
        Matrix local = MatrixMultiply(MatrixMultiply(MatrixRotateX(0.42f), MatrixRotateY(-0.3f)), MatrixTranslate(0.44f, -0.8f + bob, -1.08f));
        Matrix at = place(local);
        assets::drawModel(assets::env("farm/sack"), at);
        HeldHeap h{0.3f, 0.06f, 0.15f, 0.15f, 5, true, 1.3f};
        drawHeldHeap(g, at, h);
        w.hand = toWorld({0.44f, -0.45f, -1.0f});
        return;
    }
    if (g.capacity >= 5) {
        // Hinken: hänger i bygeln och lutar lite mot kameran.
        Matrix local = MatrixMultiply(MatrixMultiply(MatrixRotateX(0.3f), MatrixRotateY(-0.2f)), MatrixTranslate(0.33f, -0.56f + bob, -0.9f));
        Matrix at = place(local);
        assets::drawModel(assets::env("farm/bucket"), at);
        HeldHeap h{0.17f, 0.055f, 0.11f, 0.11f, 4, true, 1.15f};
        drawHeldHeap(g, at, h);
        w.hand = toWorld({0.33f, -0.34f, -0.88f});
        return;
    }
    // Bara händerna: en potatis i taget.
    Vector3 base = toWorld({0.23f, -0.27f + bob, -0.5f});
    w.hand = base;
    for (int i = 0; i < n; i++) {
        float yaw = 0.5f + i * 1.3f;
        Matrix local = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(0, i * 0.038f, 0));
        Matrix world = MatrixMultiply(MatrixMultiply(local, basis), MatrixTranslate(base.x, base.y, base.z));
        drawItem(g.carried[i], world, 0.85f);
    }
}

void worldDrawLabels(World& w, const Game& g, const Camera3D& cam, int sw, int sh) {
    const Content& c = content();
