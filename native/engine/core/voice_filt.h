// SPDX-License-Identifier: GPL-3.0-or-later
// The filters a single note can have (25 Dec 2026, Ilja's picks F1 to F3 and K3). One of them per voice and per half of the two-part
// synth; mono, in place, in pieces of up to 64 samples whose settings go in a straight line. Three dials each: cutoff (Hz),
// resonance and a third one that every filter names itself.
//
//   Clean     24 dB an octave, the third dial goes from low over band to high without a jump
//   Soft      the same with 12 dB
//   Crunch    a filter whose inside bends when it gets loud
//   Switched  works on held samples whose clock follows the cutoff, like the first digital ones: it mirrors what is above
//   In key    a set of strings that ring only on notes of the song's key
//   Phaser, Comb, Vowel, Crush: effects inside the note
//
// The stairs of Switched and Crush are drawn with band-limited edges (edge_tables.h), so the mirror tones they are loved for
// stand still with the clock and nothing else folds back.
#pragma once
#include <vector>
#include "edge_tables.h"
#include "song_notes.h"

namespace al {

struct VoiceFilt {
    enum Type { None, Clean, Soft, Crunch, Switched, InKey, Phaser, Comb, Vowel, Crush, kTypes };
    struct Item { const char *id, *name, *tip, *third; };
    static const Item* items() {
        static const Item I[kTypes] = {
            {"none", "Off", "No filter", ""},
            {"clean", "Clean", "Steep and clean", "From low over band to high"},
            {"soft", "Soft", "Gentle, half as steep", "From low over band to high"},
            {"crunch", "Crunch", "Its inside bends when it gets loud", "How much it bends"},
            {"switched", "Switched", "Mirrors what is above its clock, like the first digital filters", "A slower clock: more mirror"},
            {"inkey", "In key", "Strings that ring only on notes of the song's key", "From a wide chord to notes side by side"},
            {"phaser", "Phaser", "Notches that move with Cutoff", "How far apart the notches are"},
            {"comb", "Comb", "A short echo that sings at the cutoff's pitch", "How long the high tones stay"},
            {"vowel", "Vowel", "Sings A, E, I, O, U", "Which vowel"},
            {"crush", "Crush", "Fewer samples and fewer steps", "Fewer steps"}};
        return I;
    }
    static int byKey(const char* k) { for (int i = 0; i < kTypes; i++) if (!std::strcmp(k, items()[i].id)) return i; return None; }

    struct Set { int type = None; float hz = 2000, res = .2f, third = 0; double note = 60; uint16_t mask = 0xFFF; };

    void prepare(double rate) { sr_ = rate; comb_.assign((size_t)(rate / 24) + 8, 0.f); start(); }
    void start() {                                            // a new note
        type_ = -1; clear(); fade_ = was_ = 1;
    }

    void process(float* x, int n, const Set& s) {
        if (s.type != type_) { const bool first = type_ < 0; if (!first && fade_ > 0) { was_ = fade_; fade_ = std::max(0.f, fade_ - (float)(n / (.004 * sr_))); if (fade_ > 0) { Set q = s; q.type = type_; q.hz = hz_; run(x, n, q); ramp(x, n); return; } }
            type_ = s.type; clear(); hz_ = s.hz; was_ = fade_ = first ? 1.f : 0.f; }
        if (fade_ < 1) { was_ = fade_; fade_ = std::min(1.f, fade_ + (float)(n / (.004 * sr_))); run(x, n, s); ramp(x, n); was_ = 1; }
        else run(x, n, s);
    }
    bool ringing() const { return type_ == InKey || type_ == Comb; }   // goes on after the note's own level has gone

private:
    static constexpr int NS = 12, HALF = edge::HALF, TAPS = edge::TAPS;
    double sr_ = 96000; int type_ = -1; float hz_ = 2000, fade_ = 1, was_ = 1;
    float z_[8] = {}, g_ = 0, k_ = 0, w_[4] = {}, fb_ = 0;
    float re_[NS] = {}, im_[NS] = {}, gn_[NS] = {}; double at_[NS] = {}; int keyAt_ = -1; uint16_t keyMask_ = 0; float keyThird_ = -1;
    std::vector<float> comb_; int head_ = 0; float len_ = 0, damp_ = 0;
    float st_[64 + TAPS] = {}; double ph_ = 0; float held_ = 0, prev_ = 0;

