// Acid (preset "acid", the app's 303-style line), native (task NB2; v2 task NB, lane L's SND-7 of v0.473). Written fresh,
// close to the app's in character: one oscillator (saw, square or triangle: text "wave") plus an optional sine an octave
// down (Sub), into a diode-style ladder: four one-pole (TPT) stages, the drive (Dist) inside the loop as a tanh on the
// input minus the feedback from the 4th stage, the output tapped after the 3rd (18 dB/oct), feedback 3.9 x (1 - e^-dB/12)
// from Resonance 0..30 dB, a soft tanh after. Each note the filter jumps to Cutoff x 2^(Env x 5 octaves) and falls back
// to Cutoff with time Decay / 3; an accent (velocity above .88) opens it further by Accent %, falls with Decay x Accent
// decay %, rings 15 % more and plays louder; accents in a row open it further each time (the accent capacitor: up to
// 1.5 octaves more, emptying with 0.35 s). Tracking 0..100 % makes high notes brighter (cutoff x (f/110)^trk); Soft
// attack adds 0..30 ms to the 3 ms attack. A note that starts while the one before still sounds (or within 12 ms of its
// end) slides to its pitch in Slide seconds and does not restart the amp.
// Cutoff, Resonance, Dist and Level glide on the sounding note (task NB, lane L's H20 list: one-pole, about 5 ms);
// Env mod, Decay, Accent, Accent decay, Tracking, Soft attack, Sub and Slide reach the next note.
// Mono. Runs at twice the rate (the drive and the resonance stay clean) and comes down through a halfband.
// Licences: no third-party code.
#include <cmath>
#include "inst_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {

class Acid : public Instrument {
public:
    Acid() { held_.reserve(64); }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"cut", "Cutoff", "Hz", 60, 8000, 380}, {"res", "Resonance", "", 0, 30, 18}, {"env", "Env mod", "%", 0, 100, 70},
            {"dec", "Decay", "s", .03, 1.5, .18}, {"acc", "Accent", "%", 0, 100, 60}, {"slide", "Slide", "s", .01, .3, .06},
            {"dist", "Dist", "%", 0, 100, 30}, {"gain", "Level", "x%", 0, 1, .35},
            {"ad", "Accent decay", "%", 10, 150, 62}, {"trk", "Tracking", "%", 0, 100, 0}, {"sa", "Soft attack", "ms", 0, 30, 0},
            {"sub", "Sub", "%", 0, 100, 0}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "wave") wave_ = v == "square" ? dsp::Osc::Square : v == "triangle" ? dsp::Osc::Triangle : dsp::Osc::Saw;
    }
    int latency() const override { return 20; }

