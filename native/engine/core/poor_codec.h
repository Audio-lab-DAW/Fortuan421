// A small transform codec that never has enough bits (Bad Signal, 25 Dec 2026): what a tiny MP3 or a poor video call does to a
// sound happens here because of what it does, not as an effect painted on top.
//
//   Blocks    a lapped cosine transform (MDCT) of 512 lines, a sine window over 1024 frames (1024 and 2048 above 70 kHz), middle
//             and side. A hit in the middle of a block smears before itself, as in the real thing.
//   Ears      bands of about two thirds of a Bark. A band hides what lies 14 dB under it, and less of its neighbours: 24 dB a
//             Bark downwards, 9 dB upwards; and nothing is kept that is too soft to be heard.
//   Bits      every band gets its own coarseness from what the ear would not notice, then all of them get coarser together until
//             the block fits into its bits. With few bits whole bands fall silent in one block and come back in the next: the
//             watery warble. The highs are given up first, as encoders do. Holes and how often they come and go are those of a
//             real MP3 encoder at the same bits.
//
// Late by one window. Nothing allocates after make().
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>
#include "../../dsp/al_fft.h"

namespace al {
namespace poor {

struct Codec {
    static constexpr int kMaxBands = 48;
    int M = 512, nb = 0; double sr = 48000;
    dsp::ComplexFft<double> fft;
    std::vector<double> re, im, win, preC, preS, twC, twS, ol, orr;   // ol, orr: what the last block still has to give
    std::vector<double> X[2], raw;
    int edge[kMaxBands + 1]; double bark[kMaxBands], quiet[kMaxBands], spread[kMaxBands][kMaxBands];
    // what the last block was, for the picture
    double kbps = 0, top = 0; int kept = 0, all = 0; bool has[kMaxBands];

    int late() const { return 2 * M; }
    static double toBark(double f) { return 13 * std::atan(.00076 * f) + 3.5 * std::atan((f / 7500) * (f / 7500)); }
    void make(double rate) {
        sr = rate; M = sr > 70000 ? 1024 : 512; const int N = 2 * M;
        fft.init((size_t)N); re.assign((size_t)N, 0); im.assign((size_t)N, 0); win.resize((size_t)N); preC.resize((size_t)N); preS.resize((size_t)N); twC.resize((size_t)M); twS.resize((size_t)M);
        ol.assign((size_t)M, 0); orr.assign((size_t)M, 0); raw.assign((size_t)M, 0); for (auto& x : X) x.assign((size_t)M, 0);
        const double n0 = .5 + .5 * M;
        for (int i = 0; i < N; i++) { win[(size_t)i] = std::sin(M_PI * (i + .5) / N); preC[(size_t)i] = std::cos(M_PI * i / N); preS[(size_t)i] = -std::sin(M_PI * i / N); }
        for (int k = 0; k < M; k++) { const double w = M_PI * (k + .5) / M * n0; twC[(size_t)k] = std::cos(w); twS[(size_t)k] = -std::sin(w); }
        const double line = .5 * sr / M; nb = 0; edge[0] = 0;
        while (edge[nb] < M && nb < kMaxBands) {
            const double b0 = toBark(edge[nb] * line); int e = edge[nb] + 4; while (e < M && toBark(e * line) < b0 + .66) e++;
            edge[++nb] = nb == kMaxBands - 1 ? M : std::min(e, M);
        }
        for (int b = 0; b < nb; b++) {
            const double f = .5 * (edge[b] + edge[b + 1]) * line, k = std::max(.05, f / 1000); bark[b] = toBark(f);
            const double ath = std::min(70.0, 3.64 * std::pow(k, -.8) - 6.5 * std::exp(-.6 * (k - 3.3) * (k - 3.3)) + 1e-3 * k * k * k * k);   // the ear's threshold, dB of sound pressure; a full sine is 96 dB
            quiet[b] = std::pow(10, (ath - 96) / 10) * M * M / 4 * (edge[b + 1] - edge[b]) * .25;
        }
        for (int a = 0; a < nb; a++) for (int b = 0; b < nb; b++) { const double d = bark[b] - bark[a]; spread[a][b] = std::pow(10, -(d < 0 ? -24 * d : 9 * d) / 10); }
    }
    void clear() { std::fill(ol.begin(), ol.end(), 0.0); std::fill(orr.begin(), orr.end(), 0.0); }
    static double cost(double q) { return q < .5 ? .3 : q < 1.5 ? 2.6 : 2 * std::log2(q) + 3.2; }

