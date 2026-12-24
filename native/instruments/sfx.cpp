// FX (preset "sfx"), native (task NI): the app's curve-driven effects synth (risers, downlifters, sweeps, lasers,
// impacts, percussion). Written fresh in C++ on native/dsp after the app's sfxPlay and its table SFK2: each kind has a
// source (noise, saw, square, sine, triangle or a two-sine FM pair), a pitch or filter curve and an amp curve (each a
// quadratic Bezier [y0, [xm, ym], y1], the user's own in pc and ac), a range (lo to hi, in Hz or times the note), a
// filter, and a layer (noise burst, falling sub, click, a saw an octave span above). Note kinds last the note
// (at least 0.15 s), the others their own length; Length scales both. "multi": each note of the octave its own kind.
// Tone opens the range and the filters, Wobble adds a tremolo (3 to 29 Hz), Space the instrument's own room.
// Tone, Length (the curves run on at the new speed), Wobble, Space and Level glide on sounding hits (H20).
// A note kind played live (no length known) runs 2 s x Length and fades out in 40 ms when the key is let go.
#include <cmath>
#include <cstring>
#include "../dsp/al_dsp.h"
#include "instrument.h"
#include "space.h"

namespace al {
namespace inst {

namespace {
enum Src { sNoise, sSaw, sSquare, sSine, sTri, sFm };
enum Flt { fNone, fLp, fBp, fHp };
enum Lay { lNone, lNoise, lSub, lClick, lSaw };
struct Curve { double y0, xm, ym, y1; };
struct Kind {
    const char* key; Src src; Flt filt; double q, lo, hi; bool rel; Curve pc, ac; bool note; double len;
    Lay layer; bool uni, wob; double ratio, idx, fq0, fq1, dual;
};
// the app's SFK2 (len 0: a note kind)
const Kind kKinds[] = {
    {"riser", sNoise, fBp, 1.4, 250, 12000, false, {0, .7, .2, 1}, {0, .75, .25, 1}, true, 0, lSaw, false, false, 0, 0, 0, 0, 0},
    {"uplift", sSaw, fLp, 6, .5, 4, true, {0, .6, .15, 1}, {.05, .7, .3, 1}, true, 0, lNone, true, false, 0, 0, 0, 0, 0},
    {"tension", sNoise, fHp, .9, 4000, 200, false, {0, .5, .5, 1}, {0, .9, .1, 1}, true, 0, lNone, false, true, 0, 0, 0, 0, 0},
    {"whoosh", sNoise, fBp, 3, 300, 6000, false, {0, .5, 1.1, 0}, {0, .5, 1.15, 0}, false, 1.2, lNone, false, false, 0, 0, 0, 0, 0},
    {"downer", sNoise, fBp, 1.2, 250, 12000, false, {1, .25, .3, 0}, {1, .3, .25, 0}, true, 0, lNone, false, false, 0, 0, 0, 0, 0},
    {"dive", sSaw, fLp, 5, .25, 4, true, {1, .3, .2, 0}, {1, .6, .8, 0}, true, 0, lNone, true, false, 0, 0, 0, 0, 0},
    {"revcrash", sNoise, fHp, .7, 9000, 2500, false, {0, .5, .5, 1}, {0, .92, .05, 1}, true, 0, lNone, false, false, 0, 0, 0, 0, 0},
    {"sweep", sNoise, fBp, 9, 200, 12000, false, {0, .5, .5, 1}, {.7, .5, .8, .7}, true, 0, lNone, false, false, 0, 0, 0, 0, 0},
    {"vowel", sSaw, fBp, 7, 1, 1, true, {0, .5, 1.2, 0}, {.8, .5, .9, .8}, true, 0, lNone, false, false, 0, 0, 300, 3200, 0},
    {"wind", sNoise, fBp, 6, 300, 2500, false, {.3, .5, .9, .2}, {0, .5, .9, 0}, false, 3, lNone, false, true, 0, 0, 0, 0, 0},
    {"zap", sSaw, fLp, 4, .5, 8, true, {1, .12, .15, 0}, {1, .4, .2, 0}, false, .4, lNone, false, false, 0, 0, 0, 0, 0},
    {"pew", sSquare, fNone, 0, 1, 12, true, {1, .2, .1, 0}, {1, .6, .6, 0}, false, .25, lNone, false, false, 0, 0, 0, 0, 0},
    {"laser", sFm, fNone, 0, 1, 10, true, {1, .35, .35, 0}, {1, .6, .7, 0}, false, .7, lNone, false, true, 1.5, 5, 0, 0, 0},
    {"blaster", sFm, fNone, 0, .5, 16, true, {1, .06, .1, 0}, {1, .25, .15, 0}, false, .5, lNoise, false, false, 3.01, 9, 0, 0, 0},
    {"bubble", sSine, fNone, 0, 1, 6, true, {0, .4, 1.1, .2}, {1, .5, .7, 0}, false, .18, lNone, false, false, 0, 0, 0, 0, 0},
    {"impact", sSine, fNone, 0, 42, 170, false, {1, .08, .1, 0}, {1, .12, .25, 0}, false, 1.4, lNoise, false, false, 0, 0, 0, 0, 0},
    {"boom", sSine, fNone, 0, 30, 90, false, {1, .15, .12, 0}, {1, .3, .45, 0}, false, 2.4, lNone, false, false, 0, 0, 0, 0, 0},
    {"slam", sNoise, fLp, 1.5, 120, 9000, false, {1, .05, .08, 0}, {1, .08, .2, 0}, false, 1.6, lSub, false, false, 0, 0, 0, 0, 0},
    {"thud", sTri, fNone, 0, 45, 120, false, {1, .1, .1, 0}, {1, .2, .25, 0}, false, .6, lClick, false, false, 0, 0, 0, 0, 0},
    {"tom", sSine, fNone, 0, .5, 2, true, {1, .15, .2, 0}, {1, .3, .25, 0}, false, .55, lClick, false, false, 0, 0, 0, 0, 0},
    {"snap", sNoise, fBp, 1.6, 1200, 3500, false, {1, .2, .4, .3}, {1, .08, .08, 0}, false, .22, lNone, false, false, 0, 0, 0, 0, 0},
    {"shaker", sNoise, fHp, .8, 5000, 7000, false, {.5, .5, .5, .5}, {0, .25, 1.2, 0}, false, .14, lNone, false, false, 0, 0, 0, 0, 0},
    {"rim", sTri, fNone, 0, 1.6, 2.2, true, {1, .1, .1, 0}, {1, .05, .08, 0}, false, .07, lClick, false, false, 0, 0, 0, 0, 0},
    {"metal", sFm, fNone, 0, 2, 2.1, true, {1, .5, .5, 0}, {1, .15, .25, 0}, false, .8, lNone, false, false, 1.414, 6, 0, 0, 0},
    {"cowbell", sSquare, fBp, 3, 2, 2, true, {.5, .5, .5, .5}, {1, .15, .3, 0}, false, .4, lNone, false, false, 0, 0, 800, 800, 1.48}};
constexpr int kNumKinds = sizeof(kKinds) / sizeof(kKinds[0]);
int kindIndex(const std::string& k) {
    for (int i = 0; i < kNumKinds; i++) if (k == kKinds[i].key) return i;
    return 0;
}
const char* kMulti[12] = {"riser", "uplift", "downer", "dive", "impact", "zap", "laser", "revcrash", "pew", "sweep", "snap", "boom"};

// the app's sfCurve: the Bezier sampled at 201 points, read at x = u by straight lines between them (kept in a table)
struct CurveTab {
    static constexpr int N = 256;
    float y[N + 1];
    void make(const Curve& c) {
        double px[201], py[201];
        for (int i = 0; i <= 200; i++) {
            const double t = i / 200.0;
            px[i] = 2 * (1 - t) * t * c.xm + t * t;
            py[i] = (1 - t) * (1 - t) * c.y0 + 2 * (1 - t) * t * c.ym + t * t * c.y1;
        }
        int j = 0;
        for (int i = 0; i <= N; i++) {
            const double u = (double)i / N;
            while (j < 199 && px[j + 1] < u) j++;
            const double f = px[j + 1] > px[j] ? dsp::clampd((u - px[j]) / (px[j + 1] - px[j]), 0, 1) : 0;
            y[i] = (float)dsp::clampd(py[j] + (py[j + 1] - py[j]) * f, -.1, 1.3);
        }
    }
    double at(double u) const {
        const double x = dsp::clampd(u, 0, 1) * N; const int i = std::min(N - 1, (int)x); const double f = x - i;
        return y[i] + (y[i + 1] - y[i]) * f;
    }
};
}  // namespace

class Sfx : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"tone", "Tone", "%", 0, 100, 60}, {"len", "Length", "x", .25, 4, 1}, {"wob", "Wobble", "%", 0, 100, 0},
            {"space", "Space", "%", 0, 100, 40}, {"gain", "Level", "x%", 0, 1, .5}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "kind") { multi_ = v == "multi"; kind_ = multi_ ? 0 : kindIndex(v); }
    }
    void setJson(const JValue& o) override {
        hasPc_ = hasAc_ = false;
        Instrument::setJson(o);
        auto rd = [](const JValue& c, Curve& out) {   // [y0, [xm, ym], y1]
            if (c.t != JValue::Array || c.a.size() < 3 || c.a[1].t != JValue::Array || c.a[1].a.size() < 2) return false;
            const double v[4] = {c.a[0].num(NAN), c.a[1].a[0].num(NAN), c.a[1].a[1].num(NAN), c.a[2].num(NAN)};
            for (double x : v) if (!std::isfinite(x)) return false;
            out = {v[0], dsp::clampd(v[1], 0, 1), v[2], v[3]};
            return true;
        };
        hasPc_ = rd(o["pc"], pc_); hasAc_ = rd(o["ac"], ac_);
    }

