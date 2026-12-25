// SPDX-License-Identifier: GPL-3.0-or-later
// Starlings ('starl', 25 Dec 2026, Ilja's pick I3): a flock of up to 64 tones. Every bird is a whole voice, its height in the
// sky is its pitch, left and right its place, its distance how loud, how bright and how much in the room it is. Free, the
// flock is a moving cloud; Together calls the birds onto the notes that are held, and they glide in and settle there like a
// string section. The motion is engine/core/flock.h (real flocking: seven nearest neighbours); the hawk tears it apart.
//
// The sound, and why it is made this way (the lab numbers stand in the pull request):
//   - each bird's wave is made of a ramp whose jumps and corners get a band-limited step or slope laid over them from a table
//     (a windowed sinc of 32 samples, 512 places between two samples, straight line between them). Against a table of waves
//     per third of an octave (cubic read) it is as clean, fold-back under -100 dB at C8, and costs a tenth, because a wave
//     has a few hundred jumps a second and not 48 000. The common PolyBLEP leaves -30 dB there. So 64 whole voices are cheap;
//   - Colour goes from flute (triangle) over strings (saw) to reeds (a pulse), without a step, and Variety gives every bird its own;
//   - every bird has a low pass of its own (state variable, 12 dB, its cutoff moving every sample) that follows its height,
//     its distance and how fast it flies;
//   - pitch glides are made by the flight itself, 200 steps a second with a cubic between them, so there is no stair in them;
//   - Voice puts the vowels of a choir (three formants) over the flock, Ground is a pure low tone under it, Air the wings;
//   - the room is the early, soft one of Plant and FX (space.h, the Stage's ring).
// Nothing in it is bent, so nothing folds back and no oversampling is needed; the same sound at every sample rate.
//
// Time: a flock begins with its first key, from its seed; Landing can be a note length. So an export and a playback are the
// same. A flock renders in pieces of 32 samples counted from its own first sample: the same bits for every block size.
#include <array>
#include <cstring>
#include "../dsp/al_dsp.h"
#include "../engine/core/flock.h"
#include "../engine/core/song_notes.h"
#include "space.h"
#include "inst_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {
namespace {

constexpr int CT = 32, NB = flock::kMax, LANE = 8, TAPS = 32, HALF = 16, PHASES = 512, NF = 6, SOUNDING = 3;

// ---- the band-limited step and slope, as what is missing between them and the naive ones
struct EdgeTables {
    alignas(16) float step[(PHASES + 1) * TAPS], slope[(PHASES + 1) * TAPS];
    static double bi0(double x) { double s = 1, t = 1; for (int k = 1; k < 50; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    EdgeTables() {
        constexpr int OS = 64, N = 2 * HALF * OS;                // the step's shape, 64 points a sample
        std::vector<double> h(N + 1), I(N + 1), J(N + 1);
        const double beta = 9.5, cut = .46, d = bi0(beta);
        for (int i = 0; i <= N; i++) {
            const double t = (double)(i - HALF * OS) / OS, x = 2 * cut * t, u = t / HALF;
            h[i] = (std::fabs(x) < 1e-12 ? 1 : std::sin(dsp::PI * x) / (dsp::PI * x)) * bi0(beta * std::sqrt(std::max(0.0, 1 - u * u))) / d;
        }
        for (int i = 1; i <= N; i++) I[i] = I[i - 1] + .5 * (h[i] + h[i - 1]);
        for (int i = 0; i <= N; i++) I[i] /= I[N] > 0 && i < N ? I[N] : 1;
        I[N] = 1;
        for (int i = 1; i <= N; i++) J[i] = J[i - 1] + .5 * (I[i] + I[i - 1]) / OS;   // the slope: the step added up, in samples
        auto at = [&](const std::vector<double>& v, double pos) { const int k = std::min(N - 1, std::max(0, (int)pos)); return v[k] + (v[k + 1] - v[k]) * (pos - k); };
        const double end = J[N] - HALF;                          // 0 but for rounding: the kernel is even
        for (int p = 0; p <= PHASES; p++) for (int j = 0; j < TAPS; j++) {
            const double t = (j - (HALF - 1)) - (double)p / PHASES, pos = (t + HALF) * OS;
            const bool after = j >= HALF;                        // the edge lies between samples HALF-1 and HALF of the row
            const double s = pos <= 0 ? 0 : pos >= N ? 1 : at(I, pos), r = pos <= 0 ? 0 : pos >= N ? t : at(J, pos) - end * pos / N;
            step[p * TAPS + j] = (float)(s - (after ? 1 : 0)); slope[p * TAPS + j] = (float)(r - (after ? t : 0));
        }
    }
    static const EdgeTables& get() { static const EdgeTables t; return t; }
    static void add(const float* tab, double place, float height, float* o) {   // place 0..1 after sample 0 of o's row (its HALF-1)
        const double q = place * PHASES; const int p = std::min(PHASES - 1, (int)q); const float u = (float)(q - p);
        const float* a = tab + p * TAPS; const float* b = a + TAPS;
        for (int j = 0; j < TAPS; j++) o[j] += height * (a[j] + (b[j] - a[j]) * u);
    }
};

// quick maths for a value per bird and tick (the compiler takes several at once); errors: 2^x 3e-7, sine 2e-6, tangent 2e-4 at the top
inline float qexp2(float x) {
    x = x < -60.f ? -60.f : x > 60.f ? 60.f : x;
    const int32_t i = (int32_t)(x + 1000.f) - 1000; const float f = x - (float)i;
    const float m = 1.f + f * (.69314718f + f * (.24022651f + f * (.05550357f + f * (.00961541f + f * (.00133989f + f * .000154f)))));
    const int32_t e = (i + 127) << 23; float s; std::memcpy(&s, &e, 4);
    return m * s;
}
inline float qsin(float turns) {   // sin(2 pi turns), turns >= 0
    float t = turns - (float)(int32_t)turns; t = t - .5f;         // -0.5..0.5, sign turned
    const float s = t < 0 ? -1.f : 1.f, a = s * t, b = a > .25f ? .5f - a : a, x = 6.2831853f * b, x2 = x * x;
    return -s * x * (1.f - x2 * (.16666667f - x2 * (.0083333310f - x2 * (.00019840874f - x2 * 2.7525562e-6f))));
}
inline float qtan(float x) { const float x2 = x * x; return x * (945.f - x2 * (105.f - x2)) / (945.f - x2 * (420.f - 15.f * x2)); }

inline double smoother(double u) { u = dsp::clamp(u, 0, 1); return u * u * u * (u * (u * 6 - 15) + 10); }

// a dial's number as the sound uses it: it goes there in about 12 ms, a piece of 32 samples at a time
struct Glide { double v = 0, t = 0; void go(double c) { v = t + (v - t) * c; if (std::fabs(v - t) < 1e-9) v = t; } };

enum K { TOG, REST, BIRDS, LAND, GLIDE, RNG, OCT, DET, VIB, TONE, VARY, CUT, RES, FENV, FDEC, ATT, DEC, SUS, REL, LEAVE, AIR, SUB, VOX, VOW,
         WIDTH, DEPTH, SPACE, HK, HX, HY, SEED, TUNE, FINE, VSENS, GAIN, kN };

struct Now {   // the settings a tick works with
    double v[kN]; double pmSt = 0; double landS = 1; int sky = 0, start = 0; double sr = 48000;
};

// ---- one flock and its voices
struct Bank {
    flock::Flock F; flock::Set S;
    bool on = false, rel = false, kill = false;
    int keys[24] = {}, nk = 0; double vel = .8;
    double t = 0, acc = 0, L = 1, Ls = 1, killG = 1, age = 0, mid = 0, relT = 0; long turnIn = -1; unsigned long born = 0;
    double y0[NB] = {}, v0[NB] = {}, y1[NB] = {}, v1[NB] = {}, x0[NB] = {}, x1[NB] = {}, z0[NB] = {}, z1[NB] = {}, sp[NB] = {};
    int heights = 0, chord = 0; double low = 48, lowNow = 48; bool lowSet = false;
    uint32_t ph[NB] = {}, inc[NB] = {}; float aS[NB] = {}, aP[NB] = {}, aT[NB] = {};
    alignas(16) float buf[NB][CT + TAPS] = {};
    alignas(16) float ic1[NB] = {}, ic2[NB] = {}, g[NB] = {}, hi[NB] = {}, gl[NB] = {}, gr[NB] = {}, gs[NB] = {};
    float seat[NB] = {}, own[NB] = {}, own2[NB] = {}, rate[NB] = {}, mem[NB] = {}, here[NB] = {}, late[NB] = {};

    float kq = 1.4f; double subPh = 0, subInc = 0, subG = 0, airG = 0; int alive = 0;
    dsp::Noise nz; dsp::Svf an[2]; double airF = 0;
    int pos = CT; float oL[CT] = {}, oR[CT] = {}, oS[CT] = {};

    void start(const Now& N, uint32_t seed, unsigned long b) {
        on = true; rel = kill = false; nk = 0; t = acc = age = relT = 0; L = Ls = killG = 1; turnIn = -1; born = b; pos = CT; heights = 0; lowSet = false; alive = 0;
        kq = 0; subPh = 0; subG = airG = 0; airF = 0; for (auto& q : an) q.reset(); nz.seed(seed * 7919u + 77u);
        std::memset(buf, 0, sizeof buf);
        for (int i = 0; i < NB; i++) {
            ph[i] = (uint32_t)(flock::hash01(seed * 263u + (uint32_t)i * 13u) * 4294967295.0);   // their waves stand anywhere: no thump when many begin
            inc[i] = 0; aS[i] = aP[i] = aT[i] = ic1[i] = ic2[i] = g[i] = hi[i] = gl[i] = gr[i] = gs[i] = mem[i] = here[i] = 0; late[i] = -1;
            seat[i] = (float)flock::hash01(seed * 31u + (uint32_t)i * 17u);
            own[i] = (float)(2 * flock::hash01(seed * 37u + (uint32_t)i * 19u) - 1); own2[i] = (float)(2 * flock::hash01(seed * 41u + (uint32_t)i * 23u) - 1);
            rate[i] = (float)flock::hash01(seed * 43u + (uint32_t)i * 29u);
        }
        F.n = 0; F.seed = seed; F.t = 0;
        (void)N;
    }
    bool has(int key) const { for (int i = 0; i < nk; i++) if (keys[i] == key) return true; return false; }
    void add(int key) { if (!has(key) && nk < 24) keys[nk++] = key; }
    bool drop(int key) { for (int i = 0; i < nk; i++) if (keys[i] == key) { for (int j = i + 1; j < nk; j++) keys[j - 1] = keys[j]; nk--; return true; } return false; }

    // where the birds are called to: the notes, doubled in the octaves the dial asks for. first: the flock is just beginning
    void aim(const Now& N, const int* notes, int m, bool first) {
        if (!m) return;
        double h[192], w[192]; int k = 0;
        int s[24]; m = std::min(m, 24); for (int i = 0; i < m; i++) s[i] = notes[i];
        std::sort(s, s + m);
        static const int kOct[5] = {0, 12, -12, 24, -24}; const int no = std::max(0, std::min(4, (int)std::lround(N.v[OCT])));
        for (int o = 0; o <= no; o++) for (int i = 0; i < m; i++) {
            const int q = s[i] + kOct[o]; if (q < 21 || q > 108) continue;
            bool dup = false; for (int j = 0; j < k; j++) if (std::fabs(h[j] - q) < .5) { w[j] += .4; dup = true; }
            if (!dup && k < 190) { h[k] = q; w[k++] = o == 0 ? 1 : o == 1 ? .75 : o == 2 ? .6 : .45; }
        }
        for (int i = 1; i < k; i++) for (int j = i; j > 0 && h[j] < h[j - 1]; j--) { std::swap(h[j], h[j - 1]); std::swap(w[j], w[j - 1]); }
        const int n = std::max(1, std::min(NB, (int)std::lround(N.v[BIRDS])));
        double sum = 0; for (int i = 0; i < k; i++) sum += w[i];
        int share[192]; double run = 0; int given = 0;            // the birds shared out by weight, none lost to rounding
        for (int i = 0; i < k; i++) { run += w[i]; const int up = (int)std::floor(run / sum * n + .5); share[i] = up - given; given = up; }
        heights = k; low = s[0]; while (low > 46) low -= 12; while (low < 26) low += 12;
        if (!lowSet) { lowNow = low; lowSet = true; }
        double mean = 0; for (int i = 0; i < k; i++) mean += h[i] * share[i]; mean = (mean / n - 60) / 24;
        for (int i = 0; i < k; i++) h[i] = (h[i] - 60) / 24;
        cloud(N, mean, h[0], h[k - 1]);
        if (first) {
            mid = S.middle;
            F.begin(F.seed, n, S);
            int order[NB]; for (int i = 0; i < n; i++) order[i] = i;     // who goes where is chance the first time: their ways cross
            for (int i = n - 1; i > 0; i--) std::swap(order[i], order[(int)(flock::hash01(F.seed * 71u + (uint32_t)i) * (i + 1)) % (i + 1)]);
            int q = 0; for (int j = 0; j < k; j++) for (int c = 0; c < share[j] && q < n; c++) F.call[order[q++]] = h[j];
            if (N.start == 1) for (int i = 0; i < n; i++) F.y[i] = F.call[i];
        } else { if (F.n != n) grow(n); F.turnTo(h, share, k); }
        if (first) for (int i = 0; i < n; i++) { y0[i] = y1[i] = F.y[i]; v0[i] = v1[i] = 0; x0[i] = x1[i] = F.x[i]; z0[i] = z1[i] = F.z[i]; }
    }
    double cMean = 0, cLow = 0, cHigh = 0;
    void cloud(const Now& N, double mean, double lo, double hi) { cMean = mean; cLow = lo; cHigh = hi; sky(N); }
    void sky(const Now& N) {
        const double r = N.v[RNG] / 24;
        if (N.sky == 1) { S.middle = cMean; S.range = .012 + r * .03; }                        // one tone
        else if (N.sky == 2) { S.middle = cLow - .5 - r * .35; S.range = .05 + r * .25; }       // below
        else if (N.sky == 3) { S.middle = cHigh + .5 + r * .35; S.range = .05 + r * .25; }      // above
        else { S.middle = cMean; S.range = r; }
    }
    void grow(int n) {
        const int was = F.n;
        F.grow(n, S);
        for (int i = was; i < n; i++) { y0[i] = y1[i] = F.y[i]; v0[i] = v1[i] = 0; x0[i] = x1[i] = F.x[i]; z0[i] = z1[i] = F.z[i]; }
        if (was) for (int i = was; i < n; i++) {                  // later ones join where the flock is, softly
            const int j = i % was; F.call[i] = F.call[j]; F.grip[i] = F.grip[j]; F.hold[i] = F.hold[j]; mem[i] = 0; here[i] = 0; late[i] = (float)t;
            F.y[i] += (F.call[i] - F.y[i]) * F.grip[i]; y0[i] = y1[i] = F.y[i];
        }
    }

    void fly(const Now& N) {   // one step of the flock, 5 ms
        S.restless = N.v[REST] / 100; S.hawk = N.v[HK] / 100; S.hx = N.v[HX] / 100; S.hy = N.v[HY] / 24 ;
        const double was = S.middle; sky(N); mid += (S.middle - mid) * .02; S.middle = mid; (void)was;
        const double T = N.v[TOG] / 100, closed = 1 - (1 - T) * (1 - T), u = N.start == 1 ? 1 : F.t / std::max(.004, N.landS);   // the flock's own clock: the same flight at every sample rate
        const double away = rel ? 1 - N.v[LEAVE] / 100 * smoother(relT / std::max(.05, .5 * N.v[REL])) : 1;
        const double gl_ = 6.6 / std::max(.004, N.v[GLIDE]), ld = std::max(20.0, 30 / std::max(.004, N.landS));
        for (int i = 0; i < F.n; i++) {
            const double e = .7 + .3 * seat[i];
            F.grip[i] = closed * smoother(u / e) * away; F.hold[i] = u < e ? ld : gl_;
            y0[i] = y1[i]; v0[i] = v1[i]; x0[i] = x1[i]; z0[i] = z1[i];
        }
        F.step(S);
        for (int i = 0; i < F.n; i++) { y1[i] = F.y[i]; v1[i] = F.vy[i]; x1[i] = F.x[i]; z1[i] = F.z[i]; sp[i] = std::min(1.5, std::fabs(F.vy[i]) * 1.6 + std::fabs(F.vx[i]) * .25); }
    }

    void tick(const Now& N) {   // the next 32 samples into oL, oR and oS (what goes to the room)
        pos = 0;
        const double dt = CT / N.sr;
        const int want = std::max(1, std::min(NB, (int)std::lround(N.v[BIRDS])));
        if (want > F.n) grow(want);
        acc += dt; t += dt; age += dt; if (rel) relT += dt;
        while (acc > flock::kStep) { acc -= flock::kStep; fly(N); }
        const float a = (float)(acc / flock::kStep);
        // the level: up in Attack, then to Sustain in Decay, and the release
        const double att = N.v[ATT], sus = N.v[SUS] / 100;
        if (rel) L *= std::exp(-6.9 * dt / std::max(.004, N.v[REL]));
        else if (t > att || L < sus) L = sus + (L - sus) * std::exp(-dt / (L < sus ? .03 : std::max(.004, N.v[DEC] / 3)));
        Ls += (L - Ls) * (1 - std::exp(-dt / .004));              // no corner where a release begins
        if (kill) killG = std::max(0.0, killG - dt / .008);
        const bool last = (rel && L < 2e-5) || killG <= 0;
        const double vs = N.v[VSENS] / 100, vg = 1 - vs * .85 * (1 - vel), level = last ? 0 : Ls * killG * vg;
        const double fe = std::exp(-t / std::max(.005, N.v[FDEC] / 2.5));
        const float cutOct = (float)(std::log2(std::max(20.0, N.v[CUT])) + N.v[FENV] / 100 * 5 * fe - vs * 1.2 * (1 - vel));
        const float q = (float)(1 / (.6 + 9 * std::pow(N.v[RES] / 100, 2.2))), dk = (float)(kq > 0 ? (q - kq) / CT : 0); if (kq <= 0) kq = q;
        const int n = F.n, nv = (n + LANE - 1) / LANE * LANE;
        const float tune = (float)(N.v[TUNE] + N.v[FINE] / 100 + N.pmSt), det = (float)N.v[DET] / 100, restl = (float)N.v[REST] / 100, invSr = (float)(1 / N.sr);
        const float vib = (float)(N.v[VIB] / 100 * .35 * dsp::clamp((t - .15) / .7, 0, 1)), ft = (float)std::fmod(t, 4096.0);
        const float width = (float)N.v[WIDTH] / 100, depth = (float)N.v[DEPTH] / 100, tone = (float)N.v[TONE] / 100, vary = (float)N.v[VARY] / 100;
        const double stag = .55 * att, rise = std::max(.002, att - stag);
        alignas(16) float mm[NB], fT[NB], gT[NB], lT[NB], rT[NB], sT[NB], wS[NB], wP[NB], wT[NB], up[NB], hT[NB];
        const float a2 = a * a, a3 = a2 * a, h00 = 2 * a3 - 3 * a2 + 1, h10 = a3 - 2 * a2 + a, h01 = 3 * a2 - 2 * a3, h11 = a3 - a2, st = (float)flock::kStep;
        for (int i = 0; i < n; i++) {
            const float y = h00 * (float)y0[i] + h10 * st * (float)v0[i] + h01 * (float)y1[i] + h11 * st * (float)v1[i];
            const float slow = qsin(ft * (.07f + .16f * rate[i]) + seat[i]), v = qsin(ft * (4.7f + 1.5f * rate[i]) + own2[i] + 1.f);
            // the birds of a note stand a little beside it, like the players of a section, and never quite still
            mm[i] = 60.f + 24.f * y + tune + det * (own[i] * .8f + .45f * slow) + vib * v * (.7f + .3f * slow) + restl * restl * .18f * slow;
        }
        const float gone = (float)(1 - std::exp(-dt / .03)); double many = 0;
        for (int i = 0; i < n; i++) {
            const float r = late[i] < 0 ? (float)((t - stag * seat[i]) / rise) : ((float)t - late[i]) / (float)std::max(.15, att);
            mem[i] = std::max(mem[i], r <= 0 ? 0.f : r >= 1 ? 1.f : r);   // how much of its attack this bird has behind it
            here[i] += ((i < want ? 1.f : 0.f) - here[i]) * gone; if (i < want && t < 1.5 * dt) here[i] = 1.f;
            up[i] = mem[i]; many += here[i];
        }
        const float norm = (float)(level * .42 / std::sqrt(std::max(1.0, many)));
        for (int i = 0; i < n; i++) {
            const float z = depth * ((float)z0[i] + ((float)z1[i] - (float)z0[i]) * a), x = (float)x0[i] + ((float)x1[i] - (float)x0[i]) * a;
            const float m = mm[i], fq = qexp2((m - 69.f) / 12.f) * 440.f;
            fT[i] = fq * invSr > .45f ? .45f : fq * invSr;
            const float fc = qexp2(cutOct + (m - 60.f) * (.45f / 12.f) - 1.3f * z + .55f * (float)sp[i]) * invSr;
            const float fl = fc > .42f ? .42f : fc < .0004f ? .0004f : fc, w2 = 1.f / (4.f * fl * fl), w1 = 1.f - w2;   // w2: half the rate over the cutoff, squared
            gT[i] = qtan(3.14159265f * fl);
            hT[i] = (1.f - 1.f / w2) / std::sqrt(w1 * w1 + w2 * q * q);   // what the filter must let through at half the rate (below)
            const float amp = norm * here[i] * up[i] * up[i] * (3.f - 2.f * up[i]) * qexp2(-(m - 60.f) * (.16f / 12.f)) / (1.f + 1.1f * z);
            const float low_ = (m - 34.f) / 26.f, nar = low_ < .2f ? .2f : low_ > 1.f ? 1.f : low_, p = (x * width * nar + 1.f) * .125f;   // 0..1/4 turn
            lT[i] = amp * qsin(.25f + p); rT[i] = amp * qsin(p); sT[i] = amp * (.55f + 1.3f * z);
            float c = tone + vary * .5f * own2[i]; c = c < 0.f ? 0.f : c > 1.f ? 1.f : c;
            const float c2 = 2.f * c, k1 = c2 < 1.f ? c2 : 2.f - c2;       // flute at 0, strings in the middle, reeds at 1
            const float sS = qsin(k1 * .25f), sO = qsin(.25f + k1 * .25f);
            wS[i] = 1.73f * sS; wT[i] = c2 < 1.f ? 1.73f * sO : 0.f; wP[i] = c2 < 1.f ? 0.f : 1.09f * sO;
        }
        for (int i = n; i < nv; i++) fT[i] = 0, gT[i] = .1f, hT[i] = 0, lT[i] = rT[i] = sT[i] = wS[i] = wP[i] = wT[i] = 0;
        // ---- the waves
        const EdgeTables& E = EdgeTables::get();
        const uint32_t WP = (uint32_t)(.31 * 4294967296.0);
        alignas(16) float wav[NB][CT];
        for (int i = 0; i < n; i++) {
            const uint32_t i1 = (uint32_t)(fT[i] * 4294967296.0); if (!inc[i]) { inc[i] = i1; aS[i] = wS[i]; aP[i] = wP[i]; aT[i] = wT[i]; g[i] = gT[i]; hi[i] = hT[i]; }
            const int32_t di = ((int32_t)i1 - (int32_t)inc[i]) / CT; uint32_t p[CT], ic = inc[i], pp = ph[i];
            for (int k = 0; k < CT; k++) { ic += (uint32_t)di; pp += ic; p[k] = pp; }
            float* b = buf[i]; const float s0 = aS[i], u0 = aP[i], t0 = aT[i], ds = (wS[i] - s0) / CT, du = (wP[i] - u0) / CT, dq = (wT[i] - t0) / CT;
            const bool pul = u0 != 0 || wP[i] != 0, tri = t0 != 0 || wT[i] != 0; float* o = b + HALF;
            if (tri) for (int k = 0; k < CT; k++) { const float s = (float)(int32_t)(p[k] ^ 0x80000000u) * 4.656612873e-10f, kf = (float)k; o[k] += s * (s0 + ds * kf) + (2.f * std::fabs(s) - 1.f) * (t0 + dq * kf); }
            else for (int k = 0; k < CT; k++) { const float s = (float)(int32_t)(p[k] ^ 0x80000000u) * 4.656612873e-10f; o[k] += s * (s0 + ds * (float)k); }
            if (pul) for (int k = 0; k < CT; k++) o[k] += ((float)(int32_t)(p[k] ^ 0x80000000u) - (float)(int32_t)((p[k] + WP) ^ 0x80000000u)) * 4.656612873e-10f * (u0 + du * (float)k);
            // the edges: where the phase goes over a mark between two samples
            const uint64_t adv = (uint64_t)CT * std::max(inc[i], ic);
            auto edges = [&](uint32_t mark, auto&& put) {
                if (((uint64_t)(uint32_t)(ph[i] - mark) + adv) >> 32 == 0) return;
                uint32_t c = inc[i];
                for (int k = 0; k < CT; k++) { c += (uint32_t)di; const uint32_t past = p[k] - mark; if (past < c) put(k, 1.0 - (double)past / (double)c, (float)c * 2.3283064e-10f); }
            };
            edges(0, [&](int k, double at, float c) {
                EdgeTables::add(E.step, at, -2.f * (s0 + ds * (float)k + u0 + du * (float)k), b + k);
                if (tri) EdgeTables::add(E.slope, at, -8.f * c * (t0 + dq * (float)k), b + k);
            });
            if (tri) edges(0x80000000u, [&](int k, double at, float c) { EdgeTables::add(E.slope, at, 8.f * c * (t0 + dq * (float)k), b + k); });
            if (pul) edges(0u - WP, [&](int k, double at, float) { EdgeTables::add(E.step, at, 2.f * (u0 + du * (float)k), b + k); });
            ph[i] = pp; inc[i] = ic; aS[i] = wS[i]; aP[i] = wP[i]; aT[i] = wT[i];
            std::memcpy(wav[i], b, sizeof(float) * CT); std::memmove(b, b + CT, sizeof(float) * TAPS); std::memset(b + TAPS, 0, sizeof(float) * CT);
        }
        for (int i = n; i < nv; i++) std::memset(wav[i], 0, sizeof wav[i]);
        // ---- each bird's own low pass, its level and its place, eight birds at a time
        for (int k = 0; k < CT; k++) oL[k] = oR[k] = oS[k] = 0;
        for (int b0 = 0; b0 < nv; b0 += LANE) {
            alignas(16) float x[CT][LANE];
            for (int l = 0; l < LANE; l++) for (int k = 0; k < CT; k++) x[k][l] = wav[b0 + l][k];
            alignas(16) float s1[LANE], s2[LANE], gg[LANE], dg[LANE], hh[LANE], dh[LANE], L_[LANE], dL[LANE], R_[LANE], dR[LANE], S_[LANE], dS[LANE];
            for (int l = 0; l < LANE; l++) {
                const int i = b0 + l; s1[l] = ic1[i]; s2[l] = ic2[i]; gg[l] = g[i]; dg[l] = (gT[i] - g[i]) / CT; hh[l] = hi[i]; dh[l] = (hT[i] - hi[i]) / CT;
                L_[l] = gl[i]; dL[l] = (lT[i] - gl[i]) / CT; R_[l] = gr[i]; dR[l] = (rT[i] - gr[i]) / CT; S_[l] = gs[i]; dS[l] = (sT[i] - gs[i]) / CT;
            }
            float qk = kq;
            for (int k = 0; k < CT; k++) {
                qk += dk; float sl = 0, sr = 0, ss = 0;
                alignas(16) float yl[LANE], yr[LANE], ys[LANE];
                for (int l = 0; l < LANE; l++) {
                    gg[l] += dg[l]; const float G = gg[l], a1 = 1.f / (1.f + G * (G + qk)), a2_ = G * a1, a3_ = G * a2_;
                    const float v3 = x[k][l] - s2[l], v1_ = a1 * s1[l] + a2_ * v3, v2 = s2[l] + a2_ * s1[l] + a3_ * v3;
                    s1[l] = 2.f * v1_ - s1[l]; s2[l] = 2.f * v2 - s2[l]; hh[l] += dh[l];
                    const float y = v2 - hh[l] * (x[k][l] - qk * v1_ - v2);   // the plain filter dies away at half the rate, a real one doesn't: 11 dB less at 16 kHz and 44.1
                    L_[l] += dL[l]; R_[l] += dR[l]; S_[l] += dS[l]; yl[l] = y * L_[l]; yr[l] = y * R_[l]; ys[l] = y * S_[l];
                }
                for (int l = 0; l < LANE; l++) { sl += yl[l]; sr += yr[l]; ss += ys[l]; }
                oL[k] += sl; oR[k] += sr; oS[k] += ss;
            }
            for (int l = 0; l < LANE; l++) { const int i = b0 + l; if (i >= NB) break; ic1[i] = std::fabs(s1[l]) < 1e-20f ? 0 : s1[l]; ic2[i] = std::fabs(s2[l]) < 1e-20f ? 0 : s2[l]; g[i] = gT[i]; hi[i] = hT[i]; gl[i] = lT[i]; gr[i] = rT[i]; gs[i] = sT[i]; }
        }
        kq = q;
        // ---- the low tone under the flock and the air of the wings
        double wing = 0, height = 0; for (int i = 0; i < n; i++) { wing += sp[i]; height += mm[i]; } wing /= std::max(1, n); height /= std::max(1, n);
        const double in = smoother(t / std::max(.003, att));
        const double gSub = level * in * N.v[SUB] / 100 * .5, gAir = level * in * N.v[AIR] / 100 * (.12 + .5 * wing) * std::sqrt(N.sr / 48000);   // noise holds less in a band the higher the rate
        lowNow = low + (lowNow - low) * std::exp(-dt * 6.6 / std::max(.01, N.v[GLIDE]));
        if (gSub > 1e-7 || subG > 1e-7) {
            const double si = dsp::mtof(lowNow + N.v[TUNE] + N.v[FINE] / 100 + N.pmSt) / N.sr; if (subInc <= 0) subInc = si;
            const double di = (si - subInc) / CT, dg = (gSub - subG) / CT;
            for (int k = 0; k < CT; k++) {
                subInc += di; subPh += subInc; if (subPh >= 1) subPh -= 1; subG += dg;
                const float s = qsin((float)subPh), c = qsin((float)subPh * 2.f + .25f), y = (float)subG * (s - .22f * c);   // with a soft octave, so small speakers hear it
                oL[k] += y; oR[k] += y;
            }
            subG = gSub;
        }
        if (gAir > 1e-7 || airG > 1e-7) {
            const double f = dsp::clamp(dsp::mtof(height + 26) * (1 + wing), 500, 9000); airF = airF <= 0 ? f : airF + (f - airF) * .2;
            for (auto& a_ : an) a_.set(airF, .8, N.sr);
            const double dg = (gAir - airG) / CT;
            for (int k = 0; k < CT; k++) { airG += dg; an[0].tick(nz.next()); an[1].tick(nz.next()); const float l = (float)(airG * an[0].bandNorm()), r = (float)(airG * an[1].bandNorm()); oL[k] += l; oR[k] += r; oS[k] += .5f * (l + r); }
            airG = gAir;
        }
        if (last) on = false;
    }
};

class Starlings : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"tog", "Together", "%", 0, 100, 100}, {"rest", "Restless", "%", 0, 100, 30}, {"birds", "Birds", "", 4, 64, 40},
            {"land", "Landing", "s", .004, 20, 1.6}, {"glide", "Glide", "s", .004, 8, .5}, {"rng", "Sky", "st", 1, 48, 22}, {"oct", "Octaves", "", 0, 4, 1},
            {"det", "Detune", "ct", 0, 80, 10}, {"vib", "Vibrato", "%", 0, 100, 15}, {"tone", "Colour", "%", 0, 100, 45}, {"vary", "Variety", "%", 0, 100, 40},
            {"cut", "Bright", "Hz", 60, 18000, 3200}, {"res", "Resonance", "%", 0, 100, 8}, {"fenv", "Sweep", "%", -100, 100, 0}, {"fdec", "Sweep time", "s", .01, 10, .6},
            {"att", "Attack", "s", .001, 10, .25}, {"dec", "Decay", "s", .01, 10, 1}, {"sus", "Sustain", "%", 0, 100, 100}, {"rel", "Release", "s", .01, 15, 1.8},
            {"leave", "Fly off", "%", 0, 100, 0}, {"air", "Air", "%", 0, 100, 10}, {"sub", "Ground", "%", 0, 100, 20},
            {"vox", "Voice", "%", 0, 100, 0}, {"vow", "Vowel", "%", 0, 100, 50},
            {"width", "Width", "%", 0, 100, 85}, {"depth", "Distance", "%", 0, 100, 50}, {"space", "Space", "%", 0, 100, 35},
            {"hk", "Hawk", "%", 0, 100, 0}, {"hx", "Hawk across", "%", -100, 100, 0}, {"hy", "Hawk height", "st", -36, 36, 0}, {"seed", "Flock", "", 1, 99, 1},
            {"tune", "Tune", "st", -24, 24, 0}, {"fine", "Fine", "ct", -100, 100, 0}, {"vsens", "Velocity", "%", 0, 100, 60}, {"gain", "Volume", "dB", -24, 12, 0}};
        return P;
    }
    Starlings() { for (const ParamInfo& q : params()) vals_[q.key] = q.def; }   // every number exists: a live change never allocates
    void setText(const std::string& key, const std::string& v) override {
        if (key == "lsync") { static const struct { const char* k; double b; } B[] = {{"1/8", .5}, {"1/4", 1}, {"1/2", 2}, {"1", 4}, {"2", 8}, {"4", 16}, {"8", 32}};
            landBeats_ = 0; for (auto& q : B) if (v == q.k) landBeats_ = q.b; }
        else if (key == "sky") sky_ = v == "one" ? 1 : v == "below" ? 2 : v == "above" ? 3 : 0;
        else if (key == "start") start_ = v == "notes" ? 1 : 0;
        else if (key == "play") anew_ = v == "anew";
        else if (key == "src") ownKeys_ = v.empty() || v == "off";
    }
    bool liveText(const std::string& key, const std::string&) const override { return key == "lsync" || key == "sky" || key == "start" || key == "play"; }
    void setJson(const JValue& o) override { Params q; q.v = o; notes_.read(q); Instrument::setJson(o); }   // the song's notes (song_notes.h)
    void songBeat(double beat, double bpf, bool rolling) override { beat_ = beat; bpf_ = bpf; rolling_ = rolling; at_ = 0; }
    int drRead(float* o, uint32_t& seq) const override { if (!seq_) return 0; seq = seq_; std::memcpy(o, dr_, sizeof dr_); return 64; }

