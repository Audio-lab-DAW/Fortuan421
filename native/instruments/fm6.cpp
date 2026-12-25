// FM6 (preset "fm6"), native (task NI run 12): the app's six-operator FM instrument (task SND-17b, worklet al-fm6).
// Written fresh in C++ on native/dsp from lane L's notes in docs/backlog-log.md ("NB needs: port al-fm6").
//
// Six sine operators per voice. Each has a Ratio (a multiple of the note), a Level and a Fine tuning; Pitch and Fine
// move all of them. The Algorithm (0..7, the app's FM6ALG) says which operators are heard (carriers) and which bend
// which (phase modulation, a source always has a higher number, so the operators are computed 6 down to 1).
//   carrier k:   Level_k x envelope x velocity x Gain / sqrt(number of carriers), placed across the stereo field by
//                Width (cos/sin of (pan + 1) x pi / 4, the carriers spread from left to right in their order)
//   modulator k: a depth of 3 x Level_k^2 cycles x (1 - EnvMod + EnvMod x envelope) x (1 - VelMod + VelMod x velocity)
//   Feedback:    operator 6 bends itself by Feedback x the mean of its last two outputs
// Envelope: a linear Attack, a linear Decay to Sustain, an exponential Release (exp(-5 t / Release)); a voice ends
// below 1e-4. 16 voices: a 17th note takes the oldest after a 4 ms fade.
//
// Four controls the web never had (25 Dec 2026). All stand at 0 where a song or preset lacks them, and then the sound is
// the old one to the bit:
//   Curve:      the Decay bends from a straight line to a real string's or bar's fall (exp(-5 u))
//   Mod fall:   the modulators fall by themselves, up to 127 times as fast as the Decay: a bright hit on a round tone
//   High fall:  every operator falls the faster the higher its Ratio, heard or not, as overtones do in wood and metal
//   Key > Mod:  above C3 the modulators bend less and less (up to halved per octave), so high notes stay round
//
// Better than the web (the user's N6): the whole instrument always runs at twice the rate (the app's Hi-Fi) and the
// sum of the voices goes through one halfband per side (al_oversample.h: 16 frames late, reported as latency()).
// Every knob glides on sounding voices (H20, about 5 ms): Gain, Output, the envelope's times and Sustain, Feedback,
// Env > Mod, Vel > Mod, Width, Pitch, Fine and every operator's Ratio, Level and Fine. The Algorithm crossfades over
// 10 ms (both arrangements share the operators' phases, so the change never clicks). Pitch bend and the mod wheel
// as the other built-in instruments; velocity scales the level and, with Vel > Mod, the brightness.
#include <cmath>
#include <cstring>
#include <string>
#include "../dsp/al_dsp.h"
#include "../dsp/al_oversample.h"
#include "instrument.h"

