// Script instrument (preset "xsi"), native (task NP 20, lane V, 5 Dec): task XT-EX10's script instruments ("kind instrument"
// in a device file's script, the small language of docs/script-language.md) in 421Brain. The page plays such an instrument
// with a worklet running JavaScript its own compiler wrote (xtSiHost); this engine runs no user text and no JavaScript: the
// page compiles the same script (its xtScLex and xtScParser, then its block 'task NP 20', npXsiGen) into the numbers of the
// stack machine of task NP 19 (engine/core/xs_prog.h, marked "inst":1, op 44 reads the note's values), and this file checks
// them (Prog::verify) and runs them, voice by voice, as xtSiHost does:
//   - the object from the page: preset "xsi", "c" the program as JSON text {nv, np, k, i (the note: section), b, s, inst:1,
//     mono (the script never sets out1: out1 = out0), voices 1..16, tail 0.01..8 s,
//     pn the knobs' ids}, "_k0".."_k15" the knob values (numbers,
//     so a knob turn takes the live 'params' path; an automation lane names a knob by its id, "pn" in the program), "_rs" the
//     Reset safety count, "xi" the page's preset key (not read);
//   - a key down starts a voice on its frame: its variables and its memory (16384 floats) at 0, then note:; when the
//     instrument already sounds `voices` voices, one is faded out in 10 ms (a released one first, else the oldest); a pool of
//     voices + 4 (the oldest is dropped when it is full);
//   - every 128 frames block: runs for every voice (a voice that starts inside a block runs it when it starts), the knobs
//     follow at 0.3 a block (a whole project's values are set at once, settle()); every frame sample: runs for every voice
//     with freq, pitch, vel, gate, age, rel; outputs above 8 are clamped; a broken number (NaN, infinity) is left out and the
//     voice ends at the end of the block; a key up starts the release (gate 0, rel counts, the voice ends after `tail`
//     seconds, its last 10 ms fade out); all notes off releases in 30 ms;
//   - a block that takes more than 1.5 times its own duration counts a strike, 6 strikes and the instrument is switched off
//     until Reset safety; noise() is a seeded xorshift (exports are equal twice; the page's is Math.random);
//   - the safety stage (engine/core/xu_safety.h, XT_SG) ALWAYS runs on the sum, as al-xtsg does on the page.
// Pitch bend and the mod wheel are not applied (the page's script instruments do not read them either).
// Close in sound, not bit for bit (streamline N1). Written for Fortuan 4:2:1; no third-party code.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include "../engine/core/xs_prog.h"
#include "../engine/core/xu_safety.h"
#include "instrument.h"
#include "../engine/core/np_sg_out.h"   // task NP 21: the frame's read-outs (safety, cost, voices, scope) go to the page

namespace al {
namespace inst {

namespace {

class XsInst : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override { static const std::vector<ParamInfo> none; return none; }
    void prepare(double sampleRate) override { Instrument::prepare(sampleRate); sg_.prepare(sampleRate); sg_.reset(); vm_.sr = sampleRate; rep_.prepare(sampleRate); }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "sid") { rep_.setId(v); return; }   // task NP 21
        if (key != "c" || v == cs_) return;
        cs_ = v; P_.parse(v); if (!P_.inst) P_.ok = false;
        JValue g; std::string err; NV_ = 8; tail_ = .3;
        if (parseJson(v, g, err) && g.t == JValue::Object) {
            NV_ = (int)std::max(1.0, std::min(16.0, std::floor(g["voices"].num(8))));
            tail_ = std::max(.01, std::min(8.0, g["tail"].num(.3)));
            pn_.clear(); if (g["pn"].t == JValue::Array) for (const JValue& e : g["pn"].a) pn_.push_back(e.str());
        }
        const int pool = NV_ + 4;
        V_.assign(pool, std::vector<double>(std::max(1, P_.nv), 0.0));
        M_.assign(pool, std::vector<float>(xs::MEMI, 0.f));
        reset();
    }
    // per-instrument numbers: hit counts for the checks
    long nanCount() const { return nan_; }

protected:
    struct Voice { int k = 0, pitch = 60, gt = 1; double fq = 440, vl = .8, ag = 0, rl = 0, tl = .3; long born = 0; bool dying = false, bad = false; };

