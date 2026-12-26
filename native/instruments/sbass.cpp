// Sub (preset "sbass"), native (task NI): the app's sub bass built from exact overtones (sbsCore and the al-sbs
// worklet). Written fresh in C++ on native/dsp. The wave is a sum of sine overtones, so it stays clean on every key:
//  - the fixed part (worked out when a knob of it moves): a sine, Shape toward a triangle, square or saw (each overtone
//    with a Lanczos taper), the 2nd and 3rd, Drive (a tanh of the wave, analysed back into overtones, Asymmetry adds
//    even ones, the note's own phase kept) and Octave up;
//  - per note and per 16 frames: Phones (overtones 2 to 10 just above 100 Hz), Top (4th to 8th above 140 Hz, SND-6b),
//    everything near Nyquist faded out, Width (overtones above 150 Hz turned apart left and right);
//  - one voice at a time (Glide: off, legato or always; the last voice fades out in 3 to 30 ms on a new note), Same
//    start (every note at Start phase), Pitch drop and Drop time (an 808 knock), Velocity, Key level (low notes louder);
//  - the envelope: a raised-cosine attack, a (1 + x) e^-x decay to Sustain, a smooth release, then a 0.4 ms two-pole
//    smoothing so no stage ever clicks;
//  - Tone (low pass) and Low cut (high pass): two-pole filters after the voices.
// Every knob glides on the sounding note (H20): the fixed part's overtones move over about 4 ms, Phones, Top, Width,
// Key level, Sustain, Tone, Low cut and Output over about 5 ms, the level of each overtone ramps over 16 frames.
// Attack, Decay, Release, Pitch drop, Velocity and Octave reach the next note (as in the app). Pitch bend and the
// mod wheel as the other built-in instruments (instrument.h).
#include <cmath>
#include <cstring>
#include <vector>
#include "../dsp/al_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {

namespace {
constexpr int kNH = 96, kNT = 2048, kGrid = 16;
const double* sineTable() {
    struct T { double t[kNT]; T() { for (int i = 0; i < kNT; i++) t[i] = std::sin(dsp::kTau * i / kNT); } };
    static const T t; return t.t;   // made once, whatever thread asks first
}
inline double sbSm(double x) { return x <= 0 ? 0 : x >= 1 ? 1 : x * x * (3 - 2 * x); }
// lower notes louder by up to 10 dB per octave around 49 Hz, at most 12 dB either way
inline double keyLv(double kt, double f) {
    if (!(kt > 0)) return 1;
    double d = kt * 10 * std::log2(49 / std::max(1.0, f));
    d = std::max(-12.0, std::min(12.0, d));
    return std::pow(10.0, d / 20);
}
}  // namespace

