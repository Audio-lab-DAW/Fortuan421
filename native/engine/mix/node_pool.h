// The song over all processor cores: a small pool of threads that runs a graph of jobs (one job = one track, group or return
// for one quantum), used by the playback path (thalamus/parts/twobuf.inc) and by exports (parts/bounce.inc).
//
// The scheme is Ardour's: every job knows how many jobs it still waits for; the ones that wait for nothing go on a queue, any
// thread takes the next one, and a finished job counts down the ones it feeds. Each job writes only its own node, and a node
// adds its inputs in its own fixed order, so the sound is the same, bit for bit, whatever thread runs what and when.
//
// No lock and no allocation while running. The queue is one array: a job goes on it once per run, so a place is written once.
// Head and tail carry the run's number, so a thread that wakes late can never take a job of a run that is over. A thread with
// nothing to do looks for about 20 microseconds, then sleeps on its own semaphore until somebody has work for it; the thread
// that calls run() works too, so with one thread nothing here is used at all.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>
#include <utility>
#include <vector>
#if defined(_WIN32)
extern "C" {   // as <windows.h> declares them (not included: its macros near, far, min and max)
struct _SECURITY_ATTRIBUTES;
__declspec(dllimport) void* __stdcall CreateSemaphoreW(struct _SECURITY_ATTRIBUTES*, long, long, const wchar_t*);
__declspec(dllimport) int __stdcall ReleaseSemaphore(void*, long, long*);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void*, unsigned long);
__declspec(dllimport) int __stdcall CloseHandle(void*);
}
#elif defined(__APPLE__)
#include <dispatch/dispatch.h>
#include <sys/sysctl.h>
#else
#include <semaphore.h>
#include <time.h>
#endif
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#endif

namespace al {

// a semaphore an audio thread may post
class Sem {
public:
    Sem(const Sem&) = delete;
    Sem& operator=(const Sem&) = delete;
#if defined(_WIN32)
    Sem() : h_(CreateSemaphoreW(nullptr, 0, 0x7fffffffL, nullptr)) {}
    ~Sem() { CloseHandle(h_); }
    void post() { ReleaseSemaphore(h_, 1, nullptr); }
    void wait() { WaitForSingleObject(h_, 0xFFFFFFFFul); }
    void waitMs(int ms) { WaitForSingleObject(h_, (unsigned long)ms); }
private:
    void* h_;
#elif defined(__APPLE__)
    Sem() : s_(dispatch_semaphore_create(0)) {}
    ~Sem() { dispatch_release(s_); }
    void post() { dispatch_semaphore_signal(s_); }
    void wait() { dispatch_semaphore_wait(s_, DISPATCH_TIME_FOREVER); }
    void waitMs(int ms) { dispatch_semaphore_wait(s_, dispatch_time(DISPATCH_TIME_NOW, (int64_t)ms * 1000000)); }
private:
    dispatch_semaphore_t s_;
#else
    Sem() { sem_init(&s_, 0, 0); }
    ~Sem() { sem_destroy(&s_); }
    void post() { sem_post(&s_); }
    void wait() { while (sem_wait(&s_) != 0) {} }
    void waitMs(int ms) {
        timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_nsec += (long)ms * 1000000; t.tv_sec += t.tv_nsec / 1000000000; t.tv_nsec %= 1000000000;
        sem_timedwait(&s_, &t);
    }
private:
    sem_t s_;
#endif
};

inline void cpuRelax() {
#if defined(__x86_64__) || defined(_M_X64)
    _mm_pause();
#elif defined(__aarch64__) && !defined(_MSC_VER)
    __asm__ volatile("yield");
#endif
}

// How many threads make the sound ahead when the setting says Automatic. One full-speed core stays free for the window (the
// frame rate comes first); on Apple's chips only the fast cores are counted.
inline int autoThreads() {
    static const int n = [] {
        const int all = std::max(1, (int)std::thread::hardware_concurrency()); int fast = std::max(1, all / 2);
#if defined(__APPLE__)
        int v = 0; size_t s = sizeof v;
        if (sysctlbyname("hw.perflevel0.physicalcpu", &v, &s, nullptr, 0) == 0 && v > 0) fast = v;
        else { v = 0; s = sizeof v; if (sysctlbyname("hw.physicalcpu", &v, &s, nullptr, 0) == 0 && v > 0) fast = v; }
#endif
        return std::min(all, std::max(2, std::min(12, fast - 1)));
    }();
    return n;
}

// The jobs and who waits for whom: after[start[i] .. start[i + 1]) are the jobs that wait for job i.
struct JobPlan {
    std::vector<int> start, after, order;   // order: every job, the ones to start with first when several are ready
    void make(int n, const std::vector<std::pair<int, int>>& edges) {   // first before second
        start.assign((size_t)n + 1, 0); after.assign(edges.size(), 0); order.resize((size_t)n);
        for (auto& e : edges) start[(size_t)e.first + 1]++;
        for (int i = 0; i < n; i++) { start[(size_t)i + 1] += start[(size_t)i]; order[(size_t)i] = i; }
        std::vector<int> at(start.begin(), start.end() - 1);
        for (auto& e : edges) after[(size_t)at[(size_t)e.first]++] = e.second;
    }
    int size() const { return (int)order.size(); }
};

class NodePool {
public:
    static constexpr int MAXT = 16, MAXJ = 512;   // threads (the caller among them); jobs of one run
    using Fn = void (*)(void* ctx, int job, int worker);   // worker: 0 = the thread that called run()
    // begin/end/tick run on every extra thread: at its start, at its end, and each time it wakes (to join the device's audio group)
    struct Hooks { std::function<void(int)> begin, end, tick; };

