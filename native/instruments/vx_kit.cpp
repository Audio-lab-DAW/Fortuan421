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
#include "instrument.h"
#include "vx_kit_io.h"

namespace al {
namespace inst {

namespace {
const char* kCls[7] = {"kick", "snare", "chat", "ohat", "clap", "rim", "tom"};
const int kNote[7] = {36, 38, 42, 46, 39, 37, 45};
const char* kPk[5] = {"tune", "dec", "tone", "lvl", "pan"};

// ---- task NP 13b: the page's settings per track, and the lines back ----
constexpr int kNF = 21;   // the features of the app's vxkFeatF: 8 bands, centroid, roll-off, flatness, crossings, decay, 8 shape values
struct VxkCfg {
    double thr = -48, lo = -42, hi = -12; int D = 20; bool teach = false, play = true, ok = false;
    std::vector<std::array<float, kNF>> ex; std::vector<int> exC; std::array<double, kNF> sd{};
};
struct VxkStore {
    std::mutex m; std::map<std::string, std::shared_ptr<const VxkCfg>> by; std::vector<std::shared_ptr<const VxkCfg>> old;
    std::atomic<uint64_t> gen{1};
};
VxkStore& store() { static VxkStore s; return s; }
struct VxkEv {
    char n[48]; int type;   // 0 level, 1 hit, 2 ring-out
    int id, cls, D, teach, played; float pk, conf, v, r, lv; double at; float f[3][kNF];
};
struct VxkOut { std::mutex m; std::array<VxkEv, 256> q; size_t r = 0, w = 0; std::atomic<uint64_t> dropped{0}; };
VxkOut& outq() { static VxkOut o; return o; }
void vxkPush(const VxkEv& e) {   // audio thread: never waits (a busy queue drops the line, counted)
    VxkOut& o = outq();
    if (!o.m.try_lock()) { o.dropped++; return; }
    if (o.w - o.r < o.q.size()) { o.q[o.w % o.q.size()] = e; o.w++; } else o.dropped++;
    o.m.unlock();
}
double steadyNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// the app's vxkFeatF (x: from 1 ms before the hit to the decision point), written fresh in C++
class VxkFeat {
public:
    void feat(const float* x, int len, double sr, float* o) {
        const int N = sr > 50000 ? 2048 : 1024, n = std::min(len, N), H = N >> 1; const double bw = sr / N;
        re_.assign(N, 0.0); im_.assign(N, 0.0); P_.assign(H, 0.0);
        int zc = 0;
        for (int i = 0; i < n; i++) { const double w = .5 - .5 * std::cos(2 * M_PI * (i + .5) / n); re_[i] = x[i] * w; if (i && ((x[i] >= 0) != (x[i - 1] >= 0))) zc++; }
        fft(N);
        double tot = 1e-12; for (int k = 1; k < H; k++) { P_[k] = re_[k] * re_[k] + im_[k] * im_[k]; tot += P_[k]; }
        auto bnd = [&](double f0, double f1) { double e = 1e-12; const int k0 = std::max(1, (int)std::floor(f0 / bw)), k1 = std::min(H, std::max(k0 + 1, (int)std::floor(f1 / bw))); for (int k = k0; k < k1; k++) e += P_[k]; return e; };
        static const double B8[9] = {0, 150, 300, 600, 1200, 2400, 4800, 9600, 20000};
        int j = 0;
        for (int b = 0; b < 8; b++) o[j++] = (float)std::max(-6.0, std::log10(bnd(B8[b], B8[b + 1]) / tot));
        double c = 0, cum = 0, ro = 0; for (int k = 1; k < H; k++) c += k * bw * P_[k]; c /= tot;
        for (int k = 1; k < H; k++) { cum += P_[k]; if (cum >= .85 * tot) { ro = k * bw; break; } }
        o[j++] = (float)(std::log2(std::max(50.0, c)) - 10); o[j++] = (float)(std::log2(std::max(50.0, ro)) - 10);
        double lg = 0, ar = 0; int m = 0; const int k0 = std::max(1, (int)std::floor(200 / bw)), k1 = std::min(H, (int)std::floor(std::min(16000.0, sr / 2) / bw));
        for (int k = k0; k < k1; k++) { lg += std::log(P_[k] + 1e-14); ar += P_[k]; m++; }
        o[j++] = (float)(m ? std::max(-8.0, (lg / m - std::log(ar / m + 1e-14)) / 2) : -8.0); o[j++] = (float)(zc / (double)std::max(1, n) * 10);
        const int a0 = std::min(n, (int)std::lround(sr * .001)), mid = a0 + ((n - a0) >> 1); double e1 = 1e-12, e2 = 1e-12;
        for (int i = a0; i < n; i++) { if (i < mid) e1 += (double)x[i] * x[i]; else e2 += (double)x[i] * x[i]; }
        o[j++] = (float)std::max(-3.0, std::min(1.0, std::log10(e2 / e1)));
        double L[20]; const double hi = std::min(16000.0, sr / 2), r = std::pow(hi / 60, 1.0 / 20);
        for (int i = 0; i < 20; i++) L[i] = std::max(-7.0, std::log10(bnd(60 * std::pow(r, i), 60 * std::pow(r, i + 1)) / tot));
        for (int k = 1; k <= 8; k++) { double s = 0; for (int i = 0; i < 20; i++) s += L[i] * std::cos(M_PI * k * (i + .5) / 20); o[j++] = (float)(s / 4); }
    }
    void reserve(int N) { re_.reserve(N); im_.reserve(N); P_.reserve(N); }
private:
    void fft(int n) {
        for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { std::swap(re_[i], re_[j]); std::swap(im_[i], im_[j]); } }
        for (int len = 2; len <= n; len <<= 1) {
            const double a = -2 * M_PI / len, wr = std::cos(a), wi = std::sin(a); const int h = len >> 1;
            for (int i = 0; i < n; i += len) { double cr = 1, ci = 0;
                for (int j = 0; j < h; j++) { const int u = i + j, v = u + h; const double tr = re_[v] * cr - im_[v] * ci, ti = re_[v] * ci + im_[v] * cr;
                    re_[v] = re_[u] - tr; im_[v] = im_[u] - ti; re_[u] += tr; im_[u] += ti; const double nr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = nr; } }
        }
    }
    std::vector<double> re_, im_, P_;
};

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
    VxKit() : in_(makeInstrument("drums")) { if (in_) in_->setJson(padsJson(nullptr, true)); fx_.reserve(2048); }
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
    void prepare(double sampleRate) override { Instrument::prepare(sampleRate); if (in_) in_->prepare(sampleRate); detReset(); }
    // ---- task NP 13b: the microphone (audio thread) ----
    bool wantsInput() const override { return !track_.empty(); }
    void input(const float* x, int n) override { cfgPoll(); for (int i = 0; i < n; i++) detSample(x[i], i); }
    void inputEnd() override { detReset(); VxkEv e{}; fillName(e); e.type = 0; e.lv = -120; vxkPush(e); }
    void setJson(const JValue& o) override {
        if (o["npvk"].t == JValue::String && o["npvk"].s.size() < 48) track_ = o["npvk"].s;   // task NP 13b: the page's track id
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

    // ---- task NP 13b: the detector (the app's al-vxk worklet), per input sample ----
    struct Pend { int id; long on; float pk; bool sent, teach; int cls; float v; bool played; double at; };
    static constexpr int kBuf = 16384;
    std::string track_; std::shared_ptr<const VxkCfg> cfg_; uint64_t cfgGen_ = 0;
    std::array<float, kBuf> buf_{}; long w_ = 0, last_ = -1000000000L; int hop_ = 120, hc_ = 0, fi_ = 0, mc_ = 0, id_ = 0;
    double acc_ = 0, lv_ = -120; double H_[8];
    std::vector<Pend> pend_; std::vector<float> win_; VxkFeat fx_; std::vector<float> dist_;
    void fillName(VxkEv& e) const { std::memset(e.n, 0, sizeof e.n); std::memcpy(e.n, track_.data(), std::min(track_.size(), sizeof e.n - 1)); }
    void detReset() {
        hop_ = std::max(16, (int)std::lround(sr_ * .0025)); hc_ = 0; fi_ = 0; mc_ = 0; acc_ = 0; lv_ = -120; w_ = 0; last_ = -1000000000L;
        for (double& h : H_) h = -120;
        pend_.clear(); pend_.reserve(32); win_.reserve(kBuf); dist_.reserve(400); buf_.fill(0.f);
    }
    void cfgPoll() {   // the page's newest settings (never waits for the page's thread)
        VxkStore& s = store(); const uint64_t g = s.gen.load(std::memory_order_acquire);
        if (g == cfgGen_ || !s.m.try_lock()) return;
        auto it = s.by.find(track_); if (it != s.by.end()) cfg_ = it->second;
        s.m.unlock(); cfgGen_ = g;
    }
    int ms(double m) const { return (int)std::lround(sr_ * m / 1000); }
    void window(const Pend& p, int D) {
        const long a = p.on - ms(1), b = std::min(w_, p.on + ms(D)); win_.clear();
        for (long i = a; i < b; i++) win_.push_back(buf_[(size_t)(i & (kBuf - 1))]);
        if (win_.empty()) win_.push_back(0.f);
    }
    // the app's vxkClass: k = 3 nearest vote (ties to the nearest); confidence from the two nearest of the best and the next class
    void classify(const float* f, int& cls, float& conf) {
        const VxkCfg& c = *cfg_; const size_t N = c.ex.size(); cls = 0; conf = 0;
        if (!N) return;
        double b3[3] = {1e18, 1e18, 1e18}; int c3[3] = {-1, -1, -1}; double n2[7][2];
        for (auto& q : n2) q[0] = q[1] = 1e18;
        for (size_t j = 0; j < N; j++) {
            double s = 0; for (int i = 0; i < kNF; i++) { const double q = (f[i] - c.ex[j][i]) / c.sd[i]; s += q * q; }
            const double d = std::sqrt(s); const int k = c.exC[j];
            if (d < n2[k][0]) { n2[k][1] = n2[k][0]; n2[k][0] = d; } else if (d < n2[k][1]) n2[k][1] = d;
            for (int m = 0; m < 3; m++) if (d < b3[m]) { for (int z = 2; z > m; z--) { b3[z] = b3[z - 1]; c3[z] = c3[z - 1]; } b3[m] = d; c3[m] = k; break; }
        }
        double vote[7] = {0}; int order[3], no = 0;
        for (int m = 0; m < 3; m++) if (c3[m] >= 0) { if (vote[c3[m]] == 0) order[no++] = c3[m]; vote[c3[m]] += 1 / (b3[m] + .1); }
        cls = order[0]; for (int m = 1; m < no; m++) if (vote[order[m]] > vote[cls]) cls = order[m];
        auto near = [&](int k) { if (n2[k][0] >= 1e17) return 1e9; return n2[k][1] >= 1e17 ? n2[k][0] : (n2[k][0] + n2[k][1]) / 2; };
        const double d1 = near(cls); double d2 = 1e9; for (int k = 0; k < 7; k++) if (k != cls) d2 = std::min(d2, near(k));
        conf = d2 >= 1e9 ? 1.f : (float)std::max(0.0, std::min(1.0, (d2 - d1) / (d2 + d1 + 1e-9) * 2.5));
    }
    void detSample(float s, int off) {
        buf_[(size_t)(w_ & (kBuf - 1))] = s; w_++; acc_ += (double)s * s;
        const VxkCfg* c = cfg_ ? cfg_.get() : nullptr;
        if (++hc_ >= hop_) {
            hc_ = 0; const double db = 10 * std::log10(acc_ / hop_ + 1e-12); acc_ = 0;
            const double old = H_[(fi_ + 5) & 7]; H_[fi_ & 7] = db; fi_++; lv_ = std::max(db, lv_ - .75);
            for (Pend& p : pend_) if (w_ <= p.on + ms(12.5)) p.pk = (float)std::max((double)p.pk, db);
            if (c && (c->ok || c->teach) && db > c->thr && fi_ > 4 && db - old >= 9 && w_ - last_ > (long)(.05 * sr_) && pend_.size() < 32) {
                int k = 2; while (k > 0 && H_[(fi_ - 1 - k) & 7] - old < 4) k--;
                const long on = w_ - (long)(k + 1) * hop_; last_ = w_;
                pend_.push_back({++id_, on, (float)db, false, c->teach, 0, 0, false, steadyNow() - (double)(w_ - on) / sr_});
            }
            if (++mc_ >= 16) { mc_ = 0; VxkEv e{}; fillName(e); e.type = 0; e.lv = (float)lv_; vxkPush(e); }
        }
        for (size_t j = 0; j < pend_.size(); j++) {
            Pend& p = pend_[j];
            if (!p.sent && c && w_ >= p.on + ms(p.teach ? 30 : c->D)) {
                p.sent = true; VxkEv e{}; fillName(e); e.type = 1; e.id = p.id; e.pk = p.pk; e.at = p.at; e.teach = p.teach; e.D = c->D;
                if (p.teach) { const int Ds[3] = {12, 20, 30}; for (int w = 0; w < 3; w++) { window(p, Ds[w]); fx_.feat(win_.data(), (int)win_.size(), sr_, e.f[w]); } }
                else {
                    window(p, c->D); fx_.feat(win_.data(), (int)win_.size(), sr_, e.f[0]);
                    int cls; float conf; classify(e.f[0], cls, conf);
                    const double v = std::max(.3, std::min(1.0, .35 + .65 * (p.pk - c->lo) / (c->hi - c->lo)));
                    p.cls = cls; p.v = (float)(conf < .15 ? v * .7 : v); p.played = c->play;
                    if (c->play) noteOn(off, kNote[cls], p.v);   // the pad, on this frame
                    e.cls = cls; e.conf = conf; e.v = p.v; e.played = c->play;
                }
                vxkPush(e);
            }
            if (w_ >= p.on + ms(80)) {   // the ring-out: a hat still ringing is the open hat, an open hat that stopped is choked
                double en = 1e-12; const long a = p.on + ms(60); for (long q = a; q < w_; q++) { const float y = buf_[(size_t)(q & (kBuf - 1))]; en += (double)y * y; }
                const double r = 10 * std::log10(en / (double)std::max(1L, w_ - a)) - p.pk;
                if (p.sent && !p.teach && p.played) {
                    if (r > -16 && p.cls == 2) noteOn(off, kNote[3], p.v * .8);
                    else if (r <= -16 && p.cls == 3) noteOn(off, kNote[2], .01);
                }
                if (p.sent) { VxkEv e{}; fillName(e); e.type = 2; e.id = p.id; e.r = (float)r; vxkPush(e); }
                pend_.erase(pend_.begin() + (long)j); j--;
            }
        }
    }
};

REGISTER_AL_INSTRUMENT("vxkit", VxKit);

}  // namespace inst
}  // namespace al