class SubBass : public Instrument {
public:
    SubBass() { sineTable(); }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"shp", "Shape", "%", 0, 100, 0}, {"h2", "2nd", "%", 0, 100, 0}, {"h3", "3rd", "%", 0, 100, 0},
            {"ss", "Phones", "%", 0, 100, 0}, {"tp", "Top", "%", 0, 100, 0}, {"drv", "Drive", "%", 0, 100, 0},
            {"asy", "Asymmetry", "%", 0, 100, 0, false},   // acts only with Drive up
            {"oct", "Octave up", "%", 0, 100, 0}, {"pa", "Pitch drop", "st", -24, 48, 0},
            {"pt", "Drop time", "s", .005, .5, .04, false},   // acts only with Pitch drop
            {"gl", "Glide", "s", 0, 1, .06}, {"ph", "Start phase", "deg", 0, 360, 0, false},   // 0 and 360 are one point
            {"att", "Attack", "s", .001, .5, .005}, {"dec", "Decay", "s", .01, 10, .4, false},   // acts only with Sustain under 100 %
            {"sus", "Sustain", "x%", 0, 1, 1}, {"rel", "Release", "s", .005, 5, .06}, {"vs", "Velocity", "%", 0, 100, 30},
            {"kt", "Key level", "%", 0, 100, 0}, {"cut", "Tone", "Hz", 40, 20000, 20000}, {"lc", "Low cut", "Hz", 10, 80, 10},
            {"wid", "Width", "%", 0, 100, 0, false},   // acts only on overtones (Shape, Drive, ...)
            {"og", "Output", "dB", -24, 24, 0, false}, {"oc", "Octave", "", -2, 2, 0, false}, {"rt", "Same start", "", 0, 1, 1, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "wv") { const int w = v == "q" ? 1 : v == "s" ? 2 : 0; if (w != wv_) { wv_ = w; dirty_ = true; } }
        else if (key == "gm") gm_ = v == "a" ? 2 : v == "o" ? 0 : 1;
    }

    // the picture's view of the wave (native/app/devices/inst_sound.cpp): overtone h as a[h] sin + b[h] cos after Tone and Low cut,
    // for the key `pitch`; f = its frequency. For a separate instance that plays nothing. Returns the number of overtones.
    int spectrum(int pitch, std::vector<double>& a, std::vector<double>& b, double& f) {
        computeStatic();
        std::memcpy(sa_, ta_, sizeof sa_); std::memcpy(sb_, tb_, sizeof sb_); sn_ = tn_;
        ssV_ = p("ss") / 100; tpV_ = p("tp") / 100;
        f = dsp::mtof(pitch + 12 * std::lround(p("oc")));
        const int n = dyn(f, f);
        a.assign(n + 1, 0); b.assign(n + 1, 0);
        const double cut = p("cut"), lc = p("lc");
        for (int h = 1; h <= n; h++) {
            double re = 1, im = 0;
            if (cut < 19500) { const double s = h * f / cut, dr = 1 - s * s, di = s * kSq2, m = dr * dr + di * di; re = dr / m; im = -di / m; }
            if (lc > 10.5) { const double s = h * f / lc, dr = 1 - s * s, di = s * kSq2, m = dr * dr + di * di, r2 = -s * s * dr / m, i2 = s * s * di / m, x = re * r2 - im * i2; im = re * i2 + im * r2; re = x; }
            a[h] = xa_[h] * re - xb_[h] * im; b[h] = xa_[h] * im + xb_[h] * re;
        }
        return n;
    }

