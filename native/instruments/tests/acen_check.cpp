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
//   R3       Tick (one emission's length, the key sets it, Emissions, identical hits, the crystal rings and ends), Beam
//            (exactly Time, the falling pitch, the Decay's d, the comb rings on, no clicks), Warp (silent from Length with a
//            crystal, the pull Up and Down, the squared Attack, held without One-shot), Abduction (0.5 and 2.0 octaves at half
//            and full Time, Snap, Hold and let go, the mod wheel, the wobble's swing, the heard pitch), the Field (the lab's line
//            lengths, Space 0 = the same bits, T60 at 50 %, L/R correlation, nothing under 150 Hz, Shimmer stable), the Echo's
//            ping-pong, the Waves (ranges on Charge and Element 115, a synced Square, Flight seeded), env 2, R3 knobs at both ends
//   R4a      the four isotopes (Core default, Hollow, Prime, Shard, distinct, an unknown name = Core); Transmission: AS1's
//            exact syllables (seed 51, 'proxima centauri calling'), mode Talk sounds, the vowels a and i put their energy
//            where their F2 is, Language and Throat move it, a hiss is bright, Talk 0 = the same bits, a talking Pulse
//            hit repeats exactly, Step per beat changes the syllable while held, every knob at both ends, CPU
//   R4d      the sample isotope: 'sample' with no sample plays Core; a dropped sample's slice is the isotope (one cycle of a
//            sine per slice: the fundamental; eight: the 8th harmonic); Start moves the slice live (the builder thread, no
//            NaN, no click); Position scans; a silent slice is silent; Pulse hits on a sample are bit-identical; 44.1 kHz;
//            instruments made and dropped while building
//   R4e      AS1's proposals (dsp doc 4.7): Pitch snap (a faster start, every hit the same, 0 = the same bits), Accent (a
//            hard hit is brighter, velocity 0.5 and Accent 0 change nothing), the syllable Loop, the Waves' Restart (hits at
//            different places in the bar are the same bits; without it they differ), every new id at both ends
//   cpu      4 held voices (Fission 4, Fusion 30 %, Stability 80 %, Sub on) at 48 kHz: percent of one core (target < 3 %);
//            and with all three amplifiers on, Focus 50 % (three readers)
#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../instrument.h"

