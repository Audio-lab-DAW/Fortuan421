// SPDX-License-Identifier: GPL-3.0-or-later
// Electrum ('etrum', 26 Dec 2026, Ilja's pick O2 "Melt any two instruments", its own device): a container with two places, A and B. Any of
// the app's own instruments stands in each, with all its settings, and one dial, Melt, turns one into the other. Electrum is the
// metal of the first coins, gold and silver melted together.
//
//   Melt     the four ways of Rosetta (meldo.cpp), here between two finished sounds:
//            fade    one goes as the other comes, equally loud on the way
//            split   low tones from A, high ones from B; Melt moves the border
//            start   A begins and B goes on: short keys play A alone, held ones pass over to B, note by note
//            open    B sounds only as loud as A is at that moment
//   Harder, Longer  how hard the last key was hit and how long keys are held move Melt
//   a1 a2 b1 b2     the two main dials of the instrument in each place (0 to 100 % of that dial's way), so they can be automated
//
// The object of the song: {preset:"etrum", melt, way, ..., a:{preset:"venom", ...}, b:{...}, am:[{k,lo,hi,log} x2], bm:[...]}. The scene
// hands the numbers of a place over flat, "a.cut" (model/scene.h etrumInst), so a dial inside a place is heard at once.
//
// Everything the container does itself runs on its own count of samples: the same bits at every block size.
#include <array>
#include <cstring>
#include <memory>
#include "../dsp/al_dsp.h"
#include "../engine/core/params.h"
#include "instrument.h"

namespace al {
namespace inst {
namespace {

constexpr int STEP = 16, WAYS = 4, LATE = 8192, WAIT = 64;
enum Way { Fade, Split, Start, Open };

inline double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// two state-variable stages: 24 dB an octave, no jump while the border moves
struct Slope {
    double a[2] = {}, b[2] = {};
    double tick(double x, double g, bool high) {
        const double k = 1.41421356237, d = 1 / (1 + g * (g + k));
        for (int i = 0; i < 2; i++) { const double v3 = x - b[i], v1 = d * (a[i] + g * v3), v2 = b[i] + g * v1; a[i] = dsp::flush(2 * v1 - a[i]); b[i] = dsp::flush(2 * v2 - b[i]); x = high ? x - k * v1 - v2 : v2; }
        return x;
    }
    void reset() { a[0] = a[1] = b[0] = b[1] = 0; }
};
// a number that goes to its target in straight pieces of STEP samples
struct Line { double v = 0, d = 0; void to(double t) { d = (t - v) / STEP; } void put(double t) { v = t; d = 0; } double tick() { return v += d; } };

class Electrum : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {{"melt", "Melt", "%", 0, 100, 50}, {"hard", "Harder", "%", -100, 100, 0}, {"long", "Longer", "%", -100, 100, 0}, {"after", "Takes", "s", .02, 20, 1},
            {"a1", "A first", "%", 0, 100, 50}, {"a2", "A second", "%", 0, 100, 50}, {"alev", "A level", "dB", -36, 12, 0}, {"apan", "A pan", "%", -100, 100, 0}, {"aoct", "A octave", "", -3, 3, 0},
            {"b1", "B first", "%", 0, 100, 50}, {"b2", "B second", "%", 0, 100, 50}, {"blev", "B level", "dB", -36, 12, 0}, {"bpan", "B pan", "%", -100, 100, 0}, {"boct", "B octave", "", -3, 3, 0},
            {"gain", "Volume", "dB", -24, 12, 0}};
        return P;
    }
    Electrum() { for (const ParamInfo& q : params()) vals_[q.key] = q.def; }

