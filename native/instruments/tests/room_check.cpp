// The small reverb inside Ballistic (venom.cpp: Reverb, Size, Damping), since 24 Dec 2026 the reverbs' ring in its light
// form (ring_room.h, docs/reverb-ring.md). What the room before it gave is written here as numbers, measured on the
// engine of update 1.843, and must stay: how loud, how long at every frequency, when it begins. Better than before and
// held to it: a dense sound from its first moment, no click when a knob moves, the same at every sample rate. Also: any
// block size, two runs bit for bit, it rests when it has rung out and the next note sounds like the first.
// The room alone is a render with Reverb minus the same render without it (everything else in the two is the same).
// ./room_check ; prints one line per check, exit 1 when one fails. Run it with the sanitizers too.
#include "../instrument.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>
using namespace al::inst;
typedef std::vector<double> Vec;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; std::printf("%s %-92s %.4g\n", ok ? "ok  " : "FAIL", name.c_str(), v); std::fflush(stdout); }
static double dB(double p) { return 10 * std::log10(std::max(p, 1e-30)); }

struct Knob { const char* key; double v; };
struct Move { double at; const char* key; double v; };
struct Note { double on, off; int pitch; };
struct Out { std::vector<float> L, R; };
struct Job {
    const char* inst; std::vector<Knob> set; std::vector<Note> notes; double secs = 3; std::vector<Move> moves; double sr = 48000; std::vector<int> blocks = {128};
};
static Out render(const Job& j, std::function<void(Instrument&, long)> each = nullptr) {
    auto I = makeInstrument(j.inst); I->prepare(j.sr); I->setTempo(120);
    al::JValue o; o.t = al::JValue::Object;
    for (const Knob& k : j.set) { al::JValue n; n.t = al::JValue::Number; n.n = k.v; o.o.push_back({k.key, n}); }
    I->setJson(o);
    const long N = (long)(j.secs * j.sr); Out r; r.L.resize((size_t)N); r.R.resize((size_t)N); size_t b = 0;
    for (long f = 0; f < N;) {
        const int m = (int)std::min<long>(j.blocks[b++ % j.blocks.size()], N - f);
        for (const Note& n : j.notes) {
            const long a = std::lround(n.on * j.sr), z = std::lround(n.off * j.sr);
            if (z >= f && z < f + m) I->noteOff((int)(z - f), n.pitch);
            if (a >= f && a < f + m) I->noteOn((int)(a - f), n.pitch, .8, z - a);
        }
        for (const Move& v : j.moves) { const long a = std::lround(v.at * j.sr); if (a >= f && a < f + m) I->set(v.key, v.v); }
        if (each) each(*I, f);
        I->process(&r.L[(size_t)f], &r.R[(size_t)f], m); f += m;
    }
    return r;
}
static Job with(Job j, const char* key, double v) { for (Knob& k : j.set) if (std::string(k.key) == key) { k.v = v; return j; } j.set.push_back({key, v}); return j; }
// the room alone, both sides
static std::pair<Vec, Vec> room(const Job& j, const char* mix) {
    Job d = with(j, mix, 0); d.moves.clear();
    const Out w = render(j), o = render(d); std::pair<Vec, Vec> r; r.first.resize(w.L.size()); r.second.resize(w.L.size());
    for (size_t i = 0; i < w.L.size(); i++) { r.first[i] = (double)w.L[i] - o.L[i]; r.second[i] = (double)w.R[i] - o.R[i]; }
    return r;
}
static double energy(const Vec& x, size_t a = 0, size_t b = (size_t)-1) { double s = 0; b = std::min(b, x.size()); for (size_t i = a; i < b; i++) s += x[i] * x[i]; return s; }
static double peakOf(const Vec& x, size_t a, size_t b) { double s = 0; b = std::min(b, x.size()); for (size_t i = a; i < b; i++) s = std::max(s, std::fabs(x[i])); return s; }
// a band around hz (two band passes in a row)
static Vec band(Vec x, double hz, double sr, double q = 1.4) {
    const double w = 2 * 3.14159265358979 * hz / sr, al = std::sin(w) / (2 * q), a0 = 1 + al, b = al / a0, a1 = -2 * std::cos(w) / a0, a2 = (1 - al) / a0;
    for (int k = 0; k < 2; k++) { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (double& v : x) { const double y = b * (v - x2) - a1 * y1 - a2 * y2; x2 = x1; x1 = v; y2 = y1; y1 = y; v = y; } }
    return x;
}
// everything above hz (three steps of 12 dB an octave): where a click shows under a dark sound
static Vec above(Vec x, double hz, double sr) {
    const double w = 2 * 3.14159265358979 * hz / sr, al = std::sin(w) / 1.414, c = std::cos(w), a0 = 1 + al, b0 = (1 + c) / 2 / a0, b1 = -(1 + c) / a0, a1 = -2 * c / a0, a2 = (1 - al) / a0;
    for (int k = 0; k < 3; k++) { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (double& v : x) { const double y = b0 * v + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = v; y2 = y1; y1 = y; v = y; } }
    return x;
}
// seconds to fall 60 dB, from the slope of what is still to come between -5 and -30 dB
static double ring(const std::pair<Vec, Vec>& r, double hz, double sr, double from) {
    const Vec a = band(r.first, hz, sr), b = band(r.second, hz, sr); const size_t s = (size_t)(from * sr); Vec e(a.size() - s);
    double c = 0; for (size_t i = e.size(); i-- > 0;) { c += a[s + i] * a[s + i] + b[s + i] * b[s + i]; e[i] = c; }
    double sx = 0, sy = 0, sxx = 0, sxy = 0; long n = 0;
    for (size_t i = 0; i < e.size(); i += 16) { const double d = dB(e[i] / e[0]); if (d > -5) continue; if (d < -30) break; const double t = i / sr; sx += t; sy += d; sxx += t * t; sxy += t * d; n++; }
    return n > 3 ? -60 / ((n * sxy - sx * sy) / (n * sxx - sx * sx)) : 0;
}
// the gaps between the echoes: the level of the quietest fifth of all 2 ms windows between t0 and t1 under their mean (dB)
static double gaps(const std::pair<Vec, Vec>& r, double t0, double t1, double sr) {
    Vec e; const size_t w = (size_t)(.002 * sr); for (const Vec* x : {&r.first, &r.second}) for (size_t i = (size_t)(t0 * sr); i + w <= (size_t)(t1 * sr); i += w) e.push_back(energy(*x, i, i + w));
    double m = 0; for (double v : e) m += v / (double)e.size(); std::sort(e.begin(), e.end()); return dB(e[e.size() / 5] / m);
}