protected:
    void reset() override {
        (void)EdgeTables::get();
        for (Bank& b : bank_) b.on = false;
        room_.prepare(sr_); pitchModReset(); settle(); count_ = 0; age_ = 0; seq_ = 0; pmSt_ = 0;
        for (auto& c : fm_) for (auto& f : c) f.reset();
        gain_ = gainT(); space_ = p("space") / 100; vox_ = p("vox") / 100; vow_ = p("vow") / 100; left_ = 0;
    }
    void settle() override { const auto& P = params(); for (int i = 0; i < kN; i++) g_[i].v = g_[i].t = p(P[i].key); gain_ = gainT(); space_ = p("space") / 100; vox_ = p("vox") / 100; vow_ = p("vow") / 100; }
    void changed(const std::string& key) override { const auto& P = params(); for (int i = 0; i < kN; i++) if (P[i].key == key) { g_[i].t = p(key); return; } }

    void onNoteOn(int pitch, double vel) override {
        look();
        Bank* b = nullptr;
        // a chord comes as several keys within a moment: they are one flock. Later keys turn the flock, or start another one
        for (Bank& q : bank_) if (q.on && !q.kill && (!q.rel || q.relT < .04) && (anew_ ? !q.rel && q.t < .03 : true) && (!b || q.born > b->born)) b = &q;
        if (b) {
            if (b->rel) { b->rel = false; b->relT = 0; b->nk = 0; }
            b->add(pitch); b->vel = std::max(vel, b->t < .03 ? b->vel : 0.0); b->turnIn = b->t < .0008 ? -1 : 0;
            if (b->turnIn < 0) aim(*b, true);
            return;
        }
        for (Bank& q : bank_) if (!q.on) { b = &q; break; }
        int busy = 0; Bank* old = nullptr;
        for (Bank& q : bank_) if (q.on && !q.kill) { busy++; if (!old || q.born < old->born) old = &q; }
        if (busy >= SOUNDING && old) old->kill = true;               // three at most: the oldest makes room in 8 ms
        if (!b) { b = &bank_[0]; for (Bank& q : bank_) if (q.kill && (!b->kill || q.killG < b->killG)) b = &q; }
        fill();
        b->start(now_, (uint32_t)std::lround(p("seed")) * 1009u + (uint32_t)(count_++ % 7) * 101u, ++age_);
        b->vel = vel; b->add(pitch); aim(*b, true);
    }
    void onNoteOff(int pitch) override {
        for (Bank& b : bank_) if (b.on && !b.rel && b.drop(pitch)) {
            if (!b.nk) { b.rel = true; b.relT = 0; b.turnIn = -1; }
            else b.turnIn = (long)(.06 * sr_ / CT) + 1;             // a hand lifts its fingers one by one: the flock waits a moment before it turns
        }
    }
    void onAllOff() override { for (Bank& b : bank_) if (b.on) { b.nk = 0; b.rel = true; b.kill = true; } }

    void renderSpan(float* L, float* R, int n) override {
        double send[CT], ret[CT];
        for (int i = 0; i < n;) {
            bool any = false; for (Bank& b : bank_) any |= b.on || b.pos < CT;
            if (!any && !room_.ringing() && quietFm()) { for (int k = i; k < n; k++) { L[k] = R[k] = 0; pitchMod(sr_); } at_ += n - i; left_ = 0; pmSt_ = 0; for (Glide& g : g_) g.v = g.t; return; }
            if (left_ <= 0) { look(); left_ = CT; }                 // the dials move on in pieces of 32 samples as well
            int m = std::min(n - i, left_);
            for (Bank& b : bank_) if (b.on || b.pos < CT) m = std::min(m, b.pos < CT ? CT - b.pos : CT);
            for (int k = 0; k < m; k++) { L[i + k] = R[i + k] = 0; send[k] = 0; }
            for (Bank& b : bank_) {
                if (b.pos >= CT) { if (!b.on) continue; fill(); follow(b); b.tick(now_); if (!b.on) { /* its last piece still sounds */ } }
                for (int k = 0; k < m; k++) { L[i + k] += b.oL[b.pos + k]; R[i + k] += b.oR[b.pos + k]; send[k] += b.oS[b.pos + k]; }
                b.pos += m;
            }
            double pm = 1; for (int k = 0; k < m; k++) pm = pitchMod(sr_);
            pmSt_ = pm == 1 ? 0 : 12 * std::log2(pm);               // where the wheel stands when the next piece begins
            voice(L + i, R + i, send, m);
            for (int k = 0; k < m; k++) { space_ += (g_[SPACE].t / 100 - space_) * kc_; ret[k] = space_ < 1e-5 ? 0 : space_ * 1.5; }
            room_.process(send, ret, L + i, R + i, m);
            const double gt = gainT();
            for (int k = 0; k < m; k++) { gain_ += (gt - gain_) * kc_; L[i + k] *= (float)gain_; R[i + k] *= (float)gain_; }
            i += m; at_ += m; left_ -= m;
            tell(m);
        }
    }