    void setExtra(const std::string& key, double v) override {
        if (key.size() >= 3 && key[0] == '_' && key[1] == 'k' && key[2] >= '0' && key[2] <= '9') {   // the page's knob i
            const int j = std::atoi(key.c_str() + 2);
            if (j >= 0 && j < 16 && std::isfinite(v)) tgt_[j] = v;
        } else if (key == "_tp") {   // task NP 21: the page draws this instrument's display
            rep_.setTap(v > 0);
        } else if (key == "_rs") {   // Reset safety: the instrument and its safety stage sound again
            if (v != rs_) { rs_ = v; sg_.reset(); byp_ = false; strk_ = 0; nan_ = 0; vs_.clear(); rebuild(); }
        } else {                     // an automation lane names the knob by the script's own id (param lines; never "_...")
            for (size_t j = 0; j < pn_.size() && j < 16; j++) if (pn_[j] == key) { if (std::isfinite(v)) tgt_[j] = v; return; }
        }
    }
    void settle() override { for (int j = 0; j < 16; j++) cur_[j] = tgt_[j]; }
    void reset() override { vs_.clear(); rebuild(); ph_ = 0; blkT_ = 0; }

    void onNoteOn(int pitch, double vel) override {
        if (!P_.ok || byp_ || V_.empty()) return;
        int act = 0; for (const Voice& v : vs_) if (!v.dying) act++;
        while (act >= NV_) {   // the page's choice: a released voice first, else the oldest
            Voice* b = nullptr;
            for (Voice& v : vs_) {
                if (v.dying) continue;
                if (!b || (v.gt == 0 && b->gt != 0) || ((v.gt == 0) == (b->gt == 0) && v.born < b->born)) b = &v;
            }
            if (!b) break;
            b->dying = true; b->gt = 0; b->rl = 0; b->tl = .01; act--;
        }
        if (free_.empty()) {
            size_t o = 0; for (size_t i = 1; i < vs_.size(); i++) if (vs_[i].born < vs_[o].born) o = i;
            free_.push_back(vs_[o].k); vs_.erase(vs_.begin() + (long)o);
        }
        Voice v; v.k = free_.back(); free_.pop_back();
        v.pitch = pitch; v.fq = 440 * std::pow(2.0, (pitch - 69) / 12.0); v.vl = std::max(0.0, std::min(1.5, vel));
        v.tl = tail_; v.born = ++seq_;
        std::fill(V_[v.k].begin(), V_[v.k].end(), 0.0); std::fill(M_[v.k].begin(), M_[v.k].end(), 0.f);
        run(v, P_.sec[0]);                       // note:
        if (ph_ != 0) run(v, P_.sec[1]);         // a voice that starts inside a block runs block: now (at 0 the block start does)
        vs_.push_back(v);
    }
    void onNoteOff(int pitch) override {
        Voice* b = nullptr;
        for (Voice& v : vs_) if (v.pitch == pitch && v.gt == 1 && !v.dying && (!b || v.born < b->born)) b = &v;
        if (b) { b->gt = 0; b->rl = 0; b->tl = tail_; }
    }
    void onAllOff() override { for (Voice& v : vs_) if (v.gt == 1) { v.gt = 0; v.rl = 0; v.tl = .03; } }

