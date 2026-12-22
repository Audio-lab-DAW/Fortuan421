// Fractal (preset "crk"), native (task NI run 6): the app's pulse-pattern synth (index.html crkCore + CrkIn, v0.191 task P).
// A source (saw, square, sine, noise, two detuned saws, or a saw with a sine sub an octave down; 8 notes, each with a
// raised-cosine attack and a smooth release, velocity by Velocity) goes through Tone (a 12 dB low pass), then a repeating
// row of short pulses chops it: one level per step (A..H, Steps), Speed in note lengths of the song (0..60) or in Hz up
// to 4 kHz (60..100), Length, Shape, Smooth, Swing, random level and time (Seed), pulse or pump mode (md), 3D spread.
// Key follow (kf 'p': the pulses run at the note's pitch, 'c': one round of the pattern per cycle) and Retrigger (rtg)
// start the pattern with the note. After the chop: the phaser, the 3D depth, a 3 Hz DC blocker; Mix blends with the
// unchopped source.
//
// The chopping is the same alias-free machinery as the Fractal effect (task NB's engine/core/dev_crk.h: band-limited
// steps and corners, 2x between two 91-tap half-band filters), shared from that header. The web version makes the source
// 78 frames ahead; here the notes start on their frame and the output comes 78 frames late, which latency() reports so
// the engine's delay compensation lines it up. The pattern follows the song's clock: songPos() (the engine calls it
// before every block) gives the song frame and beat 0, so a 1/16 gate sits on the song's sixteenths as in the app.
//
// Glides (H20): Mix, Phaser, Tone, Sub, Detune and Output glide (6 ms); a change to the pattern (levels, Length,
// Shape, Steps, Speed ...) enters as one band-limited jump, as in the app, so it never clicks. Pitch bend and the mod
// wheel move the notes (and the pulse rate with key follow).
#include <cmath>
#include "../dsp/al_dsp.h"
#include "../engine/core/dev_crk.h"
#include "instrument.h"

namespace al {
namespace inst {

class Fractal : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"ns", "Steps", "", 2, 8, 3}, {"l1", "A", "%", 0, 100, 35}, {"l2", "B", "%", 0, 100, 100}, {"l3", "C", "%", 0, 100, 65},
            {"l4", "D", "%", 0, 100, 100, false}, {"l5", "E", "%", 0, 100, 50, false}, {"l6", "F", "%", 0, 100, 100, false},   // D..H: only with more Steps
            {"l7", "G", "%", 0, 100, 75, false}, {"l8", "H", "%", 0, 100, 100, false},
            {"spd", "Speed", "", 0, 100, 35}, {"len", "Length", "%", 2, 100, 45}, {"shp", "Shape", "%", 0, 100, 15},
            {"sm", "Smooth", "ms", 0, 10, .6}, {"sw", "Swing", "%", 0, 100, 0}, {"rl", "Rnd level", "%", 0, 100, 0},
            {"rt", "Rnd time", "%", 0, 100, 0}, {"seed", "Seed", "", 1, 99, 1, false},   // only with Rnd level or time
            {"mix", "Mix", "%", 0, 100, 100}, {"spr", "3D spread", "%", 0, 100, 0}, {"dep", "3D depth", "ms", 0, 10, 0},
            {"pha", "Phaser", "%", 0, 100, 0}, {"phr", "Phaser rate", "Hz", .05, 8, .3, false}, {"phf", "Phaser fb", "%", 0, 90, 40, false},   // only with Phaser
            {"tone", "Tone", "Hz", 60, 20000, 20000}, {"att", "Attack", "s", .001, 2, .004}, {"rel", "Release", "s", .005, 4, .08},
            {"det", "Detune", "ct", 0, 50, 14, false}, {"sub", "Sub", "%", 0, 100, 60, false},   // only with the 2 saw / sub sources
            {"vs", "Velocity", "%", 0, 100, 30}, {"og", "Output", "dB", -24, 24, 0, false},
            // task CPD (6 Dec 2026): the pen's drawing: on (cd 1), then each step's own length and shape (index.html crkPD)
            {"cd", "Drawn", "", 0, 1, 0, false},
            {"d1", "Length A", "%", 2, 100, 45, false}, {"d2", "Length B", "%", 2, 100, 45, false}, {"d3", "Length C", "%", 2, 100, 45, false}, {"d4", "Length D", "%", 2, 100, 45, false},
            {"d5", "Length E", "%", 2, 100, 45, false}, {"d6", "Length F", "%", 2, 100, 45, false}, {"d7", "Length G", "%", 2, 100, 45, false}, {"d8", "Length H", "%", 2, 100, 45, false},
            {"h1", "Shape A", "%", 0, 100, 15, false}, {"h2", "Shape B", "%", 0, 100, 15, false}, {"h3", "Shape C", "%", 0, 100, 15, false}, {"h4", "Shape D", "%", 0, 100, 15, false},
            {"h5", "Shape E", "%", 0, 100, 15, false}, {"h6", "Shape F", "%", 0, 100, 15, false}, {"h7", "Shape G", "%", 0, 100, 15, false}, {"h8", "Shape H", "%", 0, 100, 15, false}};   // checked in the glide list (+24 dB is past the runaway limit)
        return P;
    }
    Fractal() { fd_.reserve(256); }
    bool liveText(const std::string& key, const std::string& v) const override { return key == "fd" && v.size() <= 256; }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "fd") { fd_ = v; dirty_ = true; }   // task CPD 2: the freehand drawing
        if (key == "wv") { wv_ = v == "sq" ? 1 : v == "sin" ? 2 : v == "noi" ? 3 : v == "2saw" ? 4 : v == "sub" ? 5 : 0; }
        else if (key == "kf") { kf_ = v == "p" ? 1 : v == "c" ? 2 : 0; dirty_ = true; }
        else if (key == "md") { md_ = v == "s" ? 1 : 0; dirty_ = true; }
    }
    int latency() const override { return kAhead; }
    void songPos(long frame, double beat0) override {
        if (haveF_ && frame != F_) jmp_ = 1;   // the song jumped (loop, locate): the pattern starts there cleanly
        F_ = frame; haveF_ = true;
        if (beat0 != beat0_) { beat0_ = beat0; dirty_ = true; }
    }

