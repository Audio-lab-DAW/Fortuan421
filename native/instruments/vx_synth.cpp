// Sing Synth (preset "vxsyn"), native (task VX-5, lane V): the voice-driven synth of the app's Sing Synth (task VX-1)
// in 421Brain. Two parts:
//  - the pitch correction: the page's tracker (the al-vxs worklet: decimated YIN, 2.5 ms hop) still reads the
//    microphone, because 421Brain does not yet hand input blocks to instruments; each tracker frame reaches this
//    instrument as two live controllers on the track (the engine's 'live' command, kind 'cc'):
//      cc 102: the sung pitch as MIDI note / 128 (0 = no voiced sound in this frame)
//      cc 103: loudness, brightness and breath packed as three bytes (each 0..255) in v = (a*65536 + b*256 + c) / 2^24;
//              receiving it runs one correction frame
//      cc 104: Listen stopped (the voice gate closes)
//    The correction (snap to the key and scale with hysteresis, octave guard, transition frames, strength, retune
//    speed, humanize, vibrato keep, octave shift, range fold) runs here, frame by frame, as in the app.
//  - the synth: two band-limited oscillators (saw, square, sine, triangle) with unison and detune, a sub (sine or
//    square), noise, drive, a 24 dB state-variable filter (low, band or high pass) with an envelope, an amp envelope,
//    glide, legato, a 16th gate on the song's grid (rolling bass skips the beat), a dotted 1/8 ping-pong delay and a
//    small room. Voice loudness moves volume and filter, brightness the filter, breath the noise (each by its amount).
// Notes from clips and keys play the same synth (no voice modulation then), so takes and exports sound like the voice.
// Settings use the app's keys and units (t.inst); "kr" (key root, -1 = free) and "ks" (scale) are the key the page
// resolved (the project key or the chosen one). Written fresh in C++ after the app's worklet; no third-party code.
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>
#include "inst_dsp.h"
#include "instrument.h"
#include "vx_kit_io.h"