    void renderSpan(float* L, float* R, int n) override {
        const auto t0 = std::chrono::steady_clock::now();
        const double dt = 1 / sampleRate();
        for (int i = 0; i < n; i++) {
            double o0 = 0, o1 = 0;
            if (P_.ok && !byp_) {
                if (ph_ == 0) {   // a block starts: the knobs follow, block: for every voice
                    for (int j = 0; j < P_.np && j < 16; j++) cur_[j] += (tgt_[j] - cur_[j]) * .3;
                    for (Voice& v : vs_) run(v, P_.sec[1]);
                }
                for (Voice& v : vs_) {
                    vm_.out0 = 0; vm_.out1 = 0;
                    run(v, P_.sec[2]);
                    double a = vm_.out0, b = P_.mono ? vm_.out0 : vm_.out1;
                    if (a - a == 0 && b - b == 0) {
                        double gg = 1;
                        if (v.gt == 0) { const double r = v.tl - v.rl; gg = r <= 0 ? 0 : r < .01 ? r * 100 : 1; }
                        o0 += (a > 8 ? 8 : a < -8 ? -8 : a) * gg; o1 += (b > 8 ? 8 : b < -8 ? -8 : b) * gg;
                    } else { v.bad = true; nan_++; }
                    v.ag += dt; if (v.gt == 0) v.rl += dt;
                }
            }
            L[i] = (float)o0; R[i] = (float)o1;
            if (++ph_ >= 128) { ph_ = 0; endBlock(t0, i + 1 == n); }
        }
        const double spent = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        blkT_ += spent - counted_; counted_ = 0;
        sg_.run(L, R, n);
        rep_.spent(spent, n); rep_.run(L, R, n, sg_, nan_, byp_, (int)vs_.size());   // task NP 21
    }

private:
    xs::Prog P_;
    std::string cs_;
    std::vector<std::string> pn_;   // the knobs' ids (the script's param lines), for automation lanes
    int NV_ = 8; double tail_ = .3;
    std::vector<std::vector<double>> V_;
    std::vector<std::vector<float>> M_;
    std::vector<Voice> vs_;
    std::vector<int> free_;
    double tgt_[16] = {0}, cur_[16] = {0}, iv_[6] = {0};
    xs::Vm vm_;
    xu::Safety sg_;
    npsg::Reporter rep_;   // task NP 21
    long seq_ = 0, nan_ = 0;
    int ph_ = 0;
    double rs_ = 0, strk_ = 0, blkT_ = 0, counted_ = 0;
    bool byp_ = false;

    void rebuild() { free_.clear(); for (int i = (int)V_.size() - 1; i >= 0; i--) free_.push_back(i); }
    void run(Voice& v, const std::vector<int>& sec) {
        if (sec.empty()) return;
        iv_[0] = v.fq; iv_[1] = v.pitch; iv_[2] = v.vl; iv_[3] = v.gt; iv_[4] = v.ag; iv_[5] = v.rl;
        vm_.V = V_[v.k].data(); vm_.Pp = cur_; vm_.M = M_[v.k].data(); vm_.mask = xs::MEMI - 1; vm_.iv = iv_;
        vm_.exec(sec, P_.k.data());
    }
    // the end of a 128-frame block: voices that broke or finished their release end; the watchdog
    void endBlock(std::chrono::steady_clock::time_point t0, bool last) {
        for (size_t j = vs_.size(); j-- > 0;) {
            const Voice& v = vs_[j];
            if (v.bad || (v.gt == 0 && v.rl >= v.tl)) { free_.push_back(v.k); vs_.erase(vs_.begin() + (long)j); }
        }
        // the time this block took (the spans before this one, and this span so far)
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const double took = blkT_ + now - counted_;
        counted_ = now; blkT_ = 0;
        if (took > 1.5 * 128 / sampleRate()) { strk_ += 1; if (strk_ >= 6) { byp_ = true; vs_.clear(); rebuild(); } }
        else if (strk_ > 0) strk_ -= .02;
        (void)last;
    }
};

}  // namespace

REGISTER_AL_INSTRUMENT("xsi", XsInst);

}  // namespace inst
}  // namespace al
