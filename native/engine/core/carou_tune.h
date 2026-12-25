// Carousel's ring: how one key fills it and who stands where. Shared by the sound (native/instruments/carou.cpp) and the picture
// (native/app/devices/inst_pics8.cpp).
#pragma once
#include <cstring>

namespace al {
namespace carou {
constexpr int kPlaces = 12, kTunings = 9;
// how one key fills the ring, in semitones from it (it goes on an octave higher); -1: the end
inline const int (&tunings())[kTunings][9] {
    static const int t[kTunings][9] = {{0, 12, -1}, {0, 7, 12, -1}, {0, 3, 5, 7, 10, 12, -1}, {0, 2, 4, 7, 9, 12, -1}, {0, 4, 7, 12, -1}, {0, 3, 7, 12, -1}, {0, 5, 7, 12, -1}, {0, 4, 7, 11, 12, -1}, {0, 3, 7, 10, 12, -1}};
    return t;
}
inline int tuningOf(const char* v) {
    static const char* const n[kTunings] = {"oct", "fifth", "pentmin", "pentmaj", "maj", "min", "sus", "maj7", "min7"};
    for (int i = 0; i < kTunings; i++) if (!std::strcmp(v, n[i])) return i;
    return 0;
}
inline int orderOf(const char* v) {
    static const char* const n[5] = {"up", "wave", "zig", "star", "mixed"};
    for (int i = 0; i < 5; i++) if (!std::strcmp(v, n[i])) return i;
    return 0;
}
// the i-th place of a ring of n: which of the notes, counted from the lowest, stands there
inline int seat(int order, int i, int n) {
    switch (order) {
    case 1: return i * 2 < n ? i * 2 : 2 * n - 1 - 2 * i;                  // up and down again
    case 2: return i & 1 ? (n + 1) / 2 + i / 2 : i / 2;                     // low and high
    case 3: { int k = n > 8 ? 5 : 3; while (n % k == 0) k++; return i * k % n; }   // in leaps
    case 4: { static const int mix[kPlaces] = {0, 7, 3, 10, 5, 1, 8, 4, 11, 2, 9, 6}; for (int q = 0, c = 0; q < kPlaces; q++) if (mix[q] < n && c++ == i) return mix[q]; return 0; }
    }
    return i;
}
// the i-th note one key gives, counted from the lowest, in semitones above it; reach: how many before it begins again at the key
inline int ofOne(int tuning, int i, int reach) {
    const int* t = tunings()[tuning]; int len = 0; while (t[len] >= 0) len++;
    int q = t[i % (len - 1)] + 12 * (i / (len - 1));
    while (q > reach) q -= reach;
    return q;
}
}  // namespace carou
}  // namespace al
