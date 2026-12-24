// SPDX-License-Identifier: GPL-3.0-or-later
// The Stage's test sounds: sounds of the room's own, to hear a room without the song (docs/stage-space.md, "Test sounds").
// Six short phrases made here from plain maths (no samples, no files). Each is a loop that ends in silence, so the room's
// ring is heard between its sounds. And the player that stands one of them in the room where the listener puts it, or
// lets it go round the listener.
//   testSoundLoop(i, sr)   one loop, mono and dry. NOT on the audio thread (it allocates)
//   RoomTest               on the audio thread: the loop as a placed sound (al_stage.h) with a ring of its own, so it
//                          sounds whether the song's room is on or off, and never touches the song
// Written for Fortuan from published methods, no code taken from elsewhere: the string starts and dies away as Karplus
// and Strong's plucked string (1983) does, summed overtone by overtone; the keys are two pairs of FM operators
// (Chowning 1973); the noise's tilt is a sum of first-order low passes an octave and a half apart.
#pragma once
#include <cmath>
#include <cstring>
#include <vector>
#include "al_stage.h"

namespace al { namespace stage {

struct TestSoundInfo { const char* id; const char* name; double seconds; };
inline const TestSoundInfo* testSounds(int& n) {
    static const TestSoundInfo T[] = {
        {"clap",  "Clap",           3.2},     // two hand claps: the oldest way to hear a room
        {"beat",  "Drum beat",      7.2},     // two bars of kick, snare and hat, then a bar of silence
        {"pluck", "Plucked string", 4.8},     // a broken chord on a string
        {"keys",  "Keys",           4.0},     // two chords on an electric piano, each with an answering note
        {"noise", "Noise burst",    2.0},     // every pitch at once, cut off: how the room rings out
        {"click", "Click",          1.0},     // one click: each echo is heard on its own
    };
    n = 6; return T;
}
inline int testSoundIndex(const char* id) { int n; const TestSoundInfo* T = testSounds(n); for (int i = 0; i < n; i++) if (!std::strcmp(T[i].id, id)) return i; return -1; }

namespace testsnd {

struct Biq {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double tick(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    static Biq band(double f, double q, double sr) { const double w = 2 * kPi * f / sr, al = std::sin(w) / (2 * q), a0 = 1 + al; Biq o; o.b0 = al / a0; o.b1 = 0; o.b2 = -al / a0; o.a1 = -2 * std::cos(w) / a0; o.a2 = (1 - al) / a0; return o; }
    static Biq high(double f, double q, double sr) { const double w = 2 * kPi * std::min(f, 0.45 * sr) / sr, c = std::cos(w), al = std::sin(w) / (2 * q), a0 = 1 + al; Biq o; o.b0 = (1 + c) / 2 / a0; o.b1 = -(1 + c) / a0; o.b2 = o.b0; o.a1 = -2 * c / a0; o.a2 = (1 - al) / a0; return o; }
    static Biq low(double f, double q, double sr) { const double w = 2 * kPi * std::min(f, 0.45 * sr) / sr, c = std::cos(w), al = std::sin(w) / (2 * q), a0 = 1 + al; Biq o; o.b0 = (1 - c) / 2 / a0; o.b1 = (1 - c) / a0; o.b2 = o.b0; o.a1 = -2 * c / a0; o.a2 = (1 - al) / a0; return o; }
};
typedef std::vector<float> Loop;
inline size_t frameAt(double sec, double sr) { return (size_t)std::llround(sec * sr); }
inline double hz(int note) { return 440.0 * std::pow(2.0, (note - 69) / 12.0); }

// two hands meet: a burst of two milliseconds, and the hollow between them rings on for a few more
inline void clap(Loop& b, double sr, double at, double lo, double hi, uint32_t seed, double amp) {
    Rng r(seed); Biq f1 = Biq::band(lo, 1.6, sr), f2 = Biq::band(hi, 2.6, sr), hp = Biq::high(400, 0.7, sr);
    const size_t s0 = frameAt(at, sr), n = frameAt(0.16, sr);
    for (size_t i = 0; i < n && s0 + i < b.size(); i++) {
        const double t = i / sr, w = r.uni() * 2 - 1;
        const double env = std::min(1.0, t / 0.0004) * (std::exp(-t / 0.0035) + 0.32 * std::exp(-t / 0.018) + 0.05 * std::exp(-t / 0.05));
        b[s0 + i] += (float)(amp * env * hp.tick(1.9 * f1.tick(w) + 1.5 * f2.tick(w) + 0.25 * w));
    }
}
// a kick: a tone that falls from the beater's knock to the skin's own note
inline void kick(Loop& b, double sr, double at, double amp) {
    Rng r(0xB1Cu); Biq hp = Biq::high(1500, 0.7, sr);
    const size_t s0 = frameAt(at, sr), n = frameAt(0.55, sr); double ph = 0;
    for (size_t i = 0; i < n && s0 + i < b.size(); i++) {
        const double t = i / sr, f = 47 + 135 * std::exp(-t / 0.022);
        ph += 2 * kPi * f / sr;
        const double body = std::sin(ph) * std::min(1.0, t / 0.001) * std::exp(-t / 0.13) * std::min(1.0, (0.55 - t) / 0.03);
        b[s0 + i] += (float)(amp * (body + 0.22 * hp.tick(r.uni() * 2 - 1) * std::exp(-t / 0.0025)));
    }
}
// a snare: the skin's two notes and the wires' noise
inline void snare(Loop& b, double sr, double at, double amp) {
    Rng r(0x54A2Eu); Biq bp = Biq::band(1900, 0.6, sr), hp = Biq::high(2800, 0.7, sr);
    const size_t s0 = frameAt(at, sr), n = frameAt(0.4, sr); double p1 = 0, p2 = 0;
    for (size_t i = 0; i < n && s0 + i < b.size(); i++) {
        const double t = i / sr, w = r.uni() * 2 - 1, in = std::min(1.0, t / 0.0005);
        p1 += 2 * kPi * (186 + 70 * std::exp(-t / 0.012)) / sr; p2 += 2 * kPi * 331 / sr;
        const double skin = 0.55 * std::sin(p1) * std::exp(-t / 0.065) + 0.28 * std::sin(p2) * std::exp(-t / 0.045);
        const double wires = (1.2 * bp.tick(w) + 0.5 * hp.tick(w)) * std::exp(-t / 0.085);
        b[s0 + i] += (float)(amp * in * (skin + 1.0 * wires) * std::min(1.0, (0.4 - t) / 0.03));
    }
}
inline void hat(Loop& b, double sr, double at, double amp, double ring, uint32_t seed) {
    Rng r(seed); Biq hp = Biq::high(7400, 0.9, sr), bp = Biq::band(9800, 1.4, sr);
    const size_t s0 = frameAt(at, sr), n = frameAt(std::min(0.45, ring * 7), sr); const double len = n / sr;
    for (size_t i = 0; i < n && s0 + i < b.size(); i++) {
        const double t = i / sr, w = r.uni() * 2 - 1;
        b[s0 + i] += (float)(amp * std::min(1.0, t / 0.0003) * (0.8 * hp.tick(w) + 0.9 * bp.tick(w)) * std::exp(-t / ring) * std::min(1.0, (len - t) / 0.01));
    }
}
// A plucked string, overtone by overtone. It starts as Karplus and Strong's plucked string does, with a burst of noise on
// the string: every overtone gets a chance level and a chance start, less where the pick (a sixth of the way along) leaves
// it still, less at the top for a soft pluck. Then each overtone dies away on its own: one trip along the string leaves
// `rho` of every overtone and takes more from the high ones, as their averaging loop does at 48 kHz. Summed this way the
// string is the same at every sample rate, which a delay loop is not.
inline void pluck(Loop& b, double sr, double at, int note, double vel, double ring, uint32_t seed) {
    const double f = hz(note), fc = 1500 + 5200 * vel, len = ring * 1.25, top = std::min(18000.0, 0.45 * sr);
    const double rho = std::pow(10.0, -3.0 / (f * ring));
    const size_t s0 = frameAt(at, sr); if (s0 >= b.size()) return;
    const size_t n = std::min(frameAt(len, sr), b.size() - s0);
    std::vector<double> y(n, 0.0); Rng r(seed);
    for (int h = 1; h * f <= 18000.0; h++) {
        const double u1 = std::max(1e-3, r.uni()), u2 = r.uni();     // drawn for every overtone, so each starts the same at every sample rate
        const double fh = h * f * std::sqrt(1 + 4e-5 * h * h);       // a stiff string: the overtones lie a little high
        if (fh > top) continue;
        const double amp = std::sqrt(-2 * std::log(u1)) * 2 * std::fabs(std::sin(kPi * h * 0.17)) / std::sqrt(1 + (fh / fc) * (fh / fc));
        const double trip = rho * std::cos(kPi * fh / 48000.0);
        const double dec = std::exp(f * std::log(trip) / sr), w = 2 * kPi * fh / sr, cr = dec * std::cos(w), ci = dec * std::sin(w);
        double re = amp * std::cos(2 * kPi * u2), im = amp * std::sin(2 * kPi * u2), a = amp;
        for (size_t i = 0; i < n && a > 1e-6; i++) { y[i] += re; const double t = re * cr - im * ci; im = re * ci + im * cr; re = t; a *= dec; }
    }
    double pk = 1e-9; for (double v : y) pk = std::max(pk, std::fabs(v));
    for (size_t i = 0; i < n; i++) b[s0 + i] += (float)(vel * y[i] / pk * std::min(1.0, (len - (double)i / sr) / 0.08));
}
// an electric piano key: two pairs of FM operators, the body (1 : 1) and the tine's bell (1 : 14) that dies away at once
inline void key(Loop& b, double sr, double at, int note, double vel, double held) {
    const double f = hz(note), i1 = 2.4 * vel * (1.15 - (note - 40) / 70.0), len = held + 0.4;
    const size_t s0 = frameAt(at, sr), n = frameAt(len, sr); double pc = 0, pm = 0, pt = 0;
    // what dies away, kept by multiplying: the body's brightness (0.4 s), the bell (80 ms), the level (0.55 s), the let-go (70 ms)
    const double dBody = std::exp(-1 / (0.4 * sr)), dBell = std::exp(-1 / (0.08 * sr)), dLev = std::exp(-1 / (0.55 * sr)), dOff = std::exp(-1 / (0.07 * sr));
    double eBody = 1, eBell = 1, eLev = 1, eOff = 1;
    for (size_t i = 0; i < n && s0 + i < b.size(); i++) {
        const double t = i / sr;
        pc += 2 * kPi * f / sr; pm += 2 * kPi * f / sr; pt += 2 * kPi * f * 14 / sr;
        if (t > held) eOff *= dOff;
        const double env = std::min(1.0, t / 0.003) * (0.35 + 0.65 * eLev) * eOff;
        const double body = std::sin(pc + i1 * eBody * std::sin(pm)), bell = std::sin(pc + 1.2 * vel * eBell * std::sin(pt));
        b[s0 + i] += (float)(vel * env * (0.66 * body + 0.34 * bell) * std::min(1.0, (len - t) / 0.02));
        eBody *= dBody; eBell *= dBell; eLev *= dLev;
    }
}
// noise with as much power in every octave, cut off sharply
inline void noiseBurst(Loop& b, double sr, double at, double len, double amp) {
    Rng r(0x9015Eu); double z[7] = {};
    const size_t s0 = frameAt(at, sr), n = frameAt(len, sr);
    for (size_t i = 0; i < n && s0 + i < b.size(); i++) {
        const double t = i / sr, w = r.uni() * 2 - 1; double v = 0;
        // seven low passes from 30 Hz up, each 2.9 times the one before and 2.9 times weaker in power: 3 dB an octave
        double fc = 30, g = 1;
        for (int k = 0; k < 7; k++) { z[k] += (1 - std::exp(-2 * kPi * std::min(fc, 0.45 * sr) / sr)) * (w - z[k]); v += g * z[k]; fc *= 2.9; g *= 0.587; }
        const double edge = 0.5 - 0.5 * std::cos(kPi * std::min(1.0, std::min(t, len - t) / 0.006));
        b[s0 + i] += (float)(amp * edge * v);
    }
}
// one click: every pitch up to 14 kHz for a quarter of a millisecond
inline void click(Loop& b, double sr, double at, double amp) {
    const int half = std::max(4, (int)std::lround(0.0007 * sr)); const size_t s0 = frameAt(at, sr); const double fc = std::min(14000.0, 0.42 * sr);
    for (int k = -half; k <= half; k++) {
        const double x = 2 * fc * k / sr, s = k == 0 ? 1 : std::sin(kPi * x) / (kPi * x), win = 0.5 + 0.5 * std::cos(kPi * k / (half + 1.0));
        if (s0 + half + k < b.size()) b[s0 + half + k] += (float)(amp * s * win);
    }
}
inline void level(Loop& b, double peak) {
    double pk = 0; for (float v : b) pk = std::max(pk, (double)std::fabs(v));
    if (pk > 0) { const float g = (float)(peak / pk); for (float& v : b) v *= g; }
}

}  // namespace testsnd

// One loop of test sound i at `sr`: mono, dry, silent at its end. The sounds that last (beat, string, keys, noise) are
// about as loud as each other at their loudest (near -14 LUFS over 0.4 s); a clap and a click are as loud as a peak allows.
inline std::vector<float> testSoundLoop(int i, double sr) {
    using namespace testsnd;
    int n; const TestSoundInfo* T = testSounds(n); i = std::max(0, std::min(n - 1, i));
    Loop b(frameAt(T[i].seconds, sr), 0.f);
    switch (i) {
    case 0:
        clap(b, sr, 0.05, 1050, 2400, 0xC1A9u, 1.0); clap(b, sr, 1.65, 930, 2150, 0x7E57u, 0.9);
        level(b, 0.90); break;
    case 1: {
        const double s = 0.15;                                      // a sixteenth at 100 beats a minute
        static const struct { int step; char what; double amp; } E[] = {
            {0, 'k', 1}, {4, 's', 1}, {6, 'k', 0.62}, {8, 'k', 0.95}, {10, 'k', 0.5}, {12, 's', 1},
            {16, 'k', 1}, {20, 's', 1}, {23, 'k', 0.6}, {24, 'k', 0.95}, {28, 's', 1}, {31, 's', 0.32}};
        for (const auto& e : E) { if (e.what == 'k') kick(b, sr, 0.03 + e.step * s, 0.95 * e.amp); else snare(b, sr, 0.03 + e.step * s, 0.8 * e.amp); }
        for (int st = 0; st < 32; st += 2) hat(b, sr, 0.03 + st * s, (st % 4 == 2 ? 0.42 : 0.27), st == 30 ? 0.06 : 0.02, 0x4A7u + (uint32_t)st * 131u);
        level(b, 0.85); break; }
    case 2: {
        static const int N[] = {57, 64, 69, 72, 76, 72, 69, 64};    // A minor, up and down
        for (int k = 0; k < 8; k++) pluck(b, sr, 0.05 + 0.3 * k, N[k], k % 4 == 0 ? 0.95 : 0.8, 1.3, 0x5712u + (uint32_t)k * 7919u);
        pluck(b, sr, 0.05 + 0.3 * 8, 45, 1.0, 1.6, 0xA2u);         // and the low A under it
        level(b, 0.80); break; }
    case 3: {
        static const int A[] = {50, 53, 57, 60, 64}, B[] = {43, 53, 59, 64};
        for (int nt : A) key(b, sr, 0.05, nt, 0.8, 0.5);
        key(b, sr, 0.95, 69, 0.7, 0.22);
        for (int nt : B) key(b, sr, 2.05, nt, 0.8, 0.5);
        key(b, sr, 2.95, 74, 0.7, 0.22);
        level(b, 0.52); break; }
    case 4:
        noiseBurst(b, sr, 0.05, 0.4, 1.0);
        level(b, 0.46); break;
    default:
        click(b, sr, 0.05, 1.0);
        level(b, 0.95); break;
    }
    return b;
}

// What the player is asked for. The room is the song's room (its walls, tail length, amount, speakers or headphones).
struct TestSet {
    TailSet room;
    double x = 0, y = 2, z = 0;         // where the sound stands: metres from the listener's ears (right, front, up)
    bool round = false;                 // it goes round the listener, as far away and as high as it stands
    double turnSec = 8;                 // one turn takes this long (below 0: the other way)
    double gainDb = -6;
};

struct RoomTest {
    static constexpr int kChunk = PlacedSound::kBlock;
    double sr = 48000;
    PlacedSound ps; Tail tail;
    // the loop that plays, and the one that takes over once this one has faded (both belong to the caller and outlive this)
    const std::vector<float>* src = nullptr; const std::vector<float>* next = nullptr; size_t pos = 0;
    TestSet cur; bool on = false, made = false;
    float g = 0, gK = 0, sendWas = 0;   // the dry sound's gain (it fades in and out, 6 ms), and the ring's share last time
    double spin = 0;                    // how far round it has gone, radians
    Vec now;                            // where it is heard now (for the picture)
    long still = 0;                     // frames since the loop stopped and the ring went quiet