protected:
    void reset() override {
        for (V& v : v_) v.on = false;
        cur_ = nullptr; hasLast_ = false; k_ = 0;
        std::memset(z_, 0, sizeof z_);
        for (dsp::Smoother* s : {&ss_, &tp_, &kt_, &wid_, &cut_, &lc_, &sus_, &og_}) s->setTime(5, sr_ / kGrid);
        kSpec_ = 1 - std::exp(-kGrid / (.004 * sr_));
        settle();
    }
    void settle() override {
        computeStatic();
        std::memcpy(sa_, ta_, sizeof sa_); std::memcpy(sb_, tb_, sizeof sb_); sn_ = tn_;
        ss_.snap(p("ss") / 100); tp_.snap(p("tp") / 100); kt_.snap(p("kt") / 100); wid_.snap(p("wid") / 100);
        cut_.snap(std::log(p("cut"))); lc_.snap(std::log(p("lc"))); sus_.snap(p("sus")); og_.snap(p("og"));
        ssV_ = ss_.v; tpV_ = tp_.v; ktV_ = kt_.v; widV_ = wid_.v; susV_ = sus_.v; ogV_ = og_.v; wide_ = widV_ > 1e-6; specWait_ = 0;
    }
    void changed(const std::string& key) override {
        const double x = p(key);
        if (key == "shp" || key == "h2" || key == "h3" || key == "drv" || key == "asy" || key == "oct") dirty_ = true;
        else if (key == "ss") ss_.set(x / 100); else if (key == "tp") tp_.set(x / 100); else if (key == "kt") kt_.set(x / 100);
        else if (key == "wid") wid_.set(x / 100); else if (key == "cut") cut_.set(std::log(x)); else if (key == "lc") lc_.set(std::log(x));
        else if (key == "sus") sus_.set(x); else if (key == "og") og_.set(x);
    }
    void setExtra(const std::string& key, double v) override { (void)key; (void)v; }   // the page's own keys (r, ipk, kOpen, ...)

    void onNoteOn(int pitch, double vel) override {
        const double lt = kL440 + (pitch + 12 * std::lround(p("oc")) - 69) / 12.0;
        V* c = cur_;
        if (gm_ && c && c->on && c->st < 2 && c->nh > 0) {   // legato: the held note glides on
            if (c->nh < kHeld) { c->hp[c->nh] = pitch; c->hl[c->nh] = lt; c->nh++; }
            glide(*c, lt); lastT_ = lt; hasLast_ = true; return;
        }
        double ph = p("ph") / 360; ph -= std::floor(ph);
        if (p("rt") < .5 && c) ph = c->ph;
        const double att = p("att");
        for (V& v : v_) if (v.on) choke(v, std::max(.003, std::min(.03, att)));
        V* v = nullptr;
        for (V& u : v_) if (!u.on) { v = &u; break; }
        if (!v) { v = &v_[0]; for (V& u : v_) if (u.lv < v->lv) v = &u; }
        V& o = *v;
        o.on = true; o.nh = 1; o.hp[0] = pitch; o.hl[0] = lt; o.ph = ph; o.lt = lt;
        if (gm_ == 2 && p("gl") > 0 && hasLast_ && lastT_ != lt) { o.lf = lastT_; glide(o, lt); } else { o.lf = lt; o.gs = false; }
        o.fb = std::exp2(o.lf); o.pe = p("pa"); o.pk = std::exp(-3 / (p("pt") * sr_));
        o.st = 0; o.t = 0; o.l0 = 0; o.lv = 0; o.dm = 1; o.du = 0; o.e1 = o.e2 = 0;
        o.ia = 1.0 / std::max(1.0, att * sr_);
        const double vs = p("vs") / 100;
        o.amp = 1 - vs + vs * std::min(1.5, vel);
        cur_ = &o; lastT_ = lt; hasLast_ = true;
        voiceTargets(o, true);
    }
    void onNoteOff(int pitch) override {
        V* c = cur_;
        if (!c || !c->on || c->nh == 0) return;
        const int top = c->hp[c->nh - 1];
        int at = -1;
        for (int k = c->nh - 1; k >= 0; k--) if (c->hp[k] == pitch) { at = k; break; }
        if (at < 0) return;
        for (int k = at; k + 1 < c->nh; k++) { c->hp[k] = c->hp[k + 1]; c->hl[k] = c->hl[k + 1]; }
        c->nh--;
        if (c->nh == 0) release(*c);
        else if (c->hp[c->nh - 1] != top || at == c->nh) { glide(*c, c->hl[c->nh - 1]); lastT_ = c->hl[c->nh - 1]; }
    }
    void onAllOff() override { for (V& v : v_) if (v.on) choke(v, .005); }

    void renderSpan(float* L, float* R, int n) override {
        for (int i = 0; i < n; i++) {
            if ((k_++ % kGrid) == 0) grid();
            const double pm = pitchMod(sr_);
            const double sus = susV_, isr = 1.0 / sr_;
            double oL = 0, oR = 0;
            for (V& v : v_) {
                if (!v.on) continue;
                if (v.gs) { v.lf += v.ls; if (v.ls > 0 ? v.lf >= v.lt : v.lf <= v.lt) { v.lf = v.lt; v.gs = false; } const KeyGlide* kg = keyGlide(); v.fb = kg ? kg->stepHz(std::exp2(v.lf), std::exp2(v.lt)) : std::exp2(v.lf); }
                double inc = v.fb * isr * pm;
                if (v.pe != 0) { inc *= std::exp2(v.pe / 12); v.pe *= v.pk; if (std::fabs(v.pe) < 1e-4) v.pe = 0; }
                double lv;
                if (v.st == 0) { v.t++; const double x = v.t * v.ia; if (x >= 1) { lv = 1; v.st = 1; v.dm = 1; v.du = 0; } else lv = v.l0 + (1 - v.l0) * (.5 - .5 * std::cos(dsp::kPi * x)); }
                else if (v.st == 1) { lv = sus + (1 - sus) * (1 + v.du) * v.dm; v.dm *= dkC_; v.du += du_; if (v.dm < 1e-12) v.dm = 0; }
                else if (v.st == 2) { v.t++; const double x = 1 - v.t * v.ir; if (x <= 0) { lv = 0; v.st = 4; } else lv = v.l0 * x * x * x * (4 - 3 * x); }
                else if (v.st == 3) { v.t++; const double x = v.t * v.ic; if (x >= 1) { lv = 0; v.st = 4; } else lv = v.l0 * (.5 + .5 * std::cos(dsp::kPi * x)); }
                else { lv = 0; if (v.e2 < 1e-7) { v.on = false; v.lv = 0; if (cur_ == &v) cur_ = nullptr; continue; } }
                v.lv = lv; v.e1 += (lv - v.e1) * ec_; v.e2 = dsp::flush(v.e2 + (v.e1 - v.e2) * ec_);
                const double an = dsp::kTau * v.ph, s1 = std::sin(an), c1 = std::cos(an), x2 = 2 * c1;
                double o = v.cA[1] * s1 + v.cB[1] * c1, o2 = v.cC[1] * s1 + v.cD[1] * c1;
                const int nh = v.n;
                double sp = 0, sc = s1, cp = 1, cc = c1;
                if (wide_) for (int h = 2; h <= nh; h++) { const double sn = x2 * sc - sp, cn = x2 * cc - cp; sp = sc; sc = sn; cp = cc; cc = cn; o += v.cA[h] * sn + v.cB[h] * cn; o2 += v.cC[h] * sn + v.cD[h] * cn; }
                else for (int h = 2; h <= nh; h++) { const double sn = x2 * sc - sp, cn = x2 * cc - cp; sp = sc; sc = sn; cp = cc; cc = cn; o += v.cA[h] * sn + v.cB[h] * cn; }
                const double a = v.e2 * v.g;
                oL += o * a; oR += (wide_ ? o2 : o) * a;
                v.g += v.dg;
                if (v.mv) for (int h = 1; h <= nh; h++) { v.cA[h] += v.dA[h]; v.cB[h] += v.dB[h]; v.cC[h] += v.dC[h]; v.cD[h] += v.dD[h]; }
                v.ph += inc; if (v.ph >= 1) v.ph -= 1;
            }
            // Tone and Low cut: two-pole TPT filters (stay exact while the cutoff moves); left, and right when Width is on
            double x = oL, y = oR;
            inL_ = x; inR_ = y;
            if (lpOn_) { x = svf(x, z_[0], z_[1], a1_, a2_, a3_, false); y = svf(y, z_[2], z_[3], a1_, a2_, a3_, false); }
            if (hpOn_) { x = svf(x, z_[4], z_[5], b1_, b2_, b3_, true); y = svf(y, z_[6], z_[7], b1_, b2_, b3_, true); }
            L[i] = (float)x; R[i] = (float)(wide_ ? y : x);
        }
    }

