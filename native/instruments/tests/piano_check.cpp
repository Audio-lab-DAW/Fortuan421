// piano_check (22 Dec 2026): what the Piano ('pno') must keep doing. In tune, a knock before the strings, every noise slider heard
// on its own and in front of the note at 100 %, softer blows darker, three different instruments, the same sound at every block
// size, no NaN at any rate, and light enough for a pedalled 40-key wash.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
#include "../instrument.h"

using namespace al::inst;
typedef std::vector<float> Buf;
struct Ev { double t; int kind, a; double v; };   // 1 on, 0 off, 2 controller
static int fails = 0;
static void check(bool ok, const char* what, double a = 0, double b = 0) { std::printf("%s %s (%.4g, %.4g)\n", ok ? "ok  " : "FAIL", what, a, b); if (!ok) fails++; }

static Buf play(double len, const std::vector<std::pair<std::string, double>>& set, const std::vector<Ev>& ev, int sr = 48000, int block = 128) {
    std::unique_ptr<Instrument> I = makeInstrument("pno"); I->prepare(sr); for (auto& s : set) I->set(s.first, s.second);
    const long n = (long)(len * sr); Buf L((size_t)n), R((size_t)n); size_t k = 0;
    for (long f = 0; f < n; f += block) {
        const int m = (int)std::min<long>(block, n - f);
        for (; k < ev.size() && (long)(ev[k].t * sr) < f + m; k++) {
            const int off = (int)std::max(0L, (long)(ev[k].t * sr) - f);
            if (ev[k].kind == 1) I->noteOn(off, ev[k].a, ev[k].v); else if (ev[k].kind == 0) I->noteOff(off, ev[k].a); else I->control(1, ev[k].a, ev[k].v);
        }
        I->process(L.data() + f, R.data() + f, m);
    }
    for (long i = 0; i < n; i++) L[(size_t)i] = .5f * (L[(size_t)i] + R[(size_t)i]);
    return L;
}
static double rms(const Buf& x, double a, double b, int sr = 48000) { double s = 0; const size_t i0 = (size_t)(a * sr), i1 = std::min(x.size(), (size_t)(b * sr)); for (size_t i = i0; i < i1; i++) s += (double)x[i] * x[i]; return std::sqrt(s / (double)std::max<size_t>(1, i1 - i0)); }
static double tone(const Buf& x, double f, double a, double b, int sr = 48000) {   // level at one frequency (Hann window)
    double re = 0, im = 0; const size_t i0 = (size_t)(a * sr), i1 = (size_t)(b * sr); const double n = (double)(i1 - i0), w = 6.283185307179586 * f / sr;
    for (size_t i = i0; i < i1; i++) { const double h = .5 - .5 * std::cos(6.283185307179586 * (double)(i - i0) / n); re += h * x[i] * std::cos(w * (double)i); im += h * x[i] * std::sin(w * (double)i); }
    return 4 * std::sqrt(re * re + im * im) / n;
}
static Buf minus(const Buf& a, const Buf& b) { Buf o(a.size()); for (size_t i = 0; i < o.size(); i++) o[i] = a[i] - b[i]; return o; }

