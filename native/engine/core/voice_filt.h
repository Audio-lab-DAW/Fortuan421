// Filters that fit inside one note (25 Dec 2026), used by the Filter and the Auto Filter (dev_filt.h), the Grid's Type filter
// and the two-part synth. Every one works on one channel, one sample at a time (Ring: 32 at a time), at whatever rate it is
// told, and has no memory outside itself. What costs time to work out stands apart (Coef), so that left and right, or all the
// voices of a note, share it.
//
//   Morph   one Type dial (0 .. 1): low-pass, band-pass at 1/3, high-pass at 2/3, notch at 1, and every place between. A
//           state-variable filter gives all of them at once; at the cutoff the low and the band pass stand a quarter turn apart, and
//           so do the band and the high pass, so an equal-power fade keeps the level: a tone at the cutoff stays exactly as loud
//           from low to high, white noise from low to band too. Towards the notch the low pass comes back in beside the high pass.
//   Crunch  a low-pass that eats its own dirt: what a cubed tanh makes of its output, without the clean part, goes round into its
//           input again. Compared with the same loop round a stage in front of the filter: here the filter stands behind everything
//           that bends, and nearly nothing folds back. Against itself at 16x (24 settings, 997 and 6311 Hz, dirt 0 .. 1) the median
//           is -153 dB at 2x and -165 at 4x; in some places it swings at a half of the pitch it is fed, which is the wanted dirt.
//           The dirt lives on the sound that comes in: the loop opens as the input falls silent, so it can never scream on.
//   Switched  the filter as a chip with switched capacitors makes it: it reads the sound only as often as its clock ticks, works in
//           those steps, and holds each step until the next. Dirt slows the clock from 40 kHz (nothing to hear) to about three times
//           the cutoff. What the slow clock folds and mirrors is the wanted dirt; what the song's own rate would fold is not: the
//           steps are band-limited (8 points, Kaiser), the sound is read between samples (6-point Lagrange). Against
//           itself at 16x: median -52 dB at the song's rate, -111 at 2x (worst -71), -118 at 4x (worst -98).
//   Tone    one dial, -1 .. 1: left takes the highs away, right the lows, 12 dB an octave. In the middle it is not there: the same
//           bits come out as went in.
//   Ring    a plate or a skin (Material) of up to 32 ringing tones, every one on a note the song allows (song_notes.h), on the bank
//           that Ceiba, Obsidian and Carousel share (ring_bank.h: compared there with the direct and the state-variable form).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../../dsp/al_dsp.h"
#include "plate_tones.h"
#include "ring_bank.h"
#include "song_notes.h"

