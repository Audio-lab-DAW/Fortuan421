// Quasar's own checks (task QS2): what inst_check does not ask. Build: cmake -S native/instruments -B build-inst &&
// cmake --build build-inst --target quasar_check && build-inst/quasar_check   (exit code 1 on a failure)
//   chirp    the Binary's pitch rises to kappa x the note at Spiral time, then climbs to the note (QS1's 2015 numbers)
//   spin     a higher Hole spin rings longer; Length scales the ring time
//   clicks   no step at note on, note off (Gate), voice stealing and the merge (second difference, pure tones)
//   fates    every Fate, One-shot and Gate, sounds, is finite and ends; Collapse ends sooner than Drone; Orbit moves left and right
//   time     a longer Spiral time puts the merge later
//   rates    44.1, 96 and 192 kHz: sound, finite, sane level, ends
//   G4       the Events sound and end, Evaporation runs away upward and flashes, the tidal glow fades, the Flare circles and
//            rises, the Jet beams; Real scale (65 Suns ring at the formula's pitch, 10 x the mass 10 x lower, Tune ignored,
//            spin moves the pitch); Morph moves knobs and switches to State B; the display report
//   cpu      4 held voices (Binary, Ring and Matter on, the hole working) at 48 kHz: percent of one core
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "../instrument.h"
#include "presets_qs.h"

using namespace al::inst;
using al::JValue; using al::parseJson;
namespace al { namespace inst { double qs2Probe(Instrument* I, int k); } }
namespace {
int fails = 0;
void ok(bool c, const std::string& what) { std::printf("%-6s %s\n", c ? "ok" : "FAIL", what.c_str()); if (!c) fails++; }

struct Out { std::vector<float> L, R; double sr; };
struct Note { double t, dur; int pitch; };
std::unique_ptr<Instrument> make(double sr, const std::string& json) {
    auto I = makeInstrument("quasar");
    I->prepare(sr);
    JValue o; std::string err;
    if (!parseJson(json, o, err)) { std::printf("bad json %s\n", err.c_str()); std::exit(2); }
    I->setJson(o);
    return I;
}
Out render(Instrument& I, double sr, const std::vector<Note>& notes, double len, int block = 128) {
    Out o; o.sr = sr; const long N = (long)(len * sr); o.L.assign(N, 0); o.R.assign(N, 0);
    struct E { long f; bool on; int p; };
    std::vector<E> ev;
    for (const Note& n : notes) { ev.push_back({(long)(n.t * sr), true, n.pitch}); if (n.dur > 0) ev.push_back({(long)((n.t + n.dur) * sr), false, n.pitch}); }
    for (long f = 0; f < N; f += block) {
        const int m = (int)std::min<long>(block, N - f);
        for (const E& e : ev) if (e.f >= f && e.f < f + m) { if (e.on) I.noteOn((int)(e.f - f), e.p, 0.9); else I.noteOff((int)(e.f - f), e.p); }
        I.process(o.L.data() + f, o.R.data() + f, m);
    }
    return o;
}
double peak(const std::vector<float>& x, long a = 0, long b = -1) { if (b < 0) b = (long)x.size(); double m = 0; for (long i = a; i < b; i++) m = std::max(m, (double)std::fabs(x[i])); return m; }
bool finite(const Out& o) { for (size_t i = 0; i < o.L.size(); i++) if (!std::isfinite(o.L[i]) || !std::isfinite(o.R[i])) return false; return true; }
// the last frame above -60 dB of the peak
double endSec(const Out& o) { const double th = peak(o.L) * 1e-3 + 1e-9; long e = 0; for (long i = 0; i < (long)o.L.size(); i++) if (std::fabs(o.L[i]) > th || std::fabs(o.R[i]) > th) e = i; return e / o.sr; }
// frequency from rising zero crossings of the middle in [a, b) seconds
double zcFreq(const Out& o, double a, double b) {
    long i0 = (long)(a * o.sr), i1 = (long)(b * o.sr); double first = -1, last = -1; int n = 0;
    for (long i = std::max(1L, i0); i < i1; i++) {
        const double x0 = o.L[i - 1] + o.R[i - 1], x1 = o.L[i] + o.R[i];
        if (x0 < 0 && x1 >= 0) { const double t = (i - 1 + x0 / (x0 - x1)) / o.sr; if (first < 0) first = t; last = t; n++; }
    }
    return n > 1 ? (n - 1) / (last - first) : 0;
}
// the largest second difference relative to the peak, between frames a and b (a click shows as a jump)
double maxD2(const Out& o, long a, long b) {
    double m = 0;
    for (long i = std::max(2L, a); i < std::min(b, (long)o.L.size()); i++)
        for (const std::vector<float>* x : {&o.L, &o.R}) m = std::max(m, (double)std::fabs((*x)[i] - 2 * (*x)[i - 1] + (*x)[i - 2]));
    return m;
}
// time for the ring to fall 40 dB from its peak
double fall40(const Out& o) {
    long ip = 0; double pk = 0; for (long i = 0; i < (long)o.L.size(); i++) if (std::fabs(o.L[i]) > pk) { pk = std::fabs(o.L[i]); ip = i; }
    long e = ip; for (long i = ip; i < (long)o.L.size(); i++) if (std::fabs(o.L[i]) > pk * 0.01) e = i;
    return (e - ip) / o.sr;
}
}  // namespace

