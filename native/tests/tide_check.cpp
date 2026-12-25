// Tide (dev_tide.h) and the water it stands on (water.h), 25 Dec 2026: the water comes back at the end of its cycle; every setting
// stays finite and bounded; the size of the calls changes nothing; the same bar sounds the same; open water leaves the sound's
// balance alone, closed water shuts it; bands in key ring on the key's notes; a hit in closed water opens it and the ring runs on;
// the pan keeps the loudness; the boat's two volumes mirror each other; knobs turned while a tone plays do not click; the cost.
// Prints one line per check.   build/altidecheck
#include "../engine/core/dev_tide.h"
#include "../engine/core/json_value.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>

using namespace al;
static int fails = 0, total = 0;
static double SR = 48000;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-78s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
using Buf = std::vector<float>;
struct Out { Buf l, r; };
static Out play(const std::string& init, const Buf& in, int block = 128, double beat0 = 0, std::function<void(tide::Tide&, size_t)> hook = nullptr) {
    RenderContext c; c.sampleRate = SR; c.bpm = 120; c.beat0 = beat0; tide::Tide d(c); d.init(jv(init)); d.ready();
    Out o{Buf(in.size()), Buf(in.size())};
    for (size_t i = 0; i < in.size(); i += (size_t)block) {
        if (hook) hook(d, i);
        d.winStart = (double)i; const int m = (int)std::min<size_t>((size_t)block, in.size() - i);
        d.process(&in[i], &in[i], &o.l[i], &o.r[i], m);
    }
    return o;
}
static double rms(const Buf& x, size_t a = 0, size_t b = 0) { if (!b) b = x.size(); double s = 0; for (size_t i = a; i < b; i++) s += (double)x[i] * x[i]; return std::sqrt(s / (double)(b - a)); }
static double db(double v) { return 20 * std::log10(std::max(v, 1e-12)); }
static Buf noise(double sec, double amp = .3) { std::mt19937 g(5); std::normal_distribution<float> n(0, (float)amp); Buf x((size_t)(sec * SR)); for (float& v : x) v = n(g); return x; }
static Buf sine(double hz, double sec, double amp = .5) { Buf x((size_t)(sec * SR)); for (size_t i = 0; i < x.size(); i++) x[i] = (float)(amp * std::sin(2 * M_PI * hz * (double)i / SR)); return x; }
static double gainAt(const std::string& init, double hz) { const Buf x = sine(hz, .8); const Out o = play(init, x); const size_t a = x.size() / 2; return db(rms(o.l, a) / rms(x, a)); }