namespace al {
namespace vfilt {

// resonance 0 .. 1 as the filter's Q: flat at 0, a sharp ring at 1; and what that is turned down by, so that it stays in the sound
inline double qOf(double res) { return 0.7071067811865476 * std::exp(dsp::clampd(res, 0, 1.2) * 3.5553480614894135); }   // up to 24.7
inline double tame(double q) { return q > 0.7071067811865476 ? std::pow(q * 1.4142135623730951, -.35) : 1; }

// ------------------------------------------------------------------------------------------------ Morph
struct Morph {
    struct Coef {
        double g = 0, k = 1.4142, a1 = 1, l = 1, b = 0, h = 0;
        void tune(double fc, double q, double sr) {
            g = std::tan(dsp::kPi * dsp::clampd(fc, 2, sr * .49) / sr); k = 1 / q; a1 = 1 / (1 + g * (g + k));
        }
        void type(double t, double q) {
            const double z = dsp::clampd(t, 0, 1) * 3, a = .5 * dsp::kPi;
            if (z < 1) { l = std::cos(a * z); b = std::sin(a * z); h = 0; }
            else if (z < 2) { l = 0; b = std::cos(a * (z - 1)); h = std::sin(a * (z - 1)); }
            else { l = z - 2; b = 0; h = 1; }
            const double u = tame(z < 2 ? q : q + (.7071067811865476 - q) * (z - 2)); l *= u; b *= u; h *= u;   // a notch has no peak to tame
        }
        void set(double fc, double res, double t, double sr) { const double q = qOf(res); tune(fc, q, sr); type(t, q); }
    };
    double s1 = 0, s2 = 0;
    void reset() { s1 = s2 = 0; }
    double tick(const Coef& c, double x) {
        const double hp = (x - (c.g + c.k) * s1 - s2) * c.a1, bp = c.g * hp + s1, lp = c.g * bp + s2;
        s1 = dsp::flush(c.g * hp + bp); s2 = dsp::flush(c.g * bp + lp);
        return c.l * lp + c.b * bp + c.h * hp;
    }
};

// the curves on their tables: made once, off the audio thread (Curves::get() in a constructor)
struct Curves {
    dsp::AdCurve bend, dirt;
    Curves() : bend([](double v) { return std::tanh(v); }), dirt([](double v) { const double t = std::tanh(v); return t * t * t; }) {}
    static const Curves& get() { static const Curves c; return c; }
};

// ------------------------------------------------------------------------------------------------ Crunch
struct Crunch {
    struct Coef {
        double g = 0, k = 1.4142, a1 = 1, in = 1, fb = 0, dirt = 0, out = 1, hp = 0, up = 0, down = 0;
        void set(double fc, double res, double d, double sr) {
            const double q = qOf(res); d = dsp::clampd(d, 0, 1);
            g = std::tan(dsp::kPi * dsp::clampd(fc, 2, sr * .45) / sr); k = 1 / q; a1 = 1 / (1 + g * (g + k));
            in = 1 + 7 * d; dirt = d; fb = 1.6 * d; out = tame(q) * std::pow(in, -.6);
            if (sr != sr_) { sr_ = sr; hp = 1 - std::exp(-dsp::kTau * 40 / sr); up = 1 - std::exp(-1 / (.001 * sr)); down = 1 - std::exp(-1 / (.05 * sr)); }
        }
    private: double sr_ = 0;
    };
    const Curves& cv = Curves::get();
    double s1 = 0, s2 = 0, e = 0, low = 0, heard = 0; dsp::AdState sd, sb; dsp::AdaaFlat flat;
    void reset() { s1 = s2 = e = low = heard = 0; sd = sb = {}; flat.reset(); }
    double tick(const Coef& c, double x) {
        const double a = std::fabs(x); heard = dsp::flush(heard + (a - heard) * (a > heard ? c.up : c.down));
        const double v = c.in * x + c.fb * std::min(1.0, heard * 16) * e;   // fully awake above -24 dB
        const double hp = (v - (c.g + c.k) * s1 - s2) * c.a1, bp = c.g * hp + s1, lp = c.g * bp + s2;
        s1 = dsp::flush(4 * soft(.25 * (c.g * hp + bp))); s2 = dsp::flush(c.g * bp + lp);   // the ring stays inside +-4
        const double d = cv.dirt.tick(sd, 1.3 * lp); low = dsp::flush(low + (d - low) * c.hp); e = d - low;
        const double b = flat.tick(cv.bend.tick(sb, lp));
        return (lp + c.dirt * (b - lp)) * c.out;
    }
    static double soft(double v) { return std::fabs(v) < 1e-3 ? v : std::tanh(v); }
};

// ------------------------------------------------------------------------------------------------ Switched
struct Switched {
    static constexpr int kLate = 7;   // samples at the rate it runs at: 3 to read between them, 4 for the steps' own shape
    struct Coef {
        double inc = .4, per = 2.5, g = 0, k = 1.4142, a1 = 1, out = 1;
        void set(double fc, double res, double d, double sr) {
            const double top = std::min(40000.0, .9 * sr), slow = dsp::clampd(3.2 * fc, 60, top), q = qOf(res);
            const double clock = top * std::pow(slow / top, dsp::clampd(d, 0, 1));
            inc = clock / sr; per = 1 / inc; g = std::tan(dsp::kPi * std::min(fc / clock, .42)); k = 1 / q; a1 = 1 / (1 + g * (g + k)); out = tame(q);
        }
    };
    // a step's own shape between two rates: the integral of a windowed sinc less the plain step
    struct Table {
        static constexpr int kPer = 256;
        double t[8 * kPer + 1];
        Table() {
            auto i0 = [](double v) { double s = 1, q = 1; for (int i = 1; i < 30; i++) { q *= v * v / (4.0 * i * i); s += q; } return s; };
            auto h = [&](double u) { const double w = 1 - u * u / 16; return w <= 0 ? 0 : (u == 0 ? 1 : std::sin(dsp::kPi * u) / (dsp::kPi * u)) * i0(7.5 * std::sqrt(w)) / i0(7.5); };
            t[0] = 0; const double d = 1.0 / kPer;
            for (int i = 0; i < 8 * kPer; i++) { const double a = -4 + i * d; t[i + 1] = t[i] + d / 6 * (h(a) + 4 * h(a + d / 2) + h(a + d)); }
            const double all = t[8 * kPer];
            for (int i = 0; i <= 8 * kPer; i++) t[i] /= all;
        }
        double at(double u) const { const double q = (u + 4) * kPer; const int i = std::min(8 * kPer - 1, (int)q); return t[i] + (t[i + 1] - t[i]) * (q - i); }   // -4 <= u < 4
        static const Table& get() { static const Table x; return x; }
    };
    const Table& tb = Table::get();
    double x[8] = {}, fix[8] = {}, was[4] = {}, ph = 0, s1 = 0, s2 = 0, hold = 0; int n = 0;
    void reset() { for (double& v : x) v = 0; for (double& v : fix) v = 0; for (double& v : was) v = 0; ph = s1 = s2 = hold = 0; n = 0; }
    double tick(const Coef& c, double in) {
        n = (n + 1) & 7; x[n] = in;
        const double before = was[n & 3];   // what it held four samples ago
        ph += c.inc;
        if (ph >= 1) {
            ph -= 1; if (ph >= 1) ph = 0;
            const double d = std::min(ph * c.per, .999999), v = read(3 - 1 + d);   // the clock ticked d samples ago
            const double hp = (v - (c.g + c.k) * s1 - s2) * c.a1, bp = c.g * hp + s1, lp = c.g * bp + s2, u = c.g * hp + bp;
            s1 = dsp::flush(4 * Crunch::soft(.25 * u)); s2 = dsp::flush(c.g * bp + lp);
            const double step = lp - hold; hold = lp;
            for (int j = 0; j < 8; j++) fix[(n + j) & 7] += step * (tb.at(d + j - 4) - (j >= 4 ? 1 : 0));
        }
        was[n & 3] = hold;
        const double y = before + fix[n]; fix[n] = 0;
        return y * c.out;
    }
private:
    // the sound `back` samples ago (2 .. 3), six points round it
    double read(double back) const {
        const double f = back - 2; double p[6]; for (int i = 0; i < 6; i++) p[i] = x[(n - i) & 7];
        const double a = f + 2, b = f + 1, d = f - 1, e = f - 2, g = f - 3;   // distances from the points 0 .. 5, the place is 2 + f
        return p[0] * (b * f * d * e * g) / -120 + p[1] * (a * f * d * e * g) / 24 + p[2] * (a * b * d * e * g) / -12 + p[3] * (a * b * f * e * g) / 12
             + p[4] * (a * b * f * d * g) / -24 + p[5] * (a * b * f * d * e) / 120;
    }
};

// ------------------------------------------------------------------------------------------------ Tone
struct Tone {
    double g = 0, a1 = 1, w = 0, at = 0, s1[2] = {}, s2[2] = {};
    void reset() { at = w = 0; for (int i = 0; i < 2; i++) s1[i] = s2[i] = 0; }
    static double hz(double t) { return t < 0 ? 18000 * std::pow(120.0 / 18000, -t) : 16 * std::pow(4000.0 / 16, t); }
    void set(double t, double sr) {   // smoothed by the caller; cheap when it has not moved
        if (t == at) return;
        if ((t < 0) != (at < 0) || at == 0) for (int i = 0; i < 2; i++) s1[i] = s2[i] = 0;   // it begins from the plain sound on either side
        at = t; w = std::min(1.0, std::fabs(t) * 12);   // the first twelfth fades it in
        g = std::tan(dsp::kPi * std::min(hz(t), sr * .45) / sr); a1 = 1 / (1 + g * (g + 1.4142135623730951));
    }
    bool off() const { return at == 0; }
    double tick(int ch, double x) {
        if (at == 0) return x;
        const double hp = (x - (g + 1.4142135623730951) * s1[ch] - s2[ch]) * a1, bp = g * hp + s1[ch], lp = g * bp + s2[ch];
        s1[ch] = dsp::flush(g * hp + bp); s2[ch] = dsp::flush(g * bp + lp);
        return x + w * ((at < 0 ? lp : hp) - x);
    }
};

// ------------------------------------------------------------------------------------------------ Ring
struct Ring {
    static constexpr int kTones = plate::kTones, kStep = 32;
    ringb::Group g[kTones / 4];
    double at[kTones] = {}, amp[kTones] = {}, take[kTones] = {}, held[kTones] = {}, top[kTones] = {}, lev[kTones] = {}, from[kTones] = {}; bool first = true; double bus = 1;
    void reset() { for (auto& q : g) q = ringb::Group{}; for (int i = 0; i < kTones; i++) top[i] = lev[i] = 0; first = true; bus = 1; }

