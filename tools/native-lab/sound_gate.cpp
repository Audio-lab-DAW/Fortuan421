// The sound rules for a new device, in one command (25 Dec 2026; the rules: Ilja's "world class", listed in docs/native-ui/sound-gate.md).
// Plays every preset of the named effects and instruments as the engine does and prints one table; a value past its limit has a
// mark behind it, and the program ends with 1. It measures, it does not judge: a device that is dirty on purpose says so in its PR.
//
//   ninja -C BUILD sound_gate && BUILD/sound_gate native/app/devices/catalog.json TYPE [TYPE ...] [--quick] [--not fold,loud,...] [--threads N]
//
// --quick leaves out click and rest. --not: values that say nothing for this device (fold for one that moves time or pitch).
//
// Effects                                                            limit
//   peak    dBFS, a plucked chord and a bass at about -5 dBFS        +6
//   loud    LUFS of the output against the input                     +2.5  (the presets' own tool: fx_preset_loudness.py)
//   fold    what is no harmonic of a 997 Hz / 6311 Hz tone, dB       -70   (time and pitch devices cannot be read this way)
//   click   a dial jumps from end to end under a held chord: the     -40
//           highest moment above 4 kHz against the chord, dB
//   dry     Mix at 0 against the input, dB                           -100
//   rate    worst octave band at 44.1 and 96 kHz against 48, dB      1.5   (up to 14 kHz)
//   block   the render in blocks of 512 against 128, dB              -60
//   mono    what the sum of both sides loses against the sides, dB   3
//   rest    dB of the last second, 20 s after the sound stopped      -90
//   ms      ms of one core per second of sound, while sound runs     25 (median 25, worst 45 is the aim)
// Instruments: peak, fold (the notes A2 and C7: what is no harmonic of the note), click, rate, block, mono, rest, ms (four notes), dc
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include "../../native/instruments/instrument.h"
#include "../../native/dsp/al_loudness.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
namespace al { void registerCoreDevices(); }
using namespace al;

using Buf = std::vector<float>;
struct Snd { Buf L, R; explicit Snd(size_t n = 0) : L(n), R(n) {} size_t n() const { return L.size(); } };
static const double kTau = 6.283185307179586;
static double db(double x) { return 20 * std::log10(x + 1e-12); }

// ---- the test sounds
static Snd plucked(double sr, double sec, double stop) {
    Snd s((size_t)(sec * sr));
    for (size_t i = 0; i < s.n(); i++) {
        const double t = i / sr; if (t >= stop) break;
        const double p = std::fmod(t, .25), e = std::min(1.0, p / .004) * std::exp(-p / .11), q = std::fmod(t, .5), b = std::min(1.0, q / .004) * std::exp(-q / .2), out = std::min(1.0, (stop - t) / .02);
        const double bass = .3 * b * std::sin(kTau * 55 * t);
        s.L[i] = (float)(out * (bass + .22 * e * (std::sin(kTau * 220 * t) + .5 * std::sin(kTau * 331 * t) + .3 * std::sin(kTau * 1490 * t) + .12 * std::sin(kTau * 6010 * t))));
        s.R[i] = (float)(out * (bass + .22 * e * (std::sin(kTau * 220 * t + .4) + .5 * std::sin(kTau * 331 * t) + .3 * std::sin(kTau * 1490 * t + 1.1) + .12 * std::sin(kTau * 6010 * t + .5))));
    }
    return s;
}
static Snd held(double sr, double sec) {   // no attacks: every corner in the output is the device's own
    Snd s((size_t)(sec * sr));
    for (size_t i = 0; i < s.n(); i++) { const double t = i / sr, e = std::min(1.0, t / .2);
        s.L[i] = (float)(.1 * e * (std::sin(kTau * 110 * t) + std::sin(kTau * 165 * t) + std::sin(kTau * 220 * t))); s.R[i] = (float)(.1 * e * (std::sin(kTau * 110 * t + .3) + std::sin(kTau * 165 * t) + std::sin(kTau * 220 * t + .7))); }
    return s;
}
static Snd tone(double sr, double sec, double f, double a) { Snd s((size_t)(sec * sr)); for (size_t i = 0; i < s.n(); i++) s.L[i] = s.R[i] = (float)(a * std::min(1.0, i / (.05 * sr)) * std::sin(kTau * f * i / sr)); return s; }

