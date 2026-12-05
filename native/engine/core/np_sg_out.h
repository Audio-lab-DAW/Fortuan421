// The read-outs of user devices, script devices and script instruments in 421Brain (task NP 21, lane V, 5 Dec, alengine 0.69).
// On the page their frame shows what their web worklets report: the safety stage (gain reduction, muted, held until Reset safety,
// broken numbers), the script's live cost and voices, and a scope or spectrum from a web analyser. With 421Brain playing the web
// engine rests, so those read-outs stayed empty. Now each such device has a Reporter: on the live path (never in an export) it
// sends at most 10 lines a second when something is to say ({"ev":"xsg"}: gr, nan, trips, muted, held, off, cpu, voices), and
// while the page draws its display (the page sets "tp" 1) about 15 times a second the last kW frames of its output (mid, "w").
// The audio thread never waits: a busy queue drops the line (counted). The meter thread drains it (drain()).
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "xu_safety.h"

namespace al {
namespace npsg {

constexpr int kW = 512;   // the snapshot's frames
struct Ev {
    char id[40]; float gr, cpu; int32_t nan, trips, voices; uint8_t muted, held, off, nw; float w[kW];
};
struct Out { std::mutex m; std::array<Ev, 32> q; size_t r = 0, w = 0; std::atomic<uint64_t> dropped{0}, sent{0}; };
inline Out& outq() { static Out o; return o; }
// true on a thread that renders an export (the engine's bounce thread sets it): exports never report
inline bool& quiet() { static thread_local bool q = false; return q; }
inline void push(const Ev& e) {
    Out& o = outq();
    if (!o.m.try_lock()) { o.dropped++; return; }
    if (o.w - o.r < o.q.size()) { o.q[o.w % o.q.size()] = e; o.w++; } else o.dropped++;
    o.m.unlock();
}
// an id the page can send: up to 39 characters, no quotes, backslashes or control characters ('' = none: no reports)
inline bool idOk(const std::string& s) {
    if (s.empty() || s.size() >= 40) return false;
    for (unsigned char c : s) if (c < 32 || c == '"' || c == '\\') return false;
    return true;
}

struct Reporter {
    char id[40] = {0};
    bool tap = false;
    double sr = 48000, cpuT = 0, audT = 0;
    long since = 0, sinceW = 0;
    float ring[kW] = {0}; int rp = 0;
    float lastGr = 1; long lastNan = 0, lastTrips = 0; int lastMuted = 0, lastHeld = 0, lastOff = 0, lastVoices = 0;   // a quiet device starts with nothing to say
    void prepare(double s) { sr = s > 0 ? s : 48000; }
    void setId(const std::string& s) { if (!idOk(s)) { id[0] = 0; return; } std::memcpy(id, s.c_str(), s.size() + 1); }
    void setTap(bool t) { if (t && !tap) { std::fill(ring, ring + kW, 0.f); rp = 0; } tap = t; }
    // the time the device took for n frames (seconds): the cost read-out (the web worklet's cpu)
    void spent(double sec, int n) { cpuT += sec; audT += n / sr; }
    // after the safety stage: L, R are the device's output. extraNan: broken numbers before the safety stage (the script's own)
    void run(const float* L, const float* R, int n, xu::Safety& sg, long extraNan, bool off, int voices) {
        if (!id[0] || quiet()) return;
        if (tap) for (int i = 0; i < n; i++) { ring[rp] = .5f * (L[i] + R[i]); rp = (rp + 1) % kW; }
        since += n; sinceW += n;
        const bool wantW = tap && sinceW >= (long)(sr / 15);
        if (since < (long)(sr / 10) && !wantW) return;
        const float gr = (float)sg.gr; const long nan = sg.nan + extraNan;
        const int muted = (sg.mute > 0 || sg.held) ? 1 : 0, held = sg.held ? 1 : 0, of = off ? 1 : 0;
        const float cpu = audT > 0 ? (float)(cpuT / audT) : 0.f;
        const bool news = gr < .999f || lastGr < .999f || nan != lastNan || sg.nTrips != lastTrips || muted != lastMuted || held != lastHeld || of != lastOff || voices != lastVoices || cpu > 0;
        if (!news && !wantW) { since = 0; return; }
        Ev e; std::memcpy(e.id, id, sizeof id); e.gr = gr; e.cpu = cpu; e.nan = (int32_t)std::min(nan, 2000000000L); e.trips = (int32_t)sg.nTrips; e.voices = voices;
        e.muted = (uint8_t)muted; e.held = (uint8_t)held; e.off = (uint8_t)of; e.nw = 0;
        if (wantW) { e.nw = 1; for (int i = 0; i < kW; i++) e.w[i] = ring[(rp + i) % kW]; sinceW = 0; }
        push(e);
        if (since >= (long)(sr / 10)) { since = 0; sg.gr = 1; cpuT = 0; audT = 0; lastGr = gr; lastNan = nan; lastTrips = sg.nTrips; lastMuted = muted; lastHeld = held; lastOff = of; lastVoices = voices; }
    }
};

// the meter thread: one line per report, {"ev":"xsg","d":"<id>","gr":..,"nan":..,"trips":..,"muted":0|1,"held":0|1,"off":0|1,
// "cpu":..,"voices":..[,"sr":rate,"w":[kW numbers]]}
inline void drain(const std::function<void(const std::string&)>& out, double rate) {
    Out& o = outq(); std::vector<Ev> got;
    { std::lock_guard<std::mutex> l(o.m); while (o.r < o.w) { got.push_back(o.q[o.r % o.q.size()]); o.r++; } }
    auto f4 = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.4g", std::isfinite(v) ? v : 0.0); return std::string(b); };
    for (const Ev& e : got) {
        std::string l; l.reserve(e.nw ? 4200 : 200);
        l = "{\"ev\":\"xsg\",\"d\":\"" + std::string(e.id) + "\",\"gr\":" + f4(e.gr) + ",\"nan\":" + std::to_string(e.nan) + ",\"trips\":" + std::to_string(e.trips) +
            ",\"muted\":" + std::to_string((int)e.muted) + ",\"held\":" + std::to_string((int)e.held) + ",\"off\":" + std::to_string((int)e.off) + ",\"cpu\":" + f4(e.cpu) +
            ",\"voices\":" + std::to_string(e.voices);
        if (e.nw) {
            l += ",\"sr\":" + f4(rate) + ",\"w\":[";
            char b[24];
            for (int i = 0; i < kW; i++) { const float v = std::isfinite(e.w[i]) ? e.w[i] : 0.f; std::snprintf(b, sizeof b, i ? ",%.4f" : "%.4f", (double)v); l += b; }
            l += "]";
        }
        out(l + "}");
        o.sent++;
    }
}

}  // namespace npsg
}  // namespace al
