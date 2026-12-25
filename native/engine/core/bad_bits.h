// Bad Signal's crusher (25 Dec 2026): five converters that were never good enough, at a clock of their own.
//
//   stairs    plain numbers with too few bits. What the rounding does to the sound is the choice `dith`: nothing (the error follows
//             the notes), noise (the error becomes hiss), pushed up (the hiss goes to the top, twice shaped), pattern (eight fixed
//             thresholds in turn, a pixel picture's dither: the error becomes notes at an eighth of the clock and above).
//   phone     a telephone line's logarithmic steps (mu-law) with fewer bits than its eight: quiet sounds keep their detail.
//   cart      a game cartridge: only the difference to a guess is kept, in steps that grow and shrink (ADPCM), 15 codes down to 3.
//   onebit    up or down, nothing else, four times a clock (CVSD): what moves too fast is cut to slopes.
//   wrong     the numbers are written in one code and read in another (Gray as binary) from the lowest bit upwards: it folds.
//
// The dirt that is wanted: the rounding and the images over the clock. Not wanted, and kept out: the staircase's own mirror images
// round the host's rate. Every step goes out as a band-limited step (sinc, 16 taps, 8 frames late), so the images stay at exact
// places beside the clock at every sample rate. With `edge` on "fold" the way in is left open too, and then the highs fold.
//
// What the crusher changes is worked out as a difference and added to the untouched sound, without anything below `low`: the bass
// stays clean and in its place. For that the crushed sound must not lag: a slow clock and its filters are late by themselves, so
// everything waits until both are together (1.3 ms, enough for clocks down to 2.5 kHz). The level is held to what came in. Silence stays silence, with dither too.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace al {
namespace bits {

struct Crusher {
    static constexpr int kHalf = 8, kTaps = 2 * kHalf, kPhases = 128, kMost = 256;
    static int wait(double rate) { return rate > 70000 ? 128 : 64; }
    enum Kind { Stairs, Phone, Cart, OneBit, Wrong };
    enum Dither { Plain, Noise, Up, Pattern };
    enum Edge { Soft, Steps, Fold };
    double sr = 48000, amount = .5, ride = 0; int kind = Stairs, dith = Plain, edge = Steps;
    struct Svf { double a = 0, b = 0; };
    struct Side {
        Svf split, in[2], out[2], clean; double x[4] = {0, 0, 0, 0};            // the last frames after the way in, for a clock between two frames
        double held = 0, pred = 0, step = .01, e1 = 0, e2 = 0, fix[kTaps] = {}, naive[kHalf + 1] = {}, high[kMost] = {}, wet[kMost] = {}, eIn = 0, eOut = 0; int run = 0, last = 0;
    } s[2];
    double ph = 0, env = 0, fast = 0, slow = 0, makeup = 1; int at = 0, na = 0, ha = 0, count = 0, tuned = 0, late = 64; uint32_t rnd = 0x1234567u;
    double pad = -1, padTo = 0, over = 4, inG = 0, inC = -1, lowG = 0, lowC = -1; float bitsNow = 0; double clockNow = 0;
    double up1, dn1, fUp, fDn, sUp, sDn, eq;

    static const std::vector<double>& table() {     // a step's missing part: the band-limited step less the hard one
        static const std::vector<double> t = [] {
            std::vector<double> o((size_t)((kPhases + 1) * kTaps));
            constexpr int fine = 64; const int n = kTaps * fine; std::vector<double> c((size_t)n + 1, 0);
            double sum = 0; for (int i = 0; i < n; i++) { const double x = (i + .5) / fine - kHalf, w = .5 + .5 * std::cos(M_PI * x / kHalf); sum += (std::fabs(x) < 1e-9 ? .94 : std::sin(M_PI * .94 * x) / (M_PI * x)) * w / fine; c[(size_t)i + 1] = sum; }
            for (auto& v : c) v /= sum;
            for (int p = 0; p <= kPhases; p++) for (int k = 0; k < kTaps; k++) {      // k frames after the frame of the clock, which was p / kPhases of a frame earlier
                const double x = k + (double)p / kPhases, q = std::min(x * fine, (double)n); const int i = std::min((int)q, n - 1);
                o[(size_t)(p * kTaps + k)] = c[(size_t)i] + (q - i) * (c[(size_t)i + 1] - c[(size_t)i]) - (x >= kHalf ? 1 : 0);
            }
            return o;
        }();
        return t;
    }
    void make(double rate) {
        sr = rate; late = wait(rate); table(); auto k = [&](double ms) { return 1 - std::exp(-1000 / (ms * sr)); };
        up1 = k(.5); dn1 = k(120); fUp = k(.4); fDn = k(35); sUp = k(60); sDn = k(260); eq = k(250);
    }
    void clear() { for (auto& q : s) q = Side(); ph = 0; env = fast = slow = 0; makeup = 1; tuned = 0; pad = -1; clockNow = 0; }
    static double lp(Svf& z, double x, double g, double r) { const double hp = (x - (r + g) * z.a - z.b) / (1 + g * (g + r)), bp = g * hp + z.a, y = g * bp + z.b; z.a = g * hp + bp; z.b = g * bp + y; return y; }
    static double hp(Svf& z, double x, double g, double r) { const double y = (x - (r + g) * z.a - z.b) / (1 + g * (g + r)), bp = g * y + z.a, lo = g * bp + z.b; z.a = g * y + bp; z.b = g * bp + lo; return y; }
    double white() { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return (int32_t)rnd * (1.0 / 2147483648.0); }

