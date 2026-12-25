// The song's notes for any device (25 Dec 2026): which of the twelve notes are allowed at a beat. The song's scene works them
// out (model/scene.h songNotes, for the types in songNotesFx) and hands them over as
//   kp   12 bits, bit i: pitch class i is allowed (all twelve while the song has no key)
//   kr   the key's root, 0 = C; -1: none
//   tl   [beat, bits, beat, bits, ...]: the chord lane or the notes of a track; bits 0: nothing there, kp holds
// Read once when a setting arrives, then asked by beat. No allocation in at() and next().
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "params.h"

namespace al {

struct SongNotes {
    static constexpr int kMax = 1024;
    double b[kMax] = {}; uint16_t m[kMax] = {}; int n = 0, root = -1; uint16_t base = 0xFFF;

    void read(const Params& p) {
        auto num = [](const JValue& v, double d) { const double x = Params::toNumber(v); return v.t == JValue::Undefined || v.t == JValue::Null || !std::isfinite(x) ? d : x; };
        base = (uint16_t)((int)num(p.at("kp"), 4095) & 0xFFF); if (!base) base = 0xFFF;
        root = (int)num(p.at("kr"), -1); n = 0;
        const JValue& t = p.at("tl"); const JValue& src = p.at("src");   // an old list stays in the settings when the source changes
        if (t.t != JValue::Array || src.t != JValue::String || (src.s != "chords" && src.s != "track")) return;
        for (size_t i = 0; i + 1 < t.a.size() && n < kMax; i += 2) { b[n] = num(t.a[i], 0); m[n] = (uint16_t)((int)num(t.a[i + 1], 0) & 0xFFF); n++; }
    }
    // the step that holds at a beat, -1 before the first
    int stepAt(double beat) const { return (int)(std::upper_bound(b, b + n, beat + 1e-6) - b) - 1; }
    uint16_t at(double beat) const { const int i = stepAt(beat); return i >= 0 && m[i] ? m[i] : base; }
    // the next beat after this one where the notes change (1e18: never)
    double next(double beat) const { const int i = stepAt(beat) + 1; return i < n ? b[i] : 1e18; }

    static bool in(uint16_t mask, int q) { return (mask >> (((q % 12) + 12) % 12)) & 1; }
    // the nearest allowed note (dir 0; the lower one when two are as near), the next one up (1) or down (-1)
    static int snap(int q, uint16_t mask, int dir = 0) {
        if (!(mask & 0xFFF)) return q;
        for (int d = 0; d < 12; d++) {
            if (dir <= 0 && in(mask, q - d)) return q - d;
            if (dir >= 0 && in(mask, q + d)) return q + d;
        }
        return q;
    }
    // so many allowed notes above (or, negative, below) the allowed note nearest to q
    static int walk(int q, int steps, uint16_t mask) {
        q = snap(q, mask);
        for (int g = 0; steps && g < 600; g++) { q += steps > 0 ? 1 : -1; if (in(mask, q)) steps += steps > 0 ? -1 : 1; }
        return q;
    }
    static double hz(double q) { return 440.0 * std::pow(2.0, (q - 69) / 12); }
};

}  // namespace al
