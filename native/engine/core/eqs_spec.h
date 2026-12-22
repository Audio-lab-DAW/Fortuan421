// task EQS S1 (alengine 0.80): the Pro EQ's live spectrum from 421Thalamus (lane EQS owns this file).
//
// Each Pro EQ of the playing project (RenderContext::taps, so never an export's) whose page entry carries its device id
// (p._nbid) attaches a Ring here when it is made. The page names the EQs whose display is shown with
// {"cmd":"eqspec","ids":"a,b","pre":"a"} (ids comma separated; "pre": the ones drawn Pre+Post); only those rings are 'on'.
// While on, the thread rendering the EQ copies the mono mix (L+R)/2 of its input (pre) and of its output after the out
// gain (post) into the ring: two stores per frame, no lock, no allocation, no call. The sound is not touched.
// The meter thread (engine_main.cpp's meterLoop, about 60 lines a second) reads every second line (about 30 a second)
// the last 4096 frames of each shown ring that moved since its last report: Blackman window, one complex FFT carries
// pre (real part) and post (imaginary part), magnitudes as the web AnalyserNode gives them (dB = 20 log10(|X| / N)), then
// reduced to P = 200 log-spaced points from 10 Hz to 22 kHz (the loudest bin within each point's band, or between the
// two nearest bins where a band is narrower than a bin). Each point is one byte b: dB = 12 - b / 2 (+12 to -115.5 dB).
// The meter line then carries "eqs":{"<fx id>":["<post, base64 of 200 bytes>"(,"<pre>")], ...}.
// The page asks again at least every 2 s while something is shown; a list older than 6 s is dropped (nothing shown).
#pragma once
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace al {
namespace eqs {

constexpr int P = 200;            // points per curve
constexpr double F0 = 10, F1 = 22000;
constexpr int FN = 4096;          // the transform's length (as the web analysers' fftSize)

struct Ring {
    static constexpr size_t N = 8192;
    std::string id;
    float pre[N] = {}, post[N] = {};
    std::atomic<uint64_t> w{0};
    std::atomic<bool> on{false};
    // task RST-A: a source that is no EQ (a track, the master): its sound after the fader, (L+R)/2, as the post curve
    void mono(const float* L, const float* R, int n) {
        if (!on.load(std::memory_order_relaxed)) return;
        const uint64_t p = w.load(std::memory_order_relaxed);
        for (int i = 0; i < n; i++) post[(p + (uint64_t)i) & (N - 1)] = .5f * (L[i] + R[i]);
        w.store(p + (uint64_t)n, std::memory_order_release);
    }
};
struct Registry {
    std::mutex m;
    std::vector<std::weak_ptr<Ring>> list;      // newest last: a project being loaded takes over its ids
    std::set<std::string> want, wantPre;
    std::chrono::steady_clock::time_point at{};
    uint64_t asks = 0;
};
inline Registry& registry() { static Registry r; return r; }

// on the loading thread (ProEQ::ready)
inline std::shared_ptr<Ring> attach(const std::string& id) {
    auto r = std::make_shared<Ring>(); r->id = id;
    Registry& g = registry(); std::lock_guard<std::mutex> l(g.m);
    for (auto it = g.list.begin(); it != g.list.end();) { if (it->expired()) it = g.list.erase(it); else ++it; }
    r->on.store(g.want.count(id) > 0, std::memory_order_relaxed);
    g.list.push_back(r);
    return r;
}
// the command thread: which EQs are shown ("a,b")
inline void split(const std::string& s, std::set<std::string>& o) {
    o.clear(); size_t a = 0;
    while (a <= s.size()) { size_t b = s.find(',', a); if (b == std::string::npos) b = s.size(); if (b > a) o.insert(s.substr(a, b - a)); a = b + 1; }
}
inline size_t ask(const std::string& ids, const std::string& pre) {
    Registry& g = registry(); std::lock_guard<std::mutex> l(g.m);
    split(ids, g.want); split(pre, g.wantPre); g.at = std::chrono::steady_clock::now(); g.asks++;
    for (auto& w : g.list) if (auto r = w.lock()) r->on.store(g.want.count(r->id) > 0, std::memory_order_relaxed);
    return g.want.size();
}

// the thread rendering the EQ: no lock, no allocation (pre before the EQ works, post after its out gain)
struct Writer {
    uint64_t w0 = 0; bool on = false;
    void pre(Ring* r, const float* L, const float* R, bool mono, int n) {
        on = r && r->on.load(std::memory_order_relaxed); if (!on) return;
        w0 = r->w.load(std::memory_order_relaxed);
        if (mono || !R) for (int i = 0; i < n; i++) r->pre[(w0 + (uint64_t)i) & (Ring::N - 1)] = L[i];
        else for (int i = 0; i < n; i++) r->pre[(w0 + (uint64_t)i) & (Ring::N - 1)] = .5f * (L[i] + R[i]);
    }
    void post(Ring* r, const float* L, const float* R, int n) {
        if (!on) return;
        for (int i = 0; i < n; i++) r->post[(w0 + (uint64_t)i) & (Ring::N - 1)] = .5f * (L[i] + R[i]);
        r->w.store(w0 + (uint64_t)n, std::memory_order_release);
    }
};

// the meter thread
struct Reader {
    struct St { std::shared_ptr<Ring> r; uint64_t rd = 0; };
    std::map<std::string, St> st;
    std::vector<double> win, re, im, cs, sn; std::vector<int> rev;
    struct Pt { int k0, k1; double fk; };   // k1 >= k0: the loudest of bins k0..k1; else between bins floor(fk), floor(fk)+1
    Pt pt[P]; double tRate = 0;
    uint32_t tick = 0;
    uint64_t reports = 0, ns = 0, calls = 0; int shown = 0;
    uint8_t outPost[P], outPre[P];
    double mag2[2][FN / 2 + 1];

    void init() {
        if (!win.empty()) return;
        const double PI = 3.14159265358979323846;
        win.resize(FN); re.resize(FN); im.resize(FN); cs.resize(FN / 2); sn.resize(FN / 2); rev.resize(FN);
        for (int i = 0; i < FN; i++) { const double a = 2 * PI * i / FN; win[i] = .42 - .5 * std::cos(a) + .08 * std::cos(2 * a); }
        int b = 0; while ((1 << b) < FN) b++;
        for (int i = 0; i < FN; i++) { int r = 0; for (int j = 0; j < b; j++) if (i & (1 << j)) r |= 1 << (b - 1 - j); rev[i] = r; }
        for (int i = 0; i < FN / 2; i++) { cs[i] = std::cos(2 * PI * i / FN); sn[i] = -std::sin(2 * PI * i / FN); }
    }
    void table(double rate) {
        if (rate == tRate) return; tRate = rate;
        const double df = rate / FN, st1 = std::log(F1 / F0) / (P - 1);
        for (int i = 0; i < P; i++) {
            const double f = F0 * std::exp(st1 * i), lo = f * std::exp(-st1 / 2), hi = f * std::exp(st1 / 2);
            int k0 = (int)std::ceil(lo / df), k1 = (int)std::floor(hi / df);
            k0 = std::max(1, std::min(FN / 2, k0)); k1 = std::max(0, std::min(FN / 2, k1));
            pt[i] = {k0, k1, std::min((double)FN / 2 - 1, f / df)};
        }
    }
    void fft() {
        for (int i = 0; i < FN; i++) { const int j = rev[i]; if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
        for (int s = 2; s <= FN; s <<= 1) {
            const int h = s >> 1, stp = FN / s;
            for (int i = 0; i < FN; i += s)
                for (int k = 0; k < h; k++) {
                    const double c = cs[k * stp], sg = sn[k * stp]; const int a = i + k, d = a + h;
                    const double tr = re[d] * c - im[d] * sg, ti = re[d] * sg + im[d] * c;
                    re[d] = re[a] - tr; im[d] = im[a] - ti; re[a] += tr; im[a] += ti;
                }
        }
    }
    static uint8_t enc(double p2) {   // |X|^2 / N^2 -> one byte
        const double db = p2 > 1e-30 ? 10 * std::log10(p2) : -300;
        const long b = std::lround((12 - db) * 2); return (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
    }
    void reduce(const double* m, uint8_t* o) const {
        for (int i = 0; i < P; i++) {
            const Pt& q = pt[i]; double v;
            if (q.k1 >= q.k0) { v = 0; for (int k = q.k0; k <= q.k1; k++) v = std::max(v, m[k]); }
            else { const int k = (int)q.fk; const double t = q.fk - k, a = std::sqrt(m[k]), b = std::sqrt(m[k + 1]), u = a + (b - a) * t; v = u * u; }
            o[i] = enc(v);
        }
    }
    // one ring's last FN frames -> outPost (and outPre)
    void analyse(const Ring& r, uint64_t w) {
        const uint64_t a = w - FN;
        for (int i = 0; i < FN; i++) { const size_t k = (size_t)(a + (uint64_t)i) & (Ring::N - 1); re[i] = r.pre[k] * win[i]; im[i] = r.post[k] * win[i]; }
        fft();
        const double nn = 1.0 / (4.0 * FN * FN);   // (|A| / N)^2 with A = (Z(k) +- conj Z(N - k)) / 2: |2A|^2 / (4 N^2)
        for (int k = 0; k <= FN / 2; k++) {
            const int j = (FN - k) & (FN - 1); const double zr = re[k], zi = im[k], yr = re[j], yi = im[j];
            mag2[0][k] = ((zr + yr) * (zr + yr) + (zi - yi) * (zi - yi)) * nn;
            mag2[1][k] = ((zi + yi) * (zi + yi) + (zr - yr) * (zr - yr)) * nn;
        }
        reduce(mag2[1], outPost); reduce(mag2[0], outPre);
    }
    // the spectra that are new since the last call (about 30 a second): P bytes after the EQ and, where asked for, before it
    struct Rep { std::string id; std::vector<uint8_t> post, pre; };
    std::vector<Rep> read(double rate) {
        const auto t0 = std::chrono::steady_clock::now(); calls++;
        std::vector<std::shared_ptr<Ring>> live; std::set<std::string> pre; bool stale = false;
        { Registry& g = registry(); std::lock_guard<std::mutex> l(g.m);
          if (!g.want.empty() && t0 - g.at > std::chrono::seconds(6)) { g.want.clear(); g.wantPre.clear(); stale = true; }
          for (auto& w : g.list) if (auto r = w.lock()) { if (stale) r->on.store(false, std::memory_order_relaxed); if (r->on.load(std::memory_order_relaxed)) live.push_back(r); }
          if (!live.empty()) pre = g.wantPre; }
        shown = (int)live.size();
        if (live.empty()) { st.clear(); return {}; }
        if (++tick & 1) return {};      // about 30 reports a second
        init(); table(rate > 0 ? rate : 48000);
        std::vector<Rep> out;
        for (auto& r : live) {
            St& s = st[r->id];
            if (s.r != r) { s.r = r; s.rd = 0; }
            const uint64_t w = r->w.load(std::memory_order_acquire);
            if (w == s.rd || w < (uint64_t)FN) continue;   // nothing new (stopped, silent path) or not enough yet
            s.rd = w; analyse(*r, w); reports++;
            out.push_back({r->id, {outPost, outPost + P}, {}});
            if (pre.count(r->id)) out.back().pre.assign(outPre, outPre + P);
        }
        for (auto it = st.begin(); it != st.end();) { bool keep = false; for (auto& r : live) if (r->id == it->first) { keep = true; break; } if (keep) ++it; else it = st.erase(it); }
        ns += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
        return out;
    }
    // the same as the meter line's part: "" or ,"eqs":{...}; b64(bytes, n) -> std::string, js(id) -> a JSON string
    template <class B64, class JS> std::string line(double rate, B64 b64, JS js) {
        std::string out;
        for (auto& r : read(rate)) out += (out.empty() ? "" : ",") + js(r.id) + ":[\"" + b64(r.post.data(), P) + "\"" + (r.pre.empty() ? "" : ",\"" + b64(r.pre.data(), P) + "\"") + "]";
        return out.empty() ? "" : ",\"eqs\":{" + out + "}";
    }
};
inline Reader& reader() { static Reader r; return r; }

}  // namespace eqs
}  // namespace al