    // one number through the converter; everything is measured in `full`, the loudest it can say
    double convert(Side& q, double x, double full, int flip) {
        double v = std::clamp(x / full, -1.0, 1.0); const double a = amount;
        switch (kind) {
        case Stairs: {
            const double bitsN = 9 - 7.7 * std::pow(a, .75), L = std::pow(2, bitsN - 1); bitsNow = (float)bitsN; static constexpr double kPat[8] = {0, 4, 2, 6, 1, 5, 3, 7};
            const double w = dith == Up ? v - (2 * q.e1 - q.e2) : v;
            const double d = dith == Plain || env < 2e-4 ? 0 : dith == Pattern ? (kPat[count & 7] + .5) / 8 - .5 : .5 * (white() + white());
            const double y = std::clamp(std::round(w * L + d) / L, -1.0 - 1 / L, 1.0 + 1 / L);
            if (dith == Up) { q.e2 = q.e1; q.e1 = std::clamp(y - w, -1.5 / L, 1.5 / L); }
            v = y; break; }
        case Phone: {
            const double bitsN = 7 - 5 * a, L = std::pow(2, bitsN - 1); bitsNow = (float)bitsN; const double c = std::round(std::log1p(255 * std::fabs(v)) / std::log(256.0) * L) / L;
            v = std::copysign((std::pow(256.0, std::min(c, 1.0)) - 1) / 255, v); break; }
        case Cart: {
            const int N = std::clamp((int)std::lround(7 * std::pow(1 / 7.0, 1.1 * a)), 1, 7); bitsNow = (float)std::log2(2 * N + 1); q.pred *= .985;
            const int code = std::clamp((int)std::lround((v - q.pred) / q.step), -N, N); q.pred = std::clamp(q.pred + code * q.step, -1.2, 1.2);
            const double u = (double)std::abs(code) / N; q.step = std::clamp(q.step * (u > .7 ? 1.55 : u < .4 ? .82 : 1.0), .003 + .03 * a * a, .7); v = q.pred; break; }
        case OneBit: {
            bitsNow = 1; const int b = v > q.pred ? 1 : -1; q.run = b == q.last ? q.run + 1 : 0; q.last = b;
            q.step = std::clamp(q.run >= 2 ? q.step * (1.5 - .32 * a) : q.step * (.86 + .1 * a), .002 + .05 * a * a, .5); q.pred = std::clamp(q.pred * .99 + b * q.step, -1.2, 1.2); v = q.pred; break; }
        default: {
            const int k = 1 + (int)std::lround(6 * a), mask = (1 << k) - 1; bitsNow = (float)k; const int m = (int)(std::fabs(v) * 127.99);
            v = std::copysign(((m & ~mask) | ((m ^ (m >> 1)) & mask)) / 127.0, v); }
        }
        if (flip >= 0 && std::fabs(v) > .012) v = std::copysign((double)((int)(std::min(std::fabs(v), 1.0) * 127) ^ (1 << flip)) / 127, v);      // a bit that arrives upside down
        return v * full;
    }

