// SPDX-License-Identifier: GPL-3.0-or-later
// The listener's measured ears for the Stage's headphone sound (the Placer's direct sound): the table of
// al_stage_ears.h (MIT KEMAR, see there) made ready for a sample rate, and the pair of filters for a direction.
//   headPrepare(sr)   once per sample rate, NOT on the audio thread (it allocates and transforms)
//   headEars(...)     on the audio thread: mixes the four nearest measured directions; no locks, no allocation
// The filters are minimum phase (their own delay taken out), so neighbours mix without combing; the delay between the
// ears comes back as whole samples from the head's size (Woodworth's formula with the radius fitted to the same
// measurements). At 48 kHz the table is used as it is; at other rates each filter's spectrum is laid on the new rate's
// frequencies and made minimum phase again.
#pragma once
#include <atomic>
#include <cmath>
#include <mutex>
#include <vector>
#include "al_fft.h"
#include "al_stage.h"
#include "al_stage_ears.h"

namespace al { namespace stage {

struct HeadTable {
    double sr = 0; int taps = 0;
    std::vector<float> h;       // [ring][direction][tap]
    const float* at(int ring, int dir) const { return h.data() + ((size_t)ring * eardata::kAz + (size_t)dir) * (size_t)taps; }

    void make(double sampleRate) {
        sr = sampleRate;
        const int nDir = eardata::kEl * eardata::kAz;
        if (std::fabs(sr - eardata::kRate) < 1) {
            taps = eardata::kTaps; h.resize((size_t)nDir * taps);
            for (int k = 0; k < eardata::kEl; k++) for (int j = 0; j < eardata::kAz; j++) for (int t = 0; t < taps; t++)
                h[((size_t)k * eardata::kAz + j) * taps + t] = (float)eardata::kLeft[k][j][t] * eardata::kScale;
            return;
        }
        taps = std::min((int)EarPair::kTaps, (int)std::ceil(eardata::kTaps * sr / eardata::kRate));
        h.assign((size_t)nDir * taps, 0.f);
        // each filter's level over frequency, laid on this rate's frequencies, then minimum phase by the real cepstrum
        const int N = 512; dsp::RealFft<double> fft(N); const int bins = N / 2 + 1;
        std::vector<double> x(N), cep(N); std::vector<std::complex<double>> X(bins), Y(bins);
        std::vector<double> mag(bins), want(bins);
        for (int k = 0; k < eardata::kEl; k++) for (int j = 0; j < eardata::kAz; j++) {
            for (int t = 0; t < N; t++) x[t] = t < eardata::kTaps ? (double)eardata::kLeft[k][j][t] * eardata::kScale : 0.0;
            fft.forward(x.data(), X.data());
            for (int b = 0; b < bins; b++) mag[b] = std::abs(X[b]);
            for (int b = 0; b < bins; b++) {
                const double f = (double)b * sr / N, at = std::min((double)(bins - 1), f * N / eardata::kRate);     // above the table's top: as at its top
                const int i = std::min(bins - 2, (int)at); const double fr = at - i;
                want[b] = std::max(1e-5, mag[i] * (1 - fr) + mag[i + 1] * fr);
            }
            for (int b = 0; b < bins; b++) Y[b] = {std::log(want[b]), 0.0};
            fft.inverse(Y.data(), cep.data());
            for (int t = 1; t < N / 2; t++) cep[t] *= 2;
            for (int t = N / 2 + 1; t < N; t++) cep[t] = 0;
            fft.forward(cep.data(), Y.data());
            for (int b = 0; b < bins; b++) Y[b] = std::exp(Y[b]);
            fft.inverse(Y.data(), x.data());
            float* o = h.data() + ((size_t)k * eardata::kAz + j) * taps;
            for (int t = 0; t < taps; t++) {
                const int left = taps - 1 - t; const double fade = left < 12 ? 0.5 * (1 - std::cos(kPi * (left + 1) / 13.0)) : 1.0;
                o[t] = (float)(x[t] * fade);
            }
        }
    }
};

namespace headdetail {
constexpr int kSlots = 4;
inline std::atomic<const HeadTable*>& slot(int i) { static std::atomic<const HeadTable*> s[kSlots]; return s[i]; }
inline const HeadTable* find(double sr) {
    for (int i = 0; i < kSlots; i++) { const HeadTable* t = slot(i).load(std::memory_order_acquire); if (t && std::fabs(t->sr - sr) < 1) return t; }
    return nullptr;
}
}  // namespace headdetail

// Makes the table for this sample rate (kept for the life of the program; up to four rates). Not for the audio thread.
inline bool headPrepare(double sr) {
    if (headdetail::find(sr)) return true;
    static std::mutex mu; std::lock_guard<std::mutex> lock(mu);
    if (headdetail::find(sr)) return true;
    for (int i = 0; i < headdetail::kSlots; i++) if (!headdetail::slot(i).load(std::memory_order_acquire)) {
        HeadTable* t = new HeadTable(); t->make(sr);
        headdetail::slot(i).store(t, std::memory_order_release);
        return true;
    }
    return false;
}

// The pair of ear filters for a sound in the direction (x right, y front, z up; unit length). Matches EarsFn.
inline void headEars(double sr, double x, double y, double z, EarPair& out) {
    const HeadTable* tab = headdetail::find(sr);
    if (!tab) { out.taps = 1; out.h[0][0] = out.h[1][0] = 1; out.delay[0] = out.delay[1] = 0; return; }
    const double kDeg = 180.0 / kPi;
    double az = std::atan2(-x, y) * kDeg; if (az < 0) az += 360;                  // 0 ahead, 90 to the left
    const double el = std::asin(std::max(-1.0, std::min(1.0, z))) * kDeg;
    const double ef = std::max(0.0, std::min((double)(eardata::kEl - 1), (el - eardata::kElMin) / eardata::kElStep));
    const int e0 = std::min(eardata::kEl - 2, (int)ef); const double et = ef - e0;
    out.taps = tab->taps;
    for (int ear = 0; ear < 2; ear++) {
        const double a = ear == 0 ? az : 360 - az, af = a / eardata::kAzStep;     // the right ear is the left ear's mirror picture
        const int a0 = (int)std::floor(af) % eardata::kAz, a1 = (a0 + 1) % eardata::kAz; const double at = af - std::floor(af);
        const float w00 = (float)((1 - et) * (1 - at)), w01 = (float)((1 - et) * at), w10 = (float)(et * (1 - at)), w11 = (float)(et * at);
        const float* p00 = tab->at(e0, a0); const float* p01 = tab->at(e0, a1); const float* p10 = tab->at(e0 + 1, a0); const float* p11 = tab->at(e0 + 1, a1);
        float* o = out.h[ear];
        for (int t = 0; t < tab->taps; t++) o[t] = w00 * p00[t] + w01 * p01[t] + w10 * p10[t] + w11 * p11[t];
    }
    // the far ear hears it later
    const double th = std::asin(std::max(-1.0, std::min(1.0, x))), itd = eardata::kHeadRadius / kSpeed * (std::fabs(th) + std::sin(std::fabs(th)));
    const int d = (int)std::lround(itd * sr);
    out.delay[0] = x > 0 ? d : 0; out.delay[1] = x < 0 ? d : 0;
}

}}  // namespace al::stage
