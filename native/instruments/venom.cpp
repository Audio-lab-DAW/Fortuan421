// Ballistic (preset "venom"), native (task NI run 4): the app's wavetable synth (the al-venom worklet, SND-9 unison and
// 2x drive, SND-10a cubic table reads, SND-11 modulation), written fresh in C++ on native/dsp.
//   Oscillators A and B: the 16 built-in tables (16 frames each, 8 band-limited mip levels, made here once per process
//     from the app's own recipes), Position scans the frames, up to 16 unison voices (Detune, Stereo), Octave, Semi,
//     Fine, start phase or random phase, nine Warp modes (FM from B, Sync, Bend + and -, PWM, Asym, Flip, Mirror,
//     Quantize) and audio-rate FM between the two (FM from B, FM from A: three cycles at most, A from B's centre voice,
//     B from A's of the sample before).
//   Sub (Sine, Triangle, Saw, Square, 0 to 3 octaves down) and Noise (White, Pink, Dark).
//   Filter (on or off, and which of A, B, Sub and Noise go through it): Ladder 24 (at 2x, a tanh ladder), Low-pass,
//     High-pass, Band-pass and Notch 12 (state variable, a 2x tanh drive in front), Comb, Formant (two vowel peaks
//     that move with Cutoff); Cutoff, Reso, Drive, Key track, Env amount (Env 2).
//   Env 1 (the amp), Env 2 (filter), Env 3, Env 4, LFO 1 and 2 (8 shapes, free or tempo synced, retrigger or free
//     running, Phase, Fade in, Smooth), MSEG (drawn points with curves, length in seconds or synced, loop from a point),
//     4 macros and a 16-slot matrix (13 sources, 20 targets) as the app's.
//   Voices: Poly (Voices 1 to 16, the oldest note makes room with a 6 ms fade), Mono, Legato; Glide.
//   After the voices: Distortion (Soft, Hard clip, Fold, Crush, Rectify, Sine; 2x, Drive, Mix, Tone), Chorus (Rate,
//     Depth, Feedback), Width, Mono bass, Volume, a soft ceiling at 1.2.
//   Spread (25 Dec 2026): a source of the matrix that is another value for every unison voice, -1 at the left to 1 at the
//     right. While a link uses it, a note is a stack: up to eight copies, each with its own share of the unison voices,
//     filter, LFOs and matrix. A note with one voice gets one value of its own from its key.
//   LFOs also with the shapes and tools of core/lfo_shop.h; Tone: 20 to 200 Hz, and what it moves is then worked out on every
//     sample. Envelopes can loop, by their own times or in time with the song. Unison in steps of the key (core/song_notes.h).
//     Filter: Phaser and Crusher, one for each note. All of it is off at the start and then changes no bit.
// Every continuous knob glides on sounding voices (H20, about 5 ms; the unison levels and stereo spread follow over
// about 2 ms, so Unison and Level never click); the envelopes' times, the selectors and Octave/Semi reach the next
// sample as the app does. Pitch bend and the mod wheel as the other built-in instruments; velocity as the app's.
// The user's own tables (SND-10b, aw/bw 16 and up; NI run 5): the page sends the project's record as "_wtua"/"_wtub".
// Casts (acn/bcn, the song's own; docs/native-ui/devices.md): an oscillator plays a recorded sound as single cycles at
//   their own places in it, with its pitch curve, its level curve and its attack as samples in front. The scene sends the
//   song's record as "_casta"/"_castb". Warp, FM, unison and the filter work on it as on a table.
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <map>
#include <mutex>
#include <vector>
#include "../dsp/al_base64.h"
#include "../dsp/al_dsp.h"
#include "../dsp/al_fft.h"
#include "../dsp/al_resample.h"
#include "../dsp/cast_place.h"
#include "../dsp/soft_edge.h"
#include "../engine/core/lfo_shop.h"
#include "../engine/core/song_notes.h"
#include "instrument.h"
#include "ring_room.h"

