#include "assets.h"

#include "app/farm.h"
#include "app/pile.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

#include "app/embedded.h"
#include "core/content.h"
#include "raymath.h"
#include "rlgl.h"

// raylib bygger in sinfl (deflate) när SUPPORT_COMPRESSION_API är på.
extern "C" int sinflate(void* out, int cap, const void* in, int size);

namespace assets {

Font body{}, bold{}, title{};
Material unlitMat{};
Mesh cube{}, cylinder{}, cone{}, sphere{}, arrow{};

static std::map<std::string, ModelInfo> models;
static std::map<std::string, ModelInfo> envModels;
static std::map<std::string, Texture2D> textures;
static ModelInfo missing;
static Texture2D colormap{};
static const gfx::MatParams plainMat;

// ------------------------------------------------------------ filer ur binären
static const emb::File* findFile(const char* path) {
    for (int i = 0; i < emb::fileCount; i++)
        if (std::strcmp(emb::files[i].path, path) == 0) return &emb::files[i];
    return nullptr;
}

static unsigned char* loadEmbedded(const char* fileName, int* dataSize) {
    // raylib frigör datan själv, så vi ger en kopia.
    if (fileName[0] == '.' && fileName[1] == '/') fileName += 2; // glTF-laddaren lägger till "./"
    const emb::File* f = findFile(fileName);
    if (!f) {
        TraceLog(LOG_WARNING, "ASSETS: %s finns inte inbäddad", fileName);
        *dataSize = 0;
        return nullptr;
    }
    if (f->rawSize > 0) {
        unsigned char* d = (unsigned char*)RL_MALLOC(f->rawSize);
        int n = sinflate(d, (int)f->rawSize, f->data, (int)f->size);
        if (n != (int)f->rawSize) TraceLog(LOG_WARNING, "ASSETS: %s packades upp fel (%d av %u)", fileName, n, f->rawSize);
        *dataSize = n;
        return d;
    }
    unsigned char* d = (unsigned char*)RL_MALLOC(f->size);
    std::memcpy(d, f->data, f->size);
    *dataSize = (int)f->size;
    return d;
}

void install() { SetLoadFileDataCallback(loadEmbedded); }

// ------------------------------------------------------------ texturer
// Mipnivåerna får mer täckande alfa, så att löv och gräs inte tunnas ut på håll.
static void keepCoverage(Image& img, float cut) {
    if (img.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 || img.mipmaps < 2) return;
    unsigned char* p = (unsigned char*)img.data;
    int w = img.width, h = img.height;
    auto coverage = [&](unsigned char* d, int n, float s) {
        int c = 0;
        for (int i = 0; i < n; i++) c += d[i * 4 + 3] * s > cut * 255.0f;
        return (float)c / n;
    };
    float target = coverage(p, w * h, 1.0f);
    unsigned char* level = p + (size_t)w * h * 4;
    for (int m = 1; m < img.mipmaps; m++) {
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
        int n = w * h;
        float lo = 1.0f, hi = 4.0f;
        for (int k = 0; k < 10; k++) {
            float mid = (lo + hi) * 0.5f;
            if (coverage(level, n, mid) < target) lo = mid;
            else hi = mid;
        }
        for (int i = 0; i < n; i++) level[i * 4 + 3] = (unsigned char)std::min(255.0f, level[i * 4 + 3] * hi);
        level += (size_t)n * 4;
    }
}

// Factory Kit har blålila metall som inte passar ihop med huset och skogen.
// De grå-blå tonerna görs om till varm, beige-grå stålplåt med samma ljushet.
// Mättade färger (orange, röd, grön, klarblå) lämnas som de är.
static void warmMetal(Image& img) {
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color* px = (Color*)img.data;
    for (int i = 0; i < img.width * img.height; i++) {
        Color& c = px[i];
        int mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b));
        if (mx < 20 || c.b < c.r || c.b < c.g) continue;
        float sat = (mx - mn) / (float)mx;
        if (sat > 0.48f || (c.b > 200 && sat > 0.4f)) continue;
        float lum = 0.3f * c.r + 0.55f * c.g + 0.15f * c.b;
        lum = 18.0f + lum * 0.98f;
        c.r = (unsigned char)std::min(255.0f, lum * 1.07f);
        c.g = (unsigned char)std::min(255.0f, lum * 1.0f);
        c.b = (unsigned char)std::min(255.0f, lum * 0.86f);
    }
}

