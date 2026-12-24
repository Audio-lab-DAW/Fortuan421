// Mix for an effect whose engine hands out its own sound only (Filament, Resonant Matter, Lattice): the dry sound stays as it came
// in, left and right, and a turn of Mix glides over the block. No allocation, lock or system call.
#pragma once
#include <algorithm>

namespace al {

struct DryMix {
    static constexpr int kMax = 4096;
    float l[kMax], r[kMax];   // the dry sound: the output may be the same memory as the input
    double at = -1;           // the mix the last block ended with; below 0: none yet
    void take(const float* L, const float* R, int n) { for (int i = 0; i < n; i++) { l[i] = L[i]; r[i] = R ? R[i] : L[i]; } }
    void give(float* oL, float* oR, int n, double to) {   // oL and oR hold the engine's sound
        if (at < 0) at = to;
        const double step = (to - at) / std::max(1, n);
        double m = at;
        for (int i = 0; i < n; i++) { m += step; oL[i] = (float)(l[i] + m * ((double)oL[i] - l[i])); oR[i] = (float)(r[i] + m * ((double)oR[i] - r[i])); }
        at = to;
    }
};

}  // namespace al