namespace al {
namespace inst {

namespace {
constexpr double PI = 3.14159265358979323846, TWO = 2 * PI;
constexpr int TS = 2048, NF = 16, NM = 8, TW = TS + 1, NTAB = 24;
// the number a song keeps for a table: 0 to 15 the first sixteen, -1 to -8 the eight newer ones (16 and up are the
// song's own tables, so the newer built-in ones could not go there)
inline int tabIndex(long long w) { return w < 0 ? std::min(NTAB - 1, 15 + (int)std::min<long long>(8, -w)) : w < 16 ? (int)w : 0; }

// ---------------- the built-in tables (the app's VT.build) ----------------
inline double fr1(double x) { return x - std::floor(x); }
inline double saw(double x) { return 2 * fr1(x) - 1; }
inline double sqr(double x, double w = .5) { return fr1(x) < w ? 1 : -1; }
inline double tri(double x) { x = fr1(x); return x < .5 ? 4 * x - 1 : 3 - 4 * x; }
inline double gss(double n, double c, double w) { const double q = (std::log(n) - std::log(c)) / w; return std::exp(-.5 * q * q); }
const double VOW[6][2] = {{8, 16}, {5, 24}, {3.2, 30}, {4, 10}, {2.4, 9}, {3, 14}};
double vow(double fr, double n, double sharp, double lowp) {
    const double p = fr * 5; const int i = std::min(4, (int)p); const double f = p - i;
    const double f1 = VOW[i][0] + (VOW[i + 1][0] - VOW[i][0]) * f, f2 = VOW[i][1] + (VOW[i + 1][1] - VOW[i][1]) * f;
    return std::pow(1 / n, lowp) * (.12 + gss(n, f1, sharp) * 1.2 + gss(n, f2, sharp) * .7);
}
double rr(uint32_t s) {
    s = (s ^ 61u) ^ (s >> 16); s = s + (s << 3); s = s ^ (s >> 4); s = s * 0x27d4eb2du; s = s ^ (s >> 15);
    return s / 4294967296.0;
}
// time-domain tables: the wave at x (0..1) for frame fraction fr
double tWave(int t, double fr, double x) {
    switch (t) {
        case 0: { const double a = std::sin(TWO * x), b = tri(x), c = saw(x), d = sqr(x), p = fr * 3; return p < 1 ? a + (b - a) * p : p < 2 ? b + (c - b) * (p - 1) : c + (d - c) * (p - 2); }
        case 1: return sqr(x, .5 - .46 * fr) * .8 + saw(x) * (.25 * fr);
        case 4: return saw(x * (1 + fr * 6.5)) * (1 - .15 * fr);
        case 5: return std::sin(TWO * x + fr * 9 * std::sin(TWO * x * 3));
        case 6: return std::sin(std::sin(TWO * x) * (1 + fr * 7) * 1.55);
        case 9: { double s = 0; const int k = 1 + (int)std::floor(fr * 7); for (int q = 1; q <= k; q++) s += saw(x * q + q * .13) / std::pow(q, .7); return s; }
        case 12: return std::tanh((saw(std::pow(fr1(x), 1 + fr * 1.6)) + .15) * (1 + fr * 10));
        case 14: return std::tanh(std::sin(TWO * x) * (1 + fr * 5));
        // Phase Bend: a sine read through a bent phase. Octave Stack: octaves come in one by one. Harmonic Drive: a sine
        // through a sine shaper that turns faster. Pulse Train: one soft pulse that narrows.
        case 19: { const double d = .5 - .47 * fr, q = x < d ? x * .5 / d : .5 + (x - d) * .5 / (1 - d); return -std::cos(TWO * q); }
        case 20: { double s = 0; const double p = fr * 5; for (int q = 0; q < 6; q++) { const double w = std::max(0.0, std::min(1.0, p - q + 1)); s += w * std::sin(TWO * x * (1 << q)) / (1 + q * .6); } return s; }
        case 21: return std::sin((1 + fr * 9) * std::asin(std::max(-1.0, std::min(1.0, std::sin(TWO * x)))) + fr * .6 * std::sin(TWO * x * 2));
        case 22: { const double w = .22 * std::pow(.045, fr), u = (x - .5) / w; return std::exp(-u * u) * 2 - 1; }
    }
    return 0;
}
// harmonic tables: level and phase of harmonic n
void hWave(int t, double fr, int n, int fi, double& A, double& ph) {
    ph = 0;
    switch (t) {
        case 2: { const double o = n % 2 ? 1 + fr * 1.2 : 1; A = vow(fr, n, .28, .55) * o; ph = n * .35; return; }
        case 3: A = (1.0 / n) * (.5 + .5 * std::cos(n * (.15 + fr * .9))) * (1 + .3 * std::sin(n * .5)); return;
        case 7: { const double s = std::sin(n * (1 + fr * 3) * 1.37); A = std::exp(-n * .06) * (.25 + .75 * s * s); ph = (double)n * n * .05; return; }
        case 8: A = vow(fr, n, .2, .4); return;
        case 10: { const double r = rr((uint32_t)(n * 131 + fi * 7919 + 3)); A = r * r / std::pow(n, .45); ph = rr((uint32_t)(n * 17 + fi * 101)) * TWO; return; }
        case 11: { const double q = (n - (3 + fr * 45)) / 2.2; A = (1 / std::pow(n, .8)) * (1 + 9 * std::exp(-.5 * q * q)); return; }
        case 13: A = vow(fr, n, .14, .3) * (1 + .6 * std::sin(n * .9)); ph = n * .2; return;
        case 15: A = n % 2 ? 1 / std::pow(n, 1 - fr * .75) : 0; return;
        // Organ Bars: nine drawbars pulled out one after the other. Hollow Reed: odd harmonics with a hump that climbs.
        // Spectral Sweep: a band that travels up a saw. Dispersion: a saw whose harmonics turn against each other.
        case 16: { static const int bar[9] = {1, 2, 3, 4, 6, 8, 10, 12, 16}; A = 0; for (int q = 0; q < 9; q++) if (bar[q] == n) A = std::max(0.0, std::min(1.0, fr * 9 - q + 1.5)) / (1 + q * .22); return; }
        case 17: A = (n % 2 ? 1 / std::pow(n, .9) : .07 / n) * (1 + 3.2 * gss(n, 3 + fr * 15, .33)); ph = n * .11; return;
        case 18: A = gss(n, 1 + fr * fr * 62, .42 + .25 * fr) / std::pow(n, .35) + .12 / n; return;
        case 23: A = 1 / std::pow(n, 1.05); ph = (double)n * n * fr * .55 + std::sin(n * .7) * fr * 4; return;
    }
    A = 0;
}
bool isTime(int t) { return t == 0 || t == 1 || t == 4 || t == 5 || t == 6 || t == 9 || t == 12 || t == 14 || (t >= 19 && t <= 22); }
// ti >= 0: built-in table ti; ti < 0: harmonics from uh(f, n, A, ph) (task NI run 5: the user's own tables)
using HarmFn = std::function<void(int, int, double&, double&)>;
std::vector<float> buildTable(int ti, const HarmFn& uh = nullptr, int frames = NF) {
    std::vector<float> out((size_t)frames * NM * TW, 0.f);
    const int N = TS;
    std::vector<double> re(N), im(N), r2(N), i2(N);
    al::dsp::ComplexFft<double> fft(N);
    for (int f = 0; f < frames; f++) {
        const double fr = f / (double)(NF - 1);
        std::fill(re.begin(), re.end(), 0.0); std::fill(im.begin(), im.end(), 0.0);
        if (ti >= 0 && isTime(ti)) { for (int k = 0; k < N; k++) re[k] = tWave(ti, fr, k / (double)N); fft.run(re.data(), im.data(), false); }
        else for (int n = 1; n < N / 2; n++) {
            double A, ph; if (ti < 0) uh(f, n, A, ph); else hWave(ti, fr, n, f, A, ph);
            const double m = N * A / 2;
            re[n] = m * std::sin(ph); im[n] = -m * std::cos(ph); re[N - n] = re[n]; im[N - n] = -im[n];
        }
        re[0] = im[0] = re[N / 2] = im[N / 2] = 0;
        double gain = 1;
        for (int m = 0; m < NM; m++) {
            const int lim = std::min(1023, 1024 >> m);
            std::fill(r2.begin(), r2.end(), 0.0); std::fill(i2.begin(), i2.end(), 0.0);
            for (int k = 1; k <= lim; k++) { r2[k] = re[k]; i2[k] = im[k]; r2[N - k] = re[N - k]; i2[N - k] = im[N - k]; }
            fft.run(r2.data(), i2.data(), true);
            if (m == 0) { double pk = 1e-9; for (int k = 0; k < N; k++) pk = std::max(pk, std::fabs(r2[k])); gain = .92 / pk; }
            const size_t base = (size_t)(f * NM + m) * TW;
            for (int k = 0; k < N; k++) out[base + k] = (float)(r2[k] * gain);
            out[base + N] = out[base];
        }
    }
    return out;
}
// task NI run 5: a user table (SND-10b, the project's S.wtu record {k, a, b}: up to 16 frames of 255 harmonics as sine
// and cosine parts), as the app's wtuVnReg: 16 frames along it (in-between frames blended), level hypot(a, b) and
// phase atan2(b, a) per harmonic, the same band-limited levels as the built-in ones. Null when the record is empty.
std::shared_ptr<const std::vector<float>> userTable(const JValue& R) {
    const JValue &ja = R["a"], &jb = R["b"];
    if (ja.t != JValue::Array || ja.a.empty()) return nullptr;
    const int n = (int)ja.a.size(), WH = 256;
    auto at = [](const JValue& m, int f, int h) { if (m.t != JValue::Array || f >= (int)m.a.size()) return 0.0; const JValue& r = m.a[f]; const double x = r.t == JValue::Array && h < (int)r.a.size() ? r.a[h].num(0) : 0.0; return std::isfinite(x) ? x : 0.0; };
    std::vector<double> A((size_t)NF * WH, 0), B((size_t)NF * WH, 0);
    for (int i = 0; i < NF; i++) {
        const double p = i / double(NF - 1) * (n - 1);
        const int i0 = std::min(n - 1, (int)std::floor(p)), i1 = std::min(n - 1, i0 + 1);
        const double t = p - i0;
        for (int h = 1; h < WH; h++) {
            A[(size_t)i * WH + h] = at(ja, i0, h) + (at(ja, i1, h) - at(ja, i0, h)) * t;
            B[(size_t)i * WH + h] = at(jb, i0, h) + (at(jb, i1, h) - at(jb, i0, h)) * t;
        }
    }
    return std::make_shared<const std::vector<float>>(buildTable(-1, [&](int f, int h, double& a, double& ph) {
        if (h >= WH) { a = 0; ph = 0; return; }
        const double x = A[(size_t)f * WH + h], y = B[(size_t)f * WH + h];
        a = std::sqrt(x * x + y * y); ph = std::atan2(y, x);
    }));
}
// ---------------- a cast (the song's S.casts record, made by native/app/devices/cast.cpp) ----------------
struct Cast {
    static constexpr int kPlaces = 256;
    int n = 0;                              // cycles
    std::vector<float> tab, pos;            // each cycle's band-limited levels as a table's frames; its place, 0 to 1
    float pitch[kPlaces + 1], level[kPlaces + 1];   // the curves at even places: semitones; octaves of level (dB / 6.02)
    double len = 1, root = 60;              // seconds; MIDI note with its cents
    std::vector<float> att, raw;            // the attack at this rate with two silent samples on each side; as recorded
    double ate = 0, atx = 0, rate = 0, rawRate = 0;   // where the body takes over and how long that takes, in samples of att
    double ateSec = 0, atxSec = 0;
    void setRate(double sr) {
        rate = sr; ate = ateSec * sr; atx = atxSec * sr; att.clear();
        if (raw.empty()) return;
        const size_t m = (size_t)std::ceil((double)raw.size() * sr / rawRate);
        att.assign(m + 4, 0.f);
        if (std::fabs(sr - rawRate) < 1e-6) std::copy(raw.begin(), raw.end(), att.begin() + 2);
        else al::dsp::Resampler(rawRate, sr).run(raw.data(), raw.size(), 1, att.data() + 2, m);
    }
    static double at(const float* c, double place) {
        const double x = std::max(0.0, std::min(1.0, place)) * kPlaces; const int i = std::min(kPlaces - 1, (int)x);
        return c[i] + (c[i + 1] - c[i]) * (x - i);
    }
};
using CastPtr = std::shared_ptr<const Cast>;
// Null when the record holds no cycle. Off the audio thread (about 15 ms for 64 cycles), and only once while any
// instrument still plays the same record.
CastPtr readCast(const JValue& R, double sr) {
    if (R.t != JValue::Object || R["h16"].t != JValue::String || R["pos"].t != JValue::Array) return nullptr;
    const std::string &h16 = R["h16"].s, at16 = R["at16"].t == JValue::String ? R["at16"].s : std::string();
    const std::vector<JValue>& pos = R["pos"].a;
    uint64_t id = 1469598103934665603ull;
    auto mix = [&](const void* p, size_t n) { const unsigned char* c = (const unsigned char*)p; for (size_t i = 0; i < n; i++) id = (id ^ c[i]) * 1099511628211ull; };
    auto num = [&](const JValue& v, double none) { const double x = v.num(none), y = std::isfinite(x) ? x : none; mix(&y, sizeof y); return y; };
    auto curve = [&](const JValue& v, float* out, double scale) {
        std::vector<std::pair<double, double>> p;
        if (v.t == JValue::Array) for (size_t i = 0; i + 1 < v.a.size(); i += 2) { const double x = num(v.a[i], 0), y = num(v.a[i + 1], 0); p.push_back({x, y}); }
        std::stable_sort(p.begin(), p.end(), [](const std::pair<double, double>& a, const std::pair<double, double>& b) { return a.first < b.first; });
        for (int i = 0; i <= Cast::kPlaces; i++) {
            const double x = i / (double)Cast::kPlaces; size_t k = 0;
            while (k < p.size() && p[k].first <= x) k++;
            double y = 0;
            if (!p.empty()) y = k == 0 ? p.front().second : k == p.size() ? p.back().second : p[k - 1].second + (p[k].second - p[k - 1].second) * (x - p[k - 1].first) / (p[k].first - p[k - 1].first);
            out[i] = (float)(y * scale);
        }
    };
    auto C = std::make_shared<Cast>();
    mix(h16.data(), h16.size()); mix(at16.data(), at16.size()); mix(&sr, sizeof sr);
    curve(R["pc"], C->pitch, 1); curve(R["lc"], C->level, 1 / 6.020599913279624);
    C->len = std::max(1e-3, num(R["len"], 1)); C->root = num(R["root"], 60) + num(R["cents"], 0) / 100;
    C->ateSec = std::max(0.0, num(R["ate"], 0)); C->atxSec = std::max(0.0, num(R["atx"], 0));
    C->rawRate = std::max(8000.0, std::min(768000.0, num(R["atr"], 44100))); const double atg = num(R["atg"], 1);
    for (const JValue& v : pos) C->pos.push_back((float)std::max(C->pos.empty() ? 0.0 : (double)C->pos.back(), std::min(1.0, num(v, 0))));
    static std::mutex mx; static std::map<uint64_t, std::weak_ptr<const Cast>> made;
    std::lock_guard<std::mutex> lock(mx);
    for (auto it = made.begin(); it != made.end();) if (it->second.expired()) it = made.erase(it); else ++it;
    if (auto it = made.find(id); it != made.end()) if (CastPtr old = it->second.lock()) return old;
    const std::vector<int16_t> h = al::dsp::unpackInt16(h16);
    constexpr int H = 255;
    C->n = (int)std::min({C->pos.size(), h.size() / (2 * H), (size_t)64});
    if (C->n < 1) return nullptr;
    C->pos.resize((size_t)C->n);
    C->tab = buildTable(-1, [&](int f, int k, double& a, double& ph) {
        a = ph = 0;
        if (k > H) return;
        const double x = h[(size_t)(f * 2 * H + k - 1)] / 32767.0, y = h[(size_t)(f * 2 * H + H + k - 1)] / 32767.0;
        a = std::sqrt(x * x + y * y); ph = a > 0 ? std::atan2(y, x) : 0;
    }, C->n);
    for (int16_t v : al::dsp::unpackInt16(at16)) C->raw.push_back((float)(v / 32767.0 * atg * .92));   // as loud as the cycles
    C->setRate(sr);
    made[id] = C;
    return C;
}
// all 24, once per process (about 25 MB), made off the audio thread (the first Ballistic's constructor)
const std::vector<std::vector<float>>& tables() {
    static std::vector<std::vector<float>> T;
    static std::once_flag once;
    std::call_once(once, [] { T.resize(NTAB); for (int i = 0; i < NTAB; i++) T[i] = buildTable(i); });
    return T;
}

// ---------------- the app's 2x stage (SND-9: polyphase allpass halfbands) ----------------
const double HB9[12] = {0.024632766055914156, 0.0939079931803703, 0.19572860180114765, 0.3147561373767702, 0.43678913138537423, 0.5515004677868941,
                        0.6531485656966076, 0.7399029427099999, 0.8126528761623639, 0.873903643889726, 0.9270206247169374, 0.9758592958305158};
struct AP6 {
    double c[6], x[6] = {0}, y[6] = {0};
    void init(int odd) { for (int i = 0; i < 6; i++) c[i] = HB9[i * 2 + odd]; std::memset(x, 0, sizeof x); std::memset(y, 0, sizeof y); }
    double tick(double v) { for (int i = 0; i < 6; i++) { const double o = c[i] * (v - y[i]) + x[i]; x[i] = v; y[i] = o; v = o; } return v; }
    void fl() { for (int i = 0; i < 6; i++) { x[i] = dsp::flush(x[i]); y[i] = dsp::flush(y[i]); } }
};
struct Os {
    AP6 ua, ub, da, db; double o0 = 0, o1 = 0;
    void init() { ua.init(0); ub.init(1); da.init(0); db.init(1); o0 = o1 = 0; }
    void up(double x) { o0 = ua.tick(x); o1 = ub.tick(x); }
    double down(double a, double b) { return .5 * (da.tick(b) + db.tick(a)); }
    void fl() { ua.fl(); ub.fl(); da.fl(); db.fl(); }
};
// left and right of the 2x filter at once, for stacks (the same sums as Os, side by side)
using D2 = double __attribute__((vector_size(16)));
inline D2 two(double x) { return D2{x, x}; }
inline D2 tick2(AP6& l, AP6& r, D2 v) {
    for (int i = 0; i < 6; i++) { const D2 x{l.x[i], r.x[i]}, y{l.y[i], r.y[i]}, o = two(l.c[i]) * (v - y) + x; l.x[i] = v[0]; r.x[i] = v[1]; l.y[i] = o[0]; r.y[i] = o[1]; v = o; }
    return v;
}
inline D2 soft2(D2 x) {   // Ballistic::soft
    for (int c = 0; c < 2; c++) x[c] = std::max(-4.97, std::min(4.97, x[c]));
    const D2 q = x * x; return x * (two(135135) + q * (two(17325) + q * (two(378) + q))) / (two(135135) + q * (two(62370) + q * (two(3150) + q * two(28))));
}
inline double UNC(double x) { const double a = std::fabs(x), y = a < .3333 ? a * .5326 : a < .6667 ? .1775 + (a - .3333) * 1.1823 : .5716 + (a - .6667) * 1.2852; return x < 0 ? -y : y; }
const double SYN[12] = {.25, .5, 1, 2, 4, 8, .667, 1.333, 2.667, 1.5, 3, 6};
const double VOWF[5][2] = {{700, 1100}, {500, 1800}, {300, 2300}, {450, 800}, {320, 900}};

// ---------------- the knobs ----------------
enum K {
    ap, bp, al_, bl, aoc, boc, ase, bse, afi, bfi, aun, bun, aud, bud, abl, bbl, awa, bwa, sl, soc, nl, fc, fr, fd, fk, fe,
    a1, d1, s1, r1, a2, d2, s2, r2, l1r, l2r, l1p, l2p, l1f, l2f, l1sm, l2sm, dd, dm, dn, cm, cr, cd, cf, wd, mb, gl, maxv, vol,
    m1, m2, m3, m4, a3, d3, s3, r3, a4, d4, s4, r4, mgt, mgs, fma, fmb, aw, bw, aph, bph, arn, brn, awm, bwm, sw, nt, fa, fb, fs, fn,
    fo, ft, l1s, l2s, l1i, l2i, l1y, l2y, l1m, l2m, mono, dt, mgl, mgy, mgi, og,
    dlm, dlt, dlf, dlc, dly, dli, dlp, rvm, rvs, rvd,
    // the casts: A's fifteen, then B's in the same order (cast() below counts on that)
    acn, acm, acs, acp, acl, acb, ace, aco, acj, acz, aca, acv, ack, acr, aci,
    bcn, bcm, bcs, bcp, bcl, bcb, bce, bco, bcj, bcz, bca, bcv, bck, bcr, bci,
    // 25 Dec 2026: the LFOs' form, their two tools with an amount each, Tone and its rate (1, then 2 in the same order), the
    // envelopes' loops, the filter's colour, unison in key
    l1d, l1t, l1ta, l1u, l1ua, l1h, l1q, l2d, l2t, l2ta, l2u, l2ua, l2h, l2q, e1m, e2m, e3m, e4m, elp, fcl, aks, akd, bks, bkd, NK
};
// gliding knobs (5 ms on every sample)
const int kSmooth[] = {ap, bp, al_, bl, afi, bfi, aud, bud, abl, bbl, awa, bwa, sl, nl, fc, fr, fd, fk, fe, s1, s2, s3, s4, l1sm, l2sm,
                       dd, dm, dn, cm, cd, cf, wd, mb, vol, m1, m2, m3, m4, fma, fmb, fa, fb, fs, fn, og, dlm, dlf, dlc, rvm, rvd,
                       acs, acp, acl, acv, bcs, bcp, bcl, bcv, l1d, l1ta, l1ua, l1q, l2d, l2ta, l2ua, l2q, fcl};
const std::vector<ParamInfo>& vnParams() {
    // order = enum K. main: acts on the default patch by itself (inst_check moves it alone)
    static const std::vector<ParamInfo> P = {
        {"ap", "A position", "x%", 0, 1, 0}, {"bp", "B position", "x%", 0, 1, 0, false}, {"al", "A level", "x%", 0, 1, .8}, {"bl", "B level", "x%", 0, 1, 0},
        {"aoc", "A octave", "", -3, 3, 0}, {"boc", "B octave", "", -3, 3, 0, false}, {"ase", "A semi", "st", -12, 12, 0}, {"bse", "B semi", "st", -12, 12, 0, false},
        {"afi", "A fine", "ct", -100, 100, 0}, {"bfi", "B fine", "ct", -100, 100, 0, false}, {"aun", "A unison", "", 1, 16, 1}, {"bun", "B unison", "", 1, 16, 1, false},
        {"aud", "A detune", "x%", 0, 1, .3, false}, {"bud", "B detune", "x%", 0, 1, .3, false}, {"abl", "A stereo", "x%", 0, 1, .6, false}, {"bbl", "B stereo", "x%", 0, 1, .6, false},
        {"awa", "A warp", "x%", 0, 1, 0, false}, {"bwa", "B warp", "x%", 0, 1, 0, false}, {"sl", "Sub", "x%", 0, 1, 0}, {"soc", "Sub octave", "", -3, 0, -1, false},
        {"nl", "Noise", "x%", 0, 1, 0}, {"fc", "Cutoff", "Hz", 20, 20000, 2000}, {"fr", "Reso", "x%", 0, 1, .2}, {"fd", "Drive", "x%", 0, 1, 0},
        {"fk", "Key track", "x%", 0, 1, 0}, {"fe", "Env amount", "x%", -1, 1, 0},
        {"a1", "Env 1 attack", "s", .001, 6, .003}, {"d1", "Env 1 decay", "s", .01, 8, .3}, {"s1", "Env 1 sustain", "x%", 0, 1, .8}, {"r1", "Env 1 release", "s", .005, 8, .15},
        {"a2", "Env 2 attack", "s", .001, 6, .003, false}, {"d2", "Env 2 decay", "s", .01, 8, .3, false}, {"s2", "Env 2 sustain", "x%", 0, 1, 0, false}, {"r2", "Env 2 release", "s", .005, 8, .2, false},
        {"l1r", "LFO 1 rate", "Hz", .05, 30, 2, false}, {"l2r", "LFO 2 rate", "Hz", .05, 30, 4, false}, {"l1p", "LFO 1 phase", "", 0, 360, 0, false}, {"l2p", "LFO 2 phase", "", 0, 360, 0, false},
        {"l1f", "LFO 1 fade in", "s", 0, 4, 0, false}, {"l2f", "LFO 2 fade in", "s", 0, 4, 0, false}, {"l1sm", "LFO 1 smooth", "x%", 0, 1, 0, false}, {"l2sm", "LFO 2 smooth", "x%", 0, 1, 0, false},
        {"dd", "Dist drive", "x%", 0, 1, .3, false}, {"dm", "Dist mix", "x%", 0, 1, 1, false}, {"dn", "Dist tone", "x%", .1, 1, 1, false},
        {"cm", "Chorus", "x%", 0, 1, 0}, {"cr", "Chorus rate", "Hz", .05, 4, .4, false}, {"cd", "Chorus depth", "x%", 0, 1, .5, false}, {"cf", "Chorus feedback", "x%", 0, .9, .3, false},
        {"wd", "Width", "x%", 0, 1.5, 1, false}, {"mb", "Mono bass", "Hz", 0, 300, 0, false}, {"gl", "Glide", "s", 0, 1, 0, false}, {"maxv", "Voices", "", 1, 16, 12},
        {"vol", "Volume", "x%", 0, 1, .5},
        {"m1", "Macro 1", "x%", 0, 1, 0, false}, {"m2", "Macro 2", "x%", 0, 1, 0, false}, {"m3", "Macro 3", "x%", 0, 1, 0, false}, {"m4", "Macro 4", "x%", 0, 1, 0, false},
        {"a3", "Env 3 attack", "s", .001, 6, .003, false}, {"d3", "Env 3 decay", "s", .01, 8, .3, false}, {"s3", "Env 3 sustain", "x%", 0, 1, 0, false}, {"r3", "Env 3 release", "s", .005, 8, .2, false},
        {"a4", "Env 4 attack", "s", .001, 6, .003, false}, {"d4", "Env 4 decay", "s", .01, 8, .3, false}, {"s4", "Env 4 sustain", "x%", 0, 1, 0, false}, {"r4", "Env 4 release", "s", .005, 8, .2, false},
        {"mgt", "MSEG length", "s", .05, 16, 1, false}, {"mgs", "MSEG loop from", "", 0, 14, 0, false}, {"fma", "FM from B", "x%", 0, 1, 0}, {"fmb", "FM from A", "x%", 0, 1, 0, false},
        {"aw", "A table", "", -8, 15, 0}, {"bw", "B table", "", -8, 15, 0, false}, {"aph", "A phase", "", 0, 360, 0, false}, {"bph", "B phase", "", 0, 360, 0, false},
        {"arn", "A random phase", "", 0, 1, 1, false}, {"brn", "B random phase", "", 0, 1, 1, false}, {"awm", "A warp mode", "", 0, 9, 0}, {"bwm", "B warp mode", "", 0, 9, 0, false},
        {"sw", "Sub wave", "", 0, 3, 0, false}, {"nt", "Noise type", "", 0, 2, 0, false},
        {"fa", "A to filter", "", 0, 1, 1}, {"fb", "B to filter", "", 0, 1, 1, false}, {"fs", "Sub to filter", "", 0, 1, 0, false}, {"fn", "Noise to filter", "", 0, 1, 1, false},
        {"fo", "Filter on", "", 0, 1, 1}, {"ft", "Filter type", "", 0, 10, 0},
        {"l1s", "LFO 1 shape", "", 0, 12, 0, false}, {"l2s", "LFO 2 shape", "", 0, 12, 0, false}, {"l1i", "LFO 1 sync", "", 0, 11, 3, false}, {"l2i", "LFO 2 sync", "", 0, 11, 2, false},
        {"l1y", "LFO 1 synced", "", 0, 1, 0, false}, {"l2y", "LFO 2 synced", "", 0, 1, 0, false}, {"l1m", "LFO 1 free", "", 0, 1, 0, false}, {"l2m", "LFO 2 free", "", 0, 1, 0, false},
        {"mono", "Mode", "", 0, 2, 0}, {"dt", "Distortion", "", 0, 6, 0}, {"mgl", "MSEG loop", "", 0, 1, 0, false}, {"mgy", "MSEG synced", "", 0, 1, 0, false},
        {"mgi", "MSEG sync", "", 0, 11, 2, false}, {"og", "Output", "dB", -24, 24, 0},
        // the echo and the room after the chorus (both silent and not computed at Mix 0, so older sounds are untouched)
        {"dlm", "Delay", "x%", 0, 1, 0, false}, {"dlt", "Delay time", "s", .01, 2, .3, false}, {"dlf", "Delay feedback", "x%", 0, .95, .35, false},
        {"dlc", "Delay tone", "x%", 0, 1, .6, false}, {"dly", "Delay synced", "", 0, 1, 1, false}, {"dli", "Delay sync", "", 0, 11, 7, false},
        {"dlp", "Delay ping-pong", "", 0, 1, 1, false},
        {"rvm", "Reverb", "x%", 0, 1, 0, false}, {"rvs", "Reverb size", "x%", 0, 1, .5, false}, {"rvd", "Reverb damping", "x%", 0, 1, .5, false},
        // a cast on A and on B: which one (0 none, under 0 one of Fortuan's own), Through or Hold, how fast it travels, how much of its curves, its loop
        // (0 off, 1 forward, 2 back and forth), its attack (follows the keys or not, before the body or over it)
        {"acn", "A cast", "", -1e6, 1e12, 0, false}, {"acm", "A cast hold", "", 0, 1, 0, false}, {"acs", "A cast speed", "x", .1, 4, 1, false}, {"acp", "A cast pitch curve", "x%", -1, 2, 1, false},
        {"acl", "A cast level curve", "x%", 0, 1, 1, false}, {"acb", "A cast start", "x%", 0, 1, 0, false}, {"ace", "A cast end", "x%", 0, 1, 1, false}, {"aco", "A cast loop", "", 0, 2, 0, false},
        {"acj", "A cast loop start", "x%", 0, 1, .45, false}, {"acz", "A cast loop size", "x%", 0, 1, .3, false}, {"aca", "A cast attack", "", 0, 1, 1, false}, {"acv", "A cast attack level", "x%", 0, 2, 1, false},
        {"ack", "A cast attack on keys", "", 0, 1, 1, false}, {"acr", "A cast attack over body", "", 0, 1, 0, false}, {"aci", "A cast steps", "", 0, 1, 0, false},
        {"bcn", "B cast", "", -1e6, 1e12, 0, false}, {"bcm", "B cast hold", "", 0, 1, 0, false}, {"bcs", "B cast speed", "x", .1, 4, 1, false}, {"bcp", "B cast pitch curve", "x%", -1, 2, 1, false},
        {"bcl", "B cast level curve", "x%", 0, 1, 1, false}, {"bcb", "B cast start", "x%", 0, 1, 0, false}, {"bce", "B cast end", "x%", 0, 1, 1, false}, {"bco", "B cast loop", "", 0, 2, 0, false},
        {"bcj", "B cast loop start", "x%", 0, 1, .45, false}, {"bcz", "B cast loop size", "x%", 0, 1, .3, false}, {"bca", "B cast attack", "", 0, 1, 1, false}, {"bcv", "B cast attack level", "x%", 0, 2, 1, false},
        {"bck", "B cast attack on keys", "", 0, 1, 1, false}, {"bcr", "B cast attack over body", "", 0, 1, 0, false}, {"bci", "B cast steps", "", 0, 1, 0, false},
        {"l1d", "LFO 1 form", "x%", 0, 1, .5, false}, {"l1t", "LFO 1 tool 1", "", 0, 10, 0, false}, {"l1ta", "LFO 1 tool 1 amount", "x%", 0, 1, .5, false},
        {"l1u", "LFO 1 tool 2", "", 0, 10, 0, false}, {"l1ua", "LFO 1 tool 2 amount", "x%", 0, 1, .5, false}, {"l1h", "LFO 1 tone", "", 0, 1, 0, false}, {"l1q", "LFO 1 tone rate", "Hz", 20, 200, 60, false},
        {"l2d", "LFO 2 form", "x%", 0, 1, .5, false}, {"l2t", "LFO 2 tool 1", "", 0, 10, 0, false}, {"l2ta", "LFO 2 tool 1 amount", "x%", 0, 1, .5, false},
        {"l2u", "LFO 2 tool 2", "", 0, 10, 0, false}, {"l2ua", "LFO 2 tool 2 amount", "x%", 0, 1, .5, false}, {"l2h", "LFO 2 tone", "", 0, 1, 0, false}, {"l2q", "LFO 2 tone rate", "Hz", 20, 200, 90, false},
        // 0 once, 1 attack and decay again and again, 2 the same down to nothing; elp 0: as long as the two are, else a length of the song
        {"e1m", "Env 1 loop", "", 0, 2, 0}, {"e2m", "Env 2 loop", "", 0, 2, 0, false}, {"e3m", "Env 3 loop", "", 0, 2, 0, false}, {"e4m", "Env 4 loop", "", 0, 2, 0, false},
        {"elp", "Env loop length", "", 0, 12, 0, false}, {"fcl", "Filter colour", "x%", 0, 1, 0, false},
        // notes of the key between two unison voices (0: only the detune), and which way they go: around the note, up, down
        {"aks", "A unison steps", "", 0, 7, 0, false}, {"akd", "A unison way", "", 0, 2, 0, false}, {"bks", "B unison steps", "", 0, 7, 0, false}, {"bkd", "B unison way", "", 0, 2, 0, false}};
    return P;
}
const std::map<std::string, int>& keyIndex() {
    static std::map<std::string, int> m;
    static std::once_flag once;
    std::call_once(once, [] { const auto& P = vnParams(); for (size_t i = 0; i < P.size(); i++) m[P[i].key] = (int)i; });
    return m;
}
}  // namespace

class Ballistic : public Instrument {
public:
    bool restsExact() const override { return false; }   // its clocks run on while it is silent
    Ballistic() {
        tables(); keyIndex(); dsp::SoftEdge::get();
        static_assert(NK == 164, "the knob list and enum K must match");
        comb_.reset((float*)std::calloc((size_t)kAll * 4096, sizeof(float)));   // untouched until a note plays there
        if (!comb_) std::abort();   // (no exceptions in the web build)
        pool_.reset(new V[kAll]);
        for (int i = 0; i < kAll; i++) { pool_[i].cbL = comb_.get() + (size_t)i * 4096; pool_[i].cbR = pool_[i].cbL + 2048; }
        for (int i = 0; i < NK; i++) { tgt_[i] = cur_[i] = vnParams()[i].def; isSm_[i] = false; }
        for (int k : kSmooth) isSm_[k] = true;
        tgt_[fc] = cur_[fc] = std::log(2000.0); tgt_[og] = cur_[og] = 1;
        clearMatrix();
        const double mg0[12] = {0, 0, 0, .08, 1, 0, .5, .35, 0, 1, 0, 0};
        std::memcpy(mg_, mg0, sizeof mg0); mgN_ = 4;
    }
    const std::vector<ParamInfo>& params() const override { return vnParams(); }
    void setJson(const JValue& o) override {
        // the matrix (16 slots: ms source, mt target, ma amount) and the MSEG's points [t, v, curve]
        const JValue &S = o["ms"], &T = o["mt"], &A = o["ma"], &G = o["mg"];
        if (S.t == JValue::Array || T.t == JValue::Array || A.t == JValue::Array) {
            for (int k = 0; k < 16; k++) {
                ms_[k] = S.t == JValue::Array && k < (int)S.a.size() ? (int)S.a[k].num(0) : 0;
                mt_[k] = T.t == JValue::Array && k < (int)T.a.size() ? (int)T.a[k].num(0) : 0;
                ma_[k] = A.t == JValue::Array && k < (int)A.a.size() ? A.a[k].num(0) : 0;
            }
            buildMatrix();
        }
        if (G.t == JValue::Array && G.a.size() >= 6) {
            mgN_ = (int)std::min<size_t>(G.a.size() / 3, kMg);
            for (int i = 0; i < mgN_ * 3; i++) mg_[i] = G.a[i].num(0);
        }
        // task NI run 5: A and B tables 16 and up are the project's own (S.wtu), sent by the page as "_wtua"/"_wtub"
        auto user = [&](const char* key, const char* rec, std::shared_ptr<const std::vector<float>>& dst) {
            const double w = o[key].num(-1); const JValue& R = o[rec];
            std::shared_ptr<const std::vector<float>> t;
            if (w >= 16 && R.t == JValue::Object && (long long)R["k"].num(-1) == (long long)w - 16) t = userTable(R);
            std::atomic_store(&dst, t);
        };
        user("aw", "_wtua", uA_); user("bw", "_wtub", uB_);
        // the casts; the one before stays held here until the next change, so the audio thread never frees one
        for (int c = 0; c < 2; c++) {
            const JValue& R = o[c ? "_castb" : "_casta"]; const double k = o[c ? "bcn" : "acn"].num(0);
            CastPtr t;
            if (k != 0 && R.t == JValue::Object && R["k"].num(0) == k) t = readCast(R, sr_);
            castNow_[c].swap(castWas_[c]); castNow_[c] = t;
            std::atomic_store(&cast_[c], t);
        }
        Params q; q.v = o; notes_.read(q);   // the notes the unison steps on
        inJson_ = true;
        Instrument::setJson(o);
        inJson_ = false;
    }