private:
    static constexpr int kVoices = 6, kHeld = 16;
    static constexpr double kL440 = 8.78135971352466;   // log2(440)
    struct V {
        bool on = false, gs = false, mv = false;
        int st = 4, nh = 0, n = 1, hp[kHeld] = {0};
        double hl[kHeld] = {0};
        double ph = 0, lf = 0, lt = 0, ls = 0, fb = 0, pe = 0, pk = 1, t = 0, l0 = 0, lv = 0, dm = 1, du = 0, ia = 1, ir = 1, ic = 1, amp = 1;
        double e1 = 0, e2 = 0, g = 0, dg = 0, tg = 0;
        double cA[kNH + 1] = {0}, cB[kNH + 1] = {0}, cC[kNH + 1] = {0}, cD[kNH + 1] = {0};   // now
        double tA[kNH + 1] = {0}, tB[kNH + 1] = {0}, tC[kNH + 1] = {0}, tD[kNH + 1] = {0};   // at the next grid point
        double dA[kNH + 1] = {0}, dB[kNH + 1] = {0}, dC[kNH + 1] = {0}, dD[kNH + 1] = {0};   // per frame
    };

    static double svf(double x, double& s1, double& s2, double a1, double a2, double a3, bool high) {
        const double v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = dsp::flush(2 * v1 - s1); s2 = dsp::flush(2 * v2 - s2);
        return high ? x - kSq2 * v1 - v2 : v2;
    }
    static constexpr double kSq2 = 1.4142135623730951;

    void glide(V& v, double lt) {
        v.lt = lt;
        const double n = std::max(.003, p("gl")) * sr_;
        if (v.lf == lt) { v.gs = false; v.fb = std::exp2(lt); }
        else { v.ls = (lt - v.lf) / n; v.gs = true; }
    }
    void choke(V& v, double t) {
        v.nh = 0;
        if (v.st >= 3) return;
        const double n = std::max(1.0, t * sr_);
        if (v.st == 2 && (1 - v.t * v.ir) / v.ir <= n) return;
        v.l0 = v.lv; v.t = 0; v.st = 3; v.ic = 1 / n;
    }
    void release(V& v) {
        v.nh = 0;
        if (v.st < 2) { v.l0 = v.lv; v.t = 0; v.st = 2; v.ir = 1.0 / std::max(1.0, p("rel") * sr_); }
    }

    // the fixed part of the wave (the app's stat()): sine parts ta_, cosine parts tb_, count tn_
    void computeStatic() {
        dirty_ = false;
        double* a = ta_; double* b = tb_;
        for (int h = 0; h <= kNH; h++) a[h] = b[h] = 0;
        a[1] = 1;
        const double s = p("shp") / 100, drv = p("drv") / 100, asy = p("asy") / 100, oct = p("oct") / 100;
        if (s > 0)
            for (int h = 2; h <= kNH; h++) {
                double u = 0;
                if (wv_ == 2) u = 1.0 / h;
                else if (h & 1) u = wv_ == 1 ? 1.0 / h : ((((h - 1) >> 1) & 1) ? -1.0 : 1.0) / (h * h);
                if (u != 0) { const double x = dsp::kPi * h / (kNH + 1); a[h] = s * u * std::sin(x) / x; }
            }
        a[2] += p("h2") / 100; a[3] += p("h3") / 100;
        if (drv > 0) {
            const double* ST = sineTable();
            const double k = .001 + std::pow(drv, 1.5) * 8, bi = asy * .7;
            int n = 1;
            for (int h = kNH; h > 1; h--) if (a[h] != 0) { n = h; break; }
            double pk = 0;
            for (int i = 0; i < kNT; i++) {
                double v = 0;
                for (int h = 1; h <= n; h++) if (a[h] != 0) v += a[h] * ST[(h * i) & (kNT - 1)];
                y_[i] = v; pk = std::max(pk, std::fabs(v));
            }
            pk = std::max(pk, 1e-9);
            for (int i = 0; i < kNT; i++) y_[i] = std::tanh(k * (y_[i] / pk + bi));
            for (int h = 1; h <= kNH; h++) {
                double sa = 0, sb = 0;
                for (int i = 0; i < kNT; i++) { const int j = (h * i) & (kNT - 1); sa += y_[i] * ST[j]; sb += y_[i] * ST[(j + kNT / 4) & (kNT - 1)]; }
                a[h] = sa * 2 / kNT; b[h] = sb * 2 / kNT;
            }
            const double m = std::max(1e-12, std::hypot(a[1], b[1])), p1 = std::atan2(b[1], a[1]);
            for (int h = 1; h <= kNH; h++) {
                const double c = std::cos(h * p1), d = std::sin(h * p1), x = a[h], z = b[h];
                const double w = h > 1 ? std::sin(dsp::kPi * h / (kNH + 1)) / (dsp::kPi * h / (kNH + 1)) : 1;
                a[h] = (x * c + z * d) / m * w; b[h] = (z * c - x * d) / m * w;
            }
            a[1] = 1; b[1] = 0;
        }
        if (oct > 0) {
            double a0[kNH + 1], b0[kNH + 1];
            std::memcpy(a0, a, sizeof a0); std::memcpy(b0, b, sizeof b0);
            for (int h = 1; h * 2 <= kNH; h++) { a[h * 2] += oct * a0[h]; b[h * 2] += oct * b0[h]; }
        }
        int n = 1;
        for (int h = 2; h <= kNH; h++) { if (std::fabs(a[h]) < 1e-7) a[h] = 0; if (std::fabs(b[h]) < 1e-7) b[h] = 0; if (a[h] != 0 || b[h] != 0) n = h; }
        tn_ = n;
    }

    // the wave for one note (the app's dyn()): the fixed part, Phones and Top, the Nyquist fade; returns the count
    int dyn(double f, double fmax) {
        int n = sn_;
        for (int h = 1; h <= n; h++) { xa_[h] = sa_[h]; xb_[h] = sb_[h]; }
        for (int h = n + 1; h <= kNH; h++) xa_[h] = xb_[h] = 0;
        const double ss = ssV_, tp = tpV_;
        if (ss > 0)
            for (int h = 2; h <= 10; h++) {
                const double x = h * f; if (x <= 85) continue;
                double w = sbSm((x - 85) / 40) * (x > 125 ? std::pow(125 / x, 1.5) : 1) * ss;
                if (h > 8) w *= (11 - h) / 3.0;
                const double ph = dsp::kPi * h * (h - 1) / 9;
                n = std::max(n, h); xa_[h] += w * std::cos(ph); xb_[h] += w * std::sin(ph);
            }
        if (tp > 0)
            for (int h = 4; h <= 8; h++) {
                const double x = h * f; if (x <= 140) continue;
                const double w = sbSm((x - 140) / 160) * tp * .3 * (9 - h) / 5, ph = dsp::kPi * h * h / 7;
                n = std::max(n, h); xa_[h] += w * std::cos(ph); xb_[h] += w * std::sin(ph);
            }
        const double top = .47 * sr_, wd = .03 * sr_;
        for (int h = n; h >= 1; h--) { const double x = h * fmax; if (x < top - wd) break; const double w = x >= top ? 0 : (top - x) / wd; xa_[h] *= w; xb_[h] *= w; }
        while (n > 1 && xa_[n] == 0 && xb_[n] == 0) n--;
        return n;
    }

    // a voice's overtone levels for the next 16 frames (fresh: at once)
    void voiceTargets(V& v, bool fresh) {
        const double r = v.pe != 0 ? std::exp2(v.pe / 12) : 1;
        const int nn = dyn(v.fb, v.fb * r * 1.01 * std::exp2(2.6 / 12));   // room for the bend and the vibrato
        const int m = v.n, nh = std::max(nn, m);
        if (!fresh) for (int h = 1; h <= m; h++) { v.cA[h] = v.tA[h]; v.cB[h] = v.tB[h]; v.cC[h] = v.tC[h]; v.cD[h] = v.tD[h]; }
        for (int h = 1; h <= nh; h++) {
            const double a = h <= nn ? xa_[h] : 0, b = h <= nn ? xb_[h] : 0;
            if (wide_ && h > 1) {
                const double al = widV_ * .7853981633974483 * sbSm((h * v.fb - 150) / 150) * ((h & 1) ? 1 : -1), c = std::cos(al), s = std::sin(al);
                v.tA[h] = a * c - b * s; v.tB[h] = a * s + b * c; v.tC[h] = a * c + b * s; v.tD[h] = b * c - a * s;
            } else { v.tA[h] = a; v.tB[h] = b; v.tC[h] = a; v.tD[h] = b; }
        }
        const double tg = .5 * std::pow(10.0, ogV_ / 20) * v.amp * keyLv(ktV_, v.fb);
        if (fresh) {
            for (int h = 1; h <= nh; h++) { v.cA[h] = v.tA[h]; v.cB[h] = v.tB[h]; v.cC[h] = v.tC[h]; v.cD[h] = v.tD[h]; v.dA[h] = v.dB[h] = v.dC[h] = v.dD[h] = 0; }
            for (int h = nh + 1; h <= kNH; h++) v.cA[h] = v.cB[h] = v.cC[h] = v.cD[h] = v.tA[h] = v.tB[h] = v.tC[h] = v.tD[h] = 0;
            v.g = v.tg = tg; v.dg = 0; v.mv = false; v.n = nh;
            return;
        }
        // from the last target (reached exactly now) to the new one over the next 16 frames
        v.g = v.tg; v.tg = tg; v.dg = (tg - v.g) / kGrid;
        bool mv = false;
        for (int h = 1; h <= nh; h++) {
            const double a = (v.tA[h] - v.cA[h]) / kGrid, b = (v.tB[h] - v.cB[h]) / kGrid, c = (v.tC[h] - v.cC[h]) / kGrid, d = (v.tD[h] - v.cD[h]) / kGrid;
            v.dA[h] = a; v.dB[h] = b; v.dC[h] = c; v.dD[h] = d;
            if (a != 0 || b != 0 || c != 0 || d != 0) mv = true;
        }
        v.mv = mv; v.n = mv ? nh : nn;
    }

    // every 16 frames (on a global grid, so the sound does not depend on the block size)
    void grid() {
        bool any = false;
        for (const V& v : v_) if (v.on) any = true;
        // a knob of the fixed part moved: worked out again at most every 256 frames (it takes about 0.2 ms with Drive)
        if (specWait_ > 0) specWait_--;
        if (dirty_ && specWait_ == 0) { computeStatic(); specWait_ = 16; }
        ssV_ = ss_.tick(); tpV_ = tp_.tick(); ktV_ = kt_.tick(); widV_ = wid_.tick(); susV_ = sus_.tick(); ogV_ = og_.tick();
        const double lc = cut_.tick(), lh = lc_.tick();
        if (!any) { std::memcpy(sa_, ta_, sizeof sa_); std::memcpy(sb_, tb_, sizeof sb_); sn_ = tn_; }   // nothing sounds: jump
        else {
            int top = 1; const int m = std::max(sn_, tn_);
            for (int h = 1; h <= m; h++) {
                double x = sa_[h] + (ta_[h] - sa_[h]) * kSpec_, y = sb_[h] + (tb_[h] - sb_[h]) * kSpec_;
                if (std::fabs(ta_[h] - x) < 1e-9) x = ta_[h];
                if (std::fabs(tb_[h] - y) < 1e-9) y = tb_[h];
                sa_[h] = x; sb_[h] = y; if (x != 0 || y != 0) top = h;
            }
            sn_ = top;
        }
        const bool wasWide = wide_;
        wide_ = widV_ > 1e-6;
        if (wide_ && !wasWide) { z_[2] = z_[0]; z_[3] = z_[1]; z_[6] = z_[4]; z_[7] = z_[5]; }
        const double dec = std::max(.01, p("dec"));
        du_ = 4.5 / (dec * sr_); dkC_ = std::exp(-du_); ec_ = 1 - std::exp(-1 / (.0004 * sr_));
        for (V& v : v_) if (v.on) voiceTargets(v, false);
        const double fc = std::exp(lc), fh = std::exp(lh);
        const bool lpWas = lpOn_;
        lpOn_ = fc < 19500 && fc < .449 * sr_; hpOn_ = fh > 10.5;
        // the low pass comes in at its top: it starts where the signal is (no step); the high pass starts at 0 (passes all)
        if (lpOn_ && !lpWas) { z_[0] = z_[2] = 0; z_[1] = inL_; z_[3] = wide_ ? inR_ : inL_; }
        if (lpOn_) { const double g = std::tan(dsp::kPi * fc / sr_); a1_ = 1 / (1 + g * (g + kSq2)); a2_ = g * a1_; a3_ = g * a2_; } else z_[0] = z_[1] = z_[2] = z_[3] = 0;
        if (hpOn_) { const double g = std::tan(dsp::kPi * fh / sr_); b1_ = 1 / (1 + g * (g + kSq2)); b2_ = g * b1_; b3_ = g * b2_; } else z_[4] = z_[5] = z_[6] = z_[7] = 0;
    }

    V v_[kVoices];
    V* cur_ = nullptr;
    bool hasLast_ = false, dirty_ = true, wide_ = false, lpOn_ = false, hpOn_ = false;
    double lastT_ = 0;
    int wv_ = 0, gm_ = 1, sn_ = 1, tn_ = 1, specWait_ = 0;
    unsigned long k_ = 0;
    double ta_[kNH + 1] = {0}, tb_[kNH + 1] = {0}, sa_[kNH + 1] = {0}, sb_[kNH + 1] = {0}, xa_[kNH + 1] = {0}, xb_[kNH + 1] = {0};
    double y_[kNT] = {0};
    double kSpec_ = 1, ssV_ = 0, tpV_ = 0, ktV_ = 0, widV_ = 0, susV_ = 1, ogV_ = 0, du_ = 0, dkC_ = 1, ec_ = 1;
    double inL_ = 0, inR_ = 0, z_[8] = {0}, a1_ = 0, a2_ = 0, a3_ = 0, b1_ = 0, b2_ = 0, b3_ = 0;
    dsp::Smoother ss_, tp_, kt_, wid_, cut_, lc_, sus_, og_;
};

REGISTER_AL_INSTRUMENT("sbass", SubBass);

}  // namespace inst
}  // namespace al
