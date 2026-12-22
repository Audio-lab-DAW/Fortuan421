// The notes one track's instrument just got, for the picture of that instrument in the app (its pads light up, its playhead runs).
// The threads that render (the device's, the playback path's) put them in, one UI thread takes them out: no lock, no allocation.
// Only the watched track of the graph that plays is written, so every other note costs one comparison, and exports write nothing.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>

struct NoteTap {
    static constexpr uint32_t N = 256;
    std::atomic<uint32_t> want{0};      // the watched track (hash of its id), 0 = none
    std::atomic<uint32_t> w{0};
    std::atomic<uint64_t> ev[N] = {};   // turn << 32 | length in 10 ms << 16 | loudness 1..127 << 8 (0 = the key was let go) | pitch
    static uint32_t hash(const std::string& s) {
        uint32_t h = 2166136261u;
        for (unsigned char c : s) h = (h ^ c) * 16777619u;
        return s.empty() ? 0 : h ? h : 1;
    }
    void put(uint32_t who, int pitch, double vel, double seconds) {
        if (!who || who != want.load(std::memory_order_relaxed)) return;
        const uint32_t k = w.fetch_add(1, std::memory_order_relaxed);
        const uint32_t v = vel > 0 ? (uint32_t)(1 + 126 * (vel < 1 ? vel : 1)) : 0;
        const uint32_t l = seconds > 0 ? (uint32_t)(seconds < 650 ? seconds * 100 + 1 : 65000) : 0;
        ev[k % N].store((uint64_t)(k + 1) << 32 | l << 16 | v << 8 | (uint32_t)(pitch & 127), std::memory_order_release);
    }
};
inline NoteTap NOTE_TAP;
