// SPDX-License-Identifier: GPL-3.0-or-later
// Sixteen small sound engines behind two dials each (25 Dec 2026, Ilja's picks S1 to S16): the two halves of the two-part synth
// use them, and the Grid's modules can. Every engine is asked for the same way: a pitch, dial x, dial y, the notes of the song,
// and writes a piece of up to MAXN samples. Phases run sample by sample, so another sound may bend the pitch (`bend`) or start
// the wave anew (`sync`) whatever the engine is.
//
// Made to run at twice the song's rate. Waves with jumps or corners get band-limited edges (edge_tables.h), sines that bend
// sines are held back where their side tones would pass half the rate, so nothing audible folds back. Everything comes HALF
// samples late (8 at the song's rate), the same for all engines.
#pragma once
#include "edge_tables.h"
#include "song_notes.h"

namespace al {

struct MacroOsc {
    enum Engine { Shape, Swarm, TwinSync, Bend, Rubber, Arcade, Endless, Skin, KickStorm, DustLoop, Modem, Rain, Breath, ChordKey, Reed, Papel, kEngines };
    static constexpr int MAXN = 64, TAPS = edge::TAPS, HALF = edge::HALF, NSLOT = 24;

    struct In {
        int engine = 0; float x = 0, y = 0;     // where the dials are at the end of this piece (0..1)
        double hz = 220;                        // the pitch at the end of this piece
        double note = 57;                       // the key, for what stands on notes of the song
        uint16_t mask = 0xFFF;                  // the notes allowed (song_notes.h); all twelve: a minor key on the note itself
        const float* bend = nullptr; float bendAmt = 0;   // another sound that bends the pitch
        const float* sync = nullptr;            // another sound that starts the wave anew where it rises through zero
    };

    // ---- for the picture and the menus
    struct Item { const char *name, *x, *y, *tip; };              // what its two dials do
    static const Item& item(int e) {
        static const Item I[kEngines] = {
            {"Shape", "Sine to square", "Second voice, octave below", "One wave from round to hard"},
            {"Swarm", "Wander", "From detuned to notes of the key", "Seven saws, close together or spread over the key"},
            {"Twin sync", "First pull", "Second pull", "Two square waves torn back to the note"},
            {"Bend", "How much it bends", "Which overtones", "A sine that bends a sine, folded at the top"},
            {"Rubber", "How rough", "Feedback", "A sine that chews on itself"},
            {"Arcade", "Chord and width", "Speed", "One pulse that runs through a chord, like an old game"},
            {"Endless", "Falls, stands or rises", "How many octaves", "Rises or falls for ever and never arrives"},
            {"Skin", "How long", "Drum skin to metal", "Something that is hit"},
            {"Kick storm", "Where it lands", "How far it falls", "Every cycle of the note is a small kick drum"},
            {"Dust loop", "Dull to bright", "How fast it changes", "A tiny loop of noise that slowly becomes another"},
            {"Modem", "Speed of the bits", "Which row of bits", "Ones and zeros in a loop"},
            {"Rain", "How dense", "Crackle, drops, bubbles", "Drops that fall on notes of the key"},
            {"Breath", "Height", "From wind to whistle", "Noise that sings the note"},
            {"Chord key", "Sine to square", "Which note is on top", "Four notes of the song's key from one"},
            {"Reed", "Mouth", "How long each puff rings", "Puffs of air through a small pipe"},
            {"Papel picado", "How many holes", "Turning", "A wave cut like the paper flags of a feast"}};
        return I[e < 0 || e >= kEngines ? 0 : e];
    }
    static const char* key(int e) { static const char* K[] = {"shape", "swarm", "sync", "bend", "rubber", "arcade", "endless", "skin", "kick", "dust", "modem", "rain", "breath", "chord", "reed", "papel"}; return K[e < 0 || e >= kEngines ? 0 : e]; }
    static int byKey(const std::string& k) { for (int i = 0; i < kEngines; i++) if (k == key(i)) return i; return 0; }

    // limitRate: the rate the side tones are held back for (only the test gives another one than the rate itself)
    void start(double rate, uint32_t seed, double limitRate = 0) {
        lim_ = limitRate > 0 ? limitRate : rate;
        std::memset(b_, 0, sizeof b_); sr_ = rate; rnd_ = seed * 2654435761u + 0x9E3779B9u; if (!rnd_) rnd_ = 1; seed_ = seed;
        eng_ = -1; fade_ = 1; syncWas_ = 0; bendMean_ = 1; inc0_ = 0;
        (void)edge::EdgeTables::get();
    }

