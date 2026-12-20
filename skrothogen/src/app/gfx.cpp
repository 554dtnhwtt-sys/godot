#include "gfx.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <string>

#include "raymath.h"
#include "rlgl.h"

namespace gfx {
namespace {

// ------------------------------------------------------------ shaders
#if defined(PLATFORM_WEB)
const char* HEAD = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";
#else
const char* HEAD = "#version 330\n";
#endif

// Ljus, skuggor, dimma och tonmappning, gemensamt för alla 3D-shaders.
const char* LIGHT = R"(
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 skyColor;
uniform vec3 groundColor;
uniform vec3 horizonColor;
uniform vec3 zenithColor;
uniform float fogDensity;
uniform float exposure;
uniform float saturation;
uniform vec3 viewPos;
uniform sampler2D shadowMap;
uniform float shadowTexel;

vec3 toLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }

float shadowAt(vec4 lp, vec3 n) {
    vec3 p = lp.xyz / lp.w * 0.5 + 0.5;
    if (p.x < 0.002 || p.x > 0.998 || p.y < 0.002 || p.y > 0.998 || p.z > 0.999) return 1.0;
    float ndl = clamp(dot(n, sunDir), 0.0, 1.0);
    float bias = 0.00025 + 0.0006 * (1.0 - ndl);
    float sum = 0.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            float d = texture(shadowMap, p.xy + vec2(float(x), float(y)) * shadowTexel * 1.3).r;
            sum += (p.z - bias > d) ? 0.0 : 1.0;
        }
    vec2 e = min(p.xy, 1.0 - p.xy);
    return mix(1.0, sum / 9.0, smoothstep(0.0, 0.08, min(e.x, e.y)));
}

vec3 shade(vec3 albedo, vec3 n, vec3 pos, float ao, int kind, float sh) {
    float ndl = dot(n, sunDir);
    float diff = kind == 0 ? max(ndl, 0.0) : clamp(ndl * 0.55 + 0.45, 0.0, 1.0);
    vec3 amb = mix(groundColor, skyColor, n.y * 0.5 + 0.5) * ao;
    vec3 v = normalize(viewPos - pos);
    vec3 col = albedo * (amb + sunColor * diff * sh * mix(1.0, ao, 0.6));
    if (kind != 0) {
        float back = pow(clamp(dot(-v, sunDir), 0.0, 1.0), 3.0);
        col += albedo * sunColor * back * 0.45 * sh;
    } else {
        vec3 hv = normalize(v + sunDir);
        col += sunColor * pow(max(dot(n, hv), 0.0), 40.0) * 0.035 * sh;
    }
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0);
    col += skyColor * rim * 0.1 * ao;
    return col;
}

vec3 fogTint(vec3 dir) {
    float s = pow(max(dot(dir, sunDir), 0.0), 6.0);
    return horizonColor + sunColor * s * 0.12;
}

vec3 applyFog(vec3 col, vec3 pos) {
    vec3 d = pos - viewPos;
    float dist = length(d);
    float f = 1.0 - exp(-dist * fogDensity);
    return mix(col, fogTint(d / max(dist, 0.001)), f);
}

vec3 finish(vec3 c) {
    c *= exposure;
    c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    c = pow(c, vec3(1.0 / 2.2));
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    return clamp(mix(vec3(l), c, saturation), 0.0, 1.0);
}
)";

// Vertexshader för föremål. INSTANCED: läser position, vridning och storlek per
// instans. Vinden böjer toppen mer än foten.
const char* VS_OBJECT = R"(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
#ifdef INSTANCED
layout(location = 10) in vec4 instA;
layout(location = 11) in vec4 instB;
#endif
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 matView;
uniform mat4 matProjection;
uniform float time;
uniform float windAmt;
uniform float windHeight;
uniform vec2 windDir;
uniform float clean;
uniform float pileRadius;
uniform float lush;
uniform int kind;
out vec3 vPos;
out vec3 vNormal;
out vec2 vUV;
out vec4 vColor;
out float vLush;
out float vTint;

// Potatisberget: nära kameran ritas varje potatis för sig, och berget (som
// texturerad yta) sjunker undan. Längre bort krymper potatisarna in i ytan och
// texturen tar över. Samma mått finns i pile.cpp.
const float NEAR_FADE0 = 32.0;
const float NEAR_FADE1 = 42.0;
const float PILE_SINK = 0.11;

// Vrider v så att (0, 1, 0) pekar längs up.
vec3 tiltTo(vec3 v, vec3 up) {
    vec3 k = vec3(up.z, 0.0, -up.x);
    float s2 = dot(k, k);
    if (s2 < 1e-6) return v;
    float c = up.y;
    return v * c + cross(k, v) + k * dot(k, v) * ((1.0 - c) / s2);
}

