// A random range on an automation dot (24 Dec 2026): each pass of the song picks another value in it. A pass is a stretch that
// plays without a jump: Play, a jump and every round of the loop begin a new one. The pick is worked out from the pass, the lane
// and the dot, never remembered, so every audio thread, every edit while it plays and the picture on screen agree about it.
//
// The dot sends its lowest value; the rest of its range is a weight w: value = v + w * pick. The dots a shaped line is baked into
// lean on both ends of their line, so a dot has up to two weights. n: which random dot of the lane it is (moving or adding other
// dots changes nobody's pick).
#pragma once
#include <cstdint>
#include <cstddef>

namespace al {

inline double randPick(uint32_t pass, uint32_t salt, uint32_t n) {   // 0 to 1
    uint64_t x = ((uint64_t)pass << 32 | salt) ^ ((uint64_t)n + 1) * 0x9E3779B97F4A7C15ULL;
    for (int k = 0; k < 2; k++) { x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL; x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL; x ^= x >> 31; }
    return (double)(x >> 11) * (1.0 / 9007199254740992.0);
}

// The parts of Live (25 Dec 2026): a pass there is one round of the part that plays. no: the part's own number, which rises with every
// start (PartCfg::id), so the same part picks anew each time it comes; round: 1 the first time through
inline uint32_t partPass(uint32_t no, uint32_t round) { const uint32_t p = no * 2654435761u + round; return p ? p : 1; }

struct RandPt {
    uint32_t n[2] = {0, 0}; float w[2] = {0, 0};
    double at(uint32_t pass, uint32_t salt) const {
        double v = 0;
        for (int k = 0; k < 2; k++) if (w[k] != 0.f) v += w[k] * randPick(pass, salt, n[k]);
        return v;
    }
    void add(uint32_t which, double weight) { const int k = w[0] == 0.f ? 0 : 1; n[k] = which; w[k] = (float)weight; }
};

}  // namespace al