    // n samples (up to MAXN) into out
    void render(const In& in, float* out, int n) {
        if (eng_ < 0) { eng_ = in.engine; begin(in); }
        else if (eng_ != in.engine) { fade_ -= (float)(n / (.004 * sr_)); if (fade_ <= 0) { fade_ = 0; eng_ = in.engine; begin(in); } }   // another engine: 4 ms down, 4 ms up
        else if (fade_ < 1) fade_ = std::min(1.f, fade_ + (float)(n / (.004 * sr_)));
        n_ = n;
        const double i1 = std::min(.45, std::max(1e-7, in.hz / sr_)); if (inc0_ <= 0) inc0_ = i1;
        const double di = (i1 - inc0_) / n;
        if (in.bend && in.bendAmt > 0) {
            // the pitch goes up and down with the other sound; what that adds on average is taken out again, so the note stays in tune
            double sum = 0; for (int k = 0; k < n; k++) { const double m = std::max(0.f, 1.f + in.bendAmt * in.bend[k]); sum += m; inc_[k] = m; }
            bendMean_ += (sum / n - bendMean_) * (1 - std::exp(-n / (.03 * sr_)));
            const double q = 1 / std::max(.2, bendMean_); for (int k = 0; k < n; k++) inc_[k] = std::min(.45, inc_[k] * q * (inc0_ + di * (k + 1)));
        } else { bendMean_ = 1; for (int k = 0; k < n; k++) inc_[k] = inc0_ + di * (k + 1); }
        inc0_ = i1; hz_ = in.hz;
        // dials as the engine uses them, a straight line over the piece
        x_ = in.x < 0 ? 0 : in.x > 1 ? 1 : in.x; y_ = in.y < 0 ? 0 : in.y > 1 ? 1 : in.y; note_ = in.note; mask_ = in.mask;
        prepare(n);
        int k0 = 0;
        if (in.sync) for (int k = 0; k < n; k++) {
            const float a = k ? in.sync[k - 1] : syncWas_, c = in.sync[k];
            if (!(a <= 0 && c > 0)) continue;
            const double past = c / (double)(c - a);                                  // how much of the sample lies after the crossing
            run(k0, k); again(k, past); k0 = k + 1;
        }
        if (in.sync) syncWas_ = in.sync[n - 1]; else syncWas_ = 0;
        run(k0, n);
        for (int i = 0; i < NSLOT; i++) s_[i].v = s_[i].t;
        const float g0 = gain_ * fadeWas_, g1 = gain_ * fade_; fadeWas_ = fade_;
        for (int k = 0; k < n; k++) out[k] = b_[k] * (g0 + (g1 - g0) * (float)(k + 1) / (float)n);
        std::memmove(b_, b_ + n, sizeof(float) * TAPS); std::memset(b_ + TAPS, 0, sizeof(float) * MAXN);
    }

private:
    struct Slot { float v = 0, t = 0, d = 0; };
    alignas(16) float b_[MAXN + TAPS] = {};
    double inc_[MAXN] = {}, sr_ = 96000, lim_ = 96000, inc0_ = 0, hz_ = 220, note_ = 57, bendMean_ = 1; float x_ = 0, y_ = 0, gain_ = 1, fade_ = 1, fadeWas_ = 1, syncWas_ = 0;
    int eng_ = -1, n_ = 0; uint32_t rnd_ = 1, seed_ = 1; uint16_t mask_ = 0xFFF; bool fresh_ = true;
    Slot s_[NSLOT];
    // what the engines remember
    double p_ = 0, q_ = 0, r_ = 0, t_ = 0; double a_[9] = {}; float w_[9] = {}; float m1_ = 0, m2_ = 0;
    int i_ = 0, k_ = 0, len_ = 16, pos_ = 0; float pts_[132] = {}; float f1_ = 0, f2_ = 0;
    struct Drop { float ph = 0, inc = 0, rise = 0, g = 0, dec = 0, up = 0; int kind = 0; bool on = false; } dr_[12];

    // ---- small helpers
    float rnd() { rnd_ ^= rnd_ << 13; rnd_ ^= rnd_ >> 17; rnd_ ^= rnd_ << 5; return (float)(rnd_ >> 8) * (1.f / 16777216.f); }   // 0..1
    static uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
    static float sn(double turns) { double t = turns - (double)(int64_t)turns; if (t < 0) t += 1; return edge::qsin((float)t); }   // a sine by turns, also below zero
    static double fr(double x) { return x - std::floor(x); }
    void put(int i, float v) { Slot& s = s_[i]; s.t = v; if (fresh_) s.v = v; s.d = (v - s.v) / (float)n_; }
    float at(int i, int k) const { return s_[i].v + s_[i].d * (float)(k + 1); }
    float* o() { return b_ + HALF; }
    void edgeAt(const float* tab, int k, double place, float h) { if (h == 0 || mute_) return; place = from_ + place * part_; edge::EdgeTables::add(tab, place < 0 ? 0 : place > 1 ? 1 : place, h, b_ + k); }
    void step(int k, double place, float h) { edgeAt(edge::EdgeTables::get().step, k, place, h); }
    void kink(int k, double place, float h) { edgeAt(edge::EdgeTables::get().slope, k, place, h / (float)part_); }
    uint16_t key() const {
        if ((mask_ & 0xFFF) != 0xFFF && (mask_ & 0xFFF)) return mask_;
        const int r = (((int)std::lround(note_)) % 12 + 12) % 12, m = 0x5AD; return (uint16_t)(((m << r) | (m >> (12 - r))) & 0xFFF);
    }
    static int count(uint16_t m) { int c = 0; for (; m; m &= (uint16_t)(m - 1)) c++; return c; }
    // the n-th note of a chord on the key: of the song's chord when that is what is allowed, else every second note of the scale; as a ratio to the key
    float chordTone(int n) const { const uint16_t m = key(); const int c = count(m); return ratio(SongNotes::walk((int)std::lround(note_), c <= 5 ? n : 2 * n, m)); }
    float ratio(double q) const { return (float)std::exp2((q - note_) / 12); }
    // the most partials that may be there at all: what lies above comes back below the hearing range only from beyond three quarters of the rate
    double wide() const { return .74 * lim_ / std::max(1.0, hz_); }
    static double sides(double index) { return index + 4 * std::cbrt(index) + .7; }        // how many side tones a bent sine has above -70 dB
    static double indexFor(double n) { double i = std::max(0.0, n - .7); for (int k = 0; k < 4; k++) i = std::max(0.0, i - (sides(i) - n) / (1 + 1.34 * std::pow(std::max(i, .02), -.667))); return i; }
    double room() const { return .9 * .5 * lim_ / std::max(1.0, hz_); }        // so many times the pitch fit under half the rate