int main() {
    const double SR = 48000;
    const std::string pure = "\"preset\":\"quasar\",\"mass\":0,\"bharm\":0,\"bratio\":1,\"becc\":0,\"bwave\":0,\"btilt\":0";
    // ---- chirp (docs/quasar-dsp.md 1.1): rises, merges at kappa x the note at exactly Spiral time ----
    {
        auto I = make(SR, "{" + pure + ",\"fate\":\"Merge\",\"rng\":-90,\"btime\":1.5,\"bstart\":2}");
        Out o = render(*I, SR, {{0.05, 0, 57}}, 2.0);
        const double tm = 0.05 + 1.5, kap = 0.7433 - 0.3843 * 0.25;   // Ratio 1: kappa 0.647, the merge at 142 Hz
        const double f1 = zcFreq(o, 0.30, 0.50), f2 = zcFreq(o, 0.9, 1.1), f3 = zcFreq(o, tm - 0.012, tm + 0.0005);
        ok(f1 > 40 && f1 < f2 && f2 < f3, "chirp rises: " + std::to_string(f1) + " < " + std::to_string(f2) + " < " + std::to_string(f3) + " Hz");
        ok(std::fabs(f3 / (kap * 220) - 1) < 0.08, "the merge is at kappa x the note: " + std::to_string(f3) + " Hz (" + std::to_string(kap * 220) + ")");
        ok(peak(o.L, (long)((tm - 0.02) * SR), (long)(tm * SR)) > 1.5 * peak(o.L, (long)(0.2 * SR), (long)(0.4 * SR)), "chirp grows louder toward the merge");
        ok(maxD2(o, (long)((tm - 0.01) * SR), (long)((tm + 0.03) * SR)) < 0.02, "no click when the Binary ends (Ring off)");
        ok(endSec(o) < tm + 0.06, "the voice ends after the merge with Ring off: " + std::to_string(endSec(o)) + " s");
    }
    // ---- the merge hands over to the ring without a click; the pitch climbs to the note ----
    {
        auto I = make(SR, "{" + pure + ",\"fate\":\"Merge\",\"rng\":-6,\"bin\":-6,\"rover\":0,\"rmodes\":1,\"rlen\":1600,\"btime\":0.6,\"bstart\":2}");
        Out o = render(*I, SR, {{0.05, 0, 45}}, 1.2);
        const double tm = 0.05 + 0.6;
        const double d = maxD2(o, (long)((tm - 0.01) * SR), (long)((tm + 0.02) * SR)), pk = peak(o.L);
        ok(d < 0.01 * std::max(0.1, pk) * 4, "Merge hands over to Ring with no click: second difference " + std::to_string(d));
        ok(peak(o.L, (long)(tm * SR), (long)((tm + 0.02) * SR)) > 0.05, "the ring sounds after the merge");
        const double fe = zcFreq(o, tm + 0.08, tm + 0.2);
        ok(std::fabs(fe / 110 - 1) < 0.02, "after the merge the pitch is the note: " + std::to_string(fe) + " Hz (110)");
    }
    // ---- the 2015 event (QS1's numbers, tools/qs-lab/run1_numbers.json): note 249.9 Hz, Spiral time 0.1647 s, Start 2.84,
    //      Ratio 0.806, spin 0.67: 8.65 cycles to the merge at 161.5 Hz, the note at the end ----
    {
        auto I = make(SR, "{" + pure + ",\"fate\":\"Merge\",\"rng\":-6,\"rover\":0,\"rmodes\":1,\"rlen\":1600,\"btime\":0.1647,\"bstart\":2.84,\"bratio\":0.806,\"rspin\":0.67,\"fine\":20.6}");
        Out o = render(*I, SR, {{0.0, 0, 59}}, 0.5);
        const double T = 0.1647; int cyc = 0;
        for (long i = 1; i < (long)(T * SR); i++) { const double x0 = o.L[i - 1] + o.R[i - 1], x1 = o.L[i] + o.R[i]; if (x0 < 0 && x1 >= 0) cyc++; }
        ok(std::abs(cyc - 8.65) <= 1, "2015: " + std::to_string(cyc) + " cycles to the merge (8.65)");
        std::vector<double> zx; for (long i = 1; i < (long)((T + 0.006) * SR); i++) { const double x0 = o.L[i - 1] + o.R[i - 1], x1 = o.L[i] + o.R[i]; if (x0 < 0 && x1 >= 0) zx.push_back((i - 1 + x0 / (x0 - x1)) / SR); }
        double fm = 0; for (size_t k = 1; k < zx.size(); k++) if (zx[k - 1] <= T && zx[k] > T) fm = 1 / (zx[k] - zx[k - 1]);   // the cycle that holds the merge
        const double fe = zcFreq(o, T + 0.03, T + 0.09);
        long ip = 0; double pk = 0; for (long i = 0; i < (long)o.L.size(); i++) if (std::fabs(o.L[i] + o.R[i]) > pk) { pk = std::fabs(o.L[i] + o.R[i]); ip = i; }
        ok(ip / SR > T - 0.006 && ip / SR < T + 0.012 && fm > 100, "2015: the loudest moment at the merge: " + std::to_string(ip / SR) + " s (" + std::to_string(T) + "), the cycle there " + std::to_string(fm) + " Hz");
        ok(std::fabs(fe / 249.9 - 1) < 0.015, "2015: then the note, 249.9 Hz: " + std::to_string(fe));
    }
    // ---- spin and length ----
    {
        const std::string ring = "{\"preset\":\"quasar\",\"mass\":0,\"bin\":-90,\"rng\":-6,\"rover\":0,\"rmodes\":1,\"fate\":\"Merge\"";
        double t[3];
        const char* sp[3] = {"0.1", "0.9", "0.99"};
        for (int k = 0; k < 3; k++) { auto I = make(SR, ring + ",\"rspin\":" + sp[k] + "}"); t[k] = fall40(render(*I, SR, {{0.02, 0, 57}}, 2)); }
        ok(t[0] < t[1] && t[1] < t[2], "a higher Hole spin rings longer: " + std::to_string(t[0]) + " < " + std::to_string(t[1]) + " < " + std::to_string(t[2]) + " s");
        auto A = make(SR, ring + ",\"rspin\":0.9,\"rlen\":50}"), B = make(SR, ring + ",\"rspin\":0.9,\"rlen\":400}");
        const double ta = fall40(render(*A, SR, {{0.02, 0, 57}}, 2)), tb = fall40(render(*B, SR, {{0.02, 0, 57}}, 2));
        ok(tb > 5 * ta, "Length 400 % rings about 8 x Length 50 %: " + std::to_string(ta) + " / " + std::to_string(tb) + " s");
        auto C = make(SR, ring + ",\"rspin\":0.7,\"rover\":0,\"rstrike\":60}");
        Out c = render(*C, SR, {{0.02, 0, 45}}, 0.5);
        ok(maxD2(c, (long)(0.015 * SR), (long)(0.03 * SR)) < 0.01, "a struck ring starts with no click");
    }
    // ---- Spiral time ----
    {
        double tp[2]; const char* bt[2] = {"0.4", "1.2"};
        for (int k = 0; k < 2; k++) {
            auto I = make(SR, "{" + pure + ",\"rng\":-90,\"btime\":" + bt[k] + "}");
            Out o = render(*I, SR, {{0.05, 0, 57}}, 2);
            long ip = 0; double pk = 0; for (long i = 0; i < (long)o.L.size(); i++) if (std::fabs(o.L[i]) > pk) { pk = std::fabs(o.L[i]); ip = i; }
            tp[k] = ip / SR;
        }
        ok(tp[1] > tp[0] + 0.6, "a longer Spiral time merges later: " + std::to_string(tp[0]) + " -> " + std::to_string(tp[1]) + " s");
    }
    // ---- the Fates, One-shot and Gate ----
    {
        const char* fates[] = {"Collapse", "Orbit", "Merge", "Flyby", "Drone", "Event"};
        double ends[6][2];
        for (int f = 0; f < 6; f++)
            for (int shot = 0; shot < 2; shot++) {
                auto I = make(SR, std::string("{\"preset\":\"quasar\",\"fate\":\"") + fates[f] + "\",\"shot\":" + (shot ? "1" : "0") + ",\"mat\":-12,\"linger\":0.5,\"btime\":0.6}");
                Out o = render(*I, SR, {{0.05, 0.5, 48}, {0.3, 0.3, 55}}, 6);
                const double pk = std::max(peak(o.L), peak(o.R));
                ends[f][shot] = endSec(o);
                ok(finite(o) && pk > 0.01 && pk < 2 && peak(o.L, (long)(5.5 * SR)) < 1e-5,
                   std::string("Fate ") + fates[f] + (shot ? " one-shot" : " gate") + ": peak " + std::to_string(pk) + ", ends at " + std::to_string(ends[f][shot]) + " s");
            }
        ok(ends[0][1] < ends[4][1], "Collapse ends sooner than Drone");
        auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Orbit\",\"shot\":0,\"mat\":-6,\"bin\":-90,\"rng\":-90,\"oper\":200,\"osync\":\"Free\"}");
        Out o = render(*I, SR, {{0.0, 1.5, 57}}, 1.6);
        double lr = 0, rl = 0;
        for (long i = 0; i < (long)(1.4 * SR); i++) { const double d = std::fabs(o.L[i]) - std::fabs(o.R[i]); if (d > 0.05) lr++; if (d < -0.05) rl++; }
        ok(lr > 1000 && rl > 1000, "Orbit circles: left and right in turn");
        auto G = make(SR, "{" + pure + ",\"fate\":\"Collapse\",\"shot\":0,\"bin\":-90,\"rng\":-90,\"msub\":-6,\"hor\":300}");
        Out g = render(*G, SR, {{0.05, 0.1, 45}}, 1);
        { double m = 0; long at = 0; for (long i = 2; i < (long)(0.5 * SR); i++) { const double d = std::fabs(g.L[i] - 2 * g.L[i - 1] + g.L[i - 2]); if (d > m) { m = d; at = i; } }
          ok(m < 0.01, "no click at note on and note off (Gate, sub): " + std::to_string(m) + " at " + std::to_string(at / SR) + " s"); }
        auto S = make(SR, "{" + pure + ",\"voices\":1,\"fate\":\"Drone\",\"shot\":0,\"bin\":-90,\"rng\":-90,\"msub\":-6}");
        Out s = render(*S, SR, {{0.05, 0.4, 45}, {0.2, 0.4, 52}, {0.3, 0.4, 40}}, 1);
        ok(maxD2(s, 0, (long)(0.5 * SR)) < 0.01, "no click when a voice is stolen (Voices 1)");
    }
    // ---- rates and block sizes ----
    for (double sr : {44100.0, 96000.0, 192000.0}) {
        auto I = make(sr, "{\"preset\":\"quasar\",\"mat\":-12,\"msub\":-12,\"mnoise\":-30,\"bharm\":100,\"bwave\":100,\"becc\":90,\"btilt\":90}");
        Out o = render(*I, sr, {{0.05, 0.2, 96}, {0.1, 0.2, 24}, {0.2, 0.2, 60}}, 3, 37);
        const double pk = std::max(peak(o.L), peak(o.R));
        ok(finite(o) && pk > 0.01 && pk < 2 && peak(o.L, (long)(2.6 * sr)) < 1e-5, "at " + std::to_string((int)sr) + " Hz, bright extremes: peak " + std::to_string(pk));
    }
    // ---- G3: Drone and Disk ----
    {
        auto zc = [](const Out& o) { long n = 0; for (size_t i = 1; i < o.L.size(); i++) if ((o.L[i - 1] + o.R[i - 1] < 0) != (o.L[i] + o.R[i] < 0)) n++; return n / (o.L.size() / o.sr) / 2; };
        auto side = [](const Out& o) { double a = 0, b = 0; for (size_t i = 0; i < o.L.size(); i++) { a += std::pow(o.L[i] - o.R[i], 2); b += std::pow(o.L[i] + o.R[i], 2); } return a / std::max(1e-12, b); };
        auto rms = [](const Out& o, double a, double b) { double e = 0; long n = 0; for (long i = (long)(a * o.sr); i < (long)(b * o.sr); i++, n++) e += o.L[i] * o.L[i]; return std::sqrt(e / std::max(1L, n)); };
        const std::string dr = "{\"preset\":\"quasar\",\"mass\":0,\"bin\":-90,\"rng\":-90,\"fate\":\"Drone\",\"shot\":0,\"drn\":-6,\"linger\":0.3";
        auto D = [&](const std::string& x) { auto I = make(SR, dr + x + "}"); return render(*I, SR, {{0.0, 3.0, 46}}, 3.6); };
        Out d0 = D(""), dOct = D(",\"doct\":2"), dScan = D(",\"dscan\":100"), dNoScan = D(",\"dscan\":0"), dR1 = D(",\"dripple\":1"), dR12 = D(",\"dripple\":12");
        ok(finite(d0) && peak(d0.L) > 0.02 && peak(d0.L) < 2 && peak(d0.L, (long)(3.5 * SR)) < 1e-5, "Drone sounds, sane, ends after release: peak " + std::to_string(peak(d0.L)));
        ok(zc(dOct) > 1.6 * zc(d0), "Drone Octave +2 is higher: " + std::to_string(zc(d0)) + " -> " + std::to_string(zc(dOct)) + " Hz");
        ok(zc(dR12) > 1.25 * zc(dR1), "more Ripples reach higher: " + std::to_string(zc(dR1)) + " -> " + std::to_string(zc(dR12)) + " Hz");
        ok(side(dScan) > 4 * side(dNoScan) + 1e-4, "Scan turns the drone left and right: side " + std::to_string(side(dNoScan)) + " -> " + std::to_string(side(dScan)));
        Out dCav = D(",\"dcav\":100,\"dmoan\":0"), dNoCav = D(",\"dcav\":0,\"dmoan\":0");
        auto spread = [&](const Out& o) { double lo = 1e9, hi = 0; for (double t = 0.3; t < 2.9; t += 0.05) { const double r = rms(o, t, t + 0.05); lo = std::min(lo, r); hi = std::max(hi, r); } return hi / std::max(1e-9, lo); };
        ok(spread(dCav) > 1.5 * spread(dNoCav), "Cavities make hollow drops: level spread " + std::to_string(spread(dNoCav)) + " -> " + std::to_string(spread(dCav)));
        const std::string dk = "{\"preset\":\"quasar\",\"mass\":0,\"bin\":-90,\"rng\":-90,\"fate\":\"Drone\",\"shot\":0,\"dsk\":-6,\"linger\":0.3";
        auto K = [&](const std::string& x) { auto I = make(SR, dk + x + "}"); return render(*I, SR, {{0.0, 3.0, 69}}, 3.6); };
        Out k0 = K(""), kCold = K(",\"dheat\":0"), kHot = K(",\"dheat\":100"), kSp = K(",\"dspots\":4,\"dfrate\":2"), kFl = K(",\"dflick\":100,\"dfrate\":4"), kFl0 = K(",\"dflick\":0");
        ok(finite(k0) && peak(k0.L) > 0.02 && peak(k0.L) < 2 && peak(k0.L, (long)(3.5 * SR)) < 1e-5, "Disk sounds, sane, ends after release: peak " + std::to_string(peak(k0.L)));
        ok(zc(kHot) > 1.08 * zc(kCold), "more Heat is brighter (the hot inside louder): " + std::to_string(zc(kCold)) + " -> " + std::to_string(zc(kHot)) + " Hz");
        ok(side(kSp) > 1.6 * side(k0) + 1e-4, "Hot spots circle left and right: side " + std::to_string(side(k0)) + " -> " + std::to_string(side(kSp)));
        ok(spread(kFl) > 1.5 * spread(kFl0), "Flicker pulses: level spread " + std::to_string(spread(kFl0)) + " -> " + std::to_string(spread(kFl)));
        Out kF = K(",\"dfifth\":100,\"dvisc\":0");
        ok(finite(kF) && peak(kF.L) < 2, "Fifth and Viscosity at the ends are finite and sane");
        // ---- T2: QS1 run 2's numbers (docs/quasar-dsp.md 5 and 6, tools/qs-lab/run2_numbers.json) ----
        auto gz = [](const Out& o, double f, double a, double b) {   // Goertzel power of the middle at f in [a, b) seconds
            const long i0 = (long)(a * o.sr), i1 = std::min((long)o.L.size(), (long)(b * o.sr)); const double w = 2 * std::cos(2 * M_PI * f / o.sr);
            double s1 = 0, s2 = 0; for (long i = i0; i < i1; i++) { const double s0 = o.L[i] + o.R[i] + w * s1 - s2; s2 = s1; s1 = s0; }
            return (s1 * s1 + s2 * s2 - w * s1 * s2) / std::max(1L, i1 - i0);
        };
        auto db = [](double x) { return 20 * std::log10(std::max(1e-12, x)); };
        {
            const std::string d0s = "{\"preset\":\"quasar\",\"mass\":0,\"bin\":-90,\"rng\":-90,\"mat\":-90,\"fate\":\"Drone\",\"shot\":0,\"drn\":0,\"linger\":0.3";
            auto R = [&](int n) { auto I = make(SR, d0s + ",\"dripple\":" + std::to_string(n) + "}"); return render(*I, SR, {{0.0, 6.0, 46}}, 6.2); };
            Out r1 = R(1), r4 = R(4), r12 = R(12);
            const double l1 = db(rms(r1, 1, 6)), l4 = db(rms(r4, 1, 6)), l12 = db(rms(r12, 1, 6));
            ok(std::fabs(l4 - l12) < 2 && std::fabs(l1 - l4) < 4.2 && l4 > -26 && l4 < -12 && peak(r12.L) < 1.5,
               "Drone level rule: Ripples 1, 4, 12 at " + std::to_string(l1) + ", " + std::to_string(l4) + ", " + std::to_string(l12) + " dB RMS (QS1 -16.1, -18.3, -18.2 at velocity 1)");
            const double fBb2 = 116.54;
            ok(gz(r1, fBb2, 1, 6) > 8 * gz(r1, fBb2 * 1.5, 1, 6) && gz(r1, fBb2, 1, 6) > 8 * gz(r1, fBb2 * 2, 1, 6), "Drone Ripples 1 peaks at the note (bands on whole multiples)");
            auto Cv = [&](double cav) { auto I = make(SR, d0s + ",\"dmoan\":0,\"dscan\":50,\"dcav\":" + std::to_string(cav) + "}"); return render(*I, SR, {{0.0, 6.0, 46}}, 6.2); };
            Out c1 = Cv(100), c0 = Cv(0);   // Scan 50 %: one turn in 7.55 s, the large bubble at 0.20 of a turn = 1.51 s
            const double drop = db(rms(c1, 1.41, 1.61) / rms(c0, 1.41, 1.61)), out = db(rms(c1, 0.5, 0.7) / rms(c0, 0.5, 0.7));
            ok(drop < -7 && drop > -22 && std::fabs(out) < 2, "Cavities 100 %: " + std::to_string(drop) + " dB inside the large bubble (QS1 -11.3; -15 at the bubble centre), " + std::to_string(out) + " dB outside");
        }
        {
            const std::string k0s = "{\"preset\":\"quasar\",\"mass\":0,\"bin\":-90,\"rng\":-90,\"mat\":-90,\"fate\":\"Drone\",\"shot\":0,\"dsk\":0,\"linger\":0.3";
            auto Kx = [&](const std::string& x, int note = 57) { auto I = make(SR, k0s + x + "}"); return render(*I, SR, {{0.0, 6.0, note}}, 6.2); };
            Out f1 = Kx(",\"dfifth\":100,\"dflick\":0"), f0 = Kx(",\"dfifth\":0,\"dflick\":0");
            const double g73 = gz(f1, 73.33, 1, 6) / gz(f0, 73.33, 1, 6), g110 = gz(f1, 110, 1, 6) / gz(f0, 110, 1, 6), g330 = gz(f1, 330, 1, 6) / gz(f0, 330, 1, 6);
            ok(g73 > 3 && g110 > 3 && g330 < 0.2 * std::min(g73, g110), "Fifth at 1/3 and 1/2 of the note (220 Hz): gain at 73.3 Hz x" + std::to_string(g73) + ", 110 Hz x" + std::to_string(g110) + ", at the old 330 Hz x" + std::to_string(g330));
            Out fl = Kx(",\"dflick\":100,\"dfrate\":6");
            std::vector<float> env; for (double t = 1; t < 6; t += 0.005) env.push_back((float)rms(fl, t, t + 0.005));
            Out E; E.sr = 200; E.L = env; E.R.assign(env.size(), 0.f);
            double mean = 0; for (float e : env) mean += e; mean /= env.size(); for (auto& e : E.L) e -= (float)mean;
            const double p6 = gz(E, 6, 0, 5), p3 = gz(E, 3, 0, 5), p10 = gz(E, 10, 0, 5);
            ok(p6 > 3 * p3 && p6 > 2 * p10, "Flicker 100 % at 6 Hz: the envelope peaks at 6 Hz (x" + std::to_string(p6 / std::max(1e-12, p3)) + " over 3 Hz, x" + std::to_string(p6 / std::max(1e-12, p10)) + " over 10 Hz)");
            Out h90 = Kx(",\"dspots\":1,\"btilt\":90,\"dflick\":0", 69), h0 = Kx(",\"dspots\":1,\"btilt\":0,\"dflick\":0", 69);
            double e90 = 0, e0 = 0; for (double t = 0.5; t < 6; t += 0.25) { e90 += gz(h90, 440 * 1.45, t, t + 0.25); e0 += gz(h0, 440 * 1.45, t, t + 0.25); }
            ok(e90 > 2 * e0, "Hot spot seen edge-on (Tilt 90) sweeps up to 1.45 x the note (QS1: 0.68 to 1.62): x" + std::to_string(e90 / std::max(1e-12, e0)) + " the energy there");
        }
        auto C = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Drone\",\"shot\":0,\"drn\":-6,\"dsk\":-6,\"dspots\":6,\"dfifth\":100,\"bin\":-90,\"rng\":-90}");
        const auto t0 = std::chrono::steady_clock::now();
        Out o = render(*C, SR, {{0, 10, 45}, {0, 10, 52}, {0, 10, 57}, {0, 10, 64}}, 10);
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("cpu    4 voices of Drone (12 ripples) and Disk (6 hot spots, Fifth) at 48 kHz: %.2f %% of one core\n", sec / 10 * 100);
        ok(finite(o), "drone and disk cpu render finite");
    }
    // ---- G4: the Events, Real scale, Morph and State B, the display report ----
    {
        auto rms = [](const Out& o, double a, double b) { double e = 0; long n = 0; for (long i = (long)(a * o.sr); i < (long)(b * o.sr) && i < (long)o.L.size(); i++, n++) e += o.L[i] * o.L[i] + o.R[i] * o.R[i]; return std::sqrt(e / std::max(1L, n)); };
        auto side = [](const Out& o) { double a = 0, b = 0; for (size_t i = 0; i < o.L.size(); i++) { a += std::pow(o.L[i] - o.R[i], 2); b += std::pow(o.L[i] + o.R[i], 2); } return a / std::max(1e-12, b); };
        const char* evs[] = {"Tidal disruption", "Flare", "Jet", "Evaporation"};
        for (const char* e : evs) for (int k = 0; k < 2; k++) {
            auto I = make(k ? 96000 : SR, std::string("{\"preset\":\"quasar\",\"fate\":\"Event\",\"event\":\"") + e + "\",\"btime\":0.8,\"mat\":-18,\"drn\":-24}");
            Out o = render(*I, k ? 96000 : SR, {{0.05, 0.1, 57}, {0.4, 2, 69}}, 4, k ? 61 : 128);
            const double pk = std::max(peak(o.L), peak(o.R));
            ok(finite(o) && pk > 0.01 && pk < 2 && peak(o.L, (long)(3.6 * o.sr)) < 1e-5, std::string("Event ") + e + (k ? " at 96 kHz, block 61" : "") + ": peak " + std::to_string(pk) + ", ends at " + std::to_string(endSec(o)) + " s");
        }
        const std::string ev = "{\"preset\":\"quasar\",\"mass\":0,\"rng\":-90,\"fate\":\"Event\",\"btime\":0.8,\"event\":";
        { auto I = make(SR, ev + "\"Evaporation\"}"); Out o = render(*I, SR, {{0, 0, 57}}, 1.2);
          const double f1 = zcFreq(o, 0.08, 0.16), f2 = zcFreq(o, 0.64, 0.72);
          ok(f2 > 1.3 * f1, "Evaporation runs away upward: " + std::to_string(f1) + " -> " + std::to_string(f2) + " Hz");
          ok(peak(o.L, (long)(0.80 * SR), (long)(0.83 * SR)) > peak(o.L, (long)(0.1 * SR), (long)(0.2 * SR)), "Evaporation ends in a flash"); }
        { auto I = make(SR, ev + "\"Tidal disruption\"}"); Out o = render(*I, SR, {{0, 0, 57}}, 1.2);
          const double a = rms(o, 0.08, 0.12), b = rms(o, 0.40, 0.44);
          ok(a > 4 * b, "Tidal disruption: the glow fades as t^(-5/3): rms " + std::to_string(a) + " -> " + std::to_string(b)); }
        { auto I = make(SR, ev + "\"Flare\"}"); Out o = render(*I, SR, {{0, 0, 57}}, 1.0);
          ok(side(o) > 0.05, "Flare circles left and right: side " + std::to_string(side(o)));
          ok(zcFreq(o, 0.6, 0.75) > 1.2 * zcFreq(o, 0.15, 0.3), "Flare rises toward the note: " + std::to_string(zcFreq(o, 0.15, 0.3)) + " -> " + std::to_string(zcFreq(o, 0.6, 0.75)) + " Hz"); }
        { auto A = make(SR, ev + "\"Jet\",\"btilt\":0}"), B = make(SR, ev + "\"Jet\",\"btilt\":90}");
          Out a = render(*A, SR, {{0, 0, 57}}, 0.6), b = render(*B, SR, {{0, 0, 57}}, 0.6);
          ok(zcFreq(a, 0.15, 0.3) > 2 * zcFreq(a, 0.0, 0.03) || zcFreq(a, 0.15, 0.3) > 600, "Jet sweeps up"); }
        // Real scale (QS1 run 3, dsp 11): the 2,2,0 tone of THE hole of 65 Suns, spin 0.7: 266 Hz (audible: not moved), at middle C
        const std::string rr = "{\"preset\":\"quasar\",\"mass\":0,\"bin\":-90,\"rng\":-6,\"rover\":0,\"rmodes\":1,\"rlen\":800,\"fate\":\"Merge\",\"real\":1";
        auto ringF = [&](const std::string& x, int note) { auto I = make(SR, rr + x + "}"); Out o = render(*I, SR, {{0.0, 0, note}}, 0.5); return zcFreq(o, 0.01, 0.2); };
        const double fx = 32312.5 / 65 * (1.5251 - 1.1568 * std::pow(0.3, 0.1292));
        const double r65 = ringF(",\"msun\":65", 60), r65t = ringF(",\"msun\":65,\"tune\":12", 60), r650 = ringF(",\"msun\":650", 60), r6e6 = ringF(",\"msun\":6500000", 60);
        ok(std::fabs(r65 / fx - 1) < 0.03, "Real scale: 65 Suns ring at " + std::to_string(r65) + " Hz (the formula: " + std::to_string(fx) + ")");
        ok(std::fabs(r65t / r65 - 1) < 0.01, "Real scale ignores Tune");
        ok(std::fabs(r650 / (fx / 10 * 16) - 1) < 0.03, "10 x the mass rings 10 x lower (26.6 Hz, under 30), raised 4 octaves: " + std::to_string(r650) + " Hz");
        ok(r6e6 > 220 && r6e6 < 440, "6.5 million Suns are folded into hearing: " + std::to_string(r6e6) + " Hz");
        ok(std::fabs(ringF(",\"msun\":65", 72) / r65 - 2) < 0.06, "Real scale: the keys transpose from middle C");
        ok(ringF(",\"msun\":65,\"rspin\":0.95", 60) > 1.15 * r65, "Real scale: a faster spin rings higher");
        // Morph and State B
        const std::string mo = "{\"preset\":\"quasar\",\"mass\":0,\"bin\":-90,\"rng\":-6,\"rover\":0,\"rmodes\":1,\"rlen\":800,\"fate\":\"Merge\",\"b\":{\"tune\":12,\"fate\":\"Collapse\"}";
        auto mF = [&](const std::string& x) { auto I = make(SR, mo + x + "}"); Out o = render(*I, SR, {{0.0, 0, 57}}, 0.5); return zcFreq(o, 0.01, 0.12); };
        const double m0 = mF(",\"morph\":0"), m100 = mF(",\"morph\":100"), m50 = mF(",\"morph\":50");
        ok(std::fabs(m0 / 220 - 1) < 0.03 && std::fabs(m100 / 440 - 1) < 0.03 && std::fabs(m50 / (220 * std::sqrt(2.0)) - 1) < 0.03, "Morph moves Tune to State B's: " + std::to_string(m0) + ", " + std::to_string(m50) + ", " + std::to_string(m100) + " Hz");
        { auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Drone\",\"shot\":0,\"bin\":-90,\"mat\":-12,\"morph\":100,\"b\":{\"fate\":\"Collapse\"}}");
          Out o = render(*I, SR, {{0.0, 3, 57}}, 3); ok(endSec(o) < 1.5, "State B's Fate (Collapse) from Morph 50 %: ends at " + std::to_string(endSec(o)) + " s"); }
        // the display report: 15 numbers; the holes' separation shrinks toward the merge
        { auto I = make(SR, "{\"preset\":\"quasar\",\"btime\":2,\"rng\":-6}");
          float d[64]; uint32_t seq = 0; double s1 = -1, s2 = -1; int n = 0; bool sane = true;
          Out o; o.sr = SR; o.L.assign(128, 0); o.R.assign(128, 0);
          I->noteOn(0, 57, 0.9);
          for (int b = 0; b < (int)(2.4 * SR / 128); b++) {
              I->process(o.L.data(), o.R.data(), 128);
              n = I->drRead(d, seq);
              for (int k = 0; k < n; k++) sane = sane && std::isfinite(d[k]);
              if (b == (int)(0.3 * SR / 128)) s1 = d[3];
              if (b == (int)(1.8 * SR / 128)) s2 = d[3];
          }
          ok(n == 15 && sane && s1 > 0 && s1 <= 1 && s2 < s1 && d[14] == 0, "the report: 15 numbers, separation " + std::to_string(s1) + " -> " + std::to_string(s2) + ", ring level " + std::to_string(d[4]) + ", real spiral " + std::to_string(d[14])); }
        // T7 (QS3 asked): [14] = the real spiral's seconds with Real scale (68 Suns, the 2015 settings: about 0.16 s, docs/quasar-dsp.md 11)
        { auto I = make(SR, "{\"preset\":\"quasar\",\"real\":1,\"msun\":68,\"bratio\":0.81,\"rspin\":0.67,\"bstart\":2.84}");
          float d[64]; uint32_t seq = 0; int n = 0; float L[128], R[128];
          I->noteOn(0, 60, 0.9);
          for (int b = 0; b < 40; b++) { I->process(L, R, 128); n = I->drRead(d, seq); }
          const double pr = al::inst::qs2Probe(I.get(), 12);
          ok(n == 15 && d[14] > 0.1 && d[14] < 0.25 && std::fabs(d[14] - pr) < 1e-4, "the report's [14]: real spiral " + std::to_string(d[14]) + " s (probe " + std::to_string(pr) + ")"); }
    }
    // ---- T3: QS1 run 3's numbers (tools/qs-lab/run3_numbers.json, docs/quasar-dsp.md 8, 9 and 13.7), read with qs2Probe ----
    {
        // a note at 0, 8-frame blocks, the probe k at every block: (time, value) pairs; the key held for hold seconds (0 = One-shot)
        auto series = [&](const std::string& js, int note, double len, int k, double hold = 0) {
            auto I = make(SR, js); std::vector<std::pair<double, double>> r; float L[8], R[8];
            I->noteOn(0, note, 0.9);
            for (long f = 0; f < (long)(len * SR); f += 8) {
                if (hold > 0 && f == (long)(hold * SR) / 8 * 8) I->noteOff(0, note);
                I->process(L, R, 8); r.push_back({(f + 8) / SR, al::inst::qs2Probe(I.get(), k)});
            }
            return r;
        };
        auto at = [](const std::vector<std::pair<double, double>>& s, double t) { for (const auto& q : s) if (q.first >= t) return q.second; return s.back().second; };
        auto st = [](double r) { return 12 * std::log2(std::max(1e-9, r)); };
        const std::string E = "{\"preset\":\"quasar\",\"mass\":0,\"rng\":-90,\"fate\":\"Event\",\"bstart\":3,";
        {   // Tidal disruption, 0.8 s
            auto lv = series(E + "\"event\":\"Tidal disruption\",\"btime\":0.8}", 57, 0.82, 1), fq = series(E + "\"event\":\"Tidal disruption\",\"btime\":0.8}", 57, 0.82, 0);
            double tp = 0, pk = 0; for (const auto& q : lv) if (q.second > pk) { pk = q.second; tp = q.first; }
            const double end = 20 * std::log10(std::max(1e-12, at(lv, 0.7995)));
            double f24 = 0; for (size_t i = 0; i < lv.size(); i++) if (lv[i].first > tp && lv[i].second <= std::pow(10, -24 / 20.0)) { f24 = fq[i].second; break; }
            ok(std::fabs(tp - 0.00468) < 0.0006 && std::fabs(pk - 1) < 0.01, "Tidal: the glow peaks at " + std::to_string(tp * 1000) + " ms (4.7) at " + std::to_string(pk));
            ok(std::fabs(end + 60) < 1.0, "Tidal: -60 dB at T: " + std::to_string(end) + " dB");
            ok(std::fabs(st(f24 / 220) + 12) < 0.3, "Tidal: 12 semitones down where the glow is -24 dB: " + std::to_string(st(f24 / 220)));
        }
        {   // Jet, Start 3, Spiral time 1 s, note 220 Hz
            auto j0 = series(E + "\"event\":\"Jet\",\"btime\":1,\"btilt\":0}", 57, 1.5, 0), j30 = series(E + "\"event\":\"Jet\",\"btime\":1,\"btilt\":30}", 57, 1.5, 0), j90 = series(E + "\"event\":\"Jet\",\"btime\":1,\"btilt\":90}", 57, 1.5, 0);
            double mx = 0, tm = 0; for (const auto& q : j30) if (q.second > mx) { mx = q.second; tm = q.first; }
            ok(std::fabs(at(j0, 1.0) / 1634 - 1) < 0.015, "Jet head-on: " + std::to_string(at(j0, 1.0)) + " Hz at T (1634)");
            ok(std::fabs(st(mx / 220) - 12) < 0.3 && tm > 0.2 && tm < 0.45 && st(at(j30, 1.2) / 220) > 6 && st(at(j30, 1.2) / 220) < 9, "Jet at Tilt 30: up " + std::to_string(st(mx / 220)) + " semitones at " + std::to_string(tm) + " s, then back to " + std::to_string(st(at(j30, 1.2) / 220)));
            const double w12 = 3 * std::log(2.0) * (1 - std::exp(-1.2 / 0.3));   // the voice falls in 1.25 x Horizon after T: read at 1.2 T (-23.6; -24.0 at 1.5 T)
            ok(std::fabs(st(at(j90, 1.2) / 220) + 12 * std::log2(std::cosh(w12))) < 0.2, "Jet from the side: both beams sink by 1 / gamma: " + std::to_string(st(at(j90, 1.2) / 220)) + " semitones");
        }
        {   // Evaporation, Start 3, 2 s, note 440 Hz: 69.25 Hz at 1 s, the note at T
            auto ev = series(E + "\"event\":\"Evaporation\",\"btime\":2}", 69, 2.0, 0);
            ok(std::fabs(at(ev, 1.0) / 69.25 - 1) < 0.01 && at(ev, 1.9995) > 0.94 * 440, "Evaporation: " + std::to_string(at(ev, 1.0)) + " Hz at 1 s (69.25), " + std::to_string(at(ev, 1.9995)) + " at T (440)");
        }
        {   // Flare: exactly 5 turns
            auto fl = series(E + "\"event\":\"Flare\",\"btime\":1}", 57, 1.0, 3);
            ok(std::fabs(at(fl, 0.9999) - 5) < 0.02, "Flare: " + std::to_string(at(fl, 0.9999)) + " turns (5)");
        }
        {   // Fate Flyby, Spiral time 1 s, One-shot: Redshift 7 dips 7 semitones, 0 at both ends; Redshift 24 stops at one octave
            const std::string F = "{\"preset\":\"quasar\",\"mass\":0,\"fate\":\"Flyby\",\"shot\":1,\"btime\":1,\"dopp\":0,";
            auto a = series(F + "\"shift\":7}", 57, 1.0, 2), b = series(F + "\"shift\":24}", 57, 1.0, 2);
            double mn = 0, mn2 = 0; for (const auto& q : a) mn = std::min(mn, q.second); for (const auto& q : b) mn2 = std::min(mn2, q.second);
            ok(std::fabs(mn + 7) < 0.05 && std::fabs(a.front().second) < 0.02 && std::fabs(at(a, 0.999)) < 0.02, "Flyby: lowest " + std::to_string(mn) + " semitones (-7), ends " + std::to_string(at(a, 0.999)));
            ok(std::fabs(mn2 + 12) < 0.05, "Flyby: Redshift 24 stops at one octave: " + std::to_string(mn2));
        }
        {   // Fate Orbit, Doppler 100 %, Tilt 90, held: +10.8 / -8.2 semitones
            auto o = series("{\"preset\":\"quasar\",\"mass\":0,\"fate\":\"Orbit\",\"shot\":0,\"dopp\":100,\"btilt\":90,\"oper\":200,\"osync\":\"Free\"}", 57, 0.6, 2, 0.6);
            double mx = -99, mn = 99; for (const auto& q : o) if (q.first > 0.05) { mx = std::max(mx, q.second); mn = std::min(mn, q.second); }
            ok(std::fabs(mx - 10.8) < 0.1 && std::fabs(mn + 8.2) < 0.1, "Orbit edge-on at Doppler 100 %: +" + std::to_string(mx) + " / " + std::to_string(mn) + " semitones (+10.8 / -8.2)");
        }
    }
        {   // T4: Real scale of QS1 run 3 (dsp 11, 13.7)
            auto info = [&](const std::string& x, int k) { auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Merge\",\"real\":1," + x + "}"); return al::inst::qs2Probe(I.get(), k); };
            const std::string gw = "\"msun\":67.6,\"bratio\":0.806,\"rspin\":0.67,\"bstart\":2.84";
            ok(std::fabs(info(gw, 13) / 249.8 - 1) < 0.003 && std::fabs(info(gw, 12) / 0.163 - 1) < 0.02 && info(gw, 11) == 0 && std::fabs(info(gw, 10) / 0.163 - 1) < 0.02,
               "Real scale, the 2015 merger: ring " + std::to_string(info(gw, 13)) + " Hz (249.8), spiral " + std::to_string(info(gw, 10)) + " s (0.163), octaves " + std::to_string(info(gw, 11)));
            ok(info("\"msun\":4300000", 11) == 16 && info("\"msun\":1", 11) == -6 && info("\"msun\":10", 11) == 0, "Real scale folds: 4.3 million Suns +16, 1 Sun -6, 10 Suns 0 octaves");
            const std::string dk = "\"msun\":6.3,\"rspin\":0.7";
            ok(std::fabs(info(dk, 14) / 295.6 - 1) < 0.003 && std::fabs(info(dk, 15) / 443.3 - 1) < 0.003 && std::fabs(info(dk, 16) / 738 - 1) < 0.005,
               "Real scale, a 6.3 Sun disk: pair " + std::to_string(info(dk, 14)) + " and " + std::to_string(info(dk, 15)) + " Hz (295.6, 443.3), inner edge " + std::to_string(info(dk, 16)) + " (738)");
            { auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Collapse\",\"real\":1,\"msun\":67.6}");
              ok(std::fabs(al::inst::qs2Probe(I.get(), 10) - 0.8) < 1e-9, "Real scale leaves Spiral time to the knob when the Fate is not Merge"); }
            { auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Drone\",\"shot\":0,\"real\":1,\"drn\":-6,\"msun\":1000}"); float L[64], R[64];
              I->noteOn(0, 70, 0.9); I->process(L, R, 64);
              ok(std::fabs(al::inst::qs2Probe(I.get(), 4) / 475.7 - 1) < 0.002, "Real scale, Drone: B flat 4 = " + std::to_string(al::inst::qs2Probe(I.get(), 4)) + " Hz (475.7, raised 57 octaves)"); }
        }
    // ---- T5: QS1 run 4 (docs/quasar-dsp.md 15 and 16): the note's start through the hole, Wave's saw gain ----
    {
        auto pkDb = [&](const std::string& extra, int key, std::vector<Note> ns = {}) {
            auto I = make(SR, "{\"preset\":\"quasar\",\"bin\":-90,\"rng\":0" + extra + "}");
            if (ns.empty()) ns = {{0.05, 0, key}};
            Out o = render(*I, SR, ns, 0.6); return std::make_pair(o, 20 * std::log10(peak(o.L) + 1e-12));
        };
        const double a1 = pkDb("", 33).second, a3 = pkDb("", 57).second, a5 = pkDb("", 81).second;
        ok(a1 > -6 && a3 > -9 && a5 > -20, "the Ring alone keeps its start through the hole (Mass 60): A1 " + std::to_string(a1) + ", A3 " +
           std::to_string(a3) + ", A5 " + std::to_string(a5) + " dB (were -13.2, -18.4, -37.3; QS1's fix -2.4, -5.5, -14.7)");
        {   // Torn Star Kick (docs/quasar-presets.json), two hits 0.7 s apart: QS1 measured 6.4 dB apart before, 1.3 after
            auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Event\",\"event\":\"Tidal disruption\",\"btime\":0.45,\"bin\":-90,"
                              "\"rng\":-5,\"rspin\":0.5,\"rmodes\":1,\"rover\":60,\"rstrike\":90,\"rlen\":300,\"mass\":20,\"hor\":250,\"level\":-2}");
            Out o = render(*I, SR, {{0.05, 0, 33}, {0.75, 0, 33}}, 1.6); const long h = (long)(0.75 * SR);
            const double k1 = 20 * std::log10(peak(o.L, 0, h) + 1e-12), k2 = 20 * std::log10(peak(o.L, h) + 1e-12);
            ok(std::fabs(k1 - k2) < 2.5, "Torn Star Kick: the first hit after a pause is as loud as the next: " + std::to_string(k1) + " / " + std::to_string(k2) + " dB");
            ok(peak(o.L) < 1.0 && peak(o.R) < 1.0, "Torn Star Kick stays under full scale: " + std::to_string(20 * std::log10(peak(o.L))) + " dB (QS1: -0.6)");
        }
        auto rms = [&](double w) {
            auto I = make(SR, "{" + pure + ",\"rng\":-90,\"bwave\":" + std::to_string(w) + "}");
            Out o = render(*I, SR, {{0.0, 0, 57}}, 1.0); double e = 0; long n0 = (long)(0.5 * SR);
            for (long i = n0; i < (long)o.L.size(); i++) e += o.L[i] * o.L[i] + o.R[i] * o.R[i];
            return 10 * std::log10(e / (o.L.size() - n0) + 1e-20);
        };
        const double w0 = rms(0), w1 = rms(100);
        ok(w1 - w0 > -3.5 && w1 - w0 < 1, "Wave 100 % keeps the Binary's level (saw gain 1.0): " + std::to_string(w1 - w0) + " dB RMS (was -12.1)");
    }
    // ---- T6: QS1's 16 presets (docs/quasar-presets.json via presets_qs.h) as QS1 played them, 44.1 kHz, block 128 ----
    {
        int good = 0; std::string bad;
        for (const QsPreset& q : kQsPresets) {
            std::vector<Note> ns; { std::string x = q.notes; size_t a0 = 0;
                while (a0 < x.size()) { size_t c = x.find(',', a0); if (c == std::string::npos) c = x.size(); double t, d; int k;
                    if (std::sscanf(x.substr(a0, c - a0).c_str(), "%lf:%lf:%d", &t, &d, &k) == 3) ns.push_back({t, d, k}); a0 = c + 1; } }
            bool fine = true;
            for (int mo = 0; mo < 2; mo++) {
                std::string js = q.json; if (mo) { if (js.find("\"b\":{}") != std::string::npos) continue; js.insert(1, "\"morph\":100,"); }
                auto I = make(44100, js); Out o = render(*I, 44100, ns, q.secs);
                const double pk = 20 * std::log10(std::max(peak(o.L), peak(o.R)) + 1e-12), en = endSec(o);
                const bool f = finite(o) && pk < -0.1 && pk > -14 && (mo || std::fabs(pk - q.peak15) < 2.0) && (mo || std::fabs(en - q.ends) < 0.35 || en > q.secs - 0.1);
                if (!f) { fine = false; char b[200]; std::snprintf(b, sizeof b, " [%s%s: peak %.1f (QS1 %.1f), ends %.2f (QS1 %.2f)]", q.name, mo ? " Morph" : "", pk, q.peak15, en, q.ends); bad += b; }
            }
            good += fine;
        }
        const int all = (int)(sizeof(kQsPresets) / sizeof(kQsPresets[0]));
        ok(good == all, "QS1's presets play as measured (finite, under full scale, peak within 2 dB, same end; Morph 100 % finite): " +
           std::to_string(good) + " of " + std::to_string(all) + bad);
    }
    // ---- task API (engine review, 6 Dec): the hole keeps sounding while its own tail rings (Hawking 1.5 s later, Space),
    //      and a steal with every slot busy never cuts a voice that is still playing ----
    {
        auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Collapse\",\"shot\":1,\"hawk\":0,\"hdel\":1500,\"mass\":100,\"depth\":-6}");
        Out o = render(*I, SR, {{0.02, 0, 57}}, 2.2);
        const double pk = peak(o.L), late = peak(o.L, (long)(1.45 * SR), (long)(2.2 * SR));
        ok(finite(o) && late > 1e-3 * pk, "API: the hole's Hawking echo 1.5 s after a short note still sounds: " + std::to_string(late) + " of " + std::to_string(pk));
        auto S = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Collapse\",\"shot\":1,\"sp\":100,\"exp\":100,\"mix\":100}");
        Out s = render(*S, SR, {{0.02, 0, 57}}, 1.6);
        double cut = 0; for (long i = (long)(0.3 * SR); i < (long)s.L.size(); i++) if (std::fabs(s.L[i - 1]) > 1e-3 * peak(s.L) && s.L[i] == 0 && s.R[i] == 0) cut = i / SR;
        ok(cut == 0, "API: Space's tail is not cut off when the voices end (cut at " + std::to_string(cut) + " s)");
    }
    {
        auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Drone\",\"shot\":0,\"voices\":8,\"drn\":-12}");
        std::vector<Note> ns; for (int k = 0; k < 8; k++) ns.push_back({0.01, 2, 48 + k});
        for (int k = 0; k < 5; k++) ns.push_back({0.3, 2, 60 + k});
        render(*I, SR, ns, 0.3 + 64 / SR);
        const int live = (int)qs2Probe(I.get(), 17);
        ok(live == 8, "API: 8 voices, 8 held and a chord of 5 on every busy slot: 8 keep playing (" + std::to_string(live) + "), none cut");
    }
    {   // task API: Orbit's Doppler and Width are knobs of the hole; a step must not jump the voice's level or place
        auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Orbit\",\"shot\":0,\"bin\":-90,\"rng\":-90,\"mat\":-6,\"mcut\":20000,\"mass\":0,\"dopp\":0,\"swid\":0,\"oper\":400}");
        Out o; o.sr = SR; const long N = (long)(1.0 * SR); o.L.assign(N, 0); o.R.assign(N, 0);
        for (long f = 0; f < N; f += 128) {
            if (f == 0) I->noteOn(0, 45, 0.9);
            if (f == (long)(0.5 * SR) / 128 * 128) { I->set("dopp", 100); I->set("swid", 200); }
            I->process(o.L.data() + f, o.R.data() + f, (int)std::min<long>(128, N - f));
        }
        const long c = (long)(0.5 * SR) / 128 * 128;
        const double before = maxD2(o, c - 4800, c - 8), at = maxD2(o, c - 8, c + 480);
        ok(at < 1.5 * before + 1e-4, "API: Orbit, Doppler 0 -> 100 and Width 0 -> 200 on a held note: no jump (" + std::to_string(at) + " vs " + std::to_string(before) + ")");
    }
    // ---- CPU: 4 held voices, everything on ----
    {
        auto I = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Drone\",\"shot\":0,\"mat\":-12,\"msub\":-18,\"mnoise\":-30,\"bharm\":50,\"bwave\":30,\"becc\":40,\"btime\":4}");
        const auto t0 = std::chrono::steady_clock::now();
        Out o = render(*I, SR, {{0, 10, 45}, {0, 10, 52}, {0, 10, 57}, {0, 10, 64}}, 10);
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("cpu    4 voices at 48 kHz: %.2f %% of one core\n", s / 10 * 100);
        ok(finite(o), "cpu render finite");
    }
    std::printf("%s: %d failed\n", fails ? "FAIL" : "ok", fails);
    return fails ? 1 : 0;
}
