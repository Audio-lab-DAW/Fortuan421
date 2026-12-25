// SPDX-License-Identifier: GPL-3.0-or-later
// A sound that was dropped into Canvas (25 Dec 2026; native/instruments/canvs.cpp): it lies under the picture, and where something is painted or wiped it
// is silent. Taken apart into 120 narrow bands that add up to the sound again; each is kept as a slow turning number (how loud, and its phase), read at
// any speed, forwards, backwards or standing still.
//
// At its own speed and pitch the bands give back the sound itself (-60 dB and better, the lab's numbers). At another speed every crest of the spectrum
// keeps its pitch and its neighbours turn with it (J. Laroche and M. Dolson, "Improved phase vocoder time-scale modification of audio", 1999), and at a hit
// all bands fall back into step, so that an attack stays one. In the song's notes each crest is moved to the nearest one that is allowed.
//
// of() works off the audio thread (0.1 s for a bar or two); Reader::play() allocates nothing.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>
#include "../../dsp/al_fft.h"
#include "song_notes.h"

namespace al {
namespace canvas {

struct Sound {
    static constexpr double kMost = 24;                             // seconds of one channel; of two half as many
    struct Band { double hz = 0, rate = 0, note = 0; float scale = 1; bool fine = false; int n = 0; std::vector<int16_t> d[2]; };   // d: real and imaginary part in turn
    std::vector<Band> band; int channels = 1; double sec = 0; std::vector<double> hits;
    bool ready() const { return !band.empty(); }

    static double step(double f) { return std::min(250., std::max(20., f * .0595)); }   // how far to the next band
    static size_t good(size_t n) { for (;; n++) { size_t m = n; while (m % 2 == 0) m /= 2; if (m == 1 || m == 3 || m == 9) return n; } }   // what the transform is quick at