    // a plain sine: ratio from slot `ra`, loudness from slot `lo`
    void sine(int k0, int k1, double& p, int ra, int lo, float g) {
        float ph[MAXN], *w = o(); double e = p; const bool quiet = std::fabs(s_[lo].v) < 2e-4f && std::fabs(s_[lo].t) < 2e-4f;
        if (quiet) { for (int k = k0; k < k1; k++) e += inc_[k] * at(ra, k); p = fr(e); return; }
        float q = at(ra, k0 - 1); const float dq = s_[ra].d; for (int k = k0; k < k1; k++) { q += dq; e += inc_[k] * q; if (e >= 1) e -= (double)(int)e; ph[k] = (float)e; } p = e;
        const float v = s_[lo].v * g, d = s_[lo].d * g; for (int k = k0; k < k1; k++) w[k] += (v + d * (float)(k + 1)) * edge::qsin01(ph[k]);
    }
    // the same wave for a whole piece: its phase first, then only the parts that are there. ra: the slot of its ratio (-1: `mul`), lo: of its level (-1: 1)
    void waves(int k0, int k1, double& p, int ra, double mul, int lo) {
        const bool sin = s_[0].v != 0 || s_[0].t != 0, tri = s_[1].v != 0 || s_[1].t != 0, saw = s_[2].v != 0 || s_[2].t != 0, sq = s_[3].v != 0 || s_[3].t != 0;
        if (lo >= 0 && s_[lo].v == 0 && s_[lo].t == 0) { for (int k = k0; k < k1; k++) p += std::min(.45, inc_[k] * (ra >= 0 ? at(ra, k) : mul)); p = fr(p); return; }
        float t[MAXN], *w = o(); double e = p; const int m = k1 - k0; const float c0 = (float)(k0 + 1);
        for (int k = k0; k < k1; k++) {
            const double d = std::min(.45, inc_[k] * (ra >= 0 ? at(ra, k) : mul)), was = e; e += d;
            if (sq && was < .5 && e >= .5) step(k, 1 - (e - .5) / d, 2.f * at(3, k) * (lo >= 0 ? at(lo, k) : 1.f));
            if (tri && ((was < .25 && e >= .25) || (was < .75 && e >= .75))) { const bool up = e < .75 || was < .25; kink(k, 1 - (e - (up ? .25 : .75)) / d, (float)(up ? 8 * d : -8 * d) * at(1, k) * (lo >= 0 ? at(lo, k) : 1.f)); }
            if (e >= 1) { if (saw || sq) step(k, 1 - (e - 1) / d, -2.f * (at(2, k) + at(3, k)) * (lo >= 0 ? at(lo, k) : 1.f)); e -= 1; }
            t[k - k0] = (float)e;
        }
        p = e; w += k0;
        float g[MAXN]; if (lo >= 0) { const float v = s_[lo].v, d = s_[lo].d; for (int j = 0; j < m; j++) g[j] = v + d * (c0 + (float)j); } else for (int j = 0; j < m; j++) g[j] = 1.f;
        if (sin) { const float v = s_[0].v, d = s_[0].d; for (int j = 0; j < m; j++) w[j] -= g[j] * (v + d * (c0 + (float)j)) * edge::qsin01(t[j]); }
        if (tri) { const float v = s_[1].v, d = s_[1].d; for (int j = 0; j < m; j++) { float u = t[j] + .25f; u -= u >= 1.f ? 1.f : 0.f; w[j] += g[j] * (v + d * (c0 + (float)j)) * (std::fabs(4.f * u - 2.f) - 1.f) ; } }
        if (saw) { const float v = s_[2].v, d = s_[2].d; for (int j = 0; j < m; j++) w[j] += g[j] * (v + d * (c0 + (float)j)) * (2.f * t[j] - 1.f); }
        if (sq) { const float v = s_[3].v, d = s_[3].d; for (int j = 0; j < m; j++) w[j] += g[j] * (v + d * (c0 + (float)j)) * (t[j] < .5f ? -1.f : 1.f); }
    }
    // 2 to the power of a times u, for u from 0 to 1 and a from -14 to 0: in rows
    static void expo(const float* u, float* o, int n, float a) { for (int j = 0; j < n; j++) { const float x = a * u[j] * (1.f / 16), y = 1 + x * (.69314718f + x * (.24022651f + x * (.05550411f + x * (.00961813f + x * .00133336f)))), y2 = y * y, y4 = y2 * y2, y8 = y4 * y4; o[j] = y8 * y8; } }
    static void four(float x, float w[4]) {                       // from sine (0) to square (1), equally loud all the way
        static const float L[4] = {1.f, 1.22f, 1.22f, .72f}; const float q = x * 3; const int i = q >= 2.9999f ? 2 : (int)q; const float u = q - (float)i;
        w[0] = w[1] = w[2] = w[3] = 0; w[i] = L[i] * (1 - u); w[i + 1] = L[i + 1] * u;
    }
    // a run of ones and zeros for the paper flags, and its value in slot n
    static float cut(int i) { return (0x9AD >> (((i % 12) + 12) % 12)) & 1 ? 1.f : 0.f; }

