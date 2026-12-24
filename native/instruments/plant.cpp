// Plant (preset "plant"), native (task NI): the app's layered hybrid synth. Written fresh in C++ on native/dsp after
// the app's plantPlay: per note two waves (w1, w2: sawtooth, square, triangle, sine) blended by Morph, each as up to 7
// unison oscillators spread by Width (cents) and panned by Stereo, an optional sine FM modulator (FM, FM ratio: the
// index starts at 4 x and settles on 1.2 x in 0.3 s), noise, into a resonant low pass per side (Tone, Reso; Bloom
// opens it by up to 5 octaves at the start and it settles on Tone in 0.03 s + 0.35 x Decay; an LFO, LFO rate and
// Motion, moves it), then the ADSR; a sine sub an octave down after the filter; the instrument's own Space room.
// 16 voices, a 17th note takes the oldest after a 3 ms fade.
//
// Every knob glides on the sounding voices (H20, 4 to 10 ms one-pole): Tone, Reso, Bloom (its depth), Voices (each
// unison oscillator fades in or out and the spread re-forms), Width, Stereo, Morph, FM, FM ratio, Sub, Noise,
// Sustain, LFO rate, Motion, Space and Level. Attack, Decay and Release reach the next note (as in the app).
// Pitch bend and the mod wheel as the other built-in instruments (instrument.h); velocity scales the level.
#include <cmath>
#include "../dsp/al_dsp.h"
#include "instrument.h"
#include "space.h"

namespace al {
namespace inst {

namespace {
dsp::Osc::Wave plWave(const std::string& v) {
    return v == "sine" ? dsp::Osc::Sine : v == "square" ? dsp::Osc::Square : v == "triangle" ? dsp::Osc::Triangle : dsp::Osc::Saw;
}
}  // namespace

class Plant : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"cut", "Tone", "Hz", 60, 18000, 2400}, {"res", "Reso", "", .1, 15, 1.2}, {"fenv", "Bloom", "%", 0, 100, 40},
            {"uni", "Voices", "", 1, 7, 5}, {"det", "Width", "ct", 0, 60, 18}, {"width", "Stereo", "%", 0, 100, 70},
            {"morph", "Morph", "x%", 0, 1, .3}, {"fm", "FM", "%", 0, 100, 0}, {"ratio", "FM ratio", "x", .5, 8, 2, false},   // acts only with FM up (checked with FM 50 in the glide list)
            {"sub", "Sub", "%", 0, 100, 20}, {"noise", "Noise", "%", 0, 100, 0}, {"a", "Attack", "s", .001, 4, .02},
            {"d", "Decay", "s", .01, 4, .4}, {"s", "Sustain", "x%", 0, 1, .7}, {"r", "Release", "s", .01, 6, .5},
            {"lfo", "LFO rate", "Hz", .05, 12, .3}, {"lamt", "Motion", "%", 0, 100, 15}, {"space", "Space", "%", 0, 100, 35},
            {"gain", "Level", "x%", 0, 1, .5}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "w1") w1_ = plWave(v);
        else if (key == "w2") w2_ = plWave(v);
        else return;
        same_ = w1_ == w2_;
        sameS_.set(same_ ? 1 : 0);
    }
    int latency() const override { return 0; }

