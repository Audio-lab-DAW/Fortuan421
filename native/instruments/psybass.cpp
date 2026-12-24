// Psy Bass (preset "psyb"), native (task NB2). Written fresh in the spirit of the app's psbCore: everything runs at
// twice the sample rate and comes down through a halfband. One voice: band-limited saw blended into a square
// (PolyBLEP), drive (tanh on the wave), a 24 dB zero-delay-feedback ladder or a 12 dB state-variable low pass
// (ft "24" / "12"), saturation after the filter, a low cut, the amp envelope; a sine sub beside the filter.
// The filter opens Opening octaves at each note and closes in Close time, with a 3 ms Tick on top.
// Gate to the kick (go, on by default): a note sounds Gate % of its 16th steps and never runs into the next step;
// a clip note's length is known (noteOn with its length), a note played live is gated when it is let go.
// Mono with two voices: a new note chokes the one before in 1.5 ms. Cutoff, Resonance, Square, Sub, Drive, Saturate
// and Level glide on the sounding note (task NB, lane L's H20 list: one-pole, about 5 ms; Sub, Drive and Saturate
// can start from 0 on a held note); the envelope settings reach the next note.
// Psy Bass v2 (task NB, port of lane L's SND-6a, v0.460): Ladder drive (ld, %: tanh before each of the ladder's four
// stages at gain 3 x knob; glides like the others), Blip and Blip time (bl st, bt s: each note starts bl semitones high
// and falls back exponentially, pitch factor exp(0.0577623 * bl * e), e falling by exp(-1/(bt fs)) a sample), Snap
// attack (snap: a 0.3 ms smoothstep attack in place of Attack).
// The roll (pon): a held note plays the steps of one bar, pdv to a beat (4 = 16ths, 3 = triplets), on the song's grid.
// pat has a character for each step (0 silent, 1 on, 2 accent: Accent dB louder and as much brighter), poc its octave
// (0, + up, - down). Without the gate a step lasts until the next sounding step or beat, with it Gate % of that. The
// newest held key plays; when it is let go the one before goes on. While the transport stands, the pattern begins at its
// first sounding step with the first key, so a tap is heard at once. Licences: no third-party code.
#include <cmath>
#include <cstring>
#include "inst_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {

class PsyBass : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"cut", "Cutoff", "Hz", 40, 8000, 420}, {"res", "Resonance", "%", 0, 95, 10}, {"fe", "Opening", "oct", 0, 6, 2},
            {"fd", "Close time", "s", .005, 1, .045}, {"ad", "Decay", "s", .01, 2, .075}, {"ar", "Release", "s", .001, .3, .02},
            {"tk", "Tick", "%", 0, 100, 25}, {"gt", "Gate", "%", 20, 95, 62}, {"mix", "Square", "%", 0, 100, 0},
            {"sub", "Sub", "%", 0, 100, 0}, {"drv", "Drive", "%", 0, 100, 0}, {"sat", "Saturate", "%", 0, 100, 20},
            {"kt", "Key track", "%", 0, 100, 30}, {"lc", "Low cut", "Hz", 10, 120, 30}, {"lv", "Level", "dB", -12, 12, 0},
            {"vl", "Velocity", "%", 0, 100, 40}, {"vc", "Vel bright", "oct", 0, 3, .5},
            {"as", "Sustain", "x%", 0, 1, 0},
            // the fine ones
            {"ph", "Start phase", "deg", 0, 360, 0, false}, {"fa", "Open time", "s", .0001, .05, .0001, false},
            {"fs", "Stays open", "x%", 0, 1, 0, false}, {"fc", "Close curve", "%", 0, 100, 60, false},
            {"aa", "Attack", "s", .0001, .05, .0005, false}, {"ac", "Curve", "%", 0, 100, 60, false},
            {"acc", "Accent", "dB", 0, 12, 4, false},
            {"ld", "Ladder drive", "%", 0, 100, 25}, {"bl", "Blip", "st", 0, 24, 0}, {"bt", "Blip time", "s", .002, .15, .02, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "ft") ft12_ = v == "12";
        else if (key == "pat") steps(pat_, v, "012");
        else if (key == "poc") steps(poc_, v, "0+-");
        else if (!v.empty()) setExtra(key, v == "true" ? 1 : std::atof(v.c_str()));   // a switch kept as a text
    }
    bool liveText(const std::string& key, const std::string&) const override { return key == "ft" || key == "pat" || key == "poc"; }
    void songBeat(double beat, double beatsPerFrame, bool rolling) override {
        base_ = rolling ? beat : base_ + at_ * bpf_;   // standing: the roll's own clock runs on
        at_ = 0; bpf_ = beatsPerFrame;
        if (rolling != rolling_) { rolling_ = rolling; next_ = NONE; }
    }
    bool chases() const override { return pon_; }
    void follow(const Instrument& main) override {
        const PsyBass& m = static_cast<const PsyBass&>(main);
        ft12_ = m.ft12_; rt_ = m.rt_; go_ = m.go_; so_ = m.so_; snap_ = m.snap_; oc_ = m.oc_;
        std::memcpy(pat_, m.pat_, STEPS); std::memcpy(poc_, m.poc_, STEPS);
        roll(m.pon_, m.pdv_);
    }
    int latency() const override { return 20; }   // the halfband: 19.5 frames

