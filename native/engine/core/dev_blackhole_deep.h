// Black Hole ('bhole'), task BH2 E5b: Quality Deep (docs/black-hole-dsp.md 1.6 and 2.5). The Live path runs in front with
// fourth-root band gains (half the fall); this STFT does the other half: N = 1024, hop 256 at 44.1 / 48 kHz (2048 / 512 at
// 88.2 / 96 kHz, 4096 / 1024 above: the same length in ms), periodic Hann in and out, overlap-add / 1.5. Every bin of a group
// is multiplied by the group's smoothed sqrt(G). The groups' levels come from an STFT of the untouched input (mono), their
// onsets from the Live detector through a look of N / 4 (the owner's deepHop). Left and right go through one complex FFT
// (z = L + i R): the gains are real and the same for both channels, so G Z = G L + i G R.
// The kept path comes out exactly N frames late; the owner delays everything else it adds (ring, ghosts, orbit, Hawking, the
// swallowed sound, the dry sound for Mix) by the same N through 'aux'. N is reported as latency.
// Real-time: every buffer is sized in prepare(); process-time code only reads and writes them.
#pragma once
#include <cmath>
#include <vector>
#include "../../dsp/al_dsp.h"
#include "../../dsp/al_fft.h"
#include "../../dsp/al_v2.h"

namespace al {
namespace bh2 {

struct BhDeep {
    static constexpr int kMaxG = 256, kAux = 8;
    int N = 1024, H = 256, NH = 513, wp = 0, cnt = 0, G = 0;
    double sr = 48000, wsum2 = 384;          // sum of w^2 over the window (N x 3/8)
    al::dsp::ComplexFft<double> fft;
    std::vector<double> win, inL, inR, inM, outL, outR, re, im, mr, mi, bg;   // bg: the gain per bin
    std::vector<float> aux[kAux];
    int gFirst[kMaxG + 1] = {}; double gCen[kMaxG] = {}, gPos[kMaxG] = {}, E[kMaxG] = {};
    double gain[kMaxG] = {};                 // sqrt(G_j), set by the owner each hop

