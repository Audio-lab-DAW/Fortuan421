// Cortex's room (task CX-E4): the learned room impulse of a v2 model (docs/cortex-dsp.md 7.5: y = dry + dry * room) by a
// uniform partitioned convolution with no added delay: partition 0 (128 taps) directly in time, partitions 1.. by overlap-save
// FFTs of 256 on whole past blocks (so their part of the current block is ready when the block starts). One per device, after
// the voices are summed. The impulse is made for the device's rate and Room size (`rsize`: the impulse stretched in time,
// level kept by 1 / sqrt(size)); the model's own rate is 48 kHz. Light models cut it at 0.15 s (5 ms fade). A base model plays
// the mean of its rooms.
//
// make() allocates everything for the longest impulse (control side). A new impulse (another model, Room size, rate) is
// prepared on the audio thread a few partitions per block into the second set of spectra and swapped in when complete, so a
// turned knob never costs more than a few small FFTs in one block and never allocates.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include "cortex_dsp.h"
#include "cortex_model.h"

namespace al {
namespace crx {

struct Room {
    static constexpr int B = 128, N = 2 * B, NB = B + 1;    // block, FFT size, bins kept (real input)
    static constexpr int kPrepPerBlock = 12;                  // partitions prepared per block while a new impulse is made
    Fft fft; std::vector<Cpx> tw, ta, tb;                     // scratch
    int maxP = 0;
    // spectra of partitions 1..P-1 (two sets: playing, being prepared), the frequency-domain delay line of input blocks
    std::vector<Cpx> H[2]; int P[2] = {0, 0}; int cur = 0;
    std::vector<float> h0[2];                                 // partition 0 taps (time domain), per set
    std::vector<Cpx> fdl; int fdlHead = 0;                    // maxP spectra of [block j-1, block j]
    std::vector<float> xin, prev, yblk; int pos = 0;          // the input block being filled, the previous block, FFT part of the output block
    std::vector<float> hist;                                  // the last B input samples before the block (for partition 0)
    // the impulse in preparation
    const Model* srcM = nullptr; double srcSize = 0, sr = 48000; bool srcLight = false;
    const Model* want = nullptr; double wantSize = 1; bool wantLight = false; int prepAt = -1, prepP = 0;
    bool any = false;

