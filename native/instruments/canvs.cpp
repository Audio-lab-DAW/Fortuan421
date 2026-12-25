// SPDX-License-Identifier: GPL-3.0-or-later
// Canvas ('canvs', 25 Dec 2026, Ilja's pick I4): a picture that is a sound. Left to right is time, up and down is pitch, bright is loud. A line goes
// over the picture, and each of its 192 rows is a tone. You paint, wipe, or drop a photo or a sound in.
//
// The sound, and why it is made this way (the lab's numbers stand in the pull request):
//   - every row is a true tone with a phase of its own that never jumps, and its loudness is worked out for every sample. The usual way (a spectrum
//     for each moment, turned back into sound) smears an edge over 10 to 39 ms and hears it 24 dB down before it comes; here an edge is an edge, 1.5 ms;
//   - a tone is a point that turns on a circle, set anew from its exact phase every 32 samples (nothing drifts, -117 dB beside the tone). Its overtones
//     (Colour) come from the same turn (sin nx = sin x * U(cos x)), so eight of them cost little more than one, and the ones that would fold back are left out;
//   - a line that climbs from row to row is one tone that glides: the next row takes over its phase and both stand where the line is;
//   - in the song's notes the rows are keys: the picture bends to the chord, and a new chord comes in as loudness, so nothing jumps;
//   - a sound that was dropped in keeps its own phases where nothing is painted over it (native/engine/core/canvas_sound.h).
//
// Time: everything follows from the song's beat and the seed. A voice renders in pieces of 32 samples counted from its own first sample.
#include <cstring>
#include "../dsp/al_dsp.h"
#include "../engine/core/canvas_pic.h"
#include "../engine/core/canvas_sound.h"
#include "../engine/core/song_notes.h"
#include "space.h"
#include "inst_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {
namespace {

using canvas::W; using canvas::H;
constexpr int MT = 128, NR = canvas::H, NV = 10, SOUNDING = 8, NH = 8;   // the longest piece, rows, voices, how many sound, overtones
typedef float F4 __attribute__((vector_size(16)));
inline F4 all(float v) { return F4{v, v, v, v}; }

inline float qexp2(float x) {
    x = x < -60.f ? -60.f : x > 60.f ? 60.f : x;
    const int32_t i = (int32_t)(x + 1000.f) - 1000; const float f = x - (float)i;
    const float m = 1.f + f * (.69314718f + f * (.24022651f + f * (.05550357f + f * (.00961541f + f * (.00133989f + f * .000154f)))));
    const int32_t e = (i + 127) << 23; float s; std::memcpy(&s, &e, 4);
    return m * s;
}
inline float qsin(float turns) {   // sin(2 pi turns), turns >= 0
    float t = turns - (float)(int32_t)turns; t = t - .5f;
    const float s = t < 0 ? -1.f : 1.f, a = s * t, b = a > .25f ? .5f - a : a, x = 6.2831853f * b, x2 = x * x;
    return -s * x * (1.f - x2 * (.16666667f - x2 * (.0083333310f - x2 * (.00019840874f - x2 * 2.7525562e-6f))));
}
// the turn of one sample, 0..1/2: exact also where it is small (qsin is off by 2e-7 there, and 32 samples and eight overtones make -86 dB of that)
inline float smallSin(float t) { const float b = t > .25f ? .5f - t : t, x = 6.2831853f * b, x2 = x * x; return x * (1.f - x2 * (.16666667f - x2 * (.0083333310f - x2 * (.00019840874f - x2 * 2.7525562e-6f)))); }
struct Glide { double v = 0, t = 0; void go(double c) { v = t + (v - t) * c; if (std::fabs(v - t) < 1e-9) v = t; } };

enum K { PACE, SECS, POS, SOFT, LINE, RING, PLUCK, ATT, REL, LOW, RANGE, COLR, TILT, BRIGHT, ROUGH, DRIFT, VIB, FOCUS, CONTR, EVEN, WIDTH, SPACE, SND, SEED, TUNE, FINE, VSENS, GAIN, kN };

// the picture as the voices read it: loudness and place, a column after the other
struct Paper {
    std::vector<uint8_t> cells = std::vector<uint8_t>((size_t)W * H), next = cells; std::vector<float> a = std::vector<float>((size_t)W * H), s = a, open = std::vector<float>((size_t)W * H, 1.f);
    float lev[32];
    Paper() { for (int i = 0; i < 32; i++) lev[i] = canvas::loudness(i); take("@421"); }
    void take(const std::string& text) {   // nothing allocated: it may come while the song plays. Only the places that changed are worked out
        canvas::open(text, next.data());
        for (int r = 0; r < H; r++) { const uint8_t *n = &next[(size_t)r * W]; uint8_t* o = &cells[(size_t)r * W]; if (!std::memcmp(n, o, W)) continue;
            for (int x = 0; x < W; x++) if (n[x] != o[x]) { o[x] = n[x]; const size_t at = (size_t)x * H + (size_t)r; a[at] = lev[canvas::levelOf(n[x])]; s[at] = (float)canvas::sideOf(n[x]) / 3.f; open[at] = n[x] ? 0.f : 1.f; } }
    }
};

struct Now {
    double v[kN]; double sr = 48000, dt = 0, pmSt = 0, len = 4; int ct = 32, way = 0; bool once = false, song = false, free = true, fixed = false, held = false; uint16_t mask = 0xFFF; double beat = 0, bpf = 0, lenBeats = 4; bool rolling = false;
};

struct Voice {
    bool on = false, rel = false, kill = false; int key = 60; double vel = .8, t = 0, x = 0, L = 0, Ls = 0, killG = 1; unsigned long born = 0; int held = 1;
    uint32_t ph[NR]; float lev[NR], off[NR], hold[NR], was[NR], e[NR], gl[NR], gr[NR], n1[NR], n2[NR], q[NR][NH]; bool runs[NR]; double norm = 0; uint32_t rnd = 1; bool first = true; int seed = 1; uint16_t keys = 0, was_ = 0xFFF; double since = 9; int ways = -1; double turn = 1;   // keys: the notes held (Keys = the rows land on them); since: seconds since other notes were allowed
    canvas::Reader snd;
    int pos = MT, end = MT; float oL[MT], oR[MT], oS[MT];