    void prepare(double sampleRate, EarsFn ears = nullptr) {
        sr = sampleRate; ps.prepare(sr, ears); tail.prepare(sr);
        gK = (float)(1 - std::exp(-1 / (0.006 * sr)));
    }
    PlaceSet placeOf(const TestSet& s) const {
        PlaceSet p;
        p.room = s.room.room; p.wall = s.room.wall; p.size = s.room.size; p.tail = s.room.tail; p.roomAmtDb = s.room.amtDb; p.headphones = s.room.headphones;
        p.width = 0; p.amtDb = 0;
        if (!s.round) { p.x = s.x; p.y = s.y; p.z = s.z; return p; }
        const double r = std::max(kMinDist, std::sqrt(s.x * s.x + s.y * s.y)), a = std::atan2(s.x, s.y) + spin;
        p.x = r * std::sin(a); p.y = r * std::cos(a); p.z = s.z;
        return p;
    }
    void set(const TestSet& s) {
        if (cur.round && !s.round) spin = 0;
        cur = s; made = true;
        ps.set(placeOf(s)); tail.set(s.room);
    }
    // from the loop's beginning; a loop that is playing fades out first
    void start(const std::vector<float>* loop) {
        if (!loop || loop->empty()) return;
        if (src && g > 1e-4f) next = loop; else { src = loop; next = nullptr; pos = 0; }
        on = true; still = 0;
    }
    void stop() { on = false; next = nullptr; }     // the dry sound fades out; what rings in the room rings out
    // still to be mixed: the loop plays, or the room has not rung out
    bool sounding() const { return made && src && (on || g > 1e-5f || still < (long)(0.35 * sr) || !tail.sleeping()); }