private:
    double gainT() const { return std::pow(10.0, p("gain") / 20) * .55; }
    void look() { const double c = std::exp(-CT / (.012 * sr_)); kc_ = 1 - std::exp(-1 / (.01 * sr_)); for (Glide& g : g_) g.go(c); }
    void fill() {
        for (int i = 0; i < kN; i++) now_.v[i] = g_[i].v;
        now_.v[BIRDS] = g_[BIRDS].t; now_.v[OCT] = g_[OCT].t; now_.pmSt = pmSt_; now_.sky = sky_; now_.start = start_; now_.sr = sr_;
        now_.landS = landBeats_ > 0 ? landBeats_ * 60 / bpm_ : now_.v[LAND];
    }
    // the notes a flock lands on: its keys, or the song's chord or key round the lowest key
    void aim(Bank& b, bool first) {
        if (!first && b.F.n == 0) first = true;
        fill();
        const int bits = songBits(); b.chord = bits;
        if (!bits) { b.aim(now_, b.keys, b.nk, first); return; }
        int lo = 127; for (int i = 0; i < b.nk; i++) lo = std::min(lo, b.keys[i]);
        if (!b.nk) return;
        int notes[24], m = 0; for (int q = lo; q < lo + 12 && m < 12; q++) if (bits >> (q % 12) & 1) notes[m++] = q;
        b.aim(now_, notes, m, first);
    }
    int songBits() const { if (ownKeys_) return 0; const int m = notes_.at(beat_ + at_ * bpf_); return m == 0xFFF ? 0 : m; }   // 0: the held keys
    void follow(Bank& b) {
        if (b.turnIn > 0 && --b.turnIn > 0) return;
        const int bits = b.rel ? 0 : songBits();
        if (b.turnIn == 0 || (bits && bits != b.chord)) { b.turnIn = -1; if (b.nk) aim(b, false); }
    }
    // Voice: three formants of a singing mouth over the flock. The dial goes from the flock's own sound to only what the mouth lets out
    bool quietFm() const { for (auto& c : fm_) for (auto& f : c) if (std::fabs(f.ic1) + std::fabs(f.ic2) > 1e-9) return false; return true; }
    void voice(float* L, float* R, double* send, int n) {
        vox_ = g_[VOX].v / 100; vow_ = g_[VOW].v / 100;
        if (vox_ < 1e-4 && wet_ < 1e-5) { if (g_[VOX].t == 0) { for (auto& c : fm_) for (auto& f : c) f.reset(); wet_ = 0; } return; }
        // Oo, Oh, Ah, Eh, Ee: where a mouth rings (Hz) and how loud (Peterson and Barney's averages, 1952)
        static const double F[5][3] = {{300, 870, 2240}, {570, 840, 2410}, {730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}}, G[5][3] = {{1.2, .5, .12}, {1.1, .8, .14}, {1, .9, .22}, {1, .7, .4}, {1.2, .45, .45}};
        const double q = dsp::clamp(vow_, 0, 1) * 4; const int k0 = std::min(3, (int)q); const double u = q - k0;
        double g[3]; for (int f = 0; f < 3; f++) {
            const double hz = 1.08 * F[k0][f] * std::pow(F[k0 + 1][f] / F[k0][f], u); g[f] = (G[k0][f] + (G[k0 + 1][f] - G[k0][f]) * u) * 2.4;
            fm_[0][f].set(hz, 5 + 1.5 * f, sr_); fm_[1][f].set(hz * 1.015, 5 + 1.5 * f, sr_);
        }
        for (int k = 0; k < n; k++) {
            wet_ += (vox_ - wet_) * kc_;
            const double l = L[k], r = R[k]; double a = 0, b = 0;
            for (int f = 0; f < 3; f++) { fm_[0][f].tick(l); fm_[1][f].tick(r); a += g[f] * fm_[0][f].bandNorm(); b += g[f] * fm_[1][f].bandNorm(); }
            const double dry = 1 - .93 * wet_;
            L[k] = (float)(l * dry + a * wet_); R[k] = (float)(r * dry + b * wet_); send[k] = send[k] * dry + .45 * (a + b) * wet_;
        }
    }
    // for the picture: how many birds, how loud, then a bird a number (left-right in 2048 steps, height in 4096)
    void tell(int m) {
        if ((say_ -= m) > 0) return;
        say_ = (long)(sr_ / 40);
        const Bank* b = nullptr; for (const Bank& q : bank_) if (q.on && (!b || q.born > b->born)) b = &q;
        if (!b) return;
        const int n = std::min(63, std::min(b->F.n, (int)std::lround(g_[BIRDS].t)));
        dr_[0] = (float)(n + .5 * dsp::clamp(b->L, 0, 1));
        for (int i = 0; i < 63; i++) dr_[i + 1] = i < n ? (float)((int)dsp::clamp((b->F.x[i] + 1) * 1023.5, 0, 2047) * 4096 + (int)dsp::clamp((b->F.y[i] + 2) * 1023.75, 0, 4095)) : 0;
        seq_++;
    }

    Bank bank_[NF];
    std::array<Glide, kN> g_; Now now_{};
    SpaceRoom room_; dsp::Svf fm_[2][3];
    double gain_ = 1, space_ = 0, vox_ = 0, vow_ = .5, wet_ = 0, kc_ = .01, pmSt_ = 0, landBeats_ = 0, beat_ = 0, bpf_ = 0; long at_ = 0, say_ = 0; int left_ = 0;
    bool rolling_ = false, anew_ = false, ownKeys_ = true; int sky_ = 0, start_ = 0;
    SongNotes notes_;
    unsigned long age_ = 0; unsigned count_ = 0; float dr_[64] = {}; uint32_t seq_ = 0;
};

}  // namespace
REGISTER_AL_INSTRUMENT("starl", Starlings);

}  // namespace inst
}  // namespace al