    static std::shared_ptr<const Sound> make(const std::vector<float>& L, const std::vector<float>* R, double sr) {
        auto s = std::make_shared<Sound>(); s->channels = R && R->size() == L.size() && *R != L ? 2 : 1;
        const size_t len = std::min(L.size(), (size_t)(kMost / s->channels * sr)); if (len < 64) return s;
        s->sec = len / sr; const size_t N = good(len + (size_t)(.1 * sr)) + (good(len + (size_t)(.1 * sr)) & 1); const double T = N / sr;
        std::vector<std::complex<double>> X[2]; dsp::RealFft<double> fft(N); double e = 0, top = 0;
        for (int c = 0; c < s->channels; c++) {
            const std::vector<float>& x = c ? *R : L; std::vector<double> t(N, 0.0); for (size_t i = 0; i < len; i++) { t[i] = x[i]; e += t[i] * t[i]; top = std::max(top, std::fabs(t[i])); }
            const size_t end = std::min<size_t>(len, (size_t)(.003 * sr)); for (size_t i = 0; i < end; i++) t[len - 1 - i] *= (double)i / end;
            X[c].resize(N / 2 + 1); fft.forward(t.data(), X[c].data());
        }
        const double rms = std::sqrt(e / (len * s->channels)), up = rms > 1e-9 ? std::min(.16 / rms, .9 / top) : 0;
        std::vector<double> at; for (double f = 25; f < std::min(20000., .46 * sr); f += step(f)) at.push_back(std::round(f * T) / T);   // on a place of the spectrum
        for (size_t k = 0; k < at.size(); k++) {
            const double c = at[k], lo = k ? at[k - 1] : 0, hi = k + 1 < at.size() ? at[k + 1] : c + step(c); const long b0 = (long)std::ceil(lo * T), b1 = std::min<long>((long)N / 2, (long)std::floor(hi * T)), bc = std::lround(c * T);
            Band b; b.hz = c; b.note = 69 + 12 * std::log2(c / 440); b.fine = std::max(c - lo, hi - c) > 107;
            const size_t M = good((size_t)(6.2 * (double)(b1 - b0 + 1)) + 8); b.rate = M / T; b.n = (int)std::min<size_t>(M, (size_t)std::ceil(s->sec * b.rate) + 4);
            std::vector<std::complex<double>> z[2]; double most = 1e-12;
            for (int ch = 0; ch < s->channels; ch++) {
                std::vector<std::complex<double>> S(M); for (long q = b0; q <= b1; q++) {
                    const double f = q / T, w = f < c ? (k ? .5 - .5 * std::cos(3.14159265358979 * (f - lo) / (c - lo)) : 1) : .5 + .5 * std::cos(3.14159265358979 * (f - c) / (hi - c));
                    S[(size_t)((q - bc + (long)M) % (long)M)] = X[ch][(size_t)q] * (w * 2 / N * up);
                }
                std::vector<double> re(M), im(M); for (size_t i = 0; i < M; i++) { re[i] = S[i].real(); im[i] = S[i].imag(); }
                dsp::ComplexFft<double>(M).run(re.data(), im.data(), true); z[ch].resize(M); for (size_t i = 0; i < M; i++) z[ch][i] = std::complex<double>(re[i], im[i]) * (double)M; for (auto& v : z[ch]) most = std::max(most, std::max(std::fabs(v.real()), std::fabs(v.imag())));
            }
            b.scale = (float)(most / 32000);
            for (int ch = 0; ch < s->channels; ch++) { b.d[ch].resize((size_t)(b.n + 3) * 2); for (int i = 0; i < b.n; i++) { const auto v = z[ch][(size_t)i] / (double)b.scale; b.d[ch][(size_t)(i + 1) * 2] = (int16_t)std::lround(v.real()); b.d[ch][(size_t)(i + 1) * 2 + 1] = (int16_t)std::lround(v.imag()); } }
            s->band.push_back(std::move(b));
        }
        s->findHits();
        return s;
    }
    // the same sound again (a change in the song makes the instrument anew) is not taken apart again
    static std::shared_ptr<const Sound> of(const std::shared_ptr<const std::vector<float>>& L, const std::shared_ptr<const std::vector<float>>& R, double sr) {
        if (!L) return nullptr;
        struct Kept { std::weak_ptr<const std::vector<float>> l; double sr; std::weak_ptr<const Sound> s; }; static std::mutex m; static std::vector<Kept> kept;
        { std::lock_guard<std::mutex> g(m); for (size_t i = 0; i < kept.size();) { auto l = kept[i].l.lock(); auto s = kept[i].s.lock(); if (!l || !s) { kept.erase(kept.begin() + (long)i); continue; } if (l == L && kept[i].sr == sr) return s; i++; } }
        auto s = make(*L, R.get(), sr); std::lock_guard<std::mutex> g(m); kept.push_back({L, sr, s}); return s;
    }
    // where the loudness of many bands jumps at once
    void findHits() {
        constexpr double D = .005; const int n = (int)(sec / D); std::vector<float> up((size_t)std::max(0, n), 0.f); std::vector<double> was(band.size(), -90.0);
        for (int i = 0; i < n; i++) { double s = 0, w = 0; for (size_t k = 0; k < band.size(); k++) { std::complex<float> z[2]; at(band[k], i * D, z); const double v = 10 * std::log10((double)std::norm(z[0]) + std::norm(z[1]) + 1e-9), d = v - was[k]; s += std::min(20.0, std::max(0.0, d)) * std::max(0.0, v + 60); w += 60; was[k] = std::max(v, was[k] - 1.2); } up[(size_t)i] = (float)(s / std::max(1.0, w)); }
        double mean = 0; for (float v : up) mean += v; mean /= std::max(1, n);
        for (int i = 1; i + 1 < n; i++) if (up[(size_t)i] > 3 * mean + .15 && up[(size_t)i] >= up[(size_t)i - 1] && up[(size_t)i] > up[(size_t)i + 1] && (hits.empty() || i * D - hits.back() > .04)) hits.push_back(i * D - .004);
    }
    // a band at a moment, four places of it joined (Lagrange)
    inline void at(const Band& b, double t, std::complex<float>* o) const {
        const double p = t * b.rate; if (!(p >= 0) || p >= b.n - 1) { o[0] = o[1] = 0; return; }
        const int i = (int)p; const float u = (float)(p - i), a = u + 1, c = u - 1, d = u - 2, w0 = -u * c * d * (1 / 6.f), w1 = a * c * d * .5f, w2 = -a * u * d * .5f, w3 = a * u * c * (1 / 6.f);
        o[1] = 0; for (int ch = 0; ch < channels; ch++) { const int16_t* q = &b.d[ch][(size_t)i * 2]; o[ch] = {b.scale * (w0 * q[0] + w1 * q[2] + w2 * q[4] + w3 * q[6]), b.scale * (w0 * q[1] + w1 * q[3] + w2 * q[5] + w3 * q[7])}; }
    }
};

struct Reader {
    static constexpr int MB = 160, SEG = 4;
    double tau = 0, old = 0, fade = 1; bool begun = false; float turn[MB], rot[MB], g[MB], pitch[MB]; size_t hit = 0;   // turn: the band's own carrier; rot: how far it was turned away from where the sound has it