    void start(int k, double velocity, unsigned long b, int s) {
        on = true; rel = kill = false; key = k; vel = velocity; t = x = 0; L = Ls = 0; killG = 1; born = b; held = 1; seed = s; norm = 0; first = true; was_ = 0; since = 9; ways = -1; turn = 1; pos = end = 0; rnd = 0x9e3779b9u + (uint32_t)(s * 7919);
        for (int r = 0; r < NR; r++) { ph[r] = (uint32_t)(canvas::chance((uint32_t)(r * 131 + s * 7907)) * 4294967295.0); lev[r] = off[r] = hold[r] = was[r] = e[r] = gl[r] = gr[r] = n1[r] = n2[r] = 0; runs[r] = false; }
        snd.start();
    }
    static double wrap(double v) { return v - std::floor(v); }

    void tick(const Now& N, const Paper& P, const canvas::Sound* S) {
        const int CT = N.ct; pos = 0; end = CT; const double dt = N.dt; t += dt;
        // ---- how loud the whole is
        const double att = N.v[ATT];
        if (rel) L *= std::exp(-6.9 * dt / std::max(.004, N.v[REL])); else L = att < .0015 ? 1 : std::min(1.0, L + dt / att);
        if (kill) killG = std::max(0.0, killG - dt / .006);
        const double soft = L * L * (3 - 2 * L); Ls = rel ? L : soft;
        bool last = (rel && L < 2e-5) || killG <= 0;
        // rows become keys (or free again, or stand where they are): another set of tones, so the old one goes out in 6 ms and the new one comes in
        const int asks = (N.free ? 1 : 0) | (N.fixed ? 2 : 0); if (ways < 0) ways = asks;
        if (ways != asks) { turn -= dt / .006; if (turn <= 0) { turn = 0; ways = asks; since = 9; for (int r = 0; r < NR; r++) { runs[r] = false; lev[r] = gl[r] = gr[r] = was[r] = e[r] = 0; } } } else if (turn < 1) turn = std::min(1.0, turn + dt / .006);
        const bool free = ways & 1, fixed = ways & 2;
        const double vs = N.v[VSENS] / 100, level = last ? 0 : (rel ? L * relFrom : Ls) * killG * turn * turn * (3 - 2 * turn) * (1 - vs * .85 * (1 - vel)); if (!rel) relFrom = soft;
        // ---- where the line stands
        const double len = std::max(.02, N.len / std::max(.05, N.v[PACE])), step = dt / len; double x0, x1; bool over = false;
        if (N.way == 3) { x0 = x1 = 0; }
        else if (N.song && N.rolling) { const double b = N.beat * N.v[PACE] / N.lenBeats; x1 = b; x0 = b - N.bpf * CT * N.v[PACE] / N.lenBeats; }
        else { x0 = x; x += step; x1 = x; if (N.once && x0 >= (N.way == 2 ? 2 : 1)) over = true; if (!N.once && x > 4096) x -= 4096; }
        auto place = [&](double q) { if (N.way == 2) { q = std::fmod(q, 2); if (q < 0) q += 2; if (q > 1) q = 2 - q; } else if (N.way == 1) q = 1 - q; return q; };
        const bool loops = !N.once || N.way == 3; const double shift = N.v[POS] / 100, a0 = place(x0), a1 = place(x1); double c = (.5 * (a0 + a1) + shift), wide = std::fabs(a1 - a0); if (wide > .5) wide = step;
        if (loops) c = wrap(c);
        at = c;
        // ---- the picture there: the mean over the way the line goes in this piece, or over more with Soft
        const double sf = N.v[SOFT] / 100, half = std::max(.5 * wide * W, .04 + 9 * sf * sf), from = c * W - half, to = c * W + half; float raw[NR + 2] = {}, side[NR] = {}, mask[NR] = {}; float* a = raw + 1; const float inv = (float)(1 / (to - from));
        if (!over) for (int k = (int)std::floor(from); k < to; k++) {
            const float w = (float)(std::min(to, k + 1.0) - std::max(from, (double)k)) * inv; int col = k; if (loops) col = ((k % W) + W) % W; else if (k < 0 || k >= W) continue;
            const float *A = &P.a[(size_t)col * H], *Z = &P.s[(size_t)col * H], *O = &P.open[(size_t)col * H];
            for (int r = 0; r < NR; r++) { const float v = w * A[r]; a[r] += v; side[r] += v * Z[r]; mask[r] += w * O[r]; }
        }
        for (int r = 0; r < NR; r++) side[r] /= a[r] + 1e-9f;
        // ---- Contrast takes the faint places away, Focus leaves only the crests
        { const float k = (float)(4 * std::pow(N.v[CONTR] / 100, 2)); if (k > 0) for (int r = 0; r < NR; r++) { const float q = a[r] * a[r]; a[r] *= q * (1 + k) / (q + k); }
          const float fo = (float)N.v[FOCUS] / 100; if (fo > 0) { float s2[NR]; for (int r = 0; r < NR; r++) { const float nb = std::max(raw[r], raw[r + 2]), m = a[r] + 1e-9f, d = (m - nb) / m; s2[r] = d > .15f ? 1.f : d < -.05f ? 0.f : (d + .05f) * 5.f; } for (int r = 0; r < NR; r++) a[r] *= 1 - fo * (1 - s2[r]); } }
        // ---- which tones that is. Free: a row is a tone. In notes: the tones are keys, and each row goes to the nearest one that is allowed
        const uint16_t mask_ = N.held ? keys : N.mask; if (mask_ != was_) { since = was_ ? 0 : 9; was_ = mask_; } else since += dt;
        const double lo = N.v[LOW], rs = N.v[RANGE] / H, tr = (fixed ? 0 : key - 60) + N.v[TUNE] + N.v[FINE] / 100 + N.pmSt; float g[NR] = {}, sd[NR] = {}, cent[NR] = {};
        if (free) {
            const float ln = (float)N.v[LINE] / 100;
            for (int r = 0; r < NR; r++) { g[r] = a[r]; sd[r] = side[r]; const float s3 = raw[r] + raw[r + 1] + raw[r + 2]; cent[r] = s3 > 1e-6f ? ln * (raw[r + 2] - raw[r]) / s3 : 0.f; }
        } else for (int r = 0; r < NR; r++) if (a[r] > 1e-5f) {
            const int k = SongNotes::snap((int)std::lround(lo + r * rs + (fixed ? 0 : key - 60)), mask_); if (k >= 0 && k < 128 && a[r] > g[k]) { g[k] = a[r]; sd[k] = side[r]; }
        }
        // ---- the loudness each tone goes to
        const float ring = (float)N.v[RING], pl = (float)N.v[PLUCK] / 100, up = (float)(1 - std::exp(-dt / .0007)), dn = ring < .002f ? up : 0, tilt = (float)(N.v[TILT] / 6.0206 / 12), rough = (float)N.v[ROUGH] / 100, drift = (float)N.v[DRIFT] / 100;
        const float vib = (float)(N.v[VIB] / 100 * .35 * dsp::clamp((t - .2) / .6, 0, 1)) * qsin((float)std::fmod(t * 5.3, 1.0) + 1.f), width = (float)N.v[WIDTH] / 100, bright = (float)std::log2(std::max(30.0, N.v[BRIGHT]) / 440) * 12 + 69, ft = (float)std::fmod(t, 4096.0);
        double sum = 0; float amp[NR], mm[NR]; int act[NR], m = 0;
        const float in = (float)(1 - std::exp(-dt / .008)), out = (float)(1 - std::exp(-dt * 6.9 / std::max(.06, N.held ? N.v[REL] : .15)));
        const float nk = (float)(1 - std::exp(-dt * 6.2831853 * 14));
        for (int r = 0; r < NR; r++) {
            if (g[r] < 1e-5f && lev[r] < 1e-5f && gl[r] == 0 && gr[r] == 0) { lev[r] = 0; runs[r] = false; was[r] = 0; e[r] = 0; continue; }
            const float nom = free ? (float)(lo + r * rs) : (float)r;
            // a stroke begins: Pluck strikes the tone, which then rings out
            if (g[r] > was[r]) e[r] = runs[r] ? 1 - (1 - e[r]) * (was[r] + .01f) / (g[r] + .01f) : 1;   // the same strike however many pieces the edge falls into
            was[r] = g[r] > was[r] ? g[r] : was[r] + (g[r] - was[r]) * up;
            const float m0 = nom + (free ? (float)tr : (float)(N.v[TUNE] + N.v[FINE] / 100 + N.pmSt)), hi = (m0 - 60.f) / 24.f, tau = std::max(.012f, (ring < .002f ? .35f : ring) * qexp2(-hi * .6f)) / 6.9f;
            e[r] *= std::exp(-(float)dt / tau);
            const bool gone = !free && !SongNotes::in(mask_, r);   // its key was let go, or the chord went on: it leaves as a key does, and a new one comes in as softly
            const float want = g[r] * (1 - pl + pl * e[r]), fall = gone ? out : dn > 0 ? since < .06 ? in : up : (float)(1 - std::exp(-dt / tau));
            if (!runs[r]) {   // a tone begins. Beside one that sounds it is the same line, a row further: it goes on from there
                runs[r] = true; n1[r] = n2[r] = 0; off[r] = cent[r];
                if (free && cent[r] != 0) { const int k = raw[r] > raw[r + 2] ? r - 1 : r + 1; if (k >= 0 && k < NR && runs[k] && lev[k] > 1e-4f) ph[r] = ph[k]; }
                for (int h = 0; h < NH; h++) q[r][h] = -1e9f;
            }
            off[r] += (cent[r] - off[r]) * (float)(1 - std::exp(-dt / .006));
            lev[r] += (want - lev[r]) * (want > lev[r] ? since < .06 ? in : up : fall);
            const uint32_t z = (uint32_t)(r * 2654435761u); const float h1 = (float)(z >> 16) * 1.52587890625e-5f, h2 = (float)(z & 65535) * 1.52587890625e-5f;
            if (rough > 0) { rnd = rnd * 1664525u + 1013904223u; const float u1 = (float)(int32_t)rnd * 4.6566e-10f; rnd = rnd * 1664525u + 1013904223u; const float u2 = (float)(int32_t)rnd * 4.6566e-10f; n1[r] += (u1 - n1[r]) * nk; n2[r] += (u2 - n2[r]) * nk; }
            mm[r] = m0 + off[r] * (float)rs + drift * .14f * qsin(ft * (.09f + .2f * h1) + h2) + vib + rough * 9.f * n1[r];
            const float low = mm[r] < 18.f ? 0.f : mm[r] < 26.f ? (mm[r] - 18.f) * .125f : 1.f;   // under 23 to 37 Hz nothing is left to hear
            amp[r] = lev[r] * low * qexp2(tilt * (mm[r] - 60.f)) * (1 + rough * std::max(-1.f, 11.f * n2[r])); sum += (double)amp[r] * amp[r];
            act[m++] = r;
        }
        // ---- a full page is not a hundred times as loud as one line
        const double wantN = std::pow(1 + sum / .25, -.5 * N.v[EVEN] / 100); norm = first ? wantN : norm + (wantN - norm) * (1 - std::exp(-dt / (wantN < norm ? .006 : .06))); first = false;
        const float all_ = (float)(level * norm * .5), inv2 = 1.f / (float)CT;
        // ---- the overtones: one mixture for all, weighed for each tone by what Bright lets through and what still fits under half the rate
        float mix[NH] = {1}; int nh = 1; { const float c1 = (float)N.v[COLR] / 100; if (c1 > 0) { float s2 = 1; for (int h = 1; h < NH; h++) { mix[h] = (float)std::pow(c1, .4 + .42 * h) / (h + 1); s2 += mix[h] * mix[h]; } const float k = 1 / std::sqrt(s2); for (float& v : mix) v *= k; nh = NH; } }
        static const float LG[NH] = {0, 12, 19.01955f, 24, 27.863137f, 31.01955f, 33.688259f, 36};
        for (int k = 0; k < CT; k++) oL[k] = oR[k] = 0;
        for (int b = 0; b < m; b += 4) {
            float cc[4] = {1, 1, 1, 1}, ss[4] = {}, wc[4] = {1, 1, 1, 1}, ws[4] = {}, l0[4] = {}, r0[4] = {}, l1[4] = {}, r1[4] = {}, q0[NH][4] = {}, q1[NH][4] = {};
            for (int j = 0; j < 4 && b + j < m; j++) {
                const int r = act[b + j]; const float inc = (float)(440.0 / N.sr) * qexp2((mm[r] - 69.f) / 12.f); const float inc2 = inc < .49f ? inc : .49f; const uint32_t di = (uint32_t)((double)inc2 * 4294967296.0);
                const float p0 = (float)ph[r] * 2.3283064e-10f, turn = (float)di * 2.3283064e-10f; cc[j] = qsin(p0 + .25f); ss[j] = qsin(p0); ws[j] = smallSin(turn); { const float h = smallSin(.5f * turn); wc[j] = 1 - 2 * h * h; } ph[r] += di * (uint32_t)CT;
                // the weights of the overtones, then the same as a polynomial in the cosine
                float w[NH]; for (int h = 0; h < nh; h++) { const float f = inc * (h + 1), d = (mm[r] + LG[h] - bright) / 12.f, fit = f > .47f ? 0.f : f > .41f ? (.47f - f) * 16.667f : 1.f, d2 = qexp2(2 * d); w[h] = mix[h] * fit / (1 + d2 * d2) ; }
                float p[NH] = {w[0]};
                if (nh > 1) { p[0] = w[0] - w[2] + w[4] - w[6]; p[1] = 2 * w[1] - 4 * w[3] + 6 * w[5] - 8 * w[7]; p[2] = 4 * w[2] - 12 * w[4] + 24 * w[6]; p[3] = 8 * w[3] - 32 * w[5] + 80 * w[7]; p[4] = 16 * w[4] - 80 * w[6]; p[5] = 32 * w[5] - 192 * w[7]; p[6] = 64 * w[6]; p[7] = 128 * w[7]; }
                for (int h = 0; h < NH; h++) { q0[h][j] = q[r][h] < -1e8f ? p[h] : q[r][h]; q1[h][j] = p[h]; q[r][h] = p[h]; }
                const uint32_t z = (uint32_t)((r + seed * 57) * 2246822519u); float pan = (float)(z >> 16) * 3.0517578125e-5f - 1.f; const float deep = (mm[r] - 40.f) / 24.f, nar = deep < 0 ? 0.f : deep > 1 ? 1.f : deep; const float mid = (mm[r] - 40.f) / 12.f; pan = pan * width * .8f * nar + sd[r] * (mid < 0 ? 0.f : mid > 1 ? 1.f : mid); pan = pan < -1 ? -1 : pan > 1 ? 1 : pan;
                const float A = amp[r] * all_, L1 = A * qsin(.25f + (pan + 1) * .125f) * 1.4142f, R1 = A * qsin((pan + 1) * .125f) * 1.4142f; l0[j] = gl[r]; r0[j] = gr[r]; l1[j] = L1; r1[j] = R1; gl[r] = L1 < 1e-7f ? 0 : L1; gr[r] = R1 < 1e-7f ? 0 : R1;
            }
            run(cc, ss, wc, ws, l0, r0, l1, r1, q0, q1, nh, CT, inv2);
        }
        // ---- the sound that was dropped in, where nothing covers it
        if (S && S->ready() && N.v[SND] > 0) {
            double go = a1 - a0; if (go > .5) go -= 1; else if (go < -.5) go += 1;
            snd.play(*S, over || last ? 0 : level * N.v[SND] / 100, c, go, dt, CT, N.sr, tr, lo, rs, mask, free ? 0 : mask_, oL, oR);
        }
        for (int k = 0; k < CT; k++) oS[k] = .5f * (oL[k] + oR[k]);   // to the room
        if (over) { bool any = false; for (int r = 0; r < NR; r++) any |= gl[r] != 0 || gr[r] != 0; if (!any) last = true; }
        if (last) on = false;
    }
    double relFrom = 1, at = 0;