// ---- the devices
struct Case { std::string type, name; bool inst; JValue p; std::vector<std::pair<std::string, std::pair<double, double>>> dials; };
static void put(JValue& o, const std::string& k, const JValue& v) { for (auto& q : o.o) if (q.first == k) { q.second = v; return; } o.o.push_back({k, v}); }
static JValue number(double x) { JValue v; v.t = JValue::Number; v.n = x; return v; }
static JValue one(const std::string& k, const JValue& v) { JValue o; o.t = JValue::Object; o.o.push_back({k, v}); return o; }

struct Jump { double at; std::string key; double v; };
static Snd effect(const Case& c, const JValue& p, const Snd& in, double sr, int B, const Jump* j = nullptr, int* late = nullptr, double* ms = nullptr) {
    RenderContext x; x.sampleRate = sr; x.bpm = 120; x.quantum = B; AppRandom rnd; x.appRandom = &rnd;
    auto proc = deviceRegistry()[c.type](x); proc->init(p); proc->ready(); Processor* dev = proc.get(); WorkletShell d(std::move(proc), x);
    Snd o(in.n() - in.n() % (size_t)B); const long at = j ? (long)(j->at * sr) / B * B : -1;
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t f = 0; f < o.n(); f += (size_t)B) { if ((long)f == at) d.set(one(j->key, number(j->v))); x.currentFrame = (double)f; d.process(&in.L[f], &in.R[f], &o.L[f], &o.R[f], B); }
    if (ms) *ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / (o.n() / sr);
    if (late) *late = dev->lookAhead();
    return o;
}
struct Play { std::vector<int> keys; double on, sec; };
static Snd play(const Case& c, const JValue& p, const Play& y, double sr, int B, const Jump* j = nullptr, double* ms = nullptr) {
    auto I = inst::makeInstrument(c.type); I->prepare(sr); I->setJson(p); I->setTempo(120);
    Snd o((size_t)(y.sec * sr) / (size_t)B * (size_t)B); const long at = j ? (long)(j->at * sr) / B * B : -1, off = (long)(y.on * sr);   // the notes end on this frame, whatever the block: otherwise "block" measures the gate itself
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t f = 0; f < o.n(); f += (size_t)B) {
        if (!f) for (int k : y.keys) I->noteOn(0, k, .8);
        if (off >= (long)f && off < (long)f + B) for (int k : y.keys) I->noteOff((int)(off - (long)f), k);
        if ((long)f == at) I->set(j->key, j->v);
        I->songPos((long)f, 0); I->songBeat(f / sr * 2, 2 / sr, true); I->process(&o.L[f], &o.R[f], B);
    }
    if (ms) *ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / (o.n() / sr);
    return o;
}

