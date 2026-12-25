// A bank of ringing tones that can move (25 Dec 2026; Ceiba, Obsidian, Carousel).
//
// Each tone is one complex number that turns and shrinks: z = r e^(jw) z + x, heard as its imaginary part. Compared with the
// direct form (Resonant Matter's) and a state-variable band-pass before it was chosen, all in double:
//   a ringing tone moved from 110 to 1760 Hz: direct form -0.2 to -24 dB, depending on the instant; this and the state-variable
//   form the same level to a hundredth of a dB; pitch and ring time exact to 0.001 % at 33 Hz and 20 s in all three.
// This one needs the fewest sums, and |z| is the tone's level at every instant, without a ripple: a level worked out from it
// holds a tone down smoothly, where a limiter on the wave would bend it.
//
// Four tones stand side by side in a group and share their input (two channels, each tone with its own share of both). Every
// setting glides to where it is told to be over the caller's step (run: `left` frames to go, a step may come in pieces):
// turning a tone, its ring, its place or its level never clicks. A group with nothing in it and nothing coming in costs nothing.
// No allocation, lock or library call in run(); the caller sets the tones between calls (set() has one cos, sin and exp).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace al {
namespace ringb {

typedef double D4 __attribute__((vector_size(32)));   // four tones (gcc, clang and clang-cl know the type; every sum is a plain one per tone)
inline D4 all(double v) { return D4{v, v, v, v}; }
inline double sum(const D4& v) { return (v[0] + v[1]) + (v[2] + v[3]); }

constexpr double kTau = 6.283185307179586;

struct Group {
    // where they are, and where they go by the end of the next call
    D4 c{}, s{}, inL{}, inR{}, gL{}, gR{};
    D4 c1{}, s1{}, inL1{}, inR1{}, gL1{}, gR1{};
    D4 x{}, y{};
    bool asleep = true;   // nothing rings in it

    // tone i: pitch, seconds to fall by 60 dB. false: too high for the rate, the tone is taken out
    bool set(int i, double hz, double t60, double sr) {
        if (!(hz > 0) || hz >= 0.45 * sr) { c1[i] = 0; s1[i] = 0; return false; }
        const double r = std::exp(-6.907755278982137 / (std::max(t60, 1e-3) * sr)), w = kTau * hz / sr;
        c1[i] = r * std::cos(w); s1[i] = r * std::sin(w);
        return true;
    }
    void take(int i, double l, double r) { inL1[i] = l; inR1[i] = r; }
    void give(int i, double l, double r) { gL1[i] = l; gR1[i] = r; }
    void jump() { c = c1; s = s1; inL = inL1; inR = inR1; gL = gL1; gR = gR1; }
    void clear() { x = D4{}; y = D4{}; asleep = true; }
    double power(int i) const { return x[i] * x[i] + y[i] * y[i]; }   // the square of its level
    double loudest() const { double m = 0; for (int i = 0; i < 4; i++) m = std::max(m, power(i)); return m; }
    bool listens() const { for (int i = 0; i < 4; i++) if (inL1[i] != 0 || inR1[i] != 0 || inL[i] != 0 || inR[i] != 0) return true; return false; }

    // adds n frames of the four tones to L and R; a and b: what goes in (null: nothing, they ring out). left: frames until the
    // settings have arrived, n or more
    void run(const double* a, const double* b, double* L, double* R, int n, int left) {
        if (asleep && !(a && listens())) { jump(); return; }
        asleep = false;
        const D4 k = all(1.0 / left);
        const D4 dc = (c1 - c) * k, ds = (s1 - s) * k, dl = (gL1 - gL) * k, dr = (gR1 - gR) * k, da = (inL1 - inL) * k, db = (inR1 - inR) * k;
        D4 C = c, S = s, X = x, Y = y, GL = gL, GR = gR, A = inL, B = inR;
        bool turns = false; for (int i = 0; i < 4; i++) turns = turns || dc[i] != 0 || ds[i] != 0 || da[i] != 0 || db[i] != 0;
        if (!a) {
            for (int i = 0; i < n; i++) {
                C += dc; S += ds; GL += dl; GR += dr;
                const D4 nx = C * X - S * Y;
                Y = S * X + C * Y; X = nx;
                L[i] += sum(Y * GL); R[i] += sum(Y * GR);
            }
        } else if (turns) {
            for (int i = 0; i < n; i++) {
                C += dc; S += ds; A += da; B += db; GL += dl; GR += dr;
                const D4 nx = C * X - S * Y + A * all(a[i]) + B * all(b[i]);
                Y = S * X + C * Y; X = nx;
                L[i] += sum(Y * GL); R[i] += sum(Y * GR);
            }
        } else {   // only its level moves
            for (int i = 0; i < n; i++) {
                GL += dl; GR += dr;
                const D4 nx = C * X - S * Y + A * all(a[i]) + B * all(b[i]);
                Y = S * X + C * Y; X = nx;
                L[i] += sum(Y * GL); R[i] += sum(Y * GR);
            }
        }
        x = X; y = Y;
        if (n >= left) jump();
        else { const D4 m = all((double)n); c += dc * m; s += ds * m; inL += da * m; inR += db * m; gL += dl * m; gR += dr * m; return; }
        if (loudest() < 1e-20) clear();   // -200 dB
    }
};

}  // namespace ringb
}  // namespace al