static Texture2D texture(const std::string& file, bool alphaTest) {
    auto it = textures.find(file);
    if (it != textures.end()) return it->second;
    Image img = LoadImage(("env/tex/" + file).c_str());
    Texture2D t{};
    if (img.data) {
        ImageMipmaps(&img);
        if (alphaTest) keepCoverage(img, 0.45f);
        t = LoadTextureFromImage(img);
        SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
        SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_8X); // behåller mipmaps, skarpare snett från sidan
        SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
        UnloadImage(img);
    }
    textures[file] = t;
    return t;
}

// ------------------------------------------------------------ modeller
static void loadModel(const std::string& name) {
    if (models.count(name)) return;
    ModelInfo mi;
    std::string path = "models/" + name + ".glb";
    mi.model = LoadModel(path.c_str());
    mi.ok = mi.model.meshCount > 0;
    if (mi.ok) {
        BoundingBox b = GetModelBoundingBox(mi.model);
        Vector3 c = {(b.min.x + b.max.x) * 0.5f, b.min.y, (b.min.z + b.max.z) * 0.5f};
        mi.size = Vector3Subtract(b.max, b.min);
        mi.model.transform = MatrixTranslate(-c.x, -c.y, -c.z);
        for (int i = 0; i < mi.model.materialCount; i++) {
            Texture2D& t = mi.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture;
            // Alla Kenney-modeller i Factory Kit delar samma färgkarta.
            if (t.id != 0 && t.id != rlGetTextureIdDefault() && t.id != colormap.id) UnloadTexture(t);
            t = colormap;
        }
        mi.mats.assign(mi.model.materialCount, plainMat);
    } else {
        TraceLog(LOG_WARNING, "ASSETS: kunde inte ladda %s", path.c_str());
    }
    models[name] = mi;
}

const ModelInfo& model(const std::string& name) {
    auto it = models.find(name);
    return it == models.end() ? missing : it->second;
}

const ModelInfo& env(const std::string& name) {
    auto it = envModels.find(name);
    if (it == envModels.end()) {
        TraceLog(LOG_WARNING, "ASSETS: miljömodellen %s finns inte", name.c_str());
        return missing;
    }
    return it->second;
}

void registerEnv(const std::string& name, const ModelInfo& mi) {
    envModels[name] = mi; // namnen är unika, så inget skrivs över
}

// Hur ett material ska ritas, utifrån texturen och vilken sorts modell det är.
static gfx::MatParams envParams(const std::string& model, const std::string& tex, bool mask, float height) {
    gfx::MatParams p;
    p.windHeight = std::max(0.1f, height);
    auto has = [&](const char* s) { return tex.find(s) != std::string::npos; };
    auto isModel = [&](const char* s) { return model.find(s) != std::string::npos; };
    bool tree = isModel("Tree") || isModel("Pine");
    float wind = tree ? 0.22f : isModel("Bush") ? 0.08f : isModel("Grass") ? 0.09f
               : isModel("Flower") || isModel("Clover") || isModel("Plant") || isModel("Fern") ? 0.06f
               : isModel("Vine") ? 0.03f : 0.0f;
    if (has("Leaves") || has("Leaf") || has("Flowers") || has("Vine")) {
        p.kind = gfx::MAT_FOLIAGE;
        p.alphaCut = 0.45f;
        p.twoSided = true;
        p.wind = wind;
    } else if (has("Grass")) {
        p.kind = gfx::MAT_GRASS;
        p.alphaCut = 0.45f;
        p.twoSided = true;
        p.wind = wind;
        p.castShadow = false;
    } else if (has("Bark")) {
        p.wind = wind;
    } else if (mask && has(".png")) {
        p.alphaCut = 0.45f;
        p.twoSided = true;
    }
    return p;
}

