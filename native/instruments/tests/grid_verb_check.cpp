// The Grid's Reverb module on the Stage's ring (native/instruments/grid_verb.h, docs/reverb-ring.md), checked against
// the eight-line module it replaced (kept here as it was, for comparing only):
//   the module alone: it rings as long as the old one in the lows, mids and highs, is as loud on noise, begins when it
//   did, is dense from its first moment and has no holes between its resonances; both sides alike; the same at 44.1,
//   48 and 96 kHz; a Size that jumps or sweeps under a tone does not click; reset() gives the same bits again; silence
//   in is exact silence out; the light form (16 lines) is as loud and as long;
//   in the Grid: once for all voices, once per voice and inside a loop of cables it stays finite and rings out; Mix 0
//   is the dry sound to the bit; blocks of any size change nothing; a second note after the silence is the first note
//   again; two runs give the same bits.
// Run under ASan+UBSan too (the module gives the ring no memory for what it never asks of it). One line per check.
//   build/instruments/grid_verb_check
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../grid_verb.h"
#include "../instrument.h"

using namespace al;
using namespace al::inst;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-78s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }

// the module as it was before (grid.cpp up to update 1.845)
class OldVerb {
public:
    void prepare(double sr) {
        sr_ = sr;
        static const int kLen[8] = {1031, 1229, 1427, 1627, 1831, 2053, 2311, 2579};
        for (int i = 0; i < 8; i++) { len_[i] = std::max(16, (int)std::lround(kLen[i] * sr / 48000.0)); line_[i].allocate((size_t)len_[i] + 4); damp_[i].set(5200, sr); }
        inL_.set(4200, sr); inR_.set(4200, sr);
        rt_ = -1;
    }
    void tick(double xl, double xr, double size, double& ol, double& orr) {
        const double rt = std::max(.15, .5 * size);
        if (rt != rt_) { rt_ = rt; for (int i = 0; i < 8; i++) g_[i] = std::pow(10.0, -3.0 * len_[i] / (rt * sr_)); wg_ = .62 / std::sqrt(rt); }
        double y[8], s = 0;
        for (int i = 0; i < 8; i++) { y[i] = damp_[i].tick(line_[i].at((size_t)len_[i])) * g_[i]; s += y[i]; }
        const double a = inL_.tick(xl), b = inR_.tick(xr), hs = s * .25;
        double rl = 0, rr = 0;
        for (int i = 0; i < 8; i++) {
            line_[i].push(y[i] - hs + ((i & 1) ? b : a) * ((i & 2) ? -.5 : .5));
            if (i & 1) rr += y[i]; else rl += y[i];
        }
        ol = rl * wg_; orr = rr * wg_;
    }
private:
    double sr_ = 48000, rt_ = -1, wg_ = 1, g_[8] = {0};
    int len_[8] = {0};
    dsp::DelayLine line_[8];
    dsp::OnePole damp_[8], inL_, inR_;
};

