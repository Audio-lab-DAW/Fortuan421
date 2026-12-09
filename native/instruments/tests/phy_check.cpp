// The physical family's engine checks (task PHY2), against task PHY1's reference numbers (docs/physical-dsp.md).
// Build: the CMake target phy_check (native/instruments/CMakeLists.txt); run: build/instruments/phy_check  (exit code 1 on a failure)
//   prism   placement (centres, radii), group delay Down and Up, white noise rms, impulse energy and peak, Band Mid at Amount 0,
//           feedback 95 % stays bounded, Sweep and Amount moves stay finite without steps, the display report, CPU
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
#include "../../engine/core/dev_prism.h"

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

}  // namespace

int main() {
    prismChecks();
    std::printf("phy_check: %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