    void songBeat(double beat, double bpf, bool) override { beat_ = beat; bpf_ = bpf; at_ = 0; }
    void prepare(double sampleRate) override {   // the echo's and the room's lines, made off the audio thread
        dN_ = (int)(2.05 * sampleRate) + 8; dbL_.assign((size_t)dN_, 0.f); dbR_.assign((size_t)dN_, 0.f);
        room_.prepare(sampleRate, .102, .016); rSize_ = rDamp_ = -1;
        for (int c = 0; c < 2; c++) if (castNow_[c] && castNow_[c]->rate != sampleRate) {   // its attack at the new rate
            auto t = std::make_shared<Cast>(*castNow_[c]);
            t->setRate(sampleRate);
            castNow_[c].swap(castWas_[c]); castNow_[c] = t;
            std::atomic_store(&cast_[c], CastPtr(t));
        }
        Instrument::prepare(sampleRate);
    }

protected:
    static constexpr int kPool = 40, kStack = 8, kAll = kPool + 16 * kStack, kMg = 48;   // whole notes, then the copies of stacks
    // one slot of the matrix as a number of its own: "ms3" its source, "mt3" its target, "ma3" its amount. The app
    // writes these; where a song holds both, they win over the lists (setJson reads the lists first).
    void setExtra(const std::string& key, double v) override {
        if (key.size() < 3 || key.size() > 4 || key[0] != 'm' || (key[1] != 's' && key[1] != 't' && key[1] != 'a')) return;
        int k = 0;
        for (size_t i = 2; i < key.size(); i++) { if (key[i] < '0' || key[i] > '9') return; k = k * 10 + (key[i] - '0'); }
        if (k > 15) return;
        if (key[1] == 's') ms_[k] = (int)v; else if (key[1] == 't') mt_[k] = (int)v; else ma_[k] = std::max(-1.0, std::min(1.0, v));
        buildMatrix();
    }
    // the user's own tables on A and B (null: the built-in table aw/bw); a live change of the table knob drops them
    std::shared_ptr<const std::vector<float>> uA_, uB_, uAp_, uBp_; bool inJson_ = false;   // uAp_/uBp_: this block's (audio thread)
    CastPtr cast_[2], castP_[2], castNow_[2], castWas_[2];   // A's and B's cast: handed over, this block's, held by the control side
    struct CV {   // a voice's way through one oscillator's cast
        const Cast* of = nullptr;
        al::dsp::CastTravel go; int i = 0; double place = 0, st = 0, lev = 0, gain = 0, t = 0;   // the cycle before the place, the curves there
        size_t o0 = 0, o1 = 0; double ff = 0;                          // what the table read takes
        size_t w0 = 0, w1 = 0; double wf = 0, was = 0;                 // what it took before a jump, and how much of it is still heard
        bool jump = false, att = false, after = false; double ap = 0, as = 1, ag = 0, agT = 0;   // the attack: it runs, the body waits for it, where, how fast, how loud
    };
    struct Stand { int n = 0, from = 0, to = 0; double det = 0, wide = 0, level = 0, off[16]; };   // what one oscillator's unison was last worked out for
    struct V {
        bool on = false; int note = 60; double vel = 1; long age = 0;
        bool rel = false, fast = false; int es1 = 0, es2 = 0, es3 = 0, es4 = 0; double e1 = 0, e2 = 0, e3 = 0, e4 = 0;
        int mgi = 0; double ac = 0, fmA = 0, fmB = 0, fq = 60; KeyPath kp{}; unsigned cn = 0;
        double pa[16], pb[16], ps = 0, ia[16], ib[16], gaT[32], gbT[32], ga[32], gb[32]; bool first = true;
        Os os[2]; double s[8]; float *cbL = nullptr, *cbR = nullptr; int cw = 0;
        double lp1 = 0, lp2 = 0, sh1 = 0, sh2 = 0, lv1 = 0, lv2 = 0;
        double c1 = 1, c2 = 0, c3 = 0, rv = 0;
        double posA = 0, posB = 0; int mipA = 0, mipB = 0; double lvA = 0, lvB = 0, lvS = 0, lvN = 0, amp = 1, pnL = 1, pnR = 1, wa = 0, wb = 0, isub = 0;
        double g = .1, H = .1, H4 = 0, k4 = 0, k = 1, a1 = 1, a2 = 0, a3 = 0, cd = 100, res = 0, drv = 1, kk = 1, g1 = .1, g2 = .1, b1 = 1, b2 = 1;
        int aun = 1, bun = 1;
        CV cv[2]; Stand sa, sb;
        // 25 Dec 2026
        int uk = 0, un = 1, made = 1; unsigned id = 0; bool stack = false; double sp = 0, spT = 0, share = 1, shareT = 1, loud = 1;   // which copy of how many, its note, its value of Spread, its part of what all copies play, and how much louder it runs through the filter's drive, so that it bends the sound as the whole note would
        int a0 = 0, b0 = 0, ma = 0, mb = 0;    // the unison voices it plays, and the one that bends the other oscillator
        double xf = 1, xfT = 1;                                // a note that turns into a stack: one fades out as the other fades in
        long long k1 = 0, k2 = 0; shop::Run run[2]; double x1 = 1, x2 = 1;   // the LFOs' turns, tools, and what the matrix does to their speed
        double lc[4] = {0, 0, 0, 0};                           // the envelopes' loops: samples since the last start
        double fA = 440, fB = 440, st0A = 0, st0B = 0, cA = 1, cB = 1; double qA = 1, qB = 1; bool lvD = false;   // what a fast LFO's own steps start from
        double ksA[16], ksB[16]; int kaN = -1, kbN = -1; ptrdiff_t dA[16], dB[16];   // unison in key: semitones, and the table's level for each
        double pf[2][6], pz[6] = {0}, pk = 0, cl[2] = {0, 0}, cc = 1, hc = 0, hr = 1, hq = 256; float lx[2] = {0, 0}; dsp::SoftHold hold[2];   // phaser, comb's damping, crusher
    };

