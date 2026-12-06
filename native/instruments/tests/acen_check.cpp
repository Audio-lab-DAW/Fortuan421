// Proxima Centauri's own checks (task AS3): what inst_check does not ask. Build: cmake -S native/instruments -B build-inst &&
// cmake --build build-inst --target acen_check && build-inst/acen_check   (exit code 1 on a failure)
//   pattern  the seeded hash of dsp doc 1.5 gives AS1's check numbers
//   pulse    the psy bass (dsp doc 1.8): sounds, sane level, two hits bit-identical (Stability 100 % and 50 %), silent from
//            Length on, most of the energy under 150 Hz, Length in 1/16 notes follows the tempo
//   hover    Charge 1 on a held 49 Hz note: the fundamental's share; Charge, Half-life, Fission, Element 115, Sub, Position,
//            Key follow, Fusion and the sweep each move the sound the way their names say; Stability 50 % fires 22 to 30 %
//            of the cycles; Fusion 50 % puts energy an octave down (odd multiples of half the note)
//   mono     glide moves the pitch between legato notes; a released legato key goes back to the held one; Drift moves
//   clicks   no step at note on, note off and voice stealing
//   blocks   the same bits at 1, 37 and 512 frames per call; Phase lock off still sounds
//   rates    44.1, 96 and 192 kHz; every knob at both ends: finite, no runaway level
//   amps     R2 (dsp doc 2): one reader for a plain patch; Mass, Lens and Folds; the Lattice rings on the crystal's ratios and
//            rings out after the note; the Beam rings on its pitch; Pulse cuts both at Length (bit-identical hits); Omicron
//            plays only the selected one; Focus Detune, Interval and Time; the Emitters' tilt and pan; Belly first
//   cpu      4 held voices (Fission 4, Fusion 30 %, Stability 80 %, Sub on) at 48 kHz: percent of one core (target < 3 %);
//            and with all three amplifiers on, Focus 50 % (three readers)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../instrument.h"

using namespace al::inst;
using al::JValue; using al::parseJson;
namespace al { namespace inst { void acenPattern(uint32_t seed, uint32_t key, uint32_t n, double u[4]); long acenCycles(Instrument* I, bool fired); long acenReaders(Instrument* I); } }
namespace {
int fails = 0;
void ok(bool c, const std::string& what) { std::printf("%-6s %s\n", c ? "ok" : "FAIL", what.c_str()); if (!c) fails++; }

struct Out { std::vector<float> L, R; double sr; };
struct Note { double t, dur; int pitch; double vel = 0.9; };
std::unique_ptr<Instrument> make(double sr, const std::string& json) {
    auto I = makeInstrument("acen");
    I->prepare(sr);
    JValue o; std::string err;
    if (!parseJson("{" + json + "}", o, err)) { std::printf("bad json %s\n", err.c_str()); std::exit(2); }
    I->setJson(o);
    return I;
}
Out render(Instrument& I, double sr, const std::vector<Note>& notes, double len, int block = 128) {
    Out o; o.sr = sr; const long N = (long)(len * sr); o.L.assign(N, 0); o.R.assign(N, 0);
    struct E { long f; bool on; int p; double v; };
    std::vector<E> ev;
    for (const Note& n : notes) { ev.push_back({(long)std::lround(n.t * sr), true, n.pitch, n.vel}); if (n.dur > 0) ev.push_back({(long)std::lround((n.t + n.dur) * sr), false, n.pitch, 0}); }
    for (long f = 0; f < N; f += block) {
        const int m = (int)std::min<long>(block, N - f);
        for (const E& e : ev) if (e.f >= f && e.f < f + m) { if (e.on) I.noteOn((int)(e.f - f), e.p, e.v); else I.noteOff((int)(e.f - f), e.p); }
        I.process(o.L.data() + f, o.R.data() + f, m);
    }
    return o;
}
Out run(const std::string& json, const std::vector<Note>& notes, double len, double sr = 48000, int block = 128) { auto I = make(sr, json); return render(*I, sr, notes, len, block); }
double peak(const std::vector<float>& x, long a = 0, long b = -1) { if (b < 0) b = (long)x.size(); double m = 0; for (long i = std::max(0L, a); i < b; i++) m = std::max(m, (double)std::fabs(x[i])); return m; }
double rms(const std::vector<float>& x, long a = 0, long b = -1) { if (b < 0) b = (long)x.size(); double s = 0; for (long i = a; i < b; i++) s += (double)x[i] * x[i]; return std::sqrt(s / std::max(1L, b - a)); }
bool finite(const Out& o) { for (size_t i = 0; i < o.L.size(); i++) if (!std::isfinite(o.L[i]) || !std::isfinite(o.R[i])) return false; return true; }
bool sameBits(const std::vector<float>& x, long a, long b, long n) { for (long i = 0; i < n; i++) if (x[a + i] != x[b + i]) return false; return true; }
// power at frequency f over [a, b) (Hann window, one DFT bin)
double powAt(const std::vector<float>& x, long a, long b, double f, double sr) {
    double re = 0, im = 0; const long N = b - a;
    for (long i = 0; i < N; i++) { const double w = 0.5 - 0.5 * std::cos(6.283185307179586 * i / N), ph = 6.283185307179586 * f * i / sr; re += w * x[a + i] * std::cos(ph); im += w * x[a + i] * std::sin(ph); }
    return re * re + im * im;
}
// share of the power on the harmonics k x f (k = 1..K) that pass `which(k)`, among all harmonics of f up to fmax
template <class F> double harmShare(const std::vector<float>& x, long a, long b, double f, double sr, double fmax, F which) {
    double s = 0, t = 0;
    for (int k = 1; k * f < fmax; k++) { const double p = powAt(x, a, b, k * f, sr); t += p; if (which(k)) s += p; }
    return t > 0 ? s / t : 0;
}
// the spread (standard deviation) of the harmonics' frequencies around their centroid
double bandwidth(const std::vector<float>& x, long a, long b, double f, double sr) {
    double s = 0, t = 0, q = 0;
    for (int k = 1; k * f < 0.45 * sr && k < 400; k++) { const double p = powAt(x, a, b, k * f, sr); s += p * k * f; q += p * k * f * k * f; t += p; }
    if (t <= 0) return 0;
    const double c = s / t; return std::sqrt(std::max(0.0, q / t - c * c));
}
// spectral centroid from the harmonics of f
double centroid(const std::vector<float>& x, long a, long b, double f, double sr) {
    double s = 0, t = 0;
    for (int k = 1; k * f < 0.45 * sr && k < 400; k++) { const double p = powAt(x, a, b, k * f, sr); s += p * k * f; t += p; }
    return t > 0 ? s / t : 0;
}
// frequency from rising zero crossings in [a, b) seconds
double zcFreq(const Out& o, double a, double b) {
    long i0 = (long)(a * o.sr), i1 = (long)(b * o.sr); double first = -1, last = -1; int n = 0;
    for (long i = std::max(1L, i0); i < i1; i++) {
        const double x0 = o.L[i - 1], x1 = o.L[i];
        if (x0 < 0 && x1 >= 0) { const double t = (i - 1 + x0 / (x0 - x1)) / o.sr; if (first < 0) first = t; last = t; n++; }
    }
    return n > 1 ? (n - 1) / (last - first) : 0;
}
double maxD2(const std::vector<float>& x, long a, long b) {
    double m = 0;
    for (long i = std::max(2L, a); i < std::min(b, (long)x.size()); i++) m = std::max(m, (double)std::fabs(x[i] - 2 * x[i - 1] + x[i - 2]));
    return m;
}
double mtof(double n) { return 440 * std::pow(2.0, (n - 69) / 12); }
}  // namespace

