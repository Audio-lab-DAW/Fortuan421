// 2x and 4x by a polyphase IIR halfband: two chains of first-order all-passes, no latency to report (2.4 samples of delay
// in the lows at 2x). Included one by one. Shared since task SE6 (24 Dec 2026): Filter v2, Drive, Saturate, Drum Bus, Glue
// (engine/core, where it came from: dev_filt.h, task NB FX run 39 and tasks SE1 and SE3) and the Grid's voices.
#pragma once
#include "al_dsp_base.h"

namespace al {
namespace dsp {

// ---- 2x up and down with a polyphase IIR halfband (two chains of first-order allpasses) ----
struct ApChain {
    double c[6] = {0}, x[6] = {0}, y[6] = {0}; int n = 0;
    double tick(double v) { for (int i = 0; i < n; i++) { const double o = c[i] * (v - y[i]) + x[i]; x[i] = v; y[i] = o; v = o; } return v; }
    void reset() { for (int i = 0; i < 6; i++) x[i] = y[i] = 0; }
    void flushAll() { for (int i = 0; i < n; i++) { x[i] = flush(x[i]); y[i] = flush(y[i]); } }
};
struct Half {
    ApChain a0, a1;
    Half() {
        static const double HB2[12] = {0.024632766055914156, 0.0939079931803703, 0.19572860180114765, 0.3147561373767702, 0.43678913138537423, 0.5515004677868941,
                                       0.6531485656966076, 0.7399029427099999, 0.8126528761623639, 0.873903643889726, 0.9270206247169374, 0.9758592958305158};
        for (int i = 0; i < 12; i++) { ApChain& a = i & 1 ? a1 : a0; a.c[a.n++] = HB2[i]; }
    }
    Half(const double* co, int nco) { for (int i = 0; i < nco && i < 12; i++) { ApChain& a = i & 1 ? a1 : a0; a.c[a.n++] = co[i]; } }
    void up(double x, double& o0, double& o1) { o0 = a0.tick(x); o1 = a1.tick(x); }
    double down(double a, double b) { return 0.5 * (a0.tick(b) + a1.tick(a)); }
    void reset() { a0.reset(); a1.reset(); }
    void flushAll() { a0.flushAll(); a1.flushAll(); }
};

// The halfband for the outer stage of 4x (task SE1, 23 Dec 2026): between 2x and 4x the sound sits in the lowest quarter
// of the band, so the filter may take half the band to fall: four all-passes in place of twelve, 116 dB down from 0.375 of
// the 4x rate (the part that would fold onto the sound), flat below 0.125. An elliptic polyphase pair after Valenzuela
// and Constantinides (1983), transition width 0.25.
struct HalfLite : Half {
    static const double* co() { static const double c[4] = {0.042454709865, 0.170739850497, 0.39331989319, 0.74571358872}; return c; }
    HalfLite() : Half(co(), 4) {}
};

// One sound up to 2x or 4x and down again, and the same turn of phase for a sound that stays at the sample rate (the dry
// side of a part-wet mix): the Saturate's scheme (task SE1) as one part, for the Drum Bus and the Glue's soft clip (task
// SE3). os is 1, 2 or 4; up() fills os samples, oldest first; down() takes them back; phase() is up and straight down.
struct Os24 {
    Half u, d, pu, pd; HalfLite u2, d2, pd2;
    void up(int os, double x, double* o) {
        if (os == 1) { o[0] = x; return; }
        double a, b; u.up(x, a, b);
        if (os == 2) { o[0] = a; o[1] = b; return; }
        u2.up(a, o[0], o[1]); u2.up(b, o[2], o[3]);
    }
    double down(int os, const double* o) {
        if (os == 1) return o[0];
        if (os == 2) return d.down(o[0], o[1]);
        const double q0 = d2.down(o[0], o[1]), q1 = d2.down(o[2], o[3]); return d.down(q0, q1);
    }
    double phase(int os, double x) {
        if (os == 1) return x;
        if (os == 2) return pd.a1.tick(pd.a0.tick(x));
        double a, b; pu.up(x, a, b);
        a = pd2.a1.tick(pd2.a0.tick(a)); b = pd2.a1.tick(pd2.a0.tick(b));
        return pd.down(a, b);
    }
    void reset() { u.reset(); d.reset(); pu.reset(); pd.reset(); u2.reset(); d2.reset(); pd2.reset(); }
    void flushAll() { u.flushAll(); d.flushAll(); pu.flushAll(); pd.flushAll(); u2.flushAll(); d2.flushAll(); pd2.flushAll(); }
};

}  // namespace dsp
}  // namespace al