void main() {
    vec3 pos = vertexPosition;
    vec3 nrm = vertexNormal;
    float h = clamp(pos.y / max(windHeight, 0.01), 0.0, 1.0);
    float phase = 0.0;
    vLush = lush;
    vTint = 0.5;
#ifdef INSTANCED
    float c = cos(instA.w);
    float s = sin(instA.w);
    float grow = 1.0;
    if (instB.y > 0.0 && kind != 4) {
        grow = smoothstep(instB.y, instB.y + 0.05, clean);
        if (length(instA.xz) < pileRadius) grow = 0.0;
        vLush = 1.0;
    }
    vec3 lp = vec3(c * pos.x + s * pos.z, pos.y, -s * pos.x + c * pos.z);
    nrm = vec3(c * nrm.x + s * nrm.z, nrm.y, -s * nrm.x + c * nrm.z);
    float sc = instB.x * grow;
    if (kind == 4) {
        // En potatis i berget: lutar efter ytan (normalens x och z ligger i
        // instB.y och instB.z) och krymper in i ytan på avstånd.
        vec3 up = vec3(instB.y, sqrt(max(0.0, 1.0 - dot(instB.yz, instB.yz))), instB.z);
        // Skugga från grannarna: heltalsdelen av instB.w (0-15) säger hur
        // djupt den ligger, och undersidan ligger an mot potatisarna under.
        // Långt bort är skuggorna mellan potatisarna mindre än en pixel, så
        // de tonas bort.
        float dist = distance(viewPos, instA.xyz);
        vLush = (1.0 - floor(instB.w) / 15.0 * 0.8) * mix(0.55, 1.0, smoothstep(-0.7, 0.4, nrm.y));
        vLush = mix(vLush, 1.0, smoothstep(8.0, 30.0, dist) * 0.6);
        lp = tiltTo(lp, up);
        nrm = tiltTo(nrm, up);
        sc *= 1.0 - smoothstep(NEAR_FADE0, NEAR_FADE1, dist);
    }
    vec3 wp = instA.xyz + lp * sc;
    phase = instB.z;
    vTint = kind == 4 ? fract(instB.w) : instB.w;
#else
    vec3 wp = (matModel * vec4(pos, 1.0)).xyz;
    nrm = normalize((matNormal * vec4(nrm, 0.0)).xyz);
    if (kind == 3) {
        // Nära ligger ytan under de ritade lagren och syns bara i springorna,
        // som potatisar längre in i högen (mörkare).
        float dist = distance(viewPos, wp);
        float nearF = 1.0 - smoothstep(NEAR_FADE0, NEAR_FADE1, dist);
        wp.y -= PILE_SINK * nearF;
        // Hur mörk ytan är: mörkast nära, där springorna är stora.
        vTint = nearF * (1.0 - 0.85 * smoothstep(4.0, 24.0, dist));
    }
#endif
    if (windAmt > 0.0) {
        float t = time;
        float sway = sin(t * 1.4 + dot(wp.xz, vec2(0.21, 0.13)) + phase) * 0.6
                   + sin(t * 2.9 + wp.x * 0.5 + phase * 1.7) * 0.25;
        float gust = 0.65 + 0.35 * sin(t * 0.33 + wp.x * 0.03 + wp.z * 0.02);
        vec3 off = vec3(windDir.x, 0.0, windDir.y) * sway * gust;
        if (kind == 1) off += vec3(sin(t * 5.7 + wp.y * 3.1 + phase), 0.4 * sin(t * 4.9 + wp.x * 2.3),
                                   cos(t * 6.3 + wp.z * 2.9)) * 0.12;
        wp += off * windAmt * h * h;
    }
    vPos = wp;
    vNormal = nrm;
    vUV = vertexTexCoord;
    vColor = vertexColor;
    gl_Position = matProjection * matView * vec4(wp, 1.0);
}
)";

const char* FS_OBJECT = R"(
in vec3 vPos;
in vec3 vNormal;
in vec2 vUV;
in vec4 vColor;
in float vLush;
in float vTint;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float alphaCut;
uniform int kind;
uniform mat4 lightVP;

void main() {
    vec4 base = texture(texture0, vUV) * colDiffuse;
    if (alphaCut > 0.0 && base.a < alphaCut) discard;
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    if (kind == 3) {
        // Relief från höjdkartan i alfa (i meter), utan tangenter: ytans
        // lutning räknas fram ur skärmderivator.
        float hgt = base.a * 0.08;
        vec3 dpdx = dFdx(vPos), dpdy = dFdy(vPos);
        float dhx = dFdx(hgt), dhy = dFdy(hgt);
        vec3 r1 = cross(dpdy, n), r2 = cross(n, dpdx);
        float det = dot(dpdx, r1);
        vec3 grad = sign(det) * (dhx * r1 + dhy * r2);
        n = normalize(abs(det) * n - grad);
    }
    vec3 albedo = toLinear(base.rgb);
    float ao = mix(0.4, 1.0, dot(vColor.rgb, vec3(0.3333)));
    if (kind == 3) {
        albedo *= mix(vec3(0.84, 0.78, 0.7), vec3(0.42, 0.38, 0.33), vTint);
        // På avstånd blandas springorna och skuggorna i texturen ihop och
        // berget blir mörkt som jord. Där tar de enskilda potatisarna slut,
        // så ytan lyfts mot deras gyllene ton.
        float far = smoothstep(6.0, 30.0, length(vPos - viewPos));
        albedo *= mix(vec3(1.0), vec3(1.55, 1.5, 1.38), far);
    }
    if (kind == 4) {
        // Varje potatis har sin egen nyans: de flesta gyllenbruna, några
        // rödaktiga, några ljusare och gula, och några jordiga.
        albedo *= mix(vec3(0.6, 0.56, 0.5), vec3(0.98, 0.9, 0.78), fract(vTint * 7.31));
        float hue = fract(vTint * 3.17);
        if (hue < 0.16) albedo *= vec3(1.08, 0.84, 0.74);
        else if (hue > 0.86) albedo *= vec3(1.05, 1.03, 0.8);
        albedo = mix(albedo, vec3(0.07, 0.05, 0.03), smoothstep(0.2, 0.0, vTint) * 0.55);
        // Som ytan under: på avstånd lyfts potatisarna, annars blir berget en mörk hög.
        albedo *= mix(1.0, 1.7, smoothstep(8.0, 32.0, length(vPos - viewPos)));
    }
    if (kind == 1 || kind == 2) {
        albedo *= mix(vec3(0.8, 0.9, 0.78), vec3(1.12, 1.06, 0.9), vTint);
        float l = dot(albedo, vec3(0.3, 0.59, 0.11));
        albedo = mix(vec3(l * 1.25, l * 1.0, l * 0.5), albedo, vLush);
    }
    float sh = shadowAt(lightVP * vec4(vPos + n * 0.05, 1.0), n);
    if (kind == 4) {
        ao *= vLush;
        sh *= vLush;
    }
    // På avstånd blir skuggkartan för grov för enskilda potatisar och ger
    // mörka prickar över berget; där får skuggan ge med sig.
    if (kind >= 3) sh = mix(sh, 1.0, 0.75 * smoothstep(10.0, 32.0, length(vPos - viewPos)));
    vec3 col = shade(albedo, n, vPos, ao, kind >= 3 ? 0 : kind, sh);
    // Potatisarna lyser upp varandra: ljuset studsar varmt mellan dem, så att
    // skuggsidan av berget inte blir svart.
    // Ståndet ser berget från skuggsidan, så studsljuset får vara starkt.
    if (kind >= 3) col += albedo * (skyColor * 0.4 + vec3(0.72, 0.5, 0.24)) * ao * (1.0 - 0.75 * sh);
    col = applyFog(col, vPos);
    finalColor = vec4(finish(col), (alphaCut > 0.0 || kind >= 3) ? 1.0 : base.a);
}
)";