    double loud(int i) const { return lev[i] * amp[i] * amp[i] * held[i] * held[i] * bus * bus; }   // the square of what tone i adds

    // every kStep samples: hz the lowest tone, ring 0 .. 1, skin 0 (plate) .. 1; bits: the allowed notes, free: any pitch at all
    void tune(double hz, double ring, double skin, uint16_t bits, bool free, double sr, bool changed) {
        const double* P = plate::ratios(false); const double* S = plate::ratios(true);
        const double secs = .04 * std::pow(200.0, dsp::clampd(ring, 0, 1)), fall = .3 + .75 * skin, glide = 1 - std::exp(-kStep / (.012 * sr));
        const double base = 69 + 12 * std::log2(dsp::clampd(hz, 20, 16000) / 440), rate = std::sqrt(48000 / sr), steps = sr / kStep;
        const double rise = 1 - std::exp(-1 / (.006 * steps));
        int last = -999, again = 0; double all = 0;
        for (int i = 0; i < kTones; i++) {
            double to = base + 12 * ((1 - skin) * std::log2(P[i]) + skin * std::log2(S[i]));
            if (!free) {   // two that land on one note stand a few cents apart and beat, as a real plate's twins do
                const int q = SongNotes::snap((int)std::floor(to + .5), bits); again = q == last ? again + 1 : 0; last = q;
                to = q + (again ? (again & 1 ? .035 : -.035) * ((again + 1) / 2) : 0);
            }
            const double d = to - at[i], was = at[i];
            at[i] = first || std::fabs(d) < 1e-5 ? to : was + d * glide;
            const int G = i >> 2, k = i & 3;
            if (first || changed || at[i] != was) {
                const double f = 440 * std::exp2((at[i] - 69) / 12), over = f / (440 * std::exp2((base - 69) / 12));
                // a tone on its way to another note loses 6 dB an octave: a dial turned from end to end drags no whistle along
                const double t = 1 / (std::pow(std::max(1.0, over), fall) / secs + f * f * (1 + 2 * skin) * 4e-8 + (first ? 0 : std::fabs(at[i] - was) * steps / 120));
                g[G].set(k, f, t, sr);
                const double r2 = g[G].c1[k] * g[G].c1[k] + g[G].s1[k] * g[G].s1[k];
                take[i] = std::sqrt(std::max(0.0, 1 - r2)) * rate * std::sqrt(dsp::clampd(f / 220, .5, 16));   // noise in, as much out, whatever the ring; music thins out upwards
                const double place = .35 + .65 * std::fabs(std::sin(1.9 + i * 2.399963));                       // where it is struck: no two tones as loud
                amp[i] = place * std::pow(std::max(1.0, over), -.35 - .55 * skin) * dsp::clampd((16000 - f) / 3000, 0, 1) * (i & 1 ? -1 : 1);
            }
            // a tone that is hit right on its pitch is held, by its own level and so without bending the wave
            // (smoothed twice: |z| ripples at twice the pitch of what comes in, and looked at once a step the ripple would be a tone of its own)
            top[i] = dsp::flush(top[i] + (g[G].power(k) - top[i]) * rise); lev[i] = dsp::flush(lev[i] + (top[i] - lev[i]) * rise);
            const double p = lev[i] * amp[i] * amp[i] * 4, h = 1 / std::sqrt(std::sqrt(1 + p * p));
            const double way = first ? 1 : std::exp(-.5 * std::fabs(at[i] - from[i])); from[i] = at[i];   // and it is quieter while it is on its way far off
            held[i] = h * way; all += p * h * h;
            g[G].take(k, take[i], 0);
        }
        const double to = .9 / std::sqrt(std::sqrt(1 + all * all * .25)); bus = first ? to : bus + (to - bus) * .2;
        for (int i = 0; i < kTones; i++) g[i >> 2].give(i & 3, amp[i] * held[i] * bus, 0);
        if (first) for (auto& q : g) q.jump();
        first = false;
    }
    // adds n samples (left: how many until the settings of the last tune() have arrived)
    void run(const double* in, double* out, double* scrap, int n, int left) { for (auto& q : g) q.run(in, in, out, scrap, n, left); }
};

}  // namespace vfilt
}  // namespace al