static void loadEnv() {
    int size = 0;
    unsigned char* data = LoadFileData("env/models.txt", &size);
    if (!data) return;
    std::string text((const char*)data, (size_t)size);
    UnloadFileData(data);
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line);
        std::string name, spec;
        ls >> name;
        ModelInfo mi;
        mi.model = LoadModel(("env/" + name + ".glb").c_str());
        mi.ok = mi.model.meshCount > 0;
        if (!mi.ok) {
            TraceLog(LOG_WARNING, "ASSETS: kunde inte ladda %s", name.c_str());
            envModels[name] = mi;
            continue;
        }
        BoundingBox b = GetModelBoundingBox(mi.model);
        mi.min = b.min;
        mi.size = Vector3Subtract(b.max, b.min);
        mi.mats.assign(mi.model.materialCount, plainMat);
        int m = 1; // raylibs material 0 är standardmaterialet
        while (ls >> spec) {
            size_t colon = spec.find(':');
            std::string tex = spec.substr(0, colon);
            bool mask = colon != std::string::npos && spec.substr(colon + 1) == "mask";
            if (m < mi.model.materialCount) {
                gfx::MatParams p = envParams(name, tex, mask, b.max.y);
                Material& mat = mi.model.materials[m];
                Texture2D& t = mat.maps[MATERIAL_MAP_DIFFUSE].texture;
                if (t.id != 0 && t.id != rlGetTextureIdDefault()) UnloadTexture(t);
                t = tex == "-" ? Texture2D{rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8}
                               : texture(tex, p.alphaCut > 0);
                mi.mats[m] = p;
            }
            m++;
        }
        envModels[name] = mi;
    }
}

// ------------------------------------------------------------ typsnitt
static Font loadFont(const char* path, int size) {
    // ASCII och de svenska bokstäverna.
    static const char* extra = "åäöÅÄÖéÉüÜ–—·…×•°";
    int count = 0;
    int* extraCps = LoadCodepoints(extra, &count);
    int total = 95 + count;
    int* cps = (int*)RL_MALLOC(sizeof(int) * total);
    for (int i = 0; i < 95; i++) cps[i] = 32 + i;
    for (int i = 0; i < count; i++) cps[95 + i] = extraCps[i];
    UnloadCodepoints(extraCps);
    int dataSize = 0;
    unsigned char* data = LoadFileData(path, &dataSize);
    Font f = LoadFontFromMemory(".ttf", data, dataSize, size, cps, total);
    UnloadFileData(data);
    RL_FREE(cps);
    if (f.texture.id == 0) f = GetFontDefault();
    else {
        // Typsnitten laddas stora och får mipmaps: skarpa när de förstoras på
        // en tät skärm och utan flimmer när de ritas små.
        GenTextureMipmaps(&f.texture);
        SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
    }
    return f;
}

// En platt pil på marken som pekar mot +z (spetsen i z = 1).
static Mesh genArrow() {
    Mesh m{};
    const float v[] = {0, 0, 1,  -0.8f, 0, 0,  0.8f, 0, 0,   -0.3f, 0, 0,  -0.3f, 0, -0.8f,  0.3f, 0, -0.8f,
                       -0.3f, 0, 0,  0.3f, 0, -0.8f,  0.3f, 0, 0};
    m.vertexCount = 9;
    m.triangleCount = 3;
    m.vertices = (float*)RL_MALLOC(sizeof v);
    std::memcpy(m.vertices, v, sizeof v);
    m.normals = (float*)RL_CALLOC(27, sizeof(float));
    m.texcoords = (float*)RL_CALLOC(18, sizeof(float));
    for (int i = 0; i < 9; i++) m.normals[i * 3 + 1] = 1.0f;
    UploadMesh(&m, false);
    return m;
}