    struct Voices { V *b, *e; V* begin() const { return b; } V* end() const { return e; } };
    Voices all() { return {pool_.get(), pool_.get() + kAll}; }
    void reset() override {
        for (V& v : all()) v.on = false;
        idn_ = 0; beat_ = 0; at_ = 0;
        last_ = 60; seed_ = 12345; t_ = 0;
        std::memset(nz_, 0, sizeof nz_); hd_ = 0;
        ol_.init(); or_.init(); dl_ = dr_ = sl_ = 0;
        std::memset(cl_, 0, sizeof cl_); std::memset(cr_, 0, sizeof cr_); cw_ = 0; cph_ = 0; hl_ = hr_ = 0;
        clearSpace();
        smC_ = std::exp(-1.0 / (.005 * sr_)); gC_ = 1 - std::exp(-1.0 / (.002 * sr_)); cFast_ = 1 - std::exp(-3 / (.006 * sr_)); wasC_ = 1 / (.003 * sr_); xfC_ = 1 / (.01 * sr_); kc_ = std::exp(-8 / (.003 * sr_));
        pitchModReset();
        settle();
    }
    void settle() override { for (int k : kSmooth) cur_[k] = tgt_[k]; }
    void changed(const std::string& key) override {
        if (!inJson_ && key == "aw") std::atomic_store(&uA_, std::shared_ptr<const std::vector<float>>());
        if (!inJson_ && key == "bw") std::atomic_store(&uB_, std::shared_ptr<const std::vector<float>>());
        if (!inJson_ && (key == "acn" || key == "bcn")) std::atomic_store(&cast_[key == "bcn"], CastPtr());
        auto it = keyIndex().find(key);
        if (it == keyIndex().end()) return;
        const int i = it->second;
        double x = get(key);
        if (i == fc) x = std::log(x);
        else if (i == og) x = std::pow(10.0, x / 20);
        tgt_[i] = x;
        if (!isSm_[i]) cur_[i] = x;
    }
    void onNoteOn(int pitch, double vel) override { start(pitch, std::max(0.0, std::min(1.2, vel))); }
    void onNoteOff(int pitch) override { for (V& v : all()) if (v.on && !v.rel && v.note == pitch) v.rel = true; }
    void onAllOff() override { for (V& v : all()) if (v.on) { v.rel = true; v.fast = true; } }

    void renderSpan(float* L, float* R, int n) override {
        uAp_ = std::atomic_load(&uA_); uBp_ = std::atomic_load(&uB_);
        castP_[0] = std::atomic_load(&cast_[0]); castP_[1] = std::atomic_load(&cast_[1]);
        for (int at = 0; at < n; at += kChunk) {   // the room works on pieces, all the rest sample by sample
            const int m = std::min((int)kChunk, n - at);
            double l[kChunk], r[kChunk], wdv[kChunk], mbv[kChunk], g[kChunk], rm[kChunk];
            stacks();
            V* on[kAll]; int nOn = 0; for (V& v : all()) if (v.on) on[nOn++] = &v;
            bool room = false;
            for (int i = 0; i < m; i++) {
                for (int k : kSmooth) { const double d = cur_[k] - tgt_[k]; cur_[k] = std::fabs(d) < 1e-12 ? tgt_[k] : tgt_[k] + d * smC_; }
                pm_ = pitchMod(sr_);
                if (nOn) speeds();
                l[i] = r[i] = 0;
                for (int k = 0; k < nOn; k++) if (on[k]->on) runSample(*on[k], l[i], r[i]);
                at_++;
                fx(l[i], r[i]);
                wdv[i] = P(wd); mbv[i] = P(mb); g[i] = P(vol) * 2 * 1.4142135623730951 /* the page's x sqrt 2 */ * P(og);
                rm[i] = P(rvm); if (rm[i] > 1e-6 || tgt_[rvm] > 0) room = true;
                t_++;
            }
            if (room) addRoom(l, r, rm, m); else { room_.rest(); rIn_ = 0; }
            for (int i = 0; i < m; i++) {
                out(l[i], r[i], wdv[i], mbv[i], g[i]);
                L[at + i] = (float)l[i]; R[at + i] = (float)r[i];
            }
        }
        // tiny numbers once the sound has died (Intel and AMD slow down on them)
        ol_.fl(); or_.fl(); dl_ = dsp::flush(dl_); dr_ = dsp::flush(dr_); sl_ = dsp::flush(sl_); hl_ = dsp::flush(hl_); hr_ = dsp::flush(hr_); hd_ = dsp::flush(hd_);
        for (double& z : nz_) z = dsp::flush(z);
    }

private:
    double P(int k) const { return cur_[k]; }
    int Pi(int k) const { return (int)cur_[k]; }
    double rnd() { uint32_t s = seed_; s ^= s << 13; s ^= s >> 17; s ^= s << 5; seed_ = s; return s / 4294967296.0; }
    double lr(int n) const {
        if (Pi(n == 1 ? l1h : l2h)) return P(n == 1 ? l1q : l2q);   // Tone
        const bool sy = Pi(n == 1 ? l1y : l2y) != 0;
        if (sy) return (bpm_ / 60) * SYN[std::max(0, std::min(11, Pi(n == 1 ? l1i : l2i)))];
        return P(n == 1 ? l1r : l2r);
    }
    void clearMatrix() { for (int k = 0; k < 16; k++) { ms_[k] = mt_[k] = 0; ma_[k] = 0; } buildMatrix(); }
    void buildMatrix() {
        nmx_ = 0; int u = 0; unsigned t1 = 0, t2 = 0;
        for (int k = 0; k < 16; k++) {
            if (ms_[k] < 1 || ms_[k] > 21 || mt_[k] < 1 || mt_[k] > 25 || ma_[k] == 0) continue;
            mx_[nmx_][0] = ms_[k]; mx_[nmx_][1] = mt_[k]; mxa_[nmx_] = ma_[k]; nmx_++;
            if (ms_[k] == 11) u |= 1; else if (ms_[k] == 12) u |= 2; else if (ms_[k] == 13) u |= 4; else if (ms_[k] == 21) u |= 16; else if (ms_[k] > 14) u |= 8;
            if (ms_[k] == 1) t1 |= 1u << mt_[k]; else if (ms_[k] == 2) t2 |= 1u << mt_[k];
            if (mt_[k] == 23) u |= 32; else if (mt_[k] == 24) u |= 64;
        }
        us_ = u; to1_ = t1; to2_ = t2;
    }
    const float* tab(int w) const { return tables()[tabIndex(w)].data(); }

