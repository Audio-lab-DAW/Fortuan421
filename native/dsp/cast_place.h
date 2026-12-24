// A cast (a recorded sound as single cycles; native/app/devices/cast.h): where in the sound it is read, 0 (its first moment)
// to 1 (its end). Ballistic (native/instruments/venom.cpp) and its picture in the app both use this, so the playhead in the
// picture stands where the engine reads.
//   castPlace   the place after t seconds, for settings that do not change
//               (with a loop it stays inside the loop, wherever `end` is; without one it stops at `end`)
//   CastTravel  the same journey step by step, for settings that are turned while it runs: it never jumps
#pragma once
#include <algorithm>
#include <cmath>

namespace al {
namespace dsp {

enum CastLoop { kCastOnce = 0, kCastForward = 1, kCastBackForth = 2 };

inline double castLoopEnd(double loopStart, double loopSize) { return std::min(1.0, loopStart + std::max(0.0, loopSize)); }

// u: the place if nothing stopped or turned it
inline double castFold(double u, double end, int loop, double loopStart, double loopSize) {
    if (loop != kCastOnce) {
        const double le = castLoopEnd(loopStart, loopSize), w = le - loopStart;
        if (u > le) {
            if (w < 1e-6) u = le;
            else if (loop == kCastForward) { const double q = (u - loopStart) / w; u = loopStart + (q - std::floor(q)) * w; }
            else { double q = (u - le) / (2 * w); q = (q - std::floor(q)) * 2 * w; u = q < w ? le - q : loopStart + (q - w); }
        }
    } else u = std::min(u, end);
    return std::max(0.0, std::min(1.0, u));
}
// t: seconds since the body began at `start`; len: the sound's own length in seconds
inline double castPlace(double t, double speed, double len, double start, double end, int loop, double loopStart, double loopSize) {
    return castFold(start + std::max(0.0, t) * speed / std::max(1e-3, len), end, loop, loopStart, loopSize);
}

struct CastTravel {
    double u = 0; int dir = 1;
    void begin(double start) { u = std::max(0.0, std::min(1.0, start)); dir = 1; }
    // du: how far it goes (0 or more). true: it jumped (a forward loop began again)
    bool step(double du, double end, int loop, double loopStart, double loopSize) {
        if (loop == kCastOnce) { dir = 1; if (u < end) u = std::min(end, u + du); return false; }
        const double le = castLoopEnd(loopStart, loopSize), w = le - loopStart;
        if (w < 1e-6) { dir = 1; if (u < le) u = std::min(le, u + du); return false; }
        if (loop == kCastForward) {
            dir = 1; u += du;
            if (u <= le) return false;
            const double q = (u - loopStart) / w; u = loopStart + (q - std::floor(q)) * w;
            return true;
        }
        if (du > 2 * w) du = std::fmod(du, 2 * w);
        if (u > le) dir = -1;                                  // the loop was moved: walk back into it
        else if (u < loopStart) dir = 1;
        u += dir * du;
        for (int k = 0; k < 4; k++) {
            if (dir > 0 && u > le) { u = 2 * le - u; dir = -1; }
            else if (dir < 0 && u < loopStart) { u = 2 * loopStart - u; dir = 1; }
            else break;
        }
        u = std::max(0.0, std::min(1.0, u));
        return false;
    }
};

}  // namespace dsp
}  // namespace al