namespace al {
namespace inst {

namespace {
constexpr int kOps = 6, kAlgs = 8, kTab = 4096;
// the app's FM6ALG: c the carriers (heard, in pan order), m[k] the operators that bend operator k
struct Alg { int nc; int c[6]; int nm[6]; int m[6][5]; };
const Alg kAlg[kAlgs] = {
    {1, {0}, {1, 1, 1, 1, 1, 0}, {{1}, {2}, {3}, {4}, {5}, {}}},                       // Stack
    {3, {0, 2, 4}, {1, 0, 1, 0, 1, 0}, {{1}, {}, {3}, {}, {5}, {}}},                   // Pairs
    {2, {0, 3}, {1, 1, 0, 1, 1, 0}, {{1}, {2}, {}, {4}, {5}, {}}},                     // Two towers
    {5, {0, 1, 2, 3, 4}, {1, 1, 1, 1, 1, 0}, {{5}, {5}, {5}, {5}, {5}, {}}},           // Fan out
    {1, {0}, {5, 0, 0, 0, 0, 0}, {{1, 2, 3, 4, 5}, {}, {}, {}, {}, {}}},               // Fan in
    {6, {0, 1, 2, 3, 4, 5}, {0, 0, 0, 0, 0, 0}, {{}, {}, {}, {}, {}, {}}},             // Organ
    {2, {0, 1}, {1, 1, 1, 0, 1, 0}, {{2}, {4}, {3}, {}, {5}, {}}},                     // Bell
    {4, {0, 1, 3, 4}, {1, 1, 0, 1, 1, 0}, {{2}, {2}, {}, {5}, {5}, {}}}};              // Twin fans

struct SineTab {
    double t[kTab + 2];
    SineTab() { for (int i = 0; i <= kTab + 1; i++) t[i] = std::sin(dsp::kTau * i / kTab); }
    // phase in cycles, any value
    double at(double p) const {
        p -= std::floor(p);
        const double f = p * kTab; const int i = (int)f;
        return t[i] + (t[i + 1] - t[i]) * (f - i);
    }
};
const SineTab& sineTab() { static const SineTab s; return s; }
}  // namespace

class Fm6 : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        // main = false: knobs that act only when another one is up (a modulator's level, a second carrier); the
        // glide checks cover them with every operator raised
        static const std::vector<ParamInfo> P = [] {
            std::vector<ParamInfo> v = {
                {"gain", "Gain", "x%", 0, 1, .6}, {"att", "Attack", "s", .001, 5, .005}, {"dec", "Decay", "s", .005, 8, .8},
                {"sus", "Sustain", "x%", 0, 1, .6}, {"rel", "Release", "s", .01, 8, .3}, {"fb", "Feedback", "%", 0, 100, 0, false},
                {"ei", "Env > Mod", "%", 0, 100, 60, false}, {"vi", "Vel > Mod", "%", 0, 100, 40, false}, {"wd", "Width", "%", 0, 100, 40, false},
                {"cpit", "Pitch", "st", -24, 24, 0}, {"cfin", "Fine", "ct", -50, 50, 0}, {"alg", "Algorithm", "", 0, 7, 0},
                {"cv", "Curve", "%", 0, 100, 0}, {"mf", "Mod fall", "%", 0, 100, 0, false}, {"hf", "High fall", "%", 0, 100, 0, false},
                {"ks", "Key > Mod", "%", 0, 100, 0, false},
                {"og", "Output", "dB", -24, 24, 0, false}};
            for (int k = 1; k <= kOps; k++) {
                const std::string n = std::to_string(k);
                v.push_back({"r" + n, "Op " + n + " ratio", "x", .25, 16, 1, k == 1});
                v.push_back({"l" + n, "Op " + n + " level", "%", 0, 100, k == 1 ? 100.0 : 0.0, k <= 2});
                v.push_back({"t" + n, "Op " + n + " fine", "ct", -50, 50, 0, k == 1});
            }
            return v;
        }();
        return P;
    }
    int latency() const override { return kLat; }

protected:
    void reset() override {
        for (V& v : v_) v.on = false;
        for (dsp::Smoother* s : all()) s->setTime(5, sr_);
        for (int k = 0; k < kOps; k++) { r_[k].setTime(5, sr_); l_[k].setTime(5, sr_); t_[k].setTime(5, sr_); }
        settle();
        algCur_ = algPrev_ = alg(); xf_ = 1;
        xfStep_ = 1 / (.010 * sr_);
        killN_ = std::max(1, (int)(.004 * sr_));
        dnL_.reset(); dnR_.reset();
        age_ = 0; k_ = 0;
        pitchModReset();
    }
    void settle() override {
        for (const char* k : kKeys) sm(k)->snap(val(k));
        for (int k = 0; k < kOps; k++) { r_[k].snap(p("r" + std::to_string(k + 1))); l_[k].snap(p("l" + std::to_string(k + 1)) / 100); t_[k].snap(p("t" + std::to_string(k + 1))); }
        algCur_ = algPrev_ = alg(); xf_ = 1;
        grid();
    }
    void changed(const std::string& key) override {
        if (key == "alg") {
            const int a = alg();
            if (a != algCur_) { algPrev_ = algCur_; algCur_ = a; xf_ = 0; }
            return;
        }
        if (key.size() == 2 && key[1] >= '1' && key[1] <= '6') {
            const int k = key[1] - '1'; const double x = p(key);
            if (key[0] == 'r') { r_[k].set(x); return; }
            if (key[0] == 'l') { l_[k].set(x / 100); return; }
            if (key[0] == 't') { t_[k].set(x); return; }
        }
        if (dsp::Smoother* s = sm(key.c_str())) s->set(val(key.c_str()));
    }

