// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone.
// Live: from one song to the next without a gap (the set list, 25 Dec 2026). The next song is loaded beside the one that plays and its
// first second is rendered ahead (parts/setlist.inc: the head). The song that plays comes to rest at its seam as at a part's rule that
// says stop (mix/part_clock.h), and at the same sample the device's thread starts the head. While it sounds, the command thread puts
// the next song's graph in the place of the old one, which goes on ringing out here (the tail). The two are added to what the
// project gives: this file is that sum, on the device's thread, and the tail's own thread. No lock and no allocation here.
struct SongHead {   // made by setPrepare, handed to the device's thread as BRG.armed
    uint32_t id = 0; double sr = 0;
    std::vector<float> L, R;                        // the first second as it leaves the device: L[0] is the song's first sample there
    std::unique_ptr<BusGraph> g; Eng::AutoSet* as = nullptr; PartNow pn; PartCfg cfg; uint32_t pass = 1; uint64_t quanta = 0;   // the graph, right after it
    SceneDoc doc; std::string autoText, partsText; std::map<std::string, SceneOpts::Buf> files; std::vector<std::string> skipped; double ms = 0;
    ~SongHead() { delete as; }
};
struct SongBridge {
    // the head. Device's thread: pos, wait; the command thread arms it and takes it back only while no callback runs
    std::atomic<SongHead*> armed{nullptr}; std::atomic<SongHead*> on{nullptr}; std::atomic<uint32_t> started{0};   // started: the id whose first sample is on its way
    long long wait = 0; size_t pos = 0; float g = 1; std::atomic<bool> cut{false}; std::atomic<long long> rest{0};   // rest: samples of it still to come, for the other threads
    // open: the old song is in the tail, the next one not in its place yet: a callback need not wait for that
    // the tail: the song before, at rest. The device's thread renders it until a tenth of a second lies ready, then its own thread does
    static constexpr size_t RN = 1u << 16;
    struct Tail {
        std::unique_ptr<BusGraph> g; Eng::AutoSet* as = nullptr; PartNow pn; PartCfg cfg; uint32_t pass = 1; uint64_t quanta = 0;
        std::vector<float> L = std::vector<float>(RN, 0.f), R = std::vector<float>(RN, 0.f), qL, qR; std::atomic<uint64_t> w{0}, r{0};
        std::atomic<int> who{0};                    // 0: the device's thread renders, 1: the tail's thread, 2: it is over
        long long made = 0, quiet = 0; std::atomic<bool> out{false}; std::atomic<bool> hush{false}; std::atomic<float> g1{1.f};
        ~Tail() { delete as; }
    };
    std::atomic<Tail*> tail{nullptr}; std::thread th; al::Sem sem; std::atomic<bool> run{false}, open{false}; std::atomic<uint64_t> late{0}, seams{0};