    void run(const float* cc, const float* ss, const float* wc, const float* ws, const float* l0, const float* r0, const float* l1, const float* r1, const float (*q0)[4], const float (*q1)[4], int nh, int CT, float inv) {
        auto ld = [](const float* p) { F4 v; std::memcpy(&v, p, 16); return v; };
        F4 c = ld(cc), s = ld(ss), gl_ = ld(l0), gr_ = ld(r0); const F4 a = ld(wc), b = ld(ws), dl = (ld(l1) - gl_) * all(inv), dr = (ld(r1) - gr_) * all(inv);
        if (nh == 1) {
            const F4 q = ld(q0[0]), d = (ld(q1[0]) - q) * all(inv); F4 k = q;
            for (int i = 0; i < CT; i++) { const F4 n = c * a - s * b; s = s * a + c * b; c = n; gl_ += dl; gr_ += dr; k += d; const F4 y = s * k, l = y * gl_, r = y * gr_; oL[i] += l[0] + l[1] + l[2] + l[3]; oR[i] += r[0] + r[1] + r[2] + r[3]; }
            return;
        }
        F4 q[NH], d[NH]; bool still = true; for (int h = 0; h < NH; h++) { q[h] = ld(q0[h]); d[h] = (ld(q1[h]) - q[h]) * all(inv); for (int j = 0; j < 4; j++) still &= std::fabs(d[h][j]) < 1e-9f; }
        for (int i = 0; i < CT; i++) {
            const F4 n = c * a - s * b; s = s * a + c * b; c = n; gl_ += dl; gr_ += dr;
            if (!still) for (int h = 0; h < NH; h++) q[h] += d[h];
            const F4 y = s * (q[0] + c * (q[1] + c * (q[2] + c * (q[3] + c * (q[4] + c * (q[5] + c * (q[6] + c * q[7]))))))), l = y * gl_, r = y * gr_;
            oL[i] += l[0] + l[1] + l[2] + l[3]; oR[i] += r[0] + r[1] + r[2] + r[3];
        }
    }
};

class Canvas : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"pace", "Speed", "x", .125, 8, 1}, {"secs", "Length", "s", .05, 60, 4}, {"pos", "Position", "%", 0, 100, 0}, {"soft", "Soft edges", "%", 0, 100, 25}, {"line", "Joined lines", "%", 0, 100, 100},
            {"ring", "Ring", "s", 0, 10, 0}, {"pluck", "Pluck", "%", 0, 100, 0}, {"att", "Attack", "s", .001, 10, .004}, {"rel", "Release", "s", .004, 15, .4},
            {"low", "Lowest note", "st", 12, 84, 24}, {"range", "Range", "st", 12, 120, 96}, {"col", "Colour", "%", 0, 100, 0}, {"tilt", "Tilt", "dB/oct", -12, 6, -3}, {"cut", "Bright", "Hz", 60, 20000, 20000},
            {"rough", "Breath", "%", 0, 100, 0}, {"drift", "Drift", "%", 0, 100, 25}, {"vib", "Vibrato", "%", 0, 100, 0}, {"focus", "Focus", "%", 0, 100, 0}, {"contr", "Contrast", "%", 0, 100, 0}, {"even", "Even", "%", 0, 100, 70},
            {"width", "Width", "%", 0, 100, 60}, {"space", "Space", "%", 0, 100, 25}, {"snd", "Sound", "%", 0, 200, 100}, {"seed", "Seed", "", 1, 99, 1},
            {"tune", "Tune", "st", -24, 24, 0}, {"fine", "Fine", "ct", -100, 100, 0}, {"vsens", "Velocity", "%", 0, 100, 50}, {"gain", "Volume", "dB", -24, 12, 0}};
        return P;
    }
    Canvas() { for (const ParamInfo& q : params()) vals_[q.key] = q.def; }
    void setText(const std::string& k, const std::string& v) override {
        if (k == "pic") paper_.take(v);
        else if (k == "len") { static const struct { const char* k; double b; } B[] = {{"1/4", 1}, {"1/2", 2}, {"1", 4}, {"2", 8}, {"4", 16}, {"8", 32}, {"16", 64}}; lenBeats_ = 0; for (auto& q : B) if (v == q.k) lenBeats_ = q.b; }
        else if (k == "way") way_ = v == "back" ? 1 : v == "both" ? 2 : v == "still" ? 3 : 0;
        else if (k == "rep") once_ = v == "once";
        else if (k == "play") song_ = v == "song";
        else if (k == "keys") { held_ = v == "held"; fixed_ = held_ || v == "fixed"; }
        else if (k == "src") { free_ = v.empty() || v == "off"; semis_ = v == "semi"; }
    }
    bool liveText(const std::string& k, const std::string&) const override { return k == "pic" || k == "len" || k == "way" || k == "rep" || k == "play" || k == "keys"; }
    void setJson(const JValue& o) override { Params q; q.v = o; notes_.read(q); Instrument::setJson(o); }
    void setSample(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R) override { sound_ = canvas::Sound::of(L, R, sr_); }
    void songBeat(double beat, double bpf, bool rolling) override { beat_ = beat; bpf_ = bpf; rolling_ = rolling; at_ = 0; }
    int drRead(float* o, uint32_t& seq) const override { if (!seq_) return 0; seq = seq_; std::memcpy(o, dr_, sizeof dr_); return 60; }