    // ---- an engine begins
    void begin(const In& in) {
        fresh_ = true; for (Slot& s : s_) s = Slot{}; p_ = q_ = r_ = t_ = 0; m1_ = m2_ = f1_ = f2_ = 0; i_ = k_ = pos_ = 0; len_ = 16;
        for (int i = 0; i < 9; i++) { a_[i] = hash(seed_ * 31u + (uint32_t)i) / 4294967296.0; w_[i] = (float)(hash(seed_ * 57u + (uint32_t)i) / 4294967296.0); }
        for (Drop& d : dr_) d.on = false;
        for (float& v : pts_) v = 2 * rnd() - 1;
        if (in.engine == Skin) for (double& a : a_) a = 0;
        fadeWas_ = fade_ = eng_ >= 0 && fade_ <= 0 ? 0.f : 1.f;
        if (in.engine == Endless) t_ = .3 + 9 * w_[0];
    }

    // ---- once a piece: what the dials mean
    void prepare(int n) {
        const float x = x_, y = y_; const double dt = n / sr_;
        static const float G[kEngines] = {.38f, .37f, .20f, .37f, .39f, .33f, .27f, .42f, .52f, .62f, .28f, 1.0f, .27f, .38f, .75f, .39f}; gain_ = G[eng_];
        switch (eng_) {
        case Shape: {
            float w[4]; four(x, w); for (int i = 0; i < 4; i++) put(i, w[i]);
            const float two = std::min(1.f, y * 5) * .9f, low = y > .6f ? (y - .6f) * 2.2f : 0, g = 1 / std::sqrt(1 + two * two + low * low);
            put(4, g); put(5, two * g); put(6, low * g); r_ = std::exp2(std::min(1.f, y / .6f) * 26.0 / 1200); break; }
        case Swarm: {
            double sum = 0; float g[7];
            for (int i = 0; i < 7; i++) {
                const int k = i ? ((i + 1) >> 1) * (i & 1 ? 1 : -1) : 0;
                w_[i] += (float)(dt * (.13 + .5 * (hash(seed_ + (uint32_t)i * 7u) & 1023) / 1023.0) * (.4 + 2.5 * x)); if (w_[i] >= 640) w_[i] -= 640;
                double st = y < .4f ? k * y * .45 : SongNotes::walk((int)std::lround(note_), (int)std::lround(k * (y - .3) * 4), key()) - std::lround(note_) + .04 * k;
                st += sn(w_[i]) * x * x * .5;
                const double was = fresh_ ? st : f_[i]; f_[i] = st + (was - st) * std::exp(-dt / .025);          // jumps from note to note are short slides
                put(i, (float)std::exp2(f_[i] / 12)); g[i] = 1 - x * .45f * (1 + sn(w_[i] * 1.7 + i * .13)); sum += g[i] * g[i];
            }
            const float q = (float)(1.22 / std::sqrt(std::max(.2, sum))); for (int i = 0; i < 7; i++) put(7 + i, g[i] * q);
            break; }
        case TwinSync: put(0, (float)std::min((double)(1 + x * 7), room())); put(1, (float)std::min((double)(1 + y * 11), room())); break;
        case Bend: {
            static const float R[] = {.5f, 1, 1.5f, 2, 3, 4, 5, 7, 9.03f}; r_ = R[std::min(8, (int)(y * 9))];
            const double I = x * x * 7.0, u = x > .6f ? std::min(1.0, (x - .6) * 8) : 0;
            const double i0 = std::min(I, indexFor((wide() - 1) / r_)), i1 = u > 0 ? std::min(I, indexFor((wide() / 5 - 1) / r_)) : i0, i = i0 + (i1 - i0) * u;
            const double beta = std::min(1.57 + std::max(0.0, x - .6) * 13, indexFor(wide() / (1 + r_ * sides(i)))); put(0, (float)(i / 6.283185307));
            put(1, (float)(beta / 1.5707963)); put(2, (float)(u * std::min(1.0, std::max(0.0, beta - .4) / .8))); break; }
        case Rubber: { const float l = (float)std::min(1.0, std::pow(wide() / 230, .6)), l2 = l; put(0, y * .22f * l2); put(1, x * .48f * l); put(2, x * .72f * l); break; }
        case Arcade: {
            static const int C[5][4] = {{0, 0, 0, 0}, {0, 3, 0, 3}, {0, 1, 2, 1}, {0, 1, 2, 3}, {0, 2, 4, 6}};
            const float q = x * 4.999f; const int c = (int)q; len_ = c == 0 ? 1 : c == 1 ? 2 : c < 4 && c != 3 ? 4 : 4; for (int i = 0; i < 4; i++) f_[i] = chordTone(C[c][i]);
            put(0, .5f - .4f * (q - (float)c)); r_ = (4 + 56.0 * y * y) / sr_; break; }
        case Endless: {
            const double c = x - .5, v = std::fabs(c) < .02 ? 0 : (c > 0 ? c - .02 : c + .02); t_ = t_ + v * std::fabs(v) * 5 * dt; t_ -= 9 * std::floor(t_ / 9);
            const double w = .7 + y * 2.6; double sum = 0; float g[9];
            for (int i = 0; i < 9; i++) {
                double k = i + t_; k -= 9 * std::floor(k / 9); k -= 4.5; const double e = std::cos(3.14159265 * k / 9), r = std::exp2(k + .5);
                g[i] = (float)(std::exp(-k * k / (w * w)) * e * e * (r * 2 > room() ? std::max(0.0, 1 - (r * 2 - room()) / room()) : 1)); sum += g[i] * g[i]; put(i, (float)std::min(r, room()));
            }
            for (int i = 0; i < 9; i++) put(9 + i, (float)(g[i] / std::sqrt(std::max(.05, sum)))); break; }
        case Skin: {
            static const float M[6] = {1, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f}, P[6] = {1, 1.5f, 2.76f, 4.12f, 5.40f, 8.93f};
            t_ += dt; const double t60 = .06 * std::pow(110.0, x), drop = 1 + (1.1 - .7 * y) * std::exp(-t_ * 48);
            for (int i = 0; i < 6; i++) {
                const double r = M[i] + (P[i] - M[i]) * y, d = t60 / (1 + (.75 - .5 * y) * (r - 1)); put(i, (float)std::min(r * drop, room()));
                const double g = (i ? (.55 - .05 * i) * (.35 + y) : 1) * std::exp(-6.9 * t_ / d) * (r * drop > room() ? 0 : 1); if (fresh_) s_[6 + i].v = (float)g; put2(6 + i, (float)g);
            }
            put2(12, (float)((.35 + .6 * y) * std::exp(-t_ * 260))); if (fresh_) s_[12].v = 0, s_[12].d = s_[12].t / (float)n; break; }
        case KickStorm: { const double R0 = 1 + x * 7, D = 7 + 14 * y, A = std::min(y * 26.0, std::max(0.0, room() - R0 - 2)); put(0, (float)std::min(R0, room())); put(1, (float)(A / D)); r_ = D; put(2, (float)(1 / std::min(.3, std::max(.05, 9 / wide())))); break; }
        case DustLoop: k_ = std::max(3, std::min({128, (int)std::lround(4 * std::pow(32.0, x)), (int)(.42 * lim_ / hz_)})); if (fresh_) len_ = k_; break;
        case Modem: {
            static const float K[] = {2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64}; static const int LN[] = {8, 8, 16, 16, 16, 32, 32, 64, 128, 128};
            r_ = std::min((double)K[std::min(10, (int)(x * 11))], room()); const int p = std::min(9, (int)(y * 10)); if (p != k_ || fresh_) { k_ = p; len_ = LN[p]; double m = 0; for (int i = 0; i < len_; i++) m += bit(i); m2_ = (float)(m / len_); if (fresh_) { m1_ = bit(0) - m2_; i_ = 0; } }
            break; }
        case Rain: {
            const float c = std::max(0.f, 1 - y * 2), b = std::max(0.f, y * 2 - 1), w = 1 - c - b; put(0, w * (.02f + .10f * x) * (float)std::sqrt(sr_ / 96000)); r_ = (3 + 200.0 * x * x) * dt;
            put(1, 1 / std::sqrt(1 + 2.5f * x)); (void)w; break; }
        case Breath: {
            const double f = std::min(.42 * sr_, hz_ * std::exp2(x * 5.5 - 1)), q = .7 * std::pow(170.0, y), g = std::tan(3.14159265 * f / sr_), k = 1 / q; put(0, (float)g); put(1, (float)k);
            put(2, (float)(k * std::sqrt(q) * std::min(12.0, 1.9 * std::sqrt(sr_ / (2 * f + 60))))); break; }
        case ChordKey: {
            float w[4]; four(x, w); for (int i = 0; i < 4; i++) put(i, w[i] * .5f); const int inv = std::min(4, (int)(y * 4.99));
            for (int i = 0; i < 4; i++) { const double r = chordTone(i) * (i < inv ? 2 : 1), l = std::log2(r), was = fresh_ ? l : f_[i]; f_[i] = l + (was - l) * std::exp(-dt / .012); put(4 + i, (float)std::exp2(f_[i])); }
            break; }
        case Reed: { const double F = 180 * std::pow(20.0, x); put(0, (float)std::min(std::max(1.0, F / hz_), room() * .8)); put(1, 7.5f - 5.7f * y); put(2, (float)std::min(std::max(1.0, 2.7 * F / hz_), room() * .8)); put(3, 2.7 * F / hz_ < room() * .8 ? .35f : 0.f); break; }
        case Papel: { const float q = 2 + 10 * x; const int c = std::min(11, (int)q); if (fresh_) k_ = c; k_ = c; put(0, q - (float)c); r_ = y * y * .7 / sr_; break; }
        default: break;
        }
        fresh_ = false;
    }
    double f_[9] = {};
    void put2(int i, float v) { Slot& s = s_[i]; s.t = v; s.d = (v - s.v) / (float)n_; }          // a slot that starts from what it holds
    float bit(int i) const { return hash((uint32_t)k_ * 977u + (uint32_t)(((i % len_) + len_) % len_) + 5u) >> 16 & 1 ? 1.f : -1.f; }

