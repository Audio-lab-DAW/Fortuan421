// The app's 12 built-in wavetables (task NB, 6 Dec, QS2's 'NB needs'): ONE copy of the recipes, shared by the
// Wavetable instrument (wtab.cpp, task NI run 5) and Quasar's Matter (quasar.cpp, task QS2). Moved here unchanged
// from wtab.cpp's anonymous namespace (quasar_wt.h was a copy); builtIn's tables are made once per process and
// shared by both instruments. Do not change a recipe: it must stay the app's wtFrame.
#pragma once
#include <array>
#include <cmath>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace al {
namespace inst {
namespace wtt {

constexpr int WTH = 256, WTF = 8, NL = 9, NP = 1024, TW = NP + 3;
const char* const kWtNames[] = {"basic", "pwm", "vowel", "sweep", "bell", "organ", "metal", "growl", "glass", "strings", "sync", "digital"};
constexpr int kNT = 12;


// one frame's harmonic amplitudes (sine parts), the app's wtFrame, energy 1
inline std::array<double, WTH> wtFrame(int ti, int i) {
    std::array<double, WTH> a{};
    const double t = i / double(WTF - 1), PI = 3.141592653589793;
    switch (ti) {
        case 0:   // basic
            for (int n = 1; n < WTH; n++) {
                const double sn = n == 1 ? 1 : 0, tri = n % 2 ? (1.0 / (n * n)) * ((((n - 1) / 2) % 2) ? -1 : 1) : 0, saw = 1.0 / n, sq = n % 2 ? 1.0 / n : 0;
                const double p25 = std::sin(n * PI * .25) / n, p12 = std::sin(n * PI * .125) / n;
                const double S[8] = {sn, tri * 1.2, saw * .7, sq * .8, p25 * .9, p12 * .9, saw, std::pow(std::fabs(std::sin(n * .7)), 2) / std::sqrt((double)n)};
                a[n] = S[i];
            }
            break;
        case 1: { const double d = .5 - t * .45; for (int n = 1; n < WTH; n++) a[n] = std::sin(n * PI * d) / n; } break;
        case 2: {
            static const double V[8][3] = {{800, 1150, 2900}, {400, 1700, 2600}, {270, 2140, 2950}, {450, 800, 2830}, {325, 700, 2530}, {600, 1040, 2250}, {500, 1850, 2450}, {350, 1400, 2500}};
            for (int n = 1; n < WTH; n++) {
                const double f = n * 110.0; double g = 0;
                for (int k = 0; k < 3; k++) { const double c = V[i][k]; g += std::exp(-std::pow((f - c) / (c * .16 + 60), 2)) * (k ? .7 : 1); }
                a[n] = g / std::pow((double)n, .6) * (n == 1 ? 1.4 : 1);
            }
        } break;
        case 3: {
            const double c = 1 + t * t * 26;
            for (int n = 1; n < WTH; n++) { const double d = (n - c) / (1.2 + t * 1.5); a[n] = (1.0 / n) * (1 / (1 + std::max(0.0, n - c) * .35)) * (1 + 3.2 * std::exp(-d * d)); }
        } break;
        case 4: { static const int K[8] = {2, 3, 5, 4, 7, 6, 9, 8}; const int k = K[i]; for (int n = 1; n < WTH; n++) a[n] = (1 / std::pow((double)n, .55)) * (n % k == 0 ? 1 : (n == 1 ? .8 : .13)); } break;
        case 5: {
            static const double D[8][9] = {{1, 0, 0, 0, 0, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0, 0, 0, 0}, {1, 0, 1, 0, 0, 0, 0, 0, 0}, {1, 1, 1, 1, 0, 0, 0, 0, 0}, {1, 0, 1, 0, 1, 0, 0, 0, 0},
                                           {1, 1, 1, 1, 1, 1, 0, 0, 0}, {1, .5, 1, .6, .4, .7, .3, .5, .4}, {1, 1, .8, 1, .7, 1, .6, .8, 1}};
            static const int ix[9] = {1, 2, 3, 4, 6, 8, 10, 12, 16};
            for (int k = 0; k < 9; k++) a[ix[k]] += D[i][k] / (1 + k * .15);
        } break;
        case 6: {
            static const int M[8] = {3, 5, 7, 4, 6, 9, 11, 13}; const int m = M[i];
            for (int n = 1; n < WTH; n++) { const int r = (n * m) % 11; a[n] = (1 / std::pow((double)n, .6)) * (r < 3 ? 1 : .18) + (n % m == 0 ? .5 / n : 0); }
        } break;
        case 7: {
            const double ph = t * PI * 3;
            for (int n = 1; n < WTH; n++) a[n] = (1 / std::pow((double)n, .55)) * (.45 + .55 * std::sin(n * .45 + ph)) * (.5 + .5 * std::sin(n * .13 + ph * 1.7));
        } break;
        case 8: {
            static const std::vector<std::vector<int>> C = {{1}, {1, 3}, {2, 5}, {3, 7}, {4, 9, 14}, {5, 11}, {6, 13, 18}, {8, 16, 21}};
            for (int n = 1; n < WTH; n++) { double g = 0; for (int c : C[i]) g += std::exp(-std::pow((n - c) / 1.7, 2)); a[n] = g / std::pow((double)n, .35); }
        } break;
        case 9: { const double c = 3 + t * 30; for (int n = 1; n < WTH; n++) a[n] = (1.0 / n) * std::exp(-std::pow(n / c, 2)) * (1 + .25 * std::sin(n * 1.7 + i)); } break;
        case 10: { const double s = 1 + t * 5.5; for (int n = 1; n < WTH; n++) a[n] = std::fabs(std::sin(n * PI * s / (s + 1.0))) / n; } break;
        case 11: {
            static const int Q[8] = {2, 3, 4, 5, 6, 8, 10, 12}; const int q = Q[i];
            for (int n = 1; n < WTH; n++) a[n] = (1 / std::pow((double)n, .45)) * (((n * q) & 7) < 3 ? 1 : .15) * ((n & 1) ? 1 : .8);
        } break;
        default: a[1] = 1;
    }
    double e = 0;
    for (int n = 1; n < WTH; n++) e += a[n] * a[n];
    const double k = 1 / std::sqrt(std::max(1e-9, e));
    for (int n = 1; n < WTH; n++) a[n] *= k;
    return a;
}

// a table: 8 frames x 9 levels x 1027 points (one before, two after the 1024 for the cubic read); level l holds the
// harmonics up to 256 >> l (level 0 all 255); every level scaled by the full frame's peak (the app's wtMips)
struct Table { std::vector<float> d; const float* at(int f, int l) const { return d.data() + (size_t)(f * NL + l) * TW; } };

inline std::shared_ptr<const Table> buildTable(const std::vector<std::array<double, WTH>>& A, const std::vector<std::array<double, WTH>>* B) {
    auto T = std::make_shared<Table>();
    T->d.assign((size_t)WTF * NL * TW, 0.f);
    std::vector<double> raw((size_t)NL * NP);
    for (int f = 0; f < WTF; f++) {
        const auto& a = A[f];
        const std::array<double, WTH>* b = B ? &(*B)[f] : nullptr;
        for (int k = 0; k < NP; k++) {
            const double w = 2 * 3.141592653589793 * k / NP, c2 = 2 * std::cos(w);
            double s1 = std::sin(w), s0 = 0, u1 = std::cos(w), u0 = 1, v = 0;
            for (int n = 1; n < WTH; n++) {
                v += a[n] * s1;
                if (b) { v += (*b)[n] * u1; const double q = c2 * u1 - u0; u0 = u1; u1 = q; }
                const double t = c2 * s1 - s0; s0 = s1; s1 = t;
                if ((n & (n - 1)) == 0) { int lg = 0; while ((1 << lg) < n) lg++; raw[(size_t)(8 - lg) * NP + k] = v; }
            }
            raw[k] = v;
        }
        double mx = 1e-9;
        for (int k = 0; k < NP; k++) mx = std::max(mx, std::fabs(raw[k]));
        const double g = 1 / mx;
        for (int l = 0; l < NL; l++) {
            float* o = T->d.data() + (size_t)(f * NL + l) * TW;
            for (int k = -1; k <= NP + 1; k++) o[k + 1] = (float)(raw[(size_t)l * NP + ((k + NP) % NP)] * g);
        }
    }
    return T;
}

inline std::shared_ptr<const Table> builtIn(int ti) {
    static std::once_flag once[kNT];
    static std::shared_ptr<const Table> T[kNT];
    std::call_once(once[ti], [ti] {
        std::vector<std::array<double, WTH>> A;
        for (int f = 0; f < WTF; f++) A.push_back(wtFrame(ti, f));
        T[ti] = buildTable(A, nullptr);
    });
    return T[ti];
}

inline double cubic(const float* w, double t) {   // t in [0,1): the 4-point read of SND-10a
    const double q = t * NP; const int qi = (int)q; const double x = q - qi;
    const double w0 = w[qi], w1 = w[qi + 1], w2 = w[qi + 2], w3 = w[qi + 3];
    return w1 + .5 * x * (w2 - w0 + x * (2 * w0 - 5 * w1 + 4 * w2 - w3 + x * (3 * (w1 - w2) + w3 - w0)));
}

}  // namespace wtt
}  // namespace inst
}  // namespace al
