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

namespace al {
namespace bh2 {

struct BhFft {   // radix-2 complex FFT, in place, tables made once (as core/dev_stft.h's kit, sized at prepare)
    int N = 0; std::vector<int> rev; std::vector<double> cs, sn;
    void init(int n) {
        N = n; rev.assign(n, 0); cs.assign(n / 2, 0); sn.assign(n / 2, 0);
        int b = 0; while ((1 << b) < n) b++;
        for (int i = 0; i < n; i++) { int r = 0; for (int j = 0; j < b; j++) if (i & (1 << j)) r |= 1 << (b - 1 - j); rev[i] = r; }
        for (int i = 0; i < n / 2; i++) { cs[i] = std::cos(al::dsp::kTau * i / n); sn[i] = -std::sin(al::dsp::kTau * i / n); }
    }
    void run(double* re, double* im, bool inv) const {
        for (int i = 0; i < N; i++) { const int j = rev[i]; if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
        for (int s = 2; s <= N; s <<= 1) {
            const int h = s >> 1, st = N / s;
            for (int i = 0; i < N; i += s)
                for (int k = 0; k < h; k++) {
                    const double c = cs[k * st], sg = inv ? -sn[k * st] : sn[k * st];
                    const int a = i + k, d = a + h;
                    const double tr = re[d] * c - im[d] * sg, ti = re[d] * sg + im[d] * c;
                    re[d] = re[a] - tr; im[d] = im[a] - ti; re[a] += tr; im[a] += ti;
                }
        }
        if (inv) { const double g = 1.0 / N; for (int i = 0; i < N; i++) { re[i] *= g; im[i] *= g; } }
    }
};

struct BhDeep {
    static constexpr int kMaxG = 256, kAux = 8;
    int N = 1024, H = 256, NH = 513, wp = 0, cnt = 0, G = 0;
    double sr = 48000, wsum2 = 384;          // sum of w^2 over the window (N x 3/8)
    BhFft fft;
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
    void feed(double yl, double yr, double m, const double* a) {
        inL[wp] = yl; inR[wp] = yr; inM[wp] = m;
        for (int k = 0; k < kAux; k++) aux[k][wp] = (float)a[k];
        wp = (wp + 1) & (N - 1);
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