    void setJson(const JValue& o) override {
        busy_ = true;
        for (int i = 0; i < 2; i++) {
            Place& p = p_[i]; const std::string k(1, "ab"[i]); JValue v = o[k.c_str()];
            if (v.t != JValue::Object) { if (p.in) continue; v = JValue(); v.t = JValue::Object; }
            std::string type = v["preset"].str(); if (type.empty()) type = i ? "plant" : "saw";
            for (auto& kv : o.o) if (kv.first.size() > 2 && kv.first[0] == k[0] && kv.first[1] == '.') v.o.push_back({kv.first.substr(2), kv.second});   // its numbers
            p.in = holds(type) ? makeInstrument(type) : nullptr;
            if (p.in) { if (sr_ > 0) p.in->prepare(sr_); p.in->setTempo(bpm_); p.in->setJson(v); p.in->keyNotes(v); }
            for (Dial& d : p.d) d = Dial();
            const JValue& m = o[(k + "m").c_str()];
            for (size_t j = 0; j < 2 && j < m.a.size(); j++) { Dial& d = p.d[j]; d.k = m.a[j]["k"].str(); d.lo = m.a[j]["lo"].num(0); d.hi = m.a[j]["hi"].num(1); d.log = m.a[j]["log"].num(0) != 0; }
        }
        for (auto& kv : o.o) {
            if (kv.first.size() > 2 && kv.first[1] == '.') continue;
            if (kv.second.t == JValue::Number) set(kv.first, kv.second.n);
            else if (kv.second.t == JValue::String) setText(kv.first, kv.second.s);
        }
        busy_ = false;
        for (const char* k : {"a1", "a2", "b1", "b2"}) if (o[k].t == JValue::Number) changed(k);   // the main dials say where the dials they move stand
        lines(); settle();
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "way") way_ = v == "split" ? Split : v == "start" ? Start : v == "open" ? Open : Fade;
        else if (key.size() > 2 && key[1] == '.' && (key[0] == 'a' || key[0] == 'b')) { if (Instrument* i = at(key)) i->setText(key.substr(2), v); }
    }
    bool liveText(const std::string& key, const std::string&) const override { return key == "way"; }
    Instrument* place(int i) override { return i >= 0 && i < 2 ? p_[i].in.get() : nullptr; }
    // which instruments can stand in a place: not itself, no plug-in, none that lives from the microphone
    static bool holds(const std::string& type) { return type != "etrum" && type != "vst3" && type != "snps" && type != "vxsyn" && !type.empty(); }

    void songPos(long frame, double beat0) override { frame_ = frame; beat0_ = beat0; done_ = 0; }
    void songBeat(double beat, double bpf, bool rolling) override { beat_ = beat; bpf_ = bpf; rolling_ = rolling; done_ = 0; }
    bool chases() const override { for (const Place& p : p_) if (p.in && p.in->chases()) return true; return false; }
    // it sleeps as a whole, never one place alone: a place that slept through a part of a block would wake at another step of its clocks
    bool restsExact() const override { for (const Place& p : p_) if (p.in && !p.in->restsExact()) return false; return true; }
    int latency() const override { return late_; }
    int drRead(float* o, uint32_t& seq) const override { if (!seq_) return 0; seq = seq_; std::memcpy(o, dr_, sizeof dr_); return kSay; }
    bool control(int kind, int num, double v) override { bool any = false; for (Place& p : p_) if (p.in) any |= p.in->ctl(kind, num, v); return any; }
    void follow(const Instrument& main) override {
        const Electrum* m = dynamic_cast<const Electrum*>(&main); if (!m) return;
        way_ = m->way_;
        for (int i = 0; i < 2; i++) if (p_[i].in && m->p_[i].in) {
            for (const ParamInfo& q : p_[i].in->params()) { const double v = m->p_[i].in->get(q.key); if (v != p_[i].in->get(q.key)) p_[i].in->set(q.key, v); }
            p_[i].in->follow(*m->p_[i].in); p_[i].in->setOutDb(m->p_[i].in->outDb());
        }
    }
    void wake() override { for (Place& p : p_) if (p.in) p.in->wake(); }

protected:
    void prepare(double sr) override { sr_ = sr; for (Place& p : p_) if (p.in) p.in->prepare(sr); lines(); reset(); up_ = 1 - std::exp(-1 / (.002 * sr)); dn_ = 1 - std::exp(-1 / (.06 * sr)); slow_ = std::exp(-1 / (3 * sr)); }
    void reset() override { nWait_ = nh_ = 0; n_ = 0; vel_ = velT_ = .75; held_ = 0; e_ = ref_ = 0; say_ = 0; seq_ = 0; clear(); settle(); }
    void settle() override { n_ = 0; aim(); for (Line* l : all()) l->put(l->v + l->d * STEP); }
    void changed(const std::string& k) override {
        if (busy_ || k.size() != 2 || (k[1] != '1' && k[1] != '2')) return;                     // a main dial of a place: its own dial goes along
        Place& p = p_[k[0] == 'b']; const Dial& d = p.d[k[1] - '1']; if (!p.in || d.k.empty()) return;
        const double t = clamp01(get(k) / 100), v = d.log && d.lo > 0 ? d.lo * std::pow(d.hi / d.lo, t) : d.lo + (d.hi - d.lo) * t;
        if (std::fabs(v - p.in->get(d.k)) > 1e-7 * (std::fabs(v) + 1e-6)) p.in->set(d.k, v);
    }
    void setExtra(const std::string& key, double v) override { if (key.size() > 2 && key[1] == '.') if (Instrument* i = at(key)) i->set(key.substr(2), v); }

