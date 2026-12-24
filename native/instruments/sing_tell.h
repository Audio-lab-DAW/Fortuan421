// What a Sing device hears and plays (engine/core/dev_midi.h), told to the app like the Mouth Kit's hits and the Sing Synth's
// pitch (vx_kit_io.h): about 50 lines a second while its track listens, and one at once whenever a note begins or ends.
//   {"ev":"vxp","n":"<track>","r":sung pitch (0 = none),"c":the note it plays (0 = silent),"k":how many notes began so far,
//    "v":that note's velocity,"h":[its harmony notes],"m":level in dB,"ago":ms since that moment}
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace al {
namespace sng {

struct Heard { char n[48]; float raw, db, vel; int note, h[2]; uint32_t count; double at; };
struct HeardQueue { std::mutex m; std::array<Heard, 256> q; size_t r = 0, w = 0; std::atomic<uint64_t> dropped{0}; };
inline HeardQueue& heardQueue() { static HeardQueue o; return o; }
inline double heardClock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

inline bool tell(const Heard& e) {   // audio thread: never waits (a busy queue drops the line, counted). false: it was dropped
    HeardQueue& o = heardQueue();
    if (!o.m.try_lock()) { o.dropped++; return false; }
    const bool room = o.w - o.r < o.q.size();
    if (room) { o.q[o.w % o.q.size()] = e; o.w++; } else o.dropped++;
    o.m.unlock();
    return room;
}

inline void drain(const std::function<void(const std::string&)>& out) {   // the engine's meter thread
    HeardQueue& o = heardQueue(); std::vector<Heard> got;
    { std::lock_guard<std::mutex> l(o.m); while (o.r < o.w) { got.push_back(o.q[o.r % o.q.size()]); o.r++; } }
    const double now = heardClock();
    for (const Heard& e : got) {
        char h[24] = "", b[320];
        if (e.h[0] >= 0) std::snprintf(h, sizeof h, e.h[1] >= 0 ? "%d,%d" : "%d", e.h[0], e.h[1]);
        std::snprintf(b, sizeof b, "{\"ev\":\"vxp\",\"n\":\"%s\",\"r\":%.3f,\"c\":%d,\"k\":%u,\"v\":%.3f,\"h\":[%s],\"m\":%.1f,\"ago\":%.2f}",
                      e.n, e.raw, std::max(0, e.note), (unsigned)e.count, e.vel, h, e.db, std::max(0.0, now - e.at) * 1000);
        out(b);
    }
}

}  // namespace sng
}  // namespace al
