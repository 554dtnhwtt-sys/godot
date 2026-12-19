#include "assets.h"

#include <cstdlib>
#include <cstring>
#include <map>

#include "app/embedded.h"
#include "core/content.h"
#include "raymath.h"
#include "rlgl.h"

namespace assets {

Font body{}, bold{}, title{};
Shader lit{};
Material litMat{}, unlitMat{};
Mesh cube{}, cylinder{}, cone{}, sphere{}, arrow{};

static std::map<std::string, ModelInfo> models;
static ModelInfo missing;
static Texture2D colormap{};
static int locViewPos = -1, locFogColor = -1, locFogRange = -1, locSunDir = -1, locSunColor = -1,
           locAmbSky = -1, locAmbGround = -1;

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
    unsigned char* d = (unsigned char*)RL_MALLOC(f->size);
    std::memcpy(d, f->data, f->size);
    *dataSize = (int)f->size;
    return d;
}

void install() { SetLoadFileDataCallback(loadEmbedded); }

// ------------------------------------------------------------ shader
#if defined(PLATFORM_WEB)
#define GLSL_VS "#version 100\nattribute vec3 vertexPosition; attribute vec2 vertexTexCoord; attribute vec3 vertexNormal; attribute vec4 vertexColor;\nvarying vec3 fragPos; varying vec2 fragTexCoord; varying vec3 fragNormal; varying vec4 fragColor;\n"
#define GLSL_FS "#version 100\nprecision mediump float;\nvarying vec3 fragPos; varying vec2 fragTexCoord; varying vec3 fragNormal; varying vec4 fragColor;\n#define TEX texture2D\n#define OUT gl_FragColor\n"
#else
#define GLSL_VS "#version 330\nin vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal; in vec4 vertexColor;\nout vec3 fragPos; out vec2 fragTexCoord; out vec3 fragNormal; out vec4 fragColor;\n"
#define GLSL_FS "#version 330\nin vec3 fragPos; in vec2 fragTexCoord; in vec3 fragNormal; in vec4 fragColor;\nout vec4 finalColor;\n#define TEX texture\n#define OUT finalColor\n"
#endif

static const char* VS = GLSL_VS
    "uniform mat4 mvp; uniform mat4 matModel; uniform mat4 matNormal;\n"
    "void main() {\n"
    "  fragPos = vec3(matModel * vec4(vertexPosition, 1.0));\n"
    "  fragTexCoord = vertexTexCoord;\n"
    "  fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));\n"
    "  fragColor = vertexColor;\n"
    "  gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
    "}\n";

static const char* FS = GLSL_FS
    "uniform sampler2D texture0; uniform vec4 colDiffuse;\n"
    "uniform vec3 sunDir; uniform vec3 sunColor; uniform vec3 ambSky; uniform vec3 ambGround;\n"
    "uniform vec3 viewPos; uniform vec3 fogColor; uniform vec2 fogRange;\n"
    "void main() {\n"
    "  vec4 t = TEX(texture0, fragTexCoord) * colDiffuse * fragColor;\n"
    "  vec3 n = normalize(fragNormal);\n"
    "  float d = max(dot(n, -sunDir), 0.0);\n"
    "  vec3 light = mix(ambGround, ambSky, n.y * 0.5 + 0.5) + sunColor * d;\n"
    "  vec3 c = t.rgb * light;\n"
    "  float f = clamp((length(viewPos - fragPos) - fogRange.x) / (fogRange.y - fogRange.x), 0.0, 1.0);\n"
    "  OUT = vec4(mix(c, fogColor, f * f), t.a);\n"
    "}\n";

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
        TraceLog(LOG_DEBUG, "ASSETS: %s storlek %.2f %.2f %.2f", name.c_str(), mi.size.x, mi.size.y, mi.size.z);
        mi.model.transform = MatrixTranslate(-c.x, -c.y, -c.z);
        for (int i = 0; i < mi.model.materialCount; i++) {
            Material& m = mi.model.materials[i];
            Texture2D& t = m.maps[MATERIAL_MAP_DIFFUSE].texture;
            // Alla Kenney-modeller delar samma färgkarta: använd en enda textur.
            if (t.id != 0 && t.id != rlGetTextureIdDefault() && t.id != colormap.id) UnloadTexture(t);
            t = colormap;
            m.shader = lit;
        }
    } else {
        TraceLog(LOG_WARNING, "ASSETS: kunde inte ladda %s", path.c_str());
    }
    models[name] = mi;
}