    void onNoteOn(int pitch, double vel) override { onNoteOnLen(pitch, vel, -1); }
    void onNoteOnLen(int pitch, double vel, long len) override {
        velT_ = vel; if (!nh_) { held_ = 0; if (e_ < 1e-6) e_ = ref_ = 0; }
        if (pitch >= 0 && pitch < 128 && !down_[pitch]) { down_[pitch] = true; nh_++; }
        drop(pitch);
        const double m = meltFor(vel);
        if (way_ != Start || !p_[0].in || !p_[1].in) { on(0, pitch, vel, len); on(1, pitch, vel, len); return; }
        if (m >= .999) { on(1, pitch, vel, len); return; }
        on(0, pitch, vel, len);
        if (m <= .001 || nWait_ >= WAIT) return;
        const long t = std::max(1L, std::lround(.02 * std::pow(200.0, 1 - m) * sr_));           // 20 ms to 4 s after the key B takes over, and A lets go a little later
        wait_[nWait_++] = {pitch, vel, len < 0 ? -1 : std::max(1L, len - t), t, t + std::min(t / 4, std::lround(.25 * sr_)), false};
    }
    void onNoteOff(int pitch) override {
        if (pitch >= 0 && pitch < 128 && down_[pitch]) { down_[pitch] = false; nh_--; }
        drop(pitch); off(0, pitch); off(1, pitch);
    }
    void onAllOff() override { nWait_ = 0; nh_ = 0; std::memset(down_, 0, sizeof down_); for (Place& p : p_) { if (p.in) p.in->allNotesOff(0); std::fill(p.as, p.as + 128, (int16_t)-1); } }

    void renderSpan(float* L, float* R, int n) override {
        for (int i = 0; i < n;) {
            long m = std::min(n - i, kRun);
            for (int w = 0; w < nWait_; w++) m = std::min(m, wait_[w].given ? wait_[w].end : wait_[w].at);          // up to where a held note passes over
            m = std::max(1L, m); run(L + i, R + i, (int)m); i += (int)m;
            for (int w = 0; w < nWait_;) {
                Wait& q = wait_[w]; q.at -= m; q.end -= m;
                if (!q.given && q.at <= 0) { on(1, q.pitch, q.vel, q.len); q.given = true; }
                if (q.given && q.end <= 0) { off(0, q.pitch); wait_[w] = wait_[--nWait_]; } else w++;
            }
        }
    }

private:
    static constexpr int kRun = 256, kSay = 6;
    struct Dial { std::string k; double lo = 0, hi = 1; bool log = false; };
    struct Place {
        std::unique_ptr<Instrument> in; Dial d[2]; int16_t as[128];                               // as: the pitch a key was played at there (its octave may move while it is held)
        std::vector<float> dl[2]; int late = 0, at = 0;
        Place() { std::fill(as, as + 128, (int16_t)-1); }
    };
    struct Wait { int pitch; double vel; long len, at, end; bool given; };

