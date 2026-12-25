// task PW 5 (alengine 0.76, the web engine rests while 421Thalamus plays): the metronome's click played by the engine.
// The page renders its own two click sounds (accent and normal, mono, at the engine's rate, with the click's own code, so
// they sound as the web click) and sends them once with the beats to click on:
//   {"cmd":"click","on":true,"hi":"<base64 float32 LE>","lo":"<base64 float32 LE>","at":"<beat>:<1|2>,<beat>:<1|2>,...","gain":0.5}
//   {"cmd":"click","gain":0.3}   level only        {"cmd":"click","on":false}   no click
// Beats are the engine's beat line (as 'play' and 'loop'); 2 is the accent. The click is added to what the device plays
// AFTER the meters' samples and the listening stage (as the web click goes straight to the output, past the master and its
// meters), and only while the project plays: exports, bounces and every meter are untouched; with no click set (or "on":false)
// the output is the song bit for bit. A new set is handed to the device's thread without a lock (next/old, as the automation
// lanes); clicks still ringing stop at a hand-over.
// alengine 1.78 (24 Dec 2026, the metronome's Advanced settings): four levels in place of two. 3 and 4 play the sounds "s3"
// and "s4" (base64 as "hi" and "lo"; left out = that level is silent): a soft beat and the clicks between the beats. How loud
// each level is lies in its samples; "gain" stays the one level for all of them.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace al { namespace pw {

struct ClickSet { std::vector<float> s[4]; std::vector<double> b; std::vector<uint8_t> lv; };   // s[0] accent (level 2), s[1] normal (1), s[2] and s[3] levels 3 and 4
inline int clickSlot(int lv) { return lv == 2 ? 0 : lv == 1 ? 1 : lv == 3 ? 2 : 3; }

inline bool clickB64(const std::string& in, std::vector<float>& out, std::string& err) {
    static const auto val = [](char c) -> int { if (c >= 'A' && c <= 'Z') return c - 'A'; if (c >= 'a' && c <= 'z') return c - 'a' + 26;
                                                if (c >= '0' && c <= '9') return c - '0' + 52; if (c == '+' || c == '-') return 62; if (c == '/' || c == '_') return 63; return -1; };
    std::vector<uint8_t> by; by.reserve(in.size() * 3 / 4); uint32_t acc = 0; int bits = 0;
    for (char c : in) { if (c == '=') break; const int v = val(c); if (v < 0) { err = "bad base64"; return false; }
        acc = (acc << 6) | (uint32_t)v; bits += 6; if (bits >= 8) { bits -= 8; by.push_back((uint8_t)((acc >> bits) & 255)); } }
    if (by.size() % 4) { err = "samples are float32"; return false; }
    const size_t n = by.size() / 4; if (n > 96000) { err = "a click is at most 96000 samples"; return false; }
    out.resize(n); if (n) std::memcpy(out.data(), by.data(), n * 4);
    for (float x : out) if (!std::isfinite(x) || std::fabs(x) > 4.f) { err = "samples must be finite, |x| <= 4"; return false; }
    return true;
}

// "b:l,b:l,..." in rising beats; false with err on anything else
inline bool clickAt(const std::string& s, ClickSet& c, std::string& err) {
    size_t i = 0; double prev = -1;
    while (i < s.size()) {
        size_t j = s.find(',', i); if (j == std::string::npos) j = s.size();
        const std::string t = s.substr(i, j - i); const size_t k = t.find(':');
        char* e = nullptr; const double b = std::strtod(t.c_str(), &e);
        if (k == std::string::npos || e != t.c_str() + k || !std::isfinite(b) || b < 0 || b > 1e7 || b < prev) { err = "at is beat:level,... in rising beats"; return false; }
        const int lv = std::atoi(t.c_str() + k + 1); if (lv < 1 || lv > 4) { err = "level is 1 to 4"; return false; }
        c.b.push_back(b); c.lv.push_back((uint8_t)lv); prev = b; i = j + 1;
        if (c.b.size() > 200000) { err = "at most 200000 clicks"; return false; }
    }
    return true;
}

struct Click {
    std::atomic<ClickSet*> next{nullptr}, old{nullptr};
    std::atomic<float> gain{0.5f};
    std::atomic<uint64_t> fired{0}, taken{0}, sets{0};
    // the device's thread only
    ClickSet* cur = nullptr; double fpb = 0; long long last = -2, nf = -1; size_t idx = 0;
    static const int TN = 64; int tn = 0; int ti[TN]; uint8_t tl[TN];
    struct V { const float* p = nullptr; int n = 0, k = 0; }; V v[6];

    // command thread: hand a new set (an empty one = off)
    void hand(ClickSet* s) { delete old.exchange(nullptr); delete next.exchange(s); sets++; }
    // device thread, once per callback while the project plays (before the per-sample calls)
    void begin(double framesPerBeat) {
        tn = 0;
        if (ClickSet* nx = next.exchange(nullptr)) { ClickSet* o = old.exchange(cur); (void)o; cur = nx; last = -2; taken++; for (V& x : v) x.p = nullptr; }   // o is left (never freed here)
        if (framesPerBeat != fpb) { fpb = framesPerBeat; last = -2; }
    }
    // device thread: sample i of this callback is graph frame f of the playing project
    inline void at(int i, long long f) {
        const ClickSet* c = cur; if (!c || c->b.empty() || !(fpb > 0)) return;
        if (f != last + 1) {   // Play, a jump, the loop's wrap or a new set: find the next click
            const double b0 = ((double)f - 0.5) / fpb;
            idx = (size_t)(std::lower_bound(c->b.begin(), c->b.end(), b0) - c->b.begin());
            nf = idx < c->b.size() ? (long long)std::llround(c->b[idx] * fpb) : -1;
        }
        last = f;
        while (nf >= 0 && nf <= f) {
            if (nf == f && tn < TN) { ti[tn] = i; tl[tn] = c->lv[idx]; tn++; }
            idx++; nf = idx < c->b.size() ? (long long)std::llround(c->b[idx] * fpb) : -1;
        }
    }
    // device thread: after the meters' samples and the listening stage: the clicks of this callback and those still ringing
    void mix(float* L, float* R, int frames) {
        bool any = tn > 0; for (const V& x : v) any = any || x.p; if (!any || !cur) return;
        const float g = gain.load(std::memory_order_relaxed); int t = 0;
        for (int i = 0; i < frames; i++) {
            while (t < tn && ti[t] == i) {
                const std::vector<float>& s = cur->s[clickSlot(tl[t])];
                if (!s.empty()) { int w = 0; for (int k = 0; k < 6; k++) { if (!v[k].p) { w = k; break; } if (v[k].k > v[w].k) w = k; }
                                  v[w].p = s.data(); v[w].n = (int)s.size(); v[w].k = 0; fired++; }
                t++;
            }
            float x = 0; for (V& q : v) if (q.p) { x += q.p[q.k]; if (++q.k >= q.n) q.p = nullptr; }
            if (x != 0.f) { x *= g; L[i] = std::max(-1.f, std::min(1.f, L[i] + x)); R[i] = std::max(-1.f, std::min(1.f, R[i] + x)); }
        }
    }
};

} }
