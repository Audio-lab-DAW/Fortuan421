// Prism ('prism'), task PHY2: the dispersion effect of the physical family, built only in 421Thalamus (the web engine lets the
// sound through, as with Black Hole). Contract: docs/physical-devices.md section 1 (ids, ranges, defaults). Exact DSP:
// docs/physical-dsp.md section 1 (task PHY1; it wins over the contract). Shared parts: native/instruments/phy_kit.h.
//
// Path, per channel: band split (All, or LR4 Lo / Mid / Hi) -> transient gate (linked) -> v = in + Feedback x lp[n - 32]
// -> K = round(Amount / 2) 2nd-order all-pass sections placed by density over the band (Down: highs first, Up: lows first)
// -> wet = chain + the part that bypassed it -> Mix. Coefficients are recomputed every 32 samples only when Pitch, Spread or
// the Sweep moved (Pitch and Spread glide 30 ms in log). Latency 0.
// One change from physical-dsp.md 1 (steps 5 and 6), measured with a 200 Hz sine: adding or removing one section per block
// re-places every section each block (a 0.14 step at low Amount), and the Sweep's jump back at the end of its length moved the
// phase at once (0.37). Both now cross-fade over 20 ms from the running chain (frozen) to a second chain built at the new
// Amount or Sweep position; the cost doubles only during those 20 ms.
// Display report (drRead): 32 group delays in ms (30 Hz to 16 kHz, log spaced), level in and level out in dB (34 numbers).
// Real-time rules: all state is fixed arrays (2 chains x 2 channels x 128 sections); settings are read only when a message
// arrived (pv); no allocation, lock or system call in process().
#pragma once
#include "device.h"
#include "../../instruments/phy_kit.h"
#include <cstring>

namespace al {
namespace prism {

using namespace al::phy;
constexpr int kMaxSec = 128;   // Amount 256 = 128 sections
constexpr int kBlk = 32;       // the coefficient block and the feedback loop's delay (physical-dsp.md 1, step 3)
constexpr int kDrN = 34;       // display report: 32 delays + level in + level out

struct Chain {
    int K = 0; double P = -1, S = -1, M = -1; bool up = false;
    double r[kMaxSec], th[kMaxSec];
    Ap2 s[2][kMaxSec];
    void reset() { for (auto& c : s) for (auto& a : c) a.reset(); }
    inline double run(int ch, double v) { Ap2* a = s[ch]; for (int k = 0; k < K; k++) v = a[k].tick(v); return v; }
};

struct Prism : Processor {
    RenderContext& c;
    double sr;
    // settings (read on pv)
    int Kt = 16, band = 0, sync = 0; bool up = false;
    double pitchT = 800, spreadT = 50, fbT = 0, tone = 8000, sdepth = 2, xlo = 150, xhi = 3000, transT = 0, mixT = 1;
    int lastPv = -1; bool started = false;
    // running state
    double pitchC = 800, spreadC = 50, mulC = 1, gl = 0.05;   // glide per block
    Chain cs[2]; int a = 0, xf = 0, xfLen = 960;               // active chain; samples left of a cross-fade to the other one
    Lr4 lo[2], hiA[2], hiB[2], loB[2];   // Lo: lo; Hi: hiA; Mid: hiB then loB
    OnePole lp[2];
    double fbBuf[2][kBlk]; int fbPos = 0;
    double eF = 0, eS = 0, g = 0, cF = 0, cS = 0, gRel = 0;
    Ramp mixR, fbR, trR;
    int blk = 0;   // samples into the current 32-block
    // display report
    float drV[kDrN]; uint32_t drSeq = 0; long drWin = 1000, drN = 0; double drIn = 0, drOut = 0; bool curveDirty = true;

