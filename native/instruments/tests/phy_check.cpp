// The physical family's engine checks (task PHY2), against task PHY1's reference numbers (docs/physical-dsp.md).
// Build: the CMake target phy_check (native/instruments/CMakeLists.txt); run: build/instruments/phy_check  (exit code 1 on a failure)
//   prism   placement (centres, radii), group delay Down and Up, white noise rms, impulse energy and peak, Band Mid at Amount 0,
//           feedback 95 % stays bounded, Sweep and Amount moves stay finite without steps, the display report, CPU
//   rmat    mode ratios of every shape, frequencies, T60s and mode gains at the defaults, the Mallet render (peak, rms, L = R),
//           Bloom (high band against PHY1's lab render, energy conserved, bounded at velocity 4), Bow sustains, every shape and
//           exciter finite, two renders bit-identical, no click at a stolen voice, the display report, CPU (8 voices x 64 modes)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
#include "../../engine/core/dev_prism.h"
#include "../instrument.h"

namespace al { namespace inst { Instrument* phy2MakeRmat(); double phy2RmatProbe(Instrument* I, int what, int v, int k); } }

using namespace al;
namespace {
int fails = 0;
void ok(bool c, const char* what, double got, double want) {
    std::printf("%s %-46s got %.6g want %.6g\n", c ? "PASS" : "FAIL", what, got, want);
    if (!c) fails++;
}
bool near(double got, double want, double rel, double absTol) { return std::fabs(got - want) <= std::max(rel * std::fabs(want), absTol); }
JValue js(const std::string& s) { JValue v; std::string e; parseJson(s, v, e); return v; }

struct Run {
    RenderContext cx;
    std::unique_ptr<prism::Prism> d;
    explicit Run(const std::string& p, double sr = 48000) { cx.sampleRate = sr; d.reset(new prism::Prism(cx)); d->init(js(p)); d->ready(); }
    void go(const std::vector<float>& L, const std::vector<float>& R, std::vector<float>& oL, std::vector<float>& oR) {
        oL.assign(L.size(), 0); oR.assign(R.size(), 0);
        for (size_t i = 0; i < L.size(); i += 128) {
            const int n = (int)std::min<size_t>(128, L.size() - i);
            cx.currentFrame = (double)i; d->winStart = (double)i; d->winOff = 0;
            d->process(&L[i], &R[i], &oL[i], &oR[i], n);
        }
    }
};

void prismChecks() {
    const double fs = 48000;
    // placement at the defaults (K = 16, 200 to 3200 Hz)
    const double wantF[16] = {218.10, 259.37, 308.44, 366.80, 436.20, 518.74, 616.88, 733.60, 872.41, 1037.47, 1233.77, 1467.21, 1744.81, 2074.94, 2467.54, 2934.41};
    const double wantR[16] = {0.99505, 0.99412, 0.99300, 0.99168, 0.99011, 0.98823, 0.98601, 0.98336, 0.98021, 0.97647, 0.97201, 0.96672, 0.96042, 0.95293, 0.94403, 0.93344};
    double r[128], th[128];
    phy::DispBand b = phy::dispPlace(16, 800, 50, false, fs, 1, r, th);
    double eF = 0, eR = 0;
    for (int k = 0; k < 16; k++) { eF = std::max(eF, std::fabs(th[k] * fs / (2 * phy::kPi) - wantF[k])); eR = std::max(eR, std::fabs(r[k] - wantR[k])); }
    ok(std::fabs(b.f1 - 200) < 1e-9 && std::fabs(b.f2 - 3200) < 1e-9, "prism band f1 200, f2 3200 (f2 shown)", b.f2, 3200);
    ok(eF < 0.01, "prism centres (largest error, Hz)", eF, 0);
    ok(eR < 1e-5, "prism radii (largest error)", eR, 0);
    const double fq[7] = {100, 200, 400, 800, 1600, 3200, 6400};
    const double dDown[7] = {3.826, 13.313, 13.142, 6.776, 3.291, 0.941, 0.067}, dUp[7] = {1.089, 1.140, 1.338, 2.074, 4.591, 4.826, 0.065};
    for (int u = 0; u < 2; u++) {
        phy::dispPlace(16, 800, 50, u == 1, fs, 1, r, th);
        int bad = 0; double worst = 0;
        for (int j = 0; j < 7; j++) {
            const double got = 1000 * phy::dispDelay(16, r, th, fq[j], fs), want = u ? dUp[j] : dDown[j];
            if (!near(got, want, 0.02, 0.02)) bad++;
            worst = std::max(worst, std::fabs(got - want));
        }
        ok(bad == 0, u ? "prism group delay Up, 7 points (worst ms)" : "prism group delay Down, 7 points (worst ms)", worst, 0);
    }
    // white noise rms 1 for 1 s
    const int N = 48000;
    std::mt19937 rng(7); std::normal_distribution<float> nd(0, 1);
    std::vector<float> nL(N), nR(N), oL, oR;
    for (int i = 0; i < N; i++) { nL[i] = nd(rng); nR[i] = nd(rng); }
    double ri = 0; for (float v : nL) ri += (double)v * v; ri = std::sqrt(ri / N);
    { Run R("{}"); R.go(nL, nR, oL, oR); double ro = 0; for (float v : oL) ro += (double)v * v; ro = std::sqrt(ro / N); ok(near(ro / ri, 1.0, 0.005, 0), "prism noise rms out / in (defaults)", ro / ri, 1.0); }
    // impulse: energy 1, peak 0.697 at sample 1
    {
        std::vector<float> iL(2 * N, 0.f), iR(2 * N, 0.f); iL[0] = 1; iR[0] = 1;
        Run R("{}"); R.go(iL, iR, oL, oR);
        double e = 0, pk = 0; int at = -1; for (int i = 0; i < 2 * N; i++) { e += (double)oL[i] * oL[i]; if (std::fabs(oL[i]) > pk) { pk = std::fabs(oL[i]); at = i; } }
        ok(near(e, 1.0, 1e-4, 0), "prism impulse energy", e, 1.0);
        ok(at == 1 && near(pk, 0.697, 0.005, 0), "prism impulse peak (at sample 1)", pk, 0.697);
        // feedback 95 %: bounded and dying
        Run F("{\"fb\":95}"); F.go(iL, iR, oL, oR);
        double p2 = 0, tail = 0; for (int i = 0; i < 2 * N; i++) { p2 = std::max(p2, (double)std::fabs(oL[i])); if (i >= 2 * N - 4800) tail = std::max(tail, (double)std::fabs(oL[i])); }
        ok(p2 < 0.75 && tail < 1e-3, "prism feedback 95 % peak (tail < 1e-3)", p2, 0.70);
    }
    // Band Mid with Amount 0 equals the input
    {
        Run R("{\"band\":\"Mid\",\"amt\":0}"); R.go(nL, nR, oL, oR);
        double e = 0; for (int i = 0; i < N; i++) e = std::max(e, (double)std::fabs(oL[i] - nL[i]));
        ok(e < 1e-6, "prism Band Mid, Amount 0 = input (largest error)", e, 0);
    }
    // every band, Transient, Up: noise level kept, finite
    {
        const char* ps[] = {"{\"band\":\"Lo\",\"amt\":64}", "{\"band\":\"Hi\",\"amt\":128,\"dir\":\"Up\"}", "{\"band\":\"Mid\",\"trans\":100}", "{\"amt\":256,\"spread\":85,\"pitch\":500,\"fb\":60,\"tone\":3000}"};
        for (const char* p : ps) {
            Run R(p); R.go(nL, nR, oL, oR); double pk = 0; bool fin = true;
            for (float v : oL) { fin = fin && std::isfinite(v); pk = std::max(pk, (double)std::fabs(v)); }
            ok(fin && pk < 12, (std::string("prism finite, sane peak ") + p).c_str(), pk, 0);
        }
    }
    // Sweep and Amount moving while a sine plays: no step (largest sample-to-sample change against the sine's own)
    {
        const int M = 4 * N; std::vector<float> sL(M), sR(M);
        for (int i = 0; i < M; i++) sL[i] = sR[i] = (float)(0.5 * std::sin(2 * phy::kPi * 200 * i / fs));
        Run S("{\"sync\":\"1/4\",\"sdepth\":4,\"amt\":96}"); S.cx.bpm = 140; S.go(sL, sR, oL, oR);
        double st = 0; bool fin = true; for (int i = 1; i < M; i++) { fin = fin && std::isfinite(oL[i]); st = std::max(st, (double)std::fabs(oL[i] - oL[i - 1])); }
        ok(fin && st < 0.05, "prism Sweep 1/4, 4 oct: largest step (sine 0.013)", st, 0.013);
        Run A("{}");
        oL.assign(M, 0); oR.assign(M, 0); double st2 = 0;
        for (int i = 0; i < M; i += 128) {
            if (i % 4800 == 0) A.d->set(js(std::string("{\"amt\":") + std::to_string((i / 4800) % 2 ? 256 : 0) + "}"));
            A.cx.currentFrame = i; A.d->process(&sL[i], &sR[i], &oL[i], &oR[i], 128);
        }
        int at2 = 0; for (int i = 1; i < M; i++) { const double dd = std::fabs(oL[i] - oL[i - 1]); if (dd > st2) { st2 = dd; at2 = i; } }
        (void)at2;
        ok(st2 < 0.05, "prism Amount 0 <-> 256 every 100 ms: largest step", st2, 0.013);
    }
    // display report at the defaults: every 6th point
    {
        Run R("{}"); std::vector<float> z(4800, 0.f); R.go(z, z, oL, oR);
        float o[64]; uint32_t seq = 0; const int n = R.d->drRead(o, seq);
        const double want[6] = {2.981, 3.853, 15.039, 4.682, 0.354, 0.015};
        int bad = 0; double worst = 0;
        for (int j = 0; j < 6; j++) { if (!near(o[j * 6], want[j], 0.02, 0.02)) bad++; worst = std::max(worst, std::fabs(o[j * 6] - want[j])); }
        ok(n == 34 && seq > 0 && bad == 0, "prism display report, 34 numbers, delays (worst ms)", worst, 0);
    }
    // CPU: stereo noise, 10 s at 48 kHz
    for (int amt : {32, 256}) {
        Run R(std::string("{\"amt\":") + std::to_string(amt) + ",\"fb\":30}");
        std::vector<float> L(10 * N), Rr(10 * N); for (int i = 0; i < 10 * N; i++) { L[i] = nL[i % N]; Rr[i] = nR[i % N]; }
        const auto t0 = std::chrono::steady_clock::now(); R.go(L, Rr, oL, oR);
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("INFO prism CPU Amount %d stereo 48 kHz: %.2f %% of one core\n", amt, 100 * s / 10);
    }
}

// ---- Resonant Matter ----
using al::inst::Instrument;
struct IRun {
    std::unique_ptr<Instrument> I;
    explicit IRun(const std::string& p, double sr = 48000) { I.reset(al::inst::phy2MakeRmat()); I->prepare(sr); I->setJson(js(p)); }
    void go(int frames, std::vector<float>& L, std::vector<float>& R) {
        L.assign(frames, 0); R.assign(frames, 0);
        for (int i = 0; i < frames; i += 128) I->process(&L[i], &R[i], std::min(128, frames - i));
    }
    double pr(int what, int v = 0, int k = 0) { return al::inst::phy2RmatProbe(I.get(), what, v, k); }
};
double bandDb(const std::vector<float>& x, double t) {   // 3 to 9 kHz (LR4 high pass then LR4 low pass), rms of 20 ms from t
    phy::Lr4 h, l; h.make(3000, 48000, true); l.make(9000, 48000, false);
    const int i0 = (int)(t * 48000); double e = 0;
    for (int i = 0; i < i0 + 960 && i < (int)x.size(); i++) { const double y = l.tick(h.tick(x[i])); if (i >= i0) e += y * y; }
    return 10 * std::log10(e / 960 + 1e-30);
}
void rmatChecks() {
    std::vector<float> L, R;
    struct SR { const char* shape; double r[8]; int n; } tab[] = {
        {"Bar", {1, 2.75654, 5.40392, 8.93295, 13.3443, 18.6379}, 6}, {"Membrane", {1, 1.593, 2.136, 2.295, 2.653, 2.917, 3.155, 3.500}, 8},
        {"Plate", {1, 2.5, 2.5, 4, 5, 5, 6.5, 6.5}, 8}, {"Bell", {0.5, 1, 1.2, 1.5, 2, 2.5, 2.6667, 3}, 8},
        {"Glass bowl", {1, 1.0015, 2.828, 2.833, 5.423, 5.431, 8.771, 8.784}, 8}, {"Tube", {1, 2, 3, 4, 5, 6, 7, 8}, 8}};
    for (const SR& t : tab) {
        IRun I(std::string("{\"shape\":\"") + t.shape + "\"}"); I.go(128, L, R); double worst = 0;
        for (int k = 0; k < t.n; k++) worst = std::max(worst, std::fabs(I.pr(6, 0, k) - t.r[k]) / t.r[k]);
        ok(worst < 6e-4, (std::string("rmat ratios ") + t.shape + " (worst relative)").c_str(), worst, 0);
    }
    {   // the defaults at 220 Hz
        IRun I("{}"); I.I->noteOn(0, 57, 1.0); I.go(2 * 48000, L, R);
        const double f[8] = {220.00, 606.44, 1188.86, 1965.25, 2935.74, 4100.34, 5459.03, 7011.82};
        const double T[8] = {1.411, 1.164, 0.837, 0.559, 0.368, 0.247, 0.170, 0.121};
        const double gs[6] = {-0.4385, -0.6039, 0.0322, 0.6520, 0.5314, -0.1970}, gl[6] = {-0.5202, -0.4830, 0.3278, 0.7000, 0.1111, -0.6299}, gr[6] = {-0.5202, 0.4830, 0.3278, -0.7000, 0.1111, 0.6299};
        double ef = 0, et = 0, eg = 0;
        for (int k = 0; k < 8; k++) { ef = std::max(ef, std::fabs(I.pr(1, 0, k) - f[k])); et = std::max(et, std::fabs(I.pr(2, 0, k) / T[k] - 1)); }
        for (int k = 0; k < 6; k++) eg = std::max({eg, std::fabs(I.pr(3, 0, k) - gs[k]), std::fabs(I.pr(4, 0, k) - gl[k]), std::fabs(I.pr(5, 0, k) - gr[k])});
        ok(I.pr(0) == 14, "rmat Bar 32 modes at 220 Hz: modes below 0.45 fs", I.pr(0), 14);
        ok(ef < 0.02, "rmat frequencies, first 8 (worst Hz)", ef, 0);
        ok(et < 0.005, "rmat T60, first 8 (worst relative)", et, 0);
        ok(eg < 2e-4, "rmat gains Strike, pick L, pick R (worst)", eg, 0);
        double pk = 0, e = 0; for (int i = 0; i < 2 * 48000; i++) pk = std::max(pk, (double)std::fabs(L[i]));
        for (int i = 0; i < 24000; i++) e += (double)L[i] * L[i];
        ok(near(I.pr(8), 0.9307, 0.01, 0), "rmat Mallet peak (before the limiter)", I.pr(8), 0.9307);
        ok(near(std::sqrt(e / 24000), 0.20049, 0.01, 0), "rmat Mallet rms of the first 0.5 s", std::sqrt(e / 24000), 0.20049);
        IRun W("{\"pwid\":0}"); W.I->noteOn(0, 57, 1.0); W.go(48000, L, R);
        double d = 0; for (int i = 0; i < 48000; i++) d = std::max(d, (double)std::fabs(L[i] - R[i]));
        ok(d < 1e-3, "rmat Width 0: L = R", d, 0);
    }
    {   // Bloom: the 3 to 9 kHz band against PHY1's lab render (modal.py, same measurement), Plate 48 modes, 150 Hz
        // PHY1's modal.py render (f0 150 Hz) measured with this file's bandDb: the lab's own numbers in physical-dsp.md use another
        // band filter (-34.0 -32.5 -27.3 -27.7 -39.0 / -33.9 -36.7 -39.8 -46.1 -57.0); with scipy's filter both renders agree to 0.1 dB
        const double want[2][5] = {{-35.0, -33.4, -31.7, -32.3, -43.6}, {-34.1, -36.1, -39.0, -44.6, -54.8}};
        const double ts[5] = {0.02, 0.2, 0.4, 0.8, 1.5};
        double worst = 0, imb = 0;
        for (int b = 0; b < 2; b++) {
            IRun I(std::string("{\"shape\":\"Plate\",\"modes\":48,\"damp\":6,\"mat\":90,\"hard\":70,\"fine\":37.02,\"bloom\":") + (b ? "0" : "100") + "}");
            I.I->noteOn(0, 50, 1.0); I.go((int)(1.6 * 48000), L, R);   // note 50 + 37.02 cents = 150 Hz (the lab)
            if (!b) imb = I.pr(7);
            std::printf("INFO rmat Bloom %s: ", b ? "0  " : "100");
            for (int j = 0; j < 5; j++) { const double g = bandDb(L, ts[j]); std::printf("%.1f ", g); worst = std::max(worst, std::fabs(g - want[b][j])); }
            std::printf("dB (lab %.1f %.1f %.1f %.1f %.1f)\n", want[b][0], want[b][1], want[b][2], want[b][3], want[b][4]);
        }
        ok(worst < 1.0, "rmat Bloom high band against the lab (worst dB)", worst, 0);
        ok(imb < 1e-9, "rmat Bloom energy books balance (relative)", imb, 0);
        IRun H("{\"bloom\":100,\"hard\":100}"); H.I->noteOn(0, 57, 4.0); H.go(2 * 48000, L, R);
        bool fin = true; for (float v : L) fin = fin && std::isfinite(v);
        ok(fin && H.pr(8) < 8, "rmat velocity 4, Bloom 100, Hardness 100: peak before the limiter", H.pr(8), 4.6);
    }
    {   // Bow sustains (Bar 220 Hz, Decay 2 s): lab late rms 0.0915, peak 0.370
        IRun I("{\"exc\":\"Bow\",\"damp\":2}"); I.I->noteOn(0, 57, 1.0); I.go(2 * 48000, L, R);
        double e = 0; for (int i = 48000; i < 96000; i++) e += (double)L[i] * L[i]; e = std::sqrt(e / 48000);
        ok(near(e, 0.0915, 0.1, 0), "rmat Bow late rms (lab 0.0915)", e, 0.0915);
        ok(near(I.pr(8), 0.370, 0.1, 0), "rmat Bow peak (lab 0.370)", I.pr(8), 0.370);
    }
    {   // every shape and exciter: sound, finite, sane; two renders bit-identical
        int bad = 0;
        for (const char* sh : {"Bar", "Plate", "Bell", "Glass bowl", "Membrane", "Tube", "Free"})
            for (const char* ex : {"Mallet", "Pluck", "Bow"}) {
                const std::string p = std::string("{\"shape\":\"") + sh + "\",\"exc\":\"" + ex + "\",\"bloom\":50,\"noise\":-30,\"inh\":40,\"modes\":64}";
                IRun A(p), B(p); std::vector<float> L2, R2;
                for (int n : {36, 60, 96}) { A.I->noteOn(0, n, 0.8); B.I->noteOn(0, n, 0.8); }
                A.go(48000, L, R); B.go(48000, L2, R2);
                double pk = 0; bool fin = true, same = true;
                for (int i = 0; i < 48000; i++) { fin = fin && std::isfinite(L[i]); pk = std::max(pk, (double)std::fabs(L[i])); same = same && L[i] == L2[i] && R[i] == R2[i]; }
                if (!fin || pk < 1e-3 || pk > 1.5 || !same) { bad++; std::printf("  bad: %s %s peak %g same %d\n", sh, ex, pk, (int)same); }
            }
        ok(bad == 0, "rmat 7 shapes x 3 exciters: sound, finite, repeatable", bad, 0);
    }
    {   // a stolen voice (Voices 1) and Glide: no step beyond the sound's own
        IRun I("{\"voices\":1,\"shape\":\"Tube\",\"exc\":\"Bow\",\"glide\":80}");
        std::vector<float> L2(48000), R2(48000); I.I->noteOn(0, 48, 1); double st = 0;
        for (int i = 0; i < 48000; i += 128) { if (i == 24064) I.I->noteOn(0, 55, 1); I.I->process(&L2[i], &R2[i], 128); }
        double own = 0; for (int i = 12000; i < 24000; i++) own = std::max(own, (double)std::fabs(L2[i] - L2[i - 1]));
        for (int i = 24000; i < 26000; i++) st = std::max(st, (double)std::fabs(L2[i] - L2[i - 1]));
        ok(st < 2.5 * own + 0.01, "rmat voice stolen (Voices 1, Glide 80 ms): largest step", st, own);
    }
    {   // display report
        IRun I("{}"); I.I->noteOn(0, 57, 1.0); I.go(4800, L, R);
        float o[64]; uint32_t seq = 0; const int n = I.I->drRead(o, seq);
        ok(n == 64 && seq > 0 && std::fabs(o[1] - 220) < 0.01 && o[3] == 14 && o[16] > -60, "rmat display report (lowest Hz)", o[1], 220);
    }
    for (int bl : {0, 100}) {   // CPU: 8 voices, 64 modes each
        IRun I(std::string("{\"voices\":8,\"modes\":64,\"shape\":\"Tube\",\"damp\":20,\"bloom\":") + std::to_string(bl) + "}");
        for (int k = 0; k < 8; k++) I.I->noteOn(0, 33 + k, 1.0);
        const auto t0 = std::chrono::steady_clock::now(); I.go(10 * 48000, L, R);
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("INFO rmat CPU 8 voices x 64 modes, Bloom %d, 48 kHz: %.2f %% of one core\n", bl, 100 * s / 10);
    }
}
}  // namespace

int main() {
    prismChecks();
    rmatChecks();
    std::printf("phy_check: %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