typedef std::vector<double> Buf;
struct St { Buf l, r; };
// in: 0 an impulse on both sides, 1 an impulse on the left, 2 white noise for a second then nothing, 3 steady noise
static Buf source(int in, size_t n, double sr) {
    Buf x(n, 0.0); uint32_t s = 12345;
    if (in <= 1) x[0] = 1;
    else for (size_t i = 0; i < n && (in == 3 || i < (size_t)sr); i++) { s = s * 1664525u + 1013904223u; x[i] = ((int)(s >> 8) - (1 << 23)) / (double)(1 << 23) * .25; }
    return x;
}
template <class V> static St wet(V& v, const Buf& x, double size, bool leftOnly = false) {
    St o; o.l.resize(x.size()); o.r.resize(x.size());
    for (size_t i = 0; i < x.size(); i++) v.tick(x[i], leftOnly ? 0 : x[i], size, o.l[i], o.r[i]);
    return o;
}
static St runNew(const Buf& x, double size, double sr, bool light = false, bool leftOnly = false) { GridVerb v; v.prepare(sr, light); return wet(v, x, size, leftOnly); }
static St runOld(const Buf& x, double size, double sr, bool leftOnly = false) { OldVerb v; v.prepare(sr); return wet(v, x, size, leftOnly); }
static double energy(const Buf& x, size_t a = 0, size_t b = 0) { if (!b) b = x.size(); double s = 0; for (size_t i = a; i < b && i < x.size(); i++) s += x[i] * x[i]; return s; }
static double db10(double v) { return 10 * std::log10(std::max(v, 1e-30)); }
static Buf band(const Buf& x, double fc, double sr) {      // an octave around fc (two band passes in a row)
    dsp::Svf a, b; a.set(fc, 1.4, sr, dsp::Svf::BP); b.set(fc, 1.4, sr, dsp::Svf::BP);
    Buf y(x.size()); for (size_t i = 0; i < x.size(); i++) y[i] = b.tickMode(a.tickMode(x[i], dsp::Svf::BP), dsp::Svf::BP);
    return y;
}
// seconds to fall 60 dB, from the slope between -5 and -25 dB of what is still to come (Schroeder)
static double ringTime(const St& h, double fc, double sr) {
    const Buf l = fc > 0 ? band(h.l, fc, sr) : h.l, r = fc > 0 ? band(h.r, fc, sr) : h.r;
    Buf e(l.size()); double s = 0;
    for (size_t i = l.size(); i-- > 0;) { s += l[i] * l[i] + r[i] * r[i]; e[i] = s; }
    double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
    for (size_t i = 0; i < e.size(); i++) {
        const double d = db10(e[i] / e[0]); if (d > -5) continue; if (d < -25) break;
        const double t = i / sr; sx += t; sy += d; sxx += t * t; sxy += t * d; n++;
    }
    if (n < 8) return 0;
    return -60 / ((n * sxy - sx * sy) / (n * sxx - sx * sx));
}
static double firstMs(const St& h, double sr) { for (size_t i = 0; i < h.l.size(); i++) if (std::fabs(h.l[i]) + std::fabs(h.r[i]) > 1e-9) return 1000.0 * i / sr; return -1; }
// echo density around t seconds (Abel and Huang): the share of samples outside one standard deviation, against a Gaussian's
static double density(const St& h, double t, double sr) {
    const size_t a = (size_t)((t - .01) * sr), b = (size_t)((t + .01) * sr); double s = 0; int n = 0;
    for (size_t i = a; i < b; i++) { const double v = h.l[i] + h.r[i]; s += v * v; }
    const double sd = std::sqrt(s / (b - a)); if (sd <= 0) return 0;
    for (size_t i = a; i < b; i++) if (std::fabs(h.l[i] + h.r[i]) > sd) n++;
    return (double)n / (b - a) / .3173;
}
// how deep the answer falls between its resonances: the level a twentieth of the frequencies from 200 to 2000 Hz stay
// under, against the middle one (dB; an even, dense ring: -11)
static double holes(const St& h, double sr) {
    std::vector<double> p;
    for (double f = 200; f < 2000; f *= 1.0013) {
        double re = 0, im = 0; const double w = 2 * M_PI * f / sr, cw = std::cos(w), sw = std::sin(w); double c = 1, s = 0;
        for (size_t i = 0; i < h.l.size(); i++) { re += h.l[i] * c; im += h.l[i] * s; const double c2 = c * cw - s * sw; s = s * cw + c * sw; c = c2; }
        p.push_back(re * re + im * im);
    }
    std::sort(p.begin(), p.end());
    return db10(p[p.size() / 20] / p[p.size() / 2]);
}
// the largest second difference (a click is a step in one sample) over what a clean tone of hz at that level has
static double kink(const Buf& x, double hz, double sr, size_t a, size_t b) {
    const double w2 = std::pow(2 * M_PI * hz / sr, 2); const size_t win = (size_t)(.025 * sr); double worst = 0;
    for (size_t i = a; i + win <= b && i + win <= x.size(); i += win) {
        double pk = 1e-4, j = 0;
        for (size_t k = i; k < i + win; k++) pk = std::max(pk, std::fabs(x[k]));
        for (size_t k = std::max<size_t>(i, 2); k < i + win; k++) j = std::max(j, std::fabs(x[k] - 2 * x[k - 1] + x[k - 2]));
        worst = std::max(worst, j / (pk * w2));
    }
    return worst;
}