    void clear() {
        for (float& v : z_) v = 0; for (float& v : re_) v = 0; for (float& v : im_) v = 0; for (float& v : gn_) v = 0; for (float& v : w_) v = 0;
        std::memset(st_, 0, sizeof st_); g_ = k_ = 0; fb_ = 0; head_ = 0; len_ = 0; damp_ = 0; ph_ = 0; held_ = prev_ = 0; keyAt_ = -1;
        if (type_ == Comb) std::fill(comb_.begin(), comb_.end(), 0.f);
    }
    void ramp(float* x, int n) { for (int k = 0; k < n; k++) x[k] *= was_ + (fade_ - was_) * (float)(k + 1) / (float)n; }
    static float bend(float x) { return x / std::sqrt(1.f + x * x); }
    float tanOf(double hz) const { return edge::qtan((float)(3.14159265 * std::min(.44, std::max(8.0, hz) / sr_))); }

    // one state-variable step; low, band and high come out
    struct Out { float l, b, h; };
    static Out svf(float* z, float x, float g, float k) {
        const float a1 = 1.f / (1.f + g * (g + k)), v3 = x - z[1], v1 = a1 * (z[0] + g * v3), v2 = z[1] + g * v1;
        z[0] = 2.f * v1 - z[0]; z[1] = 2.f * v2 - z[1]; return {v2, v1, x - k * v1 - v2};
    }
    // two in a row on settings that stand still: no division, the sums side by side
    static void still2(float* x, int n, float* z, float g, float k, float k2, const float* w) {
        const float p = 1.f / (1.f + g * (g + k)), p2 = g * p, p3 = g * p2, q = 1.f / (1.f + g * (g + k2)), q2 = g * q, q3 = g * q2, wl = w[0], wb = w[1], wh = w[2], wb2 = wb * 1.2f; float s0 = z[0], s1 = z[1], t0 = z[2], t1 = z[3];
        for (int i = 0; i < n; i++) {
            const float u = x[i] - s1, a = p * s0 + p2 * u, b = s1 + (p2 * s0 + p3 * u); s0 = 2.f * a - s0; s1 = 2.f * b - s1; const float y = b * wl + a * wb + (x[i] - k * a - b) * wh;
            const float v = y - t1, c = q * t0 + q2 * v, d = t1 + (q2 * t0 + q3 * v); t0 = 2.f * c - t0; t1 = 2.f * d - t1; x[i] = d * wl + c * wb2 + (y - k2 * c - d) * wh;
        }
        z[0] = s0; z[1] = s1; z[2] = t0; z[3] = t1;
    }
    // how much of low, band and high for the dial: the loudness stays the same on the way
    static void mix(float m, float k, float w[3]) {
        m = m < 0 ? 0 : m > 1 ? 1 : m; const float a = m < .5f ? m * 2 : 2 - m * 2, s = edge::qsin(a * .25f), c = edge::qsin(.25f + a * .25f);
        w[0] = m < .5f ? c : 0; w[1] = s * std::sqrt(std::max(k, .06f)) * 1.3f; w[2] = m < .5f ? 0 : c;
    }

