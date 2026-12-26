// Wavetable (preset "wtab"), native (task NI run 5): the app's scanning wavetable synth, written fresh in C++ on
// native/dsp after the app's voice engine (PWL's wavetable path, pvParams 'wtab', SND-10a):
//   the 12 built-in tables (Basic shapes, Analog PWM, Vowels, Filter sweep, Digital bells, Drawbar organ, Metal,
//   Growl, Glass, Strings, Hard sync, Digital edge), 8 frames each, made here once per process from the app's own
//   recipes (wtFrame: 255 harmonics, energy 1), each frame in 9 band-limited levels (255, 128, 64 ... 1 harmonics)
//   of 1024 points with the cubic read of SND-10a; the level is picked per note so nothing folds back;
//   Position, Scan rate and Scan depth (a sine LFO moves the position), Env scan and Env time (an envelope that
//   rises in 3 ms and falls with Env time moves it), Voices (1 to 5 unison oscillators), Detune, Stereo,
//   Sub (a sine an octave down, before the filter), Noise, the filter (Low-pass, High-pass, Band-pass: ftype;
//   Cutoff, Reso; Filter env opens it by up to 5 x at the start and it settles in 0.04 s + 0.3 x Decay),
//   Attack, Decay, Sustain, Release, Level and the track's output trim og (dB).
//   Your own tables (SND-10b, wt 'u<k>'): the project's S.wtu record reaches the instrument as "_wtu" (the page's
//   task NI block adds it to the instrument's object); without it the Basic table plays.
//
// Every continuous knob glides on the sounding voices (H20, about 6 ms): Position, Scan rate, Scan depth, Env scan
// (its depth), Voices (each unison oscillator fades in or out and the spread re-forms), Detune, Stereo, Cutoff,
// Reso, Filter env (its depth), Sub, Noise, Sustain, Level, og. Attack, Decay, Release and Env time reach the next
// note (as in the app). Pitch bend and the mod wheel as the other built-in instruments (instrument.h); velocity
// scales the level. 24 voices, a 25th note takes the oldest after a 3 ms fade.
//
// 25 Dec 2026, all off (0) by default, and then the sound is bit for bit as before:
//   Spread position / Spread cutoff: each unison voice reads the table at its own place and has a filter of its own, spread
//   evenly round the dials (100 %: the whole table, three octaves each way); Steps in key: the unison voices play notes of the
//   song's key (song_notes.h) that many notes apart, Direction around, above or below the one that is played.
#include <array>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <mutex>
#include "../dsp/al_dsp.h"
#include "../engine/core/song_notes.h"
#include "instrument.h"
#include "wt_tables.h"