int main() {
    typedef std::vector<std::pair<std::string, double>> Set;
    const Set dry = {{"room", 0}, {"board", 0}, {"hnoise", 0}, {"knoise", 0}, {"dnoise", 0}, {"pnoise", 0}};
    auto with = [&](const char* k, double v) { Set s = dry; s.push_back({k, v}); return s; };
    const std::vector<Ev> mid = {{.05, 1, 60, .8}, {.6, 0, 60, 0}};
    // in tune: the strongest frequency near middle C, A4 and, for A2, its second partial (a bass string's first one is pulled by the soundboard)
    for (const auto& [key, hz] : {std::pair<int, double>{60, 261.63}, {69, 440.0}, {45, 220.0}}) for (double size : {100., 75., 20.}) {
        const Buf x = play(1.6, with("size", size), {{0, 1, key, .7}}); double best = 0, at = 0;
        for (double c = -40; c <= 40; c += 1) { const double f = hz * std::pow(2, c / 1200), v = tone(x, f, .1, 1.5); if (v > best) { best = v; at = c; } }
        check(std::fabs(at) <= 9, "in tune, cents off", at, key);
    }
    const Buf note = play(1.2, dry, mid); const double body = rms(note, .05, .13);
    // the noises: heard at the defaults' place, in front of the note at 100 %
    const Buf h = minus(play(1.2, with("hnoise", 100), mid), note), h35 = minus(play(1.2, with("hnoise", 35), mid), note);
    check(rms(h, .05, .13) > body, "hammer noise 100 % is louder than the note's start", rms(h, .05, .13), body);
    check(rms(h35, .05, .13) > .1 * body && rms(h35, .05, .13) < .6 * body, "hammer noise 35 %: as in the recording", rms(h35, .05, .13), body);
    const Buf k = minus(play(1.2, with("knoise", 100), mid), note); check(rms(k, .05, .2) > .6 * rms(note, .05, .2), "key noise 100 % stands beside the note", rms(k, .05, .2), rms(note, .05, .2));
    check(rms(k, .6, .8) > .01, "the key coming up is heard", rms(k, .6, .8));
    const Buf d = minus(play(1.2, with("dnoise", 100), mid), note); check(rms(d, .6, .75) > rms(note, .6, .75), "damper noise 100 % is louder than the note it stops", rms(d, .6, .75), rms(note, .6, .75));
    const Buf p = play(1.2, with("pnoise", 100), {{.1, 2, 64, 1}, {.7, 2, 64, 0}}); check(rms(p, .1, .3) > .01 && rms(p, .7, .9) > .004, "pedal down and up are heard", rms(p, .1, .3), rms(p, .7, .9));
    check(rms(play(.5, dry, {{.1, 2, 64, 1}}), 0, .5) == 0, "all noises at 0 %: a pedal alone is silent");
    // softer is darker
    auto bright = [&](double v) { const Buf x = play(.8, dry, {{0, 1, 48, v}}); double hi = 0, lo = 0; for (int n = 1; n <= 24; n++) { const double t = tone(x, 130.81 * n * std::sqrt(1 + 1.2e-4 * n * n), .05, .3); (n > 6 ? hi : lo) += t * t; } return 10 * std::log10(hi / lo); };
    const double soft = bright(.25), loud = bright(.95); check(loud > soft + 5, "a hard blow is brighter (dB of overtones above the 6th)", soft, loud);
    // the note dies away in two stages, and the damper stops it
    const Buf lng = play(4, dry, {{0, 1, 60, .8}}); const double fall1 = 20 * std::log10(rms(lng, .05, .15) / rms(lng, .55, .65)) * 2, fall2 = 20 * std::log10(rms(lng, 2, 2.4) / rms(lng, 3.4, 3.8)) / 1.4;
    check(fall1 > fall2 && fall2 > 1, "falls fast, then slowly (dB a second)", fall1, fall2);
    check(rms(note, 1, 1.2) < .02 * rms(note, .4, .6), "the damper stops the string", rms(note, 1, 1.2));
    const Buf ped = play(3, dry, {{0, 2, 64, 1}, {.05, 1, 48, .8}, {.4, 0, 48, 0}}); check(rms(ped, 2, 3) > .002, "the pedal keeps it ringing", rms(ped, 2, 3));
    // three instruments
    const Buf a = play(.6, with("size", 100), mid), b = play(.6, with("size", 75), mid), c = play(.6, with("size", 20), mid);
    check(rms(minus(a, b), .05, .6) > .3 * rms(a, .05, .6) && rms(minus(b, c), .05, .6) > .3 * rms(b, .05, .6), "Body plays three different pianos");
    // every key, every rate, every block size
    std::vector<Ev> all; for (int q = 21; q <= 108; q++) { all.push_back({.02 * (q - 21), 1, q, .3 + .7 * ((q * 7) % 10) / 10.}); all.push_back({.02 * (q - 21) + .3, 0, q, 0}); }
    std::stable_sort(all.begin(), all.end(), [](const Ev& x, const Ev& y) { return x.t < y.t; });
    for (int sr : {44100, 48000, 96000}) { const Buf x = play(2.5, {}, all, sr); float pk = 0; bool fin = true; for (float v : x) { fin = fin && std::isfinite(v); pk = std::max(pk, std::fabs(v)); } check(fin && pk > .05 && pk < 1.31, "all 88 keys, finite", sr, pk); }
    const Buf b1 = play(2.5, {}, all, 48000, 128), b2 = play(2.5, {}, all, 48000, 77); check(b1 == b2, "the same sound at another block size");
    // cost
    std::vector<Ev> wash = {{0, 2, 64, 1}}; for (int i = 0; i < 40; i++) wash.push_back({.05 * i, 1, 30 + (i * 37) % 60, .8});
    const auto t0 = std::chrono::steady_clock::now(); play(8, {}, wash); const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    check(s < 4, "a pedalled 40-key wash: seconds for 8 s of sound", s);
    std::printf("piano_check: %s\n", fails ? "FAILED" : "all fine");
    return fails ? 1 : 0;
}