    void prepare(double rate) {
        sr = rate;
        N = rate <= 50000 ? 1024 : rate <= 100000 ? 2048 : 4096; H = N / 4; NH = N / 2 + 1;
        fft.init(N); win.assign(N, 0); wsum2 = 0;
        for (int i = 0; i < N; i++) { win[i] = 0.5 - 0.5 * std::cos(al::dsp::kTau * i / N); wsum2 += win[i] * win[i]; }
        for (auto* v : {&inL, &inR, &inM, &outL, &outR, &re, &im, &mr, &mi}) v->assign(N, 0.0);
        bg.assign(NH, 1.0);
        for (auto& a : aux) a.assign(N, 0.f);
        for (double& g : gain) g = 1;
        wp = cnt = 0;
    }
    void reset() {
        for (auto* v : {&inL, &inR, &inM, &outL, &outR}) std::fill(v->begin(), v->end(), 0.0);
        for (auto& a : aux) std::fill(a.begin(), a.end(), 0.f);
        wp = cnt = 0;
    }
    // dsp 1.6: groups on the ERB scale from 0 Hz; first bin of group j = max(round(e_j / bin width), first of j-1 + 1)
    static double erb(double f) { return 21.4 * std::log10(1 + 0.00437 * f); }
    static double erbInv(double e) { return (std::pow(10.0, e / 21.4) - 1) / 0.00437; }
    void groups(int grain) {
        const double bw = sr / N, top = erb(sr / 2);
        G = 0; int prev = -1;
        for (int j = 0; j < grain && j < kMaxG; j++) {
            int b = (int)std::lround(erbInv(j * top / grain) / bw);
            if (b <= prev) b = prev + 1;
            if (b >= NH) break;
            gFirst[G++] = b; prev = b;
        }
        gFirst[G] = NH;
        for (int j = 0; j < G; j++) {
            gCen[j] = std::max(20.0, 0.5 * (gFirst[j] + gFirst[j + 1] - 1) * bw);
            gPos[j] = G > 1 ? (double)j / (G - 1) : 0.5;
        }
    }
    int latency() const { return N; }
    // Live: the rings keep the recent sound (no transform), so switching to Deep starts from it without a step; only the
    // output is cleared (the owner holds its output down for N frames while the overlap-add fills)
    void feed(int m, const al::dsp::V2* y, const double (*x)[2], const al::dsp::V2* a0, const al::dsp::V2* a1, const al::dsp::V2* a2, const al::dsp::V2* a3) {
        const al::dsp::V2* const src[4] = {a0, a1, a2, a3};
        for (int i = 0; i < m;) {
            const int n = std::min(m - i, N - wp);   // up to the rings' end
            for (int j = 0; j < n; j++) { inL[wp + j] = y[i + j][0]; inR[wp + j] = y[i + j][1]; inM[wp + j] = 0.5 * (x[i + j][0] + x[i + j][1]); }
            for (int k = 0; k < 4; k++) { float *l = aux[2 * k].data() + wp, *r = aux[2 * k + 1].data() + wp; for (int j = 0; j < n; j++) { l[j] = (float)src[k][i + j][0]; r[j] = (float)src[k][i + j][1]; } }
            wp = (wp + n) & (N - 1); i += n;
        }
    }
    void clearOut() { std::fill(outL.begin(), outL.end(), 0.0); std::fill(outR.begin(), outR.end(), 0.0); cnt = 0; }
    // one sample: the front's kept sound (yl, yr), the untouched input's mono sum (m), the extras to delay (a); returns the kept
    // sound and the extras N frames late. hop(E) is called with the group levels once per hop; it sets gain[].
    template <class Hop>
    void tick(double yl, double yr, double m, const double* a, double& ol, double& orr, double* ao, Hop&& hop) {
        const double g = 1.0 / 1.5;
        ol = outL[wp] * g; orr = outR[wp] * g; outL[wp] = outR[wp] = 0;
        inL[wp] = yl; inR[wp] = yr; inM[wp] = m;
        for (int k = 0; k < kAux; k++) { ao[k] = aux[k][wp]; aux[k][wp] = (float)a[k]; }
        wp = (wp + 1) & (N - 1);
        if (++cnt >= H) { cnt = 0; frame(hop); }
    }
    template <class Hop>
    void frame(Hop&& hop) {
        // the group levels of the untouched input (E_j = sqrt(4 sum |X|^2 / (N sum w^2)): a sine reads its amplitude)
        for (int i = 0; i < N; i++) { const int s = (wp + i) & (N - 1); mr[i] = inM[s] * win[i]; mi[i] = 0; }
        fft.run(mr.data(), mi.data(), false);
        const double nE = 4.0 / (N * wsum2);
        for (int j = 0; j < G; j++) {
            double acc = 0;
            for (int b = gFirst[j]; b < gFirst[j + 1]; b++) acc += mr[b] * mr[b] + mi[b] * mi[b];
            E[j] = std::sqrt(acc * nE);
        }
        hop(E, G);
        for (int j = 0; j < G; j++) for (int b = gFirst[j]; b < gFirst[j + 1]; b++) bg[b] = gain[j];
        // left and right in one complex FFT; real gains, mirrored
        for (int i = 0; i < N; i++) { const int s = (wp + i) & (N - 1); re[i] = inL[s] * win[i]; im[i] = inR[s] * win[i]; }
        fft.run(re.data(), im.data(), false);
        re[0] *= bg[0]; im[0] *= bg[0];
        for (int b = 1; b < NH; b++) { const double x = bg[b]; re[b] *= x; im[b] *= x; if (b < N / 2) { re[N - b] *= x; im[N - b] *= x; } }
        fft.run(re.data(), im.data(), true);
        for (int i = 0; i < N; i++) { const int s = (wp + i) & (N - 1); outL[s] += re[i] * win[i]; outR[s] += im[i] * win[i]; }
    }
};

}  // namespace bh2
}  // namespace al
