// What the spectrum devices share (Talavera, Chimera, Dune; 25 Dec 2026): bands that follow the ear, a finder of hits that works
// while the sound passes, and the place of the song a device's own clock stands for. No allocation after the constructors.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../../dsp/al_fft.h"

namespace al {
namespace spk {

constexpr double kTau = 6.283185307179586;
inline double cl(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

// A window that lasts as long at every rate: `at48` samples at 48 kHz, 15/16 of that at 44.1, twice it at 96. The lengths are
// products of 2, 3 and 5, which the FFT likes
inline int sized(int at48, double sr) { const int u = at48 / 16; return u * std::max(1, (int)std::lround(at48 * sr / 48000 / u)); }

// Bands from 60 Hz to 16 kHz: as narrow as the window can tell apart in the lows, a semitone up to 5 kHz, a third of an octave
// above. A band's value is the root of its energy. A spectrum can be read as if the sound ran so many semitones faster, so a tile
// can be judged at a pitch it does not have yet.
struct Bands {
    struct Tie { uint16_t bin, band; float w; };
    std::vector<double> edge;   // the bands' middles, with one more at each end
    int W = 0, n = 0; double sr = 48000;
    void init(int window, double rate) {   // the same bands at every rate for windows made by sized()
        W = window; sr = rate; const double b = 48000.0 / (1 << (int)std::lround(std::log2(W * 48000.0 / sr))), top = std::min(16000.0, sr * .42);
        edge.assign(1, 60.0);
        while (edge.back() < top) { const double f = edge.back(); edge.push_back(f + std::max(b, f < 5000 ? f * .0595 : f * .19)); }
        n = (int)edge.size() - 2;
    }
    int most() const { return (W / 2 + 1) * 6; }
    // semis: the pitch the spectrum is read at. Each bin is spread over its own width, so no band falls between two bins
    void ties(double semis, std::vector<Tie>& t) const {
        t.clear(); const double r = std::exp2(semis / 12), b = sr / W; int j = 0;
        for (int k = 1; k <= W / 2; k++) {
            float w[4] = {0, 0, 0, 0}; int first = -1;
            for (int s = -1; s <= 1; s++) {
                const double f = (k + s / 3.0) * b * r; if (f < edge.front() || f >= edge.back()) continue;
                while (j > 0 && edge[(size_t)j] > f) j--;
                while (edge[(size_t)j + 1] <= f) j++;
                const double u = (f - edge[(size_t)j]) / (edge[(size_t)j + 1] - edge[(size_t)j]);   // between middle j - 1 and j of the bands
                if (first < 0) first = j - 1;
                const int o = j - 1 - first; if (o < 0 || o > 2) continue;
                w[o] += (float)((1 - u) / 3); w[o + 1] += (float)(u / 3);
            }
            if (first < -1) continue;
            for (int o = 0; o < 4; o++) if (w[o] > 0 && first + o >= 0 && first + o < n && t.size() < t.capacity()) t.push_back({(uint16_t)k, (uint16_t)(first + o), w[o]});
        }
    }
    void read(const std::vector<Tie>& t, const float* power, float* out) const {
        for (int i = 0; i < n; i++) out[i] = 0;
        for (const Tie& x : t) out[x.band] += x.w * power[x.bin];
        for (int i = 0; i < n; i++) out[i] = std::sqrt(out[i]);
    }
};

// Hits in a sound that passes: a sudden rise of level and brightness over what the last 30 ms had. Fed sample by sample; a hit is
// told about 6 ms after it happened, with its exact place. `place` is a running count of samples.
struct Hits {
    int hop = 64, back = 24; double rise = 8;   // dB
    double sr = 48000, e = 0, d = 0, px = 0, top = 1e-5; int c = 0;
    double lv[64] = {}; long long hopNo = 0; long long quietTill = 0; int waiting = -1;
    std::vector<float> ring; long long w = 0;   // the last samples, to find the exact place
    void init(double rate) { sr = rate; hop = std::max(16, (int)std::lround(64 * sr / 48000)); int n = 1; while (n < hop * 16) n <<= 1; ring.assign((size_t)n, 0.f); reset(); }
    void reset() { e = d = px = 0; c = 0; hopNo = 0; quietTill = 0; top = 1e-5; w = 0; for (double& x : lv) x = -100; std::fill(ring.begin(), ring.end(), 0.f); }
    // true: a hit was found; `at` = how many samples before the newest one it began
    bool feed(float x, int& at) {
        ring[(size_t)(w++ & (long long)(ring.size() - 1))] = x;
        e += (double)x * x; const double q = x - px; px = x; d += q * q * 20;
        if (++c < hop) return false;
        const double a = std::sqrt((e + d) / hop) + 1e-5; c = 0; e = d = 0;
        top = std::max(a, top * std::exp(-hop / (sr * 6)));
        lv[hopNo & 63] = 20 * std::log10(a); hopNo++;
        // the hop looked at stands five behind the newest: the rise may take three more hops
        const long long i = hopNo - 5; if (i < 1 || i < quietTill) return false;
        double mean = 0; int m = 0; for (long long k = std::max(0LL, i - back); k < i; k++) { mean += lv[k & 63]; m++; }
        mean = m ? mean / m : -100; const double hi = std::max(std::max(lv[i & 63], lv[(i + 1) & 63]), std::max(lv[(i + 2) & 63], lv[(i + 3) & 63]));
        if (hi - mean <= rise || hi <= 20 * std::log10(top) - 36 || lv[i & 63] - lv[(i - 1) & 63] <= 1.5) return false;
        quietTill = i + (long long)(.05 * sr / hop);
        // the exact place: where the first quarter of the rise's peak is reached
        const long long from = w - 5LL * hop, till = w - hop; float pk = 0; const long long M = (long long)ring.size() - 1;
        for (long long k = from; k < till; k++) pk = std::max(pk, std::fabs(ring[(size_t)(k & M)] - ring[(size_t)((k - 1) & M)] * .9f));
        long long s = from; while (s < till && std::fabs(ring[(size_t)(s & M)] - ring[(size_t)((s - 1) & M)] * .9f) < .25f * pk) s++;
        at = (int)(w - s); return true;
    }
};

}  // namespace spk
}  // namespace al