    void onNoteOn(int pitch, double vel) override {
        V* slot = nullptr; int live = 0;
        for (V& v : v_) if (v.on && !v.kill) live++;
        for (V& v : v_) if (!v.on) { slot = &v; break; }
        if (live >= kPoly || !slot) {
            V* old = nullptr;
            for (V& v : v_) if (v.on && !v.kill && (!old || v.born < old->born)) old = &v;
            if (old) old->kill = killN_;
            if (!slot) {   // every slot busy: the one closest to its end
                for (V& v : v_) if (!slot || (v.kill && (!slot->kill || v.kill < slot->kill))) slot = &v;
            }
        }
        V& v = *slot;
        v = V();
        v.on = true; v.held = true; v.born = ++age_; v.pitch = pitch; v.vel = std::max(0.0, std::min(1.5, vel)); v.hz = dsp::mtof(pitch);
        for (int k = 0; k < kOps; k++) v.mf[k] = keyMod(v);
        v.falls = ks_.v > 0;
        voiceInc(v);
    }
    void onNoteOff(int pitch) override {
        V* o = nullptr;
        for (V& v : v_) if (v.on && v.held && v.pitch == pitch && (!o || v.born < o->born)) o = &v;
        if (o) { o->held = false; o->lv = o->en; }
    }
    void onAllOff() override { for (V& v : v_) if (v.on && !v.kill) v.kill = killN_; }

    void renderSpan(float* L, float* R, int n) override {
        const SineTab& S = sineTab();
        for (int i = 0; i < n; i++) {
            for (dsp::Smoother* s : all()) s->tick();
            for (int k = 0; k < kOps; k++) { r_[k].tick(); l_[k].tick(); t_[k].tick(); }
            const double pm = pitchMod(sr_);
            if ((k_++ % kGrid) == 0) { pm_ = pm; grid(); for (V& v : v_) if (v.on) { voiceInc(v); falls(v); } }
            if (xf_ < 1) { xf_ += xfStep_; if (xf_ >= 1) { xf_ = 1; algPrev_ = algCur_; } }
            const double G = gain_.v * std::pow(10.0, og_.v / 20) * .95, sus = sus_.v, att = att_.v, dec = dec_.v;
            const double cv = cv_.v / 100;
            const double fb = fb_.v / 100, ei = ei_.v / 100, vi = vi_.v / 100, dt = 1 / sr_;
            double lv[kOps];
            for (int k = 0; k < kOps; k++) lv[k] = l_[k].v;
            double a0 = 0, a1 = 0, b0 = 0, b1 = 0;   // left and right, the two inner samples
            for (V& v : v_) {
                if (!v.on) continue;
                // the envelope, once a frame
                double en;
                if (v.held) {
                    if (cv > 0 && v.t >= att && v.t < att + dec) {   // from the straight line towards an exponential fall
                        const double u = (v.t - att) / dec, x = (v.ex - kE5) / (1 - kE5);
                        en = sus + (1 - sus) * std::max(0.0, 1 - u + (x - 1 + u) * cv);
                    } else en = v.t < att ? v.t / att : v.t < att + dec ? 1 - (1 - sus) * (v.t - att) / dec : sus;
                    if (v.t >= att && v.ex > 1e-9) v.ex *= exc_;
                    v.t += dt;
                } else {
                    v.lv = dsp::flush(v.lv * rc_);
                    en = v.lv;
                    if (en < 1e-4) { v.on = false; continue; }
                }
                v.en = en;
                double kg = 1;
                if (v.kill) { kg = (double)v.kill / killN_; if (--v.kill == 0) { v.on = false; continue; } }
                const double e = en * kg, ie = (1 - ei + ei * e) * (1 - vi + vi * v.vel), out = e * v.vel * G;
                double md[kOps];
                for (int k = 0; k < kOps; k++) md[k] = 3 * lv[k] * lv[k] * ie;
                const double* lw = lv; double lf[kOps];
                if (v.falls) {
                    for (int k = 0; k < kOps; k++) {
                        md[k] *= v.mf[k]; lf[k] = lv[k] * v.cf[k];
                        v.mf[k] += v.ms[k]; v.cf[k] += v.cs[k];
                    }
                    lw = lf;
                }
                for (int h = 0; h < 2; h++) {
                    double l = 0, r = 0;
                    op(v, S, kAlg[algCur_], md, fb, lw, cwL_[0], cwR_[0], l, r, 1.0);
                    if (xf_ < 1) {   // the previous arrangement fades out on the same phases
                        double y5 = v.y[5];
                        double lp = 0, rp = 0;
                        op(v, S, kAlg[algPrev_], md, fb, lw, cwL_[1], cwR_[1], lp, rp, 0.0, y5);
                        const double w = xf_ * xf_ * (3 - 2 * xf_);
                        l = l * w + lp * (1 - w); r = r * w + rp * (1 - w);
                    }
                    // the phases and the feedback memory move on once per inner sample
                    for (int k = 0; k < kOps; k++) { double q = v.ph[k] + v.inc[k]; if (q >= 1) q -= 1; v.ph[k] = q; }
                    v.f2 = v.f1; v.f1 = v.y[5];
                    if (h) { a1 += l * out; b1 += r * out; } else { a0 += l * out; b0 += r * out; }
                }
            }
            L[i] = (float)dnL_.process(a0, a1);
            R[i] = (float)dnR_.process(b0, b1);
        }
    }

private:
    static constexpr int kPoly = 16, kGrid = 16, kLat = 16;
    static constexpr double kE5 = 0.006737946999085467;   // exp(-5): where the curved Decay meets Sustain
    static constexpr const char* kKeys[] = {"gain", "att", "dec", "sus", "rel", "fb", "ei", "vi", "wd", "cpit", "cfin", "cv", "mf", "hf", "ks", "og"};
    struct V {
        bool on = false, held = false; int pitch = 0, kill = 0; unsigned long born = 0;
        double vel = 1, hz = 440, t = 0, lv = 0, en = 0, f1 = 0, f2 = 0;
        double ph[kOps] = {0}, inc[kOps] = {0}, y[kOps] = {0};
        double ex = 1, age = 0;                      // the curved fall, seconds since the note began
        bool falls = false;                          // Mod fall, High fall or Key > Mod is up
        double cf[kOps] = {1, 1, 1, 1, 1, 1}, cs[kOps] = {0};   // what is left of each operator as a carrier, its step per frame
        double mf[kOps] = {1, 1, 1, 1, 1, 1}, ms[kOps] = {0};   // and as a modulator
    };