    V* freeVoice(bool stack = false) {
        V *b = pool_.get() + (stack ? kPool : 0), *e = pool_.get() + (stack ? kAll : kPool);
        for (V* v = b; v < e; v++) if (!v->on) return v;
        V* q = nullptr;   // the pool is full (40 notes ringing out): the quietest released one makes room
        for (V* v = b; v < e; v++) if (v->rel && (!q || v->e1 < q->e1)) q = v;
        if (!q) for (V* v = b; v < e; v++) if (!q || v->age > q->age) q = v;
        return q;
    }
    void start(int note, double vel) {
        const int mono_ = Pi(mono);
        if (mono_) {
            V* cur = nullptr;
            for (V& v : all()) if (v.on && !v.rel && v.xfT > 0 && (!cur || v.age < cur->age)) cur = &v;
            if (mono_ == 2 && cur) { const unsigned id = cur->id; for (V& v : all()) if (v.on && v.id == id) { v.note = note; v.vel = vel; } last_ = note; return; }
            for (V& v : all()) if (v.on && !v.rel) { v.rel = true; v.fast = true; }
        }
        const int mv = std::max(1, Pi(maxv));
        int act = 0; V* oldest = nullptr;
        for (V& v : all()) if (v.on && !v.fast && v.uk == 0 && v.xfT > 0) { act++; if (!oldest || v.age > oldest->age) oldest = &v; }
        if (act >= mv && oldest) { const unsigned id = oldest->id; for (V& v : all()) if (v.on && v.id == id) { v.rel = true; v.fast = true; } }
        idn_++;
        const int C = copies();
        for (int c = 0; c < C; c++) {
            V& v = *freeVoice(C > 1);
            begin(v, note, vel);
            v.uk = c; v.un = v.made = C; v.stack = C > 1; v.share = v.shareT = 1.0 / C; v.loud = std::sqrt((double)C); v.sp = v.spT = spreadOf(c, C, note);
            if (v.stack) { v.sh1 = shop::toss(v.id * 2, 0); v.sh2 = shop::toss(v.id * 2 + 1, 0); }   // Sample and hold is the same for all copies while their speed is
        }
        last_ = note;
    }
    // how many copies a note is made of: one, unless the matrix gives the unison voices something of their own
    int copies() const { return us_ & 16 ? std::max(1, std::min((int)kStack, std::max(Pi(aun), Pi(bun)))) : 1; }
    static double spreadOf(int c, int n, int note) { return n > 1 ? (c < n ? c / (double)(n - 1) * 2 - 1 : 1) : fr1(note * .6180339887498949) * 2 - 1; }
    void begin(V& v, int note, double vel) {
        const int mono_ = Pi(mono);
        v.on = true; v.note = note; v.vel = vel; v.age = 0; v.rel = v.fast = false;
        v.es1 = v.es2 = v.es3 = v.es4 = 0; v.e1 = v.e2 = v.e3 = v.e4 = 0; v.mgi = 0; v.ac = 0; v.fmA = v.fmB = 0; v.cn = 0;
        v.fq = (mono_ && P(gl) > 0) ? last_ : note; v.ps = 0; v.first = true; v.cv[0] = v.cv[1] = CV();
        v.os[0].init(); v.os[1].init(); std::memset(v.s, 0, sizeof v.s); std::memset(v.cbL, 0, 2048 * sizeof(float)); std::memset(v.cbR, 0, 2048 * sizeof(float)); v.cw = 0;
        const double T = (double)t_ / sr_;
        v.lp1 = Pi(l1m) ? fr1(T * lr(1)) : P(l1p) / 360; v.lp2 = Pi(l2m) ? fr1(T * lr(2)) : P(l2p) / 360;
        v.k1 = Pi(l1m) ? (long long)std::floor(T * lr(1)) : 0; v.k2 = Pi(l2m) ? (long long)std::floor(T * lr(2)) : 0;
        v.sh1 = rnd() * 2 - 1; v.sh2 = rnd() * 2 - 1; v.lv1 = v.lv2 = 0;
        v.rv = rr((uint32_t)(t_ * 2654435761u) + (uint32_t)note * 40503u) * 2 - 1;   // the matrix source Random: one value a note (it takes nothing from rnd(), so older sounds start as before)
        for (int k = 0; k < 16; k++) {
            v.pa[k] = Pi(arn) ? rnd() : fr1(P(aph) / 360 + (k ? rnd() : 0));
            v.pb[k] = Pi(brn) ? rnd() : fr1(P(bph) / 360 + (k ? rnd() : 0));
        }
        for (int k = 0; k < 32; k++) v.ga[k] = v.gb[k] = v.gaT[k] = v.gbT[k] = 0;
        for (int k = 0; k < 16; k++) v.ia[k] = v.ib[k] = 0;
        v.aun = v.bun = 1; v.sa.n = v.sb.n = 0;
        v.id = idn_; v.xf = v.xfT = 1; v.run[0].reset(); v.run[1].reset(); v.x1 = v.x2 = 1; for (double& c : v.lc) c = 0;
        v.lvD = false; v.kaN = v.kbN = -1; std::memset(v.dA, 0, sizeof v.dA); std::memset(v.dB, 0, sizeof v.dB);
        std::memset(v.pf, 0, sizeof v.pf); v.cl[0] = v.cl[1] = 0; v.hc = 0; v.hold[0].reset(); v.hold[1].reset(); v.lx[0] = v.lx[1] = 0;
    }
    // a copy of a sounding voice in another place; the comb's lines are its own
    void clone(V& to, const V& from) { float *l = to.cbL, *r = to.cbR; std::memcpy(l, from.cbL, 2048 * sizeof(float)); std::memcpy(r, from.cbR, 2048 * sizeof(float)); to = from; to.cbL = l; to.cbR = r; }
    static void range(int c, int C, int N, int& lo, int& hi) { if (c < C) { lo = c * N / C; hi = (c + 1) * N / C; } else lo = hi = 0; }
    // Spread got its first link, or Unison was turned, while notes sound: whole notes become stacks (the two cross over in
    // 10 ms), stacks get the copies they need
    void stacks() {
        if (!(us_ & 16)) return;
        const int C = copies(), nA = std::max(1, std::min(16, Pi(aun))), nB = std::max(1, std::min(16, Pi(bun)));
        for (int i = 0; C > 1 && i < kPool; i++) {
            V& o = pool_[i];
            if (!o.on || o.fast || o.xfT <= 0) continue;
            for (int c = 0; c < C; c++) {
                V& v = *freeVoice(true);
                clone(v, o);
                v.uk = c; v.un = v.made = C; v.stack = true; v.share = v.shareT = 1.0 / C; v.loud = std::sqrt((double)C); v.spT = spreadOf(c, C, v.note); v.sp = 0; v.xf = 0; v.xfT = 1;
                part(v, 1 / v.loud); keep(v, C, nA, nB);
            }
            o.xfT = 0;
        }
        for (int i = kPool; i < kAll; i++) {
            V& o = pool_[i];
            if (!o.on || o.uk || o.un == C) continue;
            for (int c = o.made; c < C; c++) { V& v = *freeVoice(true); clone(v, o); v.uk = c; v.share = 0; v.a0 = v.b0 = 16; v.aun = v.bun = 0; part(v, 0); std::memset(v.ga, 0, sizeof v.ga); std::memset(v.gb, 0, sizeof v.gb); }
            const int made = std::max(o.made, C); const unsigned id = o.id;
            for (int k = kPool; k < kAll; k++) { V& v = pool_[k]; if (v.on && v.id == id) { v.un = C; v.made = made; v.shareT = v.uk < C ? 1.0 / C : 0; v.spT = spreadOf(v.uk, C, v.note); } }
        }
    }
    static void part(V& v, double k) {   // what still rings in the filters, shared out
        for (double& x : v.s) x *= k;
        for (auto& c : v.pf) for (double& x : c) x *= k;
        for (double& x : v.cl) x *= k;
        for (int i = 0; i < 2048; i++) { v.cbL[i] *= (float)k; v.cbR[i] *= (float)k; }
    }
    static void keep(V& v, int C, int nA, int nB) {   // only the unison voices that are its own
        int lo, hi;
        range(v.uk, C, nA, lo, hi); v.a0 = hi > lo ? lo : 16; v.aun = hi; for (int k = 0; k < 16; k++) if (k < lo || k >= hi) v.ga[k * 2] = v.ga[k * 2 + 1] = 0;
        range(v.uk, C, nB, lo, hi); v.b0 = hi > lo ? lo : 16; v.bun = hi; for (int k = 0; k < 16; k++) if (k < lo || k >= hi) v.gb[k * 2] = v.gb[k * 2 + 1] = 0;
    }
    double lfo(int sh, double p, double s, long long turn = 0, double form = .5, unsigned seed = 0) const {
        if (sh > 7) return shop::shape(sh - 8, p, turn, form, seed);
        switch (sh) {
            case 1: return p < .5 ? 4 * p - 1 : 3 - 4 * p;
            case 2: return 2 * p - 1;
            case 3: return 1 - 2 * p;
            case 4: return p < .5 ? 1 : -1;
            case 5: return s;
            case 6: return std::exp(-5 * p) * 2 - 1;
            case 7: return std::fabs(std::sin(PI * p)) * 2 - 1;
            default: return std::sin(TWO * p);
        }
    }
    static double warp(int m, double a, double ph, double fm) {
        switch (m) {
            case 1: return ph + fm * a * 3;
            case 2: { const double q = ph * (1 + a * 7); return q - std::floor(q); }
            case 3: return std::pow(ph, 1 + a * 3);
            case 4: return 1 - std::pow(1 - ph, 1 + a * 3);
            case 5: { const double w = .5 - a * .45; return ph < w ? ph * .5 / w : .5 + (ph - w) * .5 / (1 - w); }
            case 6: { const double k = 1 + a * 3; return ph < .5 ? .5 * std::pow(ph * 2, k) : 1 - .5 * std::pow((1 - ph) * 2, 1 / k); }
            case 8: { const double q = ph * (1 + a); return q <= 1 ? q : 2 - q; }
            case 9: { const double n = std::max(2.0, std::round(64 - a * 60)); return std::floor(ph * n) / n; }
            default: return ph;
        }
    }
    static double cu(const float* t, size_t o, int i, double x) {   // SND-10a: cubic read
        const double a = t[o + ((i + 2047) & 2047)], b = t[o + i], c = t[o + i + 1], d = t[o + ((i + 2) & 2047)];
        return b + .5 * x * (c - a + x * (2 * a - 5 * b + 4 * c - d + x * (3 * (b - c) + d - a)));
    }
    int mip(double f) const {
        const double allow = std::max(8.0, std::floor(.46 * sr_ / std::max(20.0, f)));
        int m = 0;
        while (m < NM - 1 && (1024 >> m) > allow) m++;
        return m;
    }
    double mgv(V& v) {
        const double* g = mg_; const int n = mgN_;
        if (n < 2) return 0;
        const double len = Pi(mgy) ? 60 / (std::max(20.0, bpm_) * SYN[std::max(0, std::min(11, Pi(mgi)))]) : std::max(.01, P(mgt));
        double t = v.age / sr_ / len;
        if (t >= 1) {
            if (Pi(mgl)) {
                const double s0 = g[std::min(n - 2, std::max(0, Pi(mgs))) * 3], sp = 1 - s0;
                if (sp > .001) { const double w = (t - s0) / sp; t = s0 + (w - std::floor(w)) * sp; } else t = 1;
            } else t = 1;
        }
        int i = v.mgi;
        if (i > n - 2 || g[i * 3] > t) i = 0;
        while (i < n - 2 && g[(i + 1) * 3] <= t) i++;
        v.mgi = i;
        const double t0 = g[i * 3], t1 = g[i * 3 + 3], y0 = g[i * 3 + 1], y1 = g[i * 3 + 4], c = g[i * 3 + 2], d = t1 - t0;
        double u = d > 1e-9 ? (t - t0) / d : 1;
        u = std::max(0.0, std::min(1.0, u));
        u = u * (1 + c * (1 - u));
        return y0 + (y1 - y0) * u;
    }
    static double env(int& st, double& e, bool rel, double ca, double cdk, double sus, double crk) {
        if (!rel) { if (st == 0) { e += ca; if (e >= 1) { e = 1; st = 1; } } else e += (sus - e) * cdk; }
        else e -= e * crk;
        return e;
    }
    // tanh within 0.0001, ten times as quick: for stacks, which run eight filters a note (many)
    static double soft(double x) { x = std::max(-4.97, std::min(4.97, x)); const double q = x * x; return x * (135135 + q * (17325 + q * (378 + q))) / (135135 + q * (62370 + q * (3150 + q * 28))); }
    // the ladder at 2x (the app's lad())
    static double lad(double* s, double x, double G, double G4, double k4, double d, bool many) {
        const double S = (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]) / (1 + G);
        const double in = (x * d - k4 * S) / (1 + k4 * G4); double y = many ? soft(in) : std::tanh(in);
        for (int st = 0; st < 4; st++) { const double vv = (y - s[st]) * G; y = vv + s[st]; s[st] = y + vv; }
        return y;
    }
    static double sd(Os& q, double x, double d, bool many) { q.up(x); if (many) return q.down(soft(q.o0 * d), soft(q.o1 * d)); return q.down(std::tanh(q.o0 * d), std::tanh(q.o1 * d)); }

    // every 8 samples, for oscillator c with a cast: where it is in the sound, the two cycles around that, the curves there.
    // mv: the matrix on Position, ms: on Speed (1 = two octaves), attSt: the attack's distance from its own note.
    void cast(V& v, int c, const Cast& C, double mv, double ms, double attSt) {
        CV& s = v.cv[c]; const int b = c * (bcn - acn); const double sr = sr_;
        const bool begins = !s.of;
        if (begins) {
            const bool a = v.first && !C.att.empty() && Pi(aca + b) != 0;
            s = CV(); s.att = a; s.after = a && Pi(acr + b) == 0;
            s.go.begin(s.after ? std::max(P(acb + b), C.ateSec / C.len) : P(acb + b));
        } else if (s.of != &C) s.att = s.after = false;   // another cast under a held note: it goes on from the same place
        s.of = &C;
        // the attack; the body waits until it has reached its end, then fades in under it
        s.as = Pi(ack + b) ? std::exp2(attSt / 12) * pm_ : 1;
        s.agT = P(acv + b);
        double in;
        bool runs = true;
        if (s.after) {
            const double x = (s.ap - C.ate) / std::max(1.0, C.atx);
            runs = x > 0; in = x <= 0 ? 0 : x >= 1 ? 1 : .5 - .5 * std::cos(PI * x);
            if (x >= 1) s.after = false;
            if (!s.att && x < 1) s.ap += 8 * s.as;         // the sample is shorter than its times say
        } else { s.t += 8; in = std::min(1.0, s.t / (.002 * sr)); }
        if (in >= 1) s.t = sr;
        bool jumped = false;
        if (Pi(acm + b)) s.place = std::max(0.0, std::min(1.0, P(c ? bp : ap) + mv));
        else {
            s.place = s.go.u;
            if (runs) jumped = s.go.step(8 * P(acs + b) * std::exp2(2 * ms) / (C.len * sr), P(ace + b), Pi(aco + b), P(acj + b), P(acz + b));
        }
        const bool steps = Pi(aci + b) != 0;
        int i = std::min(s.i, C.n - 1);
        if (begins || !steps || s.was <= 0) {                // in steps the next one waits until the last has crossed over
            while (i + 1 < C.n && C.pos[(size_t)i + 1] <= s.place) i++;
            while (i > 0 && C.pos[(size_t)i] > s.place) i--;
        }
        const int j = std::min(C.n - 1, i + 1), mp = c ? v.mipB : v.mipA;
        const double d = C.pos[(size_t)j] - C.pos[(size_t)i], x = steps || d <= 0 ? 0 : std::max(0.0, std::min(1.0, (s.place - C.pos[(size_t)i]) / d));
        if (!begins && s.was <= 0 && (s.jump || (steps && i != s.i))) { s.w0 = s.o0; s.w1 = s.o1; s.wf = s.ff; s.was = 1; }   // 3 ms from one to the other
        s.jump = jumped; s.i = i; s.ff = x;
        s.o0 = (size_t)(i * NM + mp) * TW; s.o1 = (size_t)(j * NM + mp) * TW;
        s.st = Cast::at(C.pitch, s.place); const double oct = Cast::at(C.level, s.place);
        s.lev = std::exp2(oct); s.gain = in * std::exp2(oct * P(acl + b));
    }
    // the attack's next sample
    double attack(CV& s, const Cast& C) {
        s.ag += (s.agT - s.ag) * gC_;
        const size_t i = (size_t)s.ap;
        if (i + 5 > C.att.size()) { s.att = false; return 0; }
        const float* x = &C.att[i + 1]; const double f = s.ap - (double)i;   // x[1] is the attack's sample i
        s.ap += s.as;
        return s.ag * (x[1] + .5 * f * (x[2] - x[0] + f * (2 * x[0] - 5 * x[1] + 4 * x[2] - x[3] + f * (3 * (x[1] - x[2]) + x[3] - x[0]))));
    }

    // how fast the envelopes run, worked out when a time moves
    void speeds() {
        static constexpr int kT[4][3] = {{K::a1, K::d1, K::r1}, {K::a2, K::d2, K::r2}, {K::a3, K::d3, K::r3}, {K::a4, K::d4, K::r4}};
        for (int i = 0; i < 4; i++) {
            Speed& c = ec_[i]; const double a = P(kT[i][0]), d = P(kT[i][1]), r = P(kT[i][2]);
            if (a == c.ta && d == c.td && r == c.tr && sr_ == c.sr) continue;
            c.ta = a; c.td = d; c.tr = r; c.sr = sr_;
            c.a = 1 / (std::max(.0005, a) * sr_); c.d = 1 - std::exp(-3 / (std::max(.001, d) * sr_)); c.r = 1 - std::exp(-3 / (std::max(.001, r) * sr_));
        }
    }
    // so many samples from one start of a looping envelope to the next; 0: its own attack and decay
    double loopLen() const { const int k = Pi(elp); return k > 0 ? 60 / (std::max(20.0, bpm_) * SYN[std::min(11, k - 1)]) * sr_ : 0; }
    // the envelopes that loop: how long it has been since the last start; then it rises again from where it is
    void again(V& v, int i, int& st, double d) {
        double& c = v.lc[i]; const double len = loopLen(); c += 1;
        if (len > 0) { if (c >= len) { st = 0; c -= len; } }
        else if (st == 0) c = 0;   // counted from the top
        else if (c >= std::max(.001, d) * sr_) { st = 0; c = 0; }
    }
    void warpFm(V& v, const double* mo) const {
        v.wa = std::max(0.0, std::min(1.0, P(awa) + mo[6])); v.wb = std::max(0.0, std::min(1.0, P(bwa) + mo[7]));
        v.fmA = P(fma) + mo[19] > 0 ? std::min(1.0, P(fma) + mo[19]) * 3 : 0;
        v.fmB = P(fmb) + mo[20] > 0 ? std::min(1.0, P(fmb) + mo[20]) * 3 : 0;
    }
    void amps(V& v, const double* mo) const {
        v.amp = std::max(0.0, 1 + mo[14]);
        const double pp = std::max(-1.0, std::min(1.0, mo[15]));
        v.pnL = std::cos((pp + 1) * PI / 4) * 1.4142; v.pnR = std::sin((pp + 1) * PI / 4) * 1.4142;
        v.lvS = std::max(0.0, P(sl) + mo[16]); v.lvN = std::max(0.0, P(nl) + mo[17]);
    }
    // how far the LFOs that run as tones push some targets: at most, and at this moment
    double reach(unsigned targets, unsigned quick, const double* sv, double& now) const {
        double top = 0; now = 0;
        for (int k = 0; k < nmx_; k++) if (mx_[k][0] <= 2 && (1u << mx_[k][1] & targets & quick)) { top += std::fabs(mxa_[k]); now += sv[mx_[k][0]] * mxa_[k]; }
        return top;
    }
    void filter(V& v, const double* mo, int ft_) const {
        const double sr = sr_;
        const double cutOct = mo[1] * 5 + P(fe) * v.e2 * 5 + P(fk) * (v.fq - 60) / 12;
        const double fcv = std::max(20.0, std::min(sr * .45, std::exp(P(fc)) * std::exp2(cutOct)));
        v.g = std::tan(PI * fcv / sr);
        const double res = std::max(0.0, std::min(1.0, P(fr) + mo[2])), col = std::max(0.0, std::min(1.0, P(fcl) + mo[25]));
        v.res = res; v.drv = 1 + std::max(0.0, P(fd) + mo[3]) * 9;
        if (ft_ == 0) { v.k4 = res * 3.95; const double h2 = std::tan(PI * fcv / (2 * sr)); v.H = h2 / (1 + h2); v.H4 = v.H * v.H * v.H * v.H; }
        else if (ft_ < 5 || ft_ == 7 || ft_ == 8) {
            const double k = 2 - res * 1.96; v.k = k; v.a1 = 1 / (1 + v.g * (v.g + k)); v.a2 = v.g * v.a1; v.a3 = v.g * v.a2;
            v.c1 = 1 / (1 + v.g * (v.g + 1.4142)); v.c2 = v.g * v.c1; v.c3 = v.g * v.c2;   // the 24 dB ones: a second, flat stage
        }
        else if (ft_ == 5) { v.cd = std::max(2.0, std::min(2046.0, sr / fcv)); v.cc = col > 0 ? 1 - std::exp(-TWO * 18000 * std::exp2(-5 * col) / sr) : 1; }   // Colour: each round trip is darker
        else if (ft_ == 6) {
            const double t = std::max(0.0, std::min(1.0, std::log(fcv / 80) / std::log(sr * .45 / 80))) * 4;
            const int ii = std::min(3, (int)t); const double ff = t - ii, small = col > 0 ? std::exp2(col * .8) : 1;   // Colour: a smaller throat
            const double f1 = VOWF[ii][0] + (VOWF[ii + 1][0] - VOWF[ii][0]) * ff, f2 = VOWF[ii][1] + (VOWF[ii + 1][1] - VOWF[ii][1]) * ff;
            v.g1 = std::tan(PI * f1 * small / sr); v.g2 = std::tan(PI * f2 * small / sr);
            const double k = 2 - res * 1.8; v.kk = k; v.b1 = 1 / (1 + v.g1 * (v.g1 + k)); v.b2 = 1 / (1 + v.g2 * (v.g2 + k));
        }
        else if (ft_ == 9) {   // Phaser: six all-passes in a row round Cutoff, Colour pulls them apart, Resonance feeds back
            double all = 1;
            for (int i = 0; i < 6; i++) { const double g = std::tan(PI * std::min(sr * .45, fcv * std::exp2((i - 2.5) * col * .9)) / sr); v.pz[i] = g / (1 + g); all *= 2 * v.pz[i] - 1; }
            v.pk = res * .92; v.kk = 1 / (1 - v.pk * all);
        }
        else {                 // Crusher: Cutoff is how often it looks (twice that many times a second), Resonance how few heights are left, Colour rounds it off
            v.hr = std::min(.95, fcv * 2 / sr); v.hq = res > .002 ? std::exp2(9 - res * 7.5) : 0;
            v.a1 = 1 / (1 + v.g * (v.g + 1.4142)); v.a2 = v.g * v.a1; v.a3 = v.g * v.a2; v.cc = col;
        }
    }

