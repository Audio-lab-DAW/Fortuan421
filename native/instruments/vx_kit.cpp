// Mouth Kit (preset "vxkit"), native (task VX-5, lane V): the drum kit of the app's Mouth Kit (task VX-3) in 421Brain.
// The app's Mouth Kit plays seven pads with the Drum kit's pad voices: kick, snare, closed hat, open hat, clap, rim and
// tom on the General MIDI notes 36, 38, 42, 46, 39, 37 and 45. Here the same: the native Drum kit ("drums") plays them,
// with the seven pads of the project ("vp": type, kick preset kp, tune, dec, tone, lvl, pan, mute) placed on those
// notes and every other note silent; a closed hat chokes a ringing open hat, as in the app (the page sends a nearly
// silent closed hat when a hit it played as open turns out to be closed).
// task NP 13b (alengine 0.61): the beatbox detector and classifier run here too. A Mouth Kit track the page lists in 'monitor'
// hands its input to input() (wantsInput); the detector (the app's al-vxk: an energy rise of 9 dB within 7.5 ms checked every
// 2.5 ms, a 50 ms guard, the gate) finds each hit, the 21 features of the app's vxkFeatF are measured over the listening
// window, and the k = 3 nearest-neighbour vote over the examples the page sent ('vxk' command, vx_kit_io.h) picks the pad,
// which plays at once on the frame of the decision. A hat still ringing 80 ms later turns into the open hat (an open hat
// that stopped is choked). While a pad is taught nothing plays here: the page plays the taught pad as a live note. Every
// hit, ring-out and the input level go back to the page as {"ev":"vxk"} lines (read-out, recording, teaching).
// Without the page's examples nothing plays (the page sends them before it lists the track). Older pages: as before
// (the page's own detector sends each hit as a live note on the track, the engine's 'live' command).
// Knobs: Level ("gain") and per pad (v0 .. v6 in the pad order above) Tune, Decay, Tone, Level, Pan.
// Written for Fortuan 4:2:1; no third-party code.
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include "../dsp/al_fft.h"
#include "instrument.h"
#include "vx_hits.h"
#include "vx_kit_io.h"