    void start() { begun = false; fade = 1; for (int k = 0; k < MB; k++) { turn[k] = rot[k] = g[k] = 0; pitch[k] = 1; } }

    // CT samples more. c: where the line is, 0..1; dx: how far it went in them; tr: semitones up; mask: how open each row is; notes: the allowed ones, 0 = as they are
    void play(const Sound& S, double level, double c, double dx, double dt, int CT, double sr, double tr, double lo, double rs, const float* mask, int notes, float* oL, float* oR) {
        const int n = std::min(MB, (int)S.band.size()); const double go = dx * S.sec, to = c * S.sec + .5 * go, P0 = std::exp2(tr / 12), v = go / dt;
        if (!begun) { tau = to - go; begun = true; fade = 1; }
        if (std::fabs(tau + go - to) > .008) { old = tau; tau = to - go; fade = 0; } else if (fade >= 1) tau += (to - go - tau) * .02;   // the line jumped: the old place goes on for 6 ms
        const double f0 = fade, f1 = std::min(1.0, fade + dt / .006); auto sm = [](double x) { return x * x * (3 - 2 * x); }; const bool two = f0 < 1; const float w0 = (float)sm(f0), w1 = (float)sm(f1);
        // ---- how the bands turn on: a crest at its pitch, its neighbours with it
        const bool moves = std::fabs(v - 1) > 1e-6 || notes || std::fabs(P0 - 1) > 1e-6; float dRot[MB] = {};
        if (moves) {
            float m[MB], f[MB]; const double half = tau + .5 * go;
            for (int k = 0; k < n; k++) { const auto& b = S.band[(size_t)k]; std::complex<float> a[2], z[2]; const double e = .2 / b.rate; S.at(b, half - e, a); S.at(b, half + e, z); const std::complex<float> q = std::conj(a[0]) * z[0] + std::conj(a[1]) * z[1]; m[k] = std::abs(q); f[k] = (float)(b.hz + (m[k] > 1e-14f ? std::arg(q) / (6.283185307 * 2 * e) : 0)); }
            bool struck = false; if (v > 0) { while (hit > 0 && S.hits[std::min(hit, S.hits.size()) - 1] >= tau) hit--; while (hit < S.hits.size() && S.hits[hit] < tau) hit++; struck = hit < S.hits.size() && S.hits[hit] < tau + go; }
            const float pull = (float)(1 - std::exp(-dt / .012)), pk = (float)(1 - std::exp(-dt / .015));
            for (int a = 0; a < n;) {   // from valley to valley
                int p = a; while (p + 1 < n && m[p + 1] >= m[p]) p++; int e = p + 1; while (e < n && m[e] <= m[e - 1] && !(e + 1 < n && m[e + 1] > m[e])) e++; if (e < n && e > p + 1 && m[e] <= m[e - 1]) e++;
                double P = P0; const double hz = std::max(20.f, f[p]);
                if (notes) { const double q = 69 + 12 * std::log2(hz / 440) + tr; const int s = SongNotes::snap((int)std::lround(q), (uint16_t)notes); P = 440 * std::exp2((s - 69) / 12.0) / hz; }
                pitch[p] += ((float)P - pitch[p]) * pk; const float turnP = (float)(hz * (pitch[p] - v) * dt);
                for (int k = a; k < std::max(e, a + 1); k++) { if (k != p) pitch[k] += (pitch[p] - pitch[k]) * pk; float d = turnP; const float away = rot[p] - rot[k], w = away - std::round(away); if (k != p) d += w * pull; if (struck) d = turnP - (rot[k] - std::round(rot[k])); dRot[k] = d; }
                a = std::max(e, a + 1);
            }
        } else for (int k = 0; k < n; k++) pitch[k] = 1;
        // ---- the bands, four at a time
        typedef float F4 __attribute__((vector_size(16))); auto all = [](float x) { return F4{x, x, x, x}; }; auto ld = [](const float* p) { F4 q; std::memcpy(&q, p, 16); return q; };
        const float inv = 1.f / (float)CT;
        for (int b0 = 0; b0 < n; b0 += 4) {
            alignas(16) float g0[4] = {}, g1[4] = {}, cs[4] = {1, 1, 1, 1}, sn[4] = {}, wc[4] = {1, 1, 1, 1}, ws[4] = {}; alignas(16) float re[2][SEG + 3][4] = {}, im[2][SEG + 3][4] = {}; bool any = false; const bool fine = S.band[(size_t)std::min(n - 1, b0 + 3)].fine; const int seg = fine ? SEG : 1, len = CT / seg;
            for (int j = 0; j < 4 && b0 + j < n; j++) {
                const int k = b0 + j; const auto& b = S.band[(size_t)k];
                const double r = (b.note - lo) / rs; float open = 1; if (r > -.5 && r < 191.5) { const int i = std::max(0, std::min(190, (int)r)); const float u = std::min(1.f, std::max(0.f, (float)(r - i))); open = mask[i] + (mask[i + 1] - mask[i]) * u; }
                const double out = b.hz * pitch[k] / sr; if (out > .47) open = 0; else if (out > .43) open *= (float)((.47 - out) * 25);
                g0[j] = g[k]; g1[j] = (float)level * open; g[k] = g1[j]; const double d = b.hz * go + dRot[k];
                const double w = 6.283185307179586 * turn[k], q = 6.283185307179586 * d / CT; cs[j] = (float)std::cos(w); sn[j] = (float)std::sin(w); wc[j] = (float)std::cos(q); ws[j] = (float)std::sin(q);
                double t = turn[k] + d; turn[k] = (float)(t - std::floor(t)); rot[k] += dRot[k]; rot[k] -= std::round(rot[k]);
                if (g0[j] == 0 && g1[j] == 0) continue;
                any = true;
                for (int s = -1; s <= seg + 1; s++) {
                    std::complex<float> z[2]; const double u = (double)s / seg; S.at(b, tau + go * u, z);
                    if (two) { std::complex<float> y[2]; S.at(b, old + go * u, y); const double ang = 6.283185307179586 * b.hz * (old - tau); const std::complex<float> back((float)std::cos(ang), (float)std::sin(ang)); const float w2 = std::min(1.f, std::max(0.f, w0 + (w1 - w0) * (float)u)); for (int ch = 0; ch < 2; ch++) z[ch] = z[ch] * w2 + y[ch] * back * (1 - w2); }
                    for (int ch = 0; ch < 2; ch++) { re[ch][s + 1][j] = z[ch].real(); im[ch][s + 1][j] = z[ch].imag(); }
                }
            }
            if (!any) continue;
            F4 co = ld(cs), si = ld(sn), gg = ld(g0); const F4 a = ld(wc), bb = ld(ws), dg = (ld(g1) - gg) * all(inv); const int chs = S.channels;
            for (int s = 0, i = 0; s < seg; s++) {
                F4 A[2][4], B[2][4];                                     // the cubic through four moments
                for (int ch = 0; ch < chs; ch++) for (int w = 0; w < 2; w++) { auto& src = w ? im : re; const F4 y0 = ld(src[ch][s]), y1 = ld(src[ch][s + 1]), y2 = ld(src[ch][s + 2]), y3 = ld(src[ch][s + 3]); F4* o = w ? B[ch] : A[ch];
                    o[0] = y1; o[1] = y2 - y0 * all(1 / 3.f) - y1 * all(.5f) - y3 * all(1 / 6.f); o[2] = (y0 + y2) * all(.5f) - y1; o[3] = (y3 - y0) * all(1 / 6.f) + (y1 - y2) * all(.5f); }
                for (int k = 0; k < len; k++, i++) {
                    const F4 nx = co * a - si * bb; si = si * a + co * bb; co = nx; gg += dg; const F4 u = all((float)(k + 1) / (float)len);
                    F4 y = gg * (co * (A[0][0] + u * (A[0][1] + u * (A[0][2] + u * A[0][3]))) - si * (B[0][0] + u * (B[0][1] + u * (B[0][2] + u * B[0][3])))); const float l = y[0] + y[1] + y[2] + y[3]; oL[i] += l;
                    if (chs == 2) { y = gg * (co * (A[1][0] + u * (A[1][1] + u * (A[1][2] + u * A[1][3]))) - si * (B[1][0] + u * (B[1][1] + u * (B[1][2] + u * B[1][3])))); oR[i] += y[0] + y[1] + y[2] + y[3]; } else oR[i] += l;
                }
            }
        }
        tau += go; old += go; fade = f1;
    }
};

}  // namespace canvas
}  // namespace al