    long long left() const { const SongHead* h = on.load(std::memory_order_acquire); return h ? rest.load(std::memory_order_acquire) : 0; }
    // the device's thread: the song that plays came to rest; its last sample leaves `ahead` frames after this callback's first
    void seam(uint32_t id, long long ahead, double rate) {
        SongHead* h = armed.load(std::memory_order_acquire); if (!h || h->id != id || h->sr != rate || !armed.compare_exchange_strong(h, nullptr)) return;
        wait = std::max(0LL, ahead); pos = 0; g = 1; cut.store(false, std::memory_order_relaxed); seams++;
        rest.store(wait + (long long)h->L.size(), std::memory_order_relaxed); on.store(h, std::memory_order_release); started.store(id, std::memory_order_release);
    }
    static void quantum(Tail& t) {   // one more of the old song, resting
        BusGraph* G = t.g.get(); const int Q = G->quantum;
        lvApart = true; partClock(t.pn, t.cfg, Q); G->partNodes(t.pn, t.cfg, nullptr, 0); stampPass(G, 0, nullptr, t.pass);
        if (t.as) applyAutoSet(t.as, G, t.pn.pos, false, 0, nullptr, (double)t.quanta * Q / G->sr, true, t.pass, &t.pn);
        G->renderQuantum((size_t)t.pn.pos, t.qL.data(), t.qR.data()); partWent(t.pn, Q); lvApart = false; t.quanta++;
        put(t, 0, Q);
    }
    static void put(Tail& t, int from, int to) {
        const uint64_t w = t.w.load(std::memory_order_relaxed); const double sr = t.g->sr; const long long longest = (long long)(12 * sr), fade = (long long)(3 * sr); float pk = 0;
        for (int i = from; i < to; i++) {
            const long long k = t.made + i - from; const float a = k < longest - fade ? 1.f : std::max(0.f, (float)(longest - k) / (float)fade);   // what never falls silent fades out
            float l = t.qL[(size_t)i] * a, r = t.qR[(size_t)i] * a; if (!std::isfinite(l) || !std::isfinite(r)) l = r = 0.f;
            t.L[(size_t)(w + (uint64_t)(i - from)) & (RN - 1)] = l; t.R[(size_t)(w + (uint64_t)(i - from)) & (RN - 1)] = r; pk = std::max(pk, std::max(std::fabs(l), std::fabs(r)));
        }
        t.made += to - from; t.quiet = pk < 1e-5f ? t.quiet + (to - from) : 0; t.out = t.quiet > (long long)(sr * 2) || t.made >= longest;
        t.w.store(w + (uint64_t)(to - from), std::memory_order_release);
    }
    bool busy() const { return on.load(std::memory_order_relaxed) || tail.load(std::memory_order_relaxed); }
    // the device's thread, once per callback, after the project's sound is in out
    void mix(float* oL, float* oR, int n, bool playing) {
        if (SongHead* h = on.load(std::memory_order_relaxed)) {
            const bool stop = !playing || cut.load(std::memory_order_relaxed); const size_t N = h->L.size();
            for (int i = 0; i < n && pos < N; i++) {
                if (stop) { g -= 1.f / 240; if (g <= 0) { g = 0; wait = 0; pos = N; break; } }   // Stop or a jump: 5 ms, as the song itself
                if (wait > 0) { wait--; continue; }
                oL[i] += h->L[pos] * g; oR[i] += h->R[pos] * g; pos++;
            }
            rest.store(wait + (long long)(N - pos), std::memory_order_release);
        }
        if (Tail* t = tail.load(std::memory_order_acquire)) {
            if (t->who.load(std::memory_order_acquire) == 0) {
                const uint64_t r = t->r.load(std::memory_order_relaxed), want = (uint64_t)n + (uint64_t)(0.1 * t->g->sr); int most = 2 * (n / t->g->quantum + 1);
                while (!t->out && (t->w.load(std::memory_order_relaxed) - r < (uint64_t)n || (most > 0 && t->w.load(std::memory_order_relaxed) - r < want))) { quantum(*t); most--; }
                if (t->out || t->w.load(std::memory_order_relaxed) - r >= want) t->who.store(1, std::memory_order_release);
            }
            if (t->who.load(std::memory_order_relaxed) == 1) sem.post();
            if (t->who.load(std::memory_order_relaxed) == 2) return;
            const uint64_t r = t->r.load(std::memory_order_relaxed), w = t->w.load(std::memory_order_acquire); const int k = (int)std::min<uint64_t>((uint64_t)n, w - r);
            float a = t->g1.load(std::memory_order_relaxed);
            for (int i = 0; i < k; i++) { if (!playing || t->hush.load(std::memory_order_relaxed)) a = std::max(0.f, a - 1.f / 240); oL[i] += t->L[(size_t)(r + (uint64_t)i) & (RN - 1)] * a; oR[i] += t->R[(size_t)(r + (uint64_t)i) & (RN - 1)] * a; }
            t->g1.store(a, std::memory_order_relaxed);
            if (k < n && !t->out) late++;
            t->r.store(r + (uint64_t)k, std::memory_order_release);
        }
    }
    void work() {   // the tail's thread
        al::npsg::quiet() = true;
        while (run.load()) {
            Tail* t = tail.load(std::memory_order_acquire);
            if (t && t->who.load(std::memory_order_acquire) == 1) {
                const uint64_t r = t->r.load(std::memory_order_acquire), have = t->w.load(std::memory_order_relaxed) - r;
                if (t->g1 <= 0) t->out = true;   // stopped
                if (t->out) { if (!have || t->g1 <= 0) {   // it is over: let go as soon as no callback looks at it
                    t->who.store(2); tail.store(nullptr); bool out = false; for (int i = 0; i < 4000 && !out; i++) { out = !E.inRender.load(); if (!out) std::this_thread::sleep_for(std::chrono::microseconds(50)); }
                    if (out) delete t;
                    return; } }
                else if (have < (uint64_t)(0.2 * t->g->sr)) { quantum(*t); continue; }
            }
            sem.waitMs(20);
        }
    }
};
static SongBridge BRG;
