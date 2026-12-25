// The song's notes for any device (25 Dec 2026): which of the twelve notes are allowed at a beat. The song's scene works them
// out (model/scene.h songNotes, for the types in songNotesFx) and hands them over as
//   kp   12 bits, bit i: pitch class i is allowed (all twelve while the song has no key)
//   kr   the key's root, 0 = C; -1: none
//   tl   [beat, bits, beat, bits, ...]: the chord lane or the notes of a track; bits 0: nothing there, kp holds
//        "src" = "fit", the key led by the chords: bits 0 to 11 the key without the notes that rub against the chord (a semitone
//        above one of its notes), bits 12 to 23 the chord itself, which landing() asks for on the beats
//        "src" = "bass", the same for a bass: bits 24 to 27 hold the chord's root + 1, where a bar or the chord begins
// Read once when a setting arrives, then asked by beat. No allocation in at() and next().
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "params.h"

namespace al {

struct SongNotes {
    static constexpr int kMax = 1024;
    double b[kMax] = {}; uint16_t m[kMax] = {}, ch[kMax] = {}; int8_t low[kMax] = {}; int n = 0, root = -1; bool led = false; uint16_t base = 0xFFF;

    void read(const Params& p) {
        auto num = [](const JValue& v, double d) { const double x = Params::toNumber(v); return v.t == JValue::Undefined || v.t == JValue::Null || !std::isfinite(x) ? d : x; };
        base = (uint16_t)((int)num(p.at("kp"), 4095) & 0xFFF); if (!base) base = 0xFFF;
        root = (int)num(p.at("kr"), -1); n = 0;
        const JValue& t = p.at("tl"); const JValue& src = p.at("src"); led = src.t == JValue::String && (src.s == "fit" || src.s == "bass");   // an old list stays in the settings when the source changes
        if (t.t != JValue::Array || src.t != JValue::String || (src.s != "chords" && src.s != "track" && !led)) return;
        for (size_t i = 0; i + 1 < t.a.size() && n < kMax; i += 2) { b[n] = num(t.a[i], 0); const int v = (int)num(t.a[i + 1], 0); m[n] = (uint16_t)(v & 0xFFF); ch[n] = (uint16_t)(v >> 12 & 0xFFF); low[n] = (int8_t)(v >> 24 & 0xF); n++; }
    }
    // the step that holds at a beat, -1 before the first
    int stepAt(double beat) const { return (int)(std::upper_bound(b, b + n, beat + 1e-6) - b) - 1; }
    uint16_t at(double beat) const { const int i = stepAt(beat); return i >= 0 && m[i] ? m[i] : base; }
    // the notes a melody may land on: on a beat the chord's own, where the source hands one over; between the beats at()
    uint16_t landing(double beat) const {
        const int i = stepAt(beat); if (i >= 0 && low[i] && (std::fabs(beat - b[i]) < .02 || std::fabs(beat / 4 - std::round(beat / 4)) < .005)) return (uint16_t)(1 << (low[i] - 1));
        return i >= 0 && ch[i] && std::fabs(beat - std::round(beat)) < .02 ? ch[i] : at(beat);
    }
    // five notes of these that go with each other: without the two that make its semitones; as they are when they are no scale
    static uint16_t five(uint16_t mask, int root) {
        static constexpr int kMinor[5] = {0, 3, 5, 7, 10}, kMajor[5] = {0, 2, 4, 7, 9};
        const int r = root < 0 ? 0 : root; const int* iv = in(mask, r + 3) && !in(mask, r + 4) ? kMinor : kMajor; int o = 0, c = 0;
        for (int i = 0; i < 5; i++) if (in(mask, r + iv[i])) { o |= 1 << ((r + iv[i]) % 12); c++; }
        return c >= 4 ? (uint16_t)o : mask;
    }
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