protected:
    void reset() override {
        for (V& v : v_) v.on = false;
        room_.prepare(sr_);
        for (dsp::Smoother* s : {&tone_, &len_, &wob_, &spc_, &gain_}) s->setTime(6, sr_);
        settle();
        age_ = 0; k_ = 0;
    }
    void settle() override { tone_.snap(p("tone")); len_.snap(p("len")); wob_.snap(p("wob")); spc_.snap(p("space")); gain_.snap(p("gain")); }
    void changed(const std::string& key) override {
        if (key == "tone") tone_.set(p(key)); else if (key == "len") len_.set(p(key)); else if (key == "wob") wob_.set(p(key));
        else if (key == "space") spc_.set(p(key)); else if (key == "gain") gain_.set(p(key));
    }
    void onNoteOn(int pitch, double vel) override { onNoteOnLen(pitch, vel, -1); }
    void onNoteOnLen(int pitch, double vel, long lenFrames) override {
        V* slot = nullptr;
        for (V& v : v_) if (!v.on) { slot = &v; break; }
        if (!slot) {   // all eight busy: the oldest is taken
            V* old = &v_[0];
            for (V& v : v_) if (v.born < old->born) old = &v;
            slot = old;
        }
        V& v = *slot;
        const int ki = multi_ ? kindIndex(kMulti[((pitch % 12) + 12) % 12]) : kind_;
        const Kind& K = kKinds[ki];
        v.on = true; v.k = &K; v.pitch = pitch; v.born = ++age_; v.pk = vel; v.fn = dsp::mtof(pitch);
        v.pc.make(!multi_ && hasPc_ ? pc_ : K.pc); v.ac.make(!multi_ && hasAc_ ? ac_ : K.ac);
        v.u = 0; v.n = 0; v.rel = false; v.relN = 0; v.fade = 0;
        v.known = lenFrames > 0;
        v.base = K.note ? (v.known ? std::max(.15, lenFrames / sr_) : 2.0) : K.len;   // seconds, before Length
        for (auto& o : v.o) o.reset(0);
        v.o[1].reset(.31); v.o[2].reset(.67);
        v.car.reset(0); v.mod.reset(0); v.lsub.reset(0); v.lsaw.reset(0);
        v.flt.reset(); v.lp.reset(); v.lf.reset();
        v.noise.seed(0xF00D + 7919u * (uint32_t)age_); v.lnz.seed(0xBEEF + 104729u * (uint32_t)age_);
        v.wobPh = 0; v.layE = 1;
        v.subF = 70;
        // layer decays (per sample): noise to 0.0005 over min(L, 1.2) s, sub over L, click over 25 ms
        const double L = v.base * len_.v;
        v.layC = K.layer == lNoise ? std::pow(.0005 / .7, 1.0 / (std::min(L, 1.2) * sr_)) : K.layer == lSub ? std::pow(.0005, 1.0 / (L * sr_))
               : K.layer == lClick ? std::pow(.0005 / .6, 1.0 / (.025 * sr_)) : 1;
        v.subC = std::pow(30.0 / 70.0, 1.0 / std::max(1.0, L * .6 * sr_));
    }
    void onNoteOff(int pitch) override {
        for (V& v : v_) if (v.on && v.pitch == pitch && !v.rel && v.k->note && !v.known) { v.rel = true; v.relN = std::max(1, (int)(.04 * sr_)); v.relLeft = v.relN; }
    }
    void onAllOff() override { for (V& v : v_) if (v.on && !v.fade) v.fade = v.fadeN = std::max(1, (int)(.005 * sr_)); }

    void renderSpan(float* L, float* R, int n) override {
        // the room takes its sound a piece at a time (space.h)
        for (int m; n > 0; L += m, R += m, n -= m) { m = std::min(n, (int)SpaceRoom::kChunk); renderPiece(L, R, m); }
    }
    void renderPiece(float* L, float* R, int n) {
        double send[SpaceRoom::kChunk], ret[SpaceRoom::kChunk];
        for (int i = 0; i < n; i++) {
            const double tn = tone_.tick() / 100, ln = len_.tick(), wob = wob_.tick() / 100, spc = spc_.tick(), g = gain_.tick();
            const bool coef = (k_++ & 15) == 0;
            const double pm = pitchMod(sr_);
            double out = 0;
            bool any = false;
            for (V& v : v_) {
                if (!v.on) continue;
                any = true;
                const Kind& K = *v.k;
                const double Lsec = std::max(.01, v.base * ln);
                const double u = v.u;
                const double pcv = v.pc.at(u), acv = v.ac.at(u);
                // the range: in Hz, or times the note; Tone opens a noise kind's top (0.5 x to 1.5 x)
                const double f = v.fn * pm;
                const double lo = K.rel ? K.lo * f : K.lo;
                const double hi = (K.rel ? K.hi * f : K.hi) * (K.rel || K.src != sNoise ? 1 : (.5 + tn));
                const double fr = dsp::clampd(lo * std::pow(hi / lo, pcv), 10, 20000);
                // the amp curve, the last 1/128 of it down to zero (the app's last curve point is 0), a 1 ms start
                double amp = std::max(0.0, acv) * v.pk;
                if (u > 127.0 / 128) amp *= std::max(0.0, (1 - u) * 128);
                if (v.n < (long)(.001 * sr_)) amp *= (double)v.n / (.001 * sr_);
                // source
                double x = 0;
                switch (K.src) {
                    case sNoise: x = v.noise.next(); break;
                    case sFm: {
                        v.mod.setFreq(fr * K.ratio, sr_);
                        const double mi = fr * K.ratio * K.idx * (.3 + .7 * tn) * std::max(.15, acv);
                        v.car.setFreq(std::max(1.0, fr + mi * v.mod.tick(dsp::Osc::Sine)), sr_);
                        x = v.car.tick(dsp::Osc::Sine);
                        break;
                    }
                    default: {
                        const dsp::Osc::Wave w = K.src == sSaw ? dsp::Osc::Saw : K.src == sSquare ? dsp::Osc::Square : K.src == sSine ? dsp::Osc::Sine : dsp::Osc::Triangle;
                        if (K.uni) {
                            static const double dc[3] = {-14, 0, 14};
                            for (int k = 0; k < 3; k++) { v.o[k].setFreq(fr * std::exp2(dc[k] / 1200), sr_); x += .4 * v.o[k].tick(w); }
                        } else { v.o[0].setFreq(fr, sr_); x = v.o[0].tick(w); }
                        if (K.dual > 0) { v.o[3].setFreq(fr * K.dual, sr_); x += .7 * v.o[3].tick(w); }
                    }
                }
                // filter
                if (K.filt != fNone) {
                    if (coef || v.n == 0) {
                        const double ff = K.fq0 > 0 ? K.fq0 * std::pow(K.fq1 / K.fq0, pcv) * (.6 + tn * .8) : K.src == sNoise ? fr : 1200 + tn * 9000;
                        const double q = K.filt == fLp ? std::pow(10.0, K.q / 20) * .7071 : K.q;
                        v.flt.set(ff, q, sr_);
                    }
                    x = v.flt.tickMode(x, K.filt == fLp ? dsp::Svf::LP : K.filt == fBp ? dsp::Svf::BP : dsp::Svf::HP);
                } else if (K.src != sNoise && K.src != sSine) {
                    if (coef || v.n == 0) v.lp.set(1500 + tn * 14000, .7071, sr_);
                    x = v.lp.tickMode(x, dsp::Svf::LP);
                }
                // Wobble: a tremolo, 3 to 29 Hz; the kinds that wobble by themselves at least a quarter deep
                const double dep = .45 * std::max(wob, K.wob ? .25 : 0.0);
                if (dep > 1e-5) { v.wobPh += (3 + wob * 26) / sr_; if (v.wobPh >= 1) v.wobPh -= 1; x *= (1 - dep) + dep * std::sin(dsp::kTau * v.wobPh); }
                double y = x * amp;
                // the layer, past the amp curve
                if (K.layer != lNone) {
                    double ly = 0;
                    switch (K.layer) {
                        case lNoise: if (coef || v.n == 0) v.lf.set(2500 + tn * 7000, .7071, sr_); ly = v.lf.tickMode(v.lnz.next(), dsp::Svf::LP) * .7 * v.pk * v.layE; v.layE *= v.layC; break;
                        case lSub: v.lsub.setFreq(v.subF, sr_); ly = v.lsub.tick(dsp::Osc::Sine) * v.pk * v.layE; v.layE *= v.layC; if (v.subF > 30) v.subF *= v.subC; break;
                        case lClick: if (v.layE > 1e-4) { if (v.n == 0) v.lf.set(2500, .7071, sr_); ly = v.lf.tickMode(v.lnz.next(), dsp::Svf::HP) * .6 * v.pk * v.layE; v.layE *= v.layC; } break;
                        case lSaw: {
                            v.lsaw.setFreq(std::min(20000.0, v.fn * pm * std::pow(4.0, pcv)), sr_);
                            if (coef || v.n == 0) v.lf.set(2500 + tn * 4000, .7071, sr_);
                            ly = v.lf.tickMode(v.lsaw.tick(dsp::Osc::Saw), dsp::Svf::LP) * amp * .22;
                            break;
                        }
                        default: break;
                    }
                    if (u > 127.0 / 128) ly *= std::max(0.0, (1 - u) * 128);
                    y += ly;
                }
                if (v.rel) { y *= (double)v.relLeft / v.relN; if (--v.relLeft <= 0) v.on = false; }
                if (v.fade) { y *= (double)v.fade / v.fadeN; if (--v.fade == 0) v.on = false; }
                v.u += 1.0 / (Lsec * sr_);
                if (v.u >= 1) v.on = false;
                v.n++;
                out += y;
            }
            out *= g;
            if (!any) k_ = 0;      // no voice: the filters' clock stands at its start, so a silent instrument may sleep (restsExact)
            send[i] = .9 * out; ret[i] = spc / 100;
            L[i] = R[i] = (float)out;
        }
        room_.process(send, ret, L, R, n);
    }

private:
    struct V {
        bool on = false, rel = false, known = false; const Kind* k = kKinds; int pitch = 0, fade = 0, fadeN = 1, relN = 1, relLeft = 0;
        long n = 0; unsigned long born = 0;
        double pk = 0, fn = 440, u = 0, base = 1, wobPh = 0, layE = 1, layC = 1, subF = 70, subC = 1;
        CurveTab pc, ac;
        dsp::Osc o[4], car, mod, lsub, lsaw; dsp::Svf flt, lp, lf; dsp::Noise noise, lnz;
    };
    static constexpr int kVoices = 8;
    V v_[kVoices];
    int kind_ = 0; bool multi_ = false, hasPc_ = false, hasAc_ = false; Curve pc_{0, .5, .5, 1}, ac_{0, .5, .5, 1};
    dsp::Smoother tone_, len_, wob_, spc_, gain_;
    SpaceRoom room_;
    unsigned long age_ = 0; unsigned k_ = 0;
};

REGISTER_AL_INSTRUMENT("sfx", Sfx);

}  // namespace inst
}  // namespace al
