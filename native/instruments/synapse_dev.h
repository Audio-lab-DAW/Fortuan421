// Synapse ('snps'), tasks RV-E1 and RV-U1 (19 Dec 2026): the second neural device, RAVE style. Sound in, a trained network
// squeezes it into a few numbers per 256 samples and rebuilds it as the sound it was trained on (drums, Proxima Centauri,
// Quasar). No pitch tracker: it works on drums, noise and chords. The network is ours (tools/synapse-lab, written from the
// RAVE and BRAVE papers; their code is CC BY-NC and was not used), trained on 421Thalamus's own device renders. Exact form:
// docs/synapse-dsp.md; plan docs/cortex-plan.md sections 5 and 7.
//
// This is the device's core, shared by the effect (native/engine/core/dev_synapse.h, 'snps' in an audio track's chain) and
// the instrument (synapse.cpp, a monitored track's input, like Cortex in audio mode). Mono in, mono out.
// Controls: Input (gain into the network), Shape 1 to 4 (move the four strongest latent directions, in standard deviations),
// Width (how far the sound may stray from the model's average: 0 % = always the average, 200 % = exaggerated), Noise (the
// noise layer), Gate (below it the input counts as silence; -100 = off), Mix (against the dry input, delayed by the same
// latency), Level.
//
// Real-time rules: models are parsed and their stream is made on the control side (setModel), handed over by an atomic
// pointer from a pool kept for the device's life; the audio thread never allocates, locks or touches a file. The network runs on the audio thread: measured cost
// (docs/synapse-engine.md) is a few % of one core for the standard model, so the plan's separate inference thread is not
// needed (it would only add a buffer of delay). 1 s of silence in (and quiet out): the stream stops, cost about zero; it
// wakes on the first non-zero sample. At rates other than 48 kHz the input is resampled linearly to 48 kHz and back.
#pragma once
#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include "synapse_nn.h"

namespace al {
namespace snps {

struct Par { double in = 0, s[4] = {0, 0, 0, 0}, width = 1, noise = 0, mix = 1, level = 0, gate = -100; };

class Device {
public:
    static constexpr int kDrN = 64;
    Device() { setModel("proxima"); }
    ~Device() { for (Slot* s : pool_) delete s; }
    // ---- control side ----
    void prepare(double sr) {
        sr_ = sr > 0 ? sr : 48000; step_ = 48000.0 / sr_;
        L_ = (int)std::ceil(kLatency / step_) + (step_ == 1.0 ? 0 : 2);
        if (dry_.size() != (size_t)kDry) dry_.assign((size_t)kDry, 0.f);
        stop();
    }
    static int latencyAt(double sr) { const double st = 48000.0 / (sr > 0 ? sr : 48000); return (int)std::ceil(kLatency / st) + (st == 1.0 ? 0 : 2); }
    int latency() const { return L_; }
    // name: a built-in id, a path, or an id under AL_SYNAPSE_DIR; "none" = no model (silence at Mix 100 %). Control side: the
    // model and its stream are made here (once per name and device) and kept in the pool for the device's life.
    void setModel(const std::string& name) {
        Slot* s = find(name);
        if (!s) {
            std::string e; auto m = model(name, e);
            s = new Slot(); s->name = name; s->m = m; s->err = e; s->s.make(m.get()); pool_.push_back(s);
        }
        use(s);
    }
    // every built-in model ready in the pool, so selectRT can switch without allocating (the effect's settings may arrive on
    // the audio thread)
    void preloadBuiltins() {
        pool_.reserve(pool_.size() + 16);
        for (const SnpsBuiltinEntry* b = builtinTable(); b->id; b++) if (!find(b->id)) {
            std::string e; auto m = model(b->id, e); Slot* s = new Slot(); s->name = b->id; s->m = m; s->err = e; s->s.make(m.get()); pool_.push_back(s);
        }
    }
    // audio-thread safe: a model already in the pool (false: not there; the next scene load makes it)
    bool selectRT(const std::string& name) { Slot* s = find(name); if (!s) { status_ = -1; publishStatus(); return false; } use(s); return true; }
    void setPar(const Par& p) { par_ = p; }   // plain numbers; the caller owns the thread rules (both callers set them between blocks)
    int status() const { return status_; }
    const std::string& error() const { return err_; }
    bool running() const { return on_; }
    int drRead(float* o, uint32_t& seq) const {
        const uint32_t s = drSeq_.load(std::memory_order_acquire);
        if (s == 0) return 0;
        seq = s; for (int k = 0; k < kDrN; k++) o[k] = drV_[k]; return kDrN;
    }
    void stop() { on_ = false; zeroRun_ = 0; quiet_ = 0; outPos_ = kR; gateG_ = 0; env_ = 0; lastY_ = prevY_ = 0; rsPrev_ = 0; rsPos_ = 0; repAt_ = 0;
        if (!dry_.empty()) std::memset(dry_.data(), 0, sizeof(float) * dry_.size()); }

