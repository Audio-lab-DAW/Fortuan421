// task NP 26 (lane V, alengine 0.98): the Capture panel's sound buffer ("keep what you just heard") on what 421Thalamus plays.
// The web engine taps its own master (al-retro worklet); while 421Thalamus plays, that master is silent or asleep, so the
// mix capture kept silence. This ring holds the last `sec` seconds of what the project plays, taken at the meters' point
// (after the master chain, before the listening stage and the click, as the web tap), plus one peak per 128 frames for
// the panel's waveform. The device's thread only writes (push); the command thread swaps the ring and reads.
// task RECB: the ring takes the mix or the audio input (from), each on its own device thread (feed), and stands still in
// silence (np_gate.h). Positions (w, a block = 128 frames) count from the ring's start, so a reader asks only for what is new.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>
#include "np_gate.h"

namespace al { namespace np {

struct Retro {
    struct Buf {
        size_t n = 0; std::vector<float> L, R, P;   // n frames; P: one peak per 128 frames
        std::atomic<uint64_t> w{0};                 // frames written so far (the next write goes to w % n)
        double rate = 48000; int sec = 0;
        SilenceGate gate;                           // the writer's
        std::atomic<bool> live{false};              // sound is coming in
        std::atomic<double> beat{NAN};              // the song's beat at w (NaN = the song stood)
    };
    std::atomic<Buf*> cur{nullptr};
    std::unique_ptr<Buf> own;
    std::atomic<int> inPush{0};
    std::atomic<int> from{0};                       // 0 = what the project plays, 1 = the audio input
    int gen = 0;                                    // a new ring: a reader starts over

