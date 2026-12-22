// task NGP2 (C++ gaps, 21 Dec 2026): one-shot sounds the app plays outside the song: a sample from the Sample browser, the
// spectral editor's selection (Hear), a device's test sound. Up to 8 at once, each at its own rate (read with linear
// interpolation at the device's rate), mixed into what the device plays AFTER the meters, the listening stage and the click,
// so exports, bounces and every meter are untouched, and they sound whether the song plays or not.
//   {"cmd":"preview","path":"<32-bit float WAV>","gain":0.8}   plays a file (mono or stereo)
//   {"cmd":"preview","stop":true}                               every preview fades out (6 ms)
// The app that links the engine hands samples straight in (thal::previewPlay / previewStop).
// Hand-over without a lock: the command thread puts a sound into a small ring, the device thread takes it, and finished
// sounds go back through a second ring to be freed on the command thread (the device thread never frees memory).
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace al { namespace pv {

struct Sound {
    std::vector<float> L, R;   // R empty = mono
    std::shared_ptr<const std::vector<float>> sL, sR;   // or the caller's own samples, shared (sR null = mono)
    double at = 0;             // where it starts, seconds into the sound
    const std::vector<float>& l() const { return sL ? *sL : L; }
    const std::vector<float>& r() const { return sL ? (sR && sR->size() == sL->size() ? *sR : *sL) : R.empty() ? L : R; }
    double rate = 48000;       // the sound's own rate
    float gain = 1.f;
    uint64_t id = 0;
};

struct Preview {
    static const int RN = 16, VN = 8, FADE = 288;   // ring slots, voices at once, fade-out frames at a stop
    std::atomic<Sound*> in[RN];
    std::atomic<Sound*> done[RN];
    std::atomic<uint64_t> inW{0}, inR{0}, doneW{0}, doneR{0};
    std::atomic<uint64_t> stopGen{0}, nextId{1}, started{0}, finished{0}, dropped{0};
    std::atomic<int> active{0};
    // the device thread only
    struct V { Sound* s = nullptr; double pos = 0; int fade = -1; };
    V v[VN];
    uint64_t seenStop = 0;

    Preview() { for (int i = 0; i < RN; i++) { in[i].store(nullptr); done[i].store(nullptr); } }
    ~Preview() {
        for (int i = 0; i < RN; i++) { delete in[i].load(); delete done[i].load(); }
        for (V& x : v) delete x.s;
    }

    // command thread (one at a time): frees what the device thread finished
    void collect() {
        for (uint64_t r = doneR.load(std::memory_order_relaxed); r != doneW.load(std::memory_order_acquire); ++r) {
            delete done[r % RN].exchange(nullptr);
            doneR.store(r + 1, std::memory_order_release);
        }
    }
    // command thread: a new sound; returns its id (0 = refused: empty, or 16 waiting already)
    uint64_t play(Sound* s) {
        collect();
        if (!s || s->l().empty() || !(s->rate > 0)) { delete s; return 0; }
        const uint64_t w = inW.load(std::memory_order_relaxed);
        if (w - inR.load(std::memory_order_acquire) >= (uint64_t)RN) { delete s; dropped++; return 0; }
        s->id = nextId++;
        const uint64_t id = s->id;
        in[w % RN].store(s, std::memory_order_relaxed);
        inW.store(w + 1, std::memory_order_release);
        return id;
    }
    void stop() { collect(); stopGen++; }
    bool playing() const { return active.load() > 0 || inW.load() != inR.load(); }

    // device thread: give a finished sound back (if the ring is full it is kept and freed at the next free slot)
    void retire(V& x) {
        const uint64_t w = doneW.load(std::memory_order_relaxed);
        if (w - doneR.load(std::memory_order_acquire) >= (uint64_t)RN) return;   // try again next callback
        done[w % RN].store(x.s, std::memory_order_relaxed);
        doneW.store(w + 1, std::memory_order_release);
        x.s = nullptr; x.fade = -1; finished++;
    }
    // device thread, once per callback: adds every playing sound to L R (frames at deviceRate)
    void mix(float* L, float* R, int frames, double deviceRate) {
        if (!(deviceRate > 0)) return;
        for (V& x : v) if (x.s && x.fade == 0) retire(x);   // a retire the full ring refused
        const uint64_t sg = stopGen.load(std::memory_order_relaxed);
        if (sg != seenStop) { seenStop = sg; for (V& x : v) if (x.s && x.fade < 0) x.fade = FADE; }
        for (uint64_t r = inR.load(std::memory_order_relaxed); r != inW.load(std::memory_order_acquire); ++r) {
            Sound* s = in[r % RN].exchange(nullptr);
            inR.store(r + 1, std::memory_order_release);
            if (!s) continue;
            V* slot = nullptr;
            for (V& x : v) if (!x.s) { slot = &x; break; }
            if (!slot) {   // all 8 busy: the oldest-started (lowest id) gives way at once
                for (V& x : v) if (!slot || x.s->id < slot->s->id) slot = &x;
                retire(*slot);
                if (slot->s) { dropped++; continue; }   // could not give it back this callback: the new one waits no further
            }
            slot->s = s; slot->pos = std::max(0.0, s->at * s->rate); slot->fade = -1; started++;
        }
        int n = 0;
        for (V& x : v) {
            if (!x.s) continue;
            Sound& s = *x.s;
            const double step = s.rate / deviceRate;
            const size_t len = s.l().size();
            const float* sl = s.l().data();
            const float* sr = s.r().data();
            for (int i = 0; i < frames; i++) {
                const size_t k = (size_t)x.pos;
                if (k + 1 >= len) { x.pos = (double)len; break; }
                const float t = (float)(x.pos - (double)k);
                float g = s.gain;
                if (x.fade >= 0) { if (x.fade == 0) break; g *= (float)x.fade / FADE; x.fade--; }
                L[i] += (sl[k] + (sl[k + 1] - sl[k]) * t) * g;
                R[i] += (sr[k] + (sr[k + 1] - sr[k]) * t) * g;
                x.pos += step;
            }
            if (x.pos + 1 >= (double)len || x.fade == 0) { x.fade = 0; retire(x); }
            if (x.s) n++;
        }
        active.store(n, std::memory_order_relaxed);
    }
};

}}  // namespace al::pv