protected:
    void reset() override {
        ct_ = sr_ > 130000 ? 128 : sr_ > 65000 ? 64 : 32;
        for (Voice& v : voice_) { v.on = false; v.pos = v.end = 0; } std::memset(down_, 0, sizeof down_);
        room_.prepare(sr_); pitchModReset(); settle(); count_ = 0; age_ = 0; seq_ = 0; pmSt_ = 0; left_ = 0; say_ = 0;
    }
    void settle() override { const auto& P = params(); for (int i = 0; i < kN; i++) g_[i].v = g_[i].t = p(P[(size_t)i].key); gain_ = gainT(); space_ = p("space") / 100; }
    void changed(const std::string& key) override { const auto& P = params(); for (int i = 0; i < kN; i++) if (P[(size_t)i].key == key) { g_[i].t = p(key); return; } }

    void onNoteOn(int pitch, double vel) override {
        if (down_[pitch & 127] < 255) down_[pitch & 127]++;
        if (held_) {   // the rows land on the held keys: one line, which goes on as long as something sounds
            const uint16_t m = keysNow(); const Voice* old = nullptr;
            for (Voice& v : voice_) if (v.on && !v.kill) { if (!v.rel) { v.keys = m; v.vel = std::max(v.vel, vel); return; } if (!old || v.born > old->born) old = &v; }
            const double x = old ? old->x : 0; Voice& n = fresh(); n.start(60, vel, ++age_, seedNow()); n.keys = m; n.x = x; return;
        }
        if (fixed_) for (Voice& v : voice_) if (v.on && !v.rel && !v.kill) { v.held++; if (song_) return; v.held--; keys_ = v.held + 1; v.kill = true; Voice& n = fresh(); n.start(pitch, vel, ++age_, seedNow()); n.held = keys_; return; }   // the keys only start it: one line at a time
        int busy = 0; Voice* old = nullptr; for (Voice& v : voice_) if (v.on && !v.kill) { busy++; if (!old || (v.rel && !old->rel) || (v.rel == old->rel && v.born < old->born)) old = &v; }
        for (Voice& v : voice_) if (v.on && !v.rel && !v.kill && v.key == pitch && !fixed_) v.rel = true;
        if (busy >= SOUNDING && old) old->kill = true;
        fresh().start(pitch, vel, ++age_, seedNow());
    }
    void onNoteOff(int pitch) override {
        if (down_[pitch & 127]) down_[pitch & 127]--;
        if (held_) { const uint16_t m = keysNow(); for (Voice& v : voice_) if (v.on && !v.rel) { if (m) v.keys = m; else v.rel = true; } return; }
        for (Voice& v : voice_) if (v.on && !v.rel) { if (fixed_) { if (!v.kill && --v.held <= 0) v.rel = true; } else if (v.key == pitch) v.rel = true; }
    }
    void onAllOff() override { std::memset(down_, 0, sizeof down_); for (Voice& v : voice_) if (v.on) { v.rel = true; v.kill = true; } }

    void renderSpan(float* L, float* R, int n) override {
        double send[MT], ret[MT];
        for (int i = 0; i < n;) {
            bool any = false; for (Voice& v : voice_) any |= v.on || v.pos < v.end;
            if (!any && !room_.ringing()) { for (int k = i; k < n; k++) { L[k] = R[k] = 0; pitchMod(sr_); } at_ += n - i; left_ = 0; pmSt_ = 0; for (Glide& g : g_) g.v = g.t; return; }
            if (left_ <= 0) { look(); left_ = ct_; }
            int m = std::min(n - i, left_); for (Voice& v : voice_) if (v.on || v.pos < v.end) m = std::min(m, v.pos < v.end ? v.end - v.pos : ct_);
            m = std::min(m, SpaceRoom::kChunk);
            for (int k = 0; k < m; k++) { L[i + k] = R[i + k] = 0; send[k] = 0; }
            for (Voice& v : voice_) {
                if (v.pos >= v.end) { if (!v.on) continue; fill(); v.tick(now_, paper_, sound_.get()); }
                for (int k = 0; k < m; k++) { L[i + k] += v.oL[v.pos + k]; R[i + k] += v.oR[v.pos + k]; send[k] += v.oS[v.pos + k]; }
                v.pos += m;
            }
            double pm = 1; for (int k = 0; k < m; k++) pm = pitchMod(sr_);
            pmSt_ = pm == 1 ? 0 : 12 * std::log2(pm);
            for (int k = 0; k < m; k++) { space_ += (g_[SPACE].t / 100 - space_) * kc_; ret[k] = space_ < 1e-5 ? 0 : space_ * 1.5; }
            room_.process(send, ret, L + i, R + i, m);
            const double gt = gainT(); for (int k = 0; k < m; k++) { gain_ += (gt - gain_) * kc_; L[i + k] *= (float)gain_; R[i + k] *= (float)gain_; }
            i += m; at_ += m; left_ -= m; tell(m);
        }
    }