protected:
    void setExtra(const std::string& key, double v) override {
        if (key == "ft") ft12_ = std::lround(v) == 12;
        else if (key == "oc") oc_ = (int)std::lround(dsp::clamp(v, -2, 2));
        else if (key == "so") so_ = std::lround(v) == 1;
        else if (key == "rt") rt_ = v >= .5;
        else if (key == "go") go_ = v >= .5;
        else if (key == "snap") snap_ = v >= .5;
        else if (key == "pon") roll(v >= .5, pdv_);
        else if (key == "pdv") roll(pon_, std::lround(v) == 3 ? 3 : 4);
    }
    void reset() override {
        for (V& v : v_) v.on = false;
        hb_.reset();
        phase_ = 0;
        nKeys_ = 0; next_ = NONE;
        const double fs = 2 * sr_;
        Smooth* S[] = {&cutS_, &resS_, &mixS_, &subS_, &lvS_, &drvS_, &satS_, &ldS_};
        const char* K[] = {"cut", "res", "mix", "sub", "lv", "drv", "sat", "ld"};
        for (int i = 0; i < NS; i++) { S[i]->init(5, fs); S[i]->snap(p(K[i])); }
        shared(true);
    }
    void settle() override {
        Smooth* S[] = {&cutS_, &resS_, &mixS_, &subS_, &lvS_, &drvS_, &satS_, &ldS_};
        const char* K[] = {"cut", "res", "mix", "sub", "lv", "drv", "sat", "ld"};
        for (int i = 0; i < NS; i++) S[i]->snap(p(K[i]));
        shared(true);
    }
    void changed(const std::string& key) override {
        if (key == "cut") cutS_.t = p(key); else if (key == "res") resS_.t = p(key); else if (key == "mix") mixS_.t = p(key);
        else if (key == "sub") subS_.t = p(key); else if (key == "lv") lvS_.t = p(key); else if (key == "drv") drvS_.t = p(key);
        else if (key == "sat") satS_.t = p(key); else if (key == "ld") ldS_.t = p(key);
    }
    void onNoteOn(int pitch, double vel) override { onNoteOnLen(pitch, vel, -1); }
    void onNoteOnLen(int pitch, double vel, long len) override {
        const bool first = nKeys_ == 0;
        letGo(pitch);
        if (nKeys_ == KEYS) { std::copy(keys_ + 1, keys_ + KEYS, keys_); nKeys_--; }
        keys_[nKeys_++] = {pitch, vel};
        if (!pon_) { begin(pitch, vel, len, sr_ * 60.0 / bpm_ / 4); return; }
        if (!rolling_ && first) { base_ = (double)firstStep() / pdv_; at_ = 0; }
        next_ = NONE;   // from the step that begins here, or the next one
    }
    // one note, or one step of the roll; step: a 16th (or the roll's step) in output frames
    void begin(int pitch, double vel, long len, double step, bool accent = false, int key = -1) {
        const double fs = 2 * sr_;
        V* v = nullptr;
        for (V& u : v_) if (!u.on) { v = &u; break; }
        if (!v) { v = &v_[0]; for (V& u : v_) if (!u.fade) { v = &u; break; } }
        for (V& u : v_) if (&u != v && u.on && !u.fade) { u.fade = std::max(1L, (long)(.0015 * fs)); u.fi = 0; }
        V& s = *v;
        const double prevPh = s.on ? s.o.ph : phase_;
        s = V();
        s.on = true; s.pitch = pitch; s.key = key;
        const double f = dsp::mtof(pitch + 12.0 * oc_);
        s.o.setFreq(f, fs);
        s.o.ph = rt_ ? std::fmod(p("ph") / 360.0 + .5, 1.0) : prevPh;
        s.subInc = (so_ ? .5 : 1) * f / fs;
        s.dt0 = s.o.dt; s.sub0 = s.subInc;
        vel = std::min(1.5, vel);
        s.lev = 1.18 * (1 - p("vl") / 100 + p("vl") / 100 * vel);   // x Level (glides)
        s.cut = std::pow(f / 55, p("kt") / 100) * std::pow(2.0, p("vc") * (vel - 1));   // x Cutoff (glides)
        if (accent) { s.lev *= std::pow(10.0, p("acc") / 20); s.cut *= std::pow(2.0, p("acc") / 12); }
        s.fe = p("fe"); s.tk6 = p("tk") / 100 * 6;
        s.ladder = !ft12_;
        s.lc.set(p("lc"), .7071, fs);
        s.bl = p("bl"); s.be = 1; s.rb = s.bl > 0 ? std::exp(-1 / (p("bt") * fs)) : 0;
        s.snp = snap_;
        s.A.start((snap_ ? .0003 : p("aa")) * fs, p("ad") * fs, p("as"), p("ac") / 100 * 8);
        s.F.start(p("fa") * fs, p("fd") * fs, p("fs"), p("fc") / 100 * 8);
        s.T.start(0, .003 * fs, 0, 4);
        s.rel = p("ar") * fs;
        s.step = step;
        s.endN = -1; s.maxN = -1;
        if (len >= 0) gateTo(s, std::max(1L, len));
    }
    void onNoteOff(int pitch) override {
        letGo(pitch);
        for (V& s : v_) {
            if (s.key >= 0) {   // a step of the roll
                if (!s.on || s.key != pitch) continue;
                if (s.n <= 2 * SLACK) { s.on = false; next_ = NONE; }   // its key ends where the step begins (rounding): not a step
                else if (!go_) s.endN = std::min(s.endN, s.n);          // with the gate it plays out its gate
                continue;
            }
            if (!s.on || s.pitch != pitch || s.A.st >= dsp::Adsr::Rel) continue;
            const long held = std::max(1L, s.n / 2);
            if (s.endN < 0) gateTo(s, held);
            else s.endN = std::min(s.endN, std::max(s.n, 2 * held));
        }
    }
    void onAllOff() override { nKeys_ = 0; next_ = NONE; for (V& s : v_) if (s.on && !s.fade) { s.fade = (long)(.005 * 2 * sr_); s.fi = 0; } }
    void renderSpan(float* L, float* R, int n) override {
        int i = 0;
        while (pon_ && nKeys_ > 0 && i < n) {
            const double now = (base_ + at_ * bpf_) * pdv_, tol = SLACK * bpf_ * pdv_;
            if (next_ == NONE || (double)next_ < now - tol || (double)next_ > now + 1.01) next_ = (long long)std::ceil(now - tol);
            const long to = std::max(0L, std::lround(((double)next_ / pdv_ - base_) / bpf_) - at_);
            if (to >= n - i) break;
            sound(L + i, R + i, (int)to); i += (int)to; at_ += to;
            step(next_++);
        }
        sound(L + i, R + i, n - i); at_ += n - i;
    }