    // device's thread, once per callback (src 4 only)
    void push(const float* l, const float* r, int frames) {
        inPush.fetch_add(1, std::memory_order_seq_cst);
        Buf* b = cur.load(std::memory_order_acquire);
        if (b && b->n) {
            uint64_t w = b->w.load(std::memory_order_relaxed);
            for (int i = 0; i < frames; i++) {
                const size_t k = (size_t)(w % b->n); const float a = l[i], c = r[i];
                b->L[k] = a; b->R[k] = c;
                float& p = b->P[k >> 7]; if ((k & 127) == 0) p = 0.f;   // a block starts again from nothing
                const float x = std::max(std::fabs(a), std::fabs(c)); if (x > p) p = x;
                w++;
            }
            b->w.store(w, std::memory_order_release);
        }
        inPush.fetch_sub(1, std::memory_order_seq_cst);
    }
    // a device's thread: its block, when the ring listens to it (who as in from) and it is not silence
    // beat = the song's beat at the block's end
    void feed(int who, const float* l, const float* r, int frames, double beat) {
        inPush.fetch_add(1, std::memory_order_seq_cst);
        Buf* b = from.load(std::memory_order_seq_cst) == who ? cur.load(std::memory_order_acquire) : nullptr;
        if (b && b->n) { if (b->gate.pass(l, r, frames)) { push(l, r, frames); b->beat.store(beat, std::memory_order_release); } b->live.store(b->gate.active(), std::memory_order_relaxed); }
        inPush.fetch_sub(1, std::memory_order_seq_cst);
    }
    // command thread: listen to the other source, with an empty ring of the same length
    bool listen(int who, int sec, double rate) {
        if (from.load() != who) { set(0, rate); from.store(who, std::memory_order_seq_cst); }
        return set(sec, rate);
    }
    // command thread: sec 0 = off; the same sec and rate keep what is there
    bool set(int sec, double rate) {
        sec = std::max(0, std::min(600, sec));
        Buf* b = cur.load();
        if (sec > 0 && b && b->sec == sec && std::fabs(b->rate - rate) < 0.5) return true;
        std::unique_ptr<Buf> nb;
        if (sec > 0) {
            nb.reset(new Buf()); nb->rate = rate; nb->sec = sec; nb->gate.rate = rate; gen++;
            nb->n = (size_t)std::llround(rate * sec); nb->n = (nb->n + 127) / 128 * 128;
            try { nb->L.assign(nb->n, 0.f); nb->R.assign(nb->n, 0.f); nb->P.assign(nb->n / 128, 0.f); } catch (...) { return false; }
        }
        cur.store(nb.get(), std::memory_order_release);
        // the old ring goes once the device's thread is surely past it (a callback is short; 200 ms at most)
        for (int i = 0; i < 100 && inPush.load(std::memory_order_seq_cst); i++) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        own = std::move(nb);
        return true;
    }
    int sec() const { Buf* b = cur.load(); return b ? b->sec : 0; }
    double fill() const { Buf* b = cur.load(); return b && b->n ? std::min(1.0, (double)b->w.load() / (double)b->n) : 0.0; }
    // B peaks, oldest to newest over the whole ring (0 where nothing was written yet), as the web worklet's
    std::vector<float> peaks(int B) const {
        std::vector<float> out((size_t)std::max(0, B), 0.f); Buf* b = cur.load(std::memory_order_acquire);
        if (!b || !b->n || B <= 0) return out;
        const uint64_t w = b->w.load(std::memory_order_acquire); const size_t np = b->P.size();
        const uint64_t fb = std::min<uint64_t>(w, b->n) / 128; const uint64_t wp = w / 128;
        for (int j = 0; j < B; j++) {
            const size_t s0 = (size_t)j * np / (size_t)B, s1 = std::max(s0 + 1, (size_t)(j + 1) * np / (size_t)B); float m = 0.f;
            for (size_t q = s0; q < s1; q++) { const uint64_t age = np - q; if (age > fb) continue; const size_t ix = (size_t)((wp + np * 2 - age) % np); if (b->P[ix] > m) m = b->P[ix]; }
            out[(size_t)j] = m;
        }
        return out;
    }
    uint64_t written() const { Buf* b = cur.load(); return b ? b->w.load() : 0; }
    // the position and the song's beat there, as one pair
    uint64_t at(double& beat) const {
        beat = NAN; Buf* b = cur.load(); if (!b) return 0;
        for (int i = 0; i < 20; i++) { const uint64_t w = b->w.load(); beat = b->beat.load(); std::this_thread::sleep_for(std::chrono::microseconds(50)); if (b->w.load() == w && (b->beat.load() == beat || (std::isnan(beat) && std::isnan(b->beat.load())))) return w; }
        return b->w.load();
    }
    bool live() const { Buf* b = cur.load(); return b && b->live.load(); }
    // whole blocks written so far, and the peaks from block `first` on, `per` blocks to a value; first moves up to what the ring still has
    std::vector<float> since(uint64_t& first, int per) const {
        std::vector<float> out; Buf* b = cur.load(std::memory_order_acquire); if (!b || !b->n || per < 1) return out;
        const uint64_t np = b->P.size(), wb = b->w.load(std::memory_order_acquire) / 128, p = (uint64_t)per;
        const uint64_t old = wb > np ? wb - np : 0; first = std::max(first, (old + p - 1) / p);
        for (uint64_t j = first; (j + 1) * p <= wb; j++) { float m = 0.f; for (uint64_t q = j * p; q < (j + 1) * p; q++) m = std::max(m, b->P[(size_t)(q % np)]); out.push_back(m); }
        return out;
    }
    // the last n frames (fewer when the ring holds fewer), interleaved stereo; end = the position they stop at (now)
    size_t last(size_t n, std::vector<float>& st, double& rate, uint64_t end = ~0ull) const {
        st.clear(); Buf* b = cur.load(std::memory_order_acquire); if (!b || !b->n) return 0;
        rate = b->rate;
        const uint64_t w = b->w.load(std::memory_order_acquire);
        // keep a little away from the writer: the oldest 1024 frames of a full ring may be overwritten while copying
        const uint64_t have = std::min<uint64_t>(w, b->n > 2048 ? b->n - 1024 : b->n);
        end = std::min(end, w); if (end <= w - have) return 0;
        n = (size_t)std::min<uint64_t>(n, end - (w - have)); st.resize(n * 2);
        for (size_t i = 0; i < n; i++) { const size_t k = (size_t)((end - n + i) % b->n); st[2 * i] = b->L[k]; st[2 * i + 1] = b->R[k]; }
        return n;
    }
};

}}  // namespace al::np
