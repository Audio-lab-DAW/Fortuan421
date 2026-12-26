// Ballistic and Wavetable, 25 Dec 2026: Spread, looping envelopes, LFO shapes and tools, LFOs as fast as a tone, unison in
// steps of the key, the phaser and the crusher of each note. Off they change nothing (inst_check and the presets), here they are on:
// they do what their tips say, nothing clicks, nothing folds back, nothing is allocated, the block size does not matter.
//   movement_check        (exit 0 = every check passed)
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <string>
#include <vector>
#include "../instrument.h"

static std::atomic<bool> gWatch{false};
static std::atomic<long> gMade{0};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"   // it does not see that new is ours too
#endif
void* operator new(std::size_t n) { if (gWatch) gMade++; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { if (gWatch) gMade++; return std::malloc(n ? n : 1); }
void operator delete(void* p) noexcept { if (gWatch) gMade++; std::free(p); }
void operator delete(void* p, std::size_t) noexcept { if (gWatch) gMade++; std::free(p); }

using namespace al::inst;
namespace {
int total = 0, fails = 0;
void check(const std::string& what, bool ok, double x) { total++; if (!ok) fails++; std::printf("%s %-78s %.6g\n", ok ? "ok  " : "FAIL", what.c_str(), x); }
using Vec = std::vector<float>;
struct Two { Vec l, r; };
const std::string SINE = "\"aw\":23,\"_wtua\":{\"k\":7,\"name\":\"t\",\"a\":[[0,1,0]],\"b\":[[0,0,0]]}";
const std::string V = "\"preset\":\"venom\",\"al\":0.8,\"bl\":0,\"fo\":0,\"dt\":0,\"s1\":1,\"a1\":0.001,\"r1\":0.005,\"cm\":0,\"arn\":0,\"brn\":0,\"vol\":0.5,\"mx\":[],";
const std::string W = "\"preset\":\"wtab\",\"wt\":\"u7\",\"_wtu\":{\"k\":7,\"name\":\"t\",\"a\":[[0,1,0]],\"b\":[[0,0,0]]},\"s\":1,\"a\":0.001,\"det\":0,\"cut\":18000,";
std::unique_ptr<Instrument> make(const std::string& kind, const std::string& js, double sr = 48000) {
    al::JValue v; std::string err; if (!al::parseJson("{" + js + "\"z\":0}", v, err)) std::printf("json: %s\n", err.c_str());
    auto I = makeInstrument(kind); I->prepare(sr); I->setTempo(120); I->setJson(v); return I;
}
Two play(Instrument& I, double secs, const std::vector<int>& notes, int block = 128, double sr = 48000, const std::function<void(double)>& each = nullptr) {
    Two o; o.l.resize((size_t)(secs * sr)); o.r.resize(o.l.size());
    for (int n : notes) I.noteOn(0, n, 1);
    for (size_t p = 0; p < o.l.size(); p += (size_t)block) { if (each) each((double)p / sr); I.songBeat((double)p / sr * 2, 2 / sr, true); I.process(&o.l[p], &o.r[p], (int)std::min<size_t>((size_t)block, o.l.size() - p)); }
    return o;
}
Two play(const std::string& kind, const std::string& js, double secs, const std::vector<int>& notes, const std::function<void(Instrument&, double)>& each = nullptr) {
    auto I = make(kind, js); return play(*I, secs, notes, 128, 48000, each ? std::function<void(double)>([&](double t) { each(*I, t); }) : nullptr);
}
double dB(double x) { return 20 * std::log10(std::max(x, 1e-12)); }
double rms(const Vec& x, double a, double b) { double s = 0; size_t i = (size_t)(a * 48000), e = std::min(x.size(), (size_t)(b * 48000)), n = e - i; for (; i < e; i++) s += (double)x[i] * x[i]; return std::sqrt(s / (double)n); }
double peak(const Two& o) { double m = 0; for (const Vec* x : {&o.l, &o.r}) for (float v : *x) m = std::isfinite(v) ? std::max(m, (double)std::fabs(v)) : 1e9; return m; }
double step(const Vec& x, double a, double b) { double m = 0; for (size_t i = (size_t)(a * 48000) + 1; i < std::min(x.size(), (size_t)(b * 48000)); i++) m = std::max(m, (double)std::fabs(x[i] - x[i - 1])); return m; }
// the third difference: what a smooth sound leaves nearly nothing of and a click does
double click(const Vec& x, double a, double b) { double m = 0; for (size_t i = (size_t)(a * 48000) + 3; i < std::min(x.size(), (size_t)(b * 48000)); i++) m = std::max(m, std::fabs((double)x[i] - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3])); return m; }
// one second of sound as lines 1 Hz apart (Blackman-Harris): how loud is one frequency, how loud is all that is not near the given ones
struct Lines {
    std::vector<double> p; double sum = 0;
    explicit Lines(const Vec& x, double from = .2, size_t N = 32768) {
        std::vector<std::complex<double>> a(N); const size_t o = (size_t)(from * 48000);
        for (size_t i = 0; i < N; i++) { const double t = 2 * M_PI * i / N; a[i] = x[o + i] * (.35875 - .48829 * std::cos(t) + .14128 * std::cos(2 * t) - .01168 * std::cos(3 * t)); }
        for (size_t i = 1, j = 0; i < N; i++) { size_t b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
        for (size_t L = 2; L <= N; L <<= 1) { const std::complex<double> w = std::polar(1.0, -2 * M_PI / (double)L); for (size_t i = 0; i < N; i += L) { std::complex<double> c = 1; for (size_t k = 0; k < L / 2; k++, c *= w) { auto u = a[i + k], v = a[i + k + L / 2] * c; a[i + k] = u + v; a[i + k + L / 2] = u - v; } } }
        p.resize(N / 2); for (size_t i = 0; i < N / 2; i++) { p[i] = std::norm(a[i]); sum += p[i]; }
    }
    double hz(size_t i) const { return (double)i * 48000 / (double)(p.size() * 2); }
    double at(double f) const { double s = 0; for (size_t i = 0; i < p.size(); i++) if (std::fabs(hz(i) - f) < 8) s += p[i]; return s; }
    double rest(const std::function<bool(double)>& mine) const { double s = 0; for (size_t i = 0; i < p.size(); i++) if (!mine(hz(i))) s += p[i]; return 10 * std::log10(std::max(s, 1e-30) / sum); }
};
double hzOf(int note) { return 440 * std::exp2((note - 69) / 12.0); }
std::string slot(int i, int s, int t, double a) { const std::string k = std::to_string(i); return "\"ms" + k + "\":" + std::to_string(s) + ",\"mt" + k + "\":" + std::to_string(t) + ",\"ma" + k + "\":" + std::to_string(a) + ","; }
bool near8(double f, double c) { return std::fabs(f - c) < 8; }
}  // namespace

int main() {
    // ---- envelopes that loop
    {
        auto rises = [](const Vec& x) { int n = 0; bool low = true; for (size_t i = 480; i + 480 < x.size(); i += 480) { double m = 0; for (size_t k = 0; k < 480; k++) m = std::max(m, (double)std::fabs(x[i + k])); if (low && m > .2) { n++; low = false; } if (m < .1) low = true; } return n; };
        const std::string e = V + SINE + ",\"a1\":0.02,\"d1\":0.105,\"s1\":0,";
        const Two one = play("venom", e, 2, {72}), loop = play("venom", e + "\"e1m\":1,", 2, {72}), sync = play("venom", e + "\"e1m\":1,\"elp\":4,", 2, {72}), down = play("venom", e + "\"s1\":1,\"e1m\":2,", 2, {72});
        check("an envelope once: one rise", rises(one.l) == 1, rises(one.l));
        check("Loop: every Attack + Decay a rise (0.125 s: 16 in 2 s)", std::abs(rises(loop.l) - 16) <= 1, rises(loop.l));
        const int want = rises(sync.l); check("Loop in the song's time: as many as the length says", want >= 2 && want <= 17, want);
        check("Loop to nothing: falls also with Sustain up", std::abs(rises(down.l) - 16) <= 1, rises(down.l));
        check("  no click in it (third difference against one rise)", click(loop.l, .1, 2) < 1.5 * click(one.l, 0, .1) + 1e-3, click(loop.l, .1, 2));
        auto I = make("venom", e + "\"e1m\":1,"); I->noteOn(0, 72, 1); Vec L(48000), R(48000); I->process(L.data(), R.data(), 24000); I->noteOff(0, 72); I->process(L.data(), R.data(), 48000);
        check("  after the key it ends as always", rms(L, .2, .9) < 1e-5, rms(L, .2, .9));
    }
    // ---- an LFO as a tone
    {
        const double f = hzOf(84);
        const Two am = play("venom", V + SINE + ",\"l1s\":0,\"l1h\":1,\"l1q\":150," + slot(0, 1, 14, .5), 1.2, {84});
        const Lines a(am.l);
        check("Tone at 150 Hz on Volume: only the note and one line either side (rest, dB)", a.rest([&](double x) { return near8(x, f) || near8(x, f - 150) || near8(x, f + 150); }) < -75, a.rest([&](double x) { return near8(x, f) || near8(x, f - 150) || near8(x, f + 150); }));
        check("  as loud as half of Amount says (-12 dB)", std::fabs(10 * std::log10(a.at(f + 150) / a.at(f)) + 12) < .3, 10 * std::log10(a.at(f + 150) / a.at(f)));
        // (also the lines under 0 Hz, turned round; an even swing in semitones lifts the middle a little)
        double mid = f; auto lines = [&](double x) { return std::fabs(std::remainder(x - mid, 200)) < 8 || std::fabs(std::remainder(x + mid, 200)) < 8; };
        const Lines b(play("venom", V + SINE + ",\"l1s\":0,\"l1h\":1,\"l1q\":200," + slot(0, 1, 8, .1), 1.2, {84}).l);
        { size_t top = 0; for (size_t i = 0; i < b.p.size(); i++) if (b.p[i] > b.p[top]) top = i; mid = b.hz(top); }
        check("Tone at 200 Hz on Pitch: every line on its place (rest, dB)", b.rest(lines) < -70, b.rest(lines));
        mid = f;
        const Lines c(play("venom", V + SINE + ",\"l1s\":0,\"l1h\":1,\"l1q\":200," + slot(0, 1, 11, .5), 1.2, {84}).l);
        check("Tone at 200 Hz on Level A (rest, dB)", c.rest(lines) < -75, c.rest(lines));
        const Lines d(play("venom", V + SINE + ",\"al\":0.03,\"fo\":1,\"ft\":1,\"fc\":1100,\"fr\":0.3,\"l1s\":0,\"l1h\":1,\"l1q\":200," + slot(0, 1, 1, .2), 1.2, {84}).l);
        check("Tone at 200 Hz on Cutoff (rest, dB)", d.rest(lines) < -70, d.rest(lines));
        const Lines s(play("venom", V + SINE + ",\"l1s\":3,\"l1h\":1,\"l1q\":200," + slot(0, 1, 14, .5), 1.2, {84}).l);
        check("  a square as the tone: what folds back (dB)", s.rest(lines) < -55, s.rest(lines));
        const Two sw = play("venom", V + SINE + ",\"l1s\":0,\"l1r\":5," + slot(0, 1, 11, .4), 1, {84}, [](Instrument& I, double t) { if (std::fabs(t - .5) < .0013) { I.set("l1h", 1); } });
        check("  switched on while a note sounds: no click (third difference)", click(sw.l, .4, .6) < 4 * click(sw.l, .2, .4) + 1e-3, click(sw.l, .4, .6));
        const Two slow = play("venom", V + SINE + ",\"l1s\":0,\"l1y\":0,\"l1r\":10," + slot(0, 2, 23, 1) + slot(1, 1, 14, .5) + "\"l2s\":3,\"l2y\":0,\"l2r\":0.5,", 1.2, {84});
        check("an LFO moves the other's speed: it plays, finite", peak(slow) < 2 && peak(slow) > .05, peak(slow));
    }
    // ---- shapes and tools at 200 turns a second and at the slowest
    {
        double top = 0; bool fin = true;
        for (int sh = 0; sh <= 12; sh++) for (int t = 0; t <= 10; t++) for (int a = 0; a < 3; a++) {
            const std::string n = std::to_string(t), m = std::to_string((t * 7 + sh) % 11), am = std::to_string(a * .5);
            const Two o = play("venom", V + SINE + ",\"l1s\":" + std::to_string(sh) + ",\"l1h\":1,\"l1q\":200,\"l1t\":" + n + ",\"l1ta\":" + am + ",\"l1u\":" + m + ",\"l1ua\":" + am + ",\"l1d\":" + am + "," + slot(0, 1, 14, 1), .1, {60});
            top = std::max(top, peak(o)); fin = fin && peak(o) < 1e8;
        }
        check("every shape through every tool at 200 a second: stays in its range (peak)", fin && top < 3, top);
    }
    // ---- Spread
    {
        const std::string u = V + "\"aw\":3,\"aun\":7,\"aud\":0.3,\"abl\":0.7,\"fo\":1,\"ft\":1,\"fc\":1800,\"fr\":0.2,\"sl\":0.3,\"nl\":0.05,";
        const Two off = play("venom", u, 2, {48, 55}), on = play("venom", u + slot(0, 21, 14, 1e-6), 2, {48, 55}), cut = play("venom", u + slot(0, 21, 1, .5), 2, {48, 55});
        const double d = dB(rms(on.l, .3, 2) / rms(off.l, .3, 2)), e = dB(rms(on.r, .3, 2) / rms(off.r, .3, 2));
        check("Spread linked with almost no amount: as loud as without (dB, left)", std::fabs(d) < .7, d); check("  right", std::fabs(e) < .7, e);
        const Lines a(cut.l), b(cut.r), c(on.l), g(on.r); auto up = [](const Lines& x) { double s = 0; for (size_t i = 0; i < x.p.size(); i++) if (x.hz(i) > 4000) s += x.p[i]; return 10 * std::log10(s / x.sum); };
        check("Spread to Cutoff: the voices on the right are brighter than those on the left (dB)", up(b) - up(a) > 3 && std::fabs(up(g) - up(c)) < 3, up(b) - up(a));
        const Two link = play("venom", u + SINE + ",\"nl\":0,\"al\":0.2,", 1.2, {48, 55}, [](Instrument& I, double t) { if (std::fabs(t - .6) < .0013) { I.set("ma0", .03); I.set("ms0", 21); I.set("mt0", 1); } });
        check("linked while notes sound: no click (third difference)", click(link.l, .59, .7) < 1.3 * std::max(click(link.l, .3, .59), click(link.l, .8, 1.2)), click(link.l, .59, .7) / click(link.l, .8, 1.2));
        const Two grow = play("venom", u + slot(0, 21, 1, .3), 1.6, {48, 55}, [](Instrument& I, double t) { if (std::fabs(t - .5) < .0013) I.set("aun", 3); if (std::fabs(t - .9) < .0013) I.set("aun", 16); if (std::fabs(t - 1.2) < .0013) I.set("ma0", 0); });
        check("Unison turned under Spread: no click", click(grow.l, .5, 1.5) < 1.7 * click(grow.l, .2, .5), click(grow.l, .5, 1.5) / click(grow.l, .2, .5));
        auto I = make("venom", u + slot(0, 21, 1, .3) + "\"maxv\":3,"); Vec L(48000), R(48000); for (int k = 0; k < 30; k++) { I->noteOn(0, 40 + k, 1); I->process(L.data(), R.data(), 480); I->noteOff(0, 40 + k); }
        I->process(L.data(), R.data(), 48000); I->process(L.data(), R.data(), 48000); check("after many quick notes all of them end", rms(L, 0, 1) < 1e-6, rms(L, 0, 1));
    }
    // ---- unison in steps of the key
    const std::string cmaj = "\"src\":\"chords\",\"kp\":2741,\"kr\":0,\"tl\":[0,2741,2,2708],";   // C major; from beat 2 on E, G, B, D, A... a set without C and F
    for (int k = 0; k < 2; k++) {
        const std::string kind = k ? "wtab" : "venom", js = (k ? W + "\"uni\":3,\"width\":0,\"ust\":2," : V + SINE + ",\"aun\":3,\"aud\":0,\"abl\":0,\"aks\":2,");
        const Lines a(play(kind, js + "\"src\":\"song\",\"kp\":2741,\"kr\":0,", 1.2, {60}).l);
        const double want = a.at(hzOf(57)) + a.at(hzOf(60)) + a.at(hzOf(64));
        check(kind + ": 3 voices, 2 steps round C in C major play A C E (what else there is, dB)", 10 * std::log10(1 - want / a.sum + 1e-12) < -45, 10 * std::log10(1 - want / a.sum + 1e-12));
        const Lines b(play(kind, js + (k ? "\"usd\":1," : "\"akd\":1,") + "\"src\":\"song\",\"kp\":2741,\"kr\":0,", 1.2, {60}).l);
        check("  Up: C E G", 10 * std::log10(1 - (b.at(hzOf(60)) + b.at(hzOf(64)) + b.at(hzOf(67))) / b.sum + 1e-12) < -45, 10 * std::log10(b.at(hzOf(67)) / b.sum));
        const Two m = play(kind, js + cmaj, 2, {64}); const Lines c(m.l, 0.2), d(m.l, 1.2);
        check("  the chord goes on while the key is down: other notes (share of the first C below, dB)", c.at(hzOf(60)) > .05 * c.sum && d.at(hzOf(60)) < 1e-3 * d.sum, 10 * std::log10(d.at(hzOf(60)) / d.sum));
        check("    without a click (third difference)", click(m.l, .95, 1.1) < 2.5 * std::max(click(m.l, .5, .9), click(m.l, 1.3, 1.9)), click(m.l, .95, 1.1) / std::max(click(m.l, .5, .9), click(m.l, 1.3, 1.9)));
    }
    // ---- each note's phaser and crusher
    {
        const std::string f = V + "\"aw\":0,\"fo\":1,\"fk\":0,";
        for (int ft = 9; ft <= 10; ft++) {
            double lo = 1e9, hi = 0; for (double c : {150.0, 1100.0, 8000.0}) for (double r : {0.0, .5, 1.0}) for (double g : {0.0, .5, 1.0}) {
                const Two o = play("venom", V + "\"aw\":3,\"fo\":1,\"ft\":" + std::to_string(ft) + ",\"fc\":" + std::to_string(c) + ",\"fr\":" + std::to_string(r) + ",\"fcl\":" + std::to_string(g) + ",", .3, {45}); lo = std::min(lo, rms(o.l, .1, .3)); hi = std::max(hi, peak(o)); }
            check(std::string(ft == 9 ? "Phaser" : "Crusher") + ": every setting sounds and stays under full (quietest rms)", lo > .01 && hi < 1.6, lo);
        }
        // the crusher: what it adds stands on its own lines (k * rate +- the note), nothing folds back between them
        const double rate = 6000, n = hzOf(84); auto own = [&](double x) { return std::fabs(std::fabs(std::remainder(x, rate)) - n) < 10; };
        const Lines c(play("venom", V + SINE + ",\"al\":0.03,\"fo\":1,\"fk\":0,\"fe\":0,\"fd\":0,\"ft\":10,\"fr\":0,\"fc\":" + std::to_string(rate / 2) + ",", 1.2, {84}).l);
        check("Crusher at 6 kHz: nothing but the steps' own lines (rest, dB)", c.rest(own) < -60, c.rest(own));
        const Lines p(play("venom", V + SINE + ",\"al\":0.03,\"fo\":1,\"fk\":0,\"fe\":0,\"fd\":0,\"ft\":9,\"fr\":0,\"fc\":" + std::to_string(n * 1.4) + ",", 1.2, {84}).l);
        check("Phaser: it adds no tones of its own (rest, dB)", p.rest([&](double x) { return near8(x, n); }) < -70, p.rest([&](double x) { return near8(x, n); }));
        const Two t = play("venom", f + "\"ft\":0,", 1, {48}, [](Instrument& I, double s) { const int k = (int)(s * 10); static int was = -1; if (k != was) { was = k; I.set("ft", k == 9 ? 0 : k + 1); } });
        check("Filter type changed while a note sounds: finite", peak(t) < 3, peak(t));
    }
    // ---- Wavetable's Spread
    {
        const std::string b = "\"preset\":\"wtab\",\"wt\":\"analog\",\"uni\":5,\"det\":9,\"width\":80,\"cut\":2500,\"s\":1,\"sub\":30,\"noise\":3,";
        const Two off = play("wtab", b, 1.5, {48}), on = play("wtab", b + "\"scut\":0.0001,", 1.5, {48});
        double m = 0; for (size_t i = 0; i < off.l.size(); i++) m = std::max(m, (double)std::fabs(off.l[i] - on.l[i]));
        check("wtab: Spread cutoff with almost no amount = without it (largest difference)", m < 1e-3, m);
        const Lines a(play("wtab", b + "\"scut\":60,", 1.5, {48}).l), c(play("wtab", b + "\"scut\":60,", 1.5, {48}).r); auto up = [](const Lines& x) { double s = 0; for (size_t i = 0; i < x.p.size(); i++) if (x.hz(i) > 3000) s += x.p[i]; return 10 * std::log10(s / x.sum); };
        check("wtab: Spread cutoff 60 %: brighter on the right (dB)", up(c) - up(a) > 5, up(c) - up(a));
        const Two t = play("wtab", b, 1.2, {48}, [](Instrument& I, double s) { if (std::fabs(s - .4) < .0013) I.set("scut", 50); if (std::fabs(s - .7) < .0013) I.set("spos", 80); if (std::fabs(s - .9) < .0013) { I.set("scut", 0); I.set("ust", 2); } });
        check("wtab: Spread and Steps turned while a note sounds: no click", click(t.l, .39, 1.2) < 2 * click(t.l, .2, .39), click(t.l, .39, 1.2) / click(t.l, .2, .39));
    }
    // ---- everything at once: block size, rates, allocation, extremes, cost
    const std::string all = V + "\"aw\":3,\"bw\":5,\"bl\":0.6,\"aun\":8,\"bun\":5,\"aud\":0.3,\"bud\":0.2,\"abl\":0.6,\"aks\":1,\"bks\":2,\"fo\":1,\"ft\":9,\"fc\":1100,\"fr\":0.5,\"fcl\":0.4,\"e2m\":1,\"e1m\":1,\"a1\":0.01,\"s1\":0.4,\"l1s\":9,\"l1h\":1,\"l1q\":90,\"l1t\":8,\"l2t\":3,\"l2s\":11," + slot(0, 21, 1, .4) + slot(1, 1, 8, .05) + slot(2, 21, 23, .3) + slot(3, 2, 2, .3) + slot(4, 21, 4, .5) + cmaj;
    {
        auto A = make("venom", all), B = make("venom", all); const Two a = play(*A, 1, {48, 55, 64}, 512), b = play(*B, 1, {48, 55, 64}, 37);
        double m = 0; for (size_t i = 0; i < a.l.size(); i++) m = std::max(m, (double)std::fabs(a.l[i] - b.l[i]));
        check("blocks of 37 and 512 samples: the same sound (largest difference)", m < 2e-3, m);
        double r0 = 0, r1 = 0; for (double sr : {44100.0, 96000.0}) { auto I = make("venom", all, sr); const Two o = play(*I, 1, {48, 55, 64}, 128, sr); double s = 0; for (float x : o.l) s += (double)x * x; (sr < 5e4 ? r0 : r1) = std::sqrt(s / o.l.size()); }
        check("44.1 and 96 kHz: as loud (dB)", std::fabs(dB(r0 / r1)) < 1, dB(r0 / r1));
        for (const char* kind : {"venom", "wtab"}) {
            auto I = make(kind, kind[0] == 'v' ? all : W + cmaj + "\"uni\":5,"); Vec L(512), R(512); uint32_t q = 7; double top = 0; gMade = 0;
            auto rnd = [&] { q = q * 1664525u + 1013904223u; return (q >> 8) / 16777216.0; };
            for (int k = 0; k < 1500; k++) {
                if (k % 7 == 0) I->noteOn((int)(rnd() * 500), 30 + (int)(rnd() * 60), .3 + .7 * rnd());
                if (k % 9 == 0) for (int n = 30; n < 90; n += 2) I->noteOff(0, n);
                for (int c = 0; c < 3; c++) { const ParamInfo& P = I->params()[(size_t)(rnd() * I->params().size())]; if (P.key == "vol" || P.key == "og" || P.key == "gain") continue; const double x = rnd(); I->set(P.key, x < .2 ? P.min : x > .8 ? P.max : P.min + (P.max - P.min) * rnd()); }
                if (kind[0] == 'v' && k % 5 == 0) { const std::string n = std::to_string((int)(rnd() * 16)); const double s = std::floor(rnd() * 22), t = std::floor(rnd() * 26), a = rnd() * 2 - 1; gWatch = false; I->set("ms" + n, s); I->set("mt" + n, t); I->set("ma" + n, a); }
                gWatch = true; I->process(L.data(), R.data(), 512); gWatch = false;
                for (int i = 0; i < 512; i++) top = std::isfinite(L[i]) && std::isfinite(R[i]) ? std::max({top, (double)std::fabs(L[i]), (double)std::fabs(R[i])}) : 1e9;
            }
            check(std::string(kind) + ": every dial thrown about for 16 s: finite, bounded (peak)", top < 20, top); check("  nothing allocated or freed", gMade == 0, (double)gMade);
        }
    }
    for (int c = 0; c < 4; c++) {
        const char* what[4] = {"3 notes, 8 + 5 voices, as it was", "  with Spread", "  with everything on", "wtab, 5 voices, Spread and key"};
        const std::string js[4] = {V + "\"aw\":3,\"bw\":5,\"bl\":0.6,\"aun\":8,\"bun\":5,\"fo\":1,", V + "\"aw\":3,\"bw\":5,\"bl\":0.6,\"aun\":8,\"bun\":5,\"fo\":1," + slot(0, 21, 1, .4), all, W + cmaj + "\"uni\":5,\"ust\":2,\"scut\":40,\"spos\":50,"};
        auto I = make(c == 3 ? "wtab" : "venom", js[c]); const auto t0 = std::chrono::steady_clock::now(); play(*I, 1.5, {48, 55, 64});
        std::printf("     %-40s %.1f ms a second\n", what[c], std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 1.5);
    }
    std::printf("movement_check: %d of %d %s\n", total - fails, total, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
