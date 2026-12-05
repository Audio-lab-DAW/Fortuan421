// The safety stage of every user device and script (the page's XT_SG worklet, line by line, stereo): task NP 16's, moved
// here from dev_xu.h unchanged by task NP 20 (lane V, 5 Dec) so the script instrument (native/instruments/xs_inst.cpp)
// can use it without the device headers. A 10 ms fade in, a ceiling at -1 dB, 50 ms above +12 dB mutes for 1.5 s, three
// such trips in 10 s hold it muted until Reset safety; broken numbers become 0.
#pragma once
#include <algorithm>
#include <cmath>
#include <deque>

namespace al {
namespace xu {

// XT_SG's worklet, line by line (stereo)
struct Safety {
    double ceil = 0, hotL = 0, fadeInc = 0, relC = 0, envD = 0, mDn = 0, mUp = 0;
    long hotN = 0, holdN = 0, winN = 0;
    double f = 0, g = 1, env = 0, mg = 1, gr = 1, grSeen = 1;
    long hot = 0, mute = 0, pos = 0, nan = 0, nTrips = 0;
    bool held = false;
    std::deque<long> trips;
    void prepare(double sr) {
        ceil = std::pow(10, -1 / 20.0); hotL = std::pow(10, 12 / 20.0); hotN = (long)std::ceil(.05 * sr); holdN = (long)std::ceil(1.5 * sr); winN = (long)(10 * sr);
        fadeInc = 1 / std::max(1.0, std::ceil(.01 * sr)); relC = 1 - std::exp(-1 / (.06 * sr)); envD = std::exp(-1 / (.02 * sr));
        mDn = 1 / std::max(1.0, std::ceil(.005 * sr)); mUp = 1 / std::max(1.0, std::ceil(.02 * sr));
    }
    void reset() { held = false; mute = 0; hot = 0; env = 0; trips.clear(); nan = 0; nTrips = 0; gr = 1; grSeen = 1; }
    void run(float* L, float* R, int n) {
        for (int i = 0; i < n; i++) {
            double a = L[i], b = R[i];
            if (!(a > -1e9 && a < 1e9)) { a = 0; nan++; }
            if (!(b > -1e9 && b < 1e9)) { b = 0; nan++; }
            const double pk = std::max(a < 0 ? -a : a, b < 0 ? -b : b);
            env = pk > env ? pk : env * envD;
            if (env > hotL) {
                if (++hot >= hotN && mute <= 0 && !held) {
                    mute = holdN; nTrips++; trips.push_back(pos);
                    while (!trips.empty() && pos - trips.front() > winN) trips.pop_front();
                    if (trips.size() >= 3) held = true;
                    hot = 0; env = 0;
                }
            } else hot = 0;
            if (mute > 0 || held) { mg -= mDn; if (mg < 0) mg = 0; if (mute > 0) mute--; }
            else if (mg < 1) { mg += mUp; if (mg > 1) mg = 1; }
            if (f < 1) { f += fadeInc; if (f > 1) f = 1; }
            const double need = pk * f * mg > ceil ? ceil / (pk * f * mg) : 1;
            if (need < g) g = need; else if (g < 1) { g += (1 - g) * relC; if (1 - g < 1e-7) g = 1; }
            if (g < gr) gr = g;
            if (g < grSeen) grSeen = g;
            const double m = f * mg * g;
            double x = a * m, y = b * m;
            if (x > ceil) x = ceil; else if (x < -ceil) x = -ceil;
            if (y > ceil) y = ceil; else if (y < -ceil) y = -ceil;
            L[i] = (float)x; R[i] = (float)y; pos++;
        }
    }
};

}  // namespace xu
}  // namespace al