    // Unison in steps of the key: how many semitones voice k of n stands from the note. The one in the middle plays the note,
    // the others follow outwards from it. walk() counts notes of the song's key, or of the chord, at this moment.
    static int middle(int n) { return (n - 1) / 2; }
    static int degree(int k, int n, int way) { const int r = k > middle(n) ? 2 * (k - middle(n)) - 1 : 2 * (middle(n) - k); return way == 1 ? r : way == 2 ? -r : r & 1 ? (r + 1) / 2 : -(r / 2); }
    void inKey(V& v, int c, int n, int note, double f, double wide) {
        const int steps = Pi(c ? bks : aks), way = Pi(c ? bkd : akd); double* ks = c ? v.ksB : v.ksA; int& was = c ? v.kbN : v.kaN; ptrdiff_t* d = c ? v.dB : v.dA;
        if (steps <= 0) {
            if (was < 0) return;
            for (int k = 0; k < 16; k++) d[k] = 0;
            was = -1; return;
        }
        const uint16_t mask = notes_.at(beat_ + at_ * bpf_); const int m0 = c ? v.mipB : v.mipA;
        for (int k = 0; k < 16; k++) {
            const int q = k < n ? degree(k, n, way) * steps : 0; double to = 0;
            if (q) { to = SongNotes::walk(note, q, mask) - note; while (to > 36) to -= 12; while (to < -24) to += 12; }
            ks[k] = was < 0 ? to : std::fabs(to - ks[k]) < 1e-4 ? to : to + (ks[k] - to) * kc_;   // the chord went on: over in about 10 ms
            d[k] = (ptrdiff_t)(mip(f * std::exp2(std::max(ks[k], to) / 12) * wide) - m0) * TW;
        }
        was = n;
    }

    // what a target of the matrix needs worked out again
    static constexpr unsigned kPitch = 1u << 8 | 1u << 9 | 1u << 10, kLevel = 1u << 11 | 1u << 12, kWarp = 1u << 6 | 1u << 7 | 1u << 19 | 1u << 20, kFilt = 1u << 1 | 1u << 2 | 1u << 3 | 1u << 25, kAmp = 1u << 14 | 1u << 15 | 1u << 16 | 1u << 17;