const char* FS_DEPTH = R"(
in vec2 vUV;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float alphaCut;
void main() {
    if (alphaCut > 0.0 && texture(texture0, vUV).a * colDiffuse.a < alphaCut) discard;
    finalColor = vec4(1.0);
}
)";

const char* VS_GROUND = R"(
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
out vec3 vPos;
out vec3 vNormal;
out vec4 vColor;
void main() {
    vec3 wp = (matModel * vec4(vertexPosition, 1.0)).xyz;
    vPos = wp;
    vNormal = vertexNormal;
    vColor = vertexColor;
    gl_Position = matProjection * matView * vec4(wp, 1.0);
}
)";

// Marken: gräs överallt, och en karta (groundMap) som säger var det är
// upptrampad jord (r), grus (g), potatisåker (b) och vete (a).
const char* FS_GROUND = R"(
in vec3 vPos;
in vec3 vNormal;
in vec4 vColor;
out vec4 finalColor;
uniform sampler2D noiseTex;
uniform sampler2D groundMap;
uniform vec4 groundRect;
uniform float lush;
uniform float pileRadius;
uniform float time;
uniform vec2 windDir;
uniform mat4 lightVP;

void main() {
    vec2 xz = vPos.xz;
    vec2 guv = (xz - groundRect.xy) * groundRect.zw;
    vec4 gm = texture(groundMap, guv);
    if (groundRect.z <= 0.0 || guv.x < 0.0 || guv.y < 0.0 || guv.x > 1.0 || guv.y > 1.0) gm = vec4(0.0);
    vec4 nb = texture(noiseTex, xz * 0.031);
    vec4 nm = texture(noiseTex, xz * 0.13);
    vec4 nf = texture(noiseTex, xz * 0.9);
    vec4 nx = texture(noiseTex, xz * 3.1);
    float dist = length(vPos - viewPos);
    vec3 n = normalize(vNormal);
    vec2 bump = vec2(0.0);

    // Gräs: somrigt, med torrare fläckar och mörkare klöver.
    vec3 grass = mix(vec3(0.19, 0.31, 0.11), vec3(0.27, 0.37, 0.13), nm.g);
    grass = mix(grass, vec3(0.4, 0.41, 0.22), smoothstep(0.62, 0.85, nb.a) * 0.3);
    grass = mix(grass, vec3(0.14, 0.27, 0.09), smoothstep(0.6, 0.8, nm.b) * 0.4);
    grass *= 0.86 + 0.28 * nf.b;
    grass *= 0.93 + 0.14 * nx.g;
    // Nära kameran: små fläckar av mörkare och ljusare strån.
    vec4 nt = texture(noiseTex, xz * 8.3 + vec2(0.37, 0.71));
    grass *= mix(1.0, 0.8 + 0.4 * nt.r, clamp(1.0 - dist / 25.0, 0.0, 1.0));
    grass = mix(vec3(dot(grass, vec3(0.3, 0.59, 0.11))), grass, 0.8);
    vec3 dead = mix(vec3(0.46, 0.42, 0.27), vec3(0.38, 0.35, 0.24), nm.g) * (0.88 + 0.24 * nf.b);
    vec3 albedo = mix(dead, grass, lush);

    // Upptrampad jord, med lite gräs kvar i kanten.
    float worn = smoothstep(0.15, 0.75, gm.r + (nf.b - 0.5) * 0.35 + (nm.r - 0.5) * 0.2);
    vec3 dirt = mix(vec3(0.42, 0.33, 0.24), vec3(0.32, 0.25, 0.19), nm.g);
    dirt *= (0.86 + 0.28 * nf.b) * (0.92 + 0.16 * nx.r);
    dirt = mix(dirt, vec3(0.55, 0.5, 0.43), smoothstep(0.8, 0.88, nx.b) * 0.4);
    albedo = mix(albedo, dirt, worn);

    // Grus: ljust och kornigt, med mörkare hjulspår.
    float grav = smoothstep(0.2, 0.7, gm.g + (nf.r - 0.5) * 0.3);
    vec3 gravel = mix(vec3(0.48, 0.46, 0.42), vec3(0.38, 0.36, 0.33), nm.b);
    gravel = mix(gravel, vec3(0.45, 0.41, 0.35), smoothstep(0.5, 0.8, nb.r) * 0.5);
    gravel *= 0.8 + 0.4 * nx.a;
    gravel = mix(gravel, vec3(0.28, 0.27, 0.25), smoothstep(0.75, 0.9, nx.r) * 0.5);
    gravel = mix(gravel, vec3(0.64, 0.62, 0.56), smoothstep(0.8, 0.92, nx.g) * 0.5);
    // Hjulspår och upptrampat i gruset: mörkare och jordigare.
    float track = smoothstep(0.3, 0.9, gm.r + (nf.g - 0.5) * 0.3);
    gravel = mix(gravel, vec3(0.29, 0.25, 0.2) * (0.85 + 0.3 * nx.b), track * 0.85);
    albedo = mix(albedo, gravel, grav);

    // Potatisåkern: kupade rader i nord-sydlig led med blast på kammarna.
    float field = smoothstep(0.3, 0.7, gm.b);
    if (field > 0.0) {
        float rx = xz.x / 0.75;
        float aa = clamp(1.0 - fwidth(rx) * 1.5, 0.0, 1.0);
        float ridge = 0.5 + 0.5 * cos(rx * 6.28318);
        float slope = -sin(rx * 6.28318) * aa;
        vec3 soil = mix(vec3(0.3, 0.22, 0.15), vec3(0.4, 0.3, 0.21), ridge * aa + (1.0 - aa) * 0.5);
        soil *= 0.85 + 0.3 * nf.b;
        float leaf = smoothstep(0.35, 0.75, ridge * aa + (1.0 - aa) * 0.55 + (nf.g - 0.5) * 0.5 + (nx.b - 0.5) * 0.35);
        leaf *= 0.75 + 0.25 * smoothstep(0.25, 0.6, nb.g);
        vec3 plant = mix(vec3(0.16, 0.33, 0.09), vec3(0.3, 0.47, 0.14), nx.r * 0.6 + nm.g * 0.4);
        plant *= 0.8 + 0.4 * nx.a;
        vec3 fc = mix(soil, plant, leaf);
        albedo = mix(albedo, fc, field);
        bump.x += slope * 0.55 * field * (1.0 - leaf * 0.5);
    }

    // Vete: moget gult med vindvågor och körspår var artonde meter.
    float wheat = smoothstep(0.3, 0.7, gm.a);
    if (wheat > 0.0) {
        vec2 wdir = normalize(windDir);
        float wave = texture(noiseTex, xz * 0.012 - wdir * time * 0.018).r;
        float wave2 = texture(noiseTex, xz * 0.04 - wdir * time * 0.05).g;
        vec3 wc = mix(vec3(0.66, 0.53, 0.25), vec3(0.8, 0.68, 0.38), nm.r);
        wc = mix(wc, vec3(0.55, 0.52, 0.24), smoothstep(0.6, 0.85, nb.g) * 0.4);
        wc *= 0.9 + 0.2 * nx.g;
        wc *= 0.82 + 0.36 * smoothstep(0.3, 0.75, wave * 0.7 + wave2 * 0.3);
        float tram = abs(fract(xz.x / 18.0 + 0.5) - 0.5) * 18.0;
        float lines = (1.0 - smoothstep(0.15, 0.35, abs(tram - 0.9))) * clamp(1.0 - fwidth(xz.x / 18.0) * 30.0, 0.0, 1.0);
        wc = mix(wc, vec3(0.42, 0.36, 0.22), lines * 0.6);
        albedo = mix(albedo, wc, wheat);
        bump += (vec2(nx.r, nx.g) - 0.5) * 0.25 * wheat;
    }

    // Kring berget: jord och skugga där potatisarna legat.
    float pileRing = 1.0 - smoothstep(pileRadius - 0.2, pileRadius + 2.4, length(xz));
    albedo = mix(albedo, vec3(0.28, 0.21, 0.15) * (0.85 + 0.3 * nf.b), pileRing * 0.75 * step(0.01, pileRadius));

    // Branta sluttningar blir sten.
    albedo = mix(albedo, vec3(0.42, 0.39, 0.34) * (0.8 + 0.4 * nm.g), smoothstep(0.22, 0.4, 1.0 - n.y));
    float gx = texture(noiseTex, (xz + vec2(0.15, 0.0)) * 0.9).b - nf.b;
    float gz = texture(noiseTex, (xz + vec2(0.0, 0.15)) * 0.9).b - nf.b;
    float fine = clamp(1.0 - dist / 60.0, 0.0, 1.0);
    n = normalize(n + vec3(-gx - bump.x, 0.0, -gz - bump.y) * mix(0.6, 1.2, fine));

    float sh = shadowAt(lightVP * vec4(vPos + n * 0.05, 1.0), n);
    vec3 col = shade(toLinear(albedo), n, vPos, 1.0, 0, sh);
    col = applyFog(col, vPos);
    finalColor = vec4(finish(col), 1.0);
}
)";