    // one inner sample of one arrangement: writes v.y (only for the arrangement heard now: keep = 1)
    void op(V& v, const SineTab& S, const Alg& A, const double* md, double fb, const double* lv, const double* cwL, const double* cwR,
            double& l, double& r, double keep, double y5 = 0) const {
        double y[kOps];
        for (int k = kOps - 1; k >= 0; k--) {
            double pmv = 0;
            for (int q = 0; q < A.nm[k]; q++) { const int s = A.m[k][q]; pmv += y[s] * md[s]; }
            if (k == 5) {
                if (keep == 0) { y[5] = y5; continue; }   // operator 6 is never bent by another: the same in both
                if (fb > 0) pmv += fb * (v.f1 + v.f2) * .5;
            }
            y[k] = S.at(v.ph[k] + pmv);
        }
        for (int k = 0; k < kOps; k++) { l += y[k] * lv[k] * cwL[k]; r += y[k] * lv[k] * cwR[k]; }
        if (keep != 0) std::memcpy(v.y, y, sizeof y);
    }
    // the operators' pitch factors, the carriers' stereo weights, the release rate: every 16 frames
    void grid() {
        const double oc = cpit_.v / 12 + cfin_.v / 1200;
        for (int k = 0; k < kOps; k++) opF_[k] = std::exp2(oc + t_[k].v / 1200) * r_[k].v;
        weights(kAlg[algCur_], cwL_[0], cwR_[0]);
        weights(kAlg[algPrev_], cwL_[1], cwR_[1]);
        rc_ = std::exp(-5 / (std::max(.01, rel_.v) * sr_));
        exc_ = std::exp(-5 / (std::max(.005, dec_.v) * sr_));
    }
    double keyMod(const V& v) const { return ks_.v <= 0 || v.pitch <= 60 ? 1 : std::exp2(-ks_.v / 100 * (v.pitch - 60) / 12); }
    // where each operator's own fall stands at the end of the next 16 frames; between, it moves in a straight line
    void falls(V& v) {
        const bool on = mf_.v > 0 || hf_.v > 0 || ks_.v > 0;
        v.age += kGrid / sr_;
        if (!on && !v.falls) return;
        const double dec = std::max(.005, dec_.v), t = std::max(0.0, v.age - att_.v), key = keyMod(v);
        const double mr = (std::exp2(mf_.v / 100 * 7) - 1) / dec, hr = hf_.v / 100 * 2 / dec;
        bool still = on;
        for (int k = 0; k < kOps; k++) {
            const double c = std::exp(-t * hr * std::max(0.0, r_[k].v - 1)), m = c * std::exp(-t * mr) * key;
            v.cs[k] = (c - v.cf[k]) / kGrid; v.ms[k] = (m - v.mf[k]) / kGrid;
            if (!on && (std::fabs(c - v.cf[k]) > 1e-9 || std::fabs(m - v.mf[k]) > 1e-9)) still = true;
        }
        v.falls = still;
    }
    void weights(const Alg& A, double* wl, double* wr) const {
        const double wd = wd_.v / 100, g = 1 / std::sqrt((double)A.nc);
        for (int k = 0; k < kOps; k++) wl[k] = wr[k] = 0;
        for (int i = 0; i < A.nc; i++) {
            const double pn = A.nc > 1 ? ((double)i / (A.nc - 1) * 2 - 1) * wd : 0, x = (pn + 1) * dsp::kPi / 4;
            wl[A.c[i]] = g * std::cos(x); wr[A.c[i]] = g * std::sin(x);   // equal power, as the app
        }
    }
    void voiceInc(V& v) {
        const double top = .45 * sr_, f0 = v.hz * (pm_ > 0 ? pm_ : 1);
        for (int k = 0; k < kOps; k++) { const double f = std::min(top, f0 * opF_[k]); v.inc[k] = f / (2 * sr_); }
    }
    int alg() const { return std::max(0, std::min(kAlgs - 1, (int)std::lround(p("alg")))); }
    double val(const char* k) const { return p(k); }
    dsp::Smoother* sm(const char* k) {
        static const char* const keys[] = {"gain", "att", "dec", "sus", "rel", "fb", "ei", "vi", "wd", "cpit", "cfin", "cv", "mf", "hf", "ks", "og"};
        dsp::Smoother* const s[] = {&gain_, &att_, &dec_, &sus_, &rel_, &fb_, &ei_, &vi_, &wd_, &cpit_, &cfin_, &cv_, &mf_, &hf_, &ks_, &og_};
        for (int i = 0; i < 16; i++) if (!std::strcmp(k, keys[i])) return s[i];
        return nullptr;
    }
    // the 16 smoothers in one fixed list (no allocation on the audio thread)
    struct All {
        dsp::Smoother* s[16];
        dsp::Smoother** begin() { return s; }
        dsp::Smoother** end() { return s + 16; }
    };
    All all() { return All{{&gain_, &att_, &dec_, &sus_, &rel_, &fb_, &ei_, &vi_, &wd_, &cpit_, &cfin_, &cv_, &mf_, &hf_, &ks_, &og_}}; }

    V v_[kPoly + 4];
    dsp::Smoother gain_, att_, dec_, sus_, rel_, fb_, ei_, vi_, wd_, cpit_, cfin_, cv_, mf_, hf_, ks_, og_, r_[kOps], l_[kOps], t_[kOps];
    double opF_[kOps] = {1, 1, 1, 1, 1, 1}, cwL_[2][kOps] = {{0}}, cwR_[2][kOps] = {{0}}, rc_ = 0, exc_ = 1, pm_ = 1, xf_ = 1, xfStep_ = 0;
    int algCur_ = 0, algPrev_ = 0, killN_ = 192;
    dsp::Down2x<16> dnL_, dnR_;
    unsigned long age_ = 0, k_ = 0;
};
constexpr const char* Fm6::kKeys[];

REGISTER_AL_INSTRUMENT("fm6", Fm6);

}  // namespace inst
}  // namespace al