namespace al {
namespace inst {

namespace {
constexpr double kTau = 6.283185307179586;
inline double blep(double t, double dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
}
inline double oscW(int w, double ph, double dt) {
    if (w == 0) return 2 * ph - 1 - blep(ph, dt);
    if (w == 1) { double q = ph + .5; if (q >= 1) q -= 1; return (ph < .5 ? 1 : -1) + blep(ph, dt) - blep(q, dt); }
    if (w == 2) return std::sin(kTau * ph);
    return ph < .5 ? 4 * ph - 1 : 3 - 4 * ph;
}
struct Scale { const char* k; int n; int pc[7]; };
const Scale kScales[] = {{"chrom", 0, {0}}, {"major", 7, {0, 2, 4, 5, 7, 9, 11}}, {"minor", 7, {0, 2, 3, 5, 7, 8, 10}},
    {"phryg", 7, {0, 1, 3, 5, 7, 8, 10}}, {"phrdom", 7, {0, 1, 4, 5, 7, 8, 10}}, {"harm", 7, {0, 2, 3, 5, 7, 8, 11}},
    {"dorian", 7, {0, 2, 3, 5, 7, 9, 10}}, {"penta", 5, {0, 3, 5, 7, 10}}};
const int kCL[4] = {1116, 1188, 1277, 1356}, kAL[2] = {556, 441};

// what the voice does, for the picture and for recording (vx_kit_io.h)
struct VxsEv { char n[48]; float raw, out, note, db; double at; };
struct VxsOut { std::mutex m; std::array<VxsEv, 256> q; size_t r = 0, w = 0; std::atomic<uint64_t> dropped{0}; };
VxsOut& vxsq() { static VxsOut o; return o; }
double steadyNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}  // namespace

void vxsDrain(const std::function<void(const std::string&)>& out) {
    VxsOut& o = vxsq(); std::vector<VxsEv> got;
    { std::lock_guard<std::mutex> l(o.m); while (o.r < o.w) { got.push_back(o.q[o.r % o.q.size()]); o.r++; } }
    const double now = steadyNow();
    for (const VxsEv& e : got) {
        char b[256];
        std::snprintf(b, sizeof b, "{\"ev\":\"vxs\",\"n\":\"%s\",\"r\":%.3f,\"o\":%.3f,\"c\":%.0f,\"m\":%.1f,\"ago\":%.2f}", e.n, e.raw, e.out, e.note, e.db, std::max(0.0, now - e.at) * 1000);
        out(b);
    }
}

class VxSynth : public Instrument {
public:
    bool restsExact() const override { return false; }   // its clocks run on while it is silent
    VxSynth() { held_.reserve(64); }
    const std::vector<ParamInfo>& params() const override {
        // main: knobs that change notes played from clips (the check plays notes); the voice-only ones are fine knobs here
        static const std::vector<ParamInfo> P = {
            {"str", "Strength", "%", 0, 100, 100, false}, {"rt", "Retune", "ms", 0, 200, 20, false}, {"hum", "Humanize", "%", 0, 100, 20, false},
            {"vib", "Vibrato", "%", -100, 100, 0, false}, {"trn", "Transition", "ms", 0, 150, 30, false}, {"oct", "Octave", "", -2, 2, 0, false},
            {"lo", "Lowest", "", 24, 84, 36, false}, {"hi", "Highest", "", 48, 108, 96, false}, {"thr", "Gate", "dB", -70, -20, -50, false},
            {"mix", "Osc 2", "%", 0, 100, 0}, {"o2", "Pitch 2", "st", -12, 12, 0, false}, {"det", "Detune", "ct", 0, 60, 12, false},
            {"uni", "Unison", "", 1, 7, 1}, {"sub", "Sub", "%", 0, 100, 0}, {"noise", "Noise", "%", 0, 100, 0},
            {"cut", "Cutoff", "Hz", 40, 16000, 2400}, {"res", "Resonance", "%", 0, 100, 15}, {"fenv", "Env amt", "%", 0, 100, 30},
            {"fdec", "Env dec", "s", .02, 2, .3}, {"drv", "Drive", "%", 0, 100, 10}, {"aa", "Attack", "s", .001, 2, .01},
            {"ad", "Decay", "s", .01, 3, .3}, {"as", "Sustain", "%", 0, 100, 80}, {"ar", "Release", "s", .01, 4, .15},
            {"glide", "Glide", "ms", 0, 500, 30}, {"gl", "Gate len", "%", 10, 95, 60, false}, {"dly", "Delay", "%", 0, 100, 0},
            {"rev", "Reverb", "%", 0, 100, 0}, {"vol", "Level", "dB", -24, 6, 0},
            {"l2v", "Loudness", "%", 0, 100, 70, false}, {"l2f", "Loud filt", "%", 0, 100, 30, false}, {"b2f", "Bright", "%", 0, 100, 20, false},
            {"br2n", "Breath", "%", 0, 100, 0, false}, {"leg", "Legato", "on", 0, 1, 1, false}, {"subw", "Sub square", "on", 0, 1, 0, false},
            {"kr", "Key", "", -1, 11, -1, false}, {"og", "Output", "dB", -24, 24, 0, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        auto wv = [](const std::string& s) { return s == "square" ? 1 : s == "sine" ? 2 : s == "tri" ? 3 : 0; };
        if (key == "w1") w1_ = wv(v);
        else if (key == "w2") w2_ = wv(v);
        else if (key == "fty") fty_ = v == "bp" ? 1 : v == "hp" ? 2 : 0;
        else if (key == "g16") g16_ = v == "16" ? 1 : v == "roll" ? 2 : 0;
        else if (key == "npvk") track_ = v.size() < sizeof(VxsEv::n) ? v : "";
        else if (key == "lat") { lat_ = v == "fast" ? 0 : v == "steady" ? 2 : 1; }
        else if (key == "rng") { rng_ = v == "low" ? 0 : v == "high" ? 2 : 1; }   // task NP 13: the tracker's range (VXS_RNG)
        else if (key == "ks") { sc_ = nullptr; for (const Scale& s : kScales) if (v == s.k) sc_ = s.n ? &s : nullptr; }
    }
    // the voice frames from the page (see the top of this file)
    bool control(int kind, int num, double v) override {
        if (kind == 1 && num == 102) { m_ = v > 0 ? v * 128 : 0; return true; }
        if (kind == 1 && num == 103) {
            const long q = std::lround(dsp::clamp(v, 0, 1) * 16777216.0);
            tl_ = ((q >> 16) & 255) / 255.0; tb_ = ((q >> 8) & 255) / 255.0; tbr_ = (q & 255) / 255.0;
            frame(); return true;
        }
        if (kind == 1 && num == 104) { voice_ = false; vgate_ = false; c_ = Cor(); return true; }
        return Instrument::control(kind, num, v);
    }
    void songPos(long frame, double beat0) override {
        if (frame != lastF_) { beat_ = beat0 + frame / sr_ * bpm_ / 60.0; lastF_ = frame; }   // playing: the song's beat; stopped: free run
    }
    // task NP 13 (alengine 0.57): the microphone in 421Brain. The engine hands the monitored input here; the tracker of the
    // app's al-vxs worklet (vxCore's decimated YIN: 4th order low-pass, about 12 kHz, YIN threshold .15, parabolic refinement)
    // makes a frame every hop and runs the same correction as the page's frames (cc 102/103) did.
    bool wantsInput() const override { return true; }
    void input(const float* x, int n) override {
        Trk& T = tk_;
        if (!T.ok || T.rng != rng_ || T.hopMs != hopS() * 1000) trkInit();
        for (int i = 0; i < n; i++) if (trkStep((double)x[i])) trkFrame();
    }
    void inputEnd() override { voice_ = false; vgate_ = false; c_ = Cor(); tk_.ok = false; tk_.db = -120; m_ = 0; tell(true); }
    // test hook (inst_check): the last corrected pitch, -1 when the voice gate is closed
    double voiceOut() const { return vgate_ ? tp_ : -1; }
    unsigned long inputFrames() const { return inN_; }   // task NP 13: tracker frames made from the input

protected:
    void reset() override {
        for (int k = 0; k < 7; k++) { ph1_[k] = std::fmod(k * .37, 1.0); ph2_[k] = std::fmod(k * .61, 1.0); }
        ps_ = 0; ns_ = 22222; std::memset(z_, 0, sizeof z_); held_.clear(); ngate_ = vgate_ = voice_ = false; ev_ = 0; st_ = 0; fe_ = 0;
        pc_ = tp_ = 60; vel_ = .85; gg_ = 0; st16_ = -1; lm_ = bm_ = brm_ = 0; am_ = 1; cm_ = nm_ = 0; c_ = Cor(); cnt_ = 0; beat_ = 0; lastF_ = -1;
        const size_t dn = (size_t)(sr_ * 2 + 8); dlL_.assign(dn, 0); dlR_.assign(dn, 0); dw_ = 0; dpL_ = dpR_ = 0;
        const double s = sr_ / 44100;
        for (int ch = 0; ch < 2; ch++) for (int q = 0; q < 4; q++) { auto& C = cb_[ch * 4 + q]; C.b.assign((size_t)std::lround((kCL[q] + ch * 23) * s), 0); C.i = 0; C.f = 0; }
        for (int ch = 0; ch < 2; ch++) for (int q = 0; q < 2; q++) { auto& A = ab_[ch * 2 + q]; A.b.assign((size_t)std::lround((kAL[q] + ch * 23) * s), 0); A.i = 0; }
        pitchModReset();
        tk_.y.assign(4096, 0.0); tk_.d.assign(400, 0.0); tk_.r.assign(400, 0.0); tk_.ok = false;   // task NP 13: maxL up to sd/65 (about 185)
    }
    void onNoteOn(int pitch, double vel) override {
        const bool was = ngate_ && !held_.empty();
        held_.erase(std::remove(held_.begin(), held_.end(), pitch), held_.end());
        if (held_.size() < 64) held_.push_back(pitch);
        tpN_ = pitch; vel_ = vel;
        if (!vgate_) { tp_ = pitch; if (!was) { pc_ = pitch; trig(); } else if (p("leg") < .5) trig(); }
        ngate_ = true;
    }
    void onNoteOff(int pitch) override {
        held_.erase(std::remove(held_.begin(), held_.end(), pitch), held_.end());
        if (held_.empty()) ngate_ = false; else { tpN_ = held_.back(); if (!vgate_) tp_ = tpN_; }
    }
    void onAllOff() override { held_.clear(); ngate_ = false; vgate_ = false; }
    void renderSpan(float* L, float* R, int n) override {
        const double sr = sr_;
        const int U = (int)dsp::clamp(std::lround(p("uni")), 1, 7);
        const double mix = p("mix") / 100, o2 = std::lround(p("o2")), det = p("det"), sub = p("sub") / 100, noise = p("noise") / 100;
        const double cut = p("cut"), res = p("res") / 100, fenv = p("fenv") / 100, drv = p("drv") / 100;
        const double glide = p("glide") / 1000, ga = glide > 0 ? 1 - std::exp(-8 / (glide * sr)) : 1;
        const double aAtt = 1 / std::max(1.0, p("aa") * sr), dC = 1 - std::exp(-4 / std::max(1.0, p("ad") * sr)), rC = std::exp(-4 / std::max(1.0, p("ar") * sr));
        const double feC = std::exp(-32 / std::max(1.0, p("fdec") * sr)), sm = 1 - std::exp(-1 / (.012 * sr)), as = p("as") / 100;
        const double volDb = p("vol") + (voice_ ? 0 : p("og")), vol = .28 * std::pow(10, volDb / 20) / std::sqrt((double)U);
        const double dg = 1 + drv * 7, dN = 1 / std::tanh(dg), su = std::sqrt((double)U) + sub, spb = 60 / std::max(30.0, bpm_);
        const long dlN = (long)dlL_.size(), dT = std::min((long)(sr * 2), std::max(1L, std::lround(.75 * spb * sr)));
        const double k2 = 2 - 2 * std::min(.985, res), k1 = std::min(1.414, k2 + .6), dly = p("dly") / 100, rev = p("rev") / 100;
        const double l2v = p("l2v") / 100, l2f = p("l2f") / 100, b2f = p("b2f") / 100, br2n = p("br2n") / 100, gl = p("gl") / 100;
        const bool g16 = voice_ && g16_ != 0, subw = p("subw") >= .5;
        const bool gate = vgate_ || ngate_;
        if (!vgate_ && ngate_) tp_ = tpN_;
        const double kgk = 1 - std::exp(-1000.0 / (10 * sr));   // task NB knob glides
        if (volC_ < 0 || !(volC_ == volC_)) volC_ = vol;
        if (dlyC_ < 0 || !(dlyC_ == dlyC_)) dlyC_ = dly;
        const double ecT = dly > 0 ? 1 : 0;   // the echoes' own level: fades out when Delay goes to 0, before the line is cleared
        if (ecC_ < 0) ecC_ = ecT;
        for (int i = 0; i < n; i++) {
            if (volC_ != vol) { const double d = vol - volC_; volC_ = std::fabs(d) > 1e-9 ? volC_ + kgk * d : vol; }
            if (dlyC_ != dly) { const double d = dly - dlyC_; dlyC_ = std::fabs(d) > 1e-6 ? dlyC_ + kgk * d : dly; }
            if (ecC_ != ecT) { const double d = ecT - ecC_; ecC_ = std::fabs(d) > 1e-6 ? ecC_ + kgk * d : ecT; }
            if ((cnt_++ & 7) == 0) {
                pc_ += (tp_ - pc_) * ga;
                const double pm = pitchMod(sr / 8);
                f_ = dsp::mtof(pc_) * pm; dt1_ = f_ / sr; dt2_ = dt1_ * std::pow(2, o2 / 12);
                if (voice_) {
                    lm_ += (tl_ - lm_) * sm * 8; bm_ += (tb_ - bm_) * sm * 8; brm_ += (tbr_ - brm_) * sm * 8;
                    am_ = 1 - l2v + l2v * lm_; cm_ = l2f * (lm_ - .5) * 4 + b2f * (bm_ - .5) * 4; nm_ = br2n * brm_;
                } else { am_ = 1; cm_ = 0; nm_ = 0; }
                fe_ *= std::pow(feC, 8);
                const double fc = dsp::clamp(cut * std::pow(2, fenv * 6 * fe_ + cm_), 25, sr * .45);
                const double g = std::tan(dsp::PI * fc / sr);
                c1a_ = 1 / (1 + g * (g + k1)); c1b_ = g * c1a_; c1c_ = g * c1b_; c2a_ = 1 / (1 + g * (g + k2)); c2b_ = g * c2a_; c2c_ = g * c2b_;
            }
            if (gate) { if (st_ == 1) { ev_ += aAtt; if (ev_ >= 1) { ev_ = 1; st_ = 2; } } else ev_ += (as - ev_) * dC; }
            else { ev_ *= rC; st_ = 0; }
            double gt = 1;
            beat_ += 1 / (spb * sr);
            if (g16) {
                const double s16 = beat_ * 4; const long s = (long)std::floor(s16); const double fr = s16 - s;
                const bool open = fr < gl && (g16_ == 1 || (s & 3) != 0);
                if (s != st16_) { st16_ = s; if (open && gate) { fe_ = 1; st_ = 1; ev_ = 0; } }
                gg_ += ((open ? 1 : 0) - gg_) * .03; gt = gg_;
            }
            double sL = 0, sR = 0;
            for (int k = 0; k < U; k++) {
                const double sp = U > 1 ? (k / (double)(U - 1) * 2 - 1) : 0, dd = std::pow(2, sp * det / 1200), pan = .5 + sp * .45;
                double p1 = ph1_[k], p2 = ph2_[k];
                const double d1 = dt1_ * dd, d2 = dt2_ * dd * std::pow(2, det * .3 / 1200);
                const double v = oscW(w1_, p1, d1) * (1 - mix) + (mix > 0 ? oscW(w2_, p2, d2) * mix : 0);
                p1 += d1; if (p1 >= 1) p1 -= 1; p2 += d2; if (p2 >= 1) p2 -= 1; ph1_[k] = p1; ph2_[k] = p2;
                sL += v * (1 - pan) * 2; sR += v * pan * 2;
            }
            ps_ += dt1_ * .5; if (ps_ >= 1) ps_ -= 1;
            const double sb = (subw ? (ps_ < .5 ? .8 : -.8) : std::sin(kTau * ps_)) * sub * std::sqrt((double)U);
            ns_ = (ns_ * 1103515245u + 12345u) & 0x7fffffffu;
            const double nz = (ns_ / 1073741824.0 - 1) * (noise + nm_) * .6 * std::sqrt((double)U);
            double xL = sL + sb + nz, xR = sR + sb + nz;
            if (drv > 0) { xL = std::tanh(xL / su * dg) * dN * su; xR = std::tanh(xR / su * dg) * dN * su; }
            for (int c = 0; c < 2; c++) {
                double x = c ? xR : xL;
                for (int s2 = 0; s2 < 2; s2++) {
                    const int j = c * 4 + s2 * 2; const double kk = s2 ? k2 : k1, b1 = s2 ? c2a_ : c1a_, b2 = s2 ? c2b_ : c1b_, b3 = s2 ? c2c_ : c1c_;
                    const double v3 = x - z_[j + 1], v1 = b1 * z_[j] + b2 * v3, v2 = z_[j + 1] + b2 * z_[j] + b3 * v3;
                    z_[j] = 2 * v1 - z_[j]; z_[j + 1] = 2 * v2 - z_[j + 1];
                    x = fty_ == 0 ? v2 : fty_ == 1 ? v1 * kk : x - kk * v1 - v2;
                }
                if (c) xR = x; else xL = x;
            }
            const double amp = ev_ * vel_ * am_ * gt * volC_;
            double yL = xL * amp, yR = xR * amp;
            if (dly > 0 || ecC_ > 0) {
                const long r = (dw_ - dT + dlN) % dlN; const double eL = dlL_[r], eR = dlR_[r];
                dpL_ += (eR - dpL_) * .35; dpR_ += (eL - dpR_) * .35;
                dlL_[dw_] = (float)((yL + yR) * .5 * dlyC_ + dpL_ * .45); dlR_[dw_] = (float)(dpR_ * .45); yL += eL * ecC_; yR += eR * ecC_;
            } else { dlL_[dw_] = 0; dlR_[dw_] = 0; dpL_ = dsp::flush(dpL_ * .999); dpR_ = dsp::flush(dpR_ * .999); }
            dw_ = (dw_ + 1) % dlN;
            if (rev > 0 || revTail_ > 0) {
                const double ri = (yL + yR) * .5 * rev * .25; double oL = 0, oR = 0;
                for (int q = 0; q < 8; q++) {
                    auto& C = cb_[q]; const double o = C.b[C.i];
                    C.f = dsp::flush(o * .7 + C.f * .3); C.b[C.i] = (float)(ri + C.f * .84); C.i = (C.i + 1) % C.b.size();
                    if (q < 4) oL += o; else oR += o;
                }
                for (int q = 0; q < 4; q++) {
                    auto& A = ab_[q]; const double o = A.b[A.i], x = q < 2 ? oL : oR, y = -x + o;
                    A.b[A.i] = (float)(x + o * .5); A.i = (A.i + 1) % A.b.size();
                    if (q < 2) oL = y; else oR = y;
                }
                yL += oL; yR += oR;
                revTail_ = rev > 0 ? (long)(sr * 4) : revTail_ - 1;
            }
            if (!(yL == yL && yR == yR) || std::fabs(yL) > 64 || std::fabs(yR) > 64) { std::memset(z_, 0, sizeof z_); yL = yR = 0; }
            L[i] = (float)yL; R[i] = (float)yR;
        }
        for (double& v : z_) v = dsp::flush(v);
    }

private:
    struct Cor { bool on = false; int onN = 0, unv = 0; double ms = 0, T = 0; int cand = 0, candN = 0; double cs = 0, tOn = 0, out = 0; int oc = 0, chg = 0; };
    struct Comb { std::vector<float> b; size_t i = 0; double f = 0; };
    struct Ap { std::vector<float> b; size_t i = 0; };

    void trig() { st_ = 1; fe_ = 1; }
    // task NP 13: the tracker (mkTrk / trkStep of the app's al-vxs), buffers sized once in reset() for the lowest range
    struct Trk { bool ok = false; int rng = -1, q = 1, maxL = 0, minL = 2, W = 0, hop = 4; double hopMs = 0, sd = 12000, fmin = 85, fmax = 700;
        double a[5] = {0}, b[5] = {0}, s[8] = {0}; std::vector<double> y, d, r; long e = 0, dc = 0, k = 0, n = 0;
        double ss = 0, sdf = 0, px = 0, f = 0, ap = 1, db = -120, hf = 0; };
    static void lpc(double sr, double fc, double Q, double* c) {
        const double w = kTau * fc / sr, co = std::cos(w), si = std::sin(w), al = si / (2 * Q), a0 = 1 + al;
        c[0] = (1 - co) / 2 / a0; c[1] = (1 - co) / a0; c[2] = (1 - co) / 2 / a0; c[3] = -2 * co / a0; c[4] = (1 - al) / a0;
    }
    void trkInit() {
        Trk& T = tk_; const double R[3][2] = {{65, 400}, {85, 700}, {140, 1100}};
        T.rng = rng_; T.fmin = R[rng_][0]; T.fmax = R[rng_][1]; T.hopMs = hopS() * 1000;
        T.q = std::max(1, (int)std::lround(sr_ / 12000)); T.sd = sr_ / T.q;
        const double fc = std::min(4000.0, .4 * sr_ / T.q); lpc(sr_, fc, .5412, T.a); lpc(sr_, fc, 1.3066, T.b);
        T.maxL = std::min((int)T.d.size() - 3, (int)std::ceil(T.sd / T.fmin)); T.minL = std::max(2, (int)std::floor(T.sd / T.fmax)); T.W = T.maxL;
        T.hop = std::max(4, (int)std::lround(T.sd * T.hopMs / 1000));
        std::memset(T.s, 0, sizeof T.s); std::fill(T.y.begin(), T.y.end(), 0.0);
        T.e = T.dc = T.k = T.n = 0; T.ss = T.sdf = T.px = T.f = 0; T.ap = 1; T.db = -120; T.hf = 0; T.ok = true;
    }
    bool trkStep(double x) {
        Trk& T = tk_; double* s = T.s;
        const double y1 = T.a[0] * x + T.a[1] * s[0] + T.a[2] * s[1] - T.a[3] * s[2] - T.a[4] * s[3]; s[1] = s[0]; s[0] = x; s[3] = s[2]; s[2] = y1;
        const double z = T.b[0] * y1 + T.b[1] * s[4] + T.b[2] * s[5] - T.b[3] * s[6] - T.b[4] * s[7]; s[5] = s[4]; s[4] = y1; s[7] = s[6]; s[6] = z;
        for (int k = 0; k < 8; k++) if (s[k] < 1e-30 && s[k] > -1e-30) s[k] = 0;
        T.ss += x * x; const double df = x - T.px; T.sdf += df * df; T.px = x; T.n++;
        if (T.k++ % T.q != 0) return false;
        T.y[T.e & 4095] = z; T.e++; T.dc++;
        if (T.dc < T.hop || T.e <= T.W + T.maxL + 4) return false;
        T.dc = 0;
        // YIN over [e-W-maxL, e)
        const long s0 = T.e - T.W - T.maxL; double run = 0; double* d = T.d.data(); double* r = T.r.data(); d[0] = 1;
        for (int t = 1; t <= T.maxL + 1; t++) { double sum = 0; for (int j = 0; j < T.W; j++) { const double a = T.y[(s0 + j) & 4095] - T.y[(s0 + j + t) & 4095]; sum += a * a; } r[t] = sum; run += sum; d[t] = run > 0 ? sum * t / run : 1; }
        int best = -1;
        for (int t = T.minL; t <= T.maxL; t++) if (d[t] < .15) { while (t + 1 <= T.maxL && d[t + 1] < d[t]) t++; best = t; break; }
        if (best < 0) { double mv = 1e9; for (int t = T.minL; t <= T.maxL; t++) if (d[t] < mv) { mv = d[t]; best = t; } }
        double lag = 0, ap = 1;
        if (best > 1 && best <= T.maxL) {
            const double pp = r[best - 1], qq = r[best], uu = r[best + 1], den = pp - 2 * qq + uu; double sh = den > 0 ? .5 * (pp - uu) / den : 0;
            sh = dsp::clamp(sh, -1, 1); lag = best + sh; ap = d[best];
        }
        const double nn = T.n ? (double)T.n : 1;
        T.f = lag > 0 ? T.sd / lag : 0; T.ap = ap; T.db = 10 * std::log10(T.ss / nn + 1e-12); T.hf = T.sdf / (T.ss + 1e-12) * std::pow(sr_ / 48000, 2);
        T.ss = T.sdf = 0; T.n = 0; return true;
    }
    void trkFrame() {   // the page's Proc.frame(): pitch, voiced, loudness, brightness, breath
        const Trk& T = tk_; const double thr = p("thr");
        const double m = T.f >= T.fmin * .9 && T.f <= T.fmax * 1.1 ? 69 + 12 * std::log2(T.f / 440) : 0;
        const bool vo = m > 0 && T.ap < .25 && T.db > thr;
        tl_ = dsp::clamp((T.db - thr) / 30, 0, 1); tb_ = dsp::clamp((std::log10(T.hf + 1e-6) + 3) / 2.5, 0, 1);
        tbr_ = vo ? dsp::clamp((T.ap - .04) / .2, 0, 1) : 0; m_ = vo ? m : 0; inN_++;
        frame();
        tell(false);
    }
    void tell(bool now) {   // audio thread: never waits (a busy queue drops the line, counted)
        if (track_.empty()) return;
        double note = 0;
        if (vgate_ && c_.on) {
            const double lo = std::lround(p("lo")), hi = std::lround(p("hi"));
            note = std::lround(c_.T) + 12 * std::lround(p("oct"));
            if (hi - lo >= 12) { while (note < lo) note += 12; while (note > hi) note -= 12; }
        }
        if (!now && note == told_ && ++toldN_ < (int)std::lround(.02 / hopS())) return;
        VxsOut& o = vxsq();
        if (!o.m.try_lock()) { o.dropped++; return; }   // (a new note is told with the next frame then)
        if (o.w - o.r < o.q.size()) {
            VxsEv& e = o.q[o.w % o.q.size()]; o.w++;
            std::memset(e.n, 0, sizeof e.n); std::memcpy(e.n, track_.data(), track_.size());
            e.raw = (float)m_; e.out = note > 0 ? (float)c_.out : 0.f; e.note = (float)note; e.db = (float)tk_.db; e.at = steadyNow();
            told_ = note; toldN_ = 0;
        } else o.dropped++;
        o.m.unlock();
    }
    // the latency mode's hop (s), confirmation frames and release (s), as in the app (VXS_LAT)
    double hopS() const { return lat_ == 2 ? .005 : .0025; }
    int conN() const { return lat_ == 0 ? 2 : lat_ == 2 ? 6 : 4; }
    double relS() const { return lat_ == 0 ? .035 : lat_ == 2 ? .1 : .06; }
    // the vxCore snap of the app: the nearest note of the scale, staying on the previous one within 0.5 + hyst semitones
    double snap(double m, double prev) const {
        const int root = (int)std::lround(p("kr"));
        if (root < 0 || !sc_) { if (prev > 0 && std::fabs(m - prev) < .7) return prev; return std::round(m); }
        auto inSc = [&](long k) { const int pc = (int)(((k - root) % 12 + 12) % 12); for (int i = 0; i < sc_->n; i++) if (sc_->pc[i] == pc) return true; return false; };
        const long base = std::lround(m); double best = m, bd = 99;
        for (long k = base - 7; k <= base + 7; k++) if (inSc(k)) { const double dd = std::fabs(k - m); if (dd < bd) { bd = dd; best = (double)k; } }
        if (prev > 0 && best != prev && inSc(std::lround(prev)) && std::fabs(m - prev) < .5 + .2) return prev;
        return best;
    }
    double corFrame(double m, bool vo, double dt) {
        Cor& C = c_; C.chg = 0;
        const double str = p("str") / 100, rt = p("rt") / 1000, hum = p("hum") / 100, vib = p("vib") / 100;
        const int trnN = (int)std::lround(p("trn") / 1000 / dt), oct = (int)std::lround(p("oct"));
        const double lo = std::lround(p("lo")), hi = std::lround(p("hi")), aS = 1 - std::exp(-kTau * 4 * dt);
        if (!vo) { C.onN = 0; if (C.on) { C.unv++; if (C.unv * dt >= relS()) C.on = false; } return C.on ? C.out : -1; }
        C.unv = 0;
        if (!C.on) {
            C.onN++; if (C.onN < conN()) return -1;
            C.on = true; C.ms = m; C.T = snap(m, 0); C.cs = str * (C.T - m); C.tOn = 0; C.cand = 0; C.candN = 0; C.oc = 0; C.chg = 1;
        } else {
            double dl = m - C.ms;
            if (std::fabs(dl) > 9.5) {   // octave guard: a jump of about an octave must last twice the transition
                const long k = std::lround(dl / 12);
                if (k != 0 && std::fabs(dl - 12 * k) < 1.2 && C.oc < std::max(2, 2 * trnN)) { C.oc++; m -= 12 * k; dl = m - C.ms; } else C.oc = 0;
            } else C.oc = 0;
            if (std::fabs(dl) > 1.5) C.ms = m; else C.ms += (m - C.ms) * aS;
            const double c = snap(C.ms, C.T);
            if (c != C.T) {
                if ((int)c == C.cand) C.candN++; else { C.cand = (int)c; C.candN = 1; }
                const int need = std::max(1, trnN) * (std::fmod(std::fabs(c - C.T), 12.0) == 0 ? 2 : 1);
                if (C.candN >= need) { C.T = c; C.cand = 0; C.candN = 0; C.tOn = 0; C.chg = 1; }
            } else { C.cand = 0; C.candN = 0; }
            C.tOn += dt;
        }
        const double vb = dsp::clamp(m - C.ms, -1.5, 1.5), want = C.T + vb * (1 + vib), corr = str * (want - m), tau = rt * (C.tOn > .15 ? 1 + 4 * hum : 1);
        C.cs = tau <= 1e-4 ? corr : C.cs + (corr - C.cs) * (1 - std::exp(-dt / tau));
        double o = m + C.cs + 12 * oct;
        if (hi - lo >= 12) { while (o < lo) o += 12; while (o > hi) o -= 12; }
        C.out = o; return o;
    }
    void frame() {
        voice_ = true;
        const double o = corFrame(m_, m_ > 0, hopS());
        if (o >= 0) {
            tp_ = o;
            if (!vgate_) { vgate_ = true; pc_ = o; vel_ = 1; trig(); } else if (c_.chg && p("leg") < .5) trig();
        } else if (vgate_) vgate_ = false;
    }

    int w1_ = 0, w2_ = 0, fty_ = 0, g16_ = 0, lat_ = 1, rng_ = 1;
    Trk tk_; unsigned long inN_ = 0;   // task NP 13
    std::string track_; double told_ = 0; int toldN_ = 0;   // tell()
    const Scale* sc_ = &kScales[2];
    std::vector<int> held_;
    bool ngate_ = false, vgate_ = false, voice_ = false;
    double m_ = 0, tl_ = 0, tb_ = 0, tbr_ = 0, lm_ = 0, bm_ = 0, brm_ = 0, am_ = 1, cm_ = 0, nm_ = 0;
    double pc_ = 60, tp_ = 60, tpN_ = 60, vel_ = .85, ev_ = 0, fe_ = 0, gg_ = 0, f_ = 440, dt1_ = 0, dt2_ = 0;
    double c1a_ = 0, c1b_ = 0, c1c_ = 0, c2a_ = 0, c2b_ = 0, c2c_ = 0, z_[8] = {0};
    double ph1_[7] = {0}, ph2_[7] = {0}, ps_ = 0, beat_ = 0, dpL_ = 0, dpR_ = 0;
    double volC_ = -1, dlyC_ = -1, ecC_ = -1;   // task NB knob glides (API-44): Level/Output and Delay glide ~10 ms
    uint32_t ns_ = 22222; int st_ = 0; long st16_ = -1, lastF_ = -1, dw_ = 0, revTail_ = 0; unsigned long cnt_ = 0;
    Cor c_;
    std::vector<float> dlL_, dlR_;
    Comb cb_[8]; Ap ab_[4];
};

REGISTER_AL_INSTRUMENT("vxsyn", VxSynth);

// a test hook for inst_check (the voice frames): the corrected pitch of a Sing Synth, -1 when silent or not one
double vxsynVoiceOut(Instrument* I) { auto* v = dynamic_cast<VxSynth*>(I); return v ? v->voiceOut() : -1; }
double vxsynInputFrames(Instrument* I) { auto* v = dynamic_cast<VxSynth*>(I); return v ? (double)v->inputFrames() : -1; }   // task NP 13

}  // namespace inst
}  // namespace al