const char* VS_SKY = R"(
in vec3 vertexPosition;
uniform mat4 mvp;
void main() { gl_Position = mvp * vec4(vertexPosition, 1.0); }
)";

// Himlen: färgövergång, sol med gloria och moln som driver.
const char* FS_SKY = R"(
out vec4 finalColor;
uniform mat4 invVP;
uniform vec2 resolution;
uniform sampler2D noiseTex;
uniform float time;
uniform float cloudCover;
uniform vec2 windDir;
uniform float smog;

void main() {
    vec2 ndc = gl_FragCoord.xy / resolution * 2.0 - 1.0;
    vec4 a = invVP * vec4(ndc, -1.0, 1.0);
    vec4 b = invVP * vec4(ndc, 1.0, 1.0);
    vec3 dir = normalize(b.xyz / b.w - a.xyz / a.w);
    float y = dir.y;
    vec3 col = mix(horizonColor, zenithColor, pow(clamp(y, 0.0, 1.0), 0.45));
    col = mix(col, horizonColor * 0.92, clamp(-y * 4.0, 0.0, 1.0));
    float sd = max(dot(dir, sunDir), 0.0);
    col += sunColor * (pow(sd, 8.0) * 0.08 + pow(sd, 64.0) * 0.25);
    if (y > 0.0) {
        vec2 uv = dir.xz / (y + 0.12) * 0.11 + windDir * time * 0.0025;
        float n = texture(noiseTex, uv).r * 0.55 + texture(noiseTex, uv * 2.7 + 0.3).g * 0.3
                + texture(noiseTex, uv * 7.3).b * 0.15;
        float lo = 1.0 - cloudCover;
        float cov = smoothstep(lo, lo + 0.22, n);
        float thick = smoothstep(lo, 1.0, n);
        vec3 lit = horizonColor * 1.1 + sunColor * (0.22 + 0.35 * pow(sd, 4.0));
        vec3 dark = mix(skyColor, horizonColor, 0.5) * 0.85;
        col = mix(col, mix(lit, dark, thick * 0.6), cov * smoothstep(0.0, 0.2, y) * 0.95);
    }
    col += sunColor * smoothstep(0.9993, 0.9997, sd) * 6.0 * (1.0 - smog);
    finalColor = vec4(finish(col), 1.0);
}
)";

// ------------------------------------------------------------ uniformer
enum U {
    U_SUNDIR, U_SUNCOLOR, U_SKYCOLOR, U_GROUNDCOLOR, U_HORIZON, U_ZENITH, U_FOGDENSITY, U_EXPOSURE, U_SATURATION,
    U_VIEWPOS, U_SHADOWMAP, U_SHADOWTEXEL, U_LIGHTVP, U_TIME, U_CLEAN, U_LUSH, U_PILERADIUS, U_YARDHALF,
    U_WINDDIR, U_CLOUDCOVER, U_SMOG, U_NOISETEX, U_INVVP, U_RESOLUTION, U_GROUNDMAP, U_GROUNDRECT,
    U_KIND, U_ALPHACUT, U_WINDAMT, U_WINDHEIGHT, U_VIEW, U_PROJ, U_TEX0, U_COLDIFFUSE,
    U_COUNT
};
const char* U_NAMES[U_COUNT] = {
    "sunDir", "sunColor", "skyColor", "groundColor", "horizonColor", "zenithColor", "fogDensity", "exposure",
    "saturation", "viewPos", "shadowMap", "shadowTexel", "lightVP", "time", "clean", "lush", "pileRadius",
    "yardHalf", "windDir", "cloudCover", "smog", "noiseTex", "invVP", "resolution", "groundMap", "groundRect",
    "kind", "alphaCut", "windAmt", "windHeight", "matView", "matProjection", "texture0", "colDiffuse",
};

