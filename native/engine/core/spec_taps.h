// Live pictures of the master and of single tracks for the app's analyser (native/app/arrange/analyser.h).
//
// The app names what it shows with {"cmd":"spectrum","ids":"@master,t3"} (at most SLOTS sources; asked again at least every
// 2 s, a list older than 6 s is dropped). Only those tracks' sound is copied, after the fader and the pan where the meters
// listen: the device's thread adds two stores a frame, no lock, no allocation, and one relaxed load a quantum while
// nothing is shown. The master's samples come from the meter thread, which has them already. The sound is not touched and
// an export's graph is never tapped (its nodes are not bound).
// The meter thread reports 30 times a second, per source that moved:
//   [id, spectrum, scale, frames, corr, mn, mx, mn, mx, mn, mx]
//   spectrum  base64 of P 16-bit values, dB * 256, log-spaced from 20 Hz to 20 kHz: 8192 frames, Blackman window, each
//             point the mean power of its band, smoothed as the web AnalyserNode at 0.82 (0.67 at this rate)
//   frames    base64 of the last 256 frames, interleaved L R signed bytes, scaled so that 127 = scale
//   corr      left/right correlation over about 0.3 s;  mn, mx: lowest and highest sample of the time since the last
//             report, in three parts (the scrolling waveform's columns)
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include "../../third_party/signalsmith/signalsmith-linear/fft.h"

namespace al {
namespace sptap {

constexpr int SLOTS = 8, P = 320, FN = 8192, FR = 256, COLS = 3;

struct Ring {
    static constexpr size_t N = 32768;   // 0.68 s at 48 kHz; read every ~33 ms
    float L[N] = {}, R[N] = {};
    std::atomic<uint64_t> w{0};
    void push(const float* a, const float* b, int n) {
        const uint64_t at = w.load(std::memory_order_relaxed);
        for (int i = 0; i < n; i++) { const size_t k = (size_t)(at + (uint64_t)i) & (N - 1); L[k] = a[i]; R[k] = b[i]; }
        w.store(at + (uint64_t)n, std::memory_order_release);
    }
};
struct Slot { std::atomic<const void*> node{nullptr}; Ring ring; std::string id; uint64_t base = 0; };

struct Registry {
    std::atomic<int> active{0};   // how many tracks are tapped: 0 = the device's thread looks no further
    Slot slot[SLOTS];
    std::mutex m;                 // everything below, and the slots' id and base
    std::map<std::string, const void*> nodes;   // the playing project's tracks
    std::vector<std::string> want;
    std::chrono::steady_clock::time_point at{};
    bool master = false;
    void assign() {   // under m: the wanted ids into the slots; one that stays keeps its slot
        int n = 0;
        for (auto& s : slot) if (!s.id.empty() && std::find(want.begin(), want.end(), s.id) == want.end()) { s.node = nullptr; s.id.clear(); }
        for (auto& id : want) {
            Slot* to = nullptr;
            for (auto& s : slot) if (s.id == id) to = &s;
            if (!to) for (auto& s : slot) if (s.id.empty()) { to = &s; to->id = id; to->base = to->ring.w.load(std::memory_order_acquire); break; }
            if (!to) continue;
            auto it = nodes.find(id);
            to->node = id == "@master" || it == nodes.end() ? nullptr : it->second;
            if (to->node.load()) n++;
        }
        master = std::find(want.begin(), want.end(), "@master") != want.end();
        active.store(n, std::memory_order_release);
    }
};
inline Registry& registry() { static Registry r; return r; }

// the loading thread, while the audio threads are off: the new project's tracks
inline void bind(std::map<std::string, const void*> nodes) {
    Registry& g = registry(); std::lock_guard<std::mutex> l(g.m);
    g.nodes.swap(nodes); g.assign();
}
// the command thread
inline int ask(const std::string& ids) {
    Registry& g = registry(); std::lock_guard<std::mutex> l(g.m);
    g.want.clear(); size_t a = 0;
    while (a <= ids.size()) { size_t b = ids.find(',', a); if (b == std::string::npos) b = ids.size(); if (b > a && g.want.size() < (size_t)SLOTS) g.want.push_back(ids.substr(a, b - a)); a = b + 1; }
    g.at = std::chrono::steady_clock::now(); g.assign();
    return (int)g.want.size();
}
// the device's thread, once a quantum and track
inline void tap(const void* node, const float* a, const float* b, int n) {
    Registry& g = registry();
    if (g.active.load(std::memory_order_relaxed) == 0) return;
    for (auto& s : g.slot) if (s.node.load(std::memory_order_relaxed) == node) { s.ring.push(a, b, n); return; }
}

// the meter thread
struct Reader {
    struct St { uint64_t rd = 0, base = 0; std::vector<float> mag = std::vector<float>(FN / 2 + 1, 0.f); double lr = 0, ll = 0, rr = 0; };
    std::map<std::string, St> st;
    std::vector<float> win, x; std::vector<std::complex<float>> X; signalsmith::linear::RealFFT<float> fft;
    struct Pt { int k0, k1; double fk; }; Pt pt[P]; double rateNow = 0;
    std::chrono::steady_clock::time_point due{}; uint64_t reports = 0, ns = 0;
    int16_t spec[P]; int8_t fr[2 * FR];