// ---- the measures
static double peak(const Snd& s) { double m = 0; for (size_t i = 0; i < s.n(); i++) { if (!std::isfinite(s.L[i]) || !std::isfinite(s.R[i])) return NAN; m = std::max(m, (double)std::max(std::fabs(s.L[i]), std::fabs(s.R[i]))); } return db(m); }
static double rms(const Buf& a, size_t from, size_t to) { double e = 0; for (size_t i = from; i < to && i < a.size(); i++) e += (double)a[i] * a[i]; return std::sqrt(e / std::max<size_t>(1, to - from)); }
static double lufs(const Snd& s, double sr, size_t n) {
    dsp::Biquad a[2], h[2]; double e = 0;
    for (int ch = 0; ch < 2; ch++) { dsp::kWeighting(sr, a[ch], h[ch]); const Buf& x = ch ? s.R : s.L; for (size_t i = 0; i < n && i < x.size(); i++) { const double y = h[ch].run(a[ch].run((double)x[i])); e += y * y; } }
    return dsp::energyToLufs(e / (double)n);
}
static void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { const std::complex<double> w = std::polar(1.0, -kTau / (double)len);
        for (size_t i = 0; i < n; i += len) { std::complex<double> z(1); for (size_t k = 0; k < len / 2; k++) { const auto u = a[i + k], v = a[i + k + len / 2] * z; a[i + k] = u + v; a[i + k + len / 2] = u - v; z *= w; } } }
}
static std::vector<double> power(const Buf& x, size_t from, size_t N, size_t len = 0) {   // len samples, then nothing
    if (!len) len = N;
    std::vector<std::complex<double>> a(N);
    for (size_t i = 0; i < len; i++) { const double t = kTau * i / len, w = .35875 - .48829 * std::cos(t) + .14128 * std::cos(2 * t) - .01168 * std::cos(3 * t); a[i] = (from + i < x.size() ? x[from + i] : 0.f) * w; }
    fft(a); std::vector<double> p(N / 2); for (size_t i = 0; i < N / 2; i++) p[i] = std::norm(a[i]); return p;
}
// what is no harmonic of f (and not under 20 Hz), against the whole; f 0: looked for near `guess`
static double fold(const Snd& s, double sr, double f, double guess = 0) {
    const size_t N = 65536; if (s.n() < N) return NAN; const auto p = power(s.L, s.n() - N, N); const double bin = sr / N;
    if (f <= 0) { size_t b = (size_t)(guess * .9 / bin); for (size_t i = b; i < (size_t)(guess * 1.1 / bin); i++) if (p[i] > p[b]) b = i; const double a = std::log(p[b - 1] + 1e-300), m = std::log(p[b] + 1e-300), c = std::log(p[b + 1] + 1e-300); f = (b + .5 * (a - c) / (a - 2 * m + c + 1e-300)) * bin; }
    double all = 0, bad = 0;
    for (size_t i = (size_t)(20 / bin) + 1; i < p.size(); i++) { all += p[i]; const double h = i * bin / f; if (std::fabs(h - std::round(h)) * f > 6 * bin + 2e-4 * i * bin || std::round(h) < 1) bad += p[i]; }
    return all < 1e-20 ? NAN : 10 * std::log10(bad / all + 1e-20);
}
// a click: the highest moment above 4 kHz, where the held chord has nothing
static Buf crisp(const Snd& s, double sr) {
    Buf o(s.n()); for (const Buf* x : {&s.L, &s.R}) { auto a = dsp::Biquad::highpass(4000, .541, sr), b = dsp::Biquad::highpass(4000, 1.307, sr); for (size_t i = 0; i < s.n(); i++) o[i] = std::max(o[i], (float)std::fabs(b.run(a.run((double)(*x)[i])))); }
    return o;
}
static double most(const Buf& x, size_t from, size_t to) { float m = 0; for (size_t i = from; i < to && i < x.size(); i++) m = std::max(m, x[i]); return m; }
static double bandsOff(const Snd& a, double sa, const Snd& b, double sb) {   // the worst octave band, dB; bands that hold little are left out
    auto bands = [](const Snd& s, double sr) {
        std::vector<double> o(8, 0); const size_t len = (size_t)(.5 * sr), N = 65536;   // half a second at every rate, filled up with nothing
        for (const Buf* x : {&s.L, &s.R}) for (int k = 0; (size_t)(k * .25 * sr) + len <= s.n(); k++) { const auto p = power(*x, (size_t)(k * .25 * sr), N, len); for (size_t i = 1; i < p.size(); i++) { const double f = i * sr / N; if (f >= 55 && f <= 14000) o[(size_t)std::min(7.0, std::floor(std::log2(f / 55)))] += p[i] / sr; } }
        return o; };
    auto x = bands(a, sa), y = bands(b, sb); double top = 0, w = 0; for (double v : x) top = std::max(top, v);
    for (int i = 0; i < 8; i++) if (x[(size_t)i] > top * 1e-4) w = std::max(w, std::fabs(10 * std::log10((x[(size_t)i] + 1e-30) / (y[(size_t)i] + 1e-30))));
    return w;
}
static double against(const Snd& a, const Snd& b, size_t late = 0) { double e = 0, x = 0; for (size_t i = 0; i + late < std::min(a.n(), b.n() + late) && i + late < a.n() && i < b.n(); i++) { const double d = (double)a.L[i + late] - b.L[i], g = (double)a.R[i + late] - b.R[i]; e += d * d + g * g; x += (double)b.L[i] * b.L[i] + (double)b.R[i] * b.R[i]; } return 10 * std::log10((e + 1e-30) / (x + 1e-30)); }
static double monoLoss(const Snd& s) { double m = 0, x = 0; for (size_t i = 0; i < s.n(); i++) { const double c = .5 * ((double)s.L[i] + s.R[i]); m += c * c; x += .5 * ((double)s.L[i] * s.L[i] + (double)s.R[i] * s.R[i]); } return x < 1e-12 ? 0 : -10 * std::log10(m / x + 1e-12); }