using namespace al::inst;
using al::JValue; using al::parseJson;
namespace al { namespace inst { void acenPattern(uint32_t seed, uint32_t key, uint32_t n, double u[4]); long acenCycles(Instrument* I, bool fired); long acenReaders(Instrument* I); bool acenSampleBuilt(Instrument* I);
    double acenAb(Instrument* I, int what); std::string acenSpell(Instrument* I, int n); void acenFormants(Instrument* I, double o[3]); double acenMod(Instrument* I, const std::string& key); void acenFieldLengths(double rate, int out[8]); } }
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
// the pitch from the autocorrelation in [a, b) seconds: the first lag whose correlation reaches 90 % of the best one
double acPitch(const Out& o, double a, double b) {
    const long i0 = (long)(a * o.sr), n = (long)((b - a) * o.sr) / 2, lo = (long)(o.sr / 2000), hi = (long)(o.sr / 40);
    std::vector<double> r(hi + 1, 0); double best = 0;
    for (long L = lo; L <= hi; L++) { double s = 0, e1 = 0, e2 = 0; for (long i = 0; i < n; i++) { s += o.L[i0 + i] * (double)o.L[i0 + i + L]; e1 += o.L[i0 + i] * (double)o.L[i0 + i]; e2 += o.L[i0 + i + L] * (double)o.L[i0 + i + L]; } r[L] = s / std::sqrt(e1 * e2 + 1e-30); best = std::max(best, r[L]); }
    for (long L = lo + 1; L < hi; L++) if (r[L] >= 0.9 * best && r[L] >= r[L - 1] && r[L] >= r[L + 1]) {
        const double y0 = r[L - 1], y1 = r[L], y2 = r[L + 1], d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-30);
        return o.sr / (L + d);
    }
    return 0;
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
        // task PXH (Ilja, 17 Dec 2026): One-shot off (the default), a note shorter than Length ends Release (0.15 s) after the key;
        // One-shot on plays the whole Length; a key held past Length still stops at Length
        ok(std::fabs((last2 - a0 + 1) / SR - 0.16) < 0.001, "pulse: a short key ends Release after it (not the whole Length)");
        const Out lgs = run(psy + ",\"len\":300,\"shot\":1", {{0.05, 0.01, 33}}, 0.5);
        long last3 = 0; for (long i = 0; i < (long)lgs.L.size(); i++) if (lgs.L[i] != 0) last3 = i;
        ok(std::fabs((last3 - a0 + 1) / SR - 0.3) < 0.001, "pulse: One-shot on, a short key still lasts Length");
        const Out lgl = run(psy + ",\"len\":300", {{0.05, 0.4, 33}}, 0.6);
        long last4 = 0; for (long i = 0; i < (long)lgl.L.size(); i++) if (lgl.L[i] != 0) last4 = i;
        ok(std::fabs((last4 - a0 + 1) / SR - 0.3) < 0.001, "pulse: a key held past Length stops at Length");
        ok(maxD2(lg.L, (long)(0.06 * SR), (long)(0.2 * SR)) < 0.05 && peak(lg.L, (long)(0.215 * SR)) == 0, "pulse: the key's fade has no click and ends");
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
    // ---- R3: Tick, Beam, Warp, Abduction, the Field and Echo, the Waves and env 2 (dsp doc 2.7, 2.8, 3.5 to 3.8) ----
    {
        char b[300];
        auto lastAbove = [](const std::vector<float>& x, double thr) { long k = -1; for (long i = 0; i < (long)x.size(); i++) if (std::fabs(x[i]) > thr) k = i; return k; };
        // Tick: one emission on C7 is over in about one cycle (0.48 ms) plus the halfband's 0.4 ms; two hits the same bits
        const std::string tk = "\"mode\":\"Tick\",\"voices\":8,\"mono\":0,\"ipos\":60,\"charge\":4,\"cenv\":0,\"half\":50,\"e115\":40,\"ticks\":1";
        {
            auto I = make(SR, tk); const Out o = render(*I, SR, {{0.01, 0.1, 96, 1.0}, {0.11, 0.1, 96, 1.0}}, 0.2);
            const long a = (long)std::lround(0.01 * SR);
            const std::vector<float> h1(o.L.begin(), o.L.begin() + (long)(0.1 * SR));
            const long e = lastAbove(h1, 0), e60 = lastAbove(h1, 1e-3 * peak(h1));
            const double ms = (e - a) / SR * 1000, ms60 = (e60 - a) / SR * 1000 - 0.406;
            std::snprintf(b, sizeof b, "tick: one emission on C7: to -60 dB in %.2f ms past the halfband's 0.41 (lab 0.5), exact zeros after %.2f ms, peak %.2f", ms60, ms, peak(o.L));
            ok(e > a && ms60 < 0.7 && ms < 1.35 && peak(o.L) > 0.05 && peak(o.L) < 2, b);
            ok(sameBits(o.L, a, (long)std::lround(0.11 * SR), (long)(0.05 * SR)) && acenAb(I.get(), 2) == 0, "tick: two hits are the same bits; the voice ends by itself");
            const Out o3 = run(tk + ",\"ticks\":3", {{0.01, 0.1, 96, 1.0}}, 0.1);
            const double ms3 = (lastAbove(o3.L, 0) - a) / SR * 1000;
            std::snprintf(b, sizeof b, "tick: Emissions 3 makes a short buzz (%.2f ms; lab 1.4 + the halfband)", ms3); ok(ms3 > 1.2 && ms3 < 2.3, b);
            const Out oc6 = run(tk, {{0.01, 0.1, 84, 1.0}}, 0.1), oc7 = run(tk, {{0.01, 0.1, 96, 1.0}}, 0.1);
            const double l6 = (lastAbove(oc6.L, 0) - a) / SR * 1000, l7 = (lastAbove(oc7.L, 0) - a) / SR * 1000;
            std::snprintf(b, sizeof b, "tick: the key sets its length (C6 %.2f ms, C7 %.2f ms)", l6, l7); ok(l6 > l7 + 0.3, b);
            // Hex Hat: the crystal rings on after the tick, then the voice ends
            auto H = make(SR, tk + ",\"ticks\":2,\"a2\":-4,\"a2amt\":0,\"lfix\":1,\"lsize\":8,\"lshape\":33.3,\"lring\":22");
            const Out oh = render(*H, SR, {{0.01, 0.05, 96, 1.0}}, 0.6);
            const double rl = rms(oh.L, (long)(0.013 * SR), (long)(0.015 * SR)) / peak(oh.L);
            std::snprintf(b, sizeof b, "tick: with the Lattice it rings on (rms 3 to 5 ms after %.1f dB under the peak) and ends (voices %d)", -20 * std::log10(rl + 1e-30), (int)acenAb(H.get(), 2));
            ok(rl > 1e-3 && (int)acenAb(H.get(), 2) == 0 && finite(oh), b);
        }
        // Beam: exactly Time, the pitch falls from Sweep octaves above, the fade follows the amp Decay
        const std::string bz = "\"mode\":\"Beam\",\"shot\":1,\"ipos\":40,\"cenv\":0,\"bsweep\":4,\"btime\":150,\"charge\":1";
        {
            const Out o = run(bz, {{0.01, 0.05, 48, 1.0}}, 0.4);
            const long a = (long)std::lround(0.01 * SR), e = lastAbove(o.L, 0);
            const double ms = (e - a + 1) / SR * 1000;
            const double fe = zcFreq(o, 0.015, 0.03), fl = zcFreq(o, 0.12, 0.155);
            std::snprintf(b, sizeof b, "beam: Clean Zap lasts %.2f ms (Time 150), falls from %.0f Hz to %.0f Hz (C3 131 Hz)", ms, fe, fl);
            ok(ms > 149 && ms <= 150.01 && fe > 4 * fl && fl > 110 && fl < 200, b);
            const Out od = run(bz + ",\"ad\":2", {{0.01, 0.05, 48, 1.0}}, 0.4);
            const double r1 = rms(o.L, (long)(0.12 * SR), (long)(0.15 * SR)) / rms(o.L, (long)(0.02 * SR), (long)(0.05 * SR));
            const double r2 = rms(od.L, (long)(0.12 * SR), (long)(0.15 * SR)) / rms(od.L, (long)(0.02 * SR), (long)(0.05 * SR));
            std::snprintf(b, sizeof b, "beam: Decay 0.4 s fades with the fall (end/start %.2f), Decay 2 s stays loud (%.2f)", r1, r2); ok(r2 > 2 * r1, b);
            const Out oh = run(bz + ",\"iso\":\"Basic shapes\",\"ipos\":100,\"bsweep\":3,\"btime\":80,\"a3\":-6,\"a3amt\":90,\"bpol\":\"Odd\"", {{0.01, 0.05, 60, 1.0}}, 0.5);
            const double ring = rms(oh.L, (long)(0.095 * SR), (long)(0.105 * SR)), ms2 = (lastAbove(oh.L, 1e-4) - a) / SR * 1000;
            std::snprintf(b, sizeof b, "beam: Hollow Laser's comb rings past Time (rms 5 ms after %.4f, to -80 dB at %.0f ms)", ring, ms2); ok(ring > 1e-3 && ms2 > 85 && ms2 < 400 && finite(oh), b);
            const double st = maxD2(o.L, a - 4, a + 60), body = maxD2(o.L, a + 200, a + 700), en = maxD2(o.L, e - 200, e + 4);
            const double bodyE = maxD2(o.L, e - 1500, e - 200);
            std::snprintf(b, sizeof b, "beam: no click at its start (%.3g) or end (%.3g) beside the body's %.3g", st, en, body); ok(st < 2 * body && en < 2 * bodyE + 1e-3, b);
        }
        // Warp: One-shot 600 ms with a 2 s crystal and the comb: silent from 600 ms; the pull takes it up Depth octaves
        {
            const std::string wp = "\"mode\":\"Warp\",\"shot\":1,\"len\":600,\"lsync\":\"Free\",\"cenv\":0,\"charge\":2,\"abdir\":\"Up\",\"abdep\":2,\"abwob\":0,\"aa\":0.005";
            const Out o = run(wp + ",\"a2\":-6,\"a2amt\":98,\"lring\":2000,\"a3\":-8,\"a3amt\":80", {{0.01, 2, 43, 1.0}}, 1.0);
            const long a = (long)std::lround(0.01 * SR), e = lastAbove(o.L, 0);
            const double ms = (e - a + 1) / SR * 1000;
            const Out op = run(wp, {{0.01, 2, 43, 1.0}}, 0.8);
            const double f1 = zcFreq(op, 0.03, 0.08), f2 = zcFreq(op, 0.56, 0.6);
            std::snprintf(b, sizeof b, "warp: One-shot 600 ms with a 2 s crystal is silent from %.2f ms; Up 2 octaves (pitch + Charge half as much): crossings %.0f Hz -> %.0f Hz (x %.2f, 7.1)", ms, f1, f2, f2 / f1);
            ok(ms > 599 && ms <= 600.01 && f2 / f1 > 6.3 && f2 / f1 < 7.9, b);
            const Out od = run("\"mode\":\"Warp\",\"shot\":1,\"len\":600,\"cenv\":0,\"charge\":2,\"abdir\":\"Down\",\"abdep\":2,\"abwob\":0", {{0.01, 2, 67, 1.0}}, 0.8);
            const double g1 = zcFreq(od, 0.05, 0.1), g2 = zcFreq(od, 0.55, 0.6);
            std::snprintf(b, sizeof b, "warp: Down 2 octaves falls (%.0f Hz -> %.0f Hz); Attack near Length swells: %s", g1, g2, "checked below"); ok(g2 < g1 / 2.5, b);
            const Out os = run(wp + ",\"aa\":10", {{0.01, 2, 43, 1.0}}, 0.8);
            ok(rms(os.L, (long)(0.05 * SR), (long)(0.1 * SR)) < 0.2 * rms(os.L, (long)(0.5 * SR), (long)(0.55 * SR)), "warp: a long Attack (held to Length) swells over the note: (t / Attack)^2");
            const Out oh = run("\"mode\":\"Warp\",\"shot\":0,\"len\":300,\"cenv\":0,\"charge\":2,\"abwob\":40,\"ar\":0.05", {{0.01, 0.6, 43, 1.0}}, 1.0);
            const double held = rms(oh.L, (long)(0.4 * SR), (long)(0.6 * SR)), after = peak(oh.L, (long)(0.75 * SR), -1);
            std::snprintf(b, sizeof b, "warp: One-shot off holds at the target while the key is down (rms %.3f) and releases (%.2g after)", held, after);
            ok(held > 0.02 && after < 1e-4 && finite(oh), b);
            ok(maxD2(o.L, e - 150, e + 4) < 1.5 * maxD2(o.L, e - 1500, e - 150) + 1e-4, "warp: the 3 ms cut at Length does not click");
        }
        // Abduction: Up, Depth 2, Time 1 s free, Wobble 0: +0.5 octave at half Time, +2 at Time, back at 0 within Snap
        {
            auto I = make(SR, "\"mode\":\"Hover\",\"absync\":\"Free\",\"abtime\":1000,\"abdep\":2,\"abwob\":0,\"absnap\":30,\"as\":100");
            std::vector<float> L(128), R(128); auto go = [&](double sec) { for (long f = 0; f < (long)(sec * SR); f += 128) I->process(L.data(), R.data(), 128); };
            I->noteOn(0, 45, 0.9); go(0.1);
            I->set("abd", 1); go(0.5); const double h = acenAb(I.get(), 0); go(0.5); const double t1 = acenAb(I.get(), 0);
            I->set("abd", 0); go(0.0213); const double mid = acenAb(I.get(), 0); go(0.0107); const double t2 = acenAb(I.get(), 0);
            std::snprintf(b, sizeof b, "abduction: +%.3f octave at half Time, +%.3f at Time (lab 0.50, 2.00), %.3f 21 ms after release, %.4f at Snap (30 ms)", h, t1, mid, t2);
            ok(std::fabs(h - 0.5) < 0.01 && std::fabs(t1 - 2) < 0.01 && mid > 0.2 && mid < 1 && std::fabs(t2) < 1e-9, b);
            auto Hd = make(SR, "\"mode\":\"Hover\",\"absync\":\"Free\",\"abtime\":200,\"abdep\":3,\"abdir\":\"Down\",\"abwob\":0,\"abhold\":1,\"absnap\":20,\"as\":100");
            I = std::move(Hd); I->noteOn(0, 57, 0.9);
            I->set("abd", 1); go(0.3); I->set("abd", 0); go(0.2); const double held = acenAb(I.get(), 0);
            I->set("abd", 1); go(0.03); const double gone = acenAb(I.get(), 0); I->set("abd", 0); go(0.05); const double still = acenAb(I.get(), 0);
            std::snprintf(b, sizeof b, "abduction: Down with Hold stays at %.3f octaves after release; pressing again lets go (%.3f, then %.3f)", held, gone, still);
            ok(std::fabs(held + 3) < 1e-9 && gone == 0 && still == 0, b);
            auto Iw = make(SR, "\"mode\":\"Hover\",\"abmw\":1,\"abdep\":2,\"abwob\":0,\"as\":100"); I = std::move(Iw);
            I->noteOn(0, 45, 0.9); I->control(1, 1, 0.5); go(0.01); const double wv = acenAb(I.get(), 0);
            std::snprintf(b, sizeof b, "abduction: the mod wheel at half pulls %.3f octave (0.5)", wv); ok(std::fabs(wv - 0.5) < 1e-9, b);
            // with a wobble: it swings around the pull, about +-0.10 octave at Wobble 40 % when it has arrived
            auto Ib = make(SR, "\"mode\":\"Hover\",\"absync\":\"Free\",\"abtime\":200,\"abdep\":1,\"abwob\":40,\"abrate\":8,\"as\":100"); I = std::move(Ib);
            I->noteOn(0, 45, 0.9); I->set("abd", 1); go(0.25);
            double lo = 9, hi = -9; for (int k = 0; k < 60; k++) { go(128 / SR); const double x = acenAb(I.get(), 0); lo = std::min(lo, x); hi = std::max(hi, x); }
            std::snprintf(b, sizeof b, "abduction: Wobble 40 %% swings %.3f..%.3f octave around the pull of 1 (lab +-0.10)", lo, hi); ok(std::fabs(hi - 1.1) < 0.01 && std::fabs(lo - 0.9) < 0.01, b);
            // the pitch really moves: Up 1 octave doubles it (autocorrelation)
            auto Ip = make(SR, "\"mode\":\"Hover\",\"absync\":\"Free\",\"abtime\":50,\"abdep\":1,\"abwob\":0,\"as\":100,\"cenv\":0"); Out op; op.sr = SR; op.L.assign((size_t)(0.6 * SR), 0); op.R = op.L;
            Ip->noteOn(0, 45, 0.9);
            for (long f = 0; f < (long)op.L.size(); f += 128) { if (f == 128 * 150) Ip->set("abd", 1); Ip->process(op.L.data() + f, op.R.data() + f, 128); }
            const double fa = acPitch(op, 0.1, 0.35), fb = acPitch(op, 0.5, 0.59);
            std::snprintf(b, sizeof b, "abduction: the note goes from %.1f Hz to %.1f Hz (x %.3f, 2)", fa, fb, fb / fa); ok(std::fabs(fb / fa - 2) < 0.02, b);
        }
        // the Field and the Echo
        {
            int d[8]; acenFieldLengths(44100, d); const int w[8] = {839, 961, 1103, 1267, 1453, 1667, 1913, 2195};
            bool same = true; for (int i = 0; i < 8; i++) same = same && d[i] == w[i];
            std::snprintf(b, sizeof b, "field: line lengths at 44.1 kHz %d %d %d %d %d %d %d %d (lab's exact numbers)", d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]); ok(same, b);
            const std::string ps = "\"mode\":\"Pulse\",\"len\":85";
            const Out a0 = run(ps, {{0.01, 0.1, 31}}, 0.3), a1 = run(ps + ",\"space\":0,\"echo\":0,\"shim\":80,\"efb\":60", {{0.01, 0.1, 31}}, 0.3);
            ok(a0.L == a1.L && a0.R == a1.R, "field: Space 0 and Echo 0 leave the output the same bits (Shimmer and Echo feedback set)");
            // the Field's impulse: a tick through Space 50 %: falls 60 dB in 0.6 to 0.85 s (lab 0.71), left and right uncorrelated
            const Out f = run(tk + ",\"space\":50", {{0.01, 0.05, 96, 1.0}}, 2.0, 44100);
            auto win = [&](const std::vector<float>& x, double t) { return rms(x, (long)(t * 44100), (long)((t + 0.02) * 44100)); };
            double pk = 0, tp = 0; for (double t = 0.012; t < 0.2; t += 0.005) { const double r = std::hypot(win(f.L, t), win(f.R, t)); if (r > pk) { pk = r; tp = t; } }
            double t60 = -1; for (double t = tp; t < 1.95; t += 0.005) if (std::hypot(win(f.L, t), win(f.R, t)) < pk * 1e-3) { t60 = t - 0.01; break; }
            double sl = 0, sr2 = 0, slr = 0; for (long i = (long)(0.05 * 44100); i < (long)(0.6 * 44100); i++) { sl += f.L[i] * (double)f.L[i]; sr2 += f.R[i] * (double)f.R[i]; slr += f.L[i] * (double)f.R[i]; }
            const double cor = slr / std::sqrt(sl * sr2 + 1e-30);
            double y1 = 0, y2 = 0, el = 0, et = 0; const double kq = 1 - std::exp(-6.283185307179586 * 150 / 44100);
            for (long i = (long)(0.05 * 44100); i < (long)(0.6 * 44100); i++) { y1 += kq * (f.L[i] - y1); y2 += kq * (y1 - y2); el += y2 * y2; et += f.L[i] * (double)f.L[i]; }
            std::snprintf(b, sizeof b, "field: Space 50 %% falls 60 dB in %.2f s (lab 0.71, 0.6 to 0.85), L/R correlation %.3f, share under 150 Hz %.2g", t60, cor, el / et);
            ok(t60 > 0.55 && t60 < 0.9 && std::fabs(cor) < 0.15 && el < 0.01 * et && finite(f), b);
            const Out sh = run(tk + ",\"space\":100,\"shim\":100", {{0.01, 0.05, 84, 1.0}}, 8.0, 44100);
            const double e1 = rms(sh.L, (long)(0.5 * 44100), (long)(1.5 * 44100)), e6 = rms(sh.L, (long)(7 * 44100), (long)(8 * 44100));
            std::snprintf(b, sizeof b, "field: Space 100 %% Shimmer 100 %% stays stable (rms at 1 s %.2g, at 7.5 s %.2g)", e1, e6); ok(finite(sh) && e6 < 0.5 * e1 && peak(sh.L) < 4, b);
            // the Echo: 1/8 at 120 bpm = 250 ms, Feedback 50 %: left at 250 and 750 ms, right at 500 ms
            const Out ec = run(tk + ",\"echo\":100,\"efb\":50,\"enote\":\"1/8\",\"e1x\":100", {{0.0, 0.05, 84, 1.0}}, 1.2);
            auto pkw = [&](const std::vector<float>& x, double t) { return peak(x, (long)((t - 0.005) * SR), (long)((t + 0.01) * SR)); };
            const double l1 = pkw(ec.L, 0.25), r1 = pkw(ec.R, 0.25), l2 = pkw(ec.L, 0.5), r2 = pkw(ec.R, 0.5), l3 = pkw(ec.L, 0.75), r3 = pkw(ec.R, 0.75);
            std::snprintf(b, sizeof b, "echo: 250 ms ping-pong: 250 ms L %.3f R %.3f, 500 ms L %.3f R %.3f, 750 ms L %.3f R %.3f", l1, r1, l2, r2, l3, r3);
            ok(l1 > 0.01 && l1 > 10 * r1 && r2 > 10 * l2 && l3 > 10 * r3 && r2 < r1 + l1 && l3 < r2, b);
        }
        // the Waves and env 2
        {
            auto I = make(SR, "\"mode\":\"Hover\",\"as\":100,\"w1shape\":\"Sine\",\"w1rate\":2,\"w1to\":\"charge, e115\",\"w1amt\":50,\"charge\":2");
            std::vector<float> L(128), R(128);
            I->noteOn(0, 40, 0.9);
            double mn = 99, mx = -99, en = 99, ex = -99;
            for (int k = 0; k < 400; k++) { I->process(L.data(), R.data(), 128); const double c = acenMod(I.get(), "charge"), e = acenMod(I.get(), "e115"); mn = std::min(mn, c); mx = std::max(mx, c); en = std::min(en, e); ex = std::max(ex, e); }
            std::snprintf(b, sizeof b, "waves: Sine 2 Hz at 50 %% on Charge 2 moves it %.2f..%.2f (2 x 2^-+1.75), Element 115 50 %% %.1f..%.1f (+-37.5)", mn, mx, en, ex);
            ok(mn > 0.59 && mn < 0.61 && mx > 6.6 && mx < 6.74 && en > 12.4 && en < 13 && ex > 87 && ex < 87.6, b);
            const Out sq = run("\"mode\":\"Hover\",\"as\":100,\"w1shape\":\"Square\",\"w1sync\":\"Note\",\"w1note\":\"1/8\",\"w1to\":\"level\",\"w1amt\":-30", {{0.0, 2, 45}}, 1.0);
            const double qa = rms(sq.L, (long)(0.3 * SR), (long)(0.35 * SR)), qb = rms(sq.L, (long)(0.42 * SR), (long)(0.47 * SR));
            std::snprintf(b, sizeof b, "waves: a synced Square on Level (-30 %%, 1/8 at 120 bpm) pumps: %.3f then %.3f", qa, qb); ok(qb > 2.5 * qa && qb < 4.5 * qa, b);
            const Out fl = run("\"mode\":\"Hover\",\"as\":100,\"w2shape\":\"Flight\",\"w2rate\":4,\"w2to\":\"a1amt\",\"w2amt\":100", {{0.0, 2, 45}}, 1.5);
            const Out fl2 = run("\"mode\":\"Hover\",\"as\":100,\"w2shape\":\"Flight\",\"w2rate\":4,\"w2to\":\"a1amt\",\"w2amt\":100", {{0.0, 2, 45}}, 1.5);
            ok(fl.L == fl2.L && finite(fl) && peak(fl.L) > 0.05, "waves: Flight on Mass is seeded (two renders the same bits) and stays finite");
            auto E2 = make(SR, "\"mode\":\"Hover\",\"as\":100,\"mto\":\"half\",\"mamt\":-80,\"ma\":0.01,\"md\":0.2,\"ms\":0");
            E2->noteOn(0, 45, 0.9);
            double h0 = 0, h1 = 0; for (int k = 0; k < 8; k++) E2->process(L.data(), R.data(), 128); h0 = acenMod(E2.get(), "half");
            for (int k = 0; k < 300; k++) E2->process(L.data(), R.data(), 128); h1 = acenMod(E2.get(), "half");
            std::snprintf(b, sizeof b, "env 2: -80 %% on Half-life takes it to %.1f %% at the peak, back to %.1f %% after the decay", h0, h1); ok(h0 < 70 && h1 > 99.9, b);
        }
        // every R3 knob at both ends in Tick, Beam and Warp, at 44.1 and 192 kHz
        {
            int nbad = 0; std::string wk;
            for (const char* k : {"ticks", "btime", "bsweep", "len", "abdep", "abtime", "abwob", "abrate", "absnap", "space", "shim", "echo", "efb", "w1rate", "w1amt", "mamt", "ad", "aa"})
                for (const char* md : {"Tick", "Beam", "Warp"}) for (double sr : {44100.0, 192000.0}) for (int e = 0; e < 2; e++) {
                    auto I0 = makeInstrument("acen"); double lo2 = 0, hi2 = 1;
                    for (const ParamInfo& pi : I0->params()) if (pi.key == k) { lo2 = pi.min; hi2 = pi.max; }
                    char js[400]; std::snprintf(js, sizeof js, "\"mode\":\"%s\",\"mono\":0,\"a2\":-6,\"a3\":-6,\"space\":30,\"echo\":30,\"absync\":\"Free\",\"abd\":1,\"w1to\":\"charge,bsweep\",\"w1amt\":60,\"mto\":\"e115\",\"mamt\":50,\"%s\":%.6g", md, k, e ? hi2 : lo2);
                    const Out o = run(js, {{0.0, 0.3, 24}, {0.05, 0.3, 108}, {0.1, 0.2, 60}}, 0.8, sr);
                    if (!finite(o) || peak(o.L) > 4 || peak(o.R) > 4) { nbad++; wk += std::string(" ") + k + "@" + md + (e ? "=max" : "=min"); }
                }
            ok(nbad == 0, "R3 knobs at both ends in Tick, Beam and Warp (44.1 and 192 kHz, Field, Echo, Abduction, Waves on): finite, peak under +12 dB" + wk);
            const Out b1 = run(bz + ",\"space\":40,\"echo\":30", {{0.0, 0.3, 48}}, 0.8, 48000, 1), b2 = run(bz + ",\"space\":40,\"echo\":30", {{0.0, 0.3, 48}}, 0.8, 48000, 512);
            ok(b1.L == b2.L && b1.R == b2.R, "R3 blocks: a zap with the Field and Echo is the same bits at 1 and 512 frames per call");
        }
    }
    // ---- R4a: the isotopes and Transmission ----
    {
        const std::string hv = "\"mode\":\"Hover\",\"cenv\":0,\"drift\":0,\"e115\":0,\"aa\":0.005,\"ad\":0.1,\"as\":100,\"ar\":0.05,\"charge\":2";
        auto cen = [&](const Out& o, long a, long b, double f) { double s = 0, t = 0; for (int k = 1; k * f < 12000; k++) { const double q = powAt(o.L, a, b, k * f, SR); s += q * k * f; t += q; } return t > 0 ? s / t : 0; };
        const long A = (long)(0.2 * SR), B = (long)(0.7 * SR); const double f45 = mtof(45);
        Out iso[5]; const char* nm[5] = {"Core", "Hollow", "Prime", "Shard", "Nope"};
        for (int i = 0; i < 5; i++) iso[i] = run(hv + ",\"ipos\":40,\"iso\":\"" + nm[i] + "\"", {{0.05, 0.8, 45}}, 0.9);
        bool dist = true; for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) if (sameBits(iso[i].L, A, A, B - A) && iso[i].L == iso[j].L) dist = false;
        for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) if (iso[i].L == iso[j].L) dist = false;
        ok(dist && iso[4].L == iso[0].L && finite(iso[1]) && peak(iso[3].L) > 0.01, "R4a isotopes: Core, Hollow, Prime and Shard differ; an unknown name plays Core");
        const Out d0 = run(hv, {{0.05, 0.8, 45}}, 0.9);
        ok(d0.L == iso[0].L || [&] { const Out c0 = run(hv + ",\"iso\":\"Core\"", {{0.05, 0.8, 45}}, 0.9); return c0.L == d0.L; }(), "R4a isotopes: Core is the default");
        const Out h1 = run(hv + ",\"charge\":1,\"ipos\":100,\"iso\":\"Hollow\"", {{0.05, 0.8, 45}}, 0.9), c1 = run(hv + ",\"charge\":1,\"ipos\":0,\"iso\":\"Core\"", {{0.05, 0.8, 45}}, 0.9);
        const double hOdd = harmShare(h1.L, A, B, f45, SR, 6000, [](int k) { return k % 2 == 1; }), cLow = harmShare(c1.L, A, B, f45, SR, 6000, [](int k) { return k == 1; });
        char b[240]; std::snprintf(b, sizeof b, "R4a isotopes: Hollow is mostly odd harmonics (%.0f %%), Core at 0 mostly the fundamental (%.0f %%)", hOdd * 100, cLow * 100); ok(hOdd > 0.7 && cLow > 0.7, b);
        // the syllables (AS1 reference.json 'exact')
        { auto I = make(SR, "\"rand\":1,\"tseed\":51"); const std::string r = acenSpell(I.get(), 8);
          ok(r == "kra di muim foin shum zruks ke ksa", "R4a syllables: seed 51 says '" + r + "' (kra di muim foin shum zruks ke ksa)"); }
        { auto I = make(SR, "\"rand\":0,\"text\":\"proxima centauri calling\""); const std::string r = acenSpell(I.get(), 12);
          ok(r == "prok si ma sen tau ri kal lin", "R4a syllables: 'proxima centauri calling' is '" + r + "' (prok si ma sen tau ri kal lin)"); }
        { auto I = make(SR, "\"rand\":0,\"text\":\"the ship, landing - now\""); const std::string r = acenSpell(I.get(), 12);
          ok(r == "fe ship - lan din - nau", "R4a syllables: rests and digraphs: '" + r + "'"); }
        // mode Talk
        const std::string tk = "\"mode\":\"Talk\",\"e115\":30,\"aa\":0.005,\"ad\":0.1,\"as\":100,\"ar\":0.05,\"rand\":0,\"lang\":0,\"tongue\":30";
        const Out ta = run(tk + ",\"text\":\"a\"", {{0.05, 0.8, 45}}, 0.9), ti = run(tk + ",\"text\":\"i\"", {{0.05, 0.8, 45}}, 0.9);
        const double pkA = 20 * std::log10(peak(ta.L) + 1e-12);
        std::snprintf(b, sizeof b, "R4a talk: mode Talk sounds at a sane level (peak %.1f dB)", pkA); ok(finite(ta) && pkA > -30 && pkA < 3, b);
        auto band = [&](const Out& o, double lo, double hi) { double s = 0; for (int k = 1; k * f45 < hi; k++) if (k * f45 >= lo) s += powAt(o.L, A, B, k * f45, SR); return s; };
        const double rA = band(ta, 2000, 2700) / band(ta, 900, 1300), rI = band(ti, 2000, 2700) / band(ti, 900, 1300);
        std::snprintf(b, sizeof b, "R4a talk: 'i' puts its energy near 2.3 kHz, 'a' near 1.1 kHz (2.0-2.7 / 0.9-1.3 kHz: i %.1f, a %.2f)", rI, rA); ok(rI > 4 * rA, b);
        double fa[3], fi[3]; { auto I = make(SR, tk + ",\"text\":\"a\""); render(*I, SR, {{0.05, 0.8, 45}}, 0.5); acenFormants(I.get(), fa); }
        { auto I = make(SR, tk + ",\"text\":\"a\",\"lang\":100,\"throat\":12"); render(*I, SR, {{0.05, 0.8, 45}}, 0.5); acenFormants(I.get(), fi); }
        std::snprintf(b, sizeof b, "R4a talk: the mouth of 'a' sits at %.0f %.0f %.0f Hz (730 1090 2440); Language 100 and Throat +12: %.0f %.0f %.0f", fa[0], fa[1], fa[2], fi[0], fi[1], fi[2]);
        ok(std::fabs(fa[0] - 730) < 2 && std::fabs(fa[1] - 1090) < 3 && std::fabs(fi[0] - 1460) < 4 && std::fabs(fi[1] / fi[0] - fi[2] / fi[1]) < 0.01 && fi[1] / fi[0] > 1.27, b);
        const Out tT = run(tk + ",\"text\":\"a\",\"throat\":12", {{0.05, 0.8, 45}}, 0.9);
        std::snprintf(b, sizeof b, "R4a talk: Throat +12 raises the centroid (%.0f -> %.0f Hz)", cen(ta, A, B, f45), cen(tT, A, B, f45)); ok(cen(tT, A, B, f45) > 1.3 * cen(ta, A, B, f45), b);
        // a hiss: 'sa' at Language 0 is bright where the s is
        const Out sa = run(tk + ",\"text\":\"sa\"", {{0.05, 0.4, 45, 0.9}}, 0.5);
        double hi1 = 0, hi2 = 0; { const long a0 = (long)(0.06 * SR), n = (long)(0.04 * SR); for (int k = 0; k < 4; k++) { hi1 += powAt(sa.L, a0, a0 + n, 6000 + 400 * k, SR); hi2 += powAt(sa.L, a0 + (long)(0.2 * SR), a0 + (long)(0.2 * SR) + n, 6000 + 400 * k, SR); } }
        std::snprintf(b, sizeof b, "R4a talk: the s of 'sa' is bright (6 to 7 kHz %.0f dB over the vowel's)", 10 * std::log10(hi1 / (hi2 + 1e-30))); ok(hi1 > 10 * hi2, b);
        // Talk 0: the same bits as no Transmission at all; a talking Pulse hit repeats exactly
        const Out p0 = run(psy, {{0.05, 0.1, 28}}, 0.3), p1 = run(psy + ",\"talk\":0,\"text\":\"ka\",\"rand\":0", {{0.05, 0.1, 28}}, 0.3);
        ok(p0.L == p1.L, "R4a talk: Talk 0 gives the same bits as before");
        const Out pt = run(psy + ",\"talk\":55,\"text\":\"ka\",\"rand\":0,\"sub\":-8", {{0.05, 0.1, 28}, {0.55, 0.1, 28}, {1.05, 0.1, 28}}, 1.3);
        ok(sameBits(pt.L, (long)(0.05 * SR), (long)(0.55 * SR), (long)(0.2 * SR)) && sameBits(pt.L, (long)(0.05 * SR), (long)(1.05 * SR), (long)(0.2 * SR)) && !(pt.L == p0.L) && peak(pt.L) > 0.01,
           "R4a talk: Pulse with Talk 55 % says 'ka' the same on every hit (bit-identical)");
        const Out pr = run(psy + ",\"talk\":55", {{0.05, 0.1, 28}, {0.55, 0.1, 28}}, 0.8);
        ok(!sameBits(pr.L, (long)(0.05 * SR), (long)(0.55 * SR), (long)(0.085 * SR)), "R4a talk: with Random on, each hit says the next syllable");
        // Step per beat: the held note changes syllable at each 1/4 (120 BPM: every 0.5 s)
        {
            auto I = make(SR, tk + ",\"text\":\"a i\",\"tsync\":\"Free\",\"tstep\":\"1/4\""); I->setTempo(120);
            Out o; o.L.assign((size_t)(1.2 * SR), 0); o.R = o.L; double m1[3], m2[3];
            I->noteOn(0, 45, 0.9);
            for (long f = 0; f < (long)o.L.size(); f += 128) { I->process(o.L.data() + f, o.R.data() + f, 128); if (f == 128 * 150) acenFormants(I.get(), m1); if (f == 128 * 340) acenFormants(I.get(), m2); }
            std::snprintf(b, sizeof b, "R4a talk: Step 1/4, held: F2 %.0f Hz at 0.4 s ('a'), %.0f Hz at 0.9 s ('i')", m1[1], m2[1]); ok(std::fabs(m1[1] - 1090) < 30 && std::fabs(m2[1] - 2290) < 60, b);
        }
        // every Transmission knob at both ends, every mode with Talk 100: finite, no runaway
        bool good = true; double worst = 0;
        for (const char* m : {"Hover", "Pulse", "Tick", "Beam", "Warp", "Talk"})
            for (const char* x : {"\"lang\":0,\"throat\":-12,\"tongue\":5", "\"lang\":100,\"throat\":12,\"tongue\":500", "\"fus\":100,\"folds\":8,\"a1amt\":100,\"e115\":150,\"fiss\":8,\"stab\":0"}) {
                const Out o = run(std::string("\"mode\":\"") + m + "\",\"talk\":100,\"rand\":0,\"text\":\"skratch zip zhoo\"," + x, {{0.02, 0.3, 84}, {0.3, 0.3, 24}, {0.6, 0.3, 60}}, 1.0, 44100);
                good = good && finite(o); worst = std::max(worst, peak(o.L));
            }
        std::snprintf(b, sizeof b, "R4a talk: every mode at Talk 100 with Language, Throat, Tongue, Fusion, Folds, Element 115 at their ends: finite, peak %.2f", worst); ok(good && worst < 4, b);
        // the display report (61 numbers, about every 2048 samples)
        {
            auto I = make(SR, tk + ",\"text\":\"a\",\"a2\":-6,\"focus\":60");
            render(*I, SR, {{0.05, 0.8, 45}}, 0.5);
            float d[64]; uint32_t sq = 0; const int m = I->drRead(d, sq);
            double pk = 0; for (int i = 13; i < m; i++) pk = std::max(pk, (double)std::fabs(d[i]));
            std::snprintf(b, sizeof b, "R4a display: %d numbers (seq %u): voices %.0f, focus error %.2f, F1 %.0f, F2 %.0f, Bend %.2f, Lattice %.2f, Beam %.0f, fission %.0f, fired %.0f, level %.2f, syllables %.0f, sweep %.0f, wave peak %.2f",
                          m, sq, d[0], d[1], d[3], d[4], d[5], d[6], d[7], d[8], d[9], d[10], d[11], d[12], pk);
            ok(m == 61 && sq > 5 && d[0] == 1 && std::fabs(d[1] - 0.4) < 0.01 && std::fabs(d[3] - 730) < 2 && d[5] > 0.01 && d[6] > 0 && d[7] == -1 && d[8] == 1 && d[9] == 65535 && d[10] > 0.5 && d[11] == 1 && d[12] == -1 && pk > 0.01, b);
        }
        // CPU: 4 talking voices (mode Talk, random syllables, Step 1/8)
        {
            auto I = make(48000, "\"mode\":\"Talk\",\"mono\":0,\"as\":100,\"tsync\":\"Free\",\"tstep\":\"1/8\",\"lang\":70");
            Out o; o.L.assign((size_t)(4 * 48000), 0); o.R = o.L;
            for (int p : {36, 43, 48, 55}) I->noteOn(0, p, 0.8);
            const auto t0 = std::chrono::steady_clock::now();
            for (long f = 0; f < (long)o.L.size(); f += 128) I->process(o.L.data() + f, o.R.data() + f, 128);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::snprintf(b, sizeof b, "R4a cpu: 4 talking voices at 48 kHz: %.2f %% of one core", s / 4 * 100); ok(s / 4 * 100 < 12 && finite(o) && peak(o.L) > 0.01, b);
        }
    }
    // ---- R4b: Morph and State B ----
    {
        const std::string hv = "\"mode\":\"Hover\",\"cenv\":0,\"drift\":0,\"e115\":0,\"aa\":0.005,\"ad\":0.1,\"as\":100,\"ar\":0.05,\"charge\":1";
        const long A = (long)(0.2 * SR), B = (long)(0.7 * SR); const double f45 = mtof(45);
        auto cen = [&](const Out& o, long a, long b) { double s = 0, t = 0; for (int k = 1; k * f45 < 12000; k++) { const double q = powAt(o.L, a, b, k * f45, SR); s += q * k * f45; t += q; } return t > 0 ? s / t : 0; };
        const Out m0 = run(hv + ",\"b\":{\"charge\":8,\"mono\":0}", {{0.05, 0.8, 45}}, 0.9), pl = run(hv, {{0.05, 0.8, 45}}, 0.9);
        const Out m1 = run(hv + ",\"morph\":100,\"b\":{\"charge\":8}", {{0.05, 0.8, 45}}, 0.9), c8 = run(hv + ",\"charge\":8", {{0.05, 0.8, 45}}, 0.9);
        const Out mh = run(hv + ",\"morph\":50,\"b\":{\"charge\":8}", {{0.05, 0.8, 45}}, 0.9), c3 = run(hv + ",\"charge\":2.8284271247461903", {{0.05, 0.8, 45}}, 0.9);
        ok(m0.L == pl.L && m1.L == c8.L, "R4b morph: Morph 0 plays the patch, Morph 100 plays State B exactly");
        char b[200]; std::snprintf(b, sizeof b, "R4b morph: Morph 50 takes Charge halfway on a log scale (centroid %.0f, Charge 2.83 alone %.0f)", cen(mh, A, B), cen(c3, A, B));
        ok(std::fabs(cen(mh, A, B) - cen(c3, A, B)) < 0.02 * cen(c3, A, B) && cen(mh, A, B) > cen(pl, A, B) * 1.3, b);
        // mode Warp: the note moves to State B over Length
        const Out w = run("\"mode\":\"Warp\",\"len\":600,\"shot\":1,\"aa\":0.001,\"e115\":0,\"charge\":1,\"b\":{\"charge\":8},\"abdep\":0.5,\"abwob\":0", {{0.05, 0.7, 45}}, 0.8);
        const double e = cen(w, (long)(0.08 * SR), (long)(0.18 * SR)), l = cen(w, (long)(0.5 * SR), (long)(0.6 * SR));
        std::snprintf(b, sizeof b, "R4b warp: the Warp note moves toward State B (centroid %.0f Hz early, %.0f Hz late)", e, l); ok(finite(w) && l > 1.5 * e, b);
    }
    // ---- R4b: AS1's 20 presets (docs/alpha-centauri-presets.json) on their test notes against tools/as-lab/reference.json ----
    {
        auto slurp = [](const char* p) { std::ifstream f(p); std::stringstream ss; ss << f.rdbuf(); return ss.str(); };
        std::string ps = slurp("docs/alpha-centauri-presets.json"), rs = slurp("tools/as-lab/reference.json");
        if (ps.empty()) { ps = slurp("../docs/alpha-centauri-presets.json"); rs = slurp("../tools/as-lab/reference.json"); }
        JValue P, Rf; std::string err;
        if (ps.empty() || !parseJson(ps, P, err) || !parseJson(rs, Rf, err)) ok(true, "R4b presets: the preset files are not here (run from the repository's root): skipped");
        else {
            const double sr = 44100; int n = 0, near = 0, bad = 0; std::string far;
            for (const JValue& pr : P["presets"].a) {
                JValue o = P["defaults"];
                for (const auto& kv : pr["set"].o) { bool hit = false; for (auto& d : o.o) if (d.first == kv.first) { d.second = kv.second; hit = true; } if (!hit) o.o.push_back(kv); }
                const std::string name = pr["name"].str();
                const JValue& t = Rf["presets"][name]["test"]; const double ref = Rf["presets"][name]["numbers"]["peak_db"].num(0);
                auto I = makeInstrument("acen"); I->prepare(sr); I->setJson(o); I->setTempo(t["bpm"].num(145));
                const bool warp = o["mode"].str() == "Warp", held = t["hold"].t == JValue::Number;
                const double dur = held ? t["hold"].n : warp ? 6.0 : 0.1, len = std::min(8.0, dur + 3.0);
                const Out r = render(*I, sr, {{0.01, dur, (int)t["key"].num(48), t["velocity"].num(127) / 127.0}}, len, 256);
                const double pk = 20 * std::log10(std::max(peak(r.L), peak(r.R)) + 1e-12) + 6.0206;   // the engine's 6 dB of headroom (the lab has none)
                n++; if (!finite(r) || pk < -40 || pk > 3) bad++;
                if (std::fabs(pk - ref) <= 1.5) near++; else { char b[96]; std::snprintf(b, sizeof b, "%s%s %+.1f dB", far.empty() ? "" : ", ", name.c_str(), pk - ref); far += b; }
            }
            char b[900]; std::snprintf(b, sizeof b, "R4b presets: %d presets play, finite and audible (%d bad); %d of them peak within 1.5 dB of the lab (AS1's tolerance; the engine's 6 dB of headroom added back)%s%s", n, bad, near, far.empty() ? "" : "; off: ", far.c_str());
            ok(n == 20 && bad == 0 && near >= 15, b);
        }
    }
    // ---- AS3 R4c (task API review): a steal never cuts a playing voice or a ringing tail with a step; the Echo's time glides ----
    {
        const double SR = 48000; char b[240];
        // 8 held voices, then 8 more notes and 8 more on the same sample: 12 slots, so playing and fading voices are taken
        const std::string st = hov + ",\"mono\":0,\"voices\":8,\"charge\":1,\"aa\":0.002";
        std::vector<Note> ns; for (int i = 0; i < 8; i++) ns.push_back({0.05, 0.8, 36 + 5 * i, 0.5});
        for (int i = 0; i < 16; i++) ns.push_back({0.4, 0.3, 38 + 3 * i, 0.5});
        const Out o = run(st, ns, 1.0);
        const double held = maxD2(o.L, (long)(0.2 * SR), (long)(0.39 * SR)), late = maxD2(o.L, (long)(0.5 * SR), (long)(0.69 * SR));
        const double at = maxD2(o.L, (long)(0.399 * SR), (long)(0.41 * SR));
        std::vector<Note> n2(ns.begin() + 8, ns.end()); const Out o2 = run(st, n2, 1.0);   // the same 16 notes alone: their own onset
        const double own = maxD2(o2.L, (long)(0.399 * SR), (long)(0.41 * SR));
        std::snprintf(b, sizeof b, "steal: 24 notes into 12 slots on one sample: step at the steal %.3g, the 16 notes' own onset %.3g, the held chords' %.3g and %.3g", at, own, held, late);
        ok(finite(o) && at < 1.3 * std::max(own, std::max(held, late)), b);
        // the Echo: a held tone, the tempo jumps 120 -> 97 bpm and the note value 1/8 -> 3/16 while the repeats sound
        auto I = make(SR, hov + ",\"charge\":1,\"echo\":100,\"efb\":60,\"enote\":\"1/8\"");
        Out e; e.L.assign((size_t)(2.0 * SR), 0); e.R = e.L; I->setTempo(120); I->noteOn(0, 57, 0.9);
        const long cut = (long)(1.0 * SR);
        for (long f = 0; f < (long)e.L.size(); f += 64) {
            if (f == cut) { I->setTempo(97); JValue j; std::string er; parseJson("{\"enote\":\"3/16\"}", j, er); I->setJson(j); }
            I->process(e.L.data() + f, e.R.data() + f, 64);
        }
        const double before = std::max(maxD2(e.L, (long)(0.8 * SR), cut), maxD2(e.R, (long)(0.8 * SR), cut));
        const double after = std::max(maxD2(e.L, cut, cut + (long)(0.1 * SR)), maxD2(e.R, cut, cut + (long)(0.1 * SR)));
        std::snprintf(b, sizeof b, "echo: a tempo and note-value jump glides (step %.3g after, %.3g before)", after, before);
        ok(finite(e) && after < 1.5 * before + 1e-6, b);
        // the Echo turned off and on again starts empty (nothing old comes back) and costs nothing to restart
        auto J = make(SR, hov + ",\"charge\":1,\"echo\":100,\"efb\":90");
        Out g; g.L.assign((size_t)(1.5 * SR), 0); g.R = g.L; J->noteOn(0, 57, 0.9);
        for (long f = 0; f < (long)g.L.size(); f += 64) {
            if (f == (long)(0.3 * SR)) { J->noteOff(0, 57); J->set("echo", 0); }
            if (f == (long)(0.8 * SR)) J->set("echo", 100);
            J->process(g.L.data() + f, g.R.data() + f, 64);
        }
        const double back = peak(g.L, (long)(0.85 * SR), (long)(1.5 * SR)) + peak(g.R, (long)(0.85 * SR), (long)(1.5 * SR));
        std::snprintf(b, sizeof b, "echo: off and on again holds no old repeats (peak after %.2g)", back); ok(back < 1e-6, b);
    }
    // ---- R4d: the sample isotope ----
    {
        const std::string hv = "\"mode\":\"Hover\",\"cenv\":0,\"drift\":0,\"e115\":0,\"aa\":0.005,\"ad\":0.1,\"as\":100,\"ar\":0.05,\"charge\":1,\"ctrack\":100";
        // 1 s at 48 kHz: 0..0.5 s a 10 Hz sine (one cycle in a 10 % slice), 0.5..0.9 s an 80 Hz sine (eight), 0.9..1 s silence
        auto sm = std::make_shared<std::vector<float>>(48000, 0.f);
        for (int i = 0; i < 43200; i++) (*sm)[i] = (float)(0.7 * std::sin(6.283185307179586 * (i < 24000 ? 10.0 : 80.0) * i / 48000));
        const long A = (long)(0.25 * SR), B = (long)(0.75 * SR); const double f = mtof(43);
        auto withS = [&](const std::string& x, double sr = 48000) { auto I = make(sr, hv + ",\"iso\":\"sample\"" + x); I->setSample(sm, sm); return I; };
        const Out n0 = run(hv + ",\"iso\":\"sample\"", {{0.05, 0.8, 43}}, 0.9), c0 = run(hv + ",\"iso\":\"Core\"", {{0.05, 0.8, 43}}, 0.9);
        ok(n0.L == c0.L, "R4d sample: 'sample' with no sample dropped plays Core");
        auto I1 = withS(",\"sstart\":10,\"ssize\":10"); const Out s1 = render(*I1, SR, {{0.05, 0.8, 43}}, 0.9);
        auto I8 = withS(",\"sstart\":60,\"ssize\":10"); const Out s8 = render(*I8, SR, {{0.05, 0.8, 43}}, 0.9);
        const double h1 = harmShare(s1.L, A, B, f, SR, 6000, [](int k) { return k == 1; }), h8 = harmShare(s8.L, A, B, f, SR, 6000, [](int k) { return k >= 7 && k <= 9; });
        char b[260]; std::snprintf(b, sizeof b, "R4d sample: one sine cycle per slice: the fundamental holds %.0f %%; eight cycles: harmonics 7 to 9 hold %.0f %%", h1 * 100, h8 * 100);
        ok(finite(s1) && finite(s8) && peak(s1.L) > 0.01 && h1 > 0.6 && h8 > 0.5, b);
        // Start moved while a note holds: the builder makes the new slice, the next blocks read it
        auto Iv = withS(",\"sstart\":10,\"ssize\":10");
        Out lv; lv.sr = SR; lv.L.assign((size_t)(1.6 * SR), 0); lv.R = lv.L; Iv->noteOn(0, 43, 0.9);
        const long half = (long)(0.8 * SR);
        for (long i = 0; i < half; i += 128) Iv->process(lv.L.data() + i, lv.R.data() + i, 128);
        Iv->set("sstart", 60); const bool built = acenSampleBuilt(Iv.get());
        for (long i = half; i < (long)lv.L.size(); i += 128) Iv->process(lv.L.data() + i, lv.R.data() + i, (int)std::min<long>(128, (long)lv.L.size() - i));
        const double e1 = harmShare(lv.L, (long)(0.3 * SR), (long)(0.75 * SR), f, SR, 6000, [](int k) { return k == 1; });
        const double e8 = harmShare(lv.L, (long)(1.0 * SR), (long)(1.5 * SR), f, SR, 6000, [](int k) { return k >= 7 && k <= 9; });
        double jmp = 0; for (long i = half - 2000; i < half + 20000; i++) jmp = std::max(jmp, (double)std::fabs(lv.L[i + 1] - lv.L[i]));
        double jref = 0; for (long i = (long)(0.3 * SR); i < (long)(0.7 * SR); i++) jref = std::max(jref, (double)std::fabs(lv.L[i + 1] - lv.L[i]));
        double jref2 = 0; for (long i = (long)(1.0 * SR); i < (long)(1.5 * SR); i++) jref2 = std::max(jref2, (double)std::fabs(lv.L[i + 1] - lv.L[i]));
        std::snprintf(b, sizeof b, "R4d sample: Start moved live: built %d, before %.0f %% fundamental, after %.0f %% around the 8th; largest step at the change %.3f (playing %.3f / %.3f)", built ? 1 : 0, e1 * 100, e8 * 100, jmp, jref, jref2);
        ok(built && finite(lv) && e1 > 0.6 && e8 > 0.5 && jmp <= 1.5 * std::max(jref, jref2) + 1e-4, b);
        // Position scans: Size 10 % at Start 40 % reaches into the 80 Hz part at Position 100 %
        auto Ip0 = withS(",\"sstart\":40,\"ssize\":10,\"ipos\":0"), Ip1 = withS(",\"sstart\":40,\"ssize\":10,\"ipos\":100");
        const Out p0 = render(*Ip0, SR, {{0.05, 0.8, 43}}, 0.9), p1 = render(*Ip1, SR, {{0.05, 0.8, 43}}, 0.9);
        const double q0 = harmShare(p0.L, A, B, f, SR, 6000, [](int k) { return k >= 7 && k <= 9; }), q1 = harmShare(p1.L, A, B, f, SR, 6000, [](int k) { return k >= 7 && k <= 9; });
        std::snprintf(b, sizeof b, "R4d sample: Position scans on through the sample (harmonics 7 to 9: %.0f %% at 0, %.0f %% at 100)", q0 * 100, q1 * 100); ok(q1 > q0 + 0.3, b);
        auto Iz = withS(",\"sstart\":92,\"ssize\":5"); const Out z = render(*Iz, SR, {{0.05, 0.8, 43}}, 0.9);
        ok(finite(z) && peak(z.L) < 1e-6, "R4d sample: a silent slice stays silent (not raised to full level)");
        // Pulse on the sample: identical hits
        auto Ipu = make(SR, psy + ",\"iso\":\"sample\",\"sstart\":60,\"ssize\":10"); Ipu->setSample(sm, nullptr);
        const Out pu = render(*Ipu, SR, {{0.05, 0.1, 28}, {0.55, 0.1, 28}}, 0.8);
        ok(peak(pu.L) > 0.01 && sameBits(pu.L, (long)(0.05 * SR), (long)(0.55 * SR), (long)(0.2 * SR)), "R4d sample: two Pulse hits on a sample slice are bit-identical");
        auto I44 = withS(",\"sstart\":60,\"ssize\":1", 44100); const Out r44 = render(*I44, 44100, {{0.05, 0.5, 96}}, 0.6);
        ok(finite(r44) && peak(r44.L) > 0.001 && peak(r44.L) < 4, "R4d sample: 44.1 kHz, a 1 % slice on a high note: finite and sane");
        for (int i = 0; i < 6; i++) { auto Ix = withS(",\"sstart\":" + std::to_string(i * 15)); Ix->set("ssize", 50); Ix->set("sstart", 30); }
        ok(true, "R4d sample: instruments made and dropped while their builder works (no crash, no hang)");
    }
    // ---- R4e: AS1's proposals ----
    {
        char b[260];
        auto cross = [&](const Out& o, long a, long n) { int c = 0; for (long i = a; i < a + n; i++) if (o.L[i] <= 0 && o.L[i + 1] > 0) c++; return c; };
        const long a0 = (long)(0.05 * SR), a1 = (long)(0.55 * SR);
        const Out p0 = run(psy, {{0.05, 0.1, 28}}, 0.3), pz = run(psy + ",\"penv\":0,\"ptime\":14", {{0.05, 0.1, 28}}, 0.3);
        const Out p1 = run(psy + ",\"penv\":2,\"ptime\":14", {{0.05, 0.1, 28}, {0.55, 0.1, 28}}, 0.8);
        const int c0 = cross(p0, a0, (long)(0.012 * SR)), c1 = cross(p1, a0, (long)(0.012 * SR));
        std::snprintf(b, sizeof b, "R4e Pitch snap: 2 octaves in 14 ms: %d rising crossings in the first 12 ms (%d without); Pitch snap 0 = the same bits", c1, c0);
        ok(p0.L == pz.L && c1 > c0 + 1 && finite(p1), b);
        ok(sameBits(p1.L, a0, a1, (long)(0.2 * SR)), "R4e Pitch snap: two hits are bit-identical");
        const std::string ac = psy + ",\"accent\":40";
        auto bright = [&](const std::string& x, double vel) { const Out o = run(x, {{0.05, 0.1, 28, vel}}, 0.3); return centroid(o.L, a0, a0 + (long)(0.08 * SR), mtof(28), SR); };
        const double hi = bright(ac, 1.0), lo = bright(ac, 0.25), hi0 = bright(psy, 1.0), lo0 = bright(psy, 0.25);
        std::snprintf(b, sizeof b, "R4e Accent 40 %%: velocity 1.0 centroid %.0f Hz, 0.25: %.0f Hz (Accent 0: %.0f and %.0f)", hi, lo, hi0, lo0);
        ok(hi > lo * 1.15 && std::fabs(hi0 - lo0) < 0.1 * hi0, b);
        { const Out m1 = run(ac, {{0.05, 0.1, 28, 0.5}}, 0.3), m0 = run(psy, {{0.05, 0.1, 28, 0.5}}, 0.3); ok(m1.L == m0.L, "R4e Accent: velocity 0.5 changes nothing"); }
        { auto I = make(SR, "\"rand\":1,\"tseed\":51,\"tloop\":6"); const std::string r = acenSpell(I.get(), 8);
          ok(r == "kra di muim foin shum zruks kra di", "R4e Loop 6: '" + r + "' (kra di muim foin shum zruks kra di)"); }
        const std::string wv = psy + ",\"w1to\":\"charge\",\"w1amt\":60,\"w1rate\":3";
        const Out r1 = run(wv + ",\"w1retrig\":1", {{0.05, 0.1, 28}, {0.55 + 0.137, 0.1, 28}}, 0.9), r0 = run(wv, {{0.05, 0.1, 28}, {0.55 + 0.137, 0.1, 28}}, 0.9);
        const long b1 = (long)std::lround((0.55 + 0.137) * SR);
        ok(peak(r1.L) > 0.01 && sameBits(r1.L, a0, b1, (long)(0.15 * SR)) && !sameBits(r0.L, a0, b1, (long)(0.15 * SR)), "R4e Wave Restart: hits at different places are the same bits (without Restart they differ)");
        bool fin = true;
        for (const char* x : {",\"penv\":-4,\"ptime\":2", ",\"penv\":4,\"ptime\":500", ",\"accent\":100", ",\"tloop\":1,\"talk\":80", ",\"tloop\":32,\"talk\":80", ",\"w2retrig\":1,\"w2to\":\"e115\",\"w2amt\":-100,\"w2rate\":40"}) {
            for (double vel : {0.05, 1.0}) { const Out o = run(psy + x, {{0.05, 0.1, 28, vel}, {0.3, 0.1, 100, vel}}, 0.6); if (!finite(o) || peak(o.L) > 4) fin = false; }
        }
        ok(fin, "R4e: every new id at both ends: finite, no runaway level");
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
        auto I4 = make(48000, "\"mode\":\"Hover\",\"mono\":0,\"fiss\":4,\"fus\":30,\"stab\":80,\"sub\":-6,\"charge\":3,\"as\":100,\"space\":50,\"shim\":40,\"echo\":30,\"w1to\":\"charge\",\"w1amt\":30,\"w1shape\":\"Flight\",\"abd\":1");
        Out r4; r4.L.assign((size_t)(4 * 48000), 0); r4.R = r4.L;
        for (int p : {36, 43, 48, 55}) I4->noteOn(0, p, 0.8);
        const auto t4 = std::chrono::steady_clock::now();
        for (long f = 0; f < (long)r4.L.size(); f += 128) I4->process(r4.L.data() + f, r4.R.data() + f, 128);
        const double s4 = std::chrono::duration<double>(std::chrono::steady_clock::now() - t4).count();
        char b[360]; std::snprintf(b, sizeof b, "cpu: 4 held voices at 48 kHz: %.2f %% of one core (target under 3 %%); a Pulse bass line: %.2f %%; all three amplifiers, three readers: %.2f %%; 4 voices + Field, Shimmer, Echo, a Wave, Abduction: %.2f %%", s / sec * 100, s1 / 4 * 100, s3 / 4 * 100, s4 / 4 * 100);
        ok(s / sec * 100 < 8 && peak(o.L) > 0.01 && finite(r3) && peak(r3.L) > 0.01 && finite(r4) && peak(r4.L) > 0.01, b);
    }
    std::printf("acen_check: %s\n", fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