    // the wave starts anew at sample k, `past` of a sample ago. The jump and the change of slope at that very moment are laid in as edges;
    // what the wave did in the same sample before and after it is worked out in two short pieces
    void again(int k, double past) {
        if (eng_ == Rain || eng_ == Breath || eng_ == DustLoop || eng_ == Modem || eng_ == Skin) { run(k, k + 1); return; }
        const double full = inc_[k], tiny = 1e-3; float& w = o()[k];
        auto look = [&](double by) { const float was = w; inc_[k] = by; mute_ = true; run(k, k + 1); mute_ = false; const float v = w - was; w = was; return v; };
        const MacroOscState s0 = state(); const float a = look(full * (1 - past)), a2 = (look(full * tiny) - a) / (float)tiny; back(s0);
        if (past < 1) { inc_[k] = full * (1 - past); from_ = 0; part_ = 1 - past; run(k, k + 1); w -= a; }
        p_ = 0; q_ = eng_ == Papel ? q_ : 0; for (double& v : a_) v = 0; if (eng_ == Rubber) m1_ = m2_ = 0;
        const MacroOscState s1 = state(); const float c = look(full * 1e-6), c2 = (look(full * tiny) - c) / (float)tiny; back(s1);
        from_ = 1 - past; part_ = past; inc_[k] = full * std::max(1e-6, past); run(k, k + 1); from_ = 0; part_ = 1; inc_[k] = full;
        step(k, 1 - past, c - a); if (std::fabs(c2 - a2) < 2) kink(k, 1 - past, c2 - a2);
    }
    double from_ = 0, part_ = 1; bool mute_ = false;       // which part of the sample is being worked out
    struct MacroOscState { double p, q, r, t, a[9]; float m1, m2, f1, f2; int i, k, len, pos; };
    MacroOscState state() const { MacroOscState s; s.p = p_; s.q = q_; s.r = r_; s.t = t_; std::memcpy(s.a, a_, sizeof a_); s.m1 = m1_; s.m2 = m2_; s.f1 = f1_; s.f2 = f2_; s.i = i_; s.k = k_; s.len = len_; s.pos = pos_; return s; }
    void back(const MacroOscState& s) { p_ = s.p; q_ = s.q; r_ = s.r; t_ = s.t; std::memcpy(a_, s.a, sizeof a_); m1_ = s.m1; m2_ = s.m2; f1_ = s.f1; f2_ = s.f2; i_ = s.i; k_ = s.k; len_ = s.len; pos_ = s.pos; }