    // one frame. In: the sound, the clock in Hz, the bit that arrives wrong (-1: none). Out: what the crusher changes of the sound
    // `late` frames ago
    void frame(double l, double r, double clock, double low, int flip, double& ol, double& orr) {
        if (--tuned <= 0) {
            tuned = 16; clock = std::clamp(clock, 200.0, .55 * sr); clockNow = clock = clockNow <= 0 ? clock : clockNow * std::pow(clock / clockNow, 1 - std::exp(-16 / (.004 * sr))); const double c = std::min(.44 * clock, .45 * sr);     // the clock slides, 4 ms
            if (c != inC) { inC = c; inG = std::tan(M_PI * c / sr); }
            over = kind == OneBit ? std::pow(4.0, 1 - .85 * amount) : 1;
            const double filt = 2.613 / (2 * M_PI * inC) * sr, own = kHalf + 1 + .5 * sr / (clock * over) + (edge == Fold ? 0 : filt) + (edge == Soft || kind == OneBit ? filt : 0);
            padTo = std::max(0.0, std::round(late - own)); if (pad < 0) pad = padTo;
            if (low != lowC) { lowC = low; lowG = std::tan(M_PI * std::clamp(low, 15.0, .2 * sr) / sr); }
        }
        const double raw[2] = {l, r}; double hi[2];
        for (int c = 0; c < 2; c++) {
            Side& q = s[c]; hi[c] = raw[c] - lp(q.split, raw[c], lowG, M_SQRT2); q.high[ha] = hi[c];
            double x = hi[c]; if (edge != Fold) { x = lp(q.in[0], x, inG, .7654); x = lp(q.in[1], x, inG, 1.8478); }
            q.x[0] = q.x[1]; q.x[1] = q.x[2]; q.x[2] = q.x[3]; q.x[3] = x;
        }
        const double lv = std::max(std::fabs(hi[0]), std::fabs(hi[1])); env += (lv > env ? up1 : dn1) * (lv - env); fast += (lv > fast ? fUp : fDn) * (lv - fast); slow += (lv > slow ? sUp : sDn) * (lv - slow);
        const double rate = std::min(clockNow * over / sr, 4.0); ph += rate;
        while (ph >= 1) {
            ph -= 1; const double ago = std::min(ph / rate, 1.0);          // how long ago the clock struck, in frames
            const double full = ride > 0 ? std::pow(std::max(env * 1.05, 1e-5), ride) : 1; count++;
            const double* t = &table()[(size_t)(std::min(kPhases, (int)std::lround(ago * kPhases)) * kTaps)];
            for (auto& q : s) {
                const double u = 1 - ago, a = q.x[0], b = q.x[1], c = q.x[2], d = q.x[3];     // between the two middle ones of four
                const double x = b + .5 * u * (c - a + u * (2 * a - 5 * b + 4 * c - d + u * (3 * (b - c) + d - a)));
                const double y = env < 1e-6 ? 0 : convert(q, x, full, flip), jump = y - q.held; q.held = y;
                if (jump != 0) for (int k = 0; k < kTaps; k++) q.fix[(at + k) & (kTaps - 1)] += jump * t[k];
            }
        }
        const int nb = na >= kHalf ? 0 : na + 1, then = (ha - late) & (kMost - 1); double o[2], sumI = 0, sumO = 0;
        pad += std::clamp(padTo - pad, -.25, .25); const int pi = (int)pad; const double pf = pad - pi;
        for (int c = 0; c < 2; c++) {
            Side& q = s[c]; q.naive[na] = q.held; double y = q.naive[nb] + q.fix[at]; q.fix[at] = 0;
            if (edge == Soft || kind == OneBit) { y = lp(q.out[0], y, inG, .7654); y = lp(q.out[1], y, inG, 1.8478); }
            q.wet[ha] = y; y = q.wet[(ha - pi) & (kMost - 1)]; if (pf > 0) y += pf * (q.wet[(ha - pi - 1) & (kMost - 1)] - y);
            const double h = q.high[then]; q.eIn += eq * (h * h - q.eIn); q.eOut += eq * (y * y - q.eOut); sumI += q.eIn; sumO += q.eOut;
            o[c] = hp(q.clean, y * makeup - h, lowG, M_SQRT2);
        }
        if (!(tuned & 7)) makeup += .02 * (std::clamp(std::sqrt((sumI + 1e-9) / (sumO + 1e-9)), .3, 1.8) - makeup);
        at = (at + 1) & (kTaps - 1); na = nb; ha = (ha + 1) & (kMost - 1); ol = o[0]; orr = o[1];
    }
    double hit() const { return std::clamp((fast / (slow + 1e-6) - 1.25) / .9, 0.0, 1.0); }      // 1 on a hit, 0 between hits
    void flushTiny() {
        auto z = [](double& v) { if (std::fabs(v) < 1e-25) v = 0; };
        for (auto& q : s) { for (Svf* f : {&q.split, &q.in[0], &q.in[1], &q.out[0], &q.out[1], &q.clean}) { z(f->a); z(f->b); } z(q.pred); z(q.held); z(q.e1); z(q.e2); z(q.eIn); z(q.eOut); }
        z(env); z(fast); z(slow);
    }
};

}  // namespace bits
}  // namespace al
