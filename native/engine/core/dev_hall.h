// Hall reverb ('hall', lane L's SND-13) in the native engine (task NB FX, 3 Dec, run 40).
//
// Written on the shared toolkit (native/dsp) from the web version (sndHallCore in index.html, its 'NB needs' line):
// an 8-line feedback delay network with a Walsh-Hadamard matrix (x 1/sqrt 8), prime lengths for Hall and Plate scaled
// by Size and sr/44100, line gain exp(-ln(1000) length / (sr decay)), one-pole damping, pre-delay, a one-pole low cut,
// four Schroeder allpasses per side (Diffusion), a parabolic LFO per line (Modulation), Shimmer (the all-lines part of
// the feedback swapped for its octave-up copy: two heads, 50 ms window, triangle crossfade), Freeze (input shut, loop
// gain to 1), Duck (dry envelope 5 ms / 300 ms lowers the wet), Width as mid/side, mix as a crossfade, output gain.
// Not bit for bit (streamline N5): the same structure and sound.
// Better than the web for the native engine: every knob glides per sample (8 ms; pre-delay 60 ms, damping and low cut
// recomputed every 16 frames from their gliding values; Size keeps the web's slewed line lengths but moves them at most
// 0.02 samples per sample, a pre-delay jump crossfades taps in 30 ms), so automation and
// knob moves click nowhere and a bounce equals playback. The tail rings on after the input stops (decay up to 30 s,
// Freeze forever): the device runs on silence and sleeps itself after 1 s of quiet in and out, like the web.
// No look-ahead: no latency to report.
#pragma once
#include <cmath>
#include <vector>
#include "../../dsp/al_dsp.h"
#include "device.h"