private:
    // ---- the roll ----
    static constexpr int STEPS = 16, KEYS = 16;
    static constexpr long SLACK = 2;   // frames: a note's start and end and the step's are each rounded to a frame
    static constexpr long long NONE = INT64_MIN;
    struct Key { int pitch; double vel; };
    Key keys_[KEYS]; int nKeys_ = 0;                 // the held keys, the newest last
    char pat_[STEPS + 1] = "0111011101110111", poc_[STEPS + 1] = "0000000000000000";
    bool pon_ = false, rolling_ = false; int pdv_ = 4;
    double base_ = 0, bpf_ = 120 / (60 * 48000.0); long at_ = 0;   // the beat of the block's first frame, beats a frame, frames since
    long long next_ = NONE;                          // the step that comes next, counted from the song's start
    static void steps(char* to, const std::string& v, const char* ok) {
        for (int i = 0; i < STEPS; i++) to[i] = i < (int)v.size() && v[i] && std::strchr(ok, v[i]) ? v[i] : '0';
    }
    void roll(bool on, int pdv) { if (on != pon_ || pdv != pdv_) next_ = NONE; pon_ = on; pdv_ = pdv; }
    void letGo(int pitch) {
        int k = 0; for (int i = 0; i < nKeys_; i++) if (keys_[i].pitch != pitch) keys_[k++] = keys_[i];
        nKeys_ = k;
    }
    int firstStep() const { for (int i = 0; i < pdv_ * 4; i++) if (pat_[i] != '0') return i; return 0; }
    void step(long long j) {
        const int N = pdv_ * 4, x = (int)(((j % N) + N) % N);
        if (pat_[x] == '0') return;
        int d = 1; while (d < N && pat_[(x + d) % N] == '0' && (x + d) % pdv_) d++;
        const double len = 1 / (bpf_ * pdv_);   // a step, in frames
        const Key& k = keys_[nKeys_ - 1];
        begin(k.pitch + (poc_[x] == '+' ? 12 : poc_[x] == '-' ? -12 : 0), k.vel, std::max(1L, std::lround(len * d)), len, pat_[x] == '2', k.pitch);
    }
    void sound(float* L, float* R, int n) {
        const double fs = 2 * sr_;
        for (int i = 0; i < n; i++) {
            for (int o = 0; o < 2; o++) {
                shared(false);
                pm_ = pitchMod(fs);   // bend and vibrato (alengine 0.19)
                double x = 0;
                for (V& s : v_) if (s.on) x += tick(s, fs);
                hb_.push(x);
            }
            const float y = (float)dsp::flush(hb_.out());
            L[i] = R[i] = y;
        }
    }

    using Smooth = dsp::Smooth;
    // the knobs that glide, at the oversampled rate, and what follows from them (shared by the two voices)
    static constexpr int NS = 8;
    Smooth cutS_, resS_, mixS_, subS_, lvS_, drvS_, satS_, ldS_;
    struct Sh { double gd = .75, cut = 420, krL = 0, krS = 1.41, sq = 0, sub = 0, lvG = 1, dk = 1, dn = 1, dw = 0, sk = 1, sn = 1, sw = 0; } G_;
    double last_[NS] = {-1, -1, -1, -1, -1, -1, -1, -1};
    void shared(bool force) {
        Smooth* S[] = {&cutS_, &resS_, &mixS_, &subS_, &lvS_, &drvS_, &satS_, &ldS_};
        bool moved = force;
        for (int i = 0; i < NS; i++) { const double v = S[i]->tick(); if (v != last_[i]) { last_[i] = v; moved = true; } }
        if (!moved) return;
        const double res = last_[1] / 100, drv = last_[5] / 100, sat = last_[6] / 100;
        G_.gd = 3 * last_[7] / 100;
        G_.cut = last_[0]; G_.krL = res * 3.9; G_.krS = 1.41421356 * (1 - .96 * res);
        G_.sq = last_[2] / 100; G_.sub = last_[3] / 100; G_.lvG = dsp::dbToGain(last_[4]);
        // drive and saturation fade in over their first 10 %, so they can start from 0 without a step
        G_.dk = 1 + 7 * drv * drv; G_.dn = 1 / std::tanh(G_.dk); G_.dw = std::min(1.0, drv * 10);
        G_.sk = 1 + 9 * sat * sat; G_.sn = 1 / std::tanh(G_.sk); G_.sw = std::min(1.0, sat * 10);
    }
    struct V {
        bool on = false, ladder = true, snp = false; int pitch = 0, key = -1;   // key: the held key whose step this is, -1 a note
        double bl = 0, be = 1, rb = 0;   // the blip
        dsp::Osc o; double subPh = 0, subInc = 0, dt0 = 0, sub0 = 0;
        double lev = 1, cut = 1, fe = 2, tk6 = 1.5, lastFc = -1, lastKr = -1, g = 0;
        double s1 = 0, s2 = 0, s3 = 0, s4 = 0;   // ladder
        dsp::Svf svf, lc;
        dsp::Adsr A, F, T;
        double rel = 1, step = 0; long n = 0, endN = -1, maxN = -1, fade = 0, fi = 0;
    };
    // the gate: from the note's length in output frames, when the release starts and the latest it may end
    void gateTo(V& s, long lenFrames) {
        long end = 2 * lenFrames;
        if (go_ && s.step > 0) {
            const long ns = std::max(1L, (long)std::ceil(lenFrames / s.step - .01));
            const long gl = std::max(1L, std::lround(p("gt") / 100 * s.step * ns));
            if (gl < lenFrames) end = 2 * gl;
            s.maxN = std::max(end + 2, 2 * std::lround(s.step * ns) - std::lround(.0005 * 2 * sr_));
        }
        s.endN = std::max(s.n, end);
    }
    double tick(V& s, double fs) {
        if (s.endN >= 0 && s.n == s.endN) {
            double r = s.rel;
            if (s.maxN > 0) r = std::max(1.0, std::min(r, (double)(s.maxN - s.endN)));
            s.A.release(r); s.F.release(r);
        }
        s.n++;
        double a = s.A.tick();
        const double fe = s.F.tick(), tk = s.T.tick();
        if (s.snp && s.A.st == dsp::Adsr::Att) a = a * a * (3 - 2 * a);
        if (s.A.st == dsp::Adsr::Done) { s.on = false; return 0; }
        // the wave: saw blended into square, then the drive on the wave
        double bf = 1;
        if (s.bl > 0) { bf = std::exp(.05776226504666211 * s.bl * s.be); s.be *= s.rb; if (s.be < .001) s.bl = 0; }
        if (pm_ != 1 || bf != 1 || s.o.dt != s.dt0) { s.o.dt = std::min(.45, s.dt0 * pm_ * bf); s.subInc = s.sub0 * pm_; }
        const double dt = s.o.dt, t = s.o.ph;
        double saw = 2 * t - 1 - dsp::blep(t, dt);
        double sqr = 0;
        const Sh& G = G_;
        const double kr = s.ladder ? G.krL : G.krS;
        if (G.sq > 0) { double t2 = t + .5; if (t2 >= 1) t2 -= 1; sqr = (t < .5 ? 1 : -1) + dsp::blep(t, dt) - dsp::blep(t2, dt); }
        s.o.ph += dt; if (s.o.ph >= 1) s.o.ph -= 1;
        double x = (1 - G.sq) * saw + G.sq * sqr;
        if (G.dw > 0) x += G.dw * (std::tanh(G.dk * x) * G.dn - x);
        // the cutoff for this sample
        double fc = G.cut * s.cut * std::exp2(s.fe * fe + s.tk6 * tk);
        fc = dsp::clamp(fc, 16.0, std::min(20000.0, .45 * fs));
        if (fc != s.lastFc || kr != s.lastKr) { s.lastFc = fc; s.lastKr = kr; s.g = std::tan(dsp::PI * fc / fs); if (!s.ladder) s.svf.set(fc, 1 / kr, fs); }
        if (s.ladder) {
            const double g = s.g, Gz = g / (1 + g), m = 1 - Gz, k = kr;
            const double S = Gz * Gz * Gz * m * s.s1 + Gz * Gz * m * s.s2 + Gz * m * s.s3 + m * s.s4, G4 = Gz * Gz * Gz * Gz;
            const double u = (x - k * S) / (1 + k * G4);
            const double gd = G.gd;
            double w, y;
            if (gd > 1e-4) {   // Ladder drive: tanh before each stage (v2)
                const double ig = 1 / gd;
                w = (std::tanh(gd * u) * ig - s.s1) * Gz; y = w + s.s1; s.s1 = dsp::flush(y + w);
                w = (std::tanh(gd * y) * ig - s.s2) * Gz; y = w + s.s2; s.s2 = dsp::flush(y + w);
                w = (std::tanh(gd * y) * ig - s.s3) * Gz; y = w + s.s3; s.s3 = dsp::flush(y + w);
                w = (std::tanh(gd * y) * ig - s.s4) * Gz; y = w + s.s4; s.s4 = dsp::flush(y + w);
            } else {
                w = (u - s.s1) * Gz; y = w + s.s1; s.s1 = dsp::flush(y + w);
                w = (y - s.s2) * Gz; y = w + s.s2; s.s2 = dsp::flush(y + w);
                w = (y - s.s3) * Gz; y = w + s.s3; s.s3 = dsp::flush(y + w);
                w = (y - s.s4) * Gz; y = w + s.s4; s.s4 = dsp::flush(y + w);
            }
            x = y * (1 + k);
        } else {
            x = s.svf.tick(x);
        }
        if (G.sw > 0) x += G.sw * (std::tanh(G.sk * x) * G.sn - x);
        s.lc.tick(x); x = s.lc.hp;   // the low cut (and any DC), before the amp so the note ends at zero
        x += G.sub * std::sin(dsp::TAU * s.subPh);   // runs always: Sub from 0 comes in on a held note
        s.subPh += s.subInc; if (s.subPh >= 1) s.subPh -= 1;
        x *= a * s.lev * G.lvG;
        if (s.fade) { const long q = ++s.fi; if (q >= s.fade) { s.on = false; return 0; } x *= .5 + .5 * std::cos(dsp::PI * q / s.fade); }
        if (!s.on) return 0;
        phase_ = s.o.ph;
        return x;
    }
    V v_[2];
    dsp::Halfband2x hb_;
    double phase_ = 0, pm_ = 1;
    bool ft12_ = false, rt_ = true, go_ = true, so_ = false, snap_ = false;
    int oc_ = 0;
};

REGISTER_AL_INSTRUMENT("psyb", PsyBass);

}  // namespace inst
}  // namespace al