protected:
    void reset() override {
        for (V& v : v_) v.on = false;
        room_.prepare(sr_);
        for (dsp::Smoother* s : {&cut_, &res_, &fenv_, &uni_, &det_, &wid_, &mor_, &fm_, &rat_, &sub_, &noi_, &sus_, &lfo_, &lamt_, &spc_, &gain_, &sameS_})
            s->setTime(6, sr_);
        settle();
        age_ = 0; k_ = 0; seed_ = 1;
    }
    void settle() override {
        cut_.snap(p("cut")); res_.snap(p("res")); fenv_.snap(p("fenv")); uni_.snap(p("uni")); det_.snap(p("det"));
        wid_.snap(p("width")); mor_.snap(p("morph")); fm_.snap(p("fm")); rat_.snap(p("ratio")); sub_.snap(p("sub"));
        noi_.snap(p("noise")); sus_.snap(p("s")); lfo_.snap(p("lfo")); lamt_.snap(p("lamt")); spc_.snap(p("space"));
        gain_.snap(p("gain")); sameS_.snap(same_ ? 1 : 0);
    }
    void changed(const std::string& key) override {
        const double x = p(key);
        if (key == "cut") cut_.set(x); else if (key == "res") res_.set(x); else if (key == "fenv") fenv_.set(x);
        else if (key == "uni") uni_.set(x); else if (key == "det") det_.set(x); else if (key == "width") wid_.set(x);
        else if (key == "morph") mor_.set(x); else if (key == "fm") fm_.set(x); else if (key == "ratio") rat_.set(x);
        else if (key == "sub") sub_.set(x); else if (key == "noise") noi_.set(x); else if (key == "s") sus_.set(x);
        else if (key == "lfo") lfo_.set(x); else if (key == "lamt") lamt_.set(x); else if (key == "space") spc_.set(x);
        else if (key == "gain") gain_.set(x);
    }
    void onNoteOn(int pitch, double vel) override {
        V* slot = nullptr; int live = 0;
        for (V& v : v_) if (v.on && !v.fade) live++;
        for (V& v : v_) if (!v.on) { slot = &v; break; }
        if (live >= kPoly || !slot) {
            V* old = nullptr;
            for (V& v : v_) if (v.on && !v.fade && (!old || v.born < old->born)) old = &v;
            if (old) old->fade = old->fadeN = std::max(1, (int)(.003 * sr_));
            if (!slot) { slot = old; slot->on = false; }
        }
        V& v = *slot;
        v = V();
        v.on = true; v.pitch = pitch; v.born = ++age_; v.pk = vel; v.f0 = dsp::mtof(pitch);
        const double nu = uni_.v;
        for (int k = 0; k < kUni; k++) {
            v.w[k] = k < std::lround(nu) ? 1 : 0;
            // spread phases (the app starts each oscillator at 0 with a random cent; here a fixed golden-ratio spread)
            v.oa[k].reset(std::fmod(.137 + k * .618034, 1.0)); v.ob[k].reset(std::fmod(.411 + k * .381966, 1.0));
            v.jit[k] = jitter();
        }
        v.sub.reset(0); v.mod.reset(0);
        v.nA = std::max(1L, (long)std::lround(p("a") * sr_));
        v.cD = dsp::tauCoef(p("d") / 3 + .001, sr_);
        v.cR = dsp::tauCoef(p("r") / 3 + .001, sr_);
        v.relEnd = std::max(1L, (long)std::lround(p("r") * 1.8 * sr_));
        v.fe = 1; v.cF = dsp::tauCoef(.03 + p("d") * .35, sr_);
        v.fmE = 1; v.cFm = dsp::tauCoef(.3, sr_);
        v.noise.seed(0x51ED + 977u * (uint32_t)age_);
        v.lfoPh = 0;
    }
    void onNoteOff(int pitch) override {
        for (V& v : v_) if (v.on && v.pitch == pitch && !v.rel) v.rel = true;
    }
    void onAllOff() override { for (V& v : v_) if (v.on && !v.fade) v.fade = v.fadeN = std::max(1, (int)(.005 * sr_)); }

    void renderSpan(float* L, float* R, int n) override {
        // the room takes its sound a piece at a time (space.h)
        for (int m; n > 0; L += m, R += m, n -= m) { m = std::min(n, (int)SpaceRoom::kChunk); renderPiece(L, R, m); }
    }
    void renderPiece(float* L, float* R, int n) {
        double send[SpaceRoom::kChunk], ret[SpaceRoom::kChunk];
        for (int i = 0; i < n; i++) {
            const double cut = cut_.tick(), res = res_.tick(), fenv = fenv_.tick(), nu = uni_.tick(), det = det_.tick();
            const double wid = wid_.tick(), mor = mor_.tick(), fm = fm_.tick(), rat = rat_.tick(), sub = sub_.tick();
            const double noi = noi_.tick(), sus = sus_.tick(), lfr = lfo_.tick(), lamt = lamt_.tick(), spc = spc_.tick();
            const double g = gain_.tick(), same = sameS_.tick();
            const bool coef = (k_++ & 15) == 0;
            const double pm = pitchMod(sr_);
            // the two waves' levels: Morph between them, or one wave when both are the same
            const double la = same + (1 - same) * (1 - mor), lb = (1 - same) * mor;
            const double bloom = std::exp2(fenv / 100 * 5) - 1;
            const double q = std::pow(10.0, res / 20.0) * .7071;
            const double nTarget = std::max(1.0, std::min((double)kUni, nu));
            const int nHi = std::min(kUni, (int)std::ceil(nTarget - 1e-9));
            double outL = 0, outR = 0;
            bool any = false;
            for (V& v : v_) {
                if (!v.on) continue;
                any = true;
                // unison weights glide to the Voices knob; the spread uses the gliding count
                double wsum = 0;
                for (int k = 0; k < kUni; k++) { const double t = k < nHi ? 1.0 : 0.0; v.w[k] = t + (v.w[k] - t) * kW; if (v.w[k] < 1e-5 && t == 0) v.w[k] = 0; wsum += v.w[k]; }
                const double nrm = .7 / std::sqrt(std::max(1.0, wsum));
                v.lfoPh += lfr / sr_; if (v.lfoPh >= 1) v.lfoPh -= 1;
                if (coef || v.n == 0) {
                    // Bloom: from Tone x 2^(Bloom x 5) (at most 18 kHz) back down to Tone
                    double fc = cut + std::max(0.0, std::min(18000.0, cut * (1 + bloom)) - cut) * v.fe;
                    fc += cut * lamt / 100 * .9 * std::sin(dsp::kTau * v.lfoPh);
                    fc = dsp::clampd(fc, 20, 20000);
                    v.fl.set(fc, q, sr_); v.fr.set(fc, q, sr_);
                }
                v.fe *= v.cF;   // the Bloom envelope: 1 at the start, falls toward 0
                v.fmE = v.fmE * v.cFm;
                // FM: a sine at f x ratio, index from 4 x f to 1.2 x f (in Hz of the carrier's swing)
                const double f = v.f0 * pm;
                double fmHz = 0;
                if (fm > 1e-4) {
                    v.mod.setFreq(f * rat, sr_);
                    const double idx = f * fm / 100 * (1.2 + 2.8 * v.fmE);
                    fmHz = idx * v.mod.tick(dsp::Osc::Sine);
                }
                double sl = 0, sr2 = 0;
                const double nuG = std::max(1.0, wsum);
                for (int k = 0; k < kUni; k++) {
                    if (v.w[k] <= 0) continue;
                    const double sp = nuG <= 1.0001 ? 0 : dsp::clampd(k / (nuG - 1) * 2 - 1, -1, 1);
                    const double fk = std::max(1.0, f * std::exp2((sp * det + v.jit[k]) / 1200.0) + fmHz);
                    double x = 0;
                    if (la > 1e-4) { v.oa[k].setFreq(fk, sr_); x += la * v.oa[k].tick(w1_); }
                    if (lb > 1e-4) { v.ob[k].setFreq(fk, sr_); x += lb * v.ob[k].tick(w2_); }
                    x *= v.w[k] * nrm;
                    double gl, gr; dsp::panGains(sp * .85 * wid / 100, gl, gr);
                    sl += x * gl * 1.4142; sr2 += x * gr * 1.4142;
                }
                if (noi > 1e-4) { const double nz = v.noise.next() * noi / 100 * .35; sl += nz; sr2 += nz; }
                v.fl.tick(sl); v.fr.tick(sr2);
                double yl = v.fl.lp, yr = v.fr.lp;
                if (sub > 1e-4) { v.sub.setFreq(f * .5, sr_); const double s = v.sub.tick(dsp::Osc::Sine) * sub / 100 * .8; yl += s; yr += s; }
                // amp: a straight attack, then toward Sustain; the release from wherever it is
                if (!v.rel && v.n < v.nA) v.e += v.pk / v.nA;
                else if (!v.rel) v.e = v.pk * sus + (v.e - v.pk * sus) * v.cD;
                else v.e *= v.cR;
                double a = v.e;
                if (v.fade) { a *= (double)v.fade / v.fadeN; if (--v.fade == 0) v.on = false; }
                // the end: at -80 dB, or (as the app) 1.8 x Release after the key (about -47 dB): a 20 ms fade to zero
                if (v.rel && (v.e < 1e-4 * std::max(.05, v.pk) || ++v.relN > v.relEnd)) {
                    if (v.tail == 0) v.tail = v.tailN = std::max(1, (int)(.02 * sr_));
                    a *= (double)v.tail / v.tailN;
                    if (--v.tail == 0) v.on = false;
                }
                v.n++;
                outL += yl * a; outR += yr * a;
            }
            outL *= g; outR *= g;
            if (!any) k_ = 0;      // no voice: the filters' clock stands at its start, so a silent instrument may sleep (restsExact)
            send[i] = .4 * (outL + outR); ret[i] = spc / 100;      // the two sides summed, at 0.8
            L[i] = (float)outL; R[i] = (float)outR;
        }
        room_.process(send, ret, L, R, n);
    }

