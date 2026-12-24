// Ballistic plays casts (24 Dec 2026, native/app/devices/cast.h): cycles at their places, pitch and level curves, the
// attack, loops, the matrix; no click, no NaN, nothing allocated while it plays, and what it costs beside a table.
//   cast_check        (exit 0 = every check passed)
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <string>
#include <vector>
#include "../../dsp/al_base64.h"
#include "../../dsp/cast_place.h"
#include "../instrument.h"

static std::atomic<bool> gWatch{false};
static std::atomic<long> gMade{0};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"   // it does not see that new is ours too
#endif
void* operator new(std::size_t n) { if (gWatch) gMade++; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { if (gWatch) gMade++; return std::malloc(n ? n : 1); }   // std::stable_sort asks this way
void operator delete(void* p) noexcept { if (gWatch) gMade++; std::free(p); }
void operator delete(void* p, std::size_t) noexcept { if (gWatch) gMade++; std::free(p); }

using namespace al::inst;
namespace {
constexpr double TAU = 6.283185307179586;
int total = 0, fails = 0;
void check(const std::string& what, bool ok, double x) { total++; if (!ok) fails++; std::printf("%s %-66s %.6g\n", ok ? "ok  " : "FAIL", what.c_str(), x); }

using Harm = std::vector<double>;   // sine parts, [0] = the fundamental
struct Rec {
    double k = 7, root = 60, cents = 0, len = 1;
    std::vector<double> pos{0}; std::vector<Harm> cyc{{1}};
    std::string pc = "[0,0]", lc = "[0,0]";
    std::vector<float> att; double atr = 48000, atg = 1, ate = 0, atx = .008;
    std::string json() const {
        std::vector<int16_t> h; std::string p = "[";
        for (size_t i = 0; i < cyc.size(); i++) {
            for (int part = 0; part < 2; part++) for (size_t n = 0; n < 255; n++) h.push_back(part == 0 && n < cyc[i].size() ? (int16_t)std::lround(cyc[i][n] * 32767) : (int16_t)0);
            p += (i ? "," : "") + std::to_string(pos[i]);
        }
        std::string s = "{\"k\":" + std::to_string(k) + ",\"name\":\"t\",\"root\":" + std::to_string(root) + ",\"cents\":" + std::to_string(cents) + ",\"len\":" + std::to_string(len) +
                        ",\"pos\":" + p + "],\"h16\":\"" + al::dsp::packInt16(h) + "\",\"pc\":" + pc + ",\"lc\":" + lc;
        if (!att.empty()) {
            std::vector<int16_t> a; for (float v : att) a.push_back((int16_t)std::lround(v / atg * 32767));
            s += ",\"at16\":\"" + al::dsp::packInt16(a) + "\",\"atr\":" + std::to_string(atr) + ",\"atg\":" + std::to_string(atg) + ",\"ate\":" + std::to_string(ate) + ",\"atx\":" + std::to_string(atx);
        }
        return s + "}";
    }
};
// A alone, dry, no filter, full sustain, phase 0
const std::string BASE = "\"preset\":\"venom\",\"al\":0.8,\"bl\":0,\"fo\":0,\"dt\":0,\"s1\":1,\"a1\":0.001,\"r1\":0.005,\"cm\":0,\"arn\":0,\"brn\":0,\"vol\":0.5";
std::unique_ptr<Instrument> make(const std::string& more, double sr = 48000) {
    al::JValue v; std::string err; if (!al::parseJson("{" + BASE + (more.empty() ? "" : ",") + more + "}", v, err)) std::printf("json: %s\n", err.c_str());
    auto I = makeInstrument("venom"); I->prepare(sr); I->setTempo(120); I->setJson(v); return I;
}
std::string on(const Rec& r, const std::string& more = "") { return "\"acn\":" + std::to_string(r.k) + ",\"_casta\":" + r.json() + (more.empty() ? "" : ",") + more; }
using Vec = std::vector<float>;
Vec play(Instrument& I, double secs, int note = 60, int block = 128, double sr = 48000, const std::function<void(long)>& each = nullptr) {
    Vec L((size_t)(secs * sr)), R(L.size());
    I.noteOn(0, note, 1);
    for (size_t p = 0; p < L.size(); p += (size_t)block) { if (each) each((long)p); I.process(&L[p], &R[p], (int)std::min<size_t>((size_t)block, L.size() - p)); }
    return L;
}
Vec play(const std::string& more, double secs, int note = 60, int block = 128) { auto I = make(more); return play(*I, secs, note, block); }
double rms(const Vec& x, size_t a, size_t n) { double s = 0; size_t m = 0; for (size_t i = a; i < std::min(x.size(), a + n); i++, m++) s += (double)x[i] * x[i]; return std::sqrt(s / std::max<size_t>(1, m)); }
double dB(double x) { return 20 * std::log10(std::max(x, 1e-12)); }
double hz(const Vec& x, size_t a, size_t n, double sr = 48000) {   // of a sine: between the first and the last rise through 0
    double f = -1, l = -1; int c = 0;
    for (size_t i = a + 1; i < a + n; i++) if (x[i - 1] < 0 && x[i] >= 0) { const double t = i - x[i] / (x[i] - x[i - 1]); if (f < 0) f = t; else c++; l = t; }
    return c ? sr * c / (l - f) : 0;
}
double step(const Vec& x, size_t a, size_t b) { double m = 0; for (size_t i = a + 1; i < std::min(b, x.size()); i++) m = std::max(m, (double)std::fabs(x[i] - x[i - 1])); return m; }
double peak(const Vec& x) { double m = 0; for (float v : x) m = std::isfinite(v) ? std::max(m, (double)std::fabs(v)) : 1e9; return m; }
}  // namespace

int main() {
    // ---- the way through the sound: step by step it stands where castPlace says
    for (int loop = 0; loop < 3; loop++) {
        al::dsp::CastTravel g; g.begin(.1); double worst = 0;
        for (int i = 0; i < 40000; i++) { const double t = i * 8 / 48000.0; double d = std::fabs(g.u - al::dsp::castPlace(t, 1.3, 1.7, .1, .9, loop, .45, .3)); if (loop == 1) d = std::min(d, std::fabs(d - .3)); worst = std::max(worst, d); g.step(8 * 1.3 / (1.7 * 48000), .9, loop, .45, .3); }
        check("travel, loop " + std::to_string(loop) + ": step by step = the formula (largest distance)", worst < 1e-6, worst);
    }
    {
        al::dsp::CastTravel g; g.begin(0); double most = 0, last = 0; bool in = true;
        for (int i = 0; i < 60000; i++) {   // the loop is dragged about while it runs
            const double ls = .4 + .3 * std::sin(i * .0007), sz = .2 + .15 * std::sin(i * .0011);
            g.step(1e-4, 1, al::dsp::kCastBackForth, ls, sz); most = std::max(most, std::fabs(g.u - last)); last = g.u; in = in && g.u >= 0 && g.u <= 1;
        }
        check("travel: a loop dragged about never makes it jump (largest step)", in && most < 1.0001e-4, most);
        check("travel: a loop of size 0 stands still", al::dsp::castPlace(9, 1, 1, 0, 1, 1, .5, 0) == .5 && al::dsp::castPlace(9, 1, 1, 0, 1, 2, .5, 0) == .5, 0);
    }
    // ---- one cycle: the same sound as a table of that cycle
    {
        Rec saw; Harm h; std::string a = "[0", b = "[0"; char t[32];
        for (int n = 1; n < 256; n++) { h.push_back(.5 / n); std::snprintf(t, sizeof t, ",%.9g", .5 / n); a += t; b += ",0"; }
        saw.cyc = {h};
        const Vec x = play(on(saw), 1, 45), y = play("\"aw\":23,\"ap\":0,\"_wtua\":{\"k\":7,\"name\":\"t\",\"a\":[" + a + "]],\"b\":[" + b + "]]}", 1, 45);
        Vec d(x.size()); for (size_t i = 0; i < d.size(); i++) d[i] = x[i] - y[i];
        const double e = dB(rms(d, 4800, 40000) / rms(y, 4800, 40000));
        check("a cast of one saw cycle = a table of it (difference, dB)", e < -60, e);
    }
    // ---- the pitch curve
    {
        Rec r; r.pc = "[0,12,1,12]"; const double f0 = 440 * std::exp2(-9 / 12.0);
        const double f1 = hz(play(on(r), 1), 9600, 30000), f2 = hz(play(on(r, "\"acp\":0"), 1), 9600, 30000), f3 = hz(play(on(r, "\"acp\":-1"), 1), 9600, 30000);
        check("pitch curve +12, amount 1: an octave up (Hz)", std::fabs(f1 - 2 * f0) < .05, f1);
        check("pitch curve +12, amount 0: not at all (Hz)", std::fabs(f2 - f0) < .05, f2);
        check("pitch curve +12, amount -1: an octave down (Hz)", std::fabs(f3 - f0 / 2) < .05, f3);
        r.pc = "[0,0]"; r.cents = 40; const double f4 = hz(play(on(r), 1), 9600, 30000);
        check("a recording 40 cents off plays in tune (Hz)", std::fabs(f4 - f0) < .05, f4);
    }
    // ---- the level curve, Speed, Through and Hold
    Rec fall; fall.lc = "[0,0,1,-40]";   // the level tells the place: 40 dB a length
    auto placeAt = [](const Vec& x, double t, double full) { return -dB(rms(x, (size_t)(t * 48000), 1470) / full) / 40; };   // four turns or so of middle C
    const double full = rms(play(on(Rec()), 1), 9600, 1470 * 8);
    {
        const Vec x = play(on(fall), 1.1), y = play(on(fall, "\"acs\":0.5"), 2.1), z = play(on(fall, "\"acl\":0.5"), 1.1);
        const double a = placeAt(x, .9, full) - placeAt(x, .1, full), b = placeAt(y, 1.8, full) - placeAt(y, .2, full), c = placeAt(z, .9, full) - placeAt(z, .1, full);
        check("level curve to -40 dB over 1 s: 32 dB in 0.8 s (dB)", std::fabs(40 * a - 32) < .4, 40 * a);
        check("at Speed 0.5: 32 dB in 1.6 s (dB)", std::fabs(40 * b - 32) < .4, 40 * b);
        check("Level curve 50 %: half the decibels (dB)", std::fabs(40 * c - 16) < .4, 40 * c);
        const double p = 440 * std::exp2(-9 / 12.0), f = hz(y, 9600, 60000);
        check("Speed leaves the pitch alone (Hz)", std::fabs(f - p) < .05, f);
        const double h = placeAt(play(on(fall, "\"acm\":1,\"ap\":0.7"), 1), .5, full);
        check("Hold: Position 0.7 is place 0.7", std::fabs(h - .7) < .005, h);
        const double e = placeAt(play(on(fall, "\"ace\":0.4"), 1.5), 1.2, full), s = placeAt(play(on(fall, "\"acb\":0.3"), 1), .1, full);
        check("it stops at End 0.4", std::fabs(e - .4) < .005, e);
        check("it begins at Start 0.3, 0.1 s later 0.4 and a bit", std::fabs(s - .415) < .01, s);
    }
    for (int loop = 1; loop < 3; loop++) {
        const Vec x = play(on(fall, "\"aco\":" + std::to_string(loop)), 6); double lo = 9, hi = -9, off = 0;
        for (double t = 1; t < 5.8; t += .01) {
            const double p = placeAt(x, t, full), mid = al::dsp::castPlace(t + 735 / 48000.0, 1, 1, 0, 1, loop, .45, .3);
            lo = std::min(lo, p); hi = std::max(hi, p); if (mid > .48 && mid < .72) off = std::max(off, std::fabs(p - mid));
        }
        check(std::string("loop ") + (loop == 1 ? "forward" : "back and forth") + ": it stays between 0.45 and 0.75 (lowest)", lo > .445 && hi < .755, lo);
        check("  and stands where castPlace says (largest distance)", off < .01, off);
        Rec flat; const double st = step(play(on(flat, "\"aco\":" + std::to_string(loop)), 4), 4800, 48000 * 4), own = step(play(on(flat), 1), 4800, 48000);
        check("  no click at the turn (largest step beside a plain sine's)", st < own * 1.02, st / own);
    }
    // two very different cycles: a forward loop's jump and Steps cross over, and do not click
    {
        Rec two; two.pos = {.1, .5, .9}; two.cyc = {{.6}, {0, .5}, {-.6}}; two.len = .5;
        const double own = step(play(on(two, "\"acm\":1,\"ap\":0.1"), 1), 4800, 48000);
        const double a = step(play(on(two, "\"aco\":1,\"acj\":0.1,\"acz\":0.8"), 4), 4800, 190000), b = step(play(on(two, "\"aci\":1,\"aco\":2,\"acj\":0.1,\"acz\":0.8"), 4), 4800, 190000);
        check("a loop from one cycle to its opposite does not click (steps)", a < own * 2.6, a / own);
        check("Steps between them neither", b < own * 2.6, b / own);
        const double p = hz(play(on(two, "\"aci\":1,\"acm\":1,\"ap\":0.6"), 1), 9600, 30000);
        check("Steps: place 0.6 plays the cycle at 0.5 alone (its octave, Hz)", std::fabs(p - 523.25) < .2, p);
    }
    // ---- the attack
    {
        Rec r; r.lc = "[0,-200]"; r.ate = .1; r.atx = .02; r.atg = 1.5;
        for (int i = 0; i < 5760; i++) r.att.push_back((float)(1.4 * std::sin(TAU * i * .01) * (i > 4800 ? .5 + .5 * std::cos(TAU / 2 * (i - 4800) / 960) : 1)));
        const Vec x = play(on(r), .3), up = play(on(r), .3, 72), fix = play(on(r, "\"ack\":0"), .3, 72), off = play(on(r, "\"aca\":0"), .3), half = play(on(r, "\"acv\":0.5"), .3);
        double g = 0, n = 0, w = 0; for (int i = 480; i < 5000; i++) { g += x[i] * r.att[i]; n += r.att[i] * r.att[i]; } g /= n;
        for (int i = 480; i < 5760; i++) w = std::max(w, std::fabs(x[i] - g * r.att[i]));
        check("the attack at its own key: sample for sample (largest difference)", w < 2e-4 * g * 1.5 + 1e-5, w);
        const double unit = full * std::sqrt(2) / .92 * .92;   // a sine cycle that peaks at 1
        check("  as loud as the cycles: 1 is the loudest cycle's peak", std::fabs(g / unit - 1) < .01, g / unit);
        auto lastAt = [](const Vec& v) { size_t i = v.size(); while (i && std::fabs(v[i - 1]) < 1e-5) i--; return i / 48000.0; };
        check("  an octave up on Keys: half as long (s)", std::fabs(lastAt(up) - .06) < .002, lastAt(up));
        check("  an octave up on Fixed: as long as recorded (s)", std::fabs(lastAt(fix) - .12) < .003, lastAt(fix));
        check("  off: nothing of it", peak(off) < 1e-6, peak(off));
        check("  Attack level 50 %: half", std::fabs(rms(half, 480, 4000) / rms(x, 480, 4000) - .5) < .01, rms(half, 480, 4000) / rms(x, 480, 4000));
        auto I = make(on(r), 48000); I->prepare(96000); const Vec hi = play(*I, .3, 60, 128, 96000);
        const double f = hz(hi, 9600 / 4, 4000, 96000); check("  at 96 kHz: the same pitch (Hz)", std::fabs(f - 480) < 1, f);
    }
    {   // the body waits for the attack, then fades in at the attack's end; both together with Order 1
        Rec r = fall; r.ate = .1; r.atx = .02; r.att.assign(5760, 0.f); r.att[0] = .001f;
        const Vec x = play(on(r), 1.2), y = play(on(r, "\"acr\":1"), 1);
        check("the body is silent until the attack's end", rms(x, 0, 4700) < 1e-4, rms(x, 0, 4700));
        const double p = placeAt(x, .3, full), q = placeAt(y, .3, full);
        check("  and goes on from the place where the attack ended (0.3 s: 0.315)", std::fabs(p - .315) < .006, p);
        check("Attack over the body: both begin at once", std::fabs(q - .315) < .006 && rms(y, 480, 2000) > .5 * full, q);
        const double s = step(x, 4000, 9600) / step(play(on(Rec()), 1), 4800, 9600); check("  no click where it comes in", s < 1.05, s);
    }
    // ---- the matrix: the curves as sources, Speed as a target
    {
        const double a = hz(play(on(fall, "\"ms0\":17,\"mt0\":10,\"ma0\":0.5,\"acm\":1,\"ap\":1,\"acl\":0"), 1), 9600, 30000), f0 = 440 * std::exp2(-9 / 12.0);
        check("matrix: place 1 on Pitch, 50 %: an octave up (Hz)", std::fabs(a - 2 * f0) < .1, a);
        Rec r = fall; r.pc = "[0,0.5]"; const double b = hz(play(on(r, "\"ms0\":15,\"mt0\":10,\"ma0\":1,\"acp\":0"), 1), 9600, 30000);
        check("matrix: a pitch curve of +0.5 on Pitch: 12 semitones (Hz)", std::fabs(b - 2 * f0) < .1, b);
        const Vec m = play(on(fall, "\"m1\":1,\"ms0\":6,\"mt0\":21,\"ma0\":0.5"), .6); const double p = placeAt(m, .4, full) - placeAt(m, .1, full);
        check("matrix: Speed +50 %: twice as fast (0.3 s: 0.6)", std::fabs(p - .6) < .01, p);
        const double l = placeAt(play(on(fall, "\"acm\":1,\"ap\":0.5,\"acl\":0,\"ms0\":16,\"mt0\":14,\"ma0\":-1"), 1), .5, full);
        check("matrix: the level curve (-20 dB = 0.1) takes 10 % off (dB)", std::fabs(-40 * l - dB(.9)) < .05, -40 * l);
    }
    // ---- everything at once: finite, the same in any block size, nothing allocated; and what it costs
    Rec big; big.len = 2; big.pos.clear(); big.cyc.clear(); big.pc = "[0,-1,0.1,0.3,0.6,-0.2,1,0.4]"; big.lc = "[0,-6,0.1,0,1,-12]";
    { uint32_t s = 5; auto rnd = [&] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 4294967296.0 * 2 - 1; };
      for (int i = 0; i < 64; i++) { big.pos.push_back(std::pow((i + 1) / 65.0, 1.7)); Harm h; for (int n = 1; n < 256; n++) h.push_back(rnd() * .5 / n); big.cyc.push_back(h); }
      for (int i = 0; i < 4800; i++) big.att.push_back((float)(rnd() * (1 - i / 4800.0)));
      big.ate = .08; big.atx = .02; }
    const std::string both = on(big, "\"bcn\":7,\"_castb\":" + big.json() + ",\"bl\":0.7,\"aco\":2,\"bco\":1,\"aun\":16,\"bun\":16,\"maxv\":12,\"ms0\":1,\"mt0\":21,\"ma0\":0.5,\"ms1\":18,\"mt1\":10,\"ma1\":0.1");
    {
        double worst = 0; bool fin = true;
        for (int w = 0; w < 10; w++) { const Vec x = play(both + ",\"awm\":" + std::to_string(w) + ",\"bwm\":" + std::to_string(9 - w) + ",\"awa\":0.6,\"bwa\":0.4,\"fma\":0.3,\"fmb\":0.2,\"fo\":1,\"ft\":" + std::to_string(w % 9), .6, 40 + 6 * w); fin = fin && peak(x) < 9; worst = std::max(worst, peak(x)); }
        check("every warp and filter, FM both ways, 16 voices each: finite (peak)", fin && worst > .05, worst);
        const Vec a = play(both, 1, 50, 128), b = play(both, 1, 50, 37), c = play(both, 1, 50, 1024);
        check("the same bits in blocks of 128, 37 and 1024", a == b && a == c, 0);
    }
    {
        auto I = make(both); Vec L(512), R(512); I->noteOn(0, 48, 1); I->process(L.data(), R.data(), 512); gMade = 0;
        for (int k = 0; k < 200; k++) {
            if (k % 10 == 0) I->noteOn(3, 40 + k / 10, .9);
            gWatch = true;
            if (k == 80) I->set("aco", 1);
            if (k == 120) I->set("acn", 0);   // the table again, live
            I->process(L.data(), R.data(), 512); gWatch = false;
        }
        check("nothing is allocated or freed while it plays, also when the cast goes", gMade == 0 && peak(L) < 9 && peak(L) > .01, (double)gMade);
        // another cast under held notes, a shorter one
        auto J = make(both); play(*J, .4, 50); Rec small; small.k = 9; al::JValue v; std::string err; al::parseJson("{" + BASE + "," + on(small) + "}", v, err); J->setJson(v);
        Vec l(4800), r(4800); J->process(l.data(), r.data(), 4800); check("a shorter cast under a held note goes on sounding", peak(l) < 9 && rms(l, 2400, 2400) > .01, rms(l, 2400, 2400));
        J->noteOn(0, 62, 1); J->process(l.data(), r.data(), 4800); check("  and under the next one", peak(l) < 9, peak(l));
        // a number without its record: the table plays
        check("a cast the song does not have: the table plays", play("\"acn\":99", .3) == play("", .3), 0);
    }
    {
        const std::string chord = "\"bl\":0.7,\"aun\":16,\"bun\":16,\"maxv\":12,\"aw\":3,\"bw\":7,\"ap\":0.33,\"bp\":0.61";
        // both play in turns and the best of each counts, so another program on this machine disturbs both alike
        std::unique_ptr<Instrument> I[2] = {make(chord), make(on(big, "\"bcn\":7,\"_castb\":" + big.json() + ",\"aco\":2,\"bco\":2," + chord))};
        double best[2] = {1e9, 1e9}; Vec L(480), R(480);
        for (auto& i : I) for (int n = 0; n < 12; n++) i->noteOn(0, 40 + 3 * n, .8);
        // (a busy one gets up to 1100 more turns to find a quiet moment)
        for (int k = 0; k < 220 || (k < 1320 && best[1] >= 1.1 * best[0]); k++) for (int c = 0; c < 2; c++) {
            const auto t0 = std::chrono::steady_clock::now(); I[c]->process(L.data(), R.data(), 480);
            if (k >= 20) best[c] = std::min(best[c], std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 1e4);
        }
        const double t = best[0], c = best[1];
        std::printf("     12 notes x 16 voices on A and B: tables %.1f %% of a core, casts %.1f %%\n", t, c);
        const char* slow = std::getenv("AL_CHECK_SLOW");   // sanitizer builds: the ratio says nothing there
        check("casts cost no more than 10 % over tables (ratio)", slow || c < 1.1 * t, c / t);
        const auto a = std::chrono::steady_clock::now(); Rec other = big; other.k = 12; other.len = 2.1; auto J = make(on(other));
        std::printf("     a cast of 64 cycles is made ready in %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count());
    }
    std::printf("cast_check: %d of %d %s\n", total - fails, total, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