struct Row { double peak = NAN, loud = NAN, f1 = NAN, f2 = NAN, click = NAN, dry = NAN, rate = NAN, block = NAN, mono = NAN, rest = NAN, dc = NAN, ms = NAN; std::string dial; };
static bool gQuick = false;
static std::set<std::string> gNot;
static void clicks(const Case& c, Row& r, const std::function<Snd(const JValue&, const Jump*)>& run) {
    const double sr = 48000, at = .8; const size_t a = (size_t)(at * sr) - 128, b = a + (size_t)(.05 * sr);
    const Snd base = run(c.p, nullptr); const double calm = most(crisp(base, sr), a / 2, a), loud = std::max(rms(base.L, a / 2, a), .01); r.click = -120;
    for (auto& d : c.dials) for (double v : {d.second.first, d.second.second}) {
        const JValue* was = c.p.get(d.first); if (was && was->t == JValue::Number && std::fabs(was->n - v) < 1e-9) continue;
        const Jump j{at, d.first, v}; const Snd s = run(c.p, &j); const Buf h = crisp(s, sr);
        const double own = std::max(calm, most(h, b + (size_t)(.2 * sr), b + (size_t)(.45 * sr))), m = most(h, a, b);   // the device's own brightness before and after
        if (m > 1.5 * own) { const double q = db(m / std::max(loud, rms(s.L, b, b + (size_t)(.3 * sr)))); if (q > r.click) { r.click = q; r.dial = d.first; } }
    }
}
static Row measureEffect(const Case& c) {
    Row r; const double sr = 48000; int late = 0; const Snd in = plucked(sr, 5, 4); const Snd o = effect(c, c.p, in, sr, 128, nullptr, &late);
    r.peak = peak(o); if (std::isnan(r.peak)) return r;
    r.loud = lufs(o, sr, (size_t)(4 * sr)) - lufs(in, sr, (size_t)(4 * sr)); r.mono = monoLoss(o) - monoLoss(in);
    r.f1 = fold(effect(c, c.p, tone(sr, 2.5, 997, .5), sr, 128), sr, 997); r.f2 = fold(effect(c, c.p, tone(sr, 2.5, 6311, .5), sr, 128), sr, 6311);
    if (c.p.get("mix")) { JValue p = c.p; put(p, "mix", number(0)); r.dry = against(effect(c, p, in, sr, 128), in, (size_t)late); }
    r.rate = std::max(bandsOff(o, sr, effect(c, c.p, plucked(44100, 5, 4), 44100, 128), 44100), bandsOff(o, sr, effect(c, c.p, plucked(96000, 5, 4), 96000, 128), 96000));
    r.block = against(effect(c, c.p, in, sr, 512), o);
    if (!gQuick) { const Snd t = effect(c, c.p, plucked(sr, 22, 2), sr, 128); r.rest = db(rms(t.L, t.n() - (size_t)sr, t.n())); const Snd h = held(sr, 1.4); clicks(c, r, [&](const JValue& p, const Jump* j) { return effect(c, p, h, sr, 128, j); }); }
    return r;
}
static Row measureInstrument(const Case& c) {
    Row r; const double sr = 48000; const Play y{{48, 55, 60, 64}, 2.5, 4}; const Snd o = play(c, c.p, y, sr, 128);
    r.peak = peak(o); if (std::isnan(r.peak)) return r;
    r.mono = monoLoss(o); { double s = 0; for (size_t i = 0; i < o.n(); i++) s += o.L[i]; r.dc = db(std::fabs(s / o.n())); }
    r.f1 = fold(play(c, c.p, {{45}, 3, 2.5}, sr, 128), sr, 0, 110); r.f2 = fold(play(c, c.p, {{96}, 3, 2.5}, sr, 128), sr, 0, 2093);
    r.rate = std::max(bandsOff(o, sr, play(c, c.p, y, 44100, 128), 44100), bandsOff(o, sr, play(c, c.p, y, 96000, 128), 96000)); r.block = against(play(c, c.p, y, sr, 512), o);
    if (!gQuick) { const Snd t = play(c, c.p, {{48, 55, 60, 64}, 1, 21}, sr, 128); r.rest = db(rms(t.L, t.n() - (size_t)sr, t.n())); clicks(c, r, [&](const JValue& p, const Jump* j) { return play(c, p, {{45, 57}, 2, 1.4}, sr, 128, j); }); }
    return r;
}