const ModelInfo& model(const std::string& name) {
    auto it = models.find(name);
    return it == models.end() ? missing : it->second;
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
    else SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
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
    body = loadFont("fonts/AlegreyaSans-Regular.ttf", 48);
    bold = loadFont("fonts/AlegreyaSans-Bold.ttf", 48);
    title = loadFont("fonts/Cinzel-Bold.ttf", 96);

    lit = LoadShaderFromMemory(VS, FS);
    locViewPos = GetShaderLocation(lit, "viewPos");
    locFogColor = GetShaderLocation(lit, "fogColor");
    locFogRange = GetShaderLocation(lit, "fogRange");
    locSunDir = GetShaderLocation(lit, "sunDir");
    locSunColor = GetShaderLocation(lit, "sunColor");
    locAmbSky = GetShaderLocation(lit, "ambSky");
    locAmbGround = GetShaderLocation(lit, "ambGround");

    litMat = LoadMaterialDefault();
    litMat.shader = lit;
    unlitMat = LoadMaterialDefault();

    cube = GenMeshCube(1, 1, 1);
    cylinder = GenMeshCylinder(0.5f, 1.0f, 10);
    cone = GenMeshCone(1.0f, 1.0f, 14);
    sphere = GenMeshSphere(0.5f, 8, 10);
    arrow = genArrow();

    Image img = LoadImage("models/Textures/colormap.png");
    colormap = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(colormap, TEXTURE_FILTER_POINT);

    const sk::Content& c = sk::content();
    for (auto& m : c.allModels()) loadModel(m);
    for (const char* m : {"warning-traffic", "box-large", "box-long", "cone"}) loadModel(m);
}

void unload() {
    for (auto& kv : models)
        if (kv.second.ok) {
            // Den delade texturen laddas ur för sig.
            for (int i = 0; i < kv.second.model.materialCount; i++) {
                kv.second.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
                kv.second.model.materials[i].shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()};
            }
            UnloadModel(kv.second.model);
        }
    models.clear();
    UnloadTexture(colormap);
    UnloadShader(lit);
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
void setLighting(Vector3 viewPos, Color sky, float fogNear, float fogFar, float sun) {
    float vp[3] = {viewPos.x, viewPos.y, viewPos.z};
    float fc[3] = {sky.r / 255.0f, sky.g / 255.0f, sky.b / 255.0f};
    float fr[2] = {fogNear, fogFar};
    Vector3 sd = Vector3Normalize({-0.45f, -1.0f, -0.3f});
    float sdir[3] = {sd.x, sd.y, sd.z};
    // `sun` går från 0 (smog) till 1 (klar himmel).
    float scol[3] = {0.45f + 0.40f * sun, 0.42f + 0.38f * sun, 0.40f + 0.28f * sun};
    float asky[3] = {0.48f + 0.04f * sun, 0.48f + 0.08f * sun, 0.50f + 0.14f * sun};
    float agr[3] = {0.34f, 0.31f, 0.28f};
    SetShaderValue(lit, locViewPos, vp, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, locFogColor, fc, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, locFogRange, fr, SHADER_UNIFORM_VEC2);
    SetShaderValue(lit, locSunDir, sdir, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, locSunColor, scol, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, locAmbSky, asky, SHADER_UNIFORM_VEC3);
    SetShaderValue(lit, locAmbGround, agr, SHADER_UNIFORM_VEC3);
}

void drawMesh(const Mesh& m, Matrix world, Color c, bool isLit) {
    Material& mat = isLit ? litMat : unlitMat;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = c;
    DrawMesh(m, mat, world);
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
    const Model& m = mi.model;
    Matrix full = MatrixMultiply(m.transform, world);
    for (int i = 0; i < m.meshCount; i++) {
        Material& mat = m.materials[m.meshMaterial[i]];
        Color orig = mat.maps[MATERIAL_MAP_DIFFUSE].color;
        Color c = {(unsigned char)(orig.r * tint.r / 255), (unsigned char)(orig.g * tint.g / 255),
                   (unsigned char)(orig.b * tint.b / 255), (unsigned char)(orig.a * tint.a / 255)};
        mat.maps[MATERIAL_MAP_DIFFUSE].color = c;
        DrawMesh(m.meshes[i], mat, full);
        mat.maps[MATERIAL_MAP_DIFFUSE].color = orig;
    }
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
