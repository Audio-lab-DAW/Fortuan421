// The other way round of Keystone's mask (25 Dec 2026): takes notes OUT of a sound, narrow, deep and with soft edges, where the
// mask over a spectrum cannot tell neighbours apart: from E1 to G4. Two notches a little apart for each note, so the floor is wide
// enough for a voice. Above them Keystone's own mask, turned round, is the better of the two (pull request of 25 Dec 2026:
// 28 to 58 dB deep there, but nothing at all below 200 Hz). No frequency ever moves, only how deep each notch is, so a chord
// change cannot click. run() works in place on whole stretches; no allocation, no lock.
#pragma once
#include <cmath>
#include <cstring>

namespace al {

struct KeyOut {
    static constexpr int kLow = 28, kHigh = 67, kNotes = kHigh - kLow + 1;
    struct Notch { double a1 = 0, a2 = 0, a3 = 0, k = 0; double s1[2] = {0, 0}, s2[2] = {0, 0}; };
    Notch n[kNotes][2]; double deep[kNotes] = {}, cents = -1, sr = 48000; bool idle = true;
    double gone[12] = {};   // how loud what was taken out of each of the twelve notes was in the last stretch

    void init(double rate) { sr = rate; cents = -1; }
    void width(double c) {   // how far from a note it still counts, in cents
        if (c == cents) return;
        cents = c;
        for (int i = 0; i < kNotes; i++) for (int j = 0; j < 2; j++) {
            const double mid = 440 * std::exp2((i + kLow - 69) / 12.0), half = std::fmax(mid * (std::exp2(c / 1200) - 1), 1.0);   // never narrower than 1 Hz: it would ring for longer than the note
            const double f = std::fmin(mid + (j ? .3 : -.3) * half, .45 * sr), g = std::tan(3.14159265358979323846 * f / sr), k = 2 * half / f;
            Notch& q = n[i][j]; q.k = k; q.a1 = 1 / (1 + g * (g + k)); q.a2 = g * q.a1; q.a3 = g * q.a2;
        }
    }
    // x: count samples left and right in turns. want: how deep, 0 .. 1, for each of the twelve notes
    // to: the width the notches go to; they get there in small steps, about 150 ms: larger ones crackle, and Keystone brings the rest of the tail up
    void run(double* x, int count, const double* want, double to) {
        std::memset(gone, 0, sizeof gone); idle = true;
        double at[kNotes]; std::memcpy(at, deep, sizeof at);
        const int part = to == cents ? count : 8; const double go = 1 - std::exp(-part / (.05 * sr));
        for (int a = 0; a < count; a += part) {
            if (to != cents) width(std::fabs(to - cents) < .05 ? to : cents + (to - cents) * go);
            for (int i = 0; i < kNotes; i++) goal[i] = at[i] + (want[(i + kLow) % 12] - at[i]) * (a + part) / count;
            stretch(x + 2 * a, part, goal);
        }
        for (double& v : gone) v /= count;
    }
    double goal[kNotes] = {};
    void stretch(double* x, int count, const double* deeper) {
        for (int i = 0; i < kNotes; i++) {
            const int pc = (i + kLow) % 12; const double from = deep[i], to = deeper[i]; if (from == 0 && to == 0) continue;
            idle = false; const double step = (to - from) / count; double sum = 0;
            if (from == 0) for (Notch& q : n[i]) q.s1[0] = q.s1[1] = q.s2[0] = q.s2[1] = 0;
            for (Notch& q : n[i]) {
                const double a1 = q.a1, a2 = q.a2, a3 = q.a3, k = q.k; double s1[2] = {q.s1[0], q.s1[1]}, s2[2] = {q.s2[0], q.s2[1]}, d = from;
                for (int t = 0; t < count; t++) {
                    double* v = x + 2 * t; d += step;
                    for (int c = 0; c < 2; c++) { const double e = v[c] - s2[c], b = a1 * s1[c] + a2 * e, l = s2[c] + a2 * s1[c] + a3 * e; s1[c] = 2 * b - s1[c]; s2[c] = 2 * l - s2[c]; const double o = d * k * b; v[c] -= o; sum += o * o; }
                }
                for (int c = 0; c < 2; c++) { q.s1[c] = std::fabs(s1[c]) < 1e-25 ? 0 : s1[c]; q.s2[c] = std::fabs(s2[c]) < 1e-25 ? 0 : s2[c]; }
            }
            deep[i] = to; gone[pc] += sum;
        }
    }
    void clear() { for (auto& a : n) for (Notch& q : a) q.s1[0] = q.s1[1] = q.s2[0] = q.s2[1] = 0; }
};

}  // namespace al