    explicit NodePool(int threads, Hooks h = {}) : hooks_(std::move(h)) {
        n_ = std::max(1, std::min(MAXT, threads));
        for (int w = 1; w < n_; w++) th_.emplace_back([this, w] { work(w); });
    }
    ~NodePool() {
        quit_.store(true, std::memory_order_seq_cst);
        for (int w = 1; w < n_; w++) sem_[w].post();
        for (auto& t : th_) t.join();
    }
    int threads() const { return n_; }
    uint64_t wakes() const { return wakes_.load(std::memory_order_relaxed); }
    void nudge() { for (int w = 1; w < n_; w++) sem_[w].post(); }   // every thread runs its tick soon

    // Runs every job not in `skip` (may be null) once, on at most `threads` threads; returns when all are done. One caller at a time.
    void run(const JobPlan& p, const uint8_t* skip, Fn fn, void* ctx, int threads) {
        const int N = p.size(); if (N > MAXJ) return;
        int todo = 0;
        for (int i = 0; i < N; i++) if (!skip || !skip[i]) { todo++; wait_[i].store(0, std::memory_order_relaxed); }
        if (!todo) return;
        for (int i = 0; i < N; i++) if (!skip || !skip[i]) for (int k = p.start[i]; k < p.start[i + 1]; k++) { const int j = p.after[k]; if (!skip || !skip[j]) wait_[j].store(wait_[j].load(std::memory_order_relaxed) + 1, std::memory_order_relaxed); }
        plan_ = &p; skip_ = skip; fn_ = fn; ctx_ = ctx; limit_.store(std::min(n_, std::max(1, threads)), std::memory_order_seq_cst);
        left_.store(todo, std::memory_order_relaxed);
        const uint64_t e = (uint64_t)(++run_) << 32; int r = 0;
        for (int i : p.order) if ((!skip || !skip[i]) && wait_[i].load(std::memory_order_relaxed) == 0) place_[r++].store(e | (uint64_t)i, std::memory_order_relaxed);
        tail_.store(e | (uint64_t)r, std::memory_order_seq_cst);
        head_.store(e, std::memory_order_seq_cst);   // from here the other threads may take jobs of this run
        wake(r - 1);
        int spins = 0;
        while (left_.load(std::memory_order_acquire) > 0) {
            if (one(0)) spins = 0;
            else if (++spins < 2000) cpuRelax();
            else std::this_thread::yield();   // a thread with one of our jobs was put aside by the system: give it the core
        }
    }

private:
    bool one(int w) {   // takes one job and runs it; false: nothing is ready
        uint64_t h = head_.load(std::memory_order_acquire);
        for (;;) {
            const uint64_t t = tail_.load(std::memory_order_acquire);
            if ((t >> 32) != (h >> 32) || (uint32_t)h >= (uint32_t)t) return false;
            if (head_.compare_exchange_weak(h, h + 1, std::memory_order_acq_rel, std::memory_order_acquire)) break;
        }
        uint64_t v; while (((v = place_[(uint32_t)h].load(std::memory_order_acquire)) >> 32) != (h >> 32)) cpuRelax();   // its place is being written
        const int job = (int)(uint32_t)v;
        fn_(ctx_, job, w);   // the run cannot end before this job is counted, so everything run() set stays as it is
        const JobPlan& p = *plan_; int ready = 0;
        for (int k = p.start[job]; k < p.start[job + 1]; k++) {
            const int j = p.after[k]; if (skip_ && skip_[j]) continue;
            if (wait_[j].fetch_sub(1, std::memory_order_acq_rel) != 1) continue;
            const uint64_t at = tail_.fetch_add(1, std::memory_order_seq_cst);
            place_[(uint32_t)at].store((at & ~0xFFFFFFFFull) | (uint64_t)j, std::memory_order_release); ready++;
        }
        if (ready > 1) wake(ready - 1);
        left_.fetch_sub(1, std::memory_order_acq_rel);
        return true;
    }
    bool any() const { const uint64_t h = head_.load(std::memory_order_seq_cst), t = tail_.load(std::memory_order_seq_cst); return (h >> 32) == (t >> 32) && (uint32_t)h < (uint32_t)t; }
    void wake(int k) {   // up to k sleeping threads, the first ones first
        if (k <= 0) return;
        const int lim = limit_.load(std::memory_order_relaxed); uint32_t m = idle_.load(std::memory_order_seq_cst);
        for (int w = 1; w < lim && k > 0; w++) if (m & (1u << w)) if (idle_.fetch_and(~(1u << w), std::memory_order_seq_cst) & (1u << w)) { sem_[w].post(); wakes_.fetch_add(1, std::memory_order_relaxed); k--; }
    }
    void work(int w) {
        if (hooks_.begin) hooks_.begin(w);
        while (!quit_.load(std::memory_order_acquire)) {
            auto since = std::chrono::steady_clock::now(); int spins = 0;
            while (w < limit_.load(std::memory_order_relaxed)) {
                if (one(w)) { since = std::chrono::steady_clock::now(); spins = 0; continue; }
                cpuRelax();
                if ((++spins & 31) == 0 && std::chrono::steady_clock::now() - since > std::chrono::microseconds(20)) break;
            }
            idle_.fetch_or(1u << w, std::memory_order_seq_cst);   // from here wake() sees this thread; what came before is seen below
            if (!quit_.load(std::memory_order_seq_cst) && !(w < limit_.load(std::memory_order_seq_cst) && any())) sem_[w].wait();
            idle_.fetch_and(~(1u << w), std::memory_order_seq_cst);
            if (hooks_.tick) hooks_.tick(w);
        }
        if (hooks_.end) hooks_.end(w);
    }

    int n_ = 1; Hooks hooks_; std::vector<std::thread> th_;
    Sem sem_[MAXT]; std::atomic<uint32_t> idle_{0}; std::atomic<int> limit_{1}; std::atomic<bool> quit_{false}; std::atomic<uint64_t> wakes_{0};
    const JobPlan* plan_ = nullptr; const uint8_t* skip_ = nullptr; Fn fn_ = nullptr; void* ctx_ = nullptr; uint32_t run_ = 0;
    alignas(64) std::atomic<uint64_t> head_{0};
    alignas(64) std::atomic<uint64_t> tail_{0};
    alignas(64) std::atomic<int> left_{0};
    std::atomic<uint64_t> place_[MAXJ] = {}; std::atomic<int> wait_[MAXJ] = {};
};

}  // namespace al