    void make(double rate) {
        sr = rate;
        const int maxTaps = (int)std::ceil(kRoomLen * (sr / 48000.0) * 4.0) + B;   // Room size 400 %
        maxP = (maxTaps + B - 1) / B + 1;
        fft.make(N); tw.resize(N); ta.resize(N); tb.resize(N);
        for (int s = 0; s < 2; s++) { H[s].assign((size_t)maxP * NB, {0.f, 0.f}); h0[s].assign(B, 0.f); P[s] = 0; }
        fdl.assign((size_t)maxP * NB, {0.f, 0.f}); fdlHead = 0;
        xin.assign(B, 0.f); prev.assign(B, 0.f); yblk.assign(B, 0.f); hist.assign(B, 0.f); pos = 0;
        srcM = want = nullptr; prepAt = -1; any = false;
    }
    void clear() {
        if (maxP == 0) return;
        std::fill(fdl.begin(), fdl.end(), Cpx{0.f, 0.f}); std::fill(xin.begin(), xin.end(), 0.f); std::fill(prev.begin(), prev.end(), 0.f);
        std::fill(yblk.begin(), yblk.end(), 0.f); std::fill(hist.begin(), hist.end(), 0.f); pos = 0; fdlHead = 0;
    }
    // the impulse's tap n at the device rate: the model's 48 kHz impulse (the mean of its rows) read at n 48000 / (sr size),
    // linear, times 48000 / sr (same frequency response at any rate) / sqrt(size); Light: cut at 0.15 s with a 5 ms fade
    static float tap(const Model* M, double size, bool light, double sr, long n) {
        const double u = n * 48000.0 / (sr * size);
        const int len = light ? 7200 : kRoomLen;
        if (u >= len - 1) return 0.f;
        const int i = (int)u; const double f = u - i, rows = std::max(1, M->roomRows);
        double a = 0, b = 0;
        for (int r = 0; r < (int)rows; r++) { const float* p = M->room.data() + (size_t)r * kRoomLen; a += p[i]; b += p[i + 1]; }
        double v = (a + (b - a) * f) / rows * (48000.0 / sr) / std::sqrt(size);
        if (light && u > len - 240) v *= (len - u) / 240.0;
        return (float)v;
    }
    int partitions(const Model* M, double size, bool light) const {
        const long taps = (long)std::ceil(((light ? 7200 : kRoomLen) - 1) * sr * size / 48000.0);
        return std::min(maxP, (int)((taps + B - 1) / B));
    }
    // prepare partition p (>= 1) of the wanted impulse into set s
    void prepOne(int s, int p) {
        for (int i = 0; i < N; i++) ta[i] = {i < B ? tap(want, wantSize, wantLight, sr, (long)p * B + i) : 0.f, 0.f};
        fft.forward(ta.data(), tb.data());
        std::memcpy(&H[s][(size_t)p * NB], tb.data(), sizeof(Cpx) * NB);
    }
    // ask for an impulse (audio thread or control side); `now` = make it in one go (control side)
    void request(const Model* M, double size, bool light, bool now) {
        const bool has = maxP > 0 && M && M->v2 && !M->room.empty();
        if (!has) { want = nullptr; any = false; srcM = nullptr; prepAt = -1; return; }
        if (M == srcM && std::fabs(size - srcSize) < 1e-3 && light == srcLight && prepAt < 0) return;
        if (prepAt >= 0 && M == want && std::fabs(size - wantSize) < 1e-3 && light == wantLight) { if (now) finishPrep(); return; }
        want = M; wantSize = size; wantLight = light; prepP = partitions(M, size, light); prepAt = 1;
        const int s = 1 - cur;
        for (int i = 0; i < B; i++) h0[s][i] = tap(M, size, light, sr, i);
        if (now) finishPrep();
    }
    void finishPrep() { while (prepAt >= 0) step(1 << 30); }
    void step(int budget) {
        if (prepAt < 0) return;
        const int s = 1 - cur;
        for (; prepAt < prepP && budget > 0; prepAt++, budget--) prepOne(s, prepAt);
        if (prepAt >= prepP) { P[s] = prepP; cur = s; srcM = want; srcSize = wantSize; srcLight = wantLight; prepAt = -1; any = true; }
    }
    // the wet part for n samples of dry input x (added to y). Zero added delay.
    void process(const float* x, float* y, int n, double wet) {
        if (!any) { if (prepAt >= 0) step(kPrepPerBlock); return; }
        const float g = (float)wet;
        for (int i = 0; i < n; i++) {
            if (pos == 0) blockStart();
            xin[pos] = x[i];
            // partition 0, directly: sum_{t<=pos} h0[t] x[pos - t] + sum_{t>pos} h0[t] hist[B + pos - t]
            const float* h = h0[cur].data(); float s = 0;
            for (int t = 0; t <= pos; t++) s += h[t] * xin[pos - t];
            for (int t = pos + 1; t < B; t++) s += h[t] * hist[B + pos - t];
            y[i] += g * (s + yblk[pos]);
            if (++pos == B) blockEnd();
        }
    }
    // the FFT part of the coming block: Y = sum_{p >= 1} S_{m-p} H_p, S_j = FFT [x_{j-1}, x_j]; its last B samples
    void blockStart() {
        if (prepAt >= 0) step(kPrepPerBlock);
        const int Pn = P[cur];
        if (Pn <= 1) { std::fill(yblk.begin(), yblk.end(), 0.f); return; }
        Cpx acc[NB]; for (int k = 0; k < NB; k++) acc[k] = {0.f, 0.f};
        const Cpx* Hc = H[cur].data();
        for (int p = 1; p < Pn; p++) {
            const int j = (fdlHead - (p - 1) + maxP) % maxP;   // fdlHead holds S_{m-1}
            const Cpx* S = &fdl[(size_t)j * NB]; const Cpx* Hp = Hc + (size_t)p * NB;
            for (int k = 0; k < NB; k++) { acc[k].r += S[k].r * Hp[k].r - S[k].i * Hp[k].i; acc[k].i += S[k].r * Hp[k].i + S[k].i * Hp[k].r; }
        }
        // inverse FFT of the full spectrum (conjugate symmetric) by conj(FFT(conj(.))) / N
        for (int k = 0; k < NB; k++) ta[k] = {acc[k].r, -acc[k].i};
        for (int k = NB; k < N; k++) ta[k] = {acc[N - k].r, acc[N - k].i};
        fft.forward(ta.data(), tb.data());
        const float sc = 1.f / N;
        for (int i = 0; i < B; i++) yblk[i] = tb[B + i].r * sc;
    }
    // a full input block: its spectrum S_m = FFT [x_{m-1}, x_m] joins the delay line; the block becomes the history
    void blockEnd() {
        for (int i = 0; i < B; i++) { ta[i] = {prev[i], 0.f}; ta[B + i] = {xin[i], 0.f}; }
        fft.forward(ta.data(), tb.data());
        fdlHead = (fdlHead + 1) % maxP;
        std::memcpy(&fdl[(size_t)fdlHead * NB], tb.data(), sizeof(Cpx) * NB);
        std::memcpy(prev.data(), xin.data(), sizeof(float) * B);
        std::memcpy(hist.data(), xin.data(), sizeof(float) * B);
        pos = 0;
    }
    // samples the room still rings after the input stops
    long tail() const { return (long)P[cur] * B + B; }
};

}  // namespace crx
}  // namespace al