    void runSample(V& v, double& outL, double& outR) {
        const double sr = sr_;
        // envelopes (times reach the next sample; Sustain glides)
        const int m1_ = Pi(e1m), m2_ = Pi(e2m), m3_ = Pi(e3m), m4_ = Pi(e4m);
        if (!v.rel) { env(v.es1, v.e1, false, ec_[0].a, ec_[0].d, m1_ == 2 ? 0 : P(s1), 0); if (m1_) again(v, 0, v.es1, P(d1)); }
        else { v.e1 -= v.e1 * (v.fast ? cFast_ : ec_[0].r); if (v.e1 < 2e-4) { v.on = false; return; } }
        env(v.es2, v.e2, v.rel, ec_[1].a, ec_[1].d, m2_ == 2 ? 0 : P(s2), ec_[1].r); if (m2_ && !v.rel) again(v, 1, v.es2, P(d2));
        if (us_ & 1) { env(v.es3, v.e3, v.rel, ec_[2].a, ec_[2].d, m3_ == 2 ? 0 : P(s3), ec_[2].r); if (m3_ && !v.rel) again(v, 2, v.es3, P(d3)); }
        if (us_ & 2) { env(v.es4, v.e4, v.rel, ec_[3].a, ec_[3].d, m4_ == 2 ? 0 : P(s4), ec_[3].r); if (m4_ && !v.rel) again(v, 3, v.es4, P(d4)); }
        // LFOs
        double r1_ = lr(1), r2_ = lr(2);
        if (us_ & 96) { r1_ = std::min(200.0, r1_ * v.x1); r2_ = std::min(200.0, r2_ * v.x2); }
        const double w1 = r1_ / sr, w2 = r2_ / sr;
        v.lp1 += w1; if (v.lp1 >= 1) { const double n = std::floor(v.lp1); v.lp1 -= n; v.k1 += (long long)n; v.sh1 = v.stack ? shop::toss(v.id * 2, v.k1) : rnd() * 2 - 1; }
        v.lp2 += w2; if (v.lp2 >= 1) { const double n = std::floor(v.lp2); v.lp2 -= n; v.k2 += (long long)n; v.sh2 = v.stack ? shop::toss(v.id * 2 + 1, v.k2) : rnd() * 2 - 1; }
        const int h1 = Pi(l1s), h2 = Pi(l2s);
        double l1 = 0, l2 = 0;   // only what the matrix takes from them is worked out
        if (to1_) {
            l1 = lfo(h1, v.lp1, v.sh1, v.k1, P(l1d), v.id * 2);
            if (Pi(l1t) | Pi(l1u)) { shop::Par q; q.f[0] = Pi(l1t); q.f[1] = Pi(l1u); q.a[0] = P(l1ta); q.a[1] = P(l1ua); q.round = h1 == 5 ? 4 : 1; q.seed = v.id * 2; l1 = v.run[0].step(l1, (double)v.k1 + v.lp1, w1, q); }
            if (P(l1sm) > 0) { v.lv1 += (l1 - v.lv1) * (1 - P(l1sm) * .995); l1 = v.lv1; }
        }
        if (to2_) {
            l2 = lfo(h2, v.lp2, v.sh2, v.k2, P(l2d), v.id * 2 + 1);
            if (Pi(l2t) | Pi(l2u)) { shop::Par q; q.f[0] = Pi(l2t); q.f[1] = Pi(l2u); q.a[0] = P(l2ta); q.a[1] = P(l2ua); q.round = h2 == 5 ? 4 : 1; q.seed = v.id * 2 + 1; l2 = v.run[1].step(l2, (double)v.k2 + v.lp2, w2, q); }
            if (P(l2sm) > 0) { v.lv2 += (l2 - v.lv2) * (1 - P(l2sm) * .995); l2 = v.lv2; }
        }
        const long age = v.age++;
        if (P(l1f) > 0) l1 *= std::min(1.0, age / (P(l1f) * sr));
        if (P(l2f) > 0) l2 *= std::min(1.0, age / (P(l2f) * sr));
        // what an LFO faster than 20 a second moves (Tone, or its speed is a target) is worked out on every sample, all else on every 8th
        const bool step = (v.cn++ & 7) == 0;
        const unsigned quick = (r1_ > 20 && (Pi(l1h) || (us_ & 32)) ? to1_ : 0) | (r2_ > 20 && (Pi(l2h) || (us_ & 64)) ? to2_ : 0);
        // the matrix
        double sv[22];
        sv[0] = 0; sv[1] = l1; sv[2] = l2; sv[3] = v.e2; sv[4] = v.vel; sv[5] = std::max(-1.0, std::min(1.0, (v.note - 60) / 36.0));
        sv[6] = P(m1); sv[7] = P(m2); sv[8] = P(m3); sv[9] = P(m4); sv[10] = v.e1; sv[11] = v.e3; sv[12] = v.e4; sv[13] = (us_ & 4) ? mgv(v) : 0; sv[14] = v.rv;
        if (us_ & 8) for (int c = 0; c < 2; c++) { const CV& s = v.cv[c]; sv[15 + c * 3] = std::max(-1.0, std::min(1.0, s.st)); sv[16 + c * 3] = s.lev; sv[17 + c * 3] = s.place; }
        if (step) v.sp += (v.spT - v.sp) * .03;
        sv[21] = v.sp;
        double mo[26];
        for (int k = 0; k < 26; k++) mo[k] = 0;
        for (int k = 0; k < nmx_; k++) mo[mx_[k][1]] += sv[mx_[k][0]] * mxa_[k];
        const int ft_ = Pi(ft), wA = Pi(awm), wB = Pi(bwm);
        const bool fo_ = Pi(fo) != 0;
        const Cast *cA = castP_[0].get(), *cB = castP_[1].get();
        // every 8 samples: pitch, unison spread, levels, filter coefficients (as the app)
        if (step) {
            if (us_ & 96) { v.x1 = std::exp2(mo[23] * 3); v.x2 = std::exp2(mo[24] * 3); }   // an LFO's speed: three octaves at 100 %
            const double gcf = P(gl) > 0 ? 1 - std::exp(-3 / (P(gl) * sr)) : 1;
            if (const KeyGlide* kg = keyGlide()) kg->go(v.kp, v.fq, v.note, gcf); else v.fq += (v.note - v.fq) * gcf;
            const double base = v.fq, pAll = mo[10] * 24; double pA = mo[8] * 24 + pAll, pB = mo[9] * 24 + pAll;
            v.st0A = pA; v.st0B = pB;
            if (cA) { cast(v, 0, *cA, mo[4], mo[21], base + Pi(aoc) * 12 + Pi(ase) + P(afi) / 100 + pA - cA->root); pA += v.cv[0].st * P(acp); } else if (v.cv[0].of) v.cv[0] = CV();
            if (cB) { cast(v, 1, *cB, mo[5], mo[22], base + Pi(boc) * 12 + Pi(bse) + P(bfi) / 100 + pB - cB->root); pB += v.cv[1].st * P(bcp); } else if (v.cv[1].of) v.cv[1] = CV();
            const double fA = 440 * std::exp2((base - 69 + Pi(aoc) * 12 + Pi(ase) + P(afi) / 100 + pA) / 12) * pm_;
            const double fB = 440 * std::exp2((base - 69 + Pi(boc) * 12 + Pi(bse) + P(bfi) / 100 + pB) / 12) * pm_;
            v.fA = fA; v.fB = fB;
            const double dA = std::max(0.0, std::min(1.0, P(aud) + mo[13])) * 70, dB = std::max(0.0, std::min(1.0, P(bud) + mo[13])) * 70;
            const double blA = std::max(0.0, std::min(1.0, P(abl) + mo[18])), blB = std::max(0.0, std::min(1.0, P(bbl) + mo[18]));
            const double cgA = cA ? v.cv[0].gain : 1, cgB = cB ? v.cv[1].gain : 1; v.cA = cgA; v.cB = cgB;
            double lA = std::max(0.0, P(al_) + mo[11]), lB = std::max(0.0, P(bl) + mo[12]);
            if (cA) { v.cv[0].agT *= lA; if (v.stack) v.cv[0].agT *= v.shareT; lA *= v.cv[0].gain; if (v.first) v.cv[0].ag = v.cv[0].agT; }
            if (cB) { v.cv[1].agT *= lB; if (v.stack) v.cv[1].agT *= v.shareT; lB *= v.cv[1].gain; if (v.first) v.cv[1].ag = v.cv[1].agT; }
            if (const bool d = (quick & kLevel) != 0; d != v.lvD) {   // a fast LFO on a level: the level stands outside the 2 ms that the unison takes
                for (int c = 0; c < 2 && !v.first; c++) { const double k = c ? lB : lA; double* g = c ? v.gb : v.ga; for (int i = 0; i < 32; i++) g[i] = d ? (k > 1e-3 ? g[i] / k : 0) : g[i] * k; }
                v.lvD = d;
            }
            v.lvA = lA; v.lvB = lB;
            if (v.lvD) lA = lB = 1;
            const int aunN = std::max(1, std::min(16, Pi(aun))), bunN = std::max(1, std::min(16, Pi(bun)));
            int oa0 = 0, oa1 = aunN, ob0 = 0, ob1 = bunN;   // the unison voices that are this one's: all, or a copy's share of them
            if (v.stack) { range(v.uk, v.un, aunN, oa0, oa1); range(v.uk, v.un, bunN, ob0, ob1); }
            // where they stand and how far off tune: worked out when something of it moves
            const auto stand = [&](Stand& o, int n, int from, int to, double det, double wide, double level, double* gT) {
                if (o.n == n && o.from == from && o.to == to && o.det == det && o.wide == wide && o.level == level) return;
                o.n = n; o.from = from; o.to = to; o.det = det; o.wide = wide; o.level = level;
                for (int k = 0; k < 16; k++) {
                    if (k < from || k >= to) { gT[k * 2] = gT[k * 2 + 1] = 0; continue; }
                    const double sp = n > 1 ? (k / (double)(n - 1)) * 2 - 1 : 0;
                    o.off[k] = std::exp2(UNC(sp) * det / 1200);
                    const double pn = sp * wide, nm = level / std::sqrt((double)n) * (n > 1 ? 1.25 : 1);
                    gT[k * 2] = std::cos((pn + 1) * PI / 4) * nm * 1.4142; gT[k * 2 + 1] = std::sin((pn + 1) * PI / 4) * nm * 1.4142;
                }
            };
            stand(v.sa, aunN, oa0, oa1, dA, blA, lA, v.gaT); stand(v.sb, bunN, ob0, ob1, dB, blB, lB, v.gbT);
            for (int k = oa0; k < oa1; k++) v.ia[k] = fA * v.sa.off[k] / sr;
            for (int k = ob0; k < ob1; k++) v.ib[k] = fB * v.sb.off[k] / sr;
            // a voice whose unison count goes down keeps running until its level has faded
            const int keyA = Pi(aks), keyB = Pi(bks);
            if (v.stack) {
                // a copy without a unison voice of one oscillator still runs one of it, silent: it may bend the other
                v.ma = oa1 > oa0 ? keyA && middle(aunN) >= oa0 && middle(aunN) < oa1 ? middle(aunN) : oa0 : v.uk % aunN; v.mb = ob1 > ob0 ? keyB && middle(bunN) >= ob0 && middle(bunN) < ob1 ? middle(bunN) : ob0 : v.uk % bunN;
                if (oa1 <= oa0) { oa0 = v.ma; oa1 = oa0 + 1; v.ia[oa0] = fA / sr; }
                if (ob1 <= ob0) { ob0 = v.mb; ob1 = ob0 + 1; v.ib[ob0] = fB / sr; }
                v.a0 = v.first ? oa0 : std::min(v.a0, oa0); v.b0 = v.first ? ob0 : std::min(v.b0, ob0);
            } else { v.a0 = v.b0 = 0; v.ma = keyA ? middle(aunN) : 0; v.mb = keyB ? middle(bunN) : 0; oa1 = aunN; ob1 = bunN; }
            v.aun = std::max(oa1, v.first ? oa1 : v.aun); v.bun = std::max(ob1, v.first ? ob1 : v.bun);
            if (v.stack && !v.first) {   // what has faded out stops running
                const auto mute = [](const double* g, int k) { return std::fabs(g[k * 2]) + std::fabs(g[k * 2 + 1]) < 1e-6; };
                if (v.a0 < oa0 && mute(v.ga, v.a0)) v.a0++;
                if (v.b0 < ob0 && mute(v.gb, v.b0)) v.b0++;
                if (v.aun > oa1 && mute(v.ga, v.aun - 1)) v.aun--;
                if (v.bun > ob1 && mute(v.gb, v.bun - 1)) v.bun--;
            }
            if (v.first) { std::memcpy(v.ga, v.gaT, sizeof v.ga); std::memcpy(v.gb, v.gbT, sizeof v.gb); v.first = false; }
            v.isub = 440 * std::exp2((base - 69 + Pi(soc) * 12 + pAll) / 12) * pm_ / sr;
            warpFm(v, mo);
            double exA = wA == 2 ? 1 + v.wa * 6 : wA == 1 ? 2.5 : 1, exB = wB == 2 ? 1 + v.wb * 6 : 1;
            if (quick) {   // the table's level for the highest note of the swing, so that it stands still while the LFO runs
                double now, top = reach(1u << 8 | 1u << 10, quick, sv, now); exA *= std::exp2(std::min(3.0, 2 * top) - 2 * now);
                top = reach(1u << 9 | 1u << 10, quick, sv, now); exB *= std::exp2(std::min(3.0, 2 * top) - 2 * now);
                if (wA == 2 && (top = reach(1u << 6, quick, sv, now)) > 0) exA *= (1 + 6 * std::min(1.0, P(awa) + top)) / (1 + v.wa * 6);
                if (wB == 2 && (top = reach(1u << 7, quick, sv, now)) > 0) exB *= (1 + 6 * std::min(1.0, P(bwa) + top)) / (1 + v.wb * 6);
            }
            v.mipA = mip(fA * (1 + dA / 600) * exA); v.mipB = mip(fB * (1 + dB / 600) * exB);
            if (keyA > 0 || v.kaN >= 0) { inKey(v, 0, aunN, v.note + Pi(aoc) * 12 + Pi(ase), fA, (1 + dA / 600) * exA); if (keyA > 0) for (int k = oa0; k < oa1; k++) v.ia[k] *= std::exp2(v.ksA[k] / 12); }
            if (keyB > 0 || v.kbN >= 0) { inKey(v, 1, bunN, v.note + Pi(boc) * 12 + Pi(bse), fB, (1 + dB / 600) * exB); if (keyB > 0) for (int k = ob0; k < ob1; k++) v.ib[k] *= std::exp2(v.ksB[k] / 12); }
            for (int c = 0; c < 2; c++) if (v.cv[c].of) { CV& s = v.cv[c]; const size_t mp = (size_t)(c ? v.mipB : v.mipA); s.o0 = (s.o0 / TW / NM * NM + mp) * TW; s.o1 = (s.o1 / TW / NM * NM + mp) * TW; }
            filter(v, mo, ft_);
            amps(v, mo);
        } else if (quick) {   // the same, only what the fast LFO reaches
            if (quick & kPitch) { const double pAll = mo[10] * 24; v.qA = std::exp2((mo[8] * 24 + pAll - v.st0A) / 12); v.qB = std::exp2((mo[9] * 24 + pAll - v.st0B) / 12); }
            if (quick & kLevel) { v.lvA = std::max(0.0, P(al_) + mo[11]) * v.cA; v.lvB = std::max(0.0, P(bl) + mo[12]) * v.cB; }
            if (quick & kWarp) warpFm(v, mo);
            if (quick & kFilt) filter(v, mo, ft_);
            if (quick & kAmp) amps(v, mo);
        }
        if (step || !(quick & kPitch)) v.qA = v.qB = 1;
        // the unison levels follow over about 2 ms (Level, Stereo, Unison never click)
        for (int k = 0; k < v.aun * 2; k++) v.ga[k] += (v.gaT[k] - v.ga[k]) * gC_;
        for (int k = 0; k < v.bun * 2; k++) v.gb[k] += (v.gbT[k] - v.gb[k]) * gC_;
        const double pA2 = std::max(0.0, std::min(1.0, P(ap) + mo[4])), pB2 = std::max(0.0, std::min(1.0, P(bp) + mo[5]));
        double bL = 0, bR = 0, bc = 0, aL = 0, aR = 0;
        const float* tB = cB ? cB->tab.data() : uBp_ ? uBp_->data() : tab(Pi(bw));
        const float* tA = cA ? cA->tab.data() : uAp_ ? uAp_->data() : tab(Pi(aw));
        bool bAny = false; for (int k = 0; k < v.bun * 2; k++) if (v.gb[k] != 0) { bAny = true; break; }
        if (v.lvB > 0 || bAny || wA == 1 || v.fmA > 0) {
            const double qB = v.qB;
            const double f = pB2 * (NF - 1); const int f0i = (int)f, f1i = std::min(NF - 1, f0i + 1); double ff = f - f0i;
            size_t o0 = (size_t)(f0i * NM + v.mipB) * TW, o1 = (size_t)(f1i * NM + v.mipB) * TW;
            CV& cv = v.cv[1]; if (cB) { o0 = cv.o0; o1 = cv.o1; ff = cv.ff; }
            for (int k = v.b0; k < v.bun; k++) {
                const ptrdiff_t dk = v.dB[k]; double ph = v.pb[k] + v.ib[k] * qB; ph -= std::floor(ph); v.pb[k] = ph;
                double q = warp(wB, v.wb, ph, 0); const double fl = (wB == 7 && ph > 1 - v.wb) ? -1 : 1;
                if (v.fmB > 0) q += v.ac * v.fmB;
                q -= std::floor(q);
                const double p = q * TS; const int ix = std::min(TS - 1, (int)p); const double fx = p - ix;
                double s = (ff > 0 ? cu(tB, o0 + dk, ix, fx) * (1 - ff) + cu(tB, o1 + dk, ix, fx) * ff : cu(tB, o0 + dk, ix, fx)) * fl;
                if (cv.was > 0) s += ((cu(tB, cv.w0 + dk, ix, fx) * (1 - cv.wf) + cu(tB, cv.w1 + dk, ix, fx) * cv.wf) * fl - s) * cv.was;
                bL += s * v.gb[k * 2]; bR += s * v.gb[k * 2 + 1];
                if (k == v.mb) bc = s;
            }
            if (cv.was > 0) cv.was -= wasC_;
        }
        bool aAny = false; for (int k = 0; k < v.aun * 2; k++) if (v.ga[k] != 0) { aAny = true; break; }
        if (v.lvA > 0 || aAny || v.fmB > 0) {
            const double qA = v.qA;
            const double f = pA2 * (NF - 1); const int f0i = (int)f, f1i = std::min(NF - 1, f0i + 1); double ff = f - f0i;
            size_t o0 = (size_t)(f0i * NM + v.mipA) * TW, o1 = (size_t)(f1i * NM + v.mipA) * TW;
            CV& cv = v.cv[0]; if (cA) { o0 = cv.o0; o1 = cv.o1; ff = cv.ff; }
            for (int k = v.a0; k < v.aun; k++) {
                const ptrdiff_t dk = v.dA[k]; double ph = v.pa[k] + v.ia[k] * qA; ph -= std::floor(ph); v.pa[k] = ph;
                double q = warp(wA, v.wa, ph, bc); const double fl = (wA == 7 && ph > 1 - v.wa) ? -1 : 1;
                if (v.fmA > 0) q += bc * v.fmA;
                q -= std::floor(q);
                const double p = q * TS; const int ix = std::min(TS - 1, (int)p); const double fx = p - ix;
                double s = (ff > 0 ? cu(tA, o0 + dk, ix, fx) * (1 - ff) + cu(tA, o1 + dk, ix, fx) * ff : cu(tA, o0 + dk, ix, fx)) * fl;
                if (cv.was > 0) s += ((cu(tA, cv.w0 + dk, ix, fx) * (1 - cv.wf) + cu(tA, cv.w1 + dk, ix, fx) * cv.wf) * fl - s) * cv.was;
                aL += s * v.ga[k * 2]; aR += s * v.ga[k * 2 + 1];
                if (k == v.ma) v.ac = s;
            }
            if (cv.was > 0) cv.was -= wasC_;
        }
        if (v.lvD) { aL *= v.lvA; aR *= v.lvA; bL *= v.lvB; bR *= v.lvB; }
        if (cA && v.cv[0].att) { const double s = attack(v.cv[0], *cA); aL += s; aR += s; }
        if (cB && v.cv[1].att) { const double s = attack(v.cv[1], *cB); bL += s; bR += s; }
        double sub = 0;
        if (v.lvS > 0) {
            v.ps += v.isub; v.ps -= std::floor(v.ps); const double x = v.ps; const int sw_ = Pi(sw);
            sub = (sw_ == 0 ? std::sin(TWO * x) : sw_ == 1 ? (x < .5 ? 4 * x - 1 : 3 - 4 * x) : sw_ == 2 ? 2 * x - 1 : (x < .5 ? .8 : -.8)) * v.lvS;
        }
        double nz = 0;
        if (v.lvN > 0) {
            const double w = rnd() * 2 - 1; const int nt_ = Pi(nt);
            if (nt_ == 0) nz = w;
            else if (nt_ == 1) {
                double* b = nz_;
                b[0] = .99886 * b[0] + w * .0555179; b[1] = .99332 * b[1] + w * .0750759; b[2] = .969 * b[2] + w * .153852; b[3] = .8665 * b[3] + w * .3104856;
                b[4] = .55 * b[4] + w * .5329522; b[5] = -.7616 * b[5] - w * .016898; nz = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * .5362) * .11; b[6] = w * .115926;
            } else { hd_ += (w - hd_) * .04; nz = hd_ * 4; }
            nz *= v.lvN;
        }
        if (v.stack) { v.share += (v.shareT - v.share) * gC_; sub *= v.share; nz *= std::sqrt(v.share); }
        const double fa_ = P(fa), fb_ = P(fb), fs_ = P(fs), fn_ = P(fn);
        double xl, xr, yl = 0, yr = 0;
        if (fo_) {
            xl = aL * fa_ + bL * fb_ + sub * fs_ + nz * fn_; xr = aR * fa_ + bR * fb_ + sub * fs_ + nz * fn_;
            if (v.stack) { v.loud += (std::sqrt((double)v.un) - v.loud) * gC_; xl *= v.loud; xr *= v.loud; }
            yl = aL * (1 - fa_) + bL * (1 - fb_) + sub * (1 - fs_) + nz * (1 - fn_); yr = aR * (1 - fa_) + bR * (1 - fb_) + sub * (1 - fs_) + nz * (1 - fn_);
            double* s = v.s; const double d = v.drv;
            if (ft_ == 0 && v.stack) {
                Os &p = v.os[0], &q = v.os[1]; const D2 x{xl, xr}, in[2] = {tick2(p.ua, q.ua, x), tick2(p.ub, q.ub, x)}; D2 z[4], y[2];
                for (int i = 0; i < 4; i++) z[i] = D2{s[i], s[i + 4]};
                const D2 G = two(v.H), g1 = two(1 / (1 + v.H)), k4 = two(v.k4), kg = two(1 / (1 + v.k4 * v.H4)), dr = two(d);
                for (int o = 0; o < 2; o++) {
                    D2 e = soft2((in[o] * dr - k4 * ((((G * z[0] + z[1]) * G + z[2]) * G + z[3]) * g1)) * kg);
                    for (D2& t : z) { const D2 vv = (e - t) * G; e = vv + t; t = e + vv; }
                    y[o] = e;
                }
                for (int i = 0; i < 4; i++) { s[i] = z[i][0]; s[i + 4] = z[i][1]; }
                const D2 a = tick2(p.da, q.da, y[1]), b = tick2(p.db, q.db, y[0]); const double k = .5 * (1 + v.k4 * .25);
                xl = (a[0] + b[0]) * k; xr = (a[1] + b[1]) * k;
            } else if (ft_ == 0) {
                for (int c = 0; c < 2; c++) {
                    Os& q = v.os[c]; q.up(c ? xr : xl);
                    const double ya = lad(s + c * 4, q.o0, v.H, v.H4, v.k4, d, v.stack), yb = lad(s + c * 4, q.o1, v.H, v.H4, v.k4, d, v.stack), y = q.down(ya, yb) * (1 + v.k4 * .25);
                    if (c) xr = y; else xl = y;
                }
            } else if (ft_ < 5) {
                const double dn_ = std::tanh(d);
                for (int c = 0; c < 2; c++) {
                    const double x = sd(v.os[c], c ? xr : xl, d, v.stack) / dn_; const int o = c * 2;
                    const double v3 = x - s[o + 1], v1 = v.a1 * s[o] + v.a2 * v3, v2 = s[o + 1] + v.a2 * s[o] + v.a3 * v3;
                    s[o] = 2 * v1 - s[o]; s[o + 1] = 2 * v2 - s[o + 1];
                    const double y = ft_ == 1 ? v2 : ft_ == 2 ? x - v.k * v1 - v2 : ft_ == 3 ? v1 * v.k : x - v.k * v1;
                    if (c) xr = y; else xl = y;
                }
            } else if (ft_ == 7 || ft_ == 8) {   // Low-pass 24 and High-pass 24: the resonant stage, then a flat one
                const double dn_ = std::tanh(d);
                for (int c = 0; c < 2; c++) {
                    const double x = sd(v.os[c], c ? xr : xl, d, v.stack) / dn_; const int o = c * 4;
                    const double v3 = x - s[o + 1], v1 = v.a1 * s[o] + v.a2 * v3, v2 = s[o + 1] + v.a2 * s[o] + v.a3 * v3;
                    s[o] = 2 * v1 - s[o]; s[o + 1] = 2 * v2 - s[o + 1];
                    const double y1 = ft_ == 7 ? v2 : x - v.k * v1 - v2;
                    const double w3 = y1 - s[o + 3], w1 = v.c1 * s[o + 2] + v.c2 * w3, w2 = s[o + 3] + v.c2 * s[o + 2] + v.c3 * w3;
                    s[o + 2] = 2 * w1 - s[o + 2]; s[o + 3] = 2 * w2 - s[o + 3];
                    const double y = ft_ == 7 ? w2 : y1 - 1.4142 * w1 - w2;
                    if (c) xr = y; else xl = y;
                }
            } else if (ft_ == 5) {
                const int w = v.cw; const double dl = v.cd, fbk = std::min(.97, .2 + v.res * .78);
                for (int c = 0; c < 2; c++) {
                    float* b = c ? v.cbR : v.cbL;
                    const double rp = w - dl, r0 = std::floor(rp), f2 = rp - r0;
                    const int i0 = (((int)r0 % 2048) + 2048) & 2047, i2 = (i0 + 1) & 2047;
                    const double dv = b[i0] + (b[i2] - b[i0]) * f2, x = sd(v.os[c], c ? xr : xl, d, v.stack);
                    if (v.cc < 1) { v.cl[c] += (dv - v.cl[c]) * v.cc; b[w] = (float)(x + v.cl[c] * fbk); } else { v.cl[c] = dv; b[w] = (float)(x + dv * fbk); }
                    if (c) xr = x * .5 + dv * .7; else xl = x * .5 + dv * .7;
                }
                v.cw = (w + 1) & 2047;
            } else if (ft_ == 9) {
                for (int c = 0; c < 2; c++) {
                    const double x = sd(v.os[c], c ? xr : xl, d, v.stack); double* z = v.pf[c];
                    double b = 0; for (int i = 0; i < 6; i++) b = (2 * v.pz[i] - 1) * b + 2 * (1 - v.pz[i]) * z[i];   // what the chain gives by itself, so the feedback needs no sample of delay
                    const double in = (x + v.pk * b) * v.kk; double u = in;
                    for (int i = 0; i < 6; i++) { const double m = (u - z[i]) * v.pz[i], lp = m + z[i]; z[i] = lp + m; u = 2 * lp - u; }
                    const double y = (x + u) * .5 * (1 + v.pk * .15);
                    if (c) xr = y; else xl = y;
                }
            } else if (ft_ == 10) {
                v.hc += v.hr; const bool look = v.hc >= 1; double ago = 0; if (look) { v.hc -= 1; ago = std::min(1.0, v.hc / v.hr); }
                for (int c = 0; c < 2; c++) {
                    const double x = sd(v.os[c], c ? xr : xl, d, v.stack);
                    if (look) { const double q = x + (v.lx[c] - x) * ago; v.hold[c].put((float)(v.hq > 0 ? std::round(q * v.hq) / v.hq : q), ago); }
                    v.lx[c] = (float)x;
                    double y = v.hold[c].next(); const int o = c * 2;
                    const double v3 = y - s[o + 1], v1 = v.a1 * s[o] + v.a2 * v3, v2 = s[o + 1] + v.a2 * s[o] + v.a3 * v3;
                    s[o] = 2 * v1 - s[o]; s[o + 1] = 2 * v2 - s[o + 1];
                    y += (v2 - y) * v.cc;
                    if (c) xr = y; else xl = y;
                }
            } else {
                const double k = v.kk;
                for (int c = 0; c < 2; c++) {
                    const double x = sd(v.os[c], c ? xr : xl, d, v.stack); const int o = c * 4;
                    const double t1 = x - s[o + 1], q1 = v.b1 * s[o] + v.b1 * v.g1 * t1, w1 = s[o + 1] + v.g1 * v.b1 * s[o] + v.g1 * v.g1 * v.b1 * t1;
                    s[o] = 2 * q1 - s[o]; s[o + 1] = 2 * w1 - s[o + 1];
                    const double t2 = x - s[o + 3], q2 = v.b2 * s[o + 2] + v.b2 * v.g2 * t2, w2 = s[o + 3] + v.g2 * v.b2 * s[o + 2] + v.g2 * v.g2 * v.b2 * t2;
                    s[o + 2] = 2 * q2 - s[o + 2]; s[o + 3] = 2 * w2 - s[o + 3];
                    const double y = (q1 + q2 * .7) * k * 1.2;
                    if (c) xr = y; else xl = y;
                }
            }
            if (v.stack) { xl /= v.loud; xr /= v.loud; }
        } else { xl = xr = 0; yl = aL + bL + sub + nz; yr = aR + bR + sub + nz; }
        double ag = v.e1 * v.amp * (.35 + .65 * v.vel) * .5;
        if (v.xf != v.xfT) { v.xf += v.xf < v.xfT ? xfC_ : -xfC_; if (v.xf <= 0 || v.xf >= 1) { v.xf = v.xfT; if (v.xfT <= 0) { v.on = false; return; } } ag *= v.xf; }
        outL += (xl + yl) * ag * v.pnL; outR += (xr + yr) * ag * v.pnR;
    }

