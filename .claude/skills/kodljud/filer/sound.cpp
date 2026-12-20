// MALL från Potato Mountain. Ljuden (Pick, Coin, Goal, ...) hör till det spelet: byt dem mot dina.
// Ljudeffekter som räknas fram med kod. Varje ljud byggs en gång vid start
// som en våg i minnet (44,1 kHz, mono) och spelas sedan från en liten pool,
// så att samma ljud kan höras flera gånger samtidigt.
#include "app/sound.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "raylib.h"

namespace sound {

namespace {

constexpr int RATE = 44100;
constexpr int VOICES = 4;
constexpr float TAU = 6.28318530718f;

struct Slot {
    Sound base{};
    Sound alias[VOICES]{};
    int next = 0;
    bool ok = false;
};

Slot slots[Count];
bool ready = false, isMuted = false;
float pickRun = 0;   // sekunder kvar av plockserien
int pickStep = 0;    // hur många halvtoner upp serien har kommit
uint32_t seed = 12345;

float noise() {
    seed = seed * 1664525u + 1013904223u;
    return (float)(seed >> 8) / 8388608.0f - 1.0f;
}

// Snabb attack och sedan en mjuk avklingning.
float env(float t, float attack, float decay) {
    if (t < 0) return 0;
    if (t < attack) return t / attack;
    return std::exp(-(t - attack) / decay);
}

// En klocka: grundton och en övertonston som inte är harmonisk, så det låter som metall.
float bell(float t, float f, float decay) {
    if (t < 0) return 0;
    float e = env(t, 0.003f, decay);
    return e * (std::sin(TAU * f * t) * 0.7f + std::sin(TAU * f * 2.76f * t) * 0.18f * std::exp(-t / (decay * 0.4f)) +
                std::sin(TAU * f * 5.4f * t) * 0.06f * std::exp(-t / (decay * 0.2f)));
}

float midi(int n) { return 440.0f * std::pow(2.0f, (n - 69) / 12.0f); }

std::vector<float> make(Sfx s) {
    auto len = [](float sec) { return (size_t)(sec * RATE); };
    std::vector<float> b;
    switch (s) {
    case Pick: {
        // En potatis som lossnar: ett mjukt "tock" med fallande ton och lite skrap.
        b.resize(len(0.09f));
        float ph = 0, lp = 0;
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            float f = 180.0f + 260.0f * std::exp(-t / 0.018f);
            ph += TAU * f / RATE;
            float tri = 2.0f / 3.14159f * std::asin(std::sin(ph));
            lp += 0.25f * (noise() - lp);
            b[i] = tri * env(t, 0.002f, 0.028f) * 0.8f + lp * env(t, 0.001f, 0.012f) * 0.5f;
        }
        break;
    }
    case Drop: {
        b.resize(len(0.14f));
        float ph = 0, lp = 0;
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            float f = 90.0f + 90.0f * std::exp(-t / 0.03f);
            ph += TAU * f / RATE;
            lp += 0.12f * (noise() - lp);
            b[i] = std::sin(ph) * env(t, 0.002f, 0.05f) * 0.9f + lp * env(t, 0.001f, 0.025f) * 0.7f;
        }
        break;
    }
    case Coin: {
        // Två korta toner uppåt, som en kassaapparat i miniatyr.
        b.resize(len(0.45f));
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            b[i] = bell(t, midi(91), 0.05f) * 0.5f + bell(t - 0.065f, midi(96), 0.2f) * 0.6f;
        }
        break;
    }
    case Buy: {
        // En duns och ett ackord.
        b.resize(len(0.9f));
        float ph = 0;
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            ph += TAU * (70.0f + 60.0f * std::exp(-t / 0.04f)) / RATE;
            float thump = std::sin(ph) * env(t, 0.002f, 0.08f);
            float chord = bell(t - 0.03f, midi(72), 0.35f) + bell(t - 0.05f, midi(76), 0.35f) + bell(t - 0.07f, midi(79), 0.4f);
            b[i] = thump * 0.6f + chord * 0.28f;
        }
        break;
    }
    case Goal: {
        // Ett brutet ackord uppåt: C, E, G och C.
        b.resize(len(1.3f));
        const int notes[] = {72, 76, 79, 84};
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            float v = 0;
            for (int k = 0; k < 4; k++) v += bell(t - k * 0.09f, midi(notes[k]), k == 3 ? 0.5f : 0.25f) * (k == 3 ? 0.45f : 0.32f);
            b[i] = v;
        }
        break;
    }
    case Glitter: {
        // Många små höga plingar som kommer och går.
        b.resize(len(1.1f));
        uint32_t keep = seed;
        seed = 777;
        for (int k = 0; k < 16; k++) {
            float at = (noise() * 0.5f + 0.5f) * 0.85f;
            float f = 2200.0f + (noise() * 0.5f + 0.5f) * 2400.0f;
            float amp = 0.12f + 0.1f * (noise() * 0.5f + 0.5f);
            for (size_t i = len(at); i < b.size(); i++) {
                float t = i / (float)RATE - at;
                if (t > 0.25f) break;
                b[i] += std::sin(TAU * f * t) * env(t, 0.002f, 0.05f) * amp;
            }
        }
        seed = keep;
        break;
    }
    case Found: {
        // Ett glidande "fiuuu" uppåt och sedan en ljus klocka.
        b.resize(len(1.1f));
        float ph = 0;
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            float k = std::min(1.0f, t / 0.32f);
            float f = 380.0f * std::pow(4.0f, k) * (1.0f + 0.02f * std::sin(TAU * 9.0f * t));
            ph += TAU * f / RATE;
            float sweep = std::sin(ph) * (t < 0.36f ? std::min(1.0f, t / 0.02f) * (1.0f - 0.3f * k) : std::exp(-(t - 0.36f) / 0.03f));
            b[i] = sweep * 0.35f + bell(t - 0.33f, midi(84), 0.45f) * 0.4f + bell(t - 0.33f, midi(91), 0.35f) * 0.25f;
        }
        break;
    }
    case Made: {
        b.resize(len(0.35f));
        for (size_t i = 0; i < b.size(); i++) b[i] = bell(i / (float)RATE, midi(88), 0.09f) * 0.35f;
        break;
    }
    case Click: {
        b.resize(len(0.04f));
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            b[i] = std::sin(TAU * 1400.0f * t) * env(t, 0.001f, 0.008f) * 0.5f + noise() * env(t, 0.0005f, 0.002f) * 0.3f;
        }
        break;
    }
    case Step: {
        // Ett mjukt steg i gräs: brus som filtreras hårt.
        b.resize(len(0.11f));
        float lp = 0, lp2 = 0;
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            lp += 0.2f * (noise() - lp);
            lp2 += 0.2f * (lp - lp2);
            b[i] = (lp - lp2 * 0.6f) * env(t, 0.006f, 0.03f) * 1.4f;
        }
        break;
    }
    case Fail: {
        b.resize(len(0.3f));
        float ph = 0;
        for (size_t i = 0; i < b.size(); i++) {
            float t = i / (float)RATE;
            float f = t < 0.12f ? 330.0f : 247.0f;
            ph += TAU * f / RATE;
            float sq = std::sin(ph) + 0.3f * std::sin(3 * ph);
            b[i] = sq * (t < 0.12f ? env(t, 0.004f, 0.06f) : env(t - 0.12f, 0.004f, 0.08f)) * 0.3f;
        }
        break;
    }
    default: break;
    }
    return b;
}