    // adds the test sound in the room to L and R
    void mix(float* L, float* R, int n) {
        if (!made || !src) return;
        const float goal = on && !next ? (float)dbAmp(cur.gainDb) : 0.f; const size_t len = src->size(); const float* s = src->data();
        for (int at = 0; at < n; at += kChunk) {
            const int m = std::min((int)kChunk, n - at);
            if (next && g <= 1e-4f) { src = next; next = nullptr; pos = 0; mix(L + at, R + at, n - at); return; }
            float dry[kChunk], oL[kChunk], oR[kChunk], tL[kChunk], tR[kChunk]; float pk = 0;
            for (int i = 0; i < m; i++) {
                g += gK * (goal - g); if (std::fabs(goal - g) < 1e-6f) g = goal;
                dry[i] = g > 0 ? s[pos] * g : 0.f; pk = std::max(pk, std::fabs(dry[i]));
                if (g > 0 && ++pos >= len) pos = 0;
            }
            if (cur.round) { spin += 2 * kPi * m / (sr * (std::fabs(cur.turnSec) < 0.5 ? (cur.turnSec < 0 ? -0.5 : 0.5) : cur.turnSec)); if (spin > 2 * kPi) spin -= 2 * kPi; if (spin < -2 * kPi) spin += 2 * kPi; ps.set(placeOf(cur)); }
            ps.process(dry, dry, oL, oR, m);
            // the ring gets its share of what comes out (the share moves with the place: from the last one to this one)
            const float s1 = (float)ps.late(), s0 = sendWas, ds = (s1 - s0) / (float)m; sendWas = s1;
            for (int i = 0; i < m; i++) { const float k = s0 + ds * (float)(i + 1); tL[i] = oL[i] * k; tR[i] = oR[i] * k; }
            tail.process(tL, tR, tL, tR, m);
            float out = 0;
            for (int i = 0; i < m; i++) { const float l = oL[i] + tL[i], r = oR[i] + tR[i]; L[at + i] += l; R[at + i] += r; out = std::max(out, std::max(std::fabs(l), std::fabs(r))); }
            if (pk > 1e-9f || out > 1e-7f) still = 0; else if (still < (long)sr * 60) still += m;
        }
        now = ps.pl.rm.inside(ps.pl.pos);   // where it is heard: a circle wider than the room runs along the walls
    }
};

}}  // namespace al::stage
