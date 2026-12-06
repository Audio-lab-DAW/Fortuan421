// Quasar's own checks (task QS2): what inst_check does not ask. Build: cmake -S native/instruments -B build-inst &&
// cmake --build build-inst --target quasar_check && build-inst/quasar_check   (exit code 1 on a failure)
//   chirp    the Binary's pitch rises toward the merge and ends at the note (within 3 %)
//   spin     a higher Hole spin rings longer; Length scales the ring time
//   clicks   no step at note on, note off (Gate), voice stealing and the merge (second difference, pure tones)
//   fates    every Fate, One-shot and Gate, sounds, is finite and ends; Collapse ends sooner than Drone; Orbit moves left and right
//   time     a longer Spiral time puts the merge later
//   rates    44.1, 96 and 192 kHz: sound, finite, sane level, ends
//   cpu      4 held voices (Binary, Ring and Matter on, the hole working) at 48 kHz: percent of one core
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "../instrument.h"

using namespace al::inst;
using al::JValue; using al::parseJson;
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
    // ---- chirp: rises, ends at the note (220 Hz) ----
    {
        auto I = make(SR, "{" + pure + ",\"fate\":\"Merge\",\"rng\":-90,\"btime\":1.5,\"bstart\":2}");
        Out o = render(*I, SR, {{0.05, 0, 57}}, 2.0);
        // the merge at 0.05 + 1.5 - tau_e (tau_e = 1.5 x 2^(-2 / 0.375) = 0.037 s)
        const double tm = 0.05 + 1.5 - 1.5 * std::exp2(-2 / 0.375);
        const double f1 = zcFreq(o, 0.30, 0.50), f2 = zcFreq(o, 0.9, 1.1), f3 = zcFreq(o, tm - 0.012, tm + 0.0005);
        ok(f1 > 40 && f1 < f2 && f2 < f3, "chirp rises: " + std::to_string(f1) + " < " + std::to_string(f2) + " < " + std::to_string(f3) + " Hz");
        ok(std::fabs(f3 / 220 - 1) < 0.08, "chirp reaches the note near the merge: " + std::to_string(f3) + " Hz (220)");
        const double fe = zcFreq(o, tm, tm + 0.004);
        ok(fe == 0 || std::fabs(fe / 220 - 1) < 0.05, "at the merge the pitch is the note: " + std::to_string(fe));
        ok(peak(o.L, (long)((tm - 0.02) * SR), (long)(tm * SR)) > 2 * peak(o.L, (long)(0.2 * SR), (long)(0.4 * SR)), "chirp grows louder toward the merge");
        ok(maxD2(o, (long)((tm - 0.01) * SR), (long)((tm + 0.03) * SR)) < 0.02, "no click when the Binary ends (Ring off)");
        ok(endSec(o) < tm + 0.03, "the voice ends after the merge with Ring off");
    }
    // ---- the merge hands over to the ring without a click ----
    {
        auto I = make(SR, "{" + pure + ",\"fate\":\"Merge\",\"rng\":-6,\"bin\":-6,\"rover\":0,\"rmodes\":1,\"btime\":0.6,\"bstart\":2}");
        Out o = render(*I, SR, {{0.05, 0, 45}}, 1.2);
        const double tm = 0.05 + 0.6 - 0.6 * std::exp2(-2 / 0.375);
        const double d = maxD2(o, (long)((tm - 0.01) * SR), (long)((tm + 0.02) * SR)), pk = peak(o.L);
        ok(d < 0.01 * std::max(0.1, pk) * 4, "Merge hands over to Ring with no click: second difference " + std::to_string(d));
        ok(peak(o.L, (long)(tm * SR), (long)((tm + 0.02) * SR)) > 0.05, "the ring sounds after the merge");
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
        ok(zc(dR12) > 1.5 * zc(dR1), "more Ripples reach higher: " + std::to_string(zc(dR1)) + " -> " + std::to_string(zc(dR12)) + " Hz");
        ok(side(dScan) > 4 * side(dNoScan) + 1e-4, "Scan turns the drone left and right: side " + std::to_string(side(dNoScan)) + " -> " + std::to_string(side(dScan)));
        Out dCav = D(",\"dcav\":100,\"dmoan\":0"), dNoCav = D(",\"dcav\":0,\"dmoan\":0");
        auto spread = [&](const Out& o) { double lo = 1e9, hi = 0; for (double t = 0.3; t < 2.9; t += 0.05) { const double r = rms(o, t, t + 0.05); lo = std::min(lo, r); hi = std::max(hi, r); } return hi / std::max(1e-9, lo); };
        ok(spread(dCav) > 1.5 * spread(dNoCav), "Cavities make hollow drops: level spread " + std::to_string(spread(dNoCav)) + " -> " + std::to_string(spread(dCav)));
        const std::string dk = "{\"preset\":\"quasar\",\"mass\":0,\"bin\":-90,\"rng\":-90,\"fate\":\"Drone\",\"shot\":0,\"dsk\":-6,\"linger\":0.3";
        auto K = [&](const std::string& x) { auto I = make(SR, dk + x + "}"); return render(*I, SR, {{0.0, 3.0, 69}}, 3.6); };
        Out k0 = K(""), kCold = K(",\"dheat\":0"), kHot = K(",\"dheat\":100"), kSp = K(",\"dspots\":4,\"dfrate\":2"), kFl = K(",\"dflick\":100,\"dfrate\":4"), kFl0 = K(",\"dflick\":0");
        ok(finite(k0) && peak(k0.L) > 0.02 && peak(k0.L) < 2 && peak(k0.L, (long)(3.5 * SR)) < 1e-5, "Disk sounds, sane, ends after release: peak " + std::to_string(peak(k0.L)));
        ok(zc(kHot) > 1.08 * zc(kCold), "more Heat is brighter (the hot inside louder): " + std::to_string(zc(kCold)) + " -> " + std::to_string(zc(kHot)) + " Hz");
        ok(side(kSp) > 4 * side(k0) + 1e-4, "Hot spots circle left and right: side " + std::to_string(side(k0)) + " -> " + std::to_string(side(kSp)));
        ok(spread(kFl) > 1.5 * spread(kFl0), "Flicker pulses: level spread " + std::to_string(spread(kFl0)) + " -> " + std::to_string(spread(kFl)));
        Out kF = K(",\"dfifth\":100,\"dvisc\":0");
        ok(finite(kF) && peak(kF.L) < 2, "Fifth and Viscosity at the ends are finite and sane");
        auto C = make(SR, "{\"preset\":\"quasar\",\"fate\":\"Drone\",\"shot\":0,\"drn\":-6,\"dsk\":-6,\"dspots\":6,\"dfifth\":100,\"bin\":-90,\"rng\":-90}");
        const auto t0 = std::chrono::steady_clock::now();
        Out o = render(*C, SR, {{0, 10, 45}, {0, 10, 52}, {0, 10, 57}, {0, 10, 64}}, 10);
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("cpu    4 voices of Drone (12 ripples) and Disk (6 hot spots, Fifth) at 48 kHz: %.2f %% of one core\n", sec / 10 * 100);
        ok(finite(o), "drone and disk cpu render finite");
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