protected:
    void setExtra(const std::string& key, double v) override {
        if (key == "rtg") { rtg_ = v != 0; dirty_ = true; }
        else if (key == "oc") oc_ = (int)std::lround(dsp::clampd(v, -2, 2));
    }
    void reset() override {
        for (V& v : v_) v.on = false;
        for (dsp::Smoother* s : {&mixS_, &phaS_, &toneS_, &subS_, &detS_, &ogS_}) s->setTime(6, sr_);
        settle();
        wake(); asleep_ = true; silent_ = 1 << 20;
        F_ = 0; haveF_ = false; nn_ = 0; lead_ = nullptr;
    }
    void settle() override {
        mixS_.snap(p("mix") / 100); phaS_.snap(p("pha") / 100); toneS_.snap(std::log(p("tone"))); subS_.snap(p("sub")); detS_.snap(p("det"));
        ogS_.snap(p("og"));
        dirty_ = true; havePat_ = false;
    }
    void changed(const std::string& key) override {
        if (key == "mix") mixS_.set(p("mix") / 100); else if (key == "pha") phaS_.set(p("pha") / 100);
        else if (key == "tone") toneS_.set(std::log(p("tone"))); else if (key == "sub") subS_.set(p("sub"));
        else if (key == "det") detS_.set(p("det")); else if (key == "og") ogS_.set(p("og"));
        else if (key != "att" && key != "rel" && key != "vs") dirty_ = true;
    }
    void onNoteOn(int pitch, double vel) override {
        if (asleep_) { wake(); asleep_ = false; }
        V* v = nullptr;
        for (V& u : v_) if (!u.on) { v = &u; break; }
        if (!v) { v = &v_[0]; for (V& u : v_) if (u.n < v->n) v = &u; }
        const double was = v->on ? v->lv : 0;
        V nv;
        nv.on = true; nv.n = ++nn_; nv.pitch = pitch; nv.f = dsp::mtof(pitch + 12 * oc_); nv.lv = nv.l0 = was;
        nv.amp = (1 - p("vs") / 100) + p("vs") / 100 * std::min(1.5, vel);
        nv.ia = 1 / std::max(1.0, p("att") * sr_);
        nv.ns = ((uint32_t)(pitch + 1) * 7919u ^ (uint32_t)(nn_ * 104729u) ^ 0x5bd1e995u);
        if (!nv.ns) nv.ns = 1;
        *v = nv;
        lead_ = v;
        if (kf_ || rtg_) { ref_ = 2 * (double)(F_ + cur_); jmp_ = 1; }
    }
    void onNoteOff(int pitch) override {
        for (V& v : v_) if (v.on && v.pitch == pitch && v.st < 2) release(v, false);
    }
    void onAllOff() override { for (V& v : v_) if (v.on && v.st < 2) release(v, true); }

    void renderSpan(float* L, float* R, int n) override {
        if (dirty_) readP();
        for (int i = 0; i < n; i++, cur_++) {
            const double mix = mixS_.tick(), pa = phaS_.tick(), tone = toneS_.tick(), sub = subS_.tick(), det = detS_.tick(), og = ogS_.tick();
            const double pm = pitchMod(sr_);
            if (asleep_) { L[i] = R[i] = 0; continue; }
            const int64_t T = F_ + cur_, Fo = T - kAhead;   // the source's frame, and the frame of the app's output it stands for
            double x = source(pm, sub, det);
            // Tone: a 12 dB low pass (off at 20 kHz as the app: from 19.5 kHz up it is not used)
            const double tHz = std::exp(tone);
            if (tHz < 19500 && tHz < .45 * sr_) {
                if ((k_ & 15) == 0 || toneHz_ < 0) toneCo(tHz);
                const double v3 = x - z_[1], v1 = ta1_ * z_[0] + ta2_ * v3, v2 = z_[1] + ta2_ * z_[0] + ta3_ * v3;
                z_[0] = dsp::flush(2 * v1 - z_[0]); z_[1] = dsp::flush(2 * v2 - z_[1]); x = v2;
            } else { z_[0] = z_[1] = 0; }
            k_++;
            double u[2], g[2];
            up_.push(x, u);
            const double hz = kf_ && lead_ && lead_->on ? lead_->f * pm * (kf_ == 2 ? pat_.n : 1) : (kf_ && lastLeadF_ > 0 ? lastLeadF_ : hz_);
            if (kf_ && lead_ && lead_->on) lastLeadF_ = hz;
            const bool rt = kf_ || rtg_;
            gate(2 * Fo + crk::LAT + crk::W + 1, hz, rt, g); const double el = u[0] * g[0], er = u[0] * g[1];
            gate(2 * Fo + crk::LAT + crk::W + 2, hz, rt, g); const double ol = u[1] * g[0], orr = u[1] * g[1];
            const double wl = dn_[0].push(el, ol), wr = dn_[1].push(er, orr);
            const int w = dw_ = (dw_ + 1) & 63; dl_[w] = x; const double dx = dl_[(w - crk::LAT) & 63];
            double o[2];
            post(wl, wr, Fo, o, pa);
            const double gg = .3 * dsp::dbToGain(og);
            L[i] = (float)((dx * (1 - mix) + o[0] * mix) * gg);
            R[i] = (float)((dx * (1 - mix) + o[1] * mix) * gg);
            // asleep after 4096 silent frames with nothing left ringing (wakes with the next note)
            if (silent_ > 8192 && std::fabs(L[i]) < 1e-9 && std::fabs(R[i]) < 1e-9) { asleep_ = true; L[i] = R[i] = 0; }
        }
        F_ += cur_; cur_ = 0;
    }