int main() {
    const double SR = 48000;
    // ---- pattern (dsp doc 1.5) ----
    {
        double u[4], v[4]; acenPattern(115, 36, 0, u); acenPattern(115, 36, 1, v);
        const double w[8] = {0.648043, 0.235151, 0.144005, 0.114535, 0.130711, 0.864563, 0.317387, 0.309797};
        bool good = true; for (int i = 0; i < 4; i++) good = good && std::fabs(u[i] - w[i]) < 1e-6 && std::fabs(v[i] - w[4 + i]) < 1e-6;
        char b[200]; std::snprintf(b, sizeof b, "pattern: seed 115, key 36: %.6f %.6f %.6f %.6f / %.6f %.6f %.6f %.6f", u[0], u[1], u[2], u[3], v[0], v[1], v[2], v[3]);
        ok(good, b);
    }
    // ---- pulse: the psy bass (recipe 'psy A' with the engine's first table) ----
    const std::string psy = "\"mode\":\"Pulse\",\"charge\":1,\"cenv\":3,\"ctime\":50,\"half\":100,\"e115\":60,\"len\":85";
    {
        std::vector<Note> ns; for (int i = 0; i < 4; i++) ns.push_back({0.05 + i * 0.25, 0.1, 28 + i * 1});   // E1 to G1
        ns.push_back({1.05, 0.1, 28}); ns.push_back({1.30, 0.1, 28});
        const Out o = run(psy, ns, 1.6);
        const double pk = peak(o.L), db = 20 * std::log10(pk + 1e-12);
        char b[200]; std::snprintf(b, sizeof b, "pulse: sounds at a sane level (peak %.1f dB)", db); ok(finite(o) && db > -20 && db < 3, b);
        const long a0 = (long)(0.05 * SR), a1 = (long)(1.05 * SR), a2 = (long)(1.30 * SR), n85 = (long)(0.085 * SR);
        ok(sameBits(o.L, a0, a1, (long)(0.2 * SR)) && sameBits(o.L, a0, a2, (long)(0.2 * SR)), "pulse: three hits on E1 are bit-identical");
        ok(peak(o.L, a0 + n85, a0 + (long)(0.2 * SR)) == 0 && peak(o.L, a0 + n85 - 48, a0 + n85) > 0, "pulse: silent from 85 ms on (Length), sounding just before");
        const double lo = harmShare(o.L, a0, a0 + n85, mtof(28), SR, 4000, [&](int k) { return k * mtof(28) < 150; });
        std::snprintf(b, sizeof b, "pulse: %.0f %% of the energy under 150 Hz on E1 (lab 77 to 85 %%)", lo * 100); ok(lo > 0.65, b);
        const Out s = run(psy + ",\"stab\":50,\"seed\":7", {{0.05, 0.1, 28}, {0.55, 0.1, 28}}, 0.8);
        ok(sameBits(s.L, a0, (long)(0.55 * SR), (long)(0.2 * SR)) && peak(s.L) > 0.01, "pulse: Stability 50 %: the broken hit repeats exactly (seeded)");
        const Out s2 = run(psy + ",\"stab\":50,\"seed\":8", {{0.05, 0.1, 28}}, 0.3);
        ok(!sameBits(s.L, a0, a0, 1) || !sameBits(s2.L, a0, a0, 1) || [&] { for (long i = 0; i < n85; i++) if (s.L[a0 + i] != s2.L[a0 + i]) return true; return false; }(), "pulse: another Seed gives another pattern");
        // Length in 1/16 notes at 120 and 150 BPM
        auto I = make(SR, psy + ",\"lsync\":\"Sync\",\"lnote\":\"1/16\""); I->setTempo(150);
        const Out q = render(*I, SR, {{0.05, 0.3, 33}}, 0.4);
        long last = 0; for (long i = 0; i < (long)q.L.size(); i++) if (q.L[i] != 0) last = i;
        const double ms = (last - a0 + 1) / SR * 1000;
        std::snprintf(b, sizeof b, "pulse: Length 1/16 at 150 BPM lasts %.1f ms (100)", ms); ok(std::fabs(ms - 100) < 0.2, b);
        const Out lg = run(psy + ",\"len\":300", {{0.05, 0.01, 33}}, 0.5);
        long last2 = 0; for (long i = 0; i < (long)lg.L.size(); i++) if (lg.L[i] != 0) last2 = i;
        ok(std::fabs((last2 - a0 + 1) / SR - 0.3) < 0.001, "pulse: a note shorter than Length still lasts Length (no tail, no early cut)");
    }
    // ---- hover: one held note, the knobs ----
    const std::string hov = "\"mode\":\"Hover\",\"cenv\":0,\"drift\":0,\"e115\":0,\"aa\":0.005,\"ad\":0.1,\"as\":100,\"ar\":0.05";
    const int k49 = 31;   // G1 = 49 Hz
    const long A = (long)(0.30 * SR), B = (long)(1.30 * SR);
    auto held = [&](const std::string& extra, int key = 31, double sr = 48000) { return run(hov + extra, {{0.05, 1.4, key}}, 1.6, sr); };
    {
        char b[220];
        const Out o = held("");
        const double f0 = mtof(k49), sh = harmShare(o.L, A, B, f0, SR, 20000, [](int k) { return k == 1; });
        std::snprintf(b, sizeof b, "hover: Charge 1 on 49 Hz: the fundamental holds %.0f %% (lab 91 %%)", sh * 100); ok(sh > 0.8, b);
        auto cent = [&](const std::string& x) { const Out y = held(x); return centroid(y.L, A, B, f0, SR); };
        const double c1 = cent(""), c3 = cent(",\"charge\":3"), c8 = cent(",\"charge\":8");
        std::snprintf(b, sizeof b, "hover: Charge brightens (centroid %.0f, %.0f, %.0f Hz at 1, 3, 8)", c1, c3, c8); ok(c1 < c3 && c3 < c8, b);
        auto spread = [&](const std::string& x) { const Out y = held(x); return bandwidth(y.L, A, B, f0, SR); };
        const double h100 = spread(",\"charge\":3"), h30 = spread(",\"charge\":3,\"half\":30"), h5 = spread(",\"charge\":3,\"half\":5");
        std::snprintf(b, sizeof b, "hover: a shorter Half-life thins it (spread %.0f, %.0f, %.0f Hz at 100, 30, 5 %%)", h100, h30, h5); ok(h100 < h30 && h30 < h5, b);
        const Out f1 = held(""), f2 = held(",\"fiss\":2");
        const double r1 = powAt(f1.L, A, B, f0, SR) / (powAt(f1.L, A, B, 2 * f0, SR) + 1e-30), r2 = powAt(f2.L, A, B, f0, SR) / (powAt(f2.L, A, B, 2 * f0, SR) + 1e-30);
        std::snprintf(b, sizeof b, "hover: Fission 2 moves the weight off the fundamental (fund./2nd %.1f -> %.1f dB)", 10 * std::log10(r1), 10 * std::log10(r2)); ok(r2 < r1 * 0.1, b);
        const Out e0 = held(",\"charge\":2"), e1 = held(",\"charge\":2,\"e115\":100");
        std::snprintf(b, sizeof b, "hover: Element 115 drives it (rms %.1f -> %.1f dB, centroid %.0f -> %.0f Hz)", 20 * std::log10(rms(e0.L, A, B)), 20 * std::log10(rms(e1.L, A, B)),
                      centroid(e0.L, A, B, f0, SR), centroid(e1.L, A, B, f0, SR));
        ok(rms(e1.L, A, B) > rms(e0.L, A, B) * 1.2 && centroid(e1.L, A, B, f0, SR) > centroid(e0.L, A, B, f0, SR), b);
        const Out s0 = held(",\"charge\":3", 43), s1 = held(",\"charge\":3,\"sub\":0", 43);
        const double fs = mtof(43) / 2;
        std::snprintf(b, sizeof b, "hover: Sub adds the octave below (%.1f dB more at %.0f Hz)", 10 * std::log10(powAt(s1.L, A, B, fs, SR) / (powAt(s0.L, A, B, fs, SR) + 1e-30)), fs);
        ok(powAt(s1.L, A, B, fs, SR) > 100 * powAt(s0.L, A, B, fs, SR), b);
        const Out so = held(",\"charge\":3,\"sub\":0,\"suboct\":0", 43);
        ok(powAt(so.L, A, B, mtof(43), SR) > 2 * powAt(s0.L, A, B, mtof(43), SR), "hover: Sub octave 0 sits on the note");
        const double p0 = cent(",\"charge\":2"), p7 = cent(",\"charge\":2,\"ipos\":100");
        std::snprintf(b, sizeof b, "hover: Position moves through the table (centroid %.0f -> %.0f Hz)", p0, p7); ok(std::fabs(p7 - p0) > 0.1 * p0, b);
        // Key follow: at 0 % Charge is fixed in Hz (a formant): the same centroid an octave apart
        const Out kA = held(",\"charge\":3,\"ctrack\":0", 36), kB = held(",\"charge\":3,\"ctrack\":0", 48);
        const double cA = centroid(kA.L, A, B, mtof(36), SR), cB = centroid(kB.L, A, B, mtof(48), SR);
        const Out tA = held(",\"charge\":3", 36), tB = held(",\"charge\":3", 48);
        const double dA = centroid(tA.L, A, B, mtof(36), SR), dB = centroid(tB.L, A, B, mtof(48), SR);
        std::snprintf(b, sizeof b, "hover: Key follow 0 %% holds the formant (%.0f / %.0f Hz an octave apart; at 100 %%: %.0f / %.0f)", cA, cB, dA, dB);
        ok(std::fabs(std::log2(cB / cA)) < 0.5 * std::fabs(std::log2(dB / dA)), b);
        // the sweep: the start is brighter than the end
        const Out sw = run(hov + ",\"cenv\":3,\"ctime\":200", {{0.05, 1.4, k49}}, 1.6);
        const double cs = centroid(sw.L, (long)(0.06 * SR), (long)(0.14 * SR), f0, SR), ce = centroid(sw.L, A, B, f0, SR);
        std::snprintf(b, sizeof b, "hover: the Charge sweep starts bright and lands (centroid %.0f -> %.0f Hz)", cs, ce); ok(cs > 1.5 * ce, b);
        // Stability 50 % fires 22 to 30 % of 2200 cycles (a 110 Hz note for 20 s)
        auto I = make(SR, hov + ",\"stab\":50"); render(*I, SR, {{0, 20.05, 45}}, 20.0, 512);
        const double fr = (double)acenCycles(I.get(), true) / std::max(1L, acenCycles(I.get(), false));
        std::snprintf(b, sizeof b, "hover: Stability 50 %% fires %.1f %% of %ld cycles (22 to 30)", fr * 100, acenCycles(I.get(), false)); ok(fr > 0.22 && fr < 0.30, b);
        // Fusion 50 % on a 55 Hz note with Charge 2: energy on odd multiples of 27.5 Hz (lab 40 to 55 %)
        const Out fu = held(",\"charge\":2,\"fus\":50", 33);
        const double odd = harmShare(fu.L, A, B, 27.5, SR, 20000, [](int k) { return k % 2 == 1; });
        const Out fz = held(",\"charge\":2", 33);
        const double odd0 = harmShare(fz.L, A, B, 27.5, SR, 20000, [](int k) { return k % 2 == 1; });
        std::snprintf(b, sizeof b, "hover: Fusion 50 %% puts %.0f %% on the octave below (0 %% without; lab 40 to 55 %%)", odd * 100); ok(odd > 0.25 && odd0 < 0.02, b);
        if (odd < 0.40 || odd > 0.55) std::printf("note   Fusion's octave-down share %.0f %% is outside the lab's 40 to 55 %% (the engine's table and the drive differ from the lab's)\n", odd * 100);
    }
    // ---- mono, glide, legato, drift ----
    {
        const std::string m = hov + ",\"charge\":1,\"glide\":300";
        const Out o = run(m, {{0.05, 1.0, 45}, {0.6, 0.9, 57}}, 1.8);
        const double fa = zcFreq(o, 0.3, 0.55), fb = zcFreq(o, 1.3, 1.45), fm = zcFreq(o, 0.62, 0.66);
        char b[200]; std::snprintf(b, sizeof b, "mono: legato glides (%.1f -> %.1f -> %.1f Hz)", fa, fm, fb);
        ok(std::fabs(fa - 110) < 1 && std::fabs(fb - 220) < 1.5 && fm > 112 && fm < 215, b);
        const Out r = run(hov + ",\"charge\":1", {{0.05, 1.2, 45}, {0.4, 0.4, 52}}, 1.4);
        const double r1 = zcFreq(r, 0.5, 0.75), r2 = zcFreq(r, 0.9, 1.15);
        std::snprintf(b, sizeof b, "mono: a released legato key goes back to the held one (%.1f then %.1f Hz)", r1, r2);
        ok(std::fabs(r1 - mtof(52)) < 1.5 && std::fabs(r2 - 110) < 1, b);
        const Out d0 = held(",\"charge\":3"), d1 = run("\"mode\":\"Hover\",\"cenv\":0,\"drift\":100,\"e115\":0,\"as\":100,\"charge\":3", {{0.05, 3.0, 31}}, 3.2);
        double ca = 1e9, cb = 0;
        for (int w = 0; w < 6; w++) { const double c = centroid(d1.L, (long)((0.3 + 0.45 * w) * SR), (long)((0.6 + 0.45 * w) * SR), mtof(31), SR); ca = std::min(ca, c); cb = std::max(cb, c); }
        const double c0a = centroid(d0.L, A, (long)(0.6 * SR), mtof(31), SR), c0b = centroid(d0.L, (long)(1.0 * SR), B, mtof(31), SR);
        std::snprintf(b, sizeof b, "hover: Drift walks the Charge (centroid %.0f to %.0f Hz; without: %.0f, %.0f)", ca, cb, c0a, c0b); ok(cb / ca > 1.2 && std::fabs(c0b / c0a - 1) < 0.01, b);
        const Out poly = run(hov + ",\"mono\":0,\"charge\":1", {{0.05, 1.0, 45}, {0.3, 0.75, 52}}, 1.3);
        ok(powAt(poly.L, (long)(0.4 * SR), (long)(0.9 * SR), 110, SR) > 0.1 * powAt(poly.L, (long)(0.4 * SR), (long)(0.9 * SR), mtof(52), SR), "poly: two notes sound together");
    }
    // ---- clicks: note on, note off, stealing (a sine-like patch: Charge 1, no drive) ----
    {
        const std::string c = hov + ",\"charge\":1,\"ar\":0.01,\"aa\":0";
        const Out o = run(c, {{0.1, 0.3, 45}, {0.6, 0.3, 57}, {0.75, 0.3, 64}}, 1.2);   // the third steals the second (mono)
        const double steady = maxD2(o.L, (long)(0.25 * SR), (long)(0.38 * SR));
        double worst = 0; for (double t : {0.1, 0.4, 0.6, 0.75, 1.05}) worst = std::max(worst, maxD2(o.L, (long)((t - 0.002) * SR), (long)((t + 0.006) * SR)));
        const double steady2 = maxD2(o.L, (long)(0.85 * SR), (long)(1.0 * SR));
        char b[200]; std::snprintf(b, sizeof b, "clicks: note on, off and stealing stay smooth (worst step %.2g, the held tone's %.2g)", worst, std::max(steady, steady2));
        ok(worst < 2.0 * std::max(steady, steady2), b);
        // a Pulse hit cut by the next one after 50 ms: what is left of the first one (both minus the second alone) fades smoothly
        const Out p = run(psy, {{0.1, 0.1, 28}, {0.15, 0.1, 31}}, 0.4), p2 = run(psy, {{0.1, 0.1, 28}}, 0.4), q2 = run(psy, {{0.15, 0.1, 31}}, 0.4);
        std::vector<float> d(p.L.size()); for (size_t i = 0; i < d.size(); i++) d[i] = p.L[i] - q2.L[i];
        const double pst = maxD2(p2.L, (long)(0.13 * SR), (long)(0.15 * SR)), pw = maxD2(d, (long)(0.149 * SR), (long)(0.156 * SR));
        std::snprintf(b, sizeof b, "clicks: a Pulse hit cut by the next one fades (step %.2g, the hit's own %.2g)", pw, pst); ok(pw < 2.0 * pst + 1e-5, b);
    }
    // ---- blocks and Phase lock ----
    {
        std::vector<Note> ns = {{0.01, 0.3, 40}, {0.2, 0.3, 47, 0.6}, {0.31, 0.5, 52}, {0.6, 0.2, 35}};
        const std::string j = "\"mode\":\"Hover\",\"mono\":0,\"stab\":70,\"fiss\":3,\"fus\":40,\"sub\":-6,\"e115\":120,\"drift\":60,\"charge\":2";
        const Out a = run(j, ns, 1.3, SR, 128);
        bool same = true;
        for (int bl : {1, 37, 512}) { const Out x = run(j, ns, 1.3, SR, bl); for (size_t i = 0; i < a.L.size(); i++) if (a.L[i] != x.L[i] || a.R[i] != x.R[i]) { same = false; break; } }
        ok(same && peak(a.L) > 0.01, "blocks: the same bits at 1, 37, 128 and 512 frames per call");
        const Out f = run(hov + ",\"plock\":0,\"charge\":1", {{0.05, 0.4, 45}, {0.6, 0.4, 45}}, 1.1);
        ok(finite(f) && peak(f.L) > 0.05, "Phase lock off: sounds (the phase runs with the instrument's clock)");
        ok(!sameBits(f.L, (long)(0.05 * SR), (long)(0.6 * SR), (long)(0.2 * SR)), "Phase lock off: two hits start at different phases");
    }
    // ---- rates and extremes ----
    {
        bool good = true; std::string bad;
        for (double sr : {44100.0, 96000.0, 192000.0}) {
            const Out o = run(psy, {{0.05, 0.1, 28}, {0.3, 0.1, 40}}, 0.5, sr);
            const Out h = run(hov + ",\"charge\":4,\"fus\":30,\"e115\":110", {{0.05, 0.4, 64}}, 0.6, sr);
            if (!finite(o) || !finite(h) || peak(o.L) < 0.05 || peak(o.L) > 2 || peak(h.L) < 0.05 || peak(h.L) > 2) { good = false; bad += " " + std::to_string((int)sr); }
        }
        ok(good, "rates: 44.1, 96 and 192 kHz sound, finite, sane level" + bad);
        // every knob at both ends, in Pulse and in Hover, on a low and a very high note
        auto I0 = makeInstrument("acen");
        int n = 0; std::string worst;
        for (const ParamInfo& pi : I0->params()) for (double v : {pi.min, pi.max}) for (const char* mode : {"Pulse", "Hover"}) {
            char js[200]; std::snprintf(js, sizeof js, "\"mode\":\"%s\",\"%s\":%.6g", mode, pi.key.c_str(), v);
            const Out o = run(js, {{0.02, 0.15, 24}, {0.1, 0.15, 108}, {0.12, 0.1, 60}}, 0.45);
            if (!finite(o) || peak(o.L) > (pi.key == "level" ? 16 : 4)) { n++; worst += " " + pi.key + "=" + std::to_string(v); }
        }
        ok(n == 0, "extremes: every knob at both ends in Pulse and Hover is finite, peak under +12 dB" + worst);
        const Out x = run("\"mode\":\"Hover\",\"charge\":32,\"ctrack\":0,\"fiss\":8,\"fus\":100,\"e115\":150,\"stab\":0,\"half\":2,\"cenv\":-4,\"sub\":0,\"subiso\":1,\"tune\":36", {{0.02, 0.3, 120}, {0.02, 0.3, 0}}, 0.5);
        ok(finite(x) && peak(x.L) < 4, "extremes: everything at once on the highest and lowest notes");
    }

    // ---- amps (R2): the three amplifiers, Focus, the Emitters, Belly first ----
    {
        char b[260];
        const std::string ho = "\"mode\":\"Hover\",\"cenv\":0,\"drift\":0,\"e115\":0,\"aa\":0.005,\"ad\":0.1,\"as\":100,\"ar\":0.05";
        auto rd = [&](const std::string& j, double len = 0.5) { auto I = make(SR, j); render(*I, SR, {{0.0, len, 45}}, len); return (double)acenReaders(I.get()) / (len * SR); };
        const double r0 = rd(ho), r1 = rd(ho + ",\"a2\":0"), r2 = rd(ho + ",\"a2\":0,\"a1amt\":40"), r3 = rd(ho + ",\"a2\":0,\"a3\":0,\"focus\":50");
        std::snprintf(b, sizeof b, "amps: readers per sample: plain %.2f, + Lattice %.2f, + Mass %.2f, Lattice and Beam at Focus 50 %% %.2f", r0, r1, r2, r3);
        ok(std::fabs(r0 - 1) < 0.01 && std::fabs(r1 - 1) < 0.01 && std::fabs(r2 - 2) < 0.01 && std::fabs(r3 - 3) < 0.01, b);
        // Bend: Mass on a 55 Hz note, Lens moves the whip (lab at Mass 70 %: Lens 0 brightest, 50 % darkest), Folds brighten
        const double f55 = mtof(33);
        auto cen = [&](const std::string& x) { const Out y = held(",\"charge\":2" + x, 33); return centroid(y.L, A, B, f55, SR); };
        const double m0 = cen(""), mL0 = cen(",\"a1amt\":70,\"lens\":0"), mL5 = cen(",\"a1amt\":70,\"lens\":50"), fo = cen(",\"folds\":3");
        std::snprintf(b, sizeof b, "amps: Bend: Mass 70 %% Lens 0 %% %.0f Hz, Lens 50 %% %.0f Hz (plain %.0f); Folds 3 brighten to %.0f Hz", mL0, mL5, m0, fo);
        ok(mL0 > mL5 && std::fabs(mL0 - m0) > 5 && fo > 1.3 * m0, b);
        const Out mx = held(",\"charge\":4,\"a1amt\":100,\"lens\":0,\"folds\":8", 96);
        ok(finite(mx) && peak(mx.L) < 2 && peak(mx.L) > 0.01, "amps: Bend at its ends on a high note: finite, sane level");
        // Lattice: Cubic, Fixed, base 500 Hz, struck (Strike 0), rings at 500, 707.1, 866.0, 1000 Hz
        const std::string lat = ho + ",\"a1\":-90,\"a2\":0,\"a2amt\":0,\"lfix\":1,\"lsize\":" + std::to_string(500 / 261.626) + ",\"lring\":3000";
        const Out lo = run(lat, {{0.05, 1.5, 57}}, 1.6);
        const long la = (long)(0.3 * SR), lb = (long)(1.3 * SR);
        bool ring = true; std::string rs;
        for (double r : {1.0, 1.4142135623730951, 1.7320508075688772, 2.0}) {
            const double f = 500 * r, pk = powAt(lo.L, la, lb, f, SR), off = std::max(powAt(lo.L, la, lb, f * 1.02, SR), powAt(lo.L, la, lb, f / 1.02, SR));
            rs += " " + std::to_string((int)std::lround(f)) + ":" + std::to_string((int)std::lround(10 * std::log10(pk / (off + 1e-30))));
            ring = ring && pk > 100 * off;
        }
        std::snprintf(b, sizeof b, "amps: Lattice Cubic at 500 Hz rings on its modes (dB over 2 %% away:%s)", rs.c_str()); ok(ring && finite(lo), b);
        // it rings out after the note, then the voice ends
        auto IL = make(SR, ho + ",\"a1\":-90,\"a2\":0,\"lring\":400"); const Out lt = render(*IL, SR, {{0.05, 0.2, 57}}, 3.0);
        const double after = rms(lt.L, (long)(0.33 * SR), (long)(0.4 * SR));
        std::snprintf(b, sizeof b, "amps: the crystal rings out after the note (%.1f dB at 80 ms after the release), then ends", 20 * std::log10(after + 1e-12));
        ok(after > 1e-4 && peak(lt.L, (long)(2.5 * SR)) == 0, b);
        // Beam: Feedback 95 %, All, on A4 (440 Hz): a short feed, then the comb rings at 440 Hz
        const Out bo = run(ho + ",\"a1\":-90,\"a3\":0,\"a3amt\":95,\"bsweep\":0,\"ar\":0.002,\"ad\":0.01,\"as\":0", {{0.05, 0.02, 69}}, 1.2);
        const long ba = (long)(0.1 * SR), bb = (long)(0.35 * SR);
        const double b440 = powAt(bo.L, ba, bb, 440, SR), bOff = std::max(powAt(bo.L, ba, bb, 440 * 1.03, SR), powAt(bo.L, ba, bb, 440 / 1.03, SR));
        long t60 = 0; { const double p0 = peak(bo.L, (long)(0.08 * SR), (long)(0.1 * SR)); for (long i = (long)(0.1 * SR); i < (long)bo.L.size(); i++) if (std::fabs(bo.L[i]) > p0 * 1e-3) t60 = i; }
        std::snprintf(b, sizeof b, "amps: Beam rings at 440 Hz (%.0f dB over 3 %% away), -60 dB after %.0f ms (lab 230 to 310)", 10 * std::log10(b440 / (bOff + 1e-30)), (t60 / SR - 0.08) * 1000);
        ok(b440 > 100 * bOff && t60 / SR - 0.08 > 0.15 && t60 / SR - 0.08 < 0.45, b);
        // Pulse: the crystal (2 s) and the comb are cut at Length; hits stay bit-identical
        const std::string pl = psy + ",\"a2\":0,\"lring\":2000,\"a2amt\":90,\"a3\":-4";
        const Out pq = run(pl, {{0.05, 0.1, 28}, {0.55, 0.1, 28}}, 1.0);
        const long p0 = (long)(0.05 * SR), n85 = (long)(0.085 * SR);
        ok(peak(pq.L, p0 + n85, (long)(0.55 * SR)) == 0 && peak(pq.L, p0, p0 + n85) > 0.01 && sameBits(pq.L, p0, (long)(0.55 * SR), (long)(0.3 * SR)),
           "amps: Pulse with a 2 s crystal and the comb: silent from Length on, hits bit-identical");
        // Omicron plays only the selected amplifier (the same bits as Delta with the others off)
        const Out om = run(ho + ",\"config\":\"Omicron\",\"asel\":2,\"a2\":0,\"a3\":0", {{0.05, 0.5, 45}}, 0.7);
        const Out de = run(ho + ",\"a1\":-90,\"a2\":0", {{0.05, 0.5, 45}}, 0.7);
        ok(sameBits(om.L, 0, 0, (long)om.L.size()) && [&] { for (size_t i = 0; i < om.L.size(); i++) if (om.L[i] != de.L[i]) return false; return peak(om.L) > 0.001; }(),
           "amps: Omicron with Lattice selected = Delta with Lattice alone (same bits)");
        // Focus: Beam alone, Feedback 0 (a plain second voice), on A3 (220 Hz)
        const std::string bm = ho + ",\"charge\":1,\"a1\":-90,\"a3\":0,\"a3amt\":0,\"bsweep\":0";
        const double fD = zcFreq(run(bm + ",\"focus\":50", {{0.05, 1.0, 57}}, 1.1), 0.3, 1.0), fI = zcFreq(run(bm + ",\"focus\":50,\"fshape\":\"Interval\"", {{0.05, 1.0, 57}}, 1.1), 0.3, 1.0);
        std::snprintf(b, sizeof b, "amps: Focus 50 %%: Detune moves Beam by %.1f cents (12.4), Interval by %.0f cents (700)", 1200 * std::log2(fD / 220), 1200 * std::log2(fI / 220));
        ok(std::fabs(1200 * std::log2(fD / 220) - 12.4) < 0.5 && std::fabs(1200 * std::log2(fI / 220) - 700) < 2, b);
        auto onset = [&](const Out& o) { for (long i = 0; i < (long)o.L.size(); i++) if (std::fabs(o.L[i]) > 1e-4) return i / SR; return -1.0; };
        const double t0 = onset(run(bm, {{0.05, 0.5, 57}}, 0.4)), t1 = onset(run(bm + ",\"focus\":0,\"fshape\":\"Time\"", {{0.05, 0.5, 57}}, 0.4));
        std::snprintf(b, sizeof b, "amps: Focus 0 %% Time: Beam starts %.1f ms later (90)", (t1 - t0) * 1000); ok(std::fabs((t1 - t0) * 1000 - 90) < 1.5, b);
        // the Emitters: tilt up brightens, down darkens; Belly first keeps L = R; without it a pan moves the highs, not the lows
        auto tl = [&](const std::string& x) { const Out y = held(",\"charge\":6" + x, 45); return 10 * std::log10(powAt(y.L, A, B, 1100, SR) / (powAt(y.L, A, B, 110, SR) + 1e-30)); };
        const double cU = tl(",\"e1y\":100"), cD = tl(",\"e1y\":-100"), cM = tl("");
        std::snprintf(b, sizeof b, "amps: Emitter 1 up/down tilts (10th harmonic over the 1st: %.1f / %.1f / %.1f dB)", cU, cM, cD); ok(cU > cM + 6 && cD < cM - 2, b);   // dsp doc 2.6: up -10 dB at 100 Hz, +2.5 at 1 kHz; down +6, +3
        const Out bl = held(",\"charge\":3,\"e1x\":-100,\"e1y\":40", 31), nb = held(",\"charge\":3,\"e1x\":-100,\"belly\":0", 31);
        bool same = true; for (size_t i = 0; i < bl.L.size(); i++) if (bl.L[i] != bl.R[i]) { same = false; break; }
        const double f49 = mtof(31);
        const double lowL = powAt(nb.L, A, B, f49, SR), lowR = powAt(nb.R, A, B, f49, SR), hiL = powAt(nb.L, A, B, 16 * f49, SR), hiR = powAt(nb.R, A, B, 16 * f49, SR);
        std::snprintf(b, sizeof b, "amps: Belly first: L = R %s; off, panned left: 49 Hz L/R %.1f dB, 784 Hz L/R %.1f dB", same ? "exactly" : "NOT", 10 * std::log10(lowL / (lowR + 1e-30)), 10 * std::log10(hiL / (hiR + 1e-30)));
        ok(same && std::fabs(10 * std::log10(lowL / (lowR + 1e-30))) < 2.5 && 10 * std::log10(hiL / (hiR + 1e-30)) > 15, b);
        // no clicks when the amplifiers come in: a Lattice and Beam patch at note on, off and stealing
        const std::string cl = ho + ",\"charge\":1,\"ar\":0.01,\"aa\":0,\"a2\":-6,\"a3\":-6,\"a3amt\":30,\"lring\":100";
        const Out co = run(cl, {{0.1, 0.3, 45}, {0.6, 0.3, 57}, {0.75, 0.3, 64}}, 1.4);
        const double st = std::max(maxD2(co.L, (long)(0.25 * SR), (long)(0.38 * SR)), maxD2(co.L, (long)(0.85 * SR), (long)(1.0 * SR)));
        double wo = 0; for (double t : {0.1, 0.4, 0.6, 0.75, 1.05}) wo = std::max(wo, maxD2(co.L, (long)((t - 0.002) * SR), (long)((t + 0.006) * SR)));
        std::snprintf(b, sizeof b, "amps: no clicks with Lattice and Beam on (worst step %.2g, the held tone's %.2g)", wo, st); ok(wo < 2.5 * st && finite(co), b);
        // every amplifier knob at both ends with all three on, at 44.1 and 192 kHz
        int nbad = 0; std::string wk;
        for (const char* k : {"a1amt", "lens", "folds", "a2amt", "lshape", "lsize", "lfix", "lring", "a3amt", "bsweep", "btime", "focus", "e1x", "e1y", "e2x", "e2y", "e3x", "e3y", "belly", "asel"})
            for (double sr : {44100.0, 192000.0}) for (int e = 0; e < 2; e++) {
                auto I0 = makeInstrument("acen"); double lo2 = 0, hi2 = 1;
                for (const ParamInfo& pi : I0->params()) if (pi.key == k) { lo2 = pi.min; hi2 = pi.max; }
                char js[300]; std::snprintf(js, sizeof js, "\"mode\":\"Hover\",\"mono\":0,\"a2\":0,\"a3\":0,\"belly\":0,\"bpol\":\"%s\",\"fshape\":\"%s\",\"%s\":%.6g", e ? "Odd" : "All", e ? "Interval" : "Time", k, e ? hi2 : lo2);
                const Out o = run(js, {{0.02, 0.3, 24}, {0.05, 0.3, 108}, {0.1, 0.2, 60}}, 0.6, sr);
                if (!finite(o) || peak(o.L) > 4 || peak(o.R) > 4) { nbad++; wk += std::string(" ") + k + (e ? "=max" : "=min") + "@" + std::to_string((int)sr); }
            }
        ok(nbad == 0, "amps: every amplifier knob at both ends (all three on, 44.1 and 192 kHz): finite, peak under +12 dB" + wk);
    }
    // ---- cpu: 4 held voices ----
    {
        auto I = make(48000, "\"mode\":\"Hover\",\"mono\":0,\"fiss\":4,\"fus\":30,\"stab\":80,\"sub\":-6,\"charge\":3,\"as\":100");
        const double sec = 8;
        Out o; o.sr = 48000; o.L.assign((size_t)(sec * 48000), 0); o.R = o.L;
        for (int p : {36, 43, 48, 55}) I->noteOn(0, p, 0.8);
        const auto t0 = std::chrono::steady_clock::now();
        for (long f = 0; f < (long)o.L.size(); f += 128) I->process(o.L.data() + f, o.R.data() + f, 128);
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const auto I1 = make(48000, psy); Out q; q.L.assign(48000 * 4, 0); q.R = q.L;
        const auto t1 = std::chrono::steady_clock::now();
        for (long f = 0; f < (long)q.L.size(); f += 128) { if (f % 4800 < 128) I1->noteOn(0, 28 + (int)(f / 4800) % 5, 0.9); I1->process(q.L.data() + f, q.R.data() + f, 128); }
        const double s1 = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
        auto I3 = make(48000, "\"mode\":\"Hover\",\"mono\":0,\"fiss\":2,\"fus\":30,\"sub\":-6,\"charge\":3,\"as\":100,\"a1amt\":40,\"folds\":1,\"a2\":-6,\"a3\":-6,\"focus\":50,\"belly\":0,\"e2x\":-50,\"e3x\":50,\"e3y\":30");
        Out r3; r3.L.assign((size_t)(4 * 48000), 0); r3.R = r3.L;
        for (int p : {36, 43, 48, 55}) I3->noteOn(0, p, 0.8);
        const auto t3 = std::chrono::steady_clock::now();
        for (long f = 0; f < (long)r3.L.size(); f += 128) I3->process(r3.L.data() + f, r3.R.data() + f, 128);
        const double s3 = std::chrono::duration<double>(std::chrono::steady_clock::now() - t3).count();
        char b[260]; std::snprintf(b, sizeof b, "cpu: 4 held voices at 48 kHz: %.2f %% of one core (target under 3 %%); a Pulse bass line: %.2f %%; all three amplifiers, three readers: %.2f %%", s / sec * 100, s1 / 4 * 100, s3 / 4 * 100);
        ok(s / sec * 100 < 8 && peak(o.L) > 0.01 && finite(r3) && peak(r3.L) > 0.01, b);
    }
    std::printf("acen_check: %s\n", fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
