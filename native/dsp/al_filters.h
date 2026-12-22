// Filters (task NB, N1), written fresh from the textbook methods: the topology-preserving (TPT, zero-delay
// feedback) state-variable filter and ladder of Zavalishin, "The Art of VA Filter Design" (2.1), with Simper's
// SVF formulation; the RBJ cookbook shapes are made from the SVF outputs. Stable at any cutoff below Nyquist and
// under fast modulation (the coefficients can change every sample).
#pragma once
#include "al_dsp_base.h"

namespace al {
namespace dsp {

// TPT state-variable filter. tick() gives low, band and high pass at once; tickMode() one chosen shape.
struct Svf {
    enum Mode { LP, BP, HP, Notch, Peak, Bell, LowShelf, HighShelf, AllPass };
    double g = 0, k = 1.414, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    double lp = 0, bp = 0, hp = 0;
    double A = 1;   // the bell and shelf gain (sqrt of the linear gain)
    // cutoff in Hz, Q (0.5 .. 40 useful; 0.707 flat), gainDb only for Bell and the shelves
    void set(double fc, double Q, double sr, Mode m = LP, double gainDb = 0) {
        fc = clampd(fc, 2.0, sr * 0.49);
        Q = clampd(Q, 0.025, 100.0);
        A = std::pow(10.0, gainDb / 40.0);
        g = std::tan(kPi * fc / sr);
        k = 1.0 / Q;
        if (m == Bell) k = 1.0 / (Q * A);
        else if (m == LowShelf) g /= std::sqrt(A);
        else if (m == HighShelf) g *= std::sqrt(A);
        a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = lp = bp = hp = 0; }
    double tick(double x) {   // returns the low pass
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = flush(2 * v1 - ic1); ic2 = flush(2 * v2 - ic2);
        lp = v2; bp = v1; hp = x - k * v1 - v2;
        return lp;
    }
    double bandNorm() const { return bp * k; }   // band pass with 0 dB at the centre
    double tickMode(double x, Mode m) {
        tick(x);
        switch (m) {
            case LP: return lp;
            case BP: return bp * k;            // 0 dB at the centre
            case HP: return hp;
            case Notch: return lp + hp;
            case Peak: return lp - hp;
            case Bell: return x + k * (A * A - 1) * bp;
            case LowShelf: return x + (A * A - 1) * lp + k * (A - 1) * bp;
            case HighShelf: return A * A * hp + k * A * bp + lp;
            case AllPass: return x - 2 * k * bp;
        }
        return lp;
    }
};

// one-pole low and high pass (6 dB/octave), TPT form
struct OnePole {
    double G = 0, s = 0, lp = 0, hp = 0;
    void set(double fc, double sr) { const double g = std::tan(kPi * clampd(fc, 1.0, sr * 0.49) / sr); G = g / (1 + g); }
    void reset() { s = lp = hp = 0; }
    double tick(double x) { const double v = (x - s) * G; lp = v + s; s = flush(lp + v); hp = x - lp; return lp; }
};

// four-pole ZDF ladder low pass (24 dB/octave) with resonance up to self-oscillation (res 0 .. 1, about 0.95 sings)
// and a soft drive on the feedback path, so high resonance is tamed instead of running away. The feedback loop is
// solved without a unit delay (TPT), so the cutoff stays where it is set even near Nyquist. Bass is kept with
// `comp` (0 .. 1: how much of the input is added back as resonance rises, the classic loss of low end).
struct Ladder {
    double G = 0, g = 0, k = 0, s[4] = {0, 0, 0, 0}, comp = 0.5, drive = 1;
    double y = 0;
    void set(double fc, double res, double sr) {
        g = std::tan(kPi * clampd(fc, 5.0, sr * 0.45) / sr);
        G = g / (1 + g);
        k = 4.0 * clampd(res, 0.0, 1.05);
    }
    void setDrive(double d) { drive = std::max(0.05, d); }
    void reset() { s[0] = s[1] = s[2] = s[3] = 0; y = 0; }
    double tick(double x) {
        const double G2 = G * G, G4 = G2 * G2;
        // the loop's output without the input: S = G^3 s0' + G^2 s1' + G s2' + s3', si' = si / (1 + g)
        const double d = 1.0 / (1 + g);
        const double S = (G2 * G * s[0] + G2 * s[1] + G * s[2] + s[3]) * d;
        const double xin = x * (1.0 + comp * k * 0.25);
        // solve u = xin - k * (G^4 u + S), then shape the result softly
        double u = (xin - k * S) / (1 + k * G4);
        u = std::tanh(u * drive) / drive;
        double v = u;
        for (int i = 0; i < 4; i++) {
            const double w = (v - s[i]) * G;
            const double o = w + s[i];
            s[i] = flush(o + w);
            v = o;
        }
        return y = v;
    }
};

}  // namespace dsp
}  // namespace al