    // ---- audio thread: x in, y out (may be the same array), n samples ----
    void run(const float* x, float* y, int n) {
        Slot* nx = next_.exchange(nullptr, std::memory_order_acq_rel);
        if (nx && nx != cur_) { cur_ = nx; on_ = false; }
        { bool sil = true; for (int i = 0; i < n && sil; i++) sil = std::fabs(x[i]) < 1e-6f; if (sil) zeroRun_ += n; else zeroRun_ = 0; }
        Stream* S = cur_ ? &cur_->s : nullptr;
        const bool ready = S && S->M;
        const double gin = dbg(par_.in), lv = dbg(par_.level), m = par_.mix;
        Controls k; for (int j = 0; j < 4; j++) k.shape[j] = (float)par_.s[j]; k.width = (float)par_.width; k.noise = (float)dbg(par_.noise);
        const double gate = par_.gate <= -99.9 ? 0.0 : dbg(par_.gate);
        double eIn = 0, eOut = 0;
        for (int i = 0; i < n; i++) {
            const float raw = x[i];
            dry_[inCnt_ & (kDry - 1)] = raw; inCnt_++;
            const long long d = inCnt_ - 1 - L_; const float dry = d >= 0 ? dry_[d & (kDry - 1)] : 0.f;
            float v = 0.f;
            if (!on_ && ready && raw != 0.f) {   // wake on the first sound: the stream starts at this sample
                on_ = true; S->reset(); rsPos_ = 0; rsPrev_ = 0; outPos_ = kR; gateG_ = 0; env_ = 0; quiet_ = 0; lastY_ = prevY_ = 0; }
            if (on_) {
                const float xin = (float)(raw * gin); eIn += (double)xin * xin;
                if (step_ == 1.0) v = tick(*S, xin, k, gate);
                else {   // linear resampling to 48 kHz and back: the model's clock runs step_ samples per host sample
                    rsPos_ += step_; float last = lastY_;
                    while (rsPos_ >= 1.0) { rsPos_ -= 1.0; const double f = 1.0 - rsPos_ / step_;
                        const float xi = (float)(rsPrev_ + (xin - rsPrev_) * std::min(1.0, std::max(0.0, f)));
                        prevY_ = last; last = tick(*S, xi, k, gate); }
                    lastY_ = last; rsPrev_ = xin;
                    v = (float)(prevY_ + (last - prevY_) * (1.0 - rsPos_ / step_));
                }
                eOut += (double)v * v;
            }
            const float o = (float)(v * lv * m + dry * (1 - m)); y[i] = std::isfinite(o) ? o : 0.f;
        }
        if (!on_) return;
        lastIn_ = eIn / n; lastOut_ = eOut / n;
        if (eOut / n > 1e-7) quiet_ = 0; else quiet_ += n;
        if (zeroRun_ > (long long)sr_ && quiet_ > (long long)(0.1 * sr_)) { on_ = false; publish(nullptr); return; }   // idle: no cost
        repAt_ += n;
        if (repAt_ >= sr_ / 30) { repAt_ = 0; publish(S); }   // the report: at most 30 a second
    }

private:
    struct Slot { std::string name, err; std::shared_ptr<const Model> m; Stream s; };
    Slot* find(const std::string& name) const { for (Slot* s : pool_) if (s->name == name) return s; return nullptr; }
    void use(Slot* s) {
        status_ = s->m ? 1 : (s->err.empty() ? 0 : -1); err_ = s->err;
        if (!cur_) cur_ = s; else next_.store(s, std::memory_order_release);
        publishStatus();
    }
    static constexpr int kDry = 65536;
    static double dbg(double db) { return db <= -99.9 ? 0.0 : std::pow(10.0, db / 20.0); }
    static double db(double e) { return e > 1e-20 ? 10 * std::log10(e) : -100; }
    float tick(Stream& S, float x, const Controls& k, double gate) {
        if (S.push(x)) { S.decode(k); outPos_ = 0; }
        if (gate > 0) {   // Gate: the input's envelope (instant attack, about 100 ms fall); the output follows in about 10 ms
            env_ = std::max((double)std::fabs(x), env_ * 0.99979);
            gateG_ += ((env_ >= gate ? 1.0 : 0.0) - gateG_) * 0.0021;
        } else gateG_ = 1;
        const float v = outPos_ < kR ? S.out[outPos_++] : 0.f;
        return (float)(v * gateG_);
    }
    void publishStatus() { drV_[0] = 1; drV_[1] = (float)status_; drSeq_.fetch_add(1, std::memory_order_release); }
    // the display report (docs/synapse-engine.md): 64 numbers, at most 30 a second, nothing while idle
    void publish(const Stream* S) {
        float* o = drV_;
        o[0] = 1; o[1] = (float)status_; o[2] = (float)db(lastIn_); o[3] = (float)db(lastOut_);
        o[4] = (float)(1000.0 * L_ / sr_);
        const Model* M = S ? S->M : (cur_ ? cur_->s.M : nullptr);
        o[5] = M ? (float)M->z : 0.f; o[6] = M && M->light ? 1.f : 0.f; o[7] = S && on_ ? 1.f : 0.f;
        for (int j = 0; j < 8; j++) o[8 + j] = S && on_ ? S->zPca[j] : 0.f;
        for (int b = 0; b < kM; b++) o[16 + b] = S && on_ ? (float)db((double)S->bandLv[b] * S->bandLv[b]) : -100.f;
        for (int i = 32; i < kDrN; i++) o[i] = 0;
        drSeq_.fetch_add(1, std::memory_order_release);
    }

    Par par_;
    bool on_ = false;
    std::string err_; int status_ = 0, L_ = kLatency, outPos_ = kR;
    std::vector<Slot*> pool_; Slot* cur_ = nullptr; std::atomic<Slot*> next_{nullptr};   // pool_: control side; cur_: the audio thread's
    std::vector<float> dry_; long long inCnt_ = 0, zeroRun_ = 0, quiet_ = 0;
    double sr_ = 48000, step_ = 1, rsPos_ = 0, gateG_ = 0, env_ = 0, lastIn_ = 0, lastOut_ = 0, repAt_ = 0;
    float rsPrev_ = 0, lastY_ = 0, prevY_ = 0;
    float drV_[kDrN] = {}; std::atomic<uint32_t> drSeq_{0};
};

}  // namespace snps
}  // namespace al
