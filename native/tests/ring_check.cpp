// The ring the reverbs share (dsp/al_ring.h) and the Space reverb built on it (core/dev_reverb.h), docs/reverb-ring.md.
// The ring alone: it is as loud as its formula says and rings as long as asked in each of its three bands; held, it
// neither fades nor grows for a minute, also with swinging lines and with Shimmer; a new size fades in without a click
// and without bending the pitch; another line count fades out and in; blocks of any size give the same sound; it wakes
// on the very sample that brings sound, and sleeps (exact silence) once it has rung out.
// The Space reverb: Decay is its ring length in the mids, Damp halves it at its frequency; it is as loud as the old
// convolution was, at every sample rate; a sound on the left rings on both sides; Mix 100 keeps half the dry sound and
// nothing is late; every knob and the quality switch move without a click; it sleeps; two runs give the same bits.
// Run under ASan+UBSan too. Prints one line per check.   build/alringcheck
#include "../dsp/al_ring.h"
#include "../engine/core/dev_reverb.h"
#include "../engine/core/json_value.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>

using namespace al;
static const double SR = 48000;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-78s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
typedef std::vector<float> Buf;

static bool finite(const Buf& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static double energy(const Buf& x, size_t a = 0, size_t b = 0) { if (!b || b > x.size()) b = x.size(); double s = 0; for (size_t i = a; i < b; i++) s += (double)x[i] * x[i]; return s; }
static double rms(const Buf& x, double t0, double t1, double sr = SR) { const size_t a = (size_t)(t0 * sr), b = std::min(x.size(), (size_t)(t1 * sr)); return std::sqrt(energy(x, a, b) / std::max<size_t>(1, b - a)); }
static double peak(const Buf& x, size_t a = 0, size_t b = 0) { if (!b || b > x.size()) b = x.size(); double p = 0; for (size_t i = a; i < b; i++) p = std::max(p, (double)std::fabs(x[i])); return p; }
static double db(double v) { return 20 * std::log10(std::max(v, 1e-12)); }
static double db10(double v) { return 10 * std::log10(std::max(v, 1e-30)); }
// x through a band pass at f (two second-order ones behind each other, 0 dB at the centre)
static Buf band(const Buf& x, double f, double sr = SR, double q = 4) {
    dsp::Svf a, b; a.set(f, q, sr, dsp::Svf::BP); b.set(f, q, sr, dsp::Svf::BP); Buf y(x.size());
    for (size_t i = 0; i < x.size(); i++) { a.tick(x[i]); b.tick(a.bandNorm()); y[i] = (float)b.bandNorm(); }
    return y;
}
// seconds to fall 60 dB in the band at f: Schroeder's backward sum, the fall from -5 to -25 dB, times three
static double ringTime(const Buf& x, double f, double sr = SR) {
    const Buf y = band(x, f, sr); std::vector<double> e(y.size() + 1, 0.0);
    for (size_t i = y.size(); i-- > 0;) e[i] = e[i + 1] + (double)y[i] * y[i];
    size_t t5 = 0, t25 = 0;
    for (size_t i = 0; i < y.size(); i++) { if (!t5 && e[i] < e[0] * 0.3162) t5 = i; if (e[i] < e[0] * 0.003162) { t25 = i; break; } }
    return t25 > t5 ? 3.0 * (double)(t25 - t5) / sr : 0;
}
// the pitch of what sounds between t0 and t1, from its zero crossings
static double pitch(const Buf& x, double t0, double t1, double sr = SR) {
    const size_t a = (size_t)(t0 * sr), b = std::min(x.size(), (size_t)(t1 * sr)); int n = 0; double first = -1, last = -1;
    for (size_t i = a + 1; i < b; i++) if (x[i - 1] < 0 && x[i] >= 0) { const double at = (double)i - x[i] / ((double)x[i] - x[i - 1]); if (first < 0) first = at; last = at; n++; }
    return n > 1 ? (n - 1) * sr / (last - first) : 0;
}
// the largest second difference between a and b: a click is a single-sample step
static double jolt(const Buf& x, size_t a, size_t b) { double w = 0; for (size_t i = std::max<size_t>(a, 2); i < b && i < x.size(); i++) w = std::max(w, std::fabs((double)x[i] - 2 * x[i - 1] + x[i - 2])); return w; }
// the same in windows of 25 ms, against what a clean tone of hz at each window's level would have (1: a clean tone;
// a click is many times that)
static double kink(const Buf& x, double hz, size_t a, size_t b, double sr = SR) {
    const double w2 = std::pow(2 * M_PI * hz / sr, 2); const size_t win = (size_t)(0.025 * sr); double worst = 0;
    for (size_t i = a; i + win <= b && i + win <= x.size(); i += win) worst = std::max(worst, jolt(x, i, i + win) / (std::max(peak(x, i, i + win), 1e-4) * w2));
    return worst;
}
static Buf sine(double hz, double secs, double amp, double sr = SR, double onFor = 1e9) {
    Buf t((size_t)(secs * sr));
    for (size_t i = 0; i < t.size(); i++) { const double s = i / sr, e = std::min(1.0, std::min(s / 0.01, std::max(0.0, (onFor - s) / 0.01))); t[i] = (float)(amp * e * std::sin(2 * M_PI * hz * s)); }
    return t;
}
static Buf noise(double secs, double onFor, double amp, uint32_t seed = 7, double sr = SR) {
    Buf t((size_t)(secs * sr)); stage::Rng r(seed); for (size_t i = 0; i < std::min(t.size(), (size_t)(onFor * sr)); i++) t[i] = (float)((r.uni() * 2 - 1) * amp); return t;
}
static Buf impulse(double secs, double sr = SR) { Buf t((size_t)(secs * sr)); t[0] = 1; return t; }

// ---------------------------------------------------------------- the ring alone
typedef std::function<void(ring::Ring&, ring::Set&, size_t)> RingHook;
static void runRing(ring::Set s, const Buf& inL, const Buf& inR, Buf& oL, Buf& oR, RingHook hook = nullptr, const std::vector<int>& blocks = {128}, double sr = SR) {
    std::unique_ptr<ring::Ring> r(new ring::Ring()); r->prepare(sr, 0.5, 0.06, 0.004); r->set(s);
    oL.assign(inL.size(), 0); oR.assign(inL.size(), 0); size_t k = 0;
    for (size_t i = 0; i < inL.size();) {
        if (hook) hook(*r, s, i);
        const int m = (int)std::min<size_t>((size_t)blocks[k++ % blocks.size()], inL.size() - i);
        r->process(&inL[i], &inR[i], &oL[i], &oR[i], m); i += (size_t)m;
    }
}
static ring::Set plain(int lines = 32, double T = 2) { ring::Set s; s.lines = lines; s.tMin = 0.02; s.tMax = 0.09; s.dif = 0.02; s.seed = 5; s.rt[0] = s.rt[1] = s.rt[2] = T; return s; }

static void ringChecks() {
    Buf L, R, L2, R2;
    // as loud as the formula says (an impulse on both sides, the energy of one side)
    for (int lines : {16, 32}) for (double T : {0.5, 3.0}) {
        ring::Set s = plain(lines, T); const Buf in = impulse(T * 2.2);
        runRing(s, in, in, L, R);
        std::unique_ptr<ring::Ring> r(new ring::Ring()); r->prepare(SR, 0.5, 0.06, 0.004);
        const double want = r->planOf(s).energy(s, SR, 1), got = (energy(L) + energy(R)) / 2, d = db10(got / want);
        char b[120]; snprintf(b, sizeof b, "ring_%d_lines_%.1fs_is_as_loud_as_its_formula (dB off)", lines, T);
        check(b, finite(L) && std::fabs(d) < 0.5, d);
    }
    // three bands, three ring lengths
    {
        ring::Set s = plain(); s.rt[0] = 3; s.rt[1] = 2; s.rt[2] = 0.8; s.f1 = 300; s.f2 = 4000; const Buf in = impulse(4);
        runRing(s, in, in, L, R);
        const double a = ringTime(L, 70), b = ringTime(L, 1100), c = ringTime(L, 12000);
        check("ring_lows_ring_as_long_as_asked (s at 70 Hz, 3 asked)", a > 2.55 && a < 3.45, a);
        check("ring_mids_ring_as_long_as_asked (s at 1.1 kHz, 2 asked)", b > 1.75 && b < 2.25, b);
        check("ring_highs_ring_as_long_as_asked (s at 12 kHz, 0.8 asked)", c > 0.68 && c < 0.92, c);
    }
    // held for a minute: neither fades nor grows, plain, with swinging lines, and with Shimmer (which may only drain it)
    {
        const Buf in = noise(61, 0.5, 0.3);
        const RingHook hold = [](ring::Ring& r, ring::Set& s, size_t i) { if (i == 48000 && !s.hold) { s.hold = true; r.set(s); } };
        ring::Set s = plain(); runRing(s, in, in, L, R, hold);
        double d = db(rms(L, 59, 60)) - db(rms(L, 2, 3));
        check("ring_held_60s_keeps_its_level (dB)", finite(L) && std::fabs(d) < 0.3, d);
        s.mod = 0.003; s.rate = 3; runRing(s, in, in, L, R, hold);
        d = db(rms(L, 59, 60)) - db(rms(L, 2, 3));
        check("ring_held_60s_with_the_widest_fastest_swing_never_grows (dB)", finite(L) && d < 0.1 && d > -3, d);
        s.mod = 0.0006; s.rate = 0.6; s.shim = 0.6; runRing(s, in, in, L, R, hold);
        d = db(peak(L, (size_t)(3 * SR))) - db(peak(L, (size_t)(1.5 * SR), (size_t)(3 * SR)));
        check("ring_held_60s_with_shimmer_never_grows (dB, peak after 3 s against before)", finite(L) && d < 0.5, d);
    }
    // a new size while a tone sounds: no click; while a note rings out: its pitch stays
    {
        const Buf tone = sine(220, 3, 0.4);
        const RingHook grow = [](ring::Ring& r, ring::Set& s, size_t i) { if (i == 48000 + 256 && s.tMax < 0.1) { s.tMin *= 1.7; s.tMax *= 1.7; s.dif *= 1.7; r.set(s); } };
        runRing(plain(), tone, tone, L, R, grow); runRing(plain(), tone, tone, L2, R2);
        const double a = jolt(L, 48000, 48000 + 9600), b = jolt(L2, 48000, 48000 + 9600);
        check("ring_new_size_fades_in_without_a_click (jolt against untouched)", a < 3 * b + 1e-5, a / std::max(b, 1e-9));
        const Buf note = sine(330, 3, 0.4, SR, 1.0);
        runRing(plain(32, 4), note, note, L, R, grow);
        // (the old Hall slid its lines to a new size, which bent what rang by up to 2 %: 6.6 Hz here)
        const double p = pitch(band(L, 330), 1.25, 1.75);
        check("ring_new_size_does_not_bend_the_pitch (Hz of a 330 Hz note ringing out)", std::fabs(p - 330) < 2.5, p);
    }
    // another line count while it sounds: the ring fades out, comes back, and never clicks
    {
        const Buf tone = sine(220, 3, 0.4);
        const RingHook swap = [](ring::Ring& r, ring::Set& s, size_t i) { if (i == 48000 + 256 && s.lines == 32) { s.lines = 16; r.set(s); } };
        runRing(plain(), tone, tone, L, R, swap); runRing(plain(), tone, tone, L2, R2);
        const double a = kink(L, 220, 48000, 48000 + 14400), b = kink(L2, 220, 48000, 48000 + 14400);
        check("ring_other_line_count_swaps_without_a_click (kink against a clean tone's; untouched: 1)", a < 2 && b < 1.2, a);
        // (16 lines hold twice the sound per line: the ring alone is 3 dB louder, a device evens that out)
        const Buf hiss = noise(3, 3, 0.2, 9);
        runRing(plain(), hiss, hiss, L, R, swap); runRing(plain(), hiss, hiss, L2, R2);
        const double d = db(rms(L, 2, 3)) - db(rms(L2, 2, 3));
        check("ring_other_line_count_sounds_again (dB against untouched, last second)", d > 1.5 && d < 4.5, d);
    }
    // blocks of any size; waking on the sample
    {
        const Buf in = noise(3, 0.4, 0.3, 11);
        ring::Set s = plain(); s.shim = 0.3;
        runRing(s, in, in, L, R, nullptr, {64}); runRing(s, in, in, L2, R2, nullptr, {1, 7, 64, 129, 300, 2, 513});
        double d = 0; for (size_t i = 0; i < L.size(); i++) d = std::max(d, (double)std::fabs(L[i] - L2[i]) + std::fabs(R[i] - R2[i]));
        check("ring_blocks_of_any_size_same_sound (max diff, no swing)", d == 0, d);
        s.mod = 0.001; s.rate = 1.5;
        runRing(s, in, in, L, R, nullptr, {64}); runRing(s, in, in, L2, R2, nullptr, {1, 7, 64, 129, 300, 2, 513});
        d = 0; for (size_t i = 0; i < L.size(); i++) d = std::max(d, (double)std::fabs(L[i] - L2[i]));
        check("ring_blocks_of_any_size_same_sound_with_swing (max diff)", d == 0, d);
        Buf late(in.size(), 0.f); for (size_t i = 37; i < in.size(); i++) late[i] = in[i - 37];
        s = plain(32, 0.5); s.mod = 0.001; runRing(s, in, in, L, R); runRing(s, late, late, L2, R2);
        d = 0; for (size_t i = 37; i < L.size(); i++) d = std::max(d, (double)std::fabs(L[i - 37] - L2[i]));
        check("ring_wakes_on_the_very_sample (max diff of a sound 37 samples later)", d == 0, d);
        const Buf in2 = noise(5, 0.4, 0.3, 11); runRing(s, in2, in2, L, R);
        check("ring_sleeps_after_it_rang_out (last half second exactly 0)", peak(L, L.size() - 24000) == 0 && peak(L) > 0.01, peak(L, L.size() - 24000));
    }
}

// ---------------------------------------------------------------- the Space reverb
typedef rvb::SpaceReverb Rev;
static void runRev(const std::string& init, Buf& oL, Buf& oR, const Buf& inL, const Buf& inR, const std::vector<int>& blocks = {128},
                   std::function<void(Rev&, size_t)> hook = nullptr, double sr = SR) {
    RenderContext c; c.sampleRate = sr; c.bpm = 120; Rev d(c); d.init(jv(init));
    oL.assign(inL.size(), 0); oR.assign(inL.size(), 0); size_t k = 0;
    for (size_t i = 0; i < inL.size();) {
        if (hook) hook(d, i);
        c.currentFrame = (double)i;
        const int m = (int)std::min<size_t>((size_t)blocks[k++ % blocks.size()], inL.size() - i);
        d.process(&inL[i], &inR[i], &oL[i], &oR[i], m); i += (size_t)m;
    }
}

static void reverbChecks() {
    Buf L, R, L2, R2;
    // Decay is the ring length in the mids; the wet sound is as loud as the old device's was (its mids: the old tail's
    // energy, the tone of its noise, the wet gain of 1.4, through this band pass)
    for (double T : {0.5, 2.2, 6.0}) {
        char b[160]; snprintf(b, sizeof b, "{\"decay\":%g,\"mix\":100}", T);
        Buf in = impulse(T * 1.6 + 1); runRev(b, L, R, in, in);
        L[0] -= 0.5f; R[0] -= 0.5f;      // the dry half
        const double rt = ringTime(L, 1000);
        snprintf(b, sizeof b, "reverb_decay_%gs_is_the_ring_length_in_the_mids (s at 1 kHz)", T); check(b, finite(L) && rt > 0.8 * T && rt < 1.12 * T, rt);
        const double got = (energy(band(L, 1000)) + energy(band(R, 1000))) / 2;
        // the band pass's share of an even spectrum: two of them behind each other pass pi f / (4 Q) Hz of the sr / 2
        const double want = 1.96 * rvb::oldWetEnergy(T) * rvb::oldWetTone(1000) * (M_PI * 1000 / (4 * 4)) / (SR / 2), d = db10(got / want);
        snprintf(b, sizeof b, "reverb_decay_%gs_is_as_loud_as_the_old_one_in_the_mids (dB)", T); check(b, std::fabs(d - 0.5) < 1.5, d);
    }
    {
        const Buf in = impulse(5); runRev("{\"decay\":3,\"damp\":4000,\"mix\":100}", L, R, in, in); L[0] -= 0.5f;
        const double mid = ringTime(L, 700), at = ringTime(L, 4000), top = ringTime(L, 11000);
        check("reverb_damp_halves_the_ring_at_its_frequency (s at 4 kHz against 700 Hz)", at / mid > 0.38 && at / mid < 0.68, at / mid);
        check("reverb_above_damp_a_third (s at 11 kHz against 700 Hz)", top / mid > 0.2 && top / mid < 0.45, top / mid);
    }
    // the same loudness at every sample rate (the old one lost 3 dB at 96 kHz)
    {
        double e[3]; int k = 0;
        for (double sr : {44100.0, 48000.0, 96000.0}) { const Buf in = impulse(4.5, sr); runRev("{\"decay\":2.2,\"mix\":100}", L, R, in, in, {128}, nullptr, sr); L[0] -= 0.5f; e[k++] = energy(band(L, 1000, sr)) * sr; }      // (times sr: an impulse holds 1 / sr of a second)
        check("reverb_as_loud_at_44100_as_at_48000 (dB)", std::fabs(db10(e[0] / e[1])) < 0.7, db10(e[0] / e[1]));
        check("reverb_as_loud_at_96000_as_at_48000 (dB)", std::fabs(db10(e[2] / e[1])) < 0.7, db10(e[2] / e[1]));
    }
    // a sound on the left rings on both sides; Mix 100 keeps half the dry sound, on time
    {
        const Buf in = impulse(4), none(in.size(), 0.f); runRev("{\"decay\":2.2,\"mix\":100}", L, R, in, none);
        const double first = L[0]; L[0] -= 0.5f;
        const double d = db10(energy(R) / energy(L));
        check("reverb_a_sound_on_the_left_rings_on_both_sides (dB, right against left)", d > -6 && d < 1, d);
        check("reverb_mix_100_keeps_half_the_dry_sound_on_time (first sample)", std::fabs(first - 0.5) < 1e-6, first);
        runRev("{\"decay\":2.2,\"mix\":100,\"predelay\":100}", L2, R2, in, in);
        const double before = peak(L2, 1, (size_t)(0.1 * SR)), after = peak(L2, (size_t)(0.1 * SR), (size_t)(0.2 * SR));
        check("reverb_pre_delay_holds_the_wet_sound_back (peak in the first 100 ms)", before < 1e-6 && after > 1e-3, before);
    }
    // Duck lowers the wet under a held tone; the light form is another, lighter sound
    {
        const Buf tone = sine(330, 3, 0.5);
        runRev("{\"decay\":2,\"mix\":100,\"duck\":100}", L, R, tone, tone); runRev("{\"decay\":2,\"mix\":100,\"duck\":0}", L2, R2, tone, tone);
        Buf w(L.size()), w2(L.size()); for (size_t i = 0; i < L.size(); i++) { w[i] = L[i] - 0.5f * tone[i]; w2[i] = L2[i] - 0.5f * tone[i]; }
        check("reverb_duck_lowers_the_wet_under_a_tone (dB)", db(rms(w, 1, 2)) - db(rms(w2, 1, 2)) < -6, db(rms(w, 1, 2)) - db(rms(w2, 1, 2)));
        const Buf in = impulse(4); runRev("{\"decay\":2.2,\"mix\":100}", L, R, in, in); runRev("{\"decay\":2.2,\"mix\":100,\"_sq\":\"eco\"}", L2, R2, in, in);
        L[0] -= 0.5f; L2[0] -= 0.5f;
        check("reverb_light_form_is_as_loud (dB in the mids)", L != L2 && std::fabs(db10(energy(band(L2, 1000)) / energy(band(L, 1000)))) < 1.5, db10(energy(band(L2, 1000)) / energy(band(L, 1000))));
    }
    // every knob jumps while a tone plays, and the quality switches: no click (the jolt against the same moment
    // untouched and with the new value from the start)
    {
        const Buf tone = sine(330, 2, 0.5);
        const std::string a = "{\"mix\":50,\"decay\":2.2,\"damp\":6000,\"lowcut\":120,\"predelay\":0,\"duck\":0,\"gain\":0,\"_sq\":\"\"}";
        const char* moves[][2] = {{"decay", "8"}, {"decay", "0.3"}, {"damp", "1200"}, {"lowcut", "900"}, {"mix", "100"}, {"predelay", "250"}, {"duck", "90"}, {"_sq", "\"eco\""}};
        for (auto& mv : moves) {
            std::string bj = a; const std::string key = std::string("\"") + mv[0] + "\":";
            const size_t pos = bj.find(key) + key.size(), end = bj.find_first_of(",}", pos); bj.replace(pos, end - pos, mv[1]);
            runRev(a, L, R, tone, tone, {128}, [&](Rev& d, size_t i) { if (i == 9600) d.set(jv(bj)); });
            Buf ref, was; runRev(a, ref, R2, tone, tone); runRev(bj, was, R2, tone, tone);
            const double w = jolt(L, 9600, 9600 + 9600), base = std::max(jolt(ref, 9600, 9600 + 9600), jolt(was, 9600, 9600 + 9600));
            check(std::string("reverb_") + mv[0] + "_to_" + (mv[1][0] == '"' ? "eco" : mv[1]) + "_without_a_click (jolt against untouched)", finite(L) && w < 3 * base + 1e-4, w / std::max(base, 1e-9));
        }
    }
    // it sleeps; blocks of any size; two runs give the same bits
    {
        const Buf in = noise(6, 0.3, 0.3, 3);
        runRev("{\"decay\":0.5,\"mix\":100}", L, R, in, in);
        check("reverb_sleeps_after_the_tail (last half second exactly 0)", peak(L, L.size() - 24000) == 0 && peak(L) > 0.01, peak(L, L.size() - 24000));
        const char* full = "{\"decay\":1.4,\"mix\":60,\"duck\":30,\"predelay\":40}";
        runRev(full, L, R, in, in, {32}); runRev(full, L2, R2, in, in, {1, 7, 64, 129, 300, 2, 513});
        double d = 0; for (size_t i = 0; i < L.size(); i++) d = std::max(d, (double)std::fabs(L[i] - L2[i]) + std::fabs(R[i] - R2[i]));
        check("reverb_blocks_of_any_size_same_sound (max diff)", d < 1e-6, d);
        runRev(full, L2, R2, in, in, {32});
        check("reverb_two_runs_bit_identical", L == L2 && R == R2, 0);
    }
}

int main() {
    ringChecks();
    reverbChecks();
    printf("alringcheck: %d of %d passed\n", total - fails, total);
    return fails ? 1 : 0;
}