    static double dist(int t, double x, double d) {
        switch (t) {
            case 1: return std::tanh(x + .15) - std::tanh(.15);
            case 2: return std::max(-1.0, std::min(1.0, x));
            case 3: { double y = x; for (int k = 0; k < 4 && (y > 1 || y < -1); k++) { if (y > 1) y = 2 - y; else if (y < -1) y = -2 - y; } return y; }
            case 4: { const double b = std::pow(2.0, std::max(2.0, 10 - d * 8)); return std::round(x / (1 + d * 30) * b) / b; }
            case 5: return std::tanh(std::fabs(x) * 1.2 - .3) * (x > 0 ? 1 : x < 0 ? -1 : 0) * .9 + std::tanh(x) * .3;
            case 6: return std::sin(x * 1.3);
            default: return x;
        }
    }
    void fx(double& l, double& r) {
        const double sr = sr_; const int dt_ = Pi(dt);
        const double ddv = P(dd), dmv = P(dm), cmv = P(cm);
        if (dt_ > 0) {
            const double dk = 1 + ddv * ddv * 30, dlp = 1 - std::exp(-TWO * std::max(500.0, P(dn) * 18000) / sr);
            const double l0 = l, r0 = r;
            ol_.up(l * dk); l = ol_.down(dist(dt_, ol_.o0, ddv), dist(dt_, ol_.o1, ddv));
            or_.up(r * dk); r = or_.down(dist(dt_, or_.o0, ddv), dist(dt_, or_.o1, ddv));
            dl_ += (l - dl_) * dlp; dr_ += (r - dr_) * dlp;
            const double cmp = 1 / (1 + ddv * .7);
            l = l0 + (dl_ * cmp - l0) * dmv; r = r0 + (dr_ * cmp - r0) * dmv;
        }
        {   // the chorus line always runs (a Chorus turned up from 0 glides in on a full line)
            const int w = cw_;
            cl_[w] = (float)(l + hl_ * P(cf) * .5); cr_[w] = (float)(r + hr_ * P(cf) * .5);
            cph_ += P(cr) / sr; if (cph_ >= 1) cph_ -= 1;
            const double dep = P(cd) * sr * .004;
            const double dL = sr * .012 + std::sin(TWO * cph_) * dep, dR = sr * .012 + std::sin(TWO * (cph_ + .27)) * dep;
            const double rl = w - dL, rrp = w - dR, il = std::floor(rl), ir = std::floor(rrp), fl = rl - il, frr = rrp - ir;
            const int m = 8191, a = (int)il & m, b = (int)ir & m;
            const double c1 = cl_[a] + (cl_[(a + 1) & m] - cl_[a]) * fl, c2 = cr_[b] + (cr_[(b + 1) & m] - cr_[b]) * frr;
            hl_ = c1; hr_ = c2; cw_ = (w + 1) & m;
            l = l * (1 - cmv * .5) + c1 * cmv * .7; r = r * (1 - cmv * .5) + c2 * cmv * .7;
        }
        echo(l, r);
    }
    // the last step: Width, Mono bass, the level, the ceiling
    void out(double& l, double& r, double wdv, double mbv, double g) {
        const double sr = sr_, m2 = (l + r) * .5; double s = (l - r) * .5 * wdv;
        if (mbv > 1e-3) { const double mbc = 1 - std::exp(-TWO * mbv / sr); sl_ += (s - sl_) * mbc; s -= sl_; }
        else sl_ = 0;
        l = (m2 + s) * g; r = (m2 - s) * g;
        auto ceil = [](double x) { return (x > 1.2 || x < -1.2) ? (x > 0 ? 1 : -1) * (1.2 + std::tanh(std::fabs(x) - 1.2) * .3) : x; };
        l = ceil(l); r = ceil(r);
    }

    // the echo (in time with the song or in seconds, ping-pong, a darker tone on every repeat) and the room (the reverbs'
    // ring in its light form, ring_room.h). Neither runs while its Mix is 0.
    void clearSpace() {
        std::fill(dbL_.begin(), dbL_.end(), 0.f); std::fill(dbR_.begin(), dbR_.end(), 0.f); dw_ = 0; dLen_ = 0; dfl_ = dfr_ = 0; dUsed_ = false;
        room_.rest(); rIn_ = 1;
    }
    void echo(double& l, double& r) {
        const double sr = sr_;
        const double dmix = P(dlm);
        if ((dmix > 1e-6 || tgt_[dlm] > 0) && dN_ > 16) {
            const double want = Pi(dly) ? 60 / (std::max(20.0, bpm_) * SYN[std::max(0, std::min(11, Pi(dli)))]) : P(dlt);
            const double wl = std::max(8.0, std::min((double)dN_ - 4, want * sr));
            if (!dUsed_) { dLen_ = wl; dUsed_ = true; }
            dLen_ += (wl - dLen_) * (1 - std::exp(-1 / (.08 * sr)));
            const double rp = dw_ - dLen_ + dN_, r0 = std::floor(rp), f = rp - r0;
            const int i0 = (int)r0 % dN_, i1 = (i0 + 1) % dN_;
            const double yl = dbL_[i0] + (dbL_[i1] - dbL_[i0]) * f, yr = dbR_[i0] + (dbR_[i1] - dbR_[i0]) * f;
            const double tc = P(dlc), dc = 1 - std::exp(-TWO * (350 + tc * tc * 17000) / sr), fb = P(dlf);
            dfl_ += (yl - dfl_) * dc; dfr_ += (yr - dfr_) * dc;
            if (Pi(dlp)) { dbL_[dw_] = (float)((l + r) * .5 + dfr_ * fb); dbR_[dw_] = (float)(dfl_ * fb); }
            else { dbL_[dw_] = (float)(l + dfl_ * fb); dbR_[dw_] = (float)(r + dfr_ * fb); }
            dw_ = (dw_ + 1) % dN_;
            l += yl * dmix; r += (Pi(dlp) ? dfl_ : yr) * dmix;
        } else if (dUsed_) { std::fill(dbL_.begin(), dbL_.end(), 0.f); std::fill(dbR_.begin(), dbR_.end(), 0.f); dfl_ = dfr_ = 0; dUsed_ = false; }
    }
    // The room. Until 24 Dec 2026 it was four lines behind two all-passes: a third of a real room's density in its first
    // tenth of a second (one heard single echoes) and few notes of its own. The ring keeps what the old one gave at every
    // setting: when the sound begins (the shortest line), how long it rings at every frequency (Size from 0.4 to 7.4 s,
    // Damping as a one-pole low pass on each trip round lines of 38 ms on average) and how loud it is.
    void setRoom(double size, double damp) {
        static const double lnMs[4] = {31.71, 37.11, 40.23, 44.14};   // the old lines
        const double sc = .6 + size * .9, t60 = .4 + size * size * 7; double keep = 0, mean = 0;
        for (double ms : lnMs) { mean += ms * sc * .001 / 4; keep += std::pow(10.0, -6 * ms * sc * .001 / t60) / 4; }
        ring::Set s;
        s.lines = 16; s.seed = 13;      // the evenest of sixty layouts (every octave from 125 Hz to 8 kHz within 0.7 dB of the old room's)
        s.tMin = lnMs[0] * sc * .001; s.tMax = .066 * sc; s.dif = .010 * sc;
        s.rt[0] = s.rt[1] = s.rt[2] = t60; s.pole = poleOfKeep(.1 + damp * .75); s.poleT = mean;
        // the old lines' energy over this ring's; the last term is measured (0.2 to 0.4 dB: a short ring's first trip)
        const double small = 1 - size, db = 1.5 - .64 * small * small * small * small;
        room_.set(s, std::sqrt(std::pow(10.0, db / 10) / (1 - keep) / room_.planOf(s).energy(s, sr_, 1)));
    }
    void addRoom(double* l, double* r, const double* mix, int n) {
        if ((rSize_ != tgt_[rvs] || rDamp_ != tgt_[rvd]) && !room_.busy()) { rSize_ = tgt_[rvs]; rDamp_ = tgt_[rvd]; setRoom(rSize_, rDamp_); }
        float x[kChunk], wl[kChunk], wr[kChunk];
        for (int i = 0; i < n; i++) x[i] = (float)((l[i] + r[i]) * .5);
        if (rIn_ < 1) for (int i = 0; i < n; i++) { rIn_ = std::min(1.0, rIn_ + 1 / (.02 * sr_)); x[i] *= (float)(rIn_ * rIn_ * (3 - 2 * rIn_)); }   // turned up from 0 under a held note: the note is let in over 20 ms, not cut in
        room_.process(x, wl, wr, n);
        for (int i = 0; i < n; i++) { l[i] += wl[i] * mix[i]; r[i] += wr[i] * mix[i]; }
    }
    std::vector<float> dbL_, dbR_; int dN_ = 0, dw_ = 0; double dLen_ = 0, dfl_ = 0, dfr_ = 0; bool dUsed_ = false;
    static constexpr int kChunk = 64; RingRoom room_; double rSize_ = -1, rDamp_ = -1, rIn_ = 1;

    double tgt_[NK], cur_[NK]; bool isSm_[NK];
    double smC_ = 0, gC_ = 0, cFast_ = 0, wasC_ = 1, pm_ = 1;
    int ms_[16], mt_[16]; double ma_[16]; int mx_[16][2]; double mxa_[16]; int nmx_ = 0, us_ = 0;
    double mg_[kMg * 3]; int mgN_ = 0;
    std::unique_ptr<V[]> pool_; struct Free { void operator()(float* p) const { std::free(p); } }; std::unique_ptr<float[], Free> comb_;
    unsigned to1_ = 0, to2_ = 0, idn_ = 0; double xfC_ = 0, kc_ = 0;                                        // what each LFO moves, the last note's number
    struct Speed { double ta = -1, td = -1, tr = -1, sr = 0, a = 0, d = 0, r = 0; } ec_[4];   // an envelope's times, and its speeds for them
    SongNotes notes_; double beat_ = 0, bpf_ = 0; long at_ = 0;
    double last_ = 60; uint32_t seed_ = 12345; long long t_ = 0;
    double nz_[7] = {0}, hd_ = 0;
    Os ol_, or_; double dl_ = 0, dr_ = 0, sl_ = 0;
    float cl_[8192], cr_[8192]; int cw_ = 0; double cph_ = 0, hl_ = 0, hr_ = 0;
};

REGISTER_AL_INSTRUMENT("venom", Ballistic);

}  // namespace inst
}  // namespace al