private:
    static constexpr int kPoly = 16, kUni = 7;
    static constexpr double kW = .9965;   // a unison oscillator fades in or out in about 6 ms at 48 kHz
    struct V {
        bool on = false, rel = false; int pitch = 0, fade = 0, fadeN = 0, tail = 0, tailN = 1; long n = 0, nA = 1, relN = 0, relEnd = 0; unsigned long born = 0;
        double pk = 0, e = 0, f0 = 440, cD = 0, cR = 0, fe = 1, cF = 0, fmE = 1, cFm = 0, lfoPh = 0;
        double w[kUni] = {0}, jit[kUni] = {0};
        dsp::Osc oa[kUni], ob[kUni], sub, mod; dsp::Svf fl, fr; dsp::Noise noise;
    };
    // a small fixed detune per unison oscillator (+-1 cent), the same every render
    double jitter() { seed_ = seed_ * 1664525u + 1013904223u; return ((seed_ >> 8) & 0xFFFF) / 65535.0 * 2 - 1; }
    V v_[kPoly + 4];
    dsp::Osc::Wave w1_ = dsp::Osc::Saw, w2_ = dsp::Osc::Triangle; bool same_ = false;
    dsp::Smoother cut_, res_, fenv_, uni_, det_, wid_, mor_, fm_, rat_, sub_, noi_, sus_, lfo_, lamt_, spc_, gain_, sameS_;
    SpaceRoom room_;
    unsigned long age_ = 0; unsigned k_ = 0; uint32_t seed_ = 1;
};

REGISTER_AL_INSTRUMENT("plant", Plant);

}  // namespace inst
}  // namespace al