    void run(float* x, int n, const Set& s) {
        const float in = 1.f / (float)n, r = s.res < 0 ? 0 : s.res > 1 ? 1 : s.res, m = s.third < 0 ? 0 : s.third > 1 ? 1 : s.third;
        switch (s.type) {
        case Clean: case Soft: case Crunch: {
            const float g1 = tanOf(s.hz), k1 = s.type == Crunch ? 1.6f - 1.52f * r : 1.42f * std::exp2(-r * 5.2f); float w1[3]; mix(s.type == Crunch ? 0 : m, k1, w1); w1[0] *= 1 / (1 + .5f * r); w1[2] *= 1 / (1 + .5f * r);
            const float d1 = 1 + 11 * m * m;
            if (g_ == 0) { g_ = g1; k_ = k1; for (int i = 0; i < 3; i++) w_[i] = w1[i]; w_[3] = d1; }
            const float dg = (g1 - g_) * in, dk = (k1 - k_) * in, d0 = (w1[0] - w_[0]) * in, d2 = (w1[1] - w_[1]) * in, d3 = (w1[2] - w_[2]) * in, dd = (d1 - w_[3]) * in;
            float g = g_, k = k_, a = w_[0], b = w_[1], c = w_[2], d = w_[3];
            if (s.type == Soft) for (int i = 0; i < n; i++) { g += dg; k += dk; a += d0; b += d2; c += d3; const Out o = svf(z_, x[i], g, k); x[i] = o.l * a + o.b * b + o.h * c; }
            else if (s.type == Clean && dg == 0 && dk == 0 && d0 == 0 && d2 == 0 && d3 == 0) still2(x, n, z_, g, k, 1.1f, w1);
            else if (s.type == Clean) for (int i = 0; i < n; i++) {
                g += dg; k += dk; a += d0; b += d2; c += d3; const Out o = svf(z_, x[i], g, k); const float y = o.l * a + o.b * b + o.h * c;
                const Out q = svf(z_ + 2, y, g, 1.1f); x[i] = q.l * a + q.b * b * 1.2f + q.h * c;
            }
            else for (int i = 0; i < n; i++) {                 // Crunch: the band inside is bent on both sides unevenly, twice a sample
                g += dg; k += dk; a += d0; d += dd; const float in0 = (x[i] + .5f * (fb_ - x[i])) , gi = 1 / std::sqrt(d); float y = 0;
                for (int j = 0; j < 2; j++) { const Out o = svf(z_, j ? x[i] : in0, g * .5f, k); z_[0] = bend((z_[0] + .06f) * d) / d - bend(.06f * d) / d; y += o.l; }
                fb_ = x[i]; x[i] = bend(y * .5f * d) * gi * 1.1f;
            }
            g_ = g1; k_ = k1; for (int i = 0; i < 3; i++) w_[i] = w1[i]; w_[3] = d1; break; }
        case Switched: case Crush: {
            const bool sw = s.type == Switched; const double ck = sw ? s.hz * 24 * std::pow(.13, m) : s.hz * 2, d = std::min(.98, ck / sr_);
            const float ratio = sw ? (float)std::min(.45, s.hz / (d * sr_)) : 0, g = edge::qtan(3.14159265f * ratio), k = 1.42f * std::exp2(-r * 4.8f), lev = std::exp2(12 - 10.5f * std::sqrt(m)), lv = 1 / (1 + .5f * r);
            float* o = st_ + HALF;
            for (int i = 0; i < n; i++) {
                ph_ += d; float v = held_;
                if (ph_ >= 1) {
                    ph_ -= 1; const double past = ph_ / d; const float q = x[i] + (prev_ - x[i]) * (float)past;       // the sample at the clock's own moment
                    v = sw ? svf(z_, q, g, k).l * lv : q + (std::floor(q * lev + .5f) / lev - q);
                    if (!sw && r > 0) { z_[0] += (q - z_[0]) * .5f; v += r * .5f * (v - z_[0]); }
                    edge::EdgeTables::add(edge::EdgeTables::get().step, 1 - past, v - held_, st_ + i); held_ = v;
                }
                prev_ = x[i]; o[i] += v;
            }
            std::memcpy(x, st_, sizeof(float) * (size_t)n); std::memmove(st_, st_ + n, sizeof(float) * TAPS); std::memset(st_ + TAPS, 0, sizeof(float) * 64); break; }
        case InKey: {
            const int root = (int)std::lround(12 * std::log2(std::max(20.f, s.hz) / 440.f) + 69) - 14; const bool move = root != keyAt_ || s.mask != keyMask_ || std::fabs(m - keyThird_) > .02f;
            if (move) { for (int i = 0; i < NS; i++) at_[i] = SongNotes::walk(root, (int)std::lround(i * (3 - 2 * m)), s.mask == 0xFFF ? minor(s.note) : s.mask); keyAt_ = root; keyMask_ = s.mask; keyThird_ = m; }
            const double t60 = .06 * std::pow(130.0, r); const float dry = .5f * (1 - r) * (1 - r);
            float c[NS], e[NS], t[NS], wet[64] = {}; const float dec = (float)std::exp(-6.9 / (t60 * sr_));
            for (int i = 0; i < NS; i++) { const double f = SongNotes::hz(at_[i]) / sr_; c[i] = dec * edge::qsin((float)std::min(.45, f) + .25f); e[i] = dec * edge::qsin((float)std::min(.45, f)); t[i] = f > .42 ? 0 : (float)(std::pow(1 - dec, .72) * 5 / (1 + .06 * i)); }
            for (int i = 0; i < NS; i++) {
                float a = re_[i], b = im_[i], h = gn_[i]; const float dh = (t[i] - h) * in;
                for (int j = 0; j < n; j++) { h += dh; const float q = a * c[i] - b * e[i] + x[j] * h; b = a * e[i] + b * c[i]; a = q; wet[j] += b; }
                re_[i] = std::fabs(a) < 1e-18f ? 0 : a; im_[i] = std::fabs(b) < 1e-18f ? 0 : b; gn_[i] = t[i];
            }
            // many strings that agree with the note would get very loud: their own slow level holds them back
            float pw = 0; for (int j = 0; j < n; j++) pw += wet[j] * wet[j]; fb_ += (pw * in - fb_) * (float)(1 - std::exp(-n / (.02 * sr_))); const float g1 = .42f / std::sqrt(1 + 3 * fb_); if (g_ == 0) g_ = g1; const float dg = (g1 - g_) * in;
            for (int j = 0; j < n; j++) { g_ += dg; x[j] = x[j] * dry + wet[j] * g_; } g_ = g1; break; }
        case Phaser: {
            const float fb = .92f * r; float a0[6], da[6];
            for (int i = 0; i < 6; i++) { const float t = tanOf(s.hz * std::exp2((i - 2.5f) * (.15f + 1.1f * m))), v = (t - 1) / (t + 1); if (g_ == 0) re_[i] = v; a0[i] = re_[i]; da[i] = (v - a0[i]) * in; re_[i] = v; }
            g_ = 1;
            for (int j = 0; j < n; j++) { float y = x[j] + fb * bend(fb_); for (int i = 0; i < 6; i++) { a0[i] += da[i]; const float q = a0[i] * y + z_[i]; z_[i] = y - a0[i] * q; y = q; } fb_ = y; x[j] = .62f * (x[j] + y) / (1 + .45f * r); }
            break; }
        case Comb: {
            const int N = (int)comb_.size(); const float l1 = (float)std::min((double)N - 6, std::max(4.0, sr_ / std::max(25.f, s.hz) - 1)); if (len_ == 0) len_ = l1; const float dl = (l1 - len_) * in;
            const double t60 = .04 * std::pow(150.0, r); const float fb = (float)std::exp(-6.9 * l1 / (t60 * sr_)), c = (float)(1 - std::exp(-6.2831853 * 900 * std::pow(22.0, m) / sr_)), lv = .85f / (1 + 1.1f * fb);
            for (int j = 0; j < n; j++) {
                len_ += dl; float q = (float)head_ - len_; while (q < 0) q += (float)N; int i = (int)q; const float u = q - (float)i; if (i >= N) i -= N;
                const auto P = [&](int o) { int h = i + o; if (h < 0) h += N; if (h >= N) h -= N; return comb_[(size_t)h]; };
                const float a = P(-1), b = P(0), cc = P(1), d = P(2), y = b + .5f * u * (cc - a + u * (2 * a - 5 * b + 4 * cc - d + u * (3 * (b - cc) + d - a)));
                damp_ += (y - damp_) * c; float v = x[j] + fb * damp_; if (std::fabs(v) > 1) v = v > 0 ? 2 - 1 / v : -2 - 1 / v; comb_[(size_t)head_] = std::fabs(v) < 1e-18f ? 0 : v; if (++head_ >= N) head_ = 0; x[j] = v * lv;
            } break; }
        case Vowel: {
            static const float F[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}}, G[5][3] = {{1, .5f, .15f}, {1, .35f, .2f}, {1, .18f, .16f}, {1, .4f, .06f}, {1, .2f, .05f}};
            const float q = m * 3.9999f; const int i = (int)q; const float u = q - (float)i, sh = std::sqrt(s.hz / 1000.f), k = .5f * std::exp2(-r * 3.2f); float g[3], a[3];
            for (int f = 0; f < 3; f++) { g[f] = tanOf(sh * F[i][f] * std::pow(F[i + 1][f] / F[i][f], u)); a[f] = (G[i][f] + (G[i + 1][f] - G[i][f]) * u) * std::sqrt(k) * 2.f * (f == 1 ? -1.f : 1.f); if (g_ == 0) { re_[f] = g[f]; im_[f] = a[f]; } }
            g_ = 1; for (int f = 0; f < 3; f++) { const float d = (g[f] - re_[f]) * in, e = (a[f] - im_[f]) * in; g[f] = re_[f]; re_[f] += d * (float)n; const float a0 = im_[f]; im_[f] += e * (float)n; gn_[f] = d; gn_[f + 3] = a0; gn_[f + 6] = e; }
            for (int j = 0; j < n; j++) { float y = .06f * x[j]; for (int f = 0; f < 3; f++) { g[f] += gn_[f]; gn_[f + 3] += gn_[f + 6]; y += svf(z_ + 2 * f, x[j], g[f], k).b * gn_[f + 3]; } x[j] = y; }
            break; }
        default: break;
        }
        for (float& v : z_) if (std::fabs(v) < 1e-18f) v = 0;
        hz_ = s.hz;
    }
    static uint16_t minor(double note) { const int r = (((int)std::lround(note)) % 12 + 12) % 12, m = 0x5AD; return (uint16_t)(((m << r) | (m >> (12 - r))) & 0xFFF); }
};

}  // namespace al