int main() {
    // ---- the water
    {
        double worst = 0, most = 0;
        for (double deep : {0., .3, .7, 1.}) for (double refl : {0., .5, 1.}) {
            water::Swell s; s.waves = 2.2; s.ripple = 1; s.deep = deep; s.reflect = refl; s.ready();
            for (double u = 0; u <= 1; u += .05) for (double t = 0; t < 1; t += .05) { worst = std::max(worst, std::fabs(s.at(u, t) - s.at(u, t + 1))); most = std::max(most, std::fabs(s.at(u, t))); }
        }
        check("the water is back at its start after every cycle", worst < 1e-9, worst);
        check("its height stays about -1 to 1", most < 1.5 && most > .7, most);
        const double sh = water::Swell::number(3, .05), dp = water::Swell::number(3, 4);
        check("shallow water keeps its shape, deep water does not (the ripple's wave number 3 .. 9)", sh < 3.1 && dp > 8.9, dp);
        water::Stones st; st.fall(.3, 1); const double first = st.at(.3, 1);
        st.run(.3, 1, 5); const double away = st.at(.6, 1), mirror = std::fabs(st.at(0, 1));
        check("a stone's ring runs out both ways", first > .9 && away > .2 && mirror > .2 && std::fabs(st.at(.3, 1)) < .05, away);
        st.run(.6, 1, 5); check("and comes back from the banks", st.at(.8, 1) > .05 && std::fabs(st.at(.8, 0)) < 1e-6, st.at(.8, 1));
        st.run(6, 1, 5); check("then the water is calm", !st.any(), 0);
    }
    // ---- the sound stays whole
    std::mt19937 g(11); auto pick = [&](double a, double b) { return a + (b - a) * std::uniform_real_distribution<double>(0, 1)(g); };
    {
        double peak = 0; bool fine = true; const Buf x = noise(.4, .5);
        const char* M[] = {"filter", "pan", "boat"}; const char* S[] = {"shift", "mirror", "weave"}; const char* K[] = {"even", "key", "chords", "track"};
        for (int i = 0; i < 120; i++) {
            char b[700];
            std::snprintf(b, sizeof b, R"({"mode":"%s","st":"%s","src":"%s","bands":"%d","amt":%g,"level":%g,"edge":%g,"waves":%g,"ripple":%g,"deep":%g,"refl":%g,"width":%g,"lo":%g,"hi":%g,"ring":%g,"rate":%g,"sync":"free","stones":%g,"speed":%g,"calm":%g,"drift":%g,"kp":%d,"tl":[0,145,0.4,0,0.6,0]})",
                          M[i % 3], S[(i / 3) % 3], K[(i / 9) % 4], 8 * (1 + i % 4), pick(0, 72), pick(-100, 100), pick(0, 100), pick(.25, 8), pick(0, 100), pick(0, 100), pick(0, 100), pick(0, 100), pick(20, 1000), pick(1500, 20000),
                          pick(0, 100), pick(.01, 8), pick(0, 100), pick(.05, 4), pick(.1, 10), pick(0, 2), (int)pick(0, 4095));
            const Out o = play(b, x);
            for (const Buf* c : {&o.l, &o.r}) for (float v : *c) { if (!std::isfinite(v)) fine = false; peak = std::max(peak, (double)std::fabs(v)); }
        }
        check("120 random settings on loud noise: finite", fine, 0);
        check("and never louder than 14 dB above the noise", db(peak / 2.2) < 14, db(peak / 2.2));
    }
    const std::string stormy = R"({"stones":80,"level":-30,"amt":40,"ripple":60,"refl":50,"src":"key","kp":2741,"ring":60,"sync":"1 bar"})";
    {
        Buf x = noise(2, .02); for (size_t i = 0; i < x.size(); i += 12000) for (size_t k = 0; k < 600; k++) x[i + k] += (float)(.6 * std::exp(-(double)k / 120) * std::sin(.3 * (double)k));
        const Out a = play(stormy, x, 128), b = play(stormy, x, 32), c = play(stormy, x, 1000), d = play(stormy, x, 128, 8);
        check("calls of 32, 128 and 1000 frames: the same bits", a.l == b.l && a.l == c.l && a.r == c.r, 0);
        double worst = 0; for (size_t i = 0; i < x.size(); i++) worst = std::max(worst, (double)std::fabs(a.l[i] - d.l[i]));
        check("two bars later: the same sound", worst < 1e-5, worst);
    }
    // ---- open and closed
    for (int n : {8, 16, 24, 32}) {
        double lo = 1e9, hi = -1e9; char b[160]; std::snprintf(b, sizeof b, R"({"level":100,"amt":36,"edge":50,"width":0,"bands":"%d"})", n);
        for (double f = 30; f < 17000; f *= 1.13) { const double v = gainAt(b, f); lo = std::min(lo, v); hi = std::max(hi, v); }
        check("open water, " + std::to_string(n) + " bands: the balance stays, 30 Hz to 17 kHz (dB from lowest to highest)", hi - lo < 9 && hi < 4.5, hi - lo);
    }
    {
        const std::string shut = R"({"level":-100,"amt":60,"edge":50,"width":0,"bands":"32"})";
        check("closed water, 1 kHz is shut (dB)", gainAt(shut, 1000) < -45, gainAt(shut, 1000));
        check("the land below: 40 Hz passes as it came (dB)", std::fabs(gainAt(shut, 40)) < 1, gainAt(shut, 40));
        const std::string off = R"({"mix":0})"; const Buf x = noise(.3); const Out o = play(off, x); check("Mix 0: not a bit changed", o.l == x && o.r == x, 0);
    }
    // ---- in key
    {
        const std::string key = R"({"src":"key","kp":145,"ring":100,"level":100,"width":0,"bands":"32","lo":100,"hi":4000,"land":-48,"start":0})";   // C major: C E G
        double in = 0, off = 0; for (int n : {60, 64, 67, 72}) in += gainAt(key, 440 * std::pow(2, (n - 69) / 12.)) / 4; for (int n : {61, 66, 69, 70}) off += gainAt(key, 440 * std::pow(2, (n - 69) / 12.)) / 4;
        check("bands in key: a note of the chord stands above the others (dB)", in - off > 20, in - off);
        const std::string ch = R"({"src":"chords","kp":4095,"tl":[0,145,4,0,8,548],"ring":100,"level":100,"width":0,"bands":"32","lo":100,"hi":4000,"land":-48})";
        const Buf c5 = sine(523.25, 6, .3); const Out o = play(ch, c5); const double had = rms(o.l, 48000, 90000), gap = rms(o.l, 110000, 150000), gone = rms(o.l, 210000, 280000);
        check("a new chord moves the bands, a gap keeps the last one (dB between)", db(had / gone) > 15 && std::fabs(db(had / gap)) < 1, db(had / gone));
    }
    // ---- stones
    {
        const std::string pond = R"({"stones":100,"level":-60,"land":-48,"amt":60,"edge":60,"speed":1,"calm":4,"width":0,"rate":0.01,"sync":"free","ripple":0,"bands":"32"})";
        double dry = 0; float r[64]; uint32_t q = 0; int seen = 0; double ran = 0;
        Buf x = noise(1.2, .002); for (size_t k = 0; k < 2400; k++) x[24000 + k] += (float)(.7 * std::exp(-(double)k / 600) * std::sin(2 * M_PI * 1200 * (double)k / SR));
        const Out o = play(pond, x, 128, 0, [&](tide::Tide& d, size_t i) { if (d.drRead(r, q) == tide::kDrN && i > 40000) for (int k = 0; k < 8; k++) if (r[6 + 3 * k] > .05f) { seen++; ran = std::max(ran, (double)r[5 + 3 * k]); dry = r[4 + 3 * k]; } });
        const double hit = rms(o.l, 24000, 25200) / rms(x, 24000, 25200), later = rms(o.l, 30000, 42000) / rms(o.l, 10000, 23000);
        check("a hit in closed water gets through (dB)", db(hit) > -10, db(hit));
        check("its ring lets the quiet sound around it through afterwards (dB)", db(later) > 6, db(later));
        check("the stone fell where the hit is (1200 Hz = 0.5 of the way), and its ring runs", seen > 0 && std::fabs(dry - .5) < .06 && ran > .3, dry);
    }
    // ---- pan and boat
    {
        const Buf x = noise(4); const Out p = play(R"({"mode":"pan","width":100,"amt":60,"edge":60,"sync":"1 bar"})", x), s = play(R"({"mode":"pan","width":0,"sync":"1 bar"})", x);
        double worst = 0; for (size_t i = 0; i + 4800 <= x.size(); i += 4800) worst = std::max(worst, std::fabs(db(std::hypot(rms(p.l, i, i + 4800), rms(p.r, i, i + 4800)) / std::hypot(rms(s.l, i, i + 4800), rms(s.r, i, i + 4800)))));
        check("the pan keeps the loudness (dB)", worst < 1, worst);
        const Out b = play(R"({"mode":"boat","width":100,"amt":40,"edge":30,"ripple":0,"sync":"1 bar","lo":20})", x); double most = 0, least = 1e9;
        for (size_t i = 0; i + 4800 <= x.size(); i += 4800) { const double d = db(rms(b.l, i, i + 4800) / rms(b.r, i, i + 4800)); most = std::max(most, d); least = std::min(least, d); }
        check("the boat goes from side to side (dB)", most > 18 && least < -18 && std::fabs(most + least) < 6, most);
    }
    // ---- knobs
    {
        const Buf x = sine(440, 2, .5); double worst = 0; std::string which;
        for (const char* k : {R"("amt":60)", R"("level":60)", R"("edge":90)", R"("waves":6)", R"("deep":0)", R"("start":180)", R"("lo":600)", R"("hi":2000)", R"("ring":80)", R"("bands":"8")", R"("src":"key")", R"("st":"weave")", R"("width":100)", R"("out":-12)", R"("land":-48)", R"("rate":4)"}) {
            const Out o = play(R"({"sync":"free","rate":0.2,"kp":2741})", x, 128, 0, [&](tide::Tide& d, size_t i) { if (i == 48000) d.set(jv(std::string("{") + k + "}")); });
            double w = 0; for (size_t i = 40000; i + 1 < x.size(); i++) w = std::max(w, (double)std::fabs(o.l[i + 1] - 2 * o.l[i] + o.l[i - 1]));   // the sine itself: 0.00166
            if (w > worst) { worst = w; which = k; }
        }
        check("a turned knob does not click (largest bend; the tone itself 0.0017), worst: " + which, worst < .012, worst);
    }
    const double slack = getenv("TIDE_CPU_SLACK") ? atof(getenv("TIDE_CPU_SLACK")) : 1;   // a build with sanitizers is slow
    for (double sr : {44100., 48000., 96000.}) {
        SR = sr; const Buf x = noise(4); const auto t = std::chrono::steady_clock::now(); const Out o = play(R"({"bands":"32","stones":60,"sync":"1/4"})", x);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); check("32 bands at " + std::to_string((int)sr) + " Hz: share of one core (%)", ms / 40 < 8 * slack, ms / 40 + 0 * o.l[0]);
    }
    printf("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