struct Prog {
    Shader sh{};
    int loc[U_COUNT];
};

enum { P_LIT, P_LIT_INST, P_DEPTH, P_DEPTH_INST, P_GROUND, P_SKY, P_COUNT };
Prog progs[P_COUNT];

constexpr int SHADOW_SIZE = 2048;
constexpr float SHADOW_HALF = 44.0f;
constexpr int SHADOW_SLOT = 12;
constexpr int NOISE_SLOT = 13;
constexpr int GROUND_SLOT = 14;
constexpr int NOISE_SIZE = 256;

RenderTexture2D shadowRT{};
Matrix lightVP = MatrixIdentity();
bool inShadow = false;
Frame cur;
Material objMat{}, depthMat{}, groundMat{};
Texture2D noiseTex{};
Texture2D softTex{};
Texture2D groundTex{};
float groundRectV[4] = {0, 0, 0, 0};
std::vector<unsigned char> noiseData;

Prog load(const char* vs, const char* fs, const char* defines) {
    std::string v = std::string(HEAD) + defines + LIGHT + vs;
    std::string f = std::string(HEAD) + defines + LIGHT + fs;
    Prog p;
    p.sh = LoadShaderFromMemory(v.c_str(), f.c_str());
    for (int i = 0; i < U_COUNT; i++) p.loc[i] = GetShaderLocation(p.sh, U_NAMES[i]);
    int s = SHADOW_SLOT, n = NOISE_SLOT, gs = GROUND_SLOT;
    if (p.loc[U_SHADOWMAP] >= 0) SetShaderValue(p.sh, p.loc[U_SHADOWMAP], &s, SHADER_UNIFORM_INT);
    if (p.loc[U_GROUNDMAP] >= 0) SetShaderValue(p.sh, p.loc[U_GROUNDMAP], &gs, SHADER_UNIFORM_INT);
    if (p.loc[U_NOISETEX] >= 0) SetShaderValue(p.sh, p.loc[U_NOISETEX], &n, SHADER_UNIFORM_INT);
    return p;
}

void setF(Prog& p, int u, float v) {
    if (p.loc[u] >= 0) SetShaderValue(p.sh, p.loc[u], &v, SHADER_UNIFORM_FLOAT);
}
void setV2(Prog& p, int u, float x, float y) {
    float v[2] = {x, y};
    if (p.loc[u] >= 0) SetShaderValue(p.sh, p.loc[u], v, SHADER_UNIFORM_VEC2);
}
void setV3(Prog& p, int u, Vector3 v) {
    if (p.loc[u] >= 0) SetShaderValue(p.sh, p.loc[u], &v, SHADER_UNIFORM_VEC3);
}
void setI(Prog& p, int u, int v) {
    if (p.loc[u] >= 0) SetShaderValue(p.sh, p.loc[u], &v, SHADER_UNIFORM_INT);
}
void setM(Prog& p, int u, Matrix m) {
    if (p.loc[u] >= 0) SetShaderValueMatrix(p.sh, p.loc[u], m);
}

void setMat(Prog& p, const MatParams& mp) {
    setI(p, U_KIND, mp.kind);
    setF(p, U_ALPHACUT, mp.alphaCut);
    setF(p, U_WINDAMT, mp.wind * cur.wind);
    setF(p, U_WINDHEIGHT, mp.windHeight);
}