namespace al {
namespace inst {

namespace {
using namespace wtt;   // task NB (6 Dec): the 12 tables, Table, buildTable, builtIn, cubic from wt_tables.h

// a user table (SND-10b): up to 16 frames of 255 harmonics as sine (a) and cosine (b) parts; 8 frames picked along
// it with the in-between frames blended (the app's wtuFrame)
std::shared_ptr<const Table> userTable(const JValue& R) {
    const JValue& ja = R["a"]; const JValue& jb = R["b"];
    if (ja.t != JValue::Array || ja.a.empty()) return nullptr;
    const int n = (int)ja.a.size();
    auto row = [&](const JValue& m, int f, int h) { if (m.t != JValue::Array || f >= (int)m.a.size()) return 0.0; const JValue& r = m.a[f]; return r.t == JValue::Array && h < (int)r.a.size() ? r.a[h].num(0) : 0.0; };
    std::vector<std::array<double, WTH>> A(WTF), B(WTF);
    for (int i = 0; i < WTF; i++) {
        const double p = i / double(WTF - 1) * (n - 1);
        const int i0 = std::min(n - 1, (int)std::floor(p)), i1 = std::min(n - 1, i0 + 1);
        const double t = p - i0;
        A[i][0] = B[i][0] = 0;
        for (int h = 1; h < WTH; h++) {
            const double a0 = row(ja, i0, h), a1 = row(ja, i1, h), b0 = row(jb, i0, h), b1 = row(jb, i1, h);
            A[i][h] = std::isfinite(a0 + a1) ? a0 + (a1 - a0) * t : 0;
            B[i][h] = std::isfinite(b0 + b1) ? b0 + (b1 - b0) * t : 0;
        }
    }
    return buildTable(A, &B);
}

}  // namespace

class Wavetable : public Instrument {
public:
    Wavetable() { tab_ = builtIn(0); }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"pos", "Position", "x%", 0, 1, .2}, {"lfoRate", "Scan rate", "Hz", .05, 20, .4, false},   // acts only with Scan depth up
            {"lamt", "Scan depth", "%", 0, 100, 0}, {"penv", "Env scan", "%", -100, 100, 0}, {"pd", "Env time", "s", .02, 4, .5, false},   // with Env scan
            {"uni", "Voices", "", 1, 5, 1}, {"det", "Detune", "ct", 0, 60, 12, false},   // with Voices above 1
            {"width", "Stereo", "%", 0, 100, 70, false},   // with Voices above 1
            {"cut", "Cutoff", "Hz", 60, 18000, 6000}, {"res", "Reso", "", .1, 15, 1}, {"fenv", "Filter env", "%", 0, 100, 0},
            {"sub", "Sub", "%", 0, 100, 0}, {"noise", "Noise", "%", 0, 100, 0}, {"a", "Attack", "s", .001, 4, .01},
            {"d", "Decay", "s", .01, 4, .3}, {"s", "Sustain", "x%", 0, 1, .7}, {"r", "Release", "s", .01, 6, .3},
            {"gain", "Level", "x%", 0, 1, .5}, {"og", "Output", "dB", -24, 12, 0, false},
            {"spos", "Spread position", "%", -100, 100, 0, false}, {"scut", "Spread cutoff", "%", -100, 100, 0, false},   // these four with Voices above 1
            {"ust", "Steps in key", "", 0, 7, 0, false}, {"usd", "Direction", "", 0, 2, 0, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "ftype") { ft_ = v == "highpass" ? dsp::Svf::HP : v == "bandpass" ? dsp::Svf::BP : dsp::Svf::LP; return; }
        if (key == "usd") { set(key, std::atof(v.c_str())); return; }
        if (key != "wt") return;
        wt_ = v;
        pick();
    }
    void setJson(const JValue& o) override {
        // task NI: the project's own table for wt 'u<k>' (S.wtu record), sent by the page as "_wtu": {k, a, b}
        const JValue& u = o["_wtu"];
        if (u.t == JValue::Object) { user_ = userTable(u); userK_ = "u" + std::to_string((long long)u["k"].num(-1)); }
        Params q; q.v = o; notes_.read(q);
        Instrument::setJson(o);
        pick();
    }
    void songBeat(double beat, double bpf, bool) override { beat_ = beat; bpf_ = bpf; }

protected:
    void pick() {
        // swapped from the control side before the song plays (as the other instruments' settings); a sounding voice
        // keeps the table it started with
        std::shared_ptr<const Table> t;
        for (int i = 0; i < kNT; i++) if (wt_ == kWtNames[i]) t = builtIn(i);
        if (!t && !wt_.empty() && wt_[0] == 'u' && user_ && wt_ == userK_) t = user_;
        if (!t) t = builtIn(0);
        std::atomic_store(&tab_, t);
    }
    void reset() override {
        for (V& v : v_) v.on = false;
        for (dsp::Smoother* s : {&pos_, &lfr_, &lam_, &pen_, &uni_, &det_, &wid_, &cut_, &res_, &fen_, &sub_, &noi_, &sus_, &gain_, &og_, &spo_, &scu_}) s->setTime(6, sr_);
        settle();
        age_ = 0; k_ = 0; seed_ = 1; beat_ = 0; cK_ = std::exp(-16 / (.003 * sr_));
    }
    void settle() override {
        pos_.snap(p("pos")); lfr_.snap(p("lfoRate")); lam_.snap(p("lamt")); pen_.snap(p("penv")); uni_.snap(p("uni")); det_.snap(p("det"));
        wid_.snap(p("width")); cut_.snap(p("cut")); res_.snap(p("res")); fen_.snap(p("fenv")); sub_.snap(p("sub")); noi_.snap(p("noise"));
        sus_.snap(p("s")); gain_.snap(p("gain")); og_.snap(std::pow(10.0, p("og") / 20));
        spo_.snap(p("spos")); scu_.snap(p("scut")); steps_ = (int)std::lround(p("ust")); way_ = (int)std::lround(p("usd"));
    }
    void changed(const std::string& key) override {
        const double x = p(key);
        if (key == "pos") pos_.set(x); else if (key == "lfoRate") lfr_.set(x); else if (key == "lamt") lam_.set(x);
        else if (key == "penv") pen_.set(x); else if (key == "uni") uni_.set(x); else if (key == "det") det_.set(x);
        else if (key == "width") wid_.set(x); else if (key == "cut") cut_.set(x); else if (key == "res") res_.set(x);
        else if (key == "fenv") fen_.set(x); else if (key == "sub") sub_.set(x); else if (key == "noise") noi_.set(x);
        else if (key == "s") sus_.set(x); else if (key == "gain") gain_.set(x); else if (key == "og") og_.set(std::pow(10.0, x / 20));
        else if (key == "spos") spo_.set(x); else if (key == "scut") scu_.set(x); else if (key == "ust") steps_ = (int)std::lround(x); else if (key == "usd") way_ = (int)std::lround(x);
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
        v.tab = std::atomic_load(&tab_);
        // the band-limited level: the highest harmonic stays under Nyquist with the widest detune and a full bend up
        const double fTop = v.f0 * std::exp2((det_.target + 2) / 1200.0) * std::exp2(kBendSt / 12.0);
        const double mh = std::floor(sr_ * .5 / fTop);
        int lv = 0; while (lv < 8 && (256 >> lv) > mh) lv++;
        v.lv = lv;
        const int nu = (int)std::lround(dsp::clampd(uni_.target, 1, kUni));
        for (int k = 0; k < kUni; k++) {
            v.w[k] = k < nu ? 1 : 0;
            // every oscillator starts at 0, as the app's (its presets' levels were set with that start)
            v.ph[k] = 0;
            v.jit[k] = jitter();
        }
        v.nA = std::max(1L, (long)std::lround(p("a") * sr_)); v.n5 = (long)std::lround(.005 * sr_);
        v.cD = dsp::tauCoef(p("d") / 3 + .001, sr_);
        v.cR = dsp::tauCoef(p("r") / 3 + .001, sr_);
        v.relEnd = std::max(1L, (long)std::lround((p("r") * 3 + .05) * sr_));
        v.fe = 1; v.cF = dsp::tauCoef(.04 + p("d") * .3, sr_);
        v.pe = 0; v.peUp = 1.0 / std::max(1.0, .003 * sr_); v.cP = dsp::tauCoef(std::max(.02, p("pd")) / 3, sr_);
        v.noise.seed(0x51ED + 977u * (uint32_t)age_);
    }
    void onNoteOff(int pitch) override {
        // as the app: a note lasts at least its Attack (+5 ms), so a short note on a slow pad still reaches its level
        for (V& v : v_) if (v.on && v.pitch == pitch && !v.rel && !v.relAt) { if (v.n >= v.nA + v.n5) v.rel = true; else v.relAt = true; }
    }
    void onAllOff() override { for (V& v : v_) if (v.on && !v.fade) v.fade = v.fadeN = std::max(1, (int)(.005 * sr_)); }