int main(int argc, char** argv) {
    std::set<std::string> want; std::string cat; int threads = (int)std::max(1u, std::thread::hardware_concurrency());
    for (int i = 1; i < argc; i++) { const std::string a = argv[i]; if (a == "--quick") gQuick = true; else if (a == "--not" && i + 1 < argc) { std::stringstream l(argv[++i]); for (std::string w; std::getline(l, w, ',');) gNot.insert(w); } else if (a == "--threads" && i + 1 < argc) threads = std::atoi(argv[++i]); else if (cat.empty()) cat = a; else want.insert(a); }
    std::ifstream f(cat); std::stringstream ss; ss << f.rdbuf(); JValue C; std::string err;
    if (want.empty() || !parseJson(ss.str(), C, err)) { std::fprintf(stderr, "usage: sound_gate CATALOG.json TYPE [TYPE ...] [--quick] [--threads N]  %s\n", err.c_str()); return 2; }
    registerCoreDevices(); std::vector<Case> cases;
    for (const char* part : {"fx", "inst"}) for (auto& d : C[part].a) {
        const std::string type = d["type"].str(); const bool in = !std::strcmp(part, "inst"); if (!want.count(type)) continue;
        if (in ? !inst::instrumentRegistry().count(type) : !deviceRegistry().count(type)) { std::printf("%s: the engine does not know it\n", type.c_str()); return 1; }
        Case c; c.type = type; c.inst = in; c.p.t = JValue::Object;
        for (const FxDefault& q : kFxDefaults) if (!in && q.type && type == q.type) put(c.p, q.key, number(q.v));
        for (auto& q : d["p"].a) { const auto& s = q["s"].a; if (s.size() < 3) continue; put(c.p, q["k"].str(), s[2]); c.dials.push_back({q["k"].str(), {s[0].num(), s[1].num()}}); }
        for (auto& q : d["sel"].a) { JValue v = q["def"]; if (v.t == JValue::Undefined && !q["o"].a.empty()) v = q["o"].a[0].a[0]; if (v.t != JValue::Undefined) put(c.p, q["k"].str(), v); }
        const size_t before = cases.size();
        for (auto& q : d["presets"].a) { Case k = c; k.name = q["name"].str(); for (auto& v : q["v"].o) put(k.p, v.first, v.second); cases.push_back(k); }
        if (cases.size() == before) { c.name = "(start values)"; cases.push_back(c); }
    }
    if (cases.empty()) { std::printf("none of these types is in the catalog\n"); return 2; }
    std::vector<Row> rows(cases.size()); std::atomic<size_t> next{0}; std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) pool.emplace_back([&] { for (size_t i; (i = next++) < cases.size();) rows[i] = cases[i].inst ? measureInstrument(cases[i]) : measureEffect(cases[i]); });
    for (auto& t : pool) t.join();
    for (size_t i = 0; i < cases.size(); i++) {   // the cost alone, best of two
        double best = 1e9; for (int k = 0; k < 2; k++) { double ms = 0; if (cases[i].inst) play(cases[i], cases[i].p, {{48, 55, 60, 64}, 3, 2}, 48000, 128, nullptr, &ms); else effect(cases[i], cases[i].p, plucked(48000, 2, 2), 48000, 128, nullptr, nullptr, &ms); best = std::min(best, ms); } rows[i].ms = best; }
    int bad = 0; std::string type;
    auto cell = [&](const char* what, double v, bool over) { over = over && !gNot.count(what); if (std::isnan(v)) std::printf("      -  "); else { std::printf("%7.1f", v); std::printf(over ? "! " : "  "); bad += over; } };
    for (size_t i = 0; i < cases.size(); i++) {
        const Case& c = cases[i]; const Row& r = rows[i];
        if (type != c.type) { type = c.type; std::printf("\n%-40s   peak     loud   fold 1k  fold 6k   click    dry      rate    block     mono     rest     ms       dc\n", type.c_str()); }
        std::printf("%-38.38s ", c.name.c_str());
        if (std::isnan(r.peak)) { std::printf("NOT A NUMBER in the sound\n"); bad++; continue; }
        cell("peak", r.peak, r.peak > 6 || r.peak < -60); cell("loud", r.loud, r.loud > 2.5); cell("fold", r.f1, r.f1 > -70); cell("fold", r.f2, r.f2 > -70); cell("click", r.click, r.click > -40); cell("dry", r.dry, r.dry > -100);
        cell("rate", r.rate, r.rate > 1.5); cell("block", r.block, r.block > -60); cell("mono", r.mono, r.mono > 3); cell("rest", r.rest, r.rest > -90); cell("ms", r.ms, r.ms > (c.inst ? 45 : 25)); cell("dc", r.dc, r.dc > -50);
        std::printf("%s\n", r.click > -40 ? r.dial.c_str() : "");
    }
    std::printf("\n%zu presets, %d values past their limit\n", cases.size(), bad);
    return bad ? 1 : 0;
}