namespace al {
namespace hall {

using namespace al::dsp;

struct Hall : Processor {
    static constexpr double LN1000 = 6.907755278982137, S8 = 0.35355339059327373, WG = 1.3;
    static constexpr int LH[8] = {1553, 1867, 2237, 2677, 3187, 3733, 4339, 5051};
    static constexpr int LP[8] = {353, 419, 503, 577, 673, 761, 853, 1013};
    static constexpr int AP[2][4] = {{142, 107, 379, 277}, {151, 113, 397, 283}};
    const double sr, r;
    std::vector<double> b[8]; size_t m[8];
    double cur[8], dz[8], ph[8], o[8];
    std::vector<double> pL, pR; size_t pm; long pw = 0;
    std::vector<double> al[4], ar[4]; size_t apw[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    std::vector<double> sb; size_t smk; long sw = 0; double sp = 0; int W;
    double hpL = 0, hpR = 0, e = 0, fz = 0, sh = 0, cd = 0, ahp = 0;
    long w = 0, quiet = 0; bool sleeping = false, first = true, dirty = true; int cnt = 0;
    Smoother decS, pdlS, dampS, lcS, diffS, modS, rateS, duckS, widS, mixS, outS, fzS, shS;
    int mode = 0; double size = 1, pdOld = 0, pdX = 1, pdStep = 0;
    static size_t p2(size_t n) { size_t k = 1; while (k < n) k <<= 1; return k; }
    explicit Hall(RenderContext& c) : sr(c.sampleRate), r(c.sampleRate / 44100.0) {
        for (int i = 0; i < 8; i++) {
            const size_t L = p2((size_t)std::ceil(LH[i] * 2 * r) + 64);
            b[i].assign(L, 0); m[i] = L - 1; cur[i] = LH[i] * r; ph[i] = i / 8.0 * 2 - 1; dz[i] = 0; o[i] = 0;
        }
        const size_t pl = p2((size_t)std::ceil(.5 * sr) + 8); pL.assign(pl, 0); pR.assign(pl, 0); pm = pl - 1;
        for (int j = 0; j < 4; j++) { al[j].assign((size_t)std::lround(AP[0][j] * r) + 1, 0); ar[j].assign((size_t)std::lround(AP[1][j] * r) + 1, 0); }
        W = (int)std::floor(.05 * sr); const size_t sl = p2(2 * W + 16); sb.assign(sl, 0); smk = sl - 1;
        for (Smoother* s : {&decS, &dampS, &lcS, &diffS, &modS, &rateS, &duckS, &widS, &mixS, &outS}) s->setTime(8, sr);
        pdlS.setTime(50, sr); fzS.setTime(20, sr); shS.setTime(20, sr); pdStep = 1.0 / (.03 * sr);
    }
    bool runsOnSilence() const override { return true; }   // the tail (and Freeze) rings on after the input stops
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    void clearAll() {
        for (auto& x : b) std::fill(x.begin(), x.end(), 0.0);
        std::fill(pL.begin(), pL.end(), 0.0); std::fill(pR.begin(), pR.end(), 0.0);
        for (auto& x : al) std::fill(x.begin(), x.end(), 0.0);
        for (auto& x : ar) std::fill(x.begin(), x.end(), 0.0);
        std::fill(sb.begin(), sb.end(), 0.0);
        for (double& v : dz) v = 0;
        hpL = hpR = e = 0;
    }
    void targets() {
        auto to = [&](Smoother& s, double v) { if (first) s.snap(v); else s.set(v); };
        mode = p.is("mode", "plate") ? 1 : 0;
        size = clampd(p.nnNum("size", 1), .5, 2);
        to(decS, clampd(p.nnNum("decay", 2.8), .2, 30));
        {   // pre-delay: a small change glides, a jump of more than 5 ms crossfades from the old tap to the new one in 30 ms
            const double nd = std::min((double)pm - 2, clampd(p.nnNum("pdl", 20), 0, 500) * .001 * sr);
            if (!first && std::fabs(nd - pdlS.v) > .005 * sr) { pdOld = pdX < .5 ? pdOld : pdlS.v; pdX = 0; pdlS.snap(nd); } else to(pdlS, nd);
        }
        to(dampS, clampd(p.nnNum("damp", 7000), 500, 20000));
        to(lcS, clampd(p.nnNum("lowcut", 80), 20, 1000));
        to(diffS, clampd(p.nnNum("diff", 70), 0, 100) / 100);
        to(modS, clampd(p.nnNum("mod", 35), 0, 100) / 100);
        to(rateS, clampd(p.nnNum("rate", .6), .05, 3));
        to(duckS, clampd(p.nnNum("duck", 0), 0, 100) / 100);
        to(widS, clampd(p.nnNum("width", 100), 0, 200) / 100);
        to(mixS, clampd(p.nnNum("mix", 30), 0, 100) / 100);
        to(outS, clampd(p.nnNum("out", 0), -24, 24));
        to(fzS, p.truthy("freeze") ? 1 : 0);
        to(shS, clampd(p.nnNum("shim", 0), 0, 100) / 100);
        if (first) coefs();
        first = false;
    }
    void coefs() {
        cd = std::exp(-kTau * std::min(dampS.v, .45 * sr) / sr);
        ahp = 1 - std::exp(-kTau * lcS.v / sr);
    }
    void process(const float* iL, const float* iR, float* oL, float* oR, int n) override {
        NodeFloatState fz_;   // task NB 1.22 (API's 'NB needs'): flush-to-zero for the call, the diffusion all-passes' tail never goes denormal on x86
        if (dirty || first) { targets(); dirty = false; }
        double pk = 0;
        for (int i = 0; i < n; i++) { const double a = std::fabs(iL[i]), c = std::fabs(iR ? iR[i] : iL[i]); pk = std::max(pk, std::max(a, c)); }
        if (sleeping) {
            if (pk < 1e-7 && fzS.target == 0) {
                for (int i = 0; i < n; i++) {
                    const double mx = mixS.tick(), og = dbToGain(outS.tick());
                    oL[i] = (float)(iL[i] * (1 - mx) * og); oR[i] = (float)((iR ? iR[i] : iL[i]) * (1 - mx) * og);
                }
                return;
            }
            sleeping = false;
        }
        const int* LS = mode ? LP : LH;
        const double ca = std::exp(-1 / (.005 * sr)), cr = std::exp(-1 / (.3 * sr)), winc = 1.0 / W;
        double rms = 0;
        for (int s = 0; s < n; s++) {
            const double dec = decS.tick(), pre = pdlS.tick(), dif = diffS.tick(), md = modS.tick(), rate = rateS.tick(), duck = duckS.tick(),
                         wid = widS.tick(), mix = mixS.tick(), og = dbToGain(outS.tick());
            fz = fzS.tick(); sh = shS.tick(); dampS.tick(); lcS.tick();
            if ((cnt++ & 15) == 0) coefs();
            const double cdd = cd * (1 - fz), gap = (mode ? std::max(dif, .6) : dif) * .72, ing = 1 - fz, mdep = md * (mode ? 10 : 16) * r, pinc = rate / sr * 2;
            const double xl = iL[s], xr = iR ? iR[s] : iL[s], pkk = std::max(std::fabs(xl), std::fabs(xr));
            e = pkk > e ? e + (pkk - e) * (1 - ca) : e + (pkk - e) * (1 - cr);
            // pre-delay (a gliding fractional read)
            pL[pw & pm] = xl; pR[pw & pm] = xr;
            auto tap = [&](const std::vector<double>& B, double d) { const long ip0 = (long)d; const double fr0 = d - ip0; return B[(pw - ip0) & pm] * (1 - fr0) + B[(pw - ip0 - 1) & pm] * fr0; };
            double vl = tap(pL, pre), vr = tap(pR, pre);
            if (pdX < 1) { pdX = std::min(1.0, pdX + pdStep); const double a = std::sin(pdX * kPi * .5), c = std::cos(pdX * kPi * .5); vl = a * vl + c * tap(pL, pdOld); vr = a * vr + c * tap(pR, pdOld); }
            pw++;
            hpL += ahp * (vl - hpL); hpR += ahp * (vr - hpR); vl -= hpL; vr -= hpR;
            for (int j = 0; j < 4; j++) {
                auto& A = al[j]; auto& B = ar[j]; const size_t ia = apw[j], ib = apw[4 + j];
                double d = A[ia], u = vl - gap * d; vl = d + gap * u; A[ia] = u; apw[j] = ia + 1 >= A.size() ? 0 : ia + 1;
                d = B[ib]; u = vr - gap * d; vr = d + gap * u; B[ib] = u; apw[4 + j] = ib + 1 >= B.size() ? 0 : ib + 1;
            }
            vl *= ing; vr *= ing;
            double gl[8];
            for (int i = 0; i < 8; i++) {
                const double tg = LS[i] * size * r, t = cur[i]; cur[i] = t + clampd((tg - t) * .0002, -.02, .02);   // the web's slew, at most 2 % of pitch (no swoop)
                const double gg = std::exp(-LN1000 * (t / sr) / dec); gl[i] = gg + (1 - gg) * fz;
                double x = ph[i] + pinc * (1 + .06 * i); if (x > 1) x -= 2; ph[i] = x;
                double len = t + mdep * (x < 0 ? 4 * x * (1 + x) : 4 * x * (1 - x)); if (len < 2) len = 2;
                const long ip = (long)len; const double fr = len - ip; const auto& bf = b[i]; const size_t q = (size_t)(w - ip) & m[i];
                const double y = bf[q] * (1 - fr) + bf[(q - 1) & m[i]] * fr; o[i] = y;
                dz[i] = dz[i] * cdd + y * (1 - cdd);
            }
            double f[8]; for (int i = 0; i < 8; i++) f[i] = dz[i] * gl[i];
            double sv = 0;
            if (sh > 1e-4) {
                sb[sw & smk] = f[0]; sw++;
                const double p1 = sp; double p2_ = sp + .5; if (p2_ >= 1) p2_ -= 1;
                const double d1 = W * (1 - p1), d2 = W * (1 - p2_), t1 = 1 - std::fabs(2 * p1 - 1);
                long ia = (long)d1; double fa = d1 - ia; const double a1 = sb[(sw - 1 - ia) & smk] * (1 - fa) + sb[(sw - 2 - ia) & smk] * fa;
                ia = (long)d2; fa = d2 - ia; const double a2 = sb[(sw - 1 - ia) & smk] * (1 - fa) + sb[(sw - 2 - ia) & smk] * fa;
                sv = (a1 * t1 + a2 * (1 - t1) - f[0]) * S8 * sh; sp += winc; if (sp >= 1) sp -= 1;
            }
            const double a0 = f[0] + f[1], a1 = f[0] - f[1], a2 = f[2] + f[3], a3 = f[2] - f[3], a4 = f[4] + f[5], a5 = f[4] - f[5], a6 = f[6] + f[7], a7 = f[6] - f[7];
            const double b0 = a0 + a2, b1 = a1 + a3, b2 = a0 - a2, b3 = a1 - a3, b4 = a4 + a6, b5 = a5 + a7, b6 = a4 - a6, b7 = a5 - a7;
            const double wl = vl * .5 + sv, wr = vr * .5 + sv;
            b[0][w & m[0]] = (b0 + b4) * S8 + wl; b[1][w & m[1]] = (b1 + b5) * S8 + wr; b[2][w & m[2]] = (b2 + b6) * S8 + wl; b[3][w & m[3]] = (b3 + b7) * S8 + wr;
            b[4][w & m[4]] = (b0 - b4) * S8 + wl; b[5][w & m[5]] = (b1 - b5) * S8 + wr; b[6][w & m[6]] = (b2 - b6) * S8 + wl; b[7][w & m[7]] = (b3 - b7) * S8 + wr;
            w++;
            const double tL = (o[0] + o[2] + o[4] + o[6] - o[1] - o[3] - o[5] - o[7]) * .5, tR = (o[0] + o[1] - o[2] - o[3] + o[4] + o[5] - o[6] - o[7]) * .5;
            const double M = (tL + tR) * .5, Sd = (tL - tR) * .5 * wid, gw = 1 - duck * std::min(1.0, e * 3);
            const double yl = (M + Sd) * gw, yr = (M - Sd) * gw;
            oL[s] = (float)(xl * (1 - mix) * og + yl * mix * WG * og); oR[s] = (float)(xr * (1 - mix) * og + yr * mix * WG * og);
            rms += yl * yl + yr * yr;
        }
        w &= 0x3fffffff; pw &= 0x3fffffff; sw &= 0x3fffffff;
        if (pk == 0 && rms / n < 1e-14 && fz < 1e-4 && fzS.target == 0) { quiet += n; if (quiet >= (long)sr) { sleeping = true; quiet = 0; clearAll(); } }
        else quiet = 0;
    }
    void flushTiny() override { for (double& v : dz) z(v); z(hpL); z(hpR); z(e); }
};

}  // namespace hall
}  // namespace al