    Instrument* at(const std::string& key) { return key[0] == 'a' ? p_[0].in.get() : key[0] == 'b' ? p_[1].in.get() : nullptr; }
    void on(int i, int pitch, double vel, long len) {
        Place& p = p_[i]; if (!p.in || pitch < 0 || pitch > 127) return;
        const int q = pitch + 12 * (int)std::lround(get(i ? kOct[1] : kOct[0])); off(i, pitch); if (q < 0 || q > 127) return;
        p.as[pitch] = (int16_t)q; p.in->noteOn(0, q, vel, len);
    }
    void off(int i, int pitch) { Place& p = p_[i]; if (p.in && pitch >= 0 && pitch < 128 && p.as[pitch] >= 0) { p.in->noteOff(0, p.as[pitch]); p.as[pitch] = -1; } }
    void drop(int pitch) { for (int w = 0; w < nWait_;) if (wait_[w].pitch == pitch) wait_[w] = wait_[--nWait_]; else w++; }
    // Melt for a key hit this hard, as the dials stand
    double meltFor(double vel) const { const double u = clamp01(held_ / std::max(.02, get(kAfter)) / sr_); return clamp01(get(kMelt) / 100 + get(kHard) / 100 * (vel - .5) + get(kLong) / 100 * u * u * (3 - 2 * u)); }

    // the later of the two decides: the other waits for it
    void lines() {
        int l[2] = {0, 0}; for (int i = 0; i < 2; i++) if (p_[i].in) l[i] = std::max(0, std::min(LATE, p_[i].in->latency()));
        late_ = std::max(l[0], l[1]);
        for (int i = 0; i < 2; i++) { Place& p = p_[i]; p.late = late_ - l[i]; p.at = 0; for (auto& d : p.dl) d.assign((size_t)p.late, 0.f); }
    }
    void clear() { for (Slope& s : f_) s.reset(); for (Place& p : p_) for (auto& d : p.dl) std::fill(d.begin(), d.end(), 0.f); }
    std::array<Line*, 11> all() { return {&g_[0][0], &g_[0][1], &g_[1][0], &g_[1][1], &w_[0], &w_[1], &w_[2], &w_[3], &m_, &tan_, &out_}; }

    // where everything goes in the next STEP samples
    void aim() {
        vel_ += (velT_ - vel_) * .2; melt_ += (meltFor(vel_) - melt_) * (n_ ? 1 - std::exp(-STEP / (.006 * std::max(1.0, sr_))) : 1);
        if (std::fabs(melt_ - meltFor(vel_)) < 1e-6) melt_ = meltFor(vel_);
        m_.to(melt_); tan_.to(std::tan(dsp::kPi * std::min(.45, 24 * std::pow(900.0, 1 - melt_) / std::max(8000.0, sr_)))); out_.to(std::pow(10.0, get(kGain) / 20));
        for (int k = 0; k < WAYS; k++) { const double t = k == way_; w_[k].to(n_ ? std::max(0.0, std::min(1.0, w_[k].v + std::max(-.05, std::min(.05, t - w_[k].v)))) : t); }
        for (int i = 0; i < 2; i++) { const double g = std::pow(10.0, get(kLev[i]) / 20), p = std::max(-1.0, std::min(1.0, get(kPan[i]) / 100)); g_[i][0].to(g * std::min(1.0, 1 - p)); g_[i][1].to(g * std::min(1.0, 1 + p)); }
        n_++;
    }