protected:
    void reset() override {
        const double fs = 2 * sr_;
        cutS_.init(5, fs); cutS_.snap(p("cut")); resS_.init(5, fs); resS_.snap(p("res"));
        distS_.init(5, fs); distS_.snap(p("dist")); gainS_.init(5, fs); gainS_.snap(p("gain"));
        on_ = false; held_.clear(); hb_.reset(); amp_ = 0; ladReset(); acT_ = -1; acC_ = 0; clk_ = 0; }
    void onNoteOn(int pitch, double vel) override {
        const double fs = 2 * sr_;
        const bool acc = vel > .88;
        const bool slide = on_ && (!held_.empty() || sinceOff_ < (long)(.012 * fs));
        held_.erase(std::remove(held_.begin(), held_.end(), pitch), held_.end());
        if (held_.size() < 64) held_.push_back(pitch);
        const double f = dsp::mtof(pitch);
        if (slide) {
            glideC_ = std::exp(-1.0 / (std::max(.001, p("slide")) / 3 * fs));   // most of the way in Slide seconds
        } else {
            freq_ = f; glideC_ = 0; osc_.ph = 0; osc_.tri = 0; subPh_ = 0;
            ladReset(); amp_ = 0;
        }
        target_ = f;
        on_ = true; rel_ = false; sinceOff_ = 0;
        // the accent capacitor: accents close together open the filter further (empties with 0.35 s, gone after 3 s)
        const double dt = acT_ < 0 ? 1e9 : (double)(clk_ - acT_) / fs;
        if (dt > 3) acC_ = 0; else acC_ *= std::exp(-dt / .35);
        acT_ = clk_;
        double acv = 0;
        if (acc) { acC_ += 1; acv = std::min(1.5, (acC_ - 1) * .55); }
        trkM_ = std::pow(f / 110.0, p("trk") / 100);
        const double ea = 1 + (acc ? p("acc") / 100 : 0);
        fcStart_ = std::min(18000.0, cutS_.v * std::pow(2.0, p("env") / 100 * 5 * ea + acv) * trkM_) / trkM_;
        fcNow_ = fcStart_;
        fcC_ = std::exp(-1.0 / ((acc ? std::max(.01, p("dec") * p("ad") / 100) : p("dec") / 3) * fs));
        accR_ = acc ? 1.15 : 1;
        dk_ = 3.9 * (1 - std::exp(-resS_.v * accR_ / 12));
        dd_ = 1 + distS_.v / 100 * 3; distNow_ = distS_.v;
        levK_ = (acc ? 1.35 : .85) * vel * .7;
        levT_ = gainS_.v * levK_;
        subG_ = p("sub") / 100 * .8;
        attackStep_ = 1.0 / ((.003 + p("sa") / 1000) * fs);
        if (!slide) amp_ = 0;
        coef_ = 0;
    }
    void onNoteOff(int pitch) override {
        const bool cur = !held_.empty() && held_.back() == pitch;
        held_.erase(std::remove(held_.begin(), held_.end(), pitch), held_.end());
        if (!on_) return;
        if (held_.empty()) { rel_ = true; relStep_ = std::max(amp_, 1e-9) / (.018 * 2 * sr_); }
        else if (cur) {   // back to the note still held: slide to it
            target_ = dsp::mtof(held_.back());
            glideC_ = std::exp(-1.0 / (std::max(.001, p("slide")) / 3 * 2 * sr_));
        }
    }
    void onAllOff() override { held_.clear(); if (on_) { rel_ = true; relStep_ = std::max(amp_, 1e-9) / (.005 * 2 * sr_); } }
    void renderSpan(float* L, float* R, int n) override {
        const double fs = 2 * sr_;
        for (int i = 0; i < n; i++) {
            for (int o = 0; o < 2; o++) {
                double y = 0;
                const double cut = cutS_.tick(), res = resS_.tick(), dist = distS_.tick(), gain = gainS_.tick();
                const double pm = pitchMod(fs);   // bend and vibrato (alengine 0.19)
                if (on_) {
                    cutNow_ = cut; levT_ = gain * levK_;
                    if ((coef_ & 7) == 0) {   // the knobs that glide: Resonance and Dist on the coefficient grid
                        dk_ = 3.9 * (1 - std::exp(-res * accR_ / 12));
                        if (std::fabs(dist - distNow_) > 1e-9) { distNow_ = dist; dd_ = 1 + dist / 100 * 3; }
                    }
                    if (glideC_ > 0) { freq_ = target_ + (freq_ - target_) * glideC_; if (std::fabs(freq_ - target_) < 1e-4) { freq_ = target_; glideC_ = 0; } }
                    fcNow_ = p_cut() + (fcNow_ - p_cut()) * fcC_;
                    if ((coef_++ & 7) == 0) {
                        const double fc = std::min(fcNow_ * trkM_, .45 * fs), gg = std::tan(M_PI * fc / fs);
                        dG_ = gg / (1 + gg); const KeyGlide* kg = keyGlide(); const double f = kg ? kg->stepHz(freq_, target_) : freq_;
                        osc_.setFreq(f * pm, fs); subInc_ = f * pm * .5 / fs;
                    }
                    double x = osc_.tick(wave_);
                    if (subG_ > 0) { x += subG_ * std::sin(2 * M_PI * subPh_); subPh_ += subInc_; subPh_ -= std::floor(subPh_); }
                    x = ladder(x);
                    if (rel_) { amp_ -= relStep_; if (amp_ <= 0) { amp_ = 0; on_ = false; } }
                    else if (amp_ < levT_) amp_ = std::min(levT_, amp_ + levT_ * attackStep_);
                    else amp_ = levT_ + (amp_ - levT_) * .998;   // a new level (a slide, Level turned down), without a step
                    y = x * amp_;
                } else sinceOff_++;
                if (rel_ && on_) sinceOff_++;
                hb_.push(y); clk_++;
            }
            L[i] = R[i] = (float)dsp::flush(hb_.out());
        }
    }

private:
    // the ladder: four TPT one-poles, tanh(drive x (in - k x 4th stage)), output after the 3rd
    void ladReset() { s1_ = s2_ = s3_ = s4_ = dy_ = 0; }
    double ladder(double x) {
        const double u = std::tanh(dd_ * (x - dk_ * dy_));
        double w = (u - s1_) * dG_, y = w + s1_; s1_ = dsp::flush(y + w);
        w = (y - s2_) * dG_; y = w + s2_; s2_ = dsp::flush(y + w);
        w = (y - s3_) * dG_; const double y3 = w + s3_; s3_ = dsp::flush(y3 + w);
        w = (y3 - s4_) * dG_; dy_ = w + s4_; s4_ = dsp::flush(dy_ + w);
        return std::tanh(y3 * (1 + dk_ * .3) * 1.7);
    }
    double s1_ = 0, s2_ = 0, s3_ = 0, s4_ = 0, dy_ = 0, dG_ = .1, dk_ = 0, dd_ = 1, trkM_ = 1, subG_ = 0, subPh_ = 0, subInc_ = 0, acC_ = 0;
    long long clk_ = 0, acT_ = -1;
    double p_cut() const { return cutNow_; }
    void settle() override { cutS_.snap(p("cut")); resS_.snap(p("res")); distS_.snap(p("dist")); gainS_.snap(p("gain")); }
    void changed(const std::string& key) override {
        if (key == "cut") cutS_.t = p("cut"); else if (key == "res") resS_.t = p("res");
        else if (key == "dist") distS_.t = p("dist"); else if (key == "gain") gainS_.t = p("gain");
    }
    dsp::Smooth cutS_, resS_, distS_, gainS_;
    double accR_ = 1, levK_ = 0, distNow_ = -1;
    dsp::Osc osc_;
    dsp::Osc::Wave wave_ = dsp::Osc::Saw;
    dsp::Halfband2x hb_;
    std::vector<int> held_;
    bool on_ = false, rel_ = false;
    long sinceOff_ = 1L << 30;
    unsigned coef_ = 0;
    double freq_ = 110, target_ = 110, glideC_ = 0, fcStart_ = 1000, fcNow_ = 1000, fcC_ = 0;
    double amp_ = 0, levT_ = 0, attackStep_ = 0, relStep_ = 0, cutNow_ = 380;
};

REGISTER_AL_INSTRUMENT("acid", Acid);

}  // namespace inst
}  // namespace al
