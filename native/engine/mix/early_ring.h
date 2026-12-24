// Sound from before Record (alengine 1.77, Ilja, 24 Dec 2026): the last seconds of the input channels that armed tracks take, kept
// all the time, so that a take can begin before Record was pressed. The input's thread only writes (push: no lock, no allocation);
// everything that makes, frees or copies happens under `m` on other threads. Positions count input frames since the ring began.
// The buffer that is about to be overwritten stays readable for SLACK more seconds, which is what a reader has to copy in.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace al {

struct EarlyRing {
    static constexpr int CH = 64; static constexpr double SLACK = 2, STALL = 1;
    std::mutex m;                                                     // the command thread and a take's writer
    std::atomic<bool> on{false};                                      // the open input is the one that is kept
    std::atomic<uint64_t> w{0}, base{0};                              // frames so far; from where on they are one piece
    std::atomic<uint64_t> songW{0}; std::atomic<double> songBeat{NAN};   // the last buffer's end that came in while the song played, and its beat
    int sec = 0; double rate = 0;

    // the input's thread. beat: the song's beat at this buffer's end (NAN: it stands)
    void push(const float* const* in, int ch, int n, double beat, int64_t nowNs) {
        busy.fetch_add(1, std::memory_order_seq_cst);
        const size_t N = cap.load(std::memory_order_acquire);
        if (on.load(std::memory_order_seq_cst) && N && (size_t)n < N) {
            uint64_t p = w.load(std::memory_order_relaxed);
            const double gap = last > 0 ? (double)(nowNs - last) * 1e-9 * rate - n : 0;
            if (last == 0 || gap > STALL * rate) base.store(p, std::memory_order_release);   // the input was away: what was before does not join
            else if (gap > 4.0 * n) {   // a short stall (another buffer size): silence for it, so what is before stays in place
                const uint64_t g = (uint64_t)gap;
                for (int c = 0; c < CH; c++) if (float* d = at[c].load(std::memory_order_acquire)) for (uint64_t i = 0; i < g; i++) d[(p + i) % N] = 0.f;
                p += g;
            }
            last = nowNs;
            const size_t k = (size_t)(p % N), a = std::min((size_t)n, N - k);
            for (int c = 0; c < CH; c++) {
                float* d = at[c].load(std::memory_order_acquire); if (!d) continue;
                if (c < ch) { std::copy(in[c], in[c] + a, d + k); std::copy(in[c] + a, in[c] + n, d); }
                else { std::fill(d + k, d + k + a, 0.f); std::fill(d, d + (n - a), 0.f); }
            }
            w.store(p + (uint64_t)n, std::memory_order_release);
            if (beat == beat) { songBeat.store(beat, std::memory_order_relaxed); songW.store(p + (uint64_t)n, std::memory_order_release); }
        }
        busy.fetch_sub(1, std::memory_order_seq_cst);
    }

    // command thread, m held: seconds, the input's rate and the channels to keep. Channels that stay keep their sound; 0 s frees everything
    bool set(int s, double r, uint64_t chans) {
        if (s <= 0 || r <= 0) chans = 0;
        if (chans && (s != sec || std::fabs(r - rate) > 0.5)) { drop(~0ull); sec = s; rate = r; }
        drop(~chans);
        if (!chans) { on = false; settle(); sec = 0; rate = 0; cap = 0; w = base = songW = 0; songBeat = NAN; last = 0; return true; }
        const size_t N = (size_t)std::llround((s + SLACK) * r);
        if (!cap.load()) cap.store(N, std::memory_order_release);
        try {
            for (int c = 0; c < CH; c++) if ((chans >> c & 1) && !at[c].load()) { own[c].assign(N, 0.f); from[c] = w.load(); at[c].store(own[c].data(), std::memory_order_release); }
        } catch (...) { return false; }
        return true;
    }
    // command thread, the input stopped or not the one kept: what is held is over
    void cut() { on.store(false, std::memory_order_seq_cst); settle(); last = 0; base.store(w.load()); }
    uint64_t channels() const { uint64_t x = 0; for (int c = 0; c < CH; c++) if (at[c].load()) x |= 1ull << c; return x; }
    // m held: the stereo frames of channels a and b from up to `sec` seconds before position `end` until there, oldest first
    size_t before(uint64_t end, int a, int b, std::vector<float>& st) const {
        st.clear(); const size_t N = cap.load(); if (!N || a < 0 || b < 0 || a >= CH || b >= CH) return 0;
        const float *l = at[a].load(), *r = at[b].load(); const uint64_t now = w.load(std::memory_order_acquire);
        if (!l || !r || end > now) return 0;
        uint64_t f = std::max({base.load(std::memory_order_acquire), from[a], from[b]});
        const uint64_t want = (uint64_t)std::llround(sec * rate), safe = N - (size_t)(SLACK * rate / 2);
        if (end > want) f = std::max(f, end - want);
        if (now > safe) f = std::max(f, now - safe);
        if (f >= end) return 0;
        const size_t n = (size_t)(end - f); st.resize(2 * n);
        for (size_t i = 0; i < n; i++) { const size_t k = (size_t)((f + i) % N); st[2 * i] = l[k]; st[2 * i + 1] = r[k]; }
        return n;
    }

private:
    std::atomic<float*> at[CH] = {}; std::vector<float> own[CH]; uint64_t from[CH] = {};
    std::atomic<size_t> cap{0}; std::atomic<int> busy{0}; int64_t last = 0;   // last: the input's thread's (or nobody's: cut, set)
    void settle() const { for (int i = 0; i < 2000 && busy.load(std::memory_order_seq_cst); i++) std::this_thread::sleep_for(std::chrono::microseconds(100)); }
    void drop(uint64_t chans) {
        bool any = false;
        for (int c = 0; c < CH; c++) if ((chans >> c & 1) && at[c].load()) { at[c].store(nullptr, std::memory_order_seq_cst); any = true; }
        if (any) settle();
        for (int c = 0; c < CH; c++) if ((chans >> c & 1) && !at[c].load()) std::vector<float>().swap(own[c]);
        if (chans == ~0ull) { const bool was = on.exchange(false); settle(); cap = 0; base = w.load(); last = 0; on = was; }
    }
};

}  // namespace al