    void renderSpan(float* L, float* R, int n) override {
        for (int i = 0; i < n; i++) {
            const double pos = pos_.tick(), lfr = lfr_.tick(), lam = lam_.tick(), pen = pen_.tick(), nu = uni_.tick(), det = det_.tick();
            const double wid = wid_.tick(), cut = cut_.tick(), res = res_.tick(), fen = fen_.tick(), sub = sub_.tick(), noi = noi_.tick();
            const double sus = sus_.tick(), g = gain_.tick() * .7 * og_.tick();
            const double spo = spo_.tick(), scu = scu_.tick();
            const bool coef = (k_++ & 15) == 0;
            const double pm = pitchMod(sr_);
            // lowpass and highpass: the resonance in dB as the app's filter (10^(res/20)); bandpass: res as its Q
            const double q = ft_ == dsp::Svf::BP ? std::max(.1, res) : std::pow(10.0, res / 20.0);
            const int nHi = std::min(kUni, (int)std::lround(dsp::clampd(nu, 1, kUni)));
            double outL = 0, outR = 0;
            for (V& v : v_) {
                if (!v.on) continue;
                double wsum = 0;
                for (int k = 0; k < kUni; k++) { const double t = k < nHi ? 1.0 : 0.0; v.w[k] = t + (v.w[k] - t) * kW; if (v.w[k] < 1e-5 && t == 0) v.w[k] = 0; wsum += v.w[k]; }
                const double nuG = std::max(1.0, wsum);
                // position: the knob, the scan LFO and the scan envelope (up in 3 ms, down with Env time)
                v.lph += lfr / sr_; if (v.lph >= 1) v.lph -= 1;
                if (v.peUp > 0) { v.pe += v.peUp; if (v.pe >= 1) { v.pe = 1; v.peUp = 0; } } else v.pe *= v.cP;
                if (coef || v.n == 0) {
                    double ps = pos + lam / 100 * .5 * std::sin(dsp::kTau * v.lph) + pen / 100 * v.pe;
                    ps = dsp::clampd(ps, 0, 1);
                    // reached in a straight line over the next 16 samples (no steps in the blend between frames)
                    if (v.n == 0) { v.ps = ps; v.psInc = 0; } else v.psInc = (ps - v.ps) / 16;
                    // the filter: Cutoff opened by Filter env (up to 5 x, at most 18 kHz) at the start, settling back
                    double fc = cut * (1 + fen / 100 * 4 * v.fe);
                    fc = dsp::clampd(std::min(fc, std::max(cut, 18000.0)), 20, 20000);
                    v.fl.set(fc, q, sr_); v.fr.set(fc, q, sr_);
                    if (scu != 0 && !v.own) { v.own = true; v.ownX = v.n == 0 ? 1 : 0; }   // from here on each unison voice has a filter, for as long as the note lasts
                    if (v.own) for (int k = 0; k < kUni; k++) v.fk[k].set(dsp::clampd(fc * std::exp2(scu / 100 * 3 * place(k, nuG)), 20, std::min(20000.0, sr_ * .45)), q, sr_);
                    if (steps_ > 0 || v.keyed) inKey(v, nHi, i);
                }
                v.fe *= v.cF;
                v.ps = dsp::clampd(v.ps + v.psInc, 0, 1);
                {
                    const double fp = v.ps * (WTF - 1);
                    int fi = (int)fp; if (fi > WTF - 2) fi = WTF - 2;
                    v.wfr = fp - fi; v.tA = v.tab->at(fi, v.lv); v.tB = v.tab->at(fi + 1, v.lv);
                }
                const double f = v.f0 * pm;
                double sl = 0, sr2 = 0, ol = 0, or_ = 0;
                if (v.own && v.ownX < 1) v.ownX = std::min(1.0, v.ownX + 1 / (.01 * sr_));
                for (int k = 0; k < kUni; k++) {
                    if (v.w[k] <= 0) continue;
                    const double sp = place(k, nuG);
                    const double inc = f * std::exp2((sp * det + v.jit[k] + (v.keyed ? v.ks[k] * 100 : 0)) / 1200.0) / sr_;
                    const double t = v.ph[k];
                    const float *tA = v.tA, *tB = v.tB; double wfr = v.wfr;
                    if (spo != 0 || v.keyed) {   // its own place in the table, its own level of it
                        const double fp = dsp::clampd(v.ps + spo / 100 * .5 * sp, 0, 1) * (WTF - 1); const int fi = std::min(WTF - 2, (int)fp), l = v.keyed ? v.lk[k] : v.lv;
                        wfr = fp - fi; tA = v.tab->at(fi, l); tB = v.tab->at(fi + 1, l);
                    }
                    const double a = cubic(tA, t), b = cubic(tB, t); double x = (a + (b - a) * wfr) * v.w[k];
                    double ph = t + inc; ph -= std::floor(ph); v.ph[k] = ph;
                    const double pan = sp * wid / 100, ang = (pan + 1) * dsp::kPi / 4, m = 1.1 / std::sqrt(nuG);
                    if (v.own) { const double y = v.fk[k].tickMode(x * v.ownX, ft_); ol += y * std::cos(ang) * m; or_ += y * std::sin(ang) * m; x *= 1 - v.ownX; }
                    sl += x * std::cos(ang) * m; sr2 += x * std::sin(ang) * m;
                }
                if (noi > 1e-4) { const double nz = v.noise.next() * noi / 100 * .5; sl += nz; sr2 += nz; }
                if (sub > 1e-4) { const double s = std::sin(dsp::kTau * v.sph) * sub / 100 * .8; sl += s; sr2 += s; }
                v.sph += f * .5 / sr_; if (v.sph >= 1) v.sph -= 1;
                double yl = v.fl.tickMode(sl, ft_), yr = v.fr.tickMode(sr2, ft_);
                if (v.own) { yl += ol; yr += or_; }
                if (v.relAt && v.n >= v.nA + v.n5) { v.relAt = false; v.rel = true; }
                // amp: a straight attack, then toward Sustain; the release from wherever it is
                if (!v.rel && v.n < v.nA) v.e += v.pk / v.nA;
                else if (!v.rel) v.e = v.pk * sus + (v.e - v.pk * sus) * v.cD;
                else v.e *= v.cR;
                double a = v.e;
                if (v.fade) { a *= (double)v.fade / v.fadeN; if (--v.fade == 0) v.on = false; }
                // the end: at -80 dB, or (as the app) 3 x Release + 50 ms after the key: a 20 ms fade to zero
                if (v.rel && (v.e < 1e-4 * std::max(.05, v.pk) || ++v.relN > v.relEnd)) {
                    if (v.tail == 0) v.tail = v.tailN = std::max(1, (int)(.02 * sr_));
                    a *= (double)v.tail / v.tailN;
                    if (--v.tail == 0) v.on = false;
                }
                v.n++;
                outL += yl * a; outR += yr * a;
            }
            L[i] = (float)(outL * g); R[i] = (float)(outR * g);
        }
        beat_ += n * bpf_;
    }

private:
    static constexpr int kPoly = 24, kUni = 5;
    static constexpr double kW = .9965;   // a unison oscillator fades in or out in about 6 ms at 48 kHz
    struct V {
        bool on = false, rel = false, relAt = false; int pitch = 0, fade = 0, fadeN = 0, tail = 0, tailN = 1, lv = 0; long n = 0, nA = 1, n5 = 240, relN = 0, relEnd = 0; unsigned long born = 0;
        double pk = 0, e = 0, f0 = 440, cD = 0, cR = 0, fe = 1, cF = 0, pe = 0, peUp = 0, cP = 0, lph = 0, sph = 0, wfr = 0, ps = 0, psInc = 0;
        double w[kUni] = {0}, jit[kUni] = {0}, ph[kUni] = {0};
        bool own = false, keyed = false; double ownX = 0, ks[kUni] = {0}; int lk[kUni] = {0}; dsp::Svf fk[kUni];   // a filter for each unison voice; unison in key: semitones, table level
        std::shared_ptr<const Table> tab; const float* tA = nullptr; const float* tB = nullptr;
        dsp::Svf fl, fr; dsp::Noise noise;
    };
    static double place(int k, double n) { return n <= 1.0001 ? 0 : dsp::clampd(k / (n - 1) * 2 - 1, -1, 1); }   // where a unison voice stands, -1 to 1
    // unison in key: the voice in the middle plays the note, the others stand steps_ notes of the key further out each
    void inKey(V& v, int n, int i) {
        const uint16_t mask = notes_.at(beat_ + i * bpf_); bool any = steps_ > 0;
        for (int k = 0; k < kUni; k++) {
            const int c = (n - 1) / 2, r = k > c ? 2 * (k - c) - 1 : 2 * (c - k), q = (k >= n ? 0 : way_ == 1 ? r : way_ == 2 ? -r : r & 1 ? (r + 1) / 2 : -(r / 2)) * steps_;
            double to = 0;
            if (k >= n && steps_ > 0) to = v.ks[k];   // it fades out where it is
            else if (q) { to = SongNotes::walk(v.pitch, q, mask) - v.pitch; while (to > 36) to -= 12; while (to < -24) to += 12; }
            v.ks[k] = v.n == 0 || std::fabs(to - v.ks[k]) < 1e-3 ? to : to + (v.ks[k] - to) * cK_;   // the chord went on: over in about 10 ms
            const double mh = std::floor(sr_ * .5 / (v.f0 * std::exp2((det_.target + 2) / 1200.0 + kBendSt / 12.0 + std::max(to, v.ks[k]) / 12)));
            int lv = 0; while (lv < 8 && (256 >> lv) > mh) lv++;
            v.lk[k] = lv; any = any || v.ks[k] != 0;
        }
        v.keyed = any;
    }
    // a small fixed detune per unison oscillator (+-1 cent, as the app's), the same every render
    double jitter() { seed_ = seed_ * 1664525u + 1013904223u; return ((seed_ >> 8) & 0xFFFF) / 65535.0 * 2 - 1; }
    V v_[kPoly + 4];
    std::string wt_ = "basic", userK_;
    std::shared_ptr<const Table> tab_, user_;
    dsp::Svf::Mode ft_ = dsp::Svf::LP;
    dsp::Smoother pos_, lfr_, lam_, pen_, uni_, det_, wid_, cut_, res_, fen_, sub_, noi_, sus_, gain_, og_, spo_, scu_;
    SongNotes notes_; double beat_ = 0, bpf_ = 0, cK_ = 0; int steps_ = 0, way_ = 0;
    unsigned long age_ = 0; unsigned k_ = 0; uint32_t seed_ = 1;
};

REGISTER_AL_INSTRUMENT("wtab", Wavetable);

}  // namespace inst
}  // namespace al