    void run(float* L, float* R, int n) {
        float x[2][2][kRun]; const long f = frame_ + done_; const double b = beat_ + (rolling_ ? done_ * bpf_ : 0);
        for (int i = 0; i < 2; i++) {
            Place& p = p_[i]; if (!p.in) { std::memset(x[i], 0, sizeof x[i]); continue; }
            p.in->stir(); p.in->setTempo(bpm_); p.in->songPos(f, beat0_); p.in->songBeat(b, bpf_, rolling_); p.in->keyBeat(b);
            p.in->process(x[i][0], x[i][1], n);
            if (p.late) { for (int c = 0; c < 2; c++) { int a = p.at; for (int k = 0; k < n; k++) { std::swap(p.dl[c][(size_t)a], x[i][c][k]); if (++a == p.late) a = 0; } } p.at = (p.at + n) % p.late; }
        }
        done_ += n;
        for (int k = 0; k < n; k++) {
            if (left_ == 0) { aim(); left_ = STEP; }
            left_--; if (nh_) held_++;
            double a[2], c[2]; for (int ch = 0; ch < 2; ch++) { a[ch] = x[0][ch][k] * g_[0][ch].tick(); c[ch] = x[1][ch][k] * g_[1][ch].tick(); }
            const double m = m_.tick(), g = tan_.tick(), o = out_.tick(); double w[WAYS]; for (int j = 0; j < WAYS; j++) w[j] = w_[j].tick();
            // how loud A is, against its own loudest of late
            const double now = std::max(std::fabs(a[0]), std::fabs(a[1])); e_ += (now - e_) * (now > e_ ? up_ : dn_); ref_ = std::max(e_, dsp::flush(ref_ * slow_)); e_ = dsp::flush(e_);
            double y[2] = {0, 0};
            if (w[Fade] > 1e-6 || w[Open] > 1e-6) {
                const double ga = std::cos(m * dsp::kPi / 2), gb = std::sin(m * dsp::kPi / 2), open = ref_ > 1e-6 ? e_ / ref_ : 0;
                for (int ch = 0; ch < 2; ch++) y[ch] += (w[Fade] + w[Open]) * ga * a[ch] + (w[Fade] + w[Open] * open) * gb * c[ch];
            }
            if (w[Split] > 1e-6) for (int ch = 0; ch < 2; ch++) y[ch] += w[Split] * (f_[ch].tick(a[ch], g, false) * std::min(1.0, (1 - m) * 50) + f_[ch + 2].tick(c[ch], g, true) * std::min(1.0, m * 50));
            if (w[Start] > 1e-6) for (int ch = 0; ch < 2; ch++) y[ch] += w[Start] * (a[ch] + c[ch]);
            L[k] = (float)(y[0] * o); R[k] = (float)(y[1] * o);
            for (int i = 0; i < 2; i++) pk_[i] = std::max(pk_[i], (float)std::fabs(i ? c[0] : a[0]));
        }
        if ((say_ -= n) <= 0) {                                       // for the picture: how loud each is, where Melt stands, how many keys wait to pass over
            say_ = (long)(sr_ / 40); const bool any = pk_[0] > 1e-5f || pk_[1] > 1e-5f;
            if (any || dr_[0] > 0 || dr_[1] > 0) { const float o[kSay] = {any ? pk_[0] : 0, any ? pk_[1] : 0, (float)melt_, (float)nWait_, (float)(ref_ > 1e-6 ? e_ / ref_ : 0), (float)way_}; std::memcpy(dr_, o, sizeof o); seq_++; }
            pk_[0] = pk_[1] = 0;
        }
    }

    // keys as strings that are made once: nothing is allocated while the song plays
    const std::string kMelt = "melt", kHard = "hard", kLong = "long", kAfter = "after", kGain = "gain", kOct[2] = {"aoct", "boct"}, kLev[2] = {"alev", "blev"}, kPan[2] = {"apan", "bpan"};
    Place p_[2]; Wait wait_[WAIT]; int nWait_ = 0, nh_ = 0, way_ = Fade, late_ = 0, left_ = 0; bool down_[128] = {}, busy_ = false, rolling_ = false;
    Line g_[2][2], w_[WAYS], m_, tan_, out_; Slope f_[4]; double melt_ = .5, vel_ = .75, velT_ = .75, held_ = 0, e_ = 0, ref_ = 0, beat_ = 0, bpf_ = 0, beat0_ = 0; long frame_ = 0, done_ = 0, n_ = 0, say_ = 0;
    double up_ = 1, dn_ = 1, slow_ = 1;       // how fast A's loudness is followed, and its loudest of late let go
    float dr_[kSay] = {}, pk_[2] = {}; uint32_t seq_ = 0;
};

}  // namespace
REGISTER_AL_INSTRUMENT("etrum", Electrum);

}  // namespace inst
}  // namespace al
