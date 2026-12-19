// Seedad slumpgenerator (splitmix64). Samma seed ger alltid samma omgång.
#pragma once
#include <cstdint>

namespace sk {

struct Rng {
    uint64_t state = 0;

    explicit Rng(uint64_t seed = 1) { reseed(seed); }
    void reseed(uint64_t seed) { state = seed ^ 0x6A09E667F3BCC909ull; next64(); }

    uint64_t next64() {
        uint64_t z = (state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    uint32_t next() { return (uint32_t)(next64() >> 32); }
    // Heltal i [lo, hi] (inklusive).
    int range(int lo, int hi) {
        if (hi <= lo) return lo;
        return lo + (int)(next64() % (uint64_t)(hi - lo + 1));
    }
    // Heltal i [0, n).
    int below(int n) { return n <= 0 ? 0 : (int)(next64() % (uint64_t)n); }
    double unit() { return (double)(next64() >> 11) * (1.0 / 9007199254740992.0); }
    bool chance(double p) { return unit() < p; }
};

} // namespace sk
