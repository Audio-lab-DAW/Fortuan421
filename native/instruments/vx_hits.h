// The Mouth Kit's ear (task NP 13b), for every device that plays drums from a mouth: the Mouth Kit itself (vx_kit.cpp) and the
// Sing device in Drums mode (engine/core/dev_midi.h). An energy rise of 9 dB within 7.5 ms, looked for every 2.5 ms and with a
// guard of 50 ms, is a hit; its 21 features are measured over the listening window, and the three nearest of the examples pick
// the pad. The settings and examples come per track by the engine's 'vxk' command, the hits, ring-outs and levels go back as
// lines (vx_kit_io.h). Everything here runs on the audio thread except the settings, and allocates only in make().
#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "../dsp/al_fft.h"

namespace al {
namespace inst {
namespace vxk {

inline constexpr int kNote[7] = {36, 38, 42, 46, 39, 37, 45};   // kick, snare, closed hat, open hat, clap, rim, tom (General MIDI)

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
inline VxkStore& store() { static VxkStore s; return s; }
struct VxkEv {
    char n[48]; int type;   // 0 level, 1 hit, 2 ring-out
    int id, cls, D, teach, played; float pk, conf, v, r, lv; double at; float f[3][kNF];
};
struct VxkOut { std::mutex m; std::array<VxkEv, 256> q; size_t r = 0, w = 0; std::atomic<uint64_t> dropped{0}; };
inline VxkOut& outq() { static VxkOut o; return o; }
inline void vxkPush(const VxkEv& e) {   // audio thread: never waits (a busy queue drops the line, counted)
    VxkOut& o = outq();
    if (!o.m.try_lock()) { o.dropped++; return; }
    if (o.w - o.r < o.q.size()) { o.q[o.w % o.q.size()] = e; o.w++; } else o.dropped++;
    o.m.unlock();
}
inline double steadyNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// the app's vxkFeatF (x: from 1 ms before the hit to the decision point), written fresh in C++
class VxkFeat {
public:
    void feat(const float* x, int len, double sr, float* o) {
        const int N = sr > 50000 ? 2048 : 1024, n = std::min(len, N), H = N >> 1; const double bw = sr / N;
        re_.assign(N, 0.0); im_.assign(N, 0.0); P_.assign(H, 0.0);
        int zc = 0;
        for (int i = 0; i < n; i++) { const double w = .5 - .5 * std::cos(2 * M_PI * (i + .5) / n); re_[i] = x[i] * w; if (i && ((x[i] >= 0) != (x[i - 1] >= 0))) zc++; }
        if ((int)fft_.size() != N) fft_.init(N);
        fft_.run(re_.data(), im_.data(), false);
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
    void reserve(int N) { re_.reserve(N); im_.reserve(N); P_.reserve(N); fft_.init(N); }
private:
    std::vector<double> re_, im_, P_;
    al::dsp::ComplexFft<double> fft_;
};

// one track's ear
class HitFinder {
public:
    void name(const std::string& track) { if (track.size() < sizeof VxkEv::n && track != track_) { track_ = track; cfgGen_ = 0; } }
    const std::string& name() const { return track_; }
    void make(double sampleRate) { sr_ = sampleRate > 0 ? sampleRate : 48000; fx_.reserve(2048); reset(); }
    // n input samples, mono. play(frame, note, velocity 0..1) sounds a pad on the frame of the decision
    template <class Play> void input(const float* x, int n, Play&& play) { cfgPoll(); for (int i = 0; i < n; i++) sample(x[i], i, play); }
    void end() { reset(); VxkEv e{}; fillName(e); e.type = 0; e.lv = -120; vxkPush(e); }   // the input stopped

private:
    struct Pend { int id; long on; float pk; bool sent, teach; int cls; float v; bool played; double at; };
    static constexpr int kBuf = 16384;
    double sr_ = 48000; std::string track_; std::shared_ptr<const VxkCfg> cfg_; uint64_t cfgGen_ = 0;
    std::array<float, kBuf> buf_{}; long w_ = 0, last_ = -1000000000L; int hop_ = 120, hc_ = 0, fi_ = 0, mc_ = 0, id_ = 0;
    double acc_ = 0, lv_ = -120; double H_[8];
    std::vector<Pend> pend_; std::vector<float> win_; VxkFeat fx_; std::vector<float> dist_;
    void fillName(VxkEv& e) const { std::memset(e.n, 0, sizeof e.n); std::memcpy(e.n, track_.data(), std::min(track_.size(), sizeof e.n - 1)); }
    void reset() {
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
        auto dist = [&](int k) { if (n2[k][0] >= 1e17) return 1e9; return n2[k][1] >= 1e17 ? n2[k][0] : (n2[k][0] + n2[k][1]) / 2; };
        const double d1 = dist(cls); double d2 = 1e9; for (int k = 0; k < 7; k++) if (k != cls) d2 = std::min(d2, dist(k));
        conf = d2 >= 1e9 ? 1.f : (float)std::max(0.0, std::min(1.0, (d2 - d1) / (d2 + d1 + 1e-9) * 2.5));
    }
    template <class Play> void sample(float s, int off, Play& play) {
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
                    if (c->play) play(off, kNote[cls], p.v);   // the pad, on this frame
                    e.cls = cls; e.conf = conf; e.v = p.v; e.played = c->play;
                }
                vxkPush(e);
            }
            if (w_ >= p.on + ms(80)) {   // the ring-out: a hat still ringing is the open hat, an open hat that stopped is choked
                double en = 1e-12; const long a = p.on + ms(60); for (long q = a; q < w_; q++) { const float y = buf_[(size_t)(q & (kBuf - 1))]; en += (double)y * y; }
                const double r = 10 * std::log10(en / (double)std::max(1L, w_ - a)) - p.pk;
                if (p.sent && !p.teach && p.played) {
                    if (r > -16 && p.cls == 2) play(off, kNote[3], p.v * .8);
                    else if (r <= -16 && p.cls == 3) play(off, kNote[2], .01);
                }
                if (p.sent) { VxkEv e{}; fillName(e); e.type = 2; e.id = p.id; e.r = (float)r; vxkPush(e); }
                pend_.erase(pend_.begin() + (long)j); j--;
            }
        }
    }
};

}  // namespace vxk
}  // namespace inst
}  // namespace al