private:
    uint16_t keysNow() const { uint16_t m = 0; for (int k = 0; k < 128; k++) if (down_[k]) m |= (uint16_t)(1u << (k % 12)); return m; }
    int seedNow() const { return (int)std::lround(g_[SEED].t); }
    Voice& fresh() {
        for (Voice& v : voice_) if (!v.on && v.pos >= v.end) return v;
        Voice* b = &voice_[0]; for (Voice& v : voice_) if ((v.kill || !v.on) && (!(b->kill || !b->on) || v.killG < b->killG)) b = &v; return *b;
    }
    double gainT() const { return std::pow(10.0, p("gain") / 20); }
    void look() { const double c = std::exp(-ct_ / (.012 * sr_)); kc_ = 1 - std::exp(-1 / (.01 * sr_)); for (Glide& g : g_) g.go(c); }
    void fill() {
        for (int i = 0; i < kN; i++) now_.v[i] = g_[i].v;
        now_.sr = sr_; now_.ct = ct_; now_.dt = ct_ / sr_; now_.pmSt = pmSt_; now_.way = way_; now_.once = once_ && !song_; now_.song = song_; now_.free = free_ && !held_; now_.fixed = fixed_; now_.held = held_; now_.rolling = rolling_;
        now_.lenBeats = lenBeats_ > 0 ? lenBeats_ : std::max(.05, now_.v[SECS]) * bpm_ / 60; now_.len = lenBeats_ > 0 ? lenBeats_ * 60 / bpm_ : now_.v[SECS];
        now_.beat = beat_ + (double)at_ * bpf_; now_.bpf = bpf_; now_.mask = free_ || semis_ ? 0xFFF : notes_.at(now_.beat);
    }
    // for the picture: where the lines are, and what sounds, 48 groups of 4 rows
    void tell(int n) {
        for (Voice& v : voice_) if (v.on) for (int r = 0; r < NR; r++) peak_[r / 4] = std::max(peak_[r / 4], std::max(v.gl[r], v.gr[r]));
        if ((say_ -= n) > 0) return;
        say_ = (long)(sr_ / 45); std::memset(dr_, 0, sizeof dr_); for (int i = 0; i < 8; i++) dr_[i] = -1;
        const Voice* s[NV]; int k = 0; for (Voice& v : voice_) if (v.on && !v.kill) s[k++] = &v;
        std::sort(s, s + k, [](const Voice* a, const Voice* b) { return a->born > b->born; });
        for (int i = 0; i < k && i < 8; i++) dr_[i] = (float)s[i]->at;
        for (int i = 0; i < 48; i++) { dr_[8 + i] = peak_[i]; peak_[i] = 0; }
        dr_[56] = (float)k; dr_[57] = sound_ && sound_->ready() ? 1.f : 0.f; seq_++;
    }

    Paper paper_; Voice voice_[NV]; SpaceRoom room_; SongNotes notes_; std::shared_ptr<const canvas::Sound> sound_;
    Glide g_[kN]; Now now_; double gain_ = 1, space_ = 0, kc_ = .01, pmSt_ = 0, beat_ = 0, bpf_ = 0, lenBeats_ = 16; bool rolling_ = false, once_ = false, song_ = false, free_ = true, semis_ = false, fixed_ = false, held_ = false; uint8_t down_[128] = {};
    int way_ = 0, ct_ = 32, left_ = 0, keys_ = 0, count_ = 0; long at_ = 0, say_ = 0; unsigned long age_ = 0; float dr_[60] = {}, peak_[48] = {}; uint32_t seq_ = 0;
};

REGISTER_AL_INSTRUMENT("canvs", Canvas);

}  // namespace
}  // namespace inst
}  // namespace al