    void init() {
        if (!win.empty()) return;
        win.resize(FN); x.resize(FN); X.resize(FN / 2 + 1); fft.resize(FN);
        for (int i = 0; i < FN; i++) { const double a = 2 * 3.14159265358979323846 * i / FN; win[(size_t)i] = (float)(.42 - .5 * std::cos(a) + .08 * std::cos(2 * a)); }
    }
    void table(double rate) {
        if (rate == rateNow) return; rateNow = rate;
        const double df = rate / FN, h = std::log(1000.0) / (P - 1) / 2;
        for (int i = 0; i < P; i++) {
            const double f = 20 * std::exp(2 * h * i);
            pt[i] = {std::max(1, std::min(FN / 2, (int)std::ceil(f * std::exp(-h) / df))), std::min(FN / 2, (int)std::floor(f * std::exp(h) / df)), std::min((double)FN / 2 - 1, f / df)};
        }
    }
    void analyse(const Ring& r, St& s, uint64_t w) {
        for (int i = 0; i < FN; i++) {
            const uint64_t f = w - (uint64_t)FN + (uint64_t)i;   // may wrap below 0 at the start: read as silence
            const bool in = w >= (uint64_t)FN - (uint64_t)i && f >= s.base; const size_t k = (size_t)f & (Ring::N - 1);
            x[(size_t)i] = in ? .5f * (r.L[k] + r.R[k]) * win[(size_t)i] : 0.f;
        }
        fft.fft(x.data(), X.data());
        const float g = 1.f / FN, keep = .67f;
        for (int k = 1; k < FN / 2; k++) { const float re = X[(size_t)k].real(), im = X[(size_t)k].imag(); float& m = s.mag[(size_t)k]; m = keep * m + (1 - keep) * std::sqrt(re * re + im * im) * g; if (!(m > 1e-12f)) m = 0; }
        for (int i = 0; i < P; i++) {
            const Pt& q = pt[i]; double e = 0;
            if (q.k1 >= q.k0) { for (int k = q.k0; k <= q.k1; k++) e += (double)s.mag[(size_t)k] * s.mag[(size_t)k]; e /= q.k1 - q.k0 + 1; }
            else { const int k = (int)q.fk; const double t = q.fk - k, v = s.mag[(size_t)k] * (1 - t) + s.mag[(size_t)k + 1] * t; e = v * v; }
            spec[i] = (int16_t)std::lround(std::max(-120.0, std::min(20.0, e > 1e-12 ? 10 * std::log10(e) : -120.0)) * 256);
        }
    }
    // the reports that are new since the last call (30 a second): P levels (dB x 256), the last FR frames (127 = scale), the
    // correlation, and the lowest and highest sample of each of COLS parts of the time since the last report
    struct Rep { std::string id; std::vector<int16_t> spec; float scale = 0; std::vector<int8_t> frames; float corr = 0; float col[2 * COLS] = {}; };
    std::vector<Rep> read(double rate) {
        struct Live { std::string id; const Ring* r; uint64_t base; }; std::vector<Live> live;
        { Registry& g = registry(); std::lock_guard<std::mutex> l(g.m);
          if (!g.want.empty() && std::chrono::steady_clock::now() - g.at > std::chrono::seconds(6)) { g.want.clear(); g.assign(); }
          for (auto& s : g.slot) if (!s.id.empty()) live.push_back({s.id, &s.ring, s.base}); }
        if (live.empty()) { st.clear(); return {}; }
        const auto t0 = std::chrono::steady_clock::now();   // 30 reports a second, however often the meter line goes out
        if (t0 < due) return {};
        due += std::chrono::microseconds(33333);
        if (due < t0) due = t0 + std::chrono::microseconds(33333 / 2);
        init(); table(rate > 0 ? rate : 48000);
        std::vector<Rep> out;
        for (auto& v : live) {
            auto it = st.find(v.id);
            if (it == st.end() || it->second.base != v.base) { st[v.id] = St(); it = st.find(v.id); it->second.base = it->second.rd = v.base; }
            St& s = it->second; const Ring& r = *v.r;
            const uint64_t w = r.w.load(std::memory_order_acquire);
            if (w == s.rd) continue;   // stopped, or nothing plays through it
            if (w - s.rd > Ring::N / 2) s.rd = w - Ring::N / 2;
            const uint64_t n = w - s.rd; float mn[COLS] = {}, mx[COLS] = {};
            for (uint64_t f = 0; f < n; f++) {
                const size_t k = (size_t)(s.rd + f) & (Ring::N - 1); const float l = r.L[k], q = r.R[k]; const int c = (int)(f * COLS / n);
                mn[c] = std::min(mn[c], std::min(l, q)); mx[c] = std::max(mx[c], std::max(l, q));
                s.lr += (double)l * q; s.ll += (double)l * l; s.rr += (double)q * q;
            }
            const double corr = s.ll > 1e-6 && s.rr > 1e-6 ? s.lr / std::sqrt(s.ll * s.rr) : 0, fade = std::exp(-(double)n / (.3 * rateNow));
            s.lr *= fade; s.ll *= fade; s.rr *= fade; s.rd = w;
            analyse(r, s, w); reports++;
            float pk = 1e-9f;
            for (int f = 0; f < FR; f++) { const size_t k = (size_t)(w - (uint64_t)FR + (uint64_t)f) & (Ring::N - 1); pk = std::max(pk, std::max(std::fabs(r.L[k]), std::fabs(r.R[k]))); }
            for (int f = 0; f < FR; f++) { const size_t k = (size_t)(w - (uint64_t)FR + (uint64_t)f) & (Ring::N - 1); fr[2 * f] = (int8_t)std::lrint(std::max(-127.f, std::min(127.f, r.L[k] / pk * 127))); fr[2 * f + 1] = (int8_t)std::lrint(std::max(-127.f, std::min(127.f, r.R[k] / pk * 127))); }
            Rep p; p.id = v.id; p.spec.assign(spec, spec + P); p.scale = pk > 1e-7f ? pk : 0.f; p.frames.assign(fr, fr + 2 * FR); p.corr = (float)corr;
            for (int c = 0; c < COLS; c++) { p.col[2 * c] = mn[c]; p.col[2 * c + 1] = mx[c]; }
            out.push_back(std::move(p));
        }
        for (auto it = st.begin(); it != st.end();) { bool k = false; for (auto& v : live) if (v.id == it->first) k = true; if (k) ++it; else it = st.erase(it); }
        ns += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
        return out;
    }
    // the same as the meter line's part: "" or ,"sp":[...]
    template <class B64, class JS> std::string line(double rate, B64 b64, JS js) {
        std::string out;
        for (auto& r : read(rate)) {
            char b[200]; int at = snprintf(b, sizeof b, ",%.3f", r.corr); for (float v : r.col) at += snprintf(b + at, sizeof b - (size_t)at, ",%.4f", v);
            char sc[24]; snprintf(sc, sizeof sc, "%.4g", r.scale);
            out += (out.empty() ? "[" : ",[") + js(r.id) + ",\"" + b64((const uint8_t*)r.spec.data(), r.spec.size() * sizeof(int16_t)) + "\"," + sc + ",\"" + b64((const uint8_t*)r.frames.data(), r.frames.size()) + "\"" + b + "]";
        }
        return out.empty() ? "" : ",\"sp\":[" + out + "]";
    }
};
inline Reader& reader() { static Reader r; return r; }
// the meter thread: the master's new frames (nothing while the master is not shown)
inline void master(const float* L, const float* R, size_t mask, uint64_t from, uint64_t to) {
    Registry& g = registry(); Slot* to_ = nullptr;
    { std::lock_guard<std::mutex> l(g.m); if (!g.master) return; for (auto& s : g.slot) if (s.id == "@master") to_ = &s; }
    if (!to_) return;
    for (uint64_t f = from; f < to;) { const size_t k = (size_t)f & mask; const size_t n = std::min<size_t>((size_t)(to - f), mask + 1 - k); to_->ring.push(L + k, R + k, (int)n); f += n; }
}

}  // namespace sptap
}  // namespace al