// Toppen på 0,9 så att inget slår i taket.
std::vector<int16_t> pcmOf(Sfx s) {
    std::vector<float> f = make(s);
    float peak = 1e-4f;
    for (float v : f) peak = std::max(peak, std::fabs(v));
    float gain = peak > 0.9f ? 0.9f / peak : 1.0f;
    std::vector<int16_t> pcm(f.size());
    for (size_t i = 0; i < f.size(); i++) pcm[i] = (int16_t)std::clamp(f[i] * gain * 32767.0f, -32767.0f, 32767.0f);
    return pcm;
}

const char* NAMES[Count] = {"pick", "drop", "coin", "buy", "goal", "glitter", "found", "made", "click", "step", "fail"};

void build(Sfx s) {
    std::vector<int16_t> pcm = pcmOf(s);
    if (pcm.empty()) return;
    Wave w{};
    w.frameCount = (unsigned int)pcm.size();
    w.sampleRate = RATE;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = pcm.data();
    Slot& sl = slots[s];
    sl.base = LoadSoundFromWave(w);
    if (sl.base.frameCount == 0) return;
    for (int v = 0; v < VOICES; v++) sl.alias[v] = LoadSoundAlias(sl.base);
    sl.ok = true;
}

} // namespace

void init() {
    InitAudioDevice();
    ready = IsAudioDeviceReady();
    if (!ready) return;
    SetMasterVolume(0.7f);
    for (int s = 0; s < Count; s++) build((Sfx)s);
}

void shutdown() {
    if (!ready) return;
    for (auto& sl : slots) {
        if (!sl.ok) continue;
        for (auto& a : sl.alias) UnloadSoundAlias(a);
        UnloadSound(sl.base);
        sl.ok = false;
    }
    CloseAudioDevice();
    ready = false;
}

void play(Sfx s, float volume, float pitch) {
    if (!ready || isMuted || s < 0 || s >= Count) return;
    Slot& sl = slots[s];
    if (!sl.ok) return;
    Sound& v = sl.alias[sl.next];
    sl.next = (sl.next + 1) % VOICES;
    SetSoundVolume(v, std::clamp(volume, 0.0f, 1.0f));
    SetSoundPitch(v, std::clamp(pitch, 0.25f, 4.0f));
    PlaySound(v);
}

void playPick() {
    // Varje plock i serien går ett halvtonsteg upp, högst en oktav, och börjar om efter en paus.
    if (pickRun <= 0) pickStep = 0;
    float pitch = std::pow(2.0f, std::min(pickStep, 12) / 12.0f) * (0.97f + 0.06f * (noise() * 0.5f + 0.5f));
    play(Pick, 0.55f, pitch);
    pickStep++;
    pickRun = 1.0f;
}

void update(float dt) { pickRun = std::max(0.0f, pickRun - dt); }

void dump(const char* dir) {
    for (int s = 0; s < Count; s++) {
        std::vector<int16_t> pcm = pcmOf((Sfx)s);
        std::string path = std::string(dir) + "/" + NAMES[s] + ".wav";
        FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) continue;
        auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
        auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
        uint32_t bytes = (uint32_t)(pcm.size() * 2);
        std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
        u32(16); u16(1); u16(1); u32(RATE); u32(RATE * 2); u16(2); u16(16);
        std::fwrite("data", 1, 4, f); u32(bytes);
        std::fwrite(pcm.data(), 2, pcm.size(), f);
        std::fclose(f);
    }
}

bool muted() { return isMuted; }
void setMuted(bool m) { isMuted = m; }

} // namespace sound