    // ---- samples k0 to k1 of this piece
    void run(int k0, int k1) {
        float* w = o();
        switch (eng_) {
        case Shape: waves(k0, k1, p_, -1, 1, 4); waves(k0, k1, a_[1], -1, r_, 5); waves(k0, k1, a_[2], -1, .5, 6); break;
        case Swarm: for (int i = 0; i < 7; i++) {
                double e = a_[i]; float ra = at(i, k0 - 1), g = at(7 + i, k0 - 1), ph[MAXN]; const float dr = s_[i].d, dg = s_[7 + i].d, g0 = g;
                for (int k = k0; k < k1; k++) { ra += dr; g += dg; const double d = inc_[k] * ra; e += d; if (e >= 1) { e -= 1; step(k, 1 - e / d, -2 * g); } ph[k] = (float)e; }
                a_[i] = e; for (int k = k0; k < k1; k++) w[k] += (g0 + dg * (float)(k - k0 + 1)) * (2.f * ph[k] - 1.f);
            } break;
        case TwinSync: for (int k = k0; k < k1; k++) {
                const double d = inc_[k]; p_ += d; double past = -1; if (p_ >= 1) { p_ -= 1; past = p_ / d; }
                for (int i = 0; i < 2; i++) {
                    const double r = at(i, k), dd = std::min(.45, d * r); const float g = i ? .8f : 1.f; double& a = a_[i]; const double run_ = past < 0 ? 1 : 1 - past;
                    auto go = [&](double from, double by, double t0) { double e = from + by; if (from < .5 && e >= .5) step(k, t0 + (.5 - from) / dd, 2 * g); if (e >= 1) { step(k, t0 + (1 - from) / dd, -2 * g); e -= 1; if (e >= .5) step(k, t0 + (1.5 - from) / dd, 2 * g); } return e; };
                    a = go(a, dd * run_, 0); if (past >= 0) { if (a >= .5) step(k, 1 - past, -2 * g); a = go(0, dd * past, 1 - past); }
                    w[k] += g * (a < .5 ? -1.f : 1.f);
                }
            } break;
        case Bend: for (int k = k0; k < k1; k++) {
                p_ += inc_[k]; if (p_ >= 1) p_ -= 1; q_ += inc_[k] * r_; if (q_ >= 1) q_ -= std::floor(q_);
                float v = sn(p_ + at(0, k) * edge::qsin((float)q_)); const float u = at(2, k); if (u > 0) v += u * (sn(v * at(1, k) * .25) - v); w[k] += v;
            } break;
        case Rubber: for (int k = k0; k < k1; k++) {
                p_ += inc_[k]; if (p_ >= 1) p_ -= 1; const float fb = sn(p_ + .5f * (m1_ + m2_) * at(0, k)); m2_ = m1_; m1_ = fb;
                w[k] += sn(p_ + (fb + .5f * sn(2 * p_ + fb * at(1, k))) * at(2, k));
            } break;
        case Arcade: for (int k = k0; k < k1; k++) {
                t_ += r_; if (t_ >= 1) { t_ -= 1; i_ = (i_ + 1) & 3; } const double d = std::min(.45, inc_[k] * f_[i_]); const float wd = at(0, k); const double p0 = p_; double e = p0 + d; const double id = 1 / d;
                if (p0 < wd && e >= wd) step(k, 1 - (e - wd) * id, 2); if (e >= 1) { step(k, 1 - (e - 1) * id, -2); e -= 1; if (e >= wd) step(k, 1 - (e - wd) * id, 2); }
                p_ = e; w[k] += (e < wd ? -1.f : 1.f) - (1 - 2 * wd);
            } break;
        case Endless: for (int i = 0; i < 9; i++) sine(k0, k1, a_[i], i, 9 + i, 1.41f); break;
        case Skin:
            for (int i = 0; i < 6; i++) sine(k0, k1, a_[i], i, 6 + i, 1.f);
            if (s_[12].v > 1e-5f || s_[12].t > 1e-5f) { const float c = (float)(1 - std::exp(-6.2831853 * 7000 / sr_)); for (int k = k0; k < k1; k++) { m1_ += (2 * rnd() - 1 - m1_) * c; w[k] += at(12, k) * m1_ * 1.6f; } }
            break;
        case KickStorm: for (int k = k0; k < k1; k++) {
                p_ += inc_[k]; if (p_ >= 1) p_ -= 1; const float u = (float)p_, e = edge::qexp2((float)(-r_ * 1.442695) * u), z = 1 - u, h = std::min(1.f, u * at(2, k)), g = z * z * (3 - 2 * z) * h * h * (3 - 2 * h);
                w[k] += sn(u * at(0, k) + at(1, k) * (1 - e)) * g * 1.25f;
            } break;
        case DustLoop: for (int k = k0; k < k1; k++) {
                const double d = inc_[k]; p_ += d;
                if (p_ >= 1) { p_ -= 1; if (len_ != k_) { const float was = dust(p_ + 1); len_ = k_; step(k, 1 - p_ / d, dust(p_) - was); pos_ = 0; } }
                const int j = (int)(p_ * len_); if (j != pos_) { pos_ = j; if (rnd() < y_ * y_ * .6f) pts_[(j + 3) % len_] = 2 * rnd() - 1; }
                w[k] += dust(p_) * 1.5f;
            } break;
        case Modem: for (int k = k0; k < k1; k++) {
                const double d = std::min(.9, inc_[k] * r_); p_ += d; if (p_ >= 1) { p_ -= 1; i_ = (i_ + 1) % len_; const float v = bit(i_) - m2_; step(k, 1 - p_ / d, v - m1_); m1_ = v; } w[k] += m1_;
            } break;
        case Rain: rain(k0, k1); break;
        case Breath: for (int k = k0; k < k1; k++) {
                const float g = at(0, k), q = at(1, k), h = 1 / (1 + g * (g + q)), v3 = (2 * rnd() - 1) - f2_, v1 = h * (f1_ + g * v3), v2 = f2_ + g * v1; f1_ = 2 * v1 - f1_; f2_ = 2 * v2 - f2_; w[k] += v1 * at(2, k);
            } break;
        case ChordKey: for (int i = 0; i < 4; i++) waves(k0, k1, a_[i], 4 + i, 1, -1); break;
        case Reed: {                                           // three bursts over each other, two tones in each
            float u[MAXN], x1[MAXN], up[MAXN], v[MAXN]; const int m = k1 - k0; const float g2 = s_[3].t; double e = p_;
            for (int j = 0; j < m; j++) { e += inc_[k0 + j]; if (e >= 1) e -= 1; u[j] = (float)e; } p_ = e;
            for (int j = 0; j < m; j++) { const float q = std::min(1.f, u[j] * 10); up[j] = .5f - .5f * edge::qsin01(.25f + .5f * q); v[j] = 0; }
            const float a0 = at(1, k0) * 1.442695f, q = edge::qexp2(-a0); float dec[MAXN]; expo(u, dec, m, -a0);
            for (int i = 0; i < 3; i++) {
                for (int tone = 0; tone < (g2 > 0 || s_[3].v > 0 ? 2 : 1); tone++) {
                    const float r = s_[tone ? 2 : 0].v, d = s_[tone ? 2 : 0].d, c = (float)(k0 + 1); for (int j = 0; j < m; j++) { const float t = (u[j] + (float)i) * (r + d * (c + (float)j)); x1[j] = t - (float)(int)t; }
                    if (tone) for (int j = 0; j < m; j++) v[j] += dec[j] * (i ? 1.f : up[j]) * g2 * edge::qsin01(x1[j]); else for (int j = 0; j < m; j++) v[j] += dec[j] * (i ? 1.f : up[j]) * edge::qsin01(x1[j]);
                }
                for (int j = 0; j < m; j++) dec[j] *= q;
            }
            for (int j = 0; j < m; j++) w[k0 + j] += v[j] + .22f * edge::qsin01(u[j]);
            break; }
        case Papel: for (int k = k0; k < k1; k++) {
                const double d = inc_[k]; double e = p_ + d; bool wrap = false; if (e >= 1) { e -= 1; wrap = true; } p_ = e; q_ += r_; if (q_ >= 1) q_ -= 1;
                const float base = .5f * (float)(2 * e - 1) - edge::qsin((float)e), mix = at(0, k); const double du = d + r_, u1 = fr(e + q_), u0 = u1 - du;
                float gate = 0; double pastW = e / d;
                for (int c = 0; c < 2; c++) {
                    const int m = k_ + c; const float g = c ? mix : 1 - mix; if (g == 0) continue;
                    const double b1 = u1 * m, b0 = u0 * m, fl = std::floor(b1); const float v1 = cut((int)fl);
                    if (b0 < fl) { const double past = (b1 - fl) / (du * m); const float v0 = cut(fl <= 0 ? m - 1 : (int)fl - 1); const bool before = wrap && past > pastW; const double pb = before ? e - past * d + 1 : std::max(0.0, e - past * d); const float bs = .5f * (float)(2 * pb - 1) - edge::qsin((float)pb); step(k, 1 - past, g * (v1 - v0) * bs); kink(k, 1 - past, g * (v1 - v0) * (float)(d * (1 - 6.2831853 * edge::qsin((float)fr(pb + .25))))); if (before) step(k, 1 - pastW, -1.f * g * v1); else if (wrap) step(k, 1 - pastW, -1.f * g * v0); }
                    else if (wrap) step(k, 1 - pastW, -1.f * g * v1);
                    gate += g * v1;
                }
                w[k] += base * gate;
            } break;
        default: break;
        }
    }
    float dust(double p) const {                                  // a smooth line through the points of the loop
        const double q = p * len_; int i = (int)q; const float u = (float)(q - i); auto P = [&](int j) { return pts_[((j % len_) + len_) % len_]; };
        // a cubic spline: its corners are so soft that nothing of the points' own rate is left to fold back
        const float a = P(i - 1), b = P(i), c = P(i + 1), d = P(i + 2), z = 1 - u, u2 = u * u, z2 = z * z; return (a * z2 * z + b * (4 - 6 * u2 + 3 * u2 * u) + c * (4 - 6 * z2 + 3 * z2 * z) + d * u2 * u) * (1.f / 6);
    }
    void rain(int k0, int k1) {
        float* w = o(); const float c = std::max(0.f, 1 - y_ * 2), b = std::max(0.f, y_ * 2 - 1); const double isr = 1 / sr_;
        if (k0 == 0) for (double left = r_; left > 0; left -= 1) if (rnd() < left) for (Drop& d : dr_) if (!d.on) {
            const float u = rnd(); d.on = true; d.kind = u < c ? 0 : u < 1 - b ? 1 : 2; d.ph = 0; d.up = 0;
            const double q = SongNotes::walk((int)std::lround(note_) + (d.kind == 1 ? 24 : d.kind == 2 ? 0 : 12), (int)(rnd() * 12), key()), f = std::min(.4 * sr_, SongNotes::hz(q) * (hz_ / SongNotes::hz(note_)));
            d.inc = (float)(f * isr); const float loud = rnd(); d.g = (.25f + .75f * loud * loud) * (d.kind == 0 ? .8f : 1.f);
            d.dec = (float)std::exp(-isr * (d.kind == 0 ? 1500 : d.kind == 1 ? 80 + 60 * rnd() : 20 + 16 * rnd())); d.rise = d.kind == 2 ? (float)(1 + isr * (3 + 5 * rnd())) : 1.f; break;
        }
        const float air = (float)(1 - std::exp(-6.2831853 * 3500 * isr)), upc = (float)std::min(1.0, isr * 1400);
        for (Drop& d : dr_) if (d.on) { const float lev = s_[1].v; for (int k = k0; k < k1; k++) {
                d.up = std::min(1.f, d.up + upc); if (d.kind == 0) { f1_ += (2 * rnd() - 1 - f1_) * .5f; w[k] += f1_ * d.g * lev * 1.7f; } else { d.ph += d.inc; if (d.ph >= 1) d.ph -= 1; d.inc *= d.rise; w[k] += edge::qsin(d.ph) * d.g * d.up * lev; } d.g *= d.dec; }
            if (d.g < 1e-4f || d.inc > .42f) d.on = false; }
        if (s_[0].v > 0 || s_[0].t > 0) for (int k = k0; k < k1; k++) { m1_ += (2 * rnd() - 1 - m1_) * air; w[k] += m1_ * at(0, k) * 3; }
    }
};

}  // namespace al
