// The room built into Plant and FX (instruments/space.h): the Stage's ring in its light form, in place of the old
// eight lines (docs/space-room.md). What must hold: it begins when the old room did and is dense from there; it
// rings as long as the old one did in every band and is as loud (the numbers below were measured on the old room
// with this same program); the chorus doubling is the old one sample for sample; the Space knob scales the return and
// shuts the door at 0; it rests after its tail, wakes on the sample, and gives the same bits for any block size, on a
// second run and after a rest; the same room at 44.1 and 96 kHz; Plant and FX keep all of that and sleep when silent.
// Run under ASan+UBSan too. Prints one line per check.   build/space_check
#include "../instrument.h"
#ifdef SPACE_OLD      // the lab only: the old room through the same measurements (the reference numbers below)
#include "space_old.h"
#else
#include "../space.h"
#endif
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace al;
static const double SR = 48000, kPi = 3.141592653589793;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-84s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
typedef std::vector<float> Buf;
struct Rng { uint32_t s; explicit Rng(uint32_t seed) : s(seed) {} double uni() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; } };

static bool finite(const Buf& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static double energy(const Buf& x, size_t a = 0, size_t b = 0) { if (!b || b > x.size()) b = x.size(); double s = 0; for (size_t i = a; i < b; i++) s += (double)x[i] * x[i]; return s; }
static double peak(const Buf& x, size_t a = 0, size_t b = 0) { if (!b || b > x.size()) b = x.size(); double p = 0; for (size_t i = a; i < b; i++) p = std::max(p, (double)std::fabs(x[i])); return p; }
static double db10(double v) { return 10 * std::log10(std::max(v, 1e-30)); }
static double maxDiff(const Buf& a, const Buf& b) { double w = a.size() == b.size() ? 0 : 1e9; for (size_t i = 0; i < std::min(a.size(), b.size()); i++) w = std::max(w, (double)std::fabs(a[i] - b[i])); return w; }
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
// echo density (Abel and Huang): the share of samples outside one standard deviation, against a Gaussian's 0.3173
static double density(const Buf& x, size_t a, size_t b) {
    const double sd = std::sqrt(energy(x, a, b) / (b - a)); int n = 0; for (size_t i = a; i < b; i++) if (std::fabs(x[i]) > sd) n++;
    return sd > 0 ? (double)n / (b - a) / 0.3173 : 0;
}
static Buf noise(double secs, double onFor, double amp, uint32_t seed = 7, double sr = SR) {
    Buf t((size_t)(secs * sr)); Rng r(seed); for (size_t i = 0; i < std::min(t.size(), (size_t)(onFor * sr)); i++) t[i] = (float)((r.uni() * 2 - 1) * amp); return t;
}
// noise with music's slope: white through a 6 dB an octave low pass at 800 Hz
static Buf warmNoise(double secs, double onFor, double amp, uint32_t seed = 7, double sr = SR) {
    Buf t = noise(secs, onFor, amp, seed, sr); dsp::OnePole lp; lp.set(800, sr); for (float& v : t) v = (float)lp.tick(v); return t;
}
static Buf impulse(double secs, size_t at = 0, double sr = SR) { Buf t((size_t)(secs * sr)); t[at] = 1; return t; }

// the room alone: `in` on both sides, the Space knob at `ret` (per sample from retOf when given), in pieces of `blocks`
static bool gRinging = false;
static void runRoom(const Buf& in, Buf& oL, Buf& oR, double sr = SR, const std::vector<int>& blocks = {64}, double ret = 1, double (*retOf)(size_t) = nullptr) {
    oL.assign(in.size(), 0); oR.assign(in.size(), 0);
#ifdef SPACE_OLD
    instold::SpaceRoom room; room.prepare(sr);
    for (size_t i = 0; i < in.size(); i++) { double a = 0, b = 0; room.tick(in[i], in[i], retOf ? retOf(i) : ret, a, b); oL[i] = (float)a; oR[i] = (float)b; }
    gRinging = room.ringing(); (void)blocks;
#else
    inst::SpaceRoom room; room.prepare(sr); size_t k = 0; double s[inst::SpaceRoom::kChunk], r[inst::SpaceRoom::kChunk];
    for (size_t i = 0; i < in.size();) {
        const int m = (int)std::min<size_t>((size_t)std::min(blocks[k++ % blocks.size()], (int)inst::SpaceRoom::kChunk), in.size() - i);
        for (int t = 0; t < m; t++) { s[t] = in[i + t]; r[t] = retOf ? retOf(i + t) : ret; }
        room.process(s, r, &oL[i], &oR[i], m); i += (size_t)m;
    }
    gRinging = room.ringing();
#endif
}
// the doubling alone, worked out here: two drifting taps of the sound at half level, 12 and 17 ms, one each side, the
// drift starting with the first sample that is not silent
static void doubling(const Buf& x, Buf& dL, Buf& dR, double sr = SR) {
    dsp::DelayLine a, b; a.allocate((size_t)(.03 * sr) + 8); b.allocate((size_t)(.03 * sr) + 8); dsp::Lfo lfo; lfo.setRate(.35, sr); lfo.reset(0);
    dL.assign(x.size(), 0); dR.assign(x.size(), 0); size_t i = 0; while (i < x.size() && x[i] == 0) i++;
    for (; i < x.size(); i++) {
        a.push(x[i]); b.push(x[i]); const double lf = lfo.tick(dsp::Lfo::Sine) * .003 * sr;
        dL[i] = (float)(.5 * a.read(.012 * sr + lf)); dR[i] = (float)(.5 * b.read(.017 * sr - lf));
    }
}
// steady sound through the room, the doubling taken off: the ring's energy out over the sound's energy in, after 2 s (eL, eR: each side's)
static double ringOverIn(const Buf& x, double sr = SR, double* eL = nullptr, double* eR = nullptr, Buf* keepL = nullptr, Buf* keepR = nullptr) {
    Buf L, R, dL, dR; runRoom(x, L, R, sr); doubling(x, dL, dR, sr);
    for (size_t i = 0; i < L.size(); i++) { L[i] -= dL[i]; R[i] -= dR[i]; }
    const size_t a = (size_t)(2 * sr); const double l = energy(L, a), r = energy(R, a);
    if (eL) *eL = l;
    if (eR) *eR = r;
    if (keepL) *keepL = L;
    if (keepR) *keepR = R;
    return 0.5 * (l + r) / energy(x, a);
}
// the ring's part of an impulse answer: the doubling ends 20 ms after the impulse, the ring begins at 24
static Buf ringPart(const Buf& x, double sr = SR) { Buf y = x; for (size_t i = 0; i < std::min(y.size(), (size_t)(0.0215 * sr)); i++) y[i] = 0; return y; }

// What the old room (eight lines, Householder mix) gave through the measurements below, at 48 kHz
static const double kOldRing[6] = {1.44, 1.51, 1.45, 1.20, 0.82, 0.47};      // seconds at 250, 500, 1000, 2000, 4000, 8000 Hz
static const double kOldBand[5] = {-4.14, -3.52, -4.12, -5.19, -7.95};                      // dB out over in, noise in the bands at 250, 500, 1000, 2000, 4000 Hz, both sides
static const double kOldWarm = -4.93;                                       // dB out over in, noise with music's slope

static void roomChecks() {
    Buf L, R, L2, R2;
    // ---- the impulse answer: when it begins, how dense, how long it rings
    runRoom(impulse(5), L, R);
    const Buf rl = ringPart(L), rr = ringPart(R);
    size_t on = 0; while (on < rl.size() && std::fabs(rl[on]) < 1e-5 && std::fabs(rr[on]) < 1e-5) on++;
    check("room_begins_when_the_old_one_did (ms after the sound, old 24.0)", finite(L) && finite(R) && on / SR * 1000 > 23.9 && on / SR * 1000 < 27.5, on / SR * 1000);
    const double dn = 0.5 * (density(rl, on, on + (size_t)(.02 * SR)) + density(rr, on, on + (size_t)(.02 * SR)));
    check("room_dense_from_its_first_moment (echo density in its first 20 ms, 1 = a real room's, old 0.03)", dn > 0.7, dn);
    const double fs[6] = {250, 500, 1000, 2000, 4000, 8000};
    for (int i = 0; i < 6; i++) {
        const double t = 0.5 * (ringTime(rl, fs[i]) + ringTime(rr, fs[i]));
        check("room_rings_as_long_as_the_old_one_at_" + std::to_string((int)fs[i]) + "_Hz (seconds, old " + std::to_string(kOldRing[i]).substr(0, 4) + ")", std::fabs(t / kOldRing[i] - 1) < 0.07, t);
    }
    // ---- the doubling: two drifting taps of the dry sound at half level, 12 and 17 ms, one each side, as before
    {
        Buf dL, dR; doubling(impulse(5), dL, dR); double w = 0;
        for (size_t i = 0; i < (size_t)(0.0215 * SR); i++) w = std::max(w, std::max(std::fabs((double)dL[i] - L[i]), std::fabs((double)dR[i] - R[i])));
        check("doubling_is_the_old_one_sample_for_sample (largest difference in its 20 ms)", w == 0 && peak(dL) > 0.3, w);
    }
    // ---- loudness and tone: steady noise in a band, the ring's energy out over in (the doubling taken off), against the old room
    const double fb[5] = {250, 500, 1000, 2000, 4000};
    for (int i = 0; i < 5; i++) {
        const double g = db10(ringOverIn(band(noise(8, 8, .25, 11 + i), fb[i])));
        check("room_as_loud_as_the_old_one_at_" + std::to_string((int)fb[i]) + "_Hz (dB out over in, old " + std::to_string(kOldBand[i]).substr(0, 5) + ")", std::fabs(g - kOldBand[i]) < 1.0, g);
    }
    {
        double eL = 0, eR = 0; const double g = db10(ringOverIn(warmNoise(10, 10, .25), SR, &eL, &eR, &L, &R));
        check("room_as_loud_as_the_old_one_on_noise_with_music's_slope (dB out over in, old " + std::to_string(kOldWarm).substr(0, 5) + ")", std::fabs(g - kOldWarm) < 0.5, g);
        check("room_both_sides_alike (left against right, dB)", std::fabs(db10(eL / eR)) < 0.5, db10(eL / eR));
        double c = 0; for (size_t i = (size_t)(2 * SR); i < L.size(); i++) c += (double)L[i] * R[i];
        c /= std::sqrt(eL * eR);
        check("room_sides_do_not_cancel_in_mono (how alike left and right are, -1 to 1, old -0.2)", std::fabs(c) < 0.12, c);
        check("room_stays_in_bounds_on_loud_noise (peak, noise at 0.25)", finite(L) && peak(L) < 1 && peak(R) < 1, std::max(peak(L), peak(R)));
    }
    // ---- the Space knob: scales what comes back; at 0 nothing goes in
    {
        const Buf x = noise(3, 0.3, .5); runRoom(x, L, R, SR, {64}, 1); runRoom(x, L2, R2, SR, {64}, 0.5);
        double w = 0; for (size_t i = 0; i < L.size(); i++) w = std::max(w, std::max(std::fabs(0.5 * (double)L[i] - L2[i]), std::fabs(0.5 * (double)R[i] - R2[i])));
        check("space_knob_at_half_gives_half_the_room (largest difference)", w < 1e-9, w);
        runRoom(x, L, R, SR, {64}, 0);
        check("space_knob_at_0_is_silent_and_the_room_rests (peak)", peak(L) == 0 && peak(R) == 0 && !gRinging, peak(L));
        // opened after the sound: that sound never went in
        runRoom(x, L, R, SR, {64}, 0, [](size_t i) { return i < (size_t)(0.5 * SR) ? 0.0 : 1.0; });
        check("space_knob_opened_after_a_sound_lets_none_of_it_in (peak)", peak(L) == 0 && peak(R) == 0, peak(L));
        // opened under a held tone: the tone is let in softly (largest second difference against the steady tone's later on)
        const Buf held = [] { Buf t((size_t)(3 * SR)); for (size_t i = 0; i < t.size(); i++) t[i] = (float)(.4 * std::sin(2 * kPi * 1000 * i / SR)); return t; }();
        runRoom(held, L, R, SR, {64}, 0, [](size_t i) { const double s = i / SR; return s < 1 ? 0.0 : 1 - std::exp(-(s - 1) / .006); });
        double j0 = 0, j1 = 0;
        for (size_t i = (size_t)(1.0 * SR); i < (size_t)(1.2 * SR); i++) j0 = std::max(j0, std::max(std::fabs((double)L[i] - 2 * L[i - 1] + L[i - 2]), std::fabs((double)R[i] - 2 * R[i - 1] + R[i - 2])));
        for (size_t i = (size_t)(2.5 * SR); i < L.size(); i++) j1 = std::max(j1, std::max(std::fabs((double)L[i] - 2 * L[i - 1] + L[i - 2]), std::fabs((double)R[i] - 2 * R[i - 1] + R[i - 2])));
        check("space_knob_opened_under_a_held_tone_does_not_click (its sharpest moment against the steady tone's)", j0 < 1.5 * j1, j0 / j1);
        // a knob that glides while the room rings: no step in what comes back
        const Buf tone = [] { Buf t((size_t)(3 * SR)); for (size_t i = 0; i < t.size(); i++) t[i] = (float)(.4 * std::sin(2 * kPi * 220 * i / SR)); return t; }();
        runRoom(tone, L, R, SR, {64}, 0, [](size_t i) { const double s = i / SR; return s < 1 ? 1.0 : s < 1.05 ? 1 - (s - 1) / .05 * .9 : s < 2 ? 0.1 : std::min(1.0, 0.1 + (s - 2) / .05 * .9); });
        double j = 0; for (size_t i = (size_t)(.9 * SR); i < L.size(); i++) j = std::max(j, std::fabs((double)L[i] - 2 * L[i - 1] + L[i - 2]));
        check("space_knob_glides_without_a_click (largest second difference of a 220 Hz tone's room)", j < 0.004, j);
    }
    // ---- rest, waking, block sizes, runs
    {
        Buf x = noise(9, 0.4, .5, 5); for (size_t i = 0; i < (size_t)(0.4 * SR); i++) x[(size_t)(4.5 * SR) + i] = x[i];      // the same burst again at 4.5 s
        runRoom(x, L, R);
        const size_t h = (size_t)(4.5 * SR);
        check("room_rests_after_its_tail (peak from 4.0 to 4.5 s, exactly 0)", peak(L, (size_t)(4.0 * SR), h) == 0 && peak(R, (size_t)(4.0 * SR), h) == 0 && peak(L, 0, h) > 0.01, peak(L, (size_t)(4.0 * SR), h));
        double w = 0; for (size_t i = 0; i + h < L.size(); i++) w = std::max(w, std::max(std::fabs((double)L[i] - L[i + h]), std::fabs((double)R[i] - R[i + h])));
        check("room_second_sound_after_a_rest_is_the_first_again (largest difference)", w == 0, w);
        check("room_at_rest_at_the_end (not ringing)", !gRinging && peak(L, L.size() - 4800) == 0, 0);
        runRoom(x, L2, R2);
        check("room_two_runs_same_bits (largest difference)", maxDiff(L, L2) == 0 && maxDiff(R, R2) == 0, std::max(maxDiff(L, L2), maxDiff(R, R2)));
        double worst = 0;
        for (const std::vector<int>& bl : {std::vector<int>{1}, std::vector<int>{7}, std::vector<int>{37, 64, 3, 50, 1, 22}, std::vector<int>{63, 2, 64, 17}}) { runRoom(x, L2, R2, SR, bl); worst = std::max(worst, std::max(maxDiff(L, L2), maxDiff(R, R2))); }
        check("room_blocks_of_any_size_same_bits (largest difference, four ways of cutting)", worst == 0, worst);
        // a sound that comes 1037 samples later: the same answer, 1037 samples later
        Buf xs(x.size(), 0.f); for (size_t i = 0; i + 1037 < x.size(); i++) xs[i + 1037] = x[i];
        runRoom(xs, L2, R2, SR, {37, 64, 3, 50, 1, 22}); w = 0;
        for (size_t i = 0; i < h - 1037; i++) w = std::max(w, std::max(std::fabs((double)L[i] - L2[i + 1037]), std::fabs((double)R[i] - R2[i + 1037])));
        check("room_wakes_on_the_sample (a sound 1037 samples later: largest difference)", w == 0, w);
    }
    // ---- other sample rates: the same room
    for (double sr : {44100.0, 96000.0}) {
        runRoom(impulse(5, 0, sr), L, R, sr);
        const double t1 = ringTime(ringPart(L, sr), 1000, sr), t4 = ringTime(ringPart(L, sr), 4000, sr);
        check("room_at_" + std::to_string((int)sr) + "_rings_as_long_at_1_kHz (seconds, old 1.45)", std::fabs(t1 / kOldRing[2] - 1) < 0.08, t1);
        check("room_at_" + std::to_string((int)sr) + "_rings_as_long_at_4_kHz (seconds, old 0.82)", std::fabs(t4 / kOldRing[4] - 1) < 0.08, t4);
        const double g = db10(ringOverIn(warmNoise(8, 8, .25, 7, sr), sr));
        check("room_at_" + std::to_string((int)sr) + "_as_loud (dB out over in, noise with music's slope)", std::fabs(g - kOldWarm) < 0.7, g);
    }
}

#ifndef SPACE_OLD
// ---------------------------------------------------------------- Plant and FX
using namespace al::inst;
struct Note { long on, off; int p; };
static double gIdleNs = 0; static bool gSlept = false;
static void play(const std::string& key, const std::string& json, const std::vector<Note>& notes, double secs, int block, Buf& L, Buf& R, bool rest = true) {
    Instrument::restOn() = rest;
    auto I = makeInstrument(key); I->prepare(SR); JValue o; std::string e; parseJson(json, o, e); I->setJson(o);
    const long n = (long)(secs * SR); L.assign((size_t)n, 0); R.assign((size_t)n, 0); gSlept = false; double ns = 0; long cnt = 0;
    for (long pos = 0; pos < n; pos += block) {
        const int m = (int)std::min<long>(block, n - pos);
        for (const Note& x : notes) { if (x.on >= pos && x.on < pos + m) I->noteOn((int)(x.on - pos), x.p, .8, x.off - x.on); if (x.off >= pos && x.off < pos + m) I->noteOff((int)(x.off - pos), x.p); }
        I->songPos(pos, 0);
        const auto t = std::chrono::steady_clock::now(); I->process(&L[(size_t)pos], &R[(size_t)pos], m);
        if (pos > (long)(8.5 * SR) && pos < (long)(9.5 * SR)) { ns += std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count(); cnt += m; if (I->asleep()) gSlept = true; }
    }
    gIdleNs = cnt ? ns / cnt : 0; Instrument::restOn() = true;
}
static void instChecks() {
    const long at2 = (long)(10 * SR) + 37;
    const std::vector<Note> notes = {{100, 12100, 60}, {6000, 15000, 67}, {at2, at2 + 12000, 55}};
    struct Case { const char* key; const char* json; };
    for (const Case& c : {Case{"plant", "{\"space\":65,\"r\":0.4}"}, Case{"sfx", "{\"kind\":\"zap\",\"space\":60}"}, Case{"sfx", "{\"kind\":\"impact\",\"space\":90}"}}) {
        const std::string nm = std::string(c.key) + (std::strstr(c.json, "impact") ? "_impact" : "");
        Buf L, R, L2, R2, Ld, Rd;
        play(c.key, c.json, notes, 12, 128, L, R);
        check(nm + "_sounds_and_stays_finite (peak)", finite(L) && finite(R) && peak(L) > 0.01 && peak(L) < 4, peak(L));
        check(nm + "_sleeps_when_silent (asleep between 8.5 and 9.5 s; ns a sample there)", gSlept, gIdleNs);
        // the room is there: what the Space knob adds to the same notes
        std::string dry = c.json; dry.replace(dry.find("\"space\":"), 10, "\"space\":0");
        play(c.key, dry, notes, 12, 128, Ld, Rd);
        double wet = 0; for (size_t i = 0; i < L.size(); i++) wet += ((double)L[i] - Ld[i]) * ((double)L[i] - Ld[i]);
        check(nm + "_room_is_there (the room's part against the same notes with Space at 0, dB)", db10(wet / std::max(1e-30, energy(Ld))) > -20 && db10(wet / std::max(1e-30, energy(Ld))) < 6, db10(wet / std::max(1e-30, energy(Ld))));
        double worst = 0;
        for (int bl : {37, 512, 1}) { play(c.key, c.json, notes, 12, bl, L2, R2); worst = std::max(worst, std::max(maxDiff(L, L2), maxDiff(R, R2))); }
        check(nm + "_blocks_of_37_128_512_and_1_same_bits (largest difference)", worst == 0, worst);
        play(c.key, c.json, notes, 12, 128, L2, R2, false);
        check(nm + "_same_bits_whether_it_slept_or_not (largest difference)", maxDiff(L, L2) == 0 && maxDiff(R, R2) == 0, std::max(maxDiff(L, L2), maxDiff(R, R2)));
    }
}
#endif

int main() {
    roomChecks();
#ifndef SPACE_OLD
    instChecks();
#endif
    printf("%s: %d of %d checks pass\n", fails ? "FAIL" : "PASS", total - fails, total);
    return fails ? 1 : 0;
}