void load() {
    body = loadFont("fonts/AlegreyaSans-Regular.ttf", 72);
    bold = loadFont("fonts/AlegreyaSans-Bold.ttf", 72);
    title = loadFont("fonts/Cinzel-Bold.ttf", 144);

    gfx::init();
    unlitMat = LoadMaterialDefault();

    cube = GenMeshCube(1, 1, 1);
    cylinder = GenMeshCylinder(0.5f, 1.0f, 16);
    cone = GenMeshCone(1.0f, 1.0f, 18);
    sphere = GenMeshSphere(0.5f, 10, 12);
    arrow = genArrow();

    Image img = LoadImage("models/Textures/colormap.png");
    warmMetal(img);
    colormap = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(colormap, TEXTURE_FILTER_POINT);

    const sk::Content& c = sk::content();
    for (auto& m : c.allModels()) loadModel(m);
    for (const char* m : {"warning-traffic", "box-large", "box-long", "cone"}) loadModel(m);
    for (int i = 0; i < PILE_FACTORY_DECOR_COUNT; i++) loadModel(PILE_FACTORY_DECOR[i]);
    loadEnv();
    farm::load(); // efter typsnitten: skylten ritas med dem
}

static void unloadShared(Model& m) {
    // Delade texturer laddas ur för sig, och shadern hör till gfx.
    for (int i = 0; i < m.materialCount; i++) {
        m.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
        m.materials[i].shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()};
    }
    UnloadModel(m);
}

void unload() {
    for (auto& kv : models)
        if (kv.second.ok) unloadShared(kv.second.model);
    for (auto& kv : envModels)
        if (kv.second.ok) unloadShared(kv.second.model);
    models.clear();
    envModels.clear();
    farm::unload();
    for (auto& kv : textures) UnloadTexture(kv.second);
    textures.clear();
    UnloadTexture(colormap);
    gfx::shutdown();
    UnloadMesh(cube);
    UnloadMesh(cylinder);
    UnloadMesh(cone);
    UnloadMesh(sphere);
    UnloadMesh(arrow);
    UnloadFont(body);
    UnloadFont(bold);
    UnloadFont(title);
}

// ------------------------------------------------------------ ritning
void drawMesh(const Mesh& m, Matrix world, Color c, bool isLit) {
    if (isLit) {
        gfx::drawMesh(m, Texture2D{}, c, world, plainMat);
        return;
    }
    if (gfx::shadowPass()) return;
    unlitMat.maps[MATERIAL_MAP_DIFFUSE].color = c;
    DrawMesh(m, unlitMat, world);
}

void drawBox(Vector3 center, Vector3 size, Color c, float yawDeg, bool isLit) {
    Matrix w = MatrixMultiply(MatrixMultiply(MatrixScale(size.x, size.y, size.z), MatrixRotateY(yawDeg * DEG2RAD)),
                              MatrixTranslate(center.x, center.y, center.z));
    drawMesh(cube, w, c, isLit);
}

void drawModel(const ModelInfo& mi, Matrix world, Color tint) {
    if (!mi.ok) {
        drawMesh(cube, MatrixMultiply(MatrixMultiply(MatrixScale(0.5f, 0.5f, 0.5f), MatrixTranslate(0, 0.25f, 0)), world),
                 MAGENTA);
        return;
    }
    gfx::drawModel(mi.model, mi.mats, world, tint);
}

// ------------------------------------------------------------ text
void text(const Font& f, const char* s, float x, float y, float size, Color c) {
    DrawTextEx(f, s, {x, y}, size, size * 0.02f, c);
}

Vector2 measure(const Font& f, const char* s, float size) { return MeasureTextEx(f, s, size, size * 0.02f); }

void textCentered(const Font& f, const char* s, float cx, float y, float size, Color c) {
    Vector2 m = measure(f, s, size);
    text(f, s, cx - m.x * 0.5f, y, size, c);
}

} // namespace assets