    explicit Prism(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        gl = 1 - std::exp(-kBlk / (0.030 * sr));
        cF = 1 - std::exp(-1 / (0.0003 * sr)); cS = 1 - std::exp(-1 / (0.030 * sr)); gRel = std::exp(-1 / (0.008 * sr));
        drWin = std::max(64L, (long)std::lround(sr / 48)); xfLen = std::max(64, (int)std::lround(0.020 * sr));
        std::memset(fbBuf, 0, sizeof fbBuf); std::memset(drV, 0, sizeof drV);
        snapAll();
    }
    // the settings the device was made with (init) are taken at once, no glide or fade
    void snapAll() {
        readP(); lastPv = pv; pitchC = pitchT; spreadC = spreadT; mulC = sweepMul(0); xf = 0;
        mixR.snap(mixT); fbR.snap(fbT); trR.snap(transT);
        filters(); cs[a].K = Kt; design(cs[a]); started = true;
    }
    void ready() override { snapAll(); }
    // ---- settings ----
    double num(const char* k, double def, double lo_, double hi_) const {
        const JValue& x = p.at(k); double v = def;
        if (x.t == JValue::Number) v = x.n;
        else if (x.t == JValue::String && !x.s.empty()) { char* e = nullptr; const double d = std::strtod(x.s.c_str(), &e); if (e && *e == 0) v = d; }
        if (!std::isfinite(v)) v = def;
        return clampd(v, lo_, hi_);
    }
    // a switch: its name, or its index as a number
    int sw(const char* k, const char* const* names, int n, int def) const {
        const JValue& x = p.at(k);
        if (x.t == JValue::String) { for (int i = 0; i < n; i++) if (x.s == names[i]) return i; return def; }
        if (x.t == JValue::Number && std::isfinite(x.n)) return (int)clampd(std::floor(x.n), 0, n - 1);
        return def;
    }
    void readP() {
        static const char* const DIR[] = {"Down", "Up"};
        static const char* const SYNC[] = {"Off", "1/16", "1/8", "1/4", "1/2", "1", "2", "4"};
        static const char* const BAND[] = {"All", "Lo", "Mid", "Hi"};
        Kt = (int)std::lround(num("amt", 32, 0, 256) / 2);
        pitchT = num("pitch", 800, 30, 12000); spreadT = num("spread", 50, 0, 100);
        up = sw("dir", DIR, 2, 0) == 1;
        fbT = num("fb", 0, 0, 95) / 100; tone = num("tone", 8000, 500, 20000);
        sync = sw("sync", SYNC, 8, 0); sdepth = num("sdepth", 2, 0, 6);
        band = sw("band", BAND, 4, 0); xlo = num("xlo", 150, 40, 1000); xhi = num("xhi", 3000, 1000, 12000);
        transT = num("trans", 0, 0, 100) / 100; mixT = num("mix", 100, 0, 100) / 100;
    }
    void filters() {
        for (int ch = 0; ch < 2; ch++) {
            lo[ch].make(xlo, sr, false); hiA[ch].make(xhi, sr, true); hiB[ch].make(xlo, sr, true); loB[ch].make(xhi, sr, false);
            lp[ch].make(tone, sr);
        }
    }
    void design(Chain& C) {
        if (C.K > 0) {
            dispPlace(C.K, pitchC, spreadC, up, sr, mulC, C.r, C.th);
            for (int k = 0; k < C.K; k++) { ap2Coef(C.r[k], C.th[k], C.s[0][k]); ap2Coef(C.r[k], C.th[k], C.s[1][k]); }
        }
        C.P = pitchC; C.S = spreadC; C.M = mulC; C.up = up; curveDirty = true;
    }
    bool stale(const Chain& C) const { return C.P != pitchC || C.S != spreadC || C.M != mulC || C.up != up; }
    double sweepMul(int i) const {
        static const double BARS[] = {0, 0.0625, 0.125, 0.25, 0.5, 1, 2, 4};
        if (sync == 0 || sdepth <= 0) return 1;
        const double bpm = (double)c.bpm > 1 ? (double)c.bpm : 120;
        const double len = BARS[sync] * 4, beat = (double)c.beat0 + (winStart + winOff + i) * bpm / 60 / sr;
        double ph = std::fmod(beat, len) / len; if (ph < 0) ph += 1;
        return std::pow(2.0, -sdepth * ph);
    }
    // start of a 32-block: glide, sweep, Amount, coefficients
    void blockStart(int i) {
        pitchC = std::exp(std::log(pitchC) + gl * (std::log(pitchT) - std::log(pitchC)));
        if (std::fabs(pitchC / pitchT - 1) < 1e-6) pitchC = pitchT;
        spreadC += gl * (spreadT - spreadC); if (std::fabs(spreadC - spreadT) < 1e-6) spreadC = spreadT;
        const double m = sweepMul(i); const bool jump = std::fabs(std::log2(m / mulC)) > 0.25;
        mulC = m;
        Chain& A = cs[a]; Chain& B = cs[1 - a];
        if (xf == 0 && (A.K != Kt || jump)) { B.K = Kt; B.reset(); design(B); xf = xfLen; }
        if (xf > 0) { if (stale(B)) design(B); }   // the running chain stays as it was while it fades out
        else if (stale(A)) design(A);
        mixR.to(mixT, kBlk); fbR.to(fbT, kBlk); trR.to(transT, kBlk);
        for (Chain& C : cs) for (int ch = 0; ch < 2; ch++) for (int k = 0; k < C.K; k++) { flush(C.s[ch][k].s1); flush(C.s[ch][k].s2); }
    }
    void process(const float* IL, const float* IR, float* oL, float* oR, int n) override {
        if (!started) snapAll();
        if (pv != lastPv) {
            const double oxlo = xlo, oxhi = xhi, otone = tone;
            readP(); lastPv = pv;
            if (oxlo != xlo || oxhi != xhi || otone != tone) filters();
        }
        const float* in[2] = {IL, IR}; float* out[2] = {oL, oR};
        for (int i = 0; i < n; i++) {
            if (blk == 0) blockStart(i);
            const double mix = mixR.next(), fb = fbR.next(), tr = trR.next();
            const double t = xf > 0 ? 1.0 - (double)xf / xfLen : 0;
            double x[2], bs[2];
            for (int ch = 0; ch < 2; ch++) {
                x[ch] = in[ch][i];
                switch (band) {
                    case 1: bs[ch] = lo[ch].tick(x[ch]); break;
                    case 2: bs[ch] = loB[ch].tick(hiB[ch].tick(x[ch])); break;
                    case 3: bs[ch] = hiA[ch].tick(x[ch]); break;
                    default: bs[ch] = x[ch];
                }
            }
            // transient gate, linked (physical-dsp.md 1, step 2)
            const double av = std::max(std::fabs(bs[0]), std::fabs(bs[1]));
            eF += cF * (av - eF); eS += cS * (av - eS);
            double u = clampd((eF / (eS + 1e-6) - 1.3) / 1.2, 0, 1); u = u * u * (3 - 2 * u);
            g = std::max(u, g * gRel);
            const double gate = 1 - tr + tr * g;
            double lin = 0, lout = 0;
            for (int ch = 0; ch < 2; ch++) {
                const double cin = bs[ch] * gate, rest = x[ch] - bs[ch] + bs[ch] * (1 - gate);
                const double v = cin + fb * fbBuf[ch][fbPos];
                double w = cs[a].run(ch, v);
                if (xf > 0) w += t * (cs[1 - a].run(ch, v) - w);
                if (!std::isfinite(w)) { emergency(); w = 0; }
                fbBuf[ch][fbPos] = lp[ch].tick(w);
                const double wet = w + rest, y = x[ch] + mix * (wet - x[ch]);
                out[ch][i] = (float)y;
                lin += x[ch] * x[ch]; lout += y * y;
            }
            if (xf > 0 && --xf == 0) a = 1 - a;
            if (++fbPos == kBlk) fbPos = 0;
            if (++blk == kBlk) blk = 0;
            drIn += lin; drOut += lout;
            if (++drN >= drWin) report();
        }
    }
    void report() {
        if (curveDirty) {
            const Chain& C = cs[xf > 0 ? 1 - a : a];   // the curve the sound is heading to
            for (int j = 0; j < 32; j++) {
                const double f = 30 * std::pow(16000.0 / 30, j / 31.0);
                drV[j] = (C.K > 0 && f < 0.5 * sr) ? (float)(1000 * dispDelay(C.K, C.r, C.th, f, sr)) : 0.f;
            }
            curveDirty = false;
        }
        drV[32] = (float)gainToDb(std::sqrt(drIn / (2.0 * drN))); drV[33] = (float)gainToDb(std::sqrt(drOut / (2.0 * drN)));
        drIn = drOut = 0; drN = 0; drSeq++;
    }
    int drRead(float* o, uint32_t& seq) const override {
        if (drSeq == 0) return 0;
        seq = drSeq; for (int k = 0; k < kDrN; k++) o[k] = drV[k]; return kDrN;
    }
    void emergency() {
        for (Chain& C : cs) C.reset();
        for (int ch = 0; ch < 2; ch++) {
            lo[ch].reset(); hiA[ch].reset(); hiB[ch].reset(); loB[ch].reset(); lp[ch].reset();
            for (double& v : fbBuf[ch]) v = 0;
        }
    }
    // the chain and the feedback ring for as long as there is a tail: it sleeps once input is silent and output quiet for 3 s
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 3; }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"stages", 2.0 * cs[a].K}}; }
    void flushTiny() override {
        for (int ch = 0; ch < 2; ch++) { for (double& v : fbBuf[ch]) flush(v); flush(lp[ch].y); }
    }
};

}  // namespace prism
}  // namespace al