    // the lines of both channels, squeezed into the bits of `rate` kbit/s; above `cut` Hz nothing is kept
    void squeeze(double rate, double cut) {
        const double bits = std::max(1.5, rate - 2) * 1000 * M / sr; const int lines = std::clamp((int)(cut / (.5 * sr / M)), 8, M);
        double E[2][kMaxBands], T[2][kMaxBands];
        for (int c = 0; c < 2; c++) for (int b = 0; b < nb; b++) { double e = 0; for (int i = edge[b]; i < edge[b + 1]; i++) e += X[c][(size_t)i] * X[c][(size_t)i]; E[c][b] = e; }
        for (int c = 0; c < 2; c++) for (int b = 0; b < nb; b++) { double t = 0; for (int a = 0; a < nb; a++) t += E[c][a] * spread[a][b]; T[c][b] = std::max(quiet[b], t * .04); }
        // the side is only there where the middle does not hide it
        for (int b = 0; b < nb; b++) T[1][b] = std::max(T[1][b], .02 * E[0][b]);
        double step[2][kMaxBands];
        auto fit = [&](double g) {
            double u = 0;
            for (int c = 0; c < 2; c++) for (int b = 0; b < nb && edge[b] < lines; b++) {
                const int e = std::min(edge[b + 1], lines); const double s = std::sqrt(12 * T[c][b] * g / (edge[b + 1] - edge[b])), k = 1 / s; step[c][b] = s; double v = 0; bool any = false;
                for (int i = edge[b]; i < e; i++) { const double q = std::floor(std::fabs(X[c][(size_t)i]) * k + .4054); if (q >= 1) any = true; v += cost(q); }
                u += any ? v + 4 : 1;
                if (u > 4 * bits) return u;
            }
            return u; };
        double lo = 0, hi = 60;                              // dB coarser than what the ear would allow
        if (fit(1) > bits) { for (int i = 0; i < 8; i++) { const double m = .5 * (lo + hi); if (fit(std::pow(10, m / 10)) > bits) lo = m; else hi = m; } fit(std::pow(10, hi / 10)); }
        kept = all = 0;
        for (int b = 0; b < nb; b++) has[b] = false;
        for (int c = 0; c < 2; c++) for (int b = 0; b < nb; b++) {
            bool any = false;
            for (int i = edge[b]; i < edge[b + 1]; i++) {
                double& x = X[c][(size_t)i]; if (i >= lines) { x = 0; continue; }
                const double q = std::floor(std::fabs(x) / step[c][b] + .4054); if (q >= 1) any = true; x = std::copysign(q * step[c][b], x);
            }
            if (!c && edge[b] < lines) { all++; kept += any; has[b] = any; }
        }
        kbps = rate; top = cut;
    }
    // one block: 2 M frames in (inL, inR: windowed here), M frames out
    template <class In, class Fn> void block(In in, Fn work, float* oL, float* oR) {
        const int N = 2 * M;
        for (int i = 0; i < N; i++) { float l, r; in(i, l, r); const double a = l * win[(size_t)i], b = r * win[(size_t)i]; re[(size_t)i] = a * preC[(size_t)i] - b * preS[(size_t)i]; im[(size_t)i] = a * preS[(size_t)i] + b * preC[(size_t)i]; }
        fft.run(re.data(), im.data(), false);
        for (int k = 0; k < M; k++) {
            const size_t j = (size_t)k, m = (size_t)(N - 1 - k); const double c = twC[j], s = twS[j];
            const double x = .5 * (re[j] * c - im[j] * s + re[m] * c + im[m] * s), y = .5 * (re[j] * s + im[j] * c - re[m] * s + im[m] * c);
            X[0][j] = .5 * (x + y); X[1][j] = .5 * (x - y);
        }
        work();
        for (int k = 0; k < M; k++) {
            const size_t j = (size_t)k, m = (size_t)(N - 1 - k); const double x = .5 * (X[0][j] + X[1][j]), y = .5 * (X[0][j] - X[1][j]), c = twC[j], s = -twS[j];
            re[j] = x * c - y * s; im[j] = x * s + y * c; re[m] = x * c + y * s; im[m] = -x * s + y * c;
        }
        fft.run(re.data(), im.data(), true);                 // divides by N
        const double g = 2.0 * N / M;
        for (int i = 0; i < N; i++) {
            const size_t j = (size_t)i; const double c = preC[j], s = -preS[j], w = win[j] * g, l = (re[j] * c - im[j] * s) * w, r = (re[j] * s + im[j] * c) * w;
            if (i < M) { oL[i] = (float)(ol[j] + l); oR[i] = (float)(orr[j] + r); } else { ol[(size_t)(i - M)] = l; orr[(size_t)(i - M)] = r; }
        }
    }
};

}  // namespace poor
}  // namespace al