private:
    static constexpr int kNV = 8, kAhead = crk::LAT + crk::W + 1;
    struct V {
        bool on = false, fast = false; int st = 0, pitch = 0; unsigned long n = 0; long t = 0;
        double f = 110, lv = 0, l0 = 0, amp = 1, ia = 1, ir = 1, ph = 0, ph2 = 0, ph3 = 0; uint32_t ns = 1;
    };
    void release(V& v, bool fast) { v.l0 = v.lv; v.t = 0; v.st = 2; v.ir = 1 / std::max(1.0, (fast ? .005 : p("rel")) * sr_); }
    void blep(double te, double dv) {
        const crk::Tables& Tb = crk::Tables::get();
        const int64_t a = (int64_t)std::ceil(te - crk::W), b = (int64_t)std::floor(te + crk::W);
        for (int64_t q = a; q <= b; q++) sr2_[(uint64_t)q & 127] += dv * Tb.r1((double)q - te);
    }
    // one source sample; saw and square get band-limited jumps (read W + 1 samples later)
    double source(double pm, double sub, double det) {
        const int64_t j = ++sj_;
        double s = 0; bool any = false;
        for (V& v : v_) {
            if (!v.on) continue;
            any = true;
            double lv;
            if (v.st == 0) { v.t++; const double x = v.t * v.ia; if (x >= 1) { lv = 1; v.st = 1; } else lv = v.l0 + (1 - v.l0) * (.5 - .5 * std::cos(dsp::kPi * x)); }
            else if (v.st == 1) lv = 1;
            else { v.t++; const double x = 1 - v.t * v.ir; if (x <= 0) { lv = 0; v.on = false; } else lv = v.l0 * x * x * (3 - 2 * x); }
            v.lv = lv;
            const double a = lv * v.amp, inc = std::min(.45, v.f * pm / sr_);
            double o = 0;
            if (wv_ == 0 || wv_ == 4 || wv_ == 5) {
                const double k = wv_ == 4 ? .7 : 1, pp = v.ph + inc; double ph = pp;
                if (pp >= 1) { ph = pp - 1; blep((double)j - 1 + (1 - v.ph) / inc, -2 * a * k); }
                o += (2 * ph - 1) * k; v.ph = ph;
                if (wv_ == 4) {
                    const double i2 = std::min(.45, inc * std::exp2(det / 1200)), p2 = v.ph2 + i2; double q2 = p2;
                    if (p2 >= 1) { q2 = p2 - 1; blep((double)j - 1 + (1 - v.ph2) / i2, -2 * a * k); }
                    o += (2 * q2 - 1) * k; v.ph2 = q2;
                }
                if (wv_ == 5) { v.ph3 += inc * .5; if (v.ph3 >= 1) v.ph3 -= 1; o += std::sin(dsp::kTau * v.ph3) * sub / 100 * 1.2; }
            } else if (wv_ == 1) {
                const double pp = v.ph + inc; double ph = pp;
                if (v.ph < .5 && pp >= .5) blep((double)j - 1 + (.5 - v.ph) / inc, -2 * a);
                if (pp >= 1) { ph = pp - 1; blep((double)j - 1 + (1 - v.ph) / inc, 2 * a); if (ph >= .5) blep((double)j - 1 + (1.5 - v.ph) / inc, -2 * a); }
                o += ph < .5 ? 1 : -1; v.ph = ph;
            } else if (wv_ == 2) { v.ph += inc; if (v.ph >= 1) v.ph -= 1; o += std::sin(dsp::kTau * v.ph) * 1.3; }
            else { uint32_t x = v.ns; x ^= x << 13; x ^= x >> 17; x ^= x << 5; v.ns = x; o += (x / 4294967296.0 * 2 - 1) * 1.1; }
            s += o * a;
        }
        sr2_[(uint64_t)j & 127] += s;
        const uint64_t k = (uint64_t)(j - crk::W - 1) & 127; const double y = sr2_[k]; sr2_[k] = 0;
        silent_ = any ? 0 : silent_ + 1;
        return y;
    }
    void toneCo(double hz) {
        toneHz_ = hz;
        const double k = std::tan(dsp::kPi * hz / sr_), q = std::sqrt(2.0);
        ta1_ = 1 / (1 + k * (k + q)); ta2_ = k * ta1_; ta3_ = k * ta2_;
    }
    // the settings (crkBase): the pattern, the rate; a change of tempo, beat 0 or (synced) rate restarts the pattern
    void readP() {
        dirty_ = false;
        crk::PatP P;
        P.n = (int)std::lround(dsp::clampd(p("ns"), 2, 8));
        static const char* K[8] = {"l1", "l2", "l3", "l4", "l5", "l6", "l7", "l8"};
        for (int i = 0; i < 8; i++) P.lv[i] = dsp::clampd(p(K[i]) / 100, 0, 1);
        P.d = dsp::clampd(p("len") / 100, .02, 1); P.sh = dsp::clampd(p("shp") / 100, 0, 1); P.sw = p("sw") / 100; P.rl = p("rl") / 100; P.rt = p("rt") / 100;
        P.seed = (int)std::lround(p("seed")); P.md = md_; P.spr = p("spr") / 100;
        P.cd = std::lround(p("cd")) == 1;   // task CPD: the drawn lengths and shapes
        if (P.cd) { static const char* KD[8] = {"d1", "d2", "d3", "d4", "d5", "d6", "d7", "d8"}, *KH[8] = {"h1", "h2", "h3", "h4", "h5", "h6", "h7", "h8"};
            for (int i = 0; i < 8; i++) { P.dd[i] = dsp::clampd(p(KD[i]) / 100, .02, 1); P.hh[i] = dsp::clampd(p(KH[i]) / 100, 0, 1); } }
        P.nw = crk::fdDecode(fd_, P.n, P.fw);   // task CPD 2
        bool nsy; double nhz; crk::rate(p("spd"), bpm_, nsy, nhz);
        const double nt0 = -beat0_ * 60 / bpm_;
        const bool hard = !havePat_ || nt0 != t0_ || nsy != sy_ || (nsy && nhz != hz_);
        sy_ = nsy; hz_ = nhz; t0_ = nt0;
        smS_ = p("sm") / 1000; phr_ = p("phr"); phf_ = p("phf") / 100; dep_ = dsp::clampd(p("dep") / 1000, 0, .01);
        pat_ = P; G_.set(P); rhz_ = -1;
        if (hard) jmp_ = 1; else if (jmp_ != 1) jmp_ = 2;
        havePat_ = true;
    }
    void wake() {
        G_ = crk::Gate(); G_.set(pat_); up_ = crk::Up(); dn_[0] = crk::Down(); dn_[1] = crk::Down(); ps_ = crk::Ph();
        phNull_ = true; dph_ = 0; hzG_ = -1; jmp_ = 1; rhz_ = -1; pinit_ = false;
        for (double& v : hd_) v = 0;
        for (double& v : dl_) v = 0;
        for (double& v : dc_) v = 0;
        for (double& v : sr2_) v = 0;
        hw_ = 0; dw_ = 0; z_[0] = z_[1] = 0;
    }
    void rateFor(double h) { if (h != rhz_) { rhz_ = h; G_.Pt.P.esS = smS_ * h; G_.Pt.clear(); } }
    double phase(int64_t J, double h, bool retrig) {
        const double sr2 = 2 * sr_, t = (double)J / sr2 - t0_; const bool j1 = jmp_ == 1 || phNull_;
        if (sy_ && !kf_) { dph_ = h / sr2; return retrig ? ((double)J - ref_) / sr2 * h : t * h; }
        if (j1 || hzG_ < 0) hzG_ = h; else hzG_ += (h - hzG_) * (1 - std::exp(-1 / (.01 * sr2)));
        dph_ = hzG_ / sr2;
        if (j1) return retrig ? ((double)J - ref_) / sr2 * h : t * h;
        return ph_ + dph_;
    }
    void gate(int64_t J, double h, bool retrig, double* out) {
        rateFor(h);
        const bool hard = jmp_ == 1, soft = jmp_ == 2; const double q = phase(J, h, retrig);
        G_.step(q, dph_, out, hard && !phNull_, soft); ph_ = q; phNull_ = false; jmp_ = 0;
    }
    void post(double l, double r, int64_t F, double* o, double pa) {
        if (pa > 0) {
            if ((F & 7) == 0 || !pinit_) { ps_.co(phr_, (double)F / sr_ - t0_, sr_); pinit_ = true; }
            const double a = ps_.run(l, 0, phf_), b = ps_.run(r, 1, phf_); l += (a - l) * pa; r += (b - r) * pa;
            for (double& v : ps_.z) v = dsp::flush(v);
            for (double& v : ps_.fb) v = dsp::flush(v);
        }
        if (dep_ > 0) { const int w = hw_ = (hw_ + 1) & 2047; hd_[w] = r; const double d = dep_ * sr_; const int i = (int)std::floor(d); const double f = d - i; r = hd_[(w - i) & 2047] * (1 - f) + hd_[(w - i - 1) & 2047] * f; }
        // DC blocker at 3 Hz: a pulse train in step with the wave under it leaves a constant offset
        const double k = 1 - 2 * dsp::kPi * 3 / sr_;
        const double yl = l - dc_[0] + k * dc_[1], yr = r - dc_[2] + k * dc_[3];
        dc_[0] = l; dc_[1] = dsp::flush(yl); dc_[2] = r; dc_[3] = dsp::flush(yr);
        o[0] = yl; o[1] = yr;
    }

    V v_[kNV]; V* lead_ = nullptr; unsigned long nn_ = 0; double lastLeadF_ = 0;
    int wv_ = 0, kf_ = 0, md_ = 0, oc_ = 0; bool rtg_ = false;
    // the gate
    std::string fd_;   // task CPD 2
    crk::Gate G_; crk::Up up_; crk::Down dn_[2]; crk::Ph ps_; crk::PatP pat_;
    bool dirty_ = true, havePat_ = false, phNull_ = true, pinit_ = false, sy_ = true, asleep_ = true, haveF_ = false;
    int jmp_ = 1; double ph_ = 0, dph_ = 0, hzG_ = -1, rhz_ = -1, ref_ = 0, hz_ = 2, t0_ = 0, smS_ = .0006, phr_ = .3, phf_ = .4, dep_ = 0, beat0_ = 0;
    double hd_[2048] = {0}; int hw_ = 0; double dl_[64] = {0}; int dw_ = 0; double dc_[4] = {0}; double sr2_[128] = {0}; int64_t sj_ = 0;
    double z_[2] = {0, 0}, ta1_ = 0, ta2_ = 0, ta3_ = 0, toneHz_ = -1;
    long silent_ = 0; unsigned k_ = 0;
    int64_t F_ = 0; long cur_ = 0;
    dsp::Smoother mixS_, phaS_, toneS_, subS_, detS_, ogS_;
};

REGISTER_AL_INSTRUMENT("crk", Fractal);

}  // namespace inst
}  // namespace al