// ------------------------------------------------------------ brus
uint32_t hash(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
float lattice(int x, int y, int period, uint32_t seed) {
    x = ((x % period) + period) % period;
    y = ((y % period) + period) % period;
    return (hash((uint32_t)x * 73856093U ^ (uint32_t)y * 19349663U ^ seed) & 0xffffff) / 16777215.0f;
}
float valueNoise(float x, float y, int period, uint32_t seed) {
    int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
    float fx = x - x0, fy = y - y0;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = lattice(x0, y0, period, seed), b = lattice(x0 + 1, y0, period, seed);
    float c = lattice(x0, y0 + 1, period, seed), d = lattice(x0 + 1, y0 + 1, period, seed);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}

void makeNoise() {
    // Kanal: antal celler över texturen, antal oktaver, frö.
    const int cells[4] = {4, 16, 64, 8};
    const int octaves[4] = {5, 3, 2, 4};
    std::vector<float> ch((size_t)NOISE_SIZE * NOISE_SIZE * 4);
    for (int c = 0; c < 4; c++) {
        float mn = 1e9f, mx = -1e9f;
        for (int j = 0; j < NOISE_SIZE; j++)
            for (int i = 0; i < NOISE_SIZE; i++) {
                float sum = 0, amp = 1, norm = 0;
                int per = cells[c];
                for (int o = 0; o < octaves[c]; o++) {
                    float u = (i + 0.5f) / NOISE_SIZE * per, v = (j + 0.5f) / NOISE_SIZE * per;
                    sum += valueNoise(u, v, per, 977u * (c + 1) + 31u * o) * amp;
                    norm += amp;
                    amp *= 0.5f;
                    per *= 2;
                }
                float val = sum / norm;
                ch[((size_t)j * NOISE_SIZE + i) * 4 + c] = val;
                mn = std::min(mn, val);
                mx = std::max(mx, val);
            }
        for (size_t k = c; k < ch.size(); k += 4) ch[k] = (ch[k] - mn) / std::max(1e-6f, mx - mn);
    }
    noiseData.resize(ch.size());
    for (size_t k = 0; k < ch.size(); k++) noiseData[k] = (unsigned char)std::lround(Clamp(ch[k], 0, 1) * 255.0f);
    Image img{noiseData.data(), NOISE_SIZE, NOISE_SIZE, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    noiseTex = LoadTextureFromImage(img);
    GenTextureMipmaps(&noiseTex);
    SetTextureFilter(noiseTex, TEXTURE_FILTER_TRILINEAR);
    SetTextureFilter(noiseTex, TEXTURE_FILTER_ANISOTROPIC_8X); // marken långt bort blir skarpare
    SetTextureWrap(noiseTex, TEXTURE_WRAP_REPEAT);
}

void bindGlobalTextures() {
    rlActiveTextureSlot(SHADOW_SLOT);
    rlEnableTexture(shadowRT.depth.id);
    rlActiveTextureSlot(NOISE_SLOT);
    rlEnableTexture(noiseTex.id);
    rlActiveTextureSlot(GROUND_SLOT);
    rlEnableTexture(groundTex.id > 0 ? groundTex.id : rlGetTextureIdDefault());
    rlActiveTextureSlot(0);
}

} // namespace

// ------------------------------------------------------------ start och slut
void init() {
    progs[P_LIT] = load(VS_OBJECT, FS_OBJECT, "");
    progs[P_LIT_INST] = load(VS_OBJECT, FS_OBJECT, "#define INSTANCED\n");
    progs[P_DEPTH] = load(VS_OBJECT, FS_DEPTH, "");
    progs[P_DEPTH_INST] = load(VS_OBJECT, FS_DEPTH, "#define INSTANCED\n");
    progs[P_GROUND] = load(VS_GROUND, FS_GROUND, "");
    progs[P_SKY] = load(VS_SKY, FS_SKY, "");

    objMat = LoadMaterialDefault();
    objMat.shader = progs[P_LIT].sh;
    depthMat = LoadMaterialDefault();
    depthMat.shader = progs[P_DEPTH].sh;
    groundMat = LoadMaterialDefault();
    groundMat.shader = progs[P_GROUND].sh;

    shadowRT.id = rlLoadFramebuffer();
    shadowRT.texture.width = SHADOW_SIZE;
    shadowRT.texture.height = SHADOW_SIZE;
    if (shadowRT.id > 0) {
        rlEnableFramebuffer(shadowRT.id);
        shadowRT.depth.id = rlLoadTextureDepth(SHADOW_SIZE, SHADOW_SIZE, false);
        shadowRT.depth.width = SHADOW_SIZE;
        shadowRT.depth.height = SHADOW_SIZE;
        shadowRT.depth.format = 19;
        shadowRT.depth.mipmaps = 1;
        rlFramebufferAttach(shadowRT.id, shadowRT.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
        if (!rlFramebufferComplete(shadowRT.id)) TraceLog(LOG_WARNING, "GFX: skuggkartan kunde inte skapas");
        rlDisableFramebuffer();
    }
    makeNoise();
    {
        // Rökpricken: mjuk kant och lite moln i sig.
        const int n = 64;
        Image img = GenImageColor(n, n, BLANK);
        Color* px = (Color*)img.data;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                float u = (x + 0.5f) / n * 2 - 1, v = (y + 0.5f) / n * 2 - 1;
                float d = std::sqrt(u * u + v * v);
                float cloud = noise(3, x / (float)n * 0.5f, y / (float)n * 0.5f);
                float a = 1.0f - std::min(1.0f, d / (0.55f + 0.45f * cloud));
                a = a * a * (3 - 2 * a);
                px[y * n + x] = {255, 255, 255, (unsigned char)(255 * a)};
            }
        softTex = LoadTextureFromImage(img);
        UnloadImage(img);
        SetTextureFilter(softTex, TEXTURE_FILTER_BILINEAR);
    }
    float texel = 1.0f / SHADOW_SIZE;
    for (auto& p : progs) setF(p, U_SHADOWTEXEL, texel);
    // Långt siktavstånd för bergen, men nära plan nog för handen.
    rlSetClipPlanes(0.05, 1500.0);
}

void shutdown() {
    for (auto& p : progs) UnloadShader(p.sh);
    if (shadowRT.id) {
        rlUnloadTexture(shadowRT.depth.id);
        rlUnloadFramebuffer(shadowRT.id);
    }
    UnloadTexture(noiseTex);
    UnloadTexture(softTex);
    // Materialen delar shaders och standardtextur, så bara kartorna frigörs.
    RL_FREE(objMat.maps);
    RL_FREE(depthMat.maps);
    RL_FREE(groundMat.maps);
}

// ------------------------------------------------------------ bild
void setFrame(const Frame& f, const Camera3D& cam) {
    cur = f;
    Vector3 sd = Vector3Normalize(f.sunDir);
    float wd[2] = {0.8f, 0.6f};
    for (auto& p : progs) {
        setV3(p, U_SUNDIR, sd);
        setV3(p, U_SUNCOLOR, f.sunColor);
        setV3(p, U_SKYCOLOR, f.skyColor);
        setV3(p, U_GROUNDCOLOR, f.groundColor);
        setV3(p, U_HORIZON, f.horizonColor);
        setV3(p, U_ZENITH, f.zenithColor);
        setF(p, U_FOGDENSITY, f.fogDensity);
        setF(p, U_EXPOSURE, f.exposure);
        setF(p, U_SATURATION, f.saturation);
        setV3(p, U_VIEWPOS, cam.position);
        setF(p, U_TIME, f.time);
        setF(p, U_CLEAN, f.clean);
        setF(p, U_LUSH, f.lush);
        setF(p, U_PILERADIUS, f.pileRadius);
        setF(p, U_YARDHALF, f.yardHalf);
        setV2(p, U_WINDDIR, wd[0], wd[1]);
        setF(p, U_CLOUDCOVER, f.cloudCover);
        setF(p, U_SMOG, f.smog);
    }
    if (progs[P_GROUND].loc[U_GROUNDRECT] >= 0)
        SetShaderValue(progs[P_GROUND].sh, progs[P_GROUND].loc[U_GROUNDRECT], groundRectV, SHADER_UNIFORM_VEC4);
    bindGlobalTextures();
}

const Frame& frame() { return cur; }

// ------------------------------------------------------------ skuggor
void beginShadowPass(Vector3 center) {
    // Skuggkartan får inte vara bunden som textur medan den ritas.
    rlActiveTextureSlot(SHADOW_SLOT);
    rlDisableTexture();
    rlActiveTextureSlot(0);
    BeginTextureMode(shadowRT);
    rlClearColor(255, 255, 255, 255);
    rlClearScreenBuffers();
    Vector3 sd = Vector3Normalize(cur.sunDir);
    // Mitten flyttas i hela texlar sett från solen, så att skuggkanterna
    // inte fladdrar när kameran rör sig.
    {
        Vector3 fwd = Vector3Negate(sd);
        Vector3 r = Vector3Normalize(Vector3CrossProduct(fwd, {0, 1, 0}));
        Vector3 u = Vector3CrossProduct(r, fwd);
        float texel = SHADOW_HALF * 2.0f / SHADOW_SIZE;
        float dr = Vector3DotProduct(center, r), du = Vector3DotProduct(center, u);
        center = Vector3Add(center, Vector3Scale(r, std::round(dr / texel) * texel - dr));
        center = Vector3Add(center, Vector3Scale(u, std::round(du / texel) * texel - du));
    }
    Camera3D lc{};
    lc.target = center;
    lc.position = Vector3Add(center, Vector3Scale(sd, 90.0f));
    lc.up = {0, 1, 0};
    lc.fovy = SHADOW_HALF * 2.0f;
    lc.projection = CAMERA_ORTHOGRAPHIC;
    rlSetClipPlanes(1.0, 200.0);
    BeginMode3D(lc);
    lightVP = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    inShadow = true;
}

void endShadowPass() {
    EndMode3D();
    EndTextureMode();
    inShadow = false;
    rlSetClipPlanes(0.05, 1500.0);
    for (int i : {P_LIT, P_LIT_INST, P_GROUND}) setM(progs[i], U_LIGHTVP, lightVP);
    bindGlobalTextures();
}

bool shadowPass() { return inShadow; }

// ------------------------------------------------------------ himmel och mark
void drawSky(const Camera3D& cam) {
    int w = GetRenderWidth(), h = GetRenderHeight();
    Matrix view = GetCameraMatrix(cam);
    Matrix proj = MatrixPerspective(cam.fovy * DEG2RAD, (double)GetScreenWidth() / std::max(1, GetScreenHeight()), 0.05, 1500.0);
    Matrix inv = MatrixInvert(MatrixMultiply(view, proj));
    Prog& p = progs[P_SKY];
    setM(p, U_INVVP, inv);
    setV2(p, U_RESOLUTION, (float)w, (float)h);
    BeginShaderMode(p.sh);
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
    EndShaderMode();
}

void setGroundMap(Texture2D tex, float x0, float z0, float size) {
    groundTex = tex;
    groundRectV[0] = x0;
    groundRectV[1] = z0;
    groundRectV[2] = groundRectV[3] = size > 0 ? 1.0f / size : 0.0f;
}

float shadowHalf() { return SHADOW_HALF; }

void drawGround(const Mesh& mesh) {
    if (inShadow) return;
    DrawMesh(mesh, groundMat, MatrixIdentity());
}

// ------------------------------------------------------------ föremål
void drawMesh(const Mesh& mesh, Texture2D tex, Color tint, Matrix world, const MatParams& mp) {
    if (inShadow && (!mp.castShadow || tint.a < 255)) return;
    Prog& p = progs[inShadow ? P_DEPTH : P_LIT];
    Material& m = inShadow ? depthMat : objMat;
    setMat(p, mp);
    m.maps[MATERIAL_MAP_DIFFUSE].texture = tex.id ? tex : Texture2D{rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    m.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    if (mp.twoSided) rlDisableBackfaceCulling();
    DrawMesh(mesh, m, world);
    if (mp.twoSided) rlEnableBackfaceCulling();
}

void drawModel(const Model& model, const std::vector<MatParams>& mats, Matrix world, Color tint) {
    Matrix full = MatrixMultiply(model.transform, world);
    static const MatParams plain;
    for (int i = 0; i < model.meshCount; i++) {
        int mi = model.meshMaterial[i];
        const Material& mat = model.materials[mi];
        Color o = mat.maps[MATERIAL_MAP_DIFFUSE].color;
        Color c = {(unsigned char)(o.r * tint.r / 255), (unsigned char)(o.g * tint.g / 255),
                   (unsigned char)(o.b * tint.b / 255), (unsigned char)(o.a * tint.a / 255)};
        const MatParams& mp = mi < (int)mats.size() ? mats[mi] : plain;
        drawMesh(model.meshes[i], mat.maps[MATERIAL_MAP_DIFFUSE].texture, c, full, mp);
    }
}

// ------------------------------------------------------------ instanser
void batchSet(Batch& b, const Model& model, const std::vector<MatParams>& mats, const std::vector<Inst>& inst) {
    static_assert(sizeof(Inst) == 32, "Inst ska vara 8 flyttal");
    b.model = &model;
    b.mats = &mats;
    b.count = (int)inst.size();
    int bytes = (int)(inst.size() * sizeof(Inst));
    if (b.vbo == 0 || b.count > b.capacity) {
        if (b.vbo) rlUnloadVertexBuffer(b.vbo);
        b.capacity = std::max(1, b.count);
        std::vector<Inst> data(inst);
        data.resize(b.capacity);
        b.vbo = rlLoadVertexBuffer(data.data(), b.capacity * (int)sizeof(Inst), true);
        for (int i = 0; i < model.meshCount; i++) {
            const Mesh& m = model.meshes[i];
            if (!rlEnableVertexArray(m.vaoId)) continue;
            rlEnableVertexBuffer(b.vbo);
            rlSetVertexAttribute(10, 4, RL_FLOAT, false, (int)sizeof(Inst), 0);
            rlEnableVertexAttribute(10);
            rlSetVertexAttributeDivisor(10, 1);
            rlSetVertexAttribute(11, 4, RL_FLOAT, false, (int)sizeof(Inst), 16);
            rlEnableVertexAttribute(11);
            rlSetVertexAttributeDivisor(11, 1);
            rlDisableVertexArray();
        }
        rlDisableVertexBuffer();
    } else if (bytes > 0) {
        rlUpdateVertexBuffer(b.vbo, inst.data(), bytes, 0);
    }
}

namespace {
// Ritar alla nät i modellen med `count` instanser ur den buffert som är
// inkopplad i näten just nu.
void drawModelInstanced(const Model& model, const std::vector<MatParams>& mats, int count) {
    Prog& p = progs[inShadow ? P_DEPTH_INST : P_LIT_INST];
    rlDrawRenderBatchActive();
    Matrix view = rlGetMatrixModelview(), proj = rlGetMatrixProjection();
    for (int i = 0; i < model.meshCount; i++) {
        int mi = model.meshMaterial[i];
        static const MatParams plain;
        const MatParams& mp = mi < (int)mats.size() ? mats[mi] : plain;
        if (inShadow && !mp.castShadow) continue;
        const Material& mat = model.materials[mi];
        const Mesh& mesh = model.meshes[i];
        rlEnableShader(p.sh.id);
        if (p.loc[U_VIEW] >= 0) rlSetUniformMatrix(p.loc[U_VIEW], view);
        if (p.loc[U_PROJ] >= 0) rlSetUniformMatrix(p.loc[U_PROJ], proj);
        setMat(p, mp);
        Color c = mat.maps[MATERIAL_MAP_DIFFUSE].color;
        float cd[4] = {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f};
        rlEnableShader(p.sh.id);
        if (p.loc[U_COLDIFFUSE] >= 0) rlSetUniform(p.loc[U_COLDIFFUSE], cd, RL_SHADER_UNIFORM_VEC4, 1);
        int slot = 0;
        if (p.loc[U_TEX0] >= 0) rlSetUniform(p.loc[U_TEX0], &slot, RL_SHADER_UNIFORM_INT, 1);
        rlActiveTextureSlot(0);
        rlEnableTexture(mat.maps[MATERIAL_MAP_DIFFUSE].texture.id ? mat.maps[MATERIAL_MAP_DIFFUSE].texture.id : rlGetTextureIdDefault());
        if (mp.twoSided) rlDisableBackfaceCulling();
        rlEnableVertexArray(mesh.vaoId);
        if (!mesh.colors) {
            float white[4] = {1, 1, 1, 1};
            rlSetVertexAttributeDefault(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, white, RL_SHADER_ATTRIB_VEC4, 1);
        }
        if (mesh.indices) rlDrawVertexArrayElementsInstanced(0, mesh.triangleCount * 3, 0, count);
        else rlDrawVertexArrayInstanced(0, mesh.vertexCount, count);
        rlDisableVertexArray();
        if (mp.twoSided) rlEnableBackfaceCulling();
    }
    rlDisableTexture();
    rlDisableShader();
}
} // namespace

void batchDraw(const Batch& b) {
    if (!b.model || b.count == 0 || (inShadow && !b.castShadow)) return;
    drawModelInstanced(*b.model, *b.mats, b.count);
}

void instUpload(Batch& b, const std::vector<Inst>& inst) {
    b.count = (int)inst.size();
    if (b.vbo == 0 || b.count > b.capacity) {
        if (b.vbo) rlUnloadVertexBuffer(b.vbo);
        b.capacity = std::max(1, b.count + b.count / 4);
        std::vector<Inst> data(inst);
        data.resize(b.capacity);
        b.vbo = rlLoadVertexBuffer(data.data(), b.capacity * (int)sizeof(Inst), true);
    } else if (b.count > 0) {
        rlUpdateVertexBuffer(b.vbo, inst.data(), b.count * (int)sizeof(Inst), 0);
    }
}

void instDraw(const Batch& b, const Model& model, const std::vector<MatParams>& mats, int first, int count) {
    if (b.vbo == 0 || count <= 0 || first < 0 || first + count > b.count || (inShadow && !b.castShadow)) return;
    // Koppla in bufferten från instans `first`: det ersätter basinstans, som
    // WebGL 2 saknar.
    for (int i = 0; i < model.meshCount; i++) {
        const Mesh& m = model.meshes[i];
        if (!rlEnableVertexArray(m.vaoId)) continue;
        rlEnableVertexBuffer(b.vbo);
        int off = first * (int)sizeof(Inst);
        rlSetVertexAttribute(10, 4, RL_FLOAT, false, (int)sizeof(Inst), off);
        rlEnableVertexAttribute(10);
        rlSetVertexAttributeDivisor(10, 1);
        rlSetVertexAttribute(11, 4, RL_FLOAT, false, (int)sizeof(Inst), off + 16);
        rlEnableVertexAttribute(11);
        rlSetVertexAttributeDivisor(11, 1);
        rlDisableVertexArray();
    }
    rlDisableVertexBuffer();
    drawModelInstanced(model, mats, count);
}

void batchFree(Batch& b) {
    if (b.vbo) rlUnloadVertexBuffer(b.vbo);
    b = Batch{};
}

// ------------------------------------------------------------ brus på processorn
Texture2D noiseTexture() { return noiseTex; }
Texture2D softTexture() { return softTex; }

float noise(int channel, float u, float v) {
    if (noiseData.empty()) return 0.5f;
    float x = u * NOISE_SIZE - 0.5f, y = v * NOISE_SIZE - 0.5f;
    int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
    float fx = x - x0, fy = y - y0;
    auto at = [&](int i, int j) {
        i = ((i % NOISE_SIZE) + NOISE_SIZE) % NOISE_SIZE;
        j = ((j % NOISE_SIZE) + NOISE_SIZE) % NOISE_SIZE;
        return noiseData[((size_t)j * NOISE_SIZE + i) * 4 + channel] / 255.0f;
    };
    float a = at(x0, y0), b = at(x0 + 1, y0), c = at(x0, y0 + 1), d = at(x0 + 1, y0 + 1);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}

float greenThreshold(float x, float z, float yardHalf) {
    float edge = std::max(std::fabs(x), std::fabs(z)) / yardHalf;
    float nb = noise(0, x * 0.031f, z * 0.031f), nm = noise(1, x * 0.13f, z * 0.13f);
    return Clamp(0.06f + (1.0f - edge) * 0.82f + (nb - 0.5f) * 0.35f + (nm - 0.5f) * 0.08f, 0.03f, 0.97f);
}

} // namespace gfx