int main() {
    const std::vector<Knob> vnNoise = {{"al", 0}, {"nl", 1}, {"fo", 0}, {"a1", .0005}, {"d1", .001}, {"s1", 1}, {"r1", .001}, {"rvm", .4}, {"rvs", .5}, {"rvd", .5}};
    const Job hit{"venom", vnNoise, {{.01, .014, 60}}, 5};      // 4 ms of noise, a clap for the room
    const Job tone{"venom", {{"aw", 0}, {"ap", 0}, {"al", .8}, {"fo", 1}, {"fc", 900}, {"fe", 0}, {"r1", .1}, {"rvm", .5}, {"rvs", .5}, {"rvd", .5}}, {{.01, 1.5, 48}}, 3.5};      // a dark held note and what rings after it
    const char* const mix = "rvm";

    // ---- Ballistic: what Size and Damping said before, they say now
    struct Was { double size, damp, wetDb, rt[3], first; };      // the engine of 1.843: loudness of the room for this clap (dB, both sides), ring length at 250 Hz, 1 and 4 kHz, the first sound (s after the clap)
    static const Was was[] = {
        {0, .5, 6.78, {.404, .382, .296}, .0191}, {.35, .2, 11.17, {1.255, 1.224, 1.000}, .0291}, {.5, .5, 8.95, {2.135, 1.887, 1.120}, .0334},
        {.8, 1, 1.83, {3.900, 1.540, .494}, .0420}, {1, .3, 12.77, {7.341, 6.489, 3.729}, .0477},
    };
    for (const Was& w : was) {
        Job j = with(with(hit, "rvs", w.size), "rvd", w.damp); j.secs = std::min(9.0, 1 + 1.2 * (.4 + 7 * w.size * w.size)); const auto r = room(j, "rvm"); char n[160];
        const double e = dB(energy(r.first) + energy(r.second));
        std::snprintf(n, sizeof n, "Ballistic Size %.0f Damping %.0f: as loud as before (dB)", w.size * 100, w.damp * 100); check(n, std::fabs(e - w.wetDb) < .5, e - w.wetDb);
        static const double hz[3] = {250, 1000, 4000}; double worst = 0; for (int b = 0; b < 3; b++) { const double q = ring(r, hz[b], 48000, .08) / w.rt[b] - 1; if (std::fabs(q) > std::fabs(worst)) worst = q; }
        std::snprintf(n, sizeof n, "Ballistic Size %.0f Damping %.0f: rings as long as before (worst of 250 Hz, 1, 4 kHz, share)", w.size * 100, w.damp * 100); check(n, std::fabs(worst) < .12, worst);
        size_t on = 0; const double pk = peakOf(r.first, 0, r.first.size()); while (on < r.first.size() && std::fabs(r.first[on]) < .02 * pk && std::fabs(r.second[on]) < .02 * pk) on++;
        std::snprintf(n, sizeof n, "Ballistic Size %.0f Damping %.0f: begins when it did (ms later)", w.size * 100, w.damp * 100); check(n, std::fabs(on / 48000. - .01 - w.first) < .004, 1000 * (on / 48000. - .01 - w.first));
        if (w.size > 0) {      // (at Size 0 the sound falls so fast that the fall itself reads as gaps)
            j.notes = {{.01, .0106, 60}}; j.secs = .3; const double g = gaps(room(j, "rvm"), .012 + w.first, .052 + w.first, 48000);      // before: -5 to -10 dB
            std::snprintf(n, sizeof n, "Ballistic Size %.0f Damping %.0f: no gaps between echoes in its first 40 ms (dB)", w.size * 100, w.damp * 100); check(n, g > -4, g);
        }
    }
    {
        const std::string N = "Ballistic: ";
        const auto r = room(hit, mix);
        check(N + "both sides alike (dB, left over right)", std::fabs(dB(energy(r.first) / energy(r.second))) < 1, dB(energy(r.first) / energy(r.second)));
        double lr = 0; for (size_t i = 0; i < r.first.size(); i++) lr += r.first[i] * r.second[i]; lr /= std::sqrt(energy(r.first) * energy(r.second));
        check(N + "the two sides are not the same sound (correlation)", std::fabs(lr) < .2, lr);
        for (double sr : {44100., 96000.}) {   // a clap made of noise holds as many samples more as the rate is higher: compare the room with the dry clap
            Job j = hit, k = hit; j.sr = sr; char n[120];
            auto over = [&](const Job& q, const std::pair<Vec, Vec>& w) { const Out o = render(with(q, mix, 0)); Vec a(o.L.begin(), o.L.end()), b(o.R.begin(), o.R.end()); double s = 0; for (double hz : {500., 1000., 2000.}) s += dB((energy(band(w.first, hz, q.sr)) + energy(band(w.second, hz, q.sr))) / (energy(band(a, hz, q.sr)) + energy(band(b, hz, q.sr)))) / 3; return s; };
            const auto w = room(j, mix); const double lv = over(j, w) - over(k, r), rt = ring(w, 1000, sr, .08) / ring(r, 1000, 48000, .08) - 1, hi = ring(w, 4000, sr, .08) / ring(r, 4000, 48000, .08) - 1;
            std::snprintf(n, sizeof n, "as loud at %.0f Hz as at 48000 (dB)", sr); check(N + n, std::fabs(lv) < 1, lv);
            std::snprintf(n, sizeof n, "rings as long at %.0f Hz as at 48000 (1 kHz, share)", sr); check(N + n, std::fabs(rt) < .08, rt);
            std::snprintf(n, sizeof n, "the highs die as fast at %.0f Hz as at 48000 (4 kHz, share)", sr); check(N + n, std::fabs(hi) < .08, hi);
        }
        const Out one = render(hit), two = render(hit); check(N + "two runs, bit for bit", one.L == two.L && one.R == two.R, 0);
        for (const std::vector<int>& bl : {std::vector<int>{1}, {64}, {480}, {37, 512, 1, 300, 64, 1023}}) {
            Job j = hit; j.blocks = bl; const Out o = render(j);
            check(N + "the same with blocks of " + (bl.size() > 1 ? "any size" : std::to_string(bl[0])), o.L == one.L && o.R == one.R, 0);
        }
        // knobs that jump under a dark held note: no click (the most over 6 kHz, against the note's peak; the room before gave -26 dB for Size)
        const Out plain = render(tone); const double pk = peakOf(Vec(plain.L.begin(), plain.L.end()), 0, plain.L.size());
        std::vector<Move> drag; for (int k = 0; k < 40; k++) drag.push_back({.7 + k * .01, "rvs", .7 - .015 * k});
        const std::pair<const char*, std::vector<Move>> knobs[] = {{"Size jumps", {{.7, "rvs", 1}, {.9, "rvs", 0}, {1.2, "rvs", .7}}}, {"Size is dragged", drag}, {"Damping jumps", {{.7, "rvd", 1}, {.9, "rvd", 0}}},
                                                                {"Reverb jumps to 0 and up again", {{.6, mix, 0}, {1, mix, 1}, {1.3, mix, .3}}}};
        for (auto& k : knobs) {
            Job j = tone; j.moves = k.second; const Out o = render(j); double w = 0;
            for (const auto* c : {&o.L, &o.R}) w = std::max(w, peakOf(above(Vec(c->begin(), c->end()), 6000, 48000), 24000, 70000));
            w = 20 * std::log10(std::max(w, 1e-12) / pk); check(N + k.first + ", no click (dB over 6 kHz under the note)", w < -58, w);
        }
        // a loud chord at full Reverb stays bounded
        Job loud = with(with(tone, mix, 1), "rvs", 1); loud.notes = {{.01, 4, 36}, {.01, 4, 48}, {.01, 4, 52}, {.01, 4, 55}}; loud.secs = 5; const Out lo = render(loud); double m = 0; bool fin = true;
        for (size_t i = 0; i < lo.L.size(); i++) { fin = fin && std::isfinite(lo.L[i]) && std::isfinite(lo.R[i]); m = std::max(m, (double)std::max(std::fabs(lo.L[i]), std::fabs(lo.R[i]))); }
        check(N + "a held chord at full Reverb stays bounded (peak)", fin && m < 8, m);
        // it rests, and costs nothing then; the next note is the first one again
        Job t = with(hit, "rvs", .2); t.secs = 14; t.notes = {{.01, .014, 60}, {10.01, 10.014, 60}}; double busy = 0, idle = 0; auto last = std::chrono::steady_clock::now();
        const Out o = render(t, [&](Instrument&, long f) { const auto now = std::chrono::steady_clock::now(); const double s = std::chrono::duration<double>(now - last).count(); last = now; if (f > 4800 && f < 24000) busy += s / 19200; if (f > 384000 && f < 470000) idle += s / 86000; });
        check(N + "exact silence once it has rung out", peakOf(Vec(o.L.begin(), o.L.end()), 6 * 48000, 10 * 48000) == 0, 0);
        const auto rr_ = room(t, mix); const double e1 = dB(energy(rr_.first, 0, 4 * 48000)), e2 = dB(energy(rr_.first, 10 * 48000));
        check(N + "a second note rings like the first (dB)", std::fabs(e1 - e2) < .7, e2 - e1);
        std::printf("     %scost while it rings %.3f %% of a core, silent %.3f %%\n", N.c_str(), busy * 48000 * 100, idle * 48000 * 100);
        // turned off while it rings and on again later: nothing old comes back
        Job off = tone; off.secs = 8; off.moves = {{1.6, mix, 0}, {6, mix, .5}}; const Out q = render(off);
        check(N + "turned off and on again: nothing old comes back (peak)", peakOf(Vec(q.L.begin(), q.L.end()), 6 * 48000, 8 * 48000) < 1e-6, peakOf(Vec(q.L.begin(), q.L.end()), 6 * 48000, 8 * 48000));
    }
    std::printf("room_check: %d of %d %s\n", total - fails, total, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