namespace al {
namespace inst {

using namespace vxk;

namespace {
const char* kCls[7] = {"kick", "snare", "chat", "ohat", "clap", "rim", "tom"};
const char* kPk[5] = {"tune", "dec", "tone", "lvl", "pan"};

// Built-in examples: made-up mouth sounds (the app's vxkSynth), six of each of the first four pads, measured at 48 kHz.
constexpr int kDefCls = 4, kDefN = 6;
std::vector<float> mouthSound(int cls, int seed) {
    const double sr = 48000, tau = 6.283185307179586;
    uint32_t s = (uint32_t)seed * 7919u + 13u;
    auto rn = [&] { s = (s * 1103515245u + 12345u) & 0x7fffffffu; return s / 1073741824.0 - 1; };
    const int n = (int)std::lround(sr * .12), pre = (int)std::lround(sr * (.001 + (seed % 3) * .001));
    std::vector<float> x((size_t)(n + pre), 0.f);
    double ph = 0, a = 0, b = 0, c = 0, d = 0; const double f0 = 60 + (seed % 5) * 9;
    for (int i = 0; i < n; i++) {
        const double t = i / sr, z = rn(); double y;
        if (cls == 0) { ph += tau * f0 * (1 + 1.6 * std::exp(-t / .008)) / sr; a += .08 * (z - a); y = std::sin(ph) * std::exp(-t / .06) + a * 3 * std::exp(-t / .004); }
        else if (cls == 1) { a += .55 * (z - a); const double hp = a - b; b += .13 * (a - b); y = hp * 2.2 * std::exp(-t / (.06 + (seed % 3) * .01)) + .25 * std::sin(tau * (190 + seed * 7) * t) * std::exp(-t / .025); }
        else { const double h1 = z - c; c = z; const double h2 = h1 - d; d = h1; y = h2 * .35 * std::min(1.0, t / .002) * std::exp(-t / (cls == 3 ? .22 + (seed % 3) * .03 : .016 + (seed % 3) * .004)); }
        x[(size_t)(pre + i)] = (float)(y * .45 + rn() * 1e-4);
    }
    return x;
}
const std::array<float, kNF>& builtIn(int cls, int i, int D) {   // D = 12, 20 or 30 ms
    static const auto all = [] {
        std::vector<std::array<float, kNF>> v; VxkFeat f; const int Ds[3] = {12, 20, 30};
        for (int w : Ds) for (int c = 0; c < kDefCls; c++) for (int s = 1; s <= kDefN; s++) {
            const std::vector<float> x = mouthSound(c, s);
            size_t on = 0; while (on < x.size() && std::fabs(x[on]) < .01f) on++;
            on = on > 48 ? on - 48 : 0;
            std::array<float, kNF> o{}; f.feat(x.data() + on, (int)std::min(x.size() - on, (size_t)(48 * (w + 1))), 48000, o.data()); v.push_back(o);
        }
        return v;
    }();
    return all[(size_t)(((D == 12 ? 0 : D == 30 ? 2 : 1) * kDefCls + cls) * kDefN + i)];
}
}  // namespace

bool vxkSetCfg(const std::string& track, const JValue& c, std::string& err) {
    if (track.empty() || track.size() > 47) { err = "the track id is missing or too long"; return false; }
    auto v = std::make_shared<VxkCfg>();
    v->thr = std::max(-90.0, std::min(0.0, c["thr"].num(-48)));
    const int D = (int)c["D"].num(20); v->D = D == 12 || D == 30 ? D : 20;
    v->teach = c["teach"].num(0) != 0 || (c["teach"].t == JValue::Bool && c["teach"].b);
    v->play = !(c["play"].t == JValue::Bool && !c["play"].b) && c["play"].num(1) != 0;
    v->lo = c["lo"].num(-42); v->hi = c["hi"].num(-12); if (!(v->hi - v->lo >= 1)) { v->lo = -42; v->hi = -12; }
    const JValue& ex = c["ex"];
    if (ex.t == JValue::Array) for (const JValue& e : ex.a) {
        if (e.t != JValue::Array || e.a.size() != kNF + 1 || e.a[0].t != JValue::Number) continue;
        const int k = (int)e.a[0].n; if (k < 0 || k > 6) continue;
        std::array<float, kNF> f{}; bool good = true;
        for (int i = 0; i < kNF; i++) { const double x = e.a[i + 1].num(NAN); if (!std::isfinite(x)) { good = false; break; } f[i] = (float)x; }
        if (good && v->ex.size() < 400) { v->ex.push_back(f); v->exC.push_back(k); }
    }
    const JValue& def = c["def"];
    if (def.t == JValue::Array) for (const JValue& e : def.a) {
        const int k = (int)e.num(-1);
        if (k >= 0 && k < kDefCls) for (int i = 0; i < kDefN && v->ex.size() < 400; i++) { v->ex.push_back(builtIn(k, i, v->D)); v->exC.push_back(k); }
    }
    if (!v->ex.empty()) {   // the app's vxkStats: each feature's spread over the examples (+ 0.05)
        std::array<double, kNF> m{}; const double N = (double)v->ex.size();
        for (auto& f : v->ex) for (int i = 0; i < kNF; i++) m[i] += f[i] / N;
        for (auto& f : v->ex) for (int i = 0; i < kNF; i++) v->sd[i] += (f[i] - m[i]) * (f[i] - m[i]) / N;
        for (int i = 0; i < kNF; i++) v->sd[i] = std::sqrt(v->sd[i]) + .05;
        v->ok = true;
    }
    VxkStore& s = store();
    { std::lock_guard<std::mutex> l(s.m);
      auto it = s.by.find(track); if (it != s.by.end()) { s.old.push_back(it->second); if (s.old.size() > 16) s.old.erase(s.old.begin()); }
      s.by[track] = v; }
    s.gen++;
    return true;
}

void vxkDrain(const std::function<void(const std::string&)>& out) {
    VxkOut& o = outq(); std::vector<VxkEv> got;
    { std::lock_guard<std::mutex> l(o.m); while (o.r < o.w) { got.push_back(o.q[o.r % o.q.size()]); o.r++; } }
    const double now = steadyNow();
    auto f4 = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.4g", std::isfinite(v) ? v : 0.0); return std::string(b); };
    for (const VxkEv& e : got) {
        std::string l = "{\"ev\":\"vxk\",\"n\":\"" + std::string(e.n) + "\"";   // the id: the page's own track id (no quotes or backslashes: checked by the page)
        if (e.type == 0) l += ",\"m\":" + f4(e.lv);
        else if (e.type == 2) l += ",\"tl\":" + std::to_string(e.id) + ",\"r\":" + f4(e.r);
        else {
            l += ",\"h\":" + std::to_string(e.id) + ",\"pk\":" + f4(e.pk) + ",\"ago\":" + f4(std::max(0.0, now - e.at) * 1000) + ",\"D\":" + std::to_string(e.D);
            if (e.teach) {
                l += ",\"fs\":{"; const char* ks[3] = {"12", "20", "30"};
                for (int w = 0; w < 3; w++) { l += std::string(w ? "," : "") + "\"" + ks[w] + "\":["; for (int i = 0; i < kNF; i++) l += (i ? "," : "") + f4(e.f[w][i]); l += "]"; }
                l += "}";
            } else l += ",\"cls\":\"" + std::string(kCls[std::max(0, std::min(6, e.cls))]) + "\",\"conf\":" + f4(e.conf) + ",\"v\":" + f4(e.v) + ",\"played\":" + (e.played ? "true" : "false");
        }
        out(l + "}");
    }
}

class VxKit : public Instrument {
public:
    VxKit() : in_(makeInstrument("drums")) { if (in_) in_->setJson(padsJson(nullptr, true)); }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = [] {
            std::vector<ParamInfo> v = {{"gain", "Level", "x%", 0, 1, .9}};
            for (int i = 0; i < 7; i++) {
                const std::string b = "v" + std::to_string(i) + ".", n = std::string(kCls[i]) + " ";
                v.push_back({b + "tune", n + "Tune", "st", -24, 24, 0});
                v.push_back({b + "dec", n + "Decay", "x", .2, 4, 1});
                v.push_back({b + "tone", n + "Tone", "tone", 0, 1, .5, false});
                v.push_back({b + "lvl", n + "Level", "x%", 0, 1, i == 3 ? .7 : .8});
                v.push_back({b + "pan", n + "Pan", "pan", -1, 1, 0, false});
            }
            return v;
        }();
        return P;
    }
    void prepare(double sampleRate) override { Instrument::prepare(sampleRate); if (in_) in_->prepare(sampleRate); ear_.make(sr_); }
    // ---- task NP 13b: the microphone (audio thread) ----
    bool wantsInput() const override { return !ear_.name().empty(); }
    void input(const float* x, int n) override { ear_.input(x, n, [this](int off, int pitch, double vel) { noteOn(off, pitch, vel); }); }
    void inputEnd() override { ear_.end(); }
    void setJson(const JValue& o) override {
        if (o["npvk"].t == JValue::String) ear_.name(o["npvk"].s);   // task NP 13b: the page's track id
        if (o["og"].t == JValue::Number) set("og", o["og"].n);   // the Gain fader
        if (!in_) return;
        const JValue& vp = o["vp"];
        if (vp.t == JValue::Array) in_->setJson(padsJson(&vp, false));
        if (o["gain"].t == JValue::Number) { vals_["gain"] = o["gain"].n; in_->set("gain", o["gain"].n); }
    }
    void songPos(long frame, double beat0) override { if (in_) in_->songPos(frame, beat0); }

protected:
    void changed(const std::string& key) override {
        if (!in_) return;
        if (key == "gain") { in_->set("gain", get(key)); return; }
        int i; char f[16];
        if (std::sscanf(key.c_str(), "v%d.%15s", &i, f) == 2 && i >= 0 && i < 7) in_->set("p" + std::to_string(kNote[i] - 36) + "." + f, get(key));
    }
    void onNoteOn(int pitch, double vel) override { if (in_) in_->noteOn(0, pitch, vel); }
    void onNoteOff(int pitch) override { if (in_) in_->noteOff(0, pitch); }
    void onAllOff() override { if (in_) in_->allNotesOff(0); }
    void renderSpan(float* L, float* R, int n) override {
        if (!in_) { for (int i = 0; i < n; i++) L[i] = R[i] = 0; return; }
        in_->setTempo(bpm_);
        in_->process(L, R, n);
    }

private:
    // the 16 pads of the Drum kit: the seven of the Mouth Kit on their notes, the rest off
    JValue padsJson(const JValue* vp, bool defaults) {
        JValue o; o.t = JValue::Object;
        JValue pads; pads.t = JValue::Array; pads.a.resize(16);
        for (int k = 0; k < 16; k++) { JValue& q = pads.a[k]; q.t = JValue::Object; q.o.push_back({"type", str("off")}); }
        for (int i = 0; i < 7; i++) {
            JValue& q = pads.a[kNote[i] - 36];
            const JValue* src = vp && i < (int)vp->a.size() && vp->a[i].t == JValue::Object ? &vp->a[i] : nullptr;
            q.o.clear();
            q.o.push_back({"type", str(src ? (*src)["type"].str(kCls[i]) : kCls[i])});
            q.o.push_back({"kp", str(src ? (*src)["kp"].str("psyzap") : "psyzap")});
            const std::string b = "v" + std::to_string(i) + ".";
            for (const char* k : kPk) {
                double v = get(b + k);
                if (src && (*src)[k].t == JValue::Number) v = (*src)[k].n;
                vals_[b + k] = v;
                q.o.push_back({k, num(v)});
            }
            if (src && (*src)["mute"].t == JValue::Bool) { JValue m; m.t = JValue::Bool; m.b = (*src)["mute"].b; q.o.push_back({"mute", m}); }
        }
        o.o.push_back({"pads", pads});
        if (defaults) o.o.push_back({"gain", num(.9)});
        return o;
    }
    static JValue str(const std::string& s) { JValue v; v.t = JValue::String; v.s = s; return v; }
    static JValue num(double n) { JValue v; v.t = JValue::Number; v.n = n; return v; }

    std::unique_ptr<Instrument> in_;
    HitFinder ear_;   // task NP 13b
};

REGISTER_AL_INSTRUMENT("vxkit", VxKit);

}  // namespace inst
}  // namespace al
