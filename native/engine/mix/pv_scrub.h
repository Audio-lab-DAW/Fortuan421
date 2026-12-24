// Scrubbing: the song's own sound under a hand that moves over the ruler. The app hands in a stretch of the mix, rendered
// offline, and says where the hand is; the voice runs after it, forwards or backwards, as fast as the hand goes (as a tape
// does), and fades to silence while the hand rests. Mixed in beside the previews (pv_preview.h), past every meter.
// No lock and no memory work on the device thread: a new stretch comes through one slot, the one before goes back through another.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace al { namespace pv {

struct Scrub {
    struct Stretch { std::shared_ptr<const std::vector<float>> L, R; double rate = 48000, from = 0; };
    static constexpr double LAG = 0.05;    // seconds the sound runs behind the hand: smooth between two moves of the mouse
    static constexpr double FASTEST = 8;   // times the usual speed
    static constexpr double SLOWEST = 0.04;   // slower than this is rest
    std::atomic<Stretch*> in{nullptr}, out{nullptr};
    std::atomic<double> want{-1}, at{-1};
    std::atomic<bool> on{false}, live{false};
    // the device thread only
    Stretch* cur = nullptr;
    double pos = -1;
    float g = 0;

    ~Scrub() { delete in.load(); delete out.load(); delete cur; }

    // ---- the app's side, one call at a time
    void sound(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R, double rate, double from) {
        delete out.exchange(nullptr);
        if (!L || L->empty() || !(rate > 0)) return;
        auto* s = new Stretch();
        s->R = R && R->size() == L->size() ? std::move(R) : L;
        s->L = std::move(L); s->rate = rate; s->from = from;
        delete in.exchange(s);   // one that was never picked up
        on.store(true, std::memory_order_release);
    }
    void to(double sec) { want.store(sec, std::memory_order_relaxed); }
    void stop() { delete out.exchange(nullptr); want.store(-1, std::memory_order_relaxed); on.store(false, std::memory_order_release); }
    double where() const { return at.load(std::memory_order_relaxed); }

    // ---- the device thread
    bool active() const { return on.load(std::memory_order_acquire) || live.load(std::memory_order_relaxed); }
    void mix(float* l, float* r, int frames, double deviceRate) {
        if (!(deviceRate > 0)) return;
        if (!out.load(std::memory_order_acquire))   // the slot back is free: the next stretch may come in
            if (Stretch* s = in.exchange(nullptr, std::memory_order_acq_rel)) { out.store(cur, std::memory_order_release); cur = s; }
        const double w = want.load(std::memory_order_relaxed);
        const bool run = on.load(std::memory_order_acquire) && cur && w >= 0;
        if (run && (pos < 0 || std::fabs(w - pos) > 2)) pos = w;   // the first place, or a jump
        const double step = 1 / deviceRate;
        const float fade = (float)(step / 0.006);
        for (int i = 0; i < frames; i++) {
            double v = 0;
            if (run) { v = std::max(-FASTEST, std::min(FASTEST, (w - pos) / LAG)); pos += v * step; }
            const float aim = run && std::fabs(v) > SLOWEST ? (float)std::min(1.0, std::fabs(v) * 4) : 0.f;
            g += std::max(-fade, std::min(fade, aim - g));
            if (g <= 0 || !cur) continue;
            const double x = (pos - cur->from) * cur->rate;
            const auto& L = *cur->L; const auto& R = *cur->R;
            if (x < 0 || x + 1 >= (double)L.size()) continue;
            const size_t n = (size_t)x; const float t = (float)(x - (double)n);
            l[i] += (L[n] + (L[n + 1] - L[n]) * t) * g;
            r[i] += (R[n] + (R[n + 1] - R[n]) * t) * g;
        }
        at.store(pos, std::memory_order_relaxed);
        if (!run && g <= 0) pos = -1;
        live.store(g > 0, std::memory_order_relaxed);
    }
};

}}  // namespace al::pv
