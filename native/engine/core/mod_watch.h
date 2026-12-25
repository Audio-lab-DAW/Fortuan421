// What a modulated knob gets right now, for the picture (Fortuan Native, 25 Dec 2026). The app and the engine are one program, so
// the audio thread only leaves its numbers here and the picture reads them: a list written as text would be late and cost more.
// A slot is found by its name on the thread that takes commands (or the picture's); the audio thread holds the slot itself.
#pragma once
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace al {

struct ModWatch {
    static constexpr int N = 12;
    std::atomic<double> v[N] = {};
    std::atomic<long long> ms{-1};   // when it was written last (-1: never)
    static long long clock() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    void put(const double* x, int n) { for (int i = 0; i < n && i < N; i++) v[i].store(x[i], std::memory_order_relaxed); ms.store(clock(), std::memory_order_release); }
    bool fresh() const { const long long t = ms.load(std::memory_order_acquire); return t >= 0 && clock() - t < 250; }   // the engine is at it
};
struct ModWatches { std::mutex m; std::map<std::string, std::weak_ptr<ModWatch>> list; };
inline ModWatches& modWatches() { static ModWatches w; return w; }
inline std::shared_ptr<ModWatch> modWatch(const std::string& name, bool make) {   // make false: null when no engine writes it. Not on an audio thread
    ModWatches& W = modWatches(); std::lock_guard<std::mutex> l(W.m);
    auto it = W.list.find(name);
    if (it != W.list.end()) if (auto s = it->second.lock()) return s;
    if (!make) return nullptr;
    if (W.list.size() > 4096) for (auto i = W.list.begin(); i != W.list.end();) i = i->second.expired() ? W.list.erase(i) : std::next(i);
    auto s = std::make_shared<ModWatch>(); W.list[name] = s;
    return s;
}

}  // namespace al