// ---- the Grid with a patch ----
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
static const char* kSrc = R"({"id":"o","type":"osc","p":{"wave":"sawtooth","semi":0,"fm":0}},{"id":"e","type":"adsr","p":{"a":0.005,"d":0.3,"s":0.6,"r":0.2}},{"id":"v","type":"vca","p":{}})";
static const char* kSrcC = R"({"a":"o","ao":0,"b":"v","bi":0},{"a":"e","ao":0,"b":"v","bi":1})";
static std::string patch(const std::string& mods, const std::string& cables) {
    return std::string("{\"preset\":\"grid\",\"gain\":0.6,\"g\":{\"mods\":[") + kSrc + (mods.empty() ? "" : ",") + mods + ",{\"id\":\"out\",\"type\":\"out\",\"p\":{\"lvl\":0.3}}],\"cables\":[" + kSrcC + "," + cables + "]}}";
}
static const std::string kVerb = R"({"id":"r","type":"verb","p":{"size":2,"mix":40}})";
static std::string shared(const std::string& verb = kVerb) { return patch(verb, R"({"a":"v","ao":0,"b":"r","bi":0},{"a":"r","ao":0,"b":"out","bi":0})"); }
static std::string perVoice() { return patch(kVerb + R"(,{"id":"f","type":"filt","p":{"type":"lowpass","cut":9000,"res":0.7,"mod":0}})", R"({"a":"v","ao":0,"b":"r","bi":0},{"a":"r","ao":0,"b":"f","bi":0},{"a":"f","ao":0,"b":"out","bi":0})"); }
static std::string looped() { return patch(R"({"id":"m","type":"mix","p":{}},)" + kVerb + R"(,{"id":"a","type":"atten","p":{"amt":0.3}})", R"({"a":"v","ao":0,"b":"m","bi":0},{"a":"m","ao":0,"b":"r","bi":0},{"a":"r","ao":0,"b":"a","bi":0},{"a":"a","ao":0,"b":"m","bi":1},{"a":"r","ao":0,"b":"out","bi":0})"); }
static std::string dry() { return patch("", R"({"a":"v","ao":0,"b":"out","bi":0})"); }
struct Note { double at, len; int pitch; };
// plays notes through a Grid patch; blocks: the block sizes in turn
static St play(const std::string& json, const std::vector<Note>& notes, double secs, const std::vector<int>& blocks, double sr = 48000) {
    auto I = makeInstrument("grid"); I->prepare(sr); I->setJson(jv(json));
    const long n = (long)(secs * sr); St o; o.l.resize((size_t)n); o.r.resize((size_t)n);
    std::vector<float> L(4096), R(4096); size_t k = 0;
    for (long at = 0; at < n;) {
        const int m = (int)std::min<long>(blocks[k++ % blocks.size()], n - at);
        for (const Note& q : notes) {
            const long a = (long)(q.at * sr), b = (long)((q.at + q.len) * sr);
            if (a >= at && a < at + m) I->noteOn((int)(a - at), q.pitch, .9);
            if (b >= at && b < at + m) I->noteOff((int)(b - at), q.pitch);
        }
        I->process(L.data(), R.data(), m);
        for (int i = 0; i < m; i++) { o.l[(size_t)(at + i)] = L[i]; o.r[(size_t)(at + i)] = R[i]; }
        at += m;
    }
    return o;
}
static bool finite(const St& s) { for (double v : s.l) if (!std::isfinite(v)) return false; for (double v : s.r) if (!std::isfinite(v)) return false; return true; }
static double peak(const St& s, size_t a = 0, size_t b = 0) { if (!b) b = s.l.size(); double p = 0; for (size_t i = a; i < b; i++) p = std::max(p, std::max(std::fabs(s.l[i]), std::fabs(s.r[i]))); return p; }
static size_t differ(const St& a, const St& b, size_t from = 0, size_t to = 0, size_t shift = 0) {
    if (!to) to = a.l.size(); size_t n = 0;
    for (size_t i = from; i < to; i++) if ((float)a.l[i] != (float)b.l[i + shift] || (float)a.r[i] != (float)b.r[i + shift]) n++;
    return n;
}

int main() {
    const double SR = 48000;
    // ---- the module alone, against the old one ----
    for (double size : {.9, 1.8, 3.5, 6.0}) {
        const size_t n = (size_t)((.5 * size * 2.4 + 1.2) * SR);
        const St a = runOld(source(0, n, SR), size, SR), b = runNew(source(0, n, SR), size, SR);
        char nm[160];
        for (double fc : {1000.0, 2000.0, 4000.0, 8000.0}) {      // (under 500 Hz the old module had too few resonances for a steady slope)
            const double ra = ringTime(a, fc, SR), rb = ringTime(b, fc, SR);
            snprintf(nm, sizeof nm, "Size %.1f: rings as long as the old module at %.0f Hz (within 8 %%; ratio)", size, fc);
            check(nm, std::fabs(rb / ra - 1) < .08, rb / ra);
        }
        snprintf(nm, sizeof nm, "Size %.1f: the lows ring for half the Size in seconds (within 8 %%; seconds)", size);
        check(nm, std::fabs(ringTime(b, 250, SR) / (.5 * size) - 1) < .08, ringTime(b, 250, SR));
        const St na = runOld(source(3, (size_t)(6 * SR), SR), size, SR), nb = runNew(source(3, (size_t)(6 * SR), SR), size, SR);
        const size_t from = (size_t)(2 * SR);
        const double d = db10((energy(nb.l, from) + energy(nb.r, from)) / (energy(na.l, from) + energy(na.r, from)));
        snprintf(nm, sizeof nm, "Size %.1f: as loud as the old module on noise (within 0.5 dB; dB)", size); check(nm, std::fabs(d) < .5, d);
        for (double fc : {250.0, 1000.0, 4000.0}) {
            const double db_ = db10(energy(band(nb.l, fc, SR), from) / energy(band(na.l, fc, SR), from));
            snprintf(nm, sizeof nm, "Size %.1f: the same tone on noise at %.0f Hz (within 1 dB; dB)", size, fc); check(nm, std::fabs(db_) < 1, db_);
        }
        snprintf(nm, sizeof nm, "Size %.1f: the first sound comes when it did, 21.5 ms after the dry one (within 0.5 ms; ms)", size);
        check(nm, std::fabs(firstMs(b, SR) - firstMs(a, SR)) < .5, firstMs(b, SR));
        snprintf(nm, sizeof nm, "Size %.1f: dense from its first moment (density at 30 ms over 0.7; the old one %.2f)", size, density(a, .03, SR));
        check(nm, density(b, .03, SR) > .7, density(b, .03, SR));
        snprintf(nm, sizeof nm, "Size %.1f: no holes between the resonances (over -14 dB; the old one %.1f dB)", size, holes(a, SR));
        check(nm, holes(b, SR) > -14, holes(b, SR));
        const double lr = db10(energy(b.l) / energy(b.r));
        snprintf(nm, sizeof nm, "Size %.1f: both sides alike (within 1 dB; dB)", size); check(nm, std::fabs(lr) < 1, lr);
    }
    {
        const size_t n = (size_t)(2 * SR);
        const St b = runNew(source(0, n, SR), .3, SR);
        check("Size 0.3: the ring time stops at 0.15 s (0.12 to 0.19; seconds)", ringTime(b, 0, SR) > .12 && ringTime(b, 0, SR) < .19, ringTime(b, 0, SR));
        const St o = runNew(source(1, (size_t)(3 * SR), SR), 1.8, SR, false, true);
        check("a sound on the left rings on both sides (the right within 9 dB of the left; dB)", db10(energy(o.r) / energy(o.l)) > -9, db10(energy(o.r) / energy(o.l)));
    }
    // the light form (16 lines): as loud, as long
    for (double size : {1.8, 6.0}) {
        const size_t n = (size_t)((.5 * size * 2.4 + 1.2) * SR); char nm[160];
        const St a = runNew(source(0, n, SR), size, SR), b = runNew(source(0, n, SR), size, SR, true);
        const St na = runNew(source(3, (size_t)(6 * SR), SR), size, SR), nb = runNew(source(3, (size_t)(6 * SR), SR), size, SR, true);
        const size_t from = (size_t)(2 * SR);
        const double d = db10((energy(nb.l, from) + energy(nb.r, from)) / (energy(na.l, from) + energy(na.r, from)));
        snprintf(nm, sizeof nm, "Size %.1f: 16 lines are as loud as 32 on noise (within 0.5 dB; dB)", size); check(nm, std::fabs(d) < .5, d);
        snprintf(nm, sizeof nm, "Size %.1f: 16 lines ring as long as 32 at 1 kHz (within 8 %%; ratio)", size);
        check(nm, std::fabs(ringTime(b, 1000, SR) / ringTime(a, 1000, SR) - 1) < .08, ringTime(b, 1000, SR) / ringTime(a, 1000, SR));
        snprintf(nm, sizeof nm, "Size %.1f: 16 lines are dense from the first moment (over 0.7)", size); check(nm, density(b, .03, SR) > .7, density(b, .03, SR));
    }
    // other sample rates
    {
        const St ref = runNew(source(0, (size_t)(3.5 * SR), SR), 1.8, SR);
        const St nref = runNew(source(3, (size_t)(5 * SR), SR), 1.8, SR);
        for (double sr : {44100.0, 96000.0}) {
            char nm[160];
            const St b = runNew(source(0, (size_t)(3.5 * sr), sr), 1.8, sr);
            snprintf(nm, sizeof nm, "%.0f Hz: rings as long as at 48 kHz at 1 kHz (within 6 %%; ratio)", sr); check(nm, std::fabs(ringTime(b, 1000, sr) / ringTime(ref, 1000, SR) - 1) < .06, ringTime(b, 1000, sr) / ringTime(ref, 1000, SR));
            snprintf(nm, sizeof nm, "%.0f Hz: the first sound at the same time (within 0.5 ms; ms)", sr); check(nm, std::fabs(firstMs(b, sr) - firstMs(ref, SR)) < .5, firstMs(b, sr));
            // (white noise holds more above 4 kHz at a higher rate, which the module does not pass: compare the band it does)
            const St nb = runNew(source(3, (size_t)(5 * sr), sr), 1.8, sr);
            const double d = db10(energy(band(nb.l, 1000, sr), (size_t)(2 * sr)) / (3 * sr) * sr / (energy(band(nref.l, 1000, SR), (size_t)(2 * SR)) / (3 * SR) * SR));
            snprintf(nm, sizeof nm, "%.0f Hz: as loud as at 48 kHz around 1 kHz on noise (within 1 dB; dB)", sr); check(nm, std::fabs(d) < 1, d);
        }
    }
    // Size moves under a tone: no click
    {
        const size_t n = (size_t)(6 * SR); Buf x(n); for (size_t i = 0; i < n; i++) x[i] = .4 * std::min(1.0, i / (.01 * SR)) * std::sin(2 * M_PI * 220 * i / SR);
        GridVerb v; v.prepare(SR); Buf l(n), r(n), l0(n), r0(n);
        for (size_t i = 0; i < n; i++) { const double t = i / SR; const double size = t < 2 ? 1.2 : t < 3 ? 6 : t < 4 ? .3 : .3 + 5.7 * (t - 4) / 2; v.tick(x[i], x[i], size, l[i], r[i]); }
        GridVerb u; u.prepare(SR); for (size_t i = 0; i < n; i++) u.tick(x[i], x[i], 1.2, l0[i], r0[i]);
        const double steady = kink(l0, 220, SR, (size_t)(1 * SR), n);
        check("Size jumps from 1.2 to 6 under a tone: no click (kink as of the steady tail, under 3 times)", kink(l, 220, SR, (size_t)(1.9 * SR), (size_t)(2.6 * SR)) < 3 * steady, kink(l, 220, SR, (size_t)(1.9 * SR), (size_t)(2.6 * SR)) / steady);
        check("Size jumps from 6 to 0.3 under a tone: no click", kink(l, 220, SR, (size_t)(2.9 * SR), (size_t)(3.6 * SR)) < 3 * steady, kink(l, 220, SR, (size_t)(2.9 * SR), (size_t)(3.6 * SR)) / steady);
        check("Size sweeps from 0.3 to 6 in two seconds under a tone: no click", kink(l, 220, SR, (size_t)(3.9 * SR), n) < 3 * steady, kink(l, 220, SR, (size_t)(3.9 * SR), n) / steady);
        bool fin = true; for (size_t i = 0; i < n; i++) fin = fin && std::isfinite(l[i]) && std::isfinite(r[i]);
        check("Size moves: finite", fin, 0);
    }
    // reset, silence, extremes
    {
        const size_t n = (size_t)(3 * SR); const Buf x = source(2, n, SR);
        GridVerb v; v.prepare(SR);
        const St a = wet(v, x, 2.2); v.reset(); const St b = wet(v, x, 2.2);
        check("after reset() the same bits again (samples that differ)", differ(a, b) == 0, (double)differ(a, b));
        GridVerb w; w.prepare(SR); const St z = wet(w, Buf(n, 0.0), 2.2);
        check("silence in: exact silence out", peak(z) == 0, peak(z));
        GridVerb q; q.prepare(SR); Buf big = source(3, n, SR); for (double& s : big) s *= 4000;
        const St o = wet(q, big, 6);
        check("a very loud input at Size 6: finite", finite(o), peak(o));
        // the tail falls to exact silence and stays there
        GridVerb t; t.prepare(SR); const St tl = wet(t, source(2, (size_t)(9 * SR), SR), 1.0);
        check("the tail ends in exact silence (peak of the last second)", peak(tl, (size_t)(8 * SR)) == 0, peak(tl, (size_t)(8 * SR)));
    }
    // ---- in the Grid ----
    {
        const std::vector<Note> ch = {{.01, 1, 48}, {.01, 1, 55}, {.01, 1, 64}};
        const std::vector<int> b128 = {128};
        const St sh = play(shared(), ch, 6, b128), pv = play(perVoice(), ch, 6, b128), lp = play(looped(), ch, 8, b128), dr = play(dry(), ch, 6, b128);
        check("once for all voices: finite and sounds", finite(sh) && peak(sh) > .01, peak(sh));
        check("once per voice (a Filter behind it): finite and sounds", finite(pv) && peak(pv) > .01, peak(pv));
        check("inside a loop of cables: finite and bounded", finite(lp) && peak(lp) < 4, peak(lp));
        check("inside a loop of cables: it rings out (the last second under -80 dB of the peak)", peak(lp, (size_t)(7 * SR)) < 1e-4 * peak(lp), peak(lp, (size_t)(7 * SR)));
        // the tail after the keys (the notes end at 1.01 s, their dry voices by 1.9 s): the wet sound alone
        const size_t a = (size_t)(1.9 * SR), b = (size_t)(3.5 * SR), a2 = (size_t)(1.5 * SR);
        check("the tail rings on after the keys once for all voices (over -90 dB of the notes; the dry patch is silent there)", energy(sh.l, a, b) > 1e-9 * energy(sh.l, 0, a) && energy(dr.l, a, b) == 0, db10(energy(sh.l, a, b) / energy(sh.l, 0, a)));
        check("the tail is as loud per voice as once for all (within 2 dB; dB)", std::fabs(db10(energy(pv.l, a2, b) / energy(sh.l, a2, b))) < 2, db10(energy(pv.l, a2, b) / energy(sh.l, a2, b)));
        const St m0 = play(shared(R"({"id":"r","type":"verb","p":{"size":2,"mix":0}})"), ch, 6, b128);
        check("Mix 0 is the dry patch to the bit (samples that differ)", differ(m0, dr) == 0, (double)differ(m0, dr));
        check("once for all voices: ends in exact silence", peak(sh, (size_t)(5.5 * SR)) == 0, peak(sh, (size_t)(5.5 * SR)));
        for (const char* which : {"all", "voice"}) {
            const std::string js = which[0] == 'a' ? shared() : perVoice(); const St& ref = which[0] == 'a' ? sh : pv;
            const St o1 = play(js, ch, 6, {1}), o2 = play(js, ch, 6, {7, 64, 1, 300, 33, 2048, 5}), o3 = play(js, ch, 6, b128);
            check(std::string("blocks of one sample change nothing (") + which + ")", differ(ref, o1) == 0, (double)differ(ref, o1));
            check(std::string("blocks of mixed sizes change nothing (") + which + ")", differ(ref, o2) == 0, (double)differ(ref, o2));
            check(std::string("two runs give the same bits (") + which + ")", differ(ref, o3) == 0, (double)differ(ref, o3));
        }
        // a second note after the silence (the instrument has rested) is the first note again
        const double gap = 14;
        const St two = play(shared(), {{.01, .5, 57}, {.01 + gap, .5, 57}}, gap + 5, b128);
        const size_t sh2 = (size_t)(gap * SR);
        check("a second note after the silence is the first note again (samples that differ)", differ(two, two, 0, (size_t)(4.5 * SR), sh2) == 0, (double)differ(two, two, 0, (size_t)(4.5 * SR), sh2));
        const St two2 = play(perVoice(), {{.01, .5, 57}, {.01 + gap, .5, 57}}, gap + 5, b128);
        check("the same with the Reverb in every voice", differ(two2, two2, 0, (size_t)(4.5 * SR), sh2) == 0, (double)differ(two2, two2, 0, (size_t)(4.5 * SR), sh2));
        // a voice taken again while its Reverb still rings starts from silence: seventeen notes in a row
        std::vector<Note> many; for (int i = 0; i < 40; i++) many.push_back({.01 + .05 * i, .04, 48 + (i * 7) % 24});
        const St mv = play(perVoice(), many, 8, b128);
        check("forty quick notes with a Reverb in every voice: finite and bounded", finite(mv) && peak(mv) < 4, peak(mv));
        const St s96 = play(shared(), ch, 6, b128, 96000), s44 = play(perVoice(), ch, 6, b128, 44100);
        check("the Grid at 96 kHz and 44.1 kHz: finite", finite(s96) && finite(s44), peak(s96));
    }
    // ---- the Type filter (25 Dec 2026, engine/core/filter_models.h) ----
    {
        auto type = [](const char* p) { return patch(std::string(R"({"id":"f","type":"morph","p":)") + p + "}", R"({"a":"v","ao":0,"b":"f","bi":0},{"a":"f","ao":0,"b":"out","bi":0})"); };
        const std::vector<Note> ch = {{.01, 1, 48}, {.01, 1, 55}, {.01, 1, 64}};
        const St lo = play(type(R"({"ty":0,"cut":15000,"res":0})"), ch, 2, {128}), hi = play(type(R"({"ty":66.7,"cut":15000,"res":0})"), ch, 2, {128}), full = play(type(R"({"ty":40,"cut":900,"res":100})"), ch, 3, {128});
        const size_t n = (size_t)SR;
        const double all = energy(play(dry(), ch, 2, {128}).l, 0, n);
        check("Type filter: low with the cutoff at 15 kHz is the sound as it was (dB)", std::fabs(db10(energy(lo.l, 0, n) / all)) < .5, db10(energy(lo.l, 0, n) / all));
        check("Type filter: high at 15 kHz leaves almost nothing (dB)", db10(energy(hi.l, 0, n) / all) < -20, db10(energy(hi.l, 0, n) / all));
        check("Type filter: full resonance is finite and bounded", finite(full) && peak(full) > .01 && peak(full) < 4, peak(full));
        const St a = play(type(R"({"ty":50,"cut":900,"res":40})"), ch, 2, {128}), b = play(type(R"({"ty":50,"cut":900,"res":40})"), ch, 2, {1, 300, 33});
        check("Type filter: blocks of mixed sizes change nothing", differ(a, b) == 0, (double)differ(a, b));
    }
    printf("%s: %d of %d\n", fails ? "FAIL" : "PASS", total - fails, total);
    return fails ? 1 : 0;
}
