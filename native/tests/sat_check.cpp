// for: task NB FX
// Saturate and the Drive (dev_sat.h, task NB FX run 43): every preset of the page (Saturate's ten and the Drive's twenty, with
// each of the ten models) on a chord is finite, not silent, at a sane level and changes the sound; Mix 0 is the dry sound;
// the three bands add back flat (every drive 0, Soft model, small signal: the sum is the input, in level); the Drive knob
// raises the overtones; Bias adds even overtones; Tone darkens; Hi-Fi on and off both work; knobs turned while the chord
// plays make no click (drive, model, bias, tone, splits, mix, output); blocks of 32 and 512 give the same bits; two runs
// give the same bits; a 4x over-full-scale input stays bounded. Run under ASan+UBSan too.
// Task SE3: the tabled antiderivative is exact to 1e-9; the Drive keeps a quiet 15 kHz tone at the level of a 1 kHz one
// (ADAA's fall at the top taken back); the Drum Bus and the Glue's soft clip fold back far less at 2x and at 4x, keep
// their level, stay in step with the dry side, and the Glue's clip switch does not click.
//   build/alsatcheck
#include "../engine/core/dev_sat.h"
#include "../engine/core/dev_gdb.h"   // task SE3: the Drum Bus and the Glue share the curve tables and the 2x / 4x path
#include "../engine/core/dev_md.h"    // task SE3: the Clipper's linear-phase stages, summed another way
#include "../engine/core/json_value.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>

using namespace al;
static const double SR = 48000;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-78s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
template <class D>
static void run(const std::string& init, std::vector<float>& oL, std::vector<float>& oR, const std::vector<float>& in, int block,
                std::function<void(D&, size_t)> hook = nullptr) {
    RenderContext c; c.sampleRate = SR; c.bpm = 120; D d(c); d.set(jv(init));
    oL.assign(in.size(), 0); oR.assign(in.size(), 0);
    int w = 0;
    for (size_t i = 0; i < in.size(); i += block) {
        if (hook) hook(d, i);
        c.currentFrame = (double)i;
        const int m = (int)std::min<size_t>(block, in.size() - i);
        d.process(&in[i], &in[i], &oL[i], &oR[i], m);
        if ((++w & 15) == 0) d.flushTiny();
    }
}
static bool finite(const std::vector<float>& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static double rms(const std::vector<float>& x, size_t a = 0, size_t b = 0) { if (!b) b = x.size(); double s = 0; for (size_t i = a; i < b; i++) s += (double)x[i] * x[i]; return std::sqrt(s / std::max<size_t>(1, b - a)); }
static double peak(const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max(p, (double)std::fabs(v)); return p; }
static double db(double v) { return 20 * std::log10(std::max(v, 1e-12)); }
static double maxStep(const std::vector<float>& x, size_t a, size_t b) { double m = 0; for (size_t i = a + 1; i < b; i++) m = std::max(m, (double)std::fabs(x[i] - x[i - 1])); return m; }
static double diffSum(const std::vector<float>& a, const std::vector<float>& b) { double s = 0; for (size_t i = 0; i < a.size(); i++) s += std::fabs(a[i] - b[i]); return s; }
static std::vector<float> chord(double secs, double amp = .2) {
    std::vector<float> t((size_t)(secs * SR));
    for (size_t i = 0; i < t.size(); i++) { const double e = std::min(1.0, i / (0.01 * SR)); t[i] = (float)(e * amp * (std::sin(2 * M_PI * 110 * i / SR) + std::sin(2 * M_PI * 277 * i / SR) + std::sin(2 * M_PI * 1330 * i / SR))); }
    return t;
}
static std::vector<float> sine(double hz, double secs, double amp) {
    std::vector<float> t((size_t)(secs * SR)); for (size_t i = 0; i < t.size(); i++) t[i] = (float)(amp * std::sin(2 * M_PI * hz * i / SR)); return t;
}
// the level of one harmonic (Goertzel) over [a, b)
static double harm(const std::vector<float>& x, double hz, size_t a, size_t b) {
    const double w = 2 * M_PI * hz / SR, cw = 2 * std::cos(w); double s1 = 0, s2 = 0;
    for (size_t i = a; i < b; i++) { const double s = x[i] + cw * s1 - s2; s2 = s1; s1 = s; }
    return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - cw * s1 * s2)) / ((b - a) / 2.0);
}
static std::string SP(const std::string& o) {   // sndSatP: the page's defaults, then the preset's own values
    return "{\"m1\":\"tube\",\"m2\":\"tube\",\"m3\":\"tube\",\"x1\":150,\"x2\":2500,\"d1\":20,\"d2\":20,\"d3\":20,\"l1\":0,\"l2\":0,\"l3\":0,\"bias\":0,\"tone\":20000,\"mix\":100,\"out\":0,\"_sq\":\"clean\"" + (o.empty() ? "" : "," + o) + "}";
}

int main() {
    const std::vector<std::pair<const char*, std::string>> SAT = {
        {"Warm tube", ""}, {"Tape glue", "\"m1\":\"tape\",\"m2\":\"tape\",\"m3\":\"tape\",\"d1\":25,\"d2\":18,\"d3\":10,\"tone\":12000,\"mix\":70"},
        {"Bass weight", "\"m1\":\"tube\",\"m2\":\"soft\",\"m3\":\"soft\",\"d1\":35,\"d2\":10,\"d3\":0,\"mix\":80"}, {"Gentle master", "\"m1\":\"soft\",\"m2\":\"soft\",\"m3\":\"soft\",\"d1\":8,\"d2\":8,\"d3\":8,\"mix\":60"},
        {"Crunch", "\"m1\":\"tube\",\"m2\":\"fuzz\",\"m3\":\"clip\",\"d1\":20,\"d2\":45,\"d3\":30,\"mix\":90"},
        {"Psy bite", "\"m1\":\"soft\",\"m2\":\"diode\",\"m3\":\"fold\",\"d1\":15,\"d2\":50,\"d3\":20,\"l3\":-6,\"bias\":20,\"mix\":85"},
        {"Fold highs", "\"m1\":\"tube\",\"m2\":\"tube\",\"m3\":\"fold\",\"d1\":15,\"d2\":15,\"d3\":60,\"l3\":-8,\"mix\":70"},
        {"Octave grit", "\"m1\":\"tube\",\"m2\":\"rectify\",\"m3\":\"tube\",\"d1\":10,\"d2\":35,\"d3\":10,\"mix\":60"},
        {"Even harmonics", "\"m1\":\"diode\",\"m2\":\"diode\",\"m3\":\"diode\",\"d1\":25,\"d2\":25,\"d3\":25,\"bias\":40,\"mix\":80"},
        {"Dark fuzz", "\"m1\":\"fuzz\",\"m2\":\"fuzz\",\"m3\":\"fuzz\",\"d1\":40,\"d2\":40,\"d3\":40,\"tone\":3500,\"mix\":100"},
        {"Sine bloom", "\"m1\":\"sine\",\"m2\":\"sine\",\"m3\":\"sine\",\"d1\":45,\"d2\":45,\"d3\":45,\"mix\":70"}};
    std::vector<float> L, R, L2, R2;
    const auto in = chord(1.5);
    const size_t a0 = (size_t)(.1 * SR);
    const double inDb = db(rms(in, a0));
    for (int hq = 1; hq >= 0; hq--)
        for (auto& pr : SAT) {
            std::string s = SP(pr.second); if (!hq) s = s.substr(0, s.size() - 1) + ",\"_sq\":\"classic\"}";
            run<sat::Saturate>(s, L, R, in, 128);
            const double lv = db(rms(L, a0)) - inDb;
            check(std::string("sat_preset_") + pr.first + (hq ? "_hifi" : "_classic") + "_works (level dB vs dry)",
                  finite(L) && finite(R) && rms(L) > 1e-3 && lv > -12 && lv < 15 && peak(L) < 2.5 && diffSum(L, in) > 5, lv);
        }
    // the Drive: twenty presets x the ten models (the model is new, a preset keeps the project's)
    const int DR[20][2] = {{15, 100}, {25, 100}, {8, 100}, {18, 50}, {22, 70}, {30, 60}, {35, 80}, {40, 60}, {45, 45}, {50, 100}, {55, 70}, {60, 100}, {65, 35}, {70, 90}, {75, 30}, {80, 100}, {85, 100}, {90, 75}, {95, 60}, {100, 100}};
    const char* MO[10] = {"tube", "tape", "soft", "rational", "fuzz", "diode", "sine", "clip", "fold", "rectify"};
    int good = 0, all = 0; double worst = 0;
    for (auto& d : DR) for (const char* mo : MO) for (int hq = 0; hq < 2; hq++) {
        char b[200]; snprintf(b, sizeof b, "{\"drive\":%d,\"mix\":%d,\"mode\":\"%s\",\"tone\":20000,\"bias\":0%s}", d[0], d[1], mo, hq ? ",\"_sq\":\"clean\"" : "");
        run<sat::Drive>(b, L, R, in, 128);
        const double lv = db(rms(L, a0)) - inDb; all++;
        const bool ok = finite(L) && rms(L) > 1e-3 && lv > -24 && lv < 15 && peak(L) < 2.5 && diffSum(L, in) > 1;
        if (ok) good++; else { worst = lv; printf("     drive %d mix %d %s hq %d: level %.2f dB peak %.3f\n", d[0], d[1], mo, hq, lv, peak(L)); }
    }
    check("drive_20_presets_x_10_models_x_hifi_work (good of all)", good == all, good);
    (void)worst;
    // the old Drive projects (no mode): Rational, as before
    run<sat::Drive>("{\"drive\":30,\"mix\":100}", L, R, in, 128); run<sat::Drive>("{\"drive\":30,\"mix\":100,\"mode\":\"rational\"}", L2, R2, in, 128);
    check("drive_without_a_model_is_rational", L == L2, 0);
    // Mix 0: the dry sound (Hi-Fi off: untouched; Hi-Fi on: through the halfband pair, same level)
    run<sat::Saturate>(SP("\"mix\":0,\"_sq\":\"classic\",\"x1\":40,\"x2\":12000"), L, R, in, 128);
    { const double d = db(rms(L, a0)) - inDb; check("sat_mix_0_classic_is_the_dry_sound_through_the_crossover (level dB)", std::fabs(d) < .5 && finite(L), d); }
    // (task SE1: the standard is 2x, so at Mix 0 the dry sound runs through the halfband pair as with Hi-Fi: same level;
    //  with light devices, p._sq 'classic', it is the input itself)
    run<sat::Drive>("{\"drive\":80,\"mix\":0,\"_sq\":\"classic\"}", L, R, in, 128);
    { double e = 0; for (size_t i = 0; i < in.size(); i++) e = std::max(e, (double)std::fabs(L[i] - in[i])); check("drive_mix_0_light_is_the_input (max diff)", e < 1e-6, e); }
    run<sat::Drive>("{\"drive\":80,\"mix\":0}", L, R, in, 128);
    { const double d = db(rms(L, a0)) - inDb; check("drive_mix_0_is_the_dry_sound_at_the_same_level (dB)", std::fabs(d) < .05 && finite(L), d); }
    // the bands add back flat: Soft at drive 0 on a quiet input is nearly linear
    const auto q = chord(1, .01);
    run<sat::Saturate>(SP("\"m1\":\"soft\",\"m2\":\"soft\",\"m3\":\"soft\",\"d1\":0,\"d2\":0,\"d3\":0"), L, R, q, 128);
    { const double d = db(rms(L, a0)) - db(rms(q, a0)); check("three_bands_add_back_flat_in_level (dB)", std::fabs(d) < .5, d); }
    // the Drive knob raises the 3rd harmonic of a 200 Hz sine (Tube is odd: no 2nd); Bias adds the 2nd
    const auto s2 = sine(200, 1, .5);
    run<sat::Drive>("{\"drive\":0,\"mix\":100,\"mode\":\"tube\"}", L, R, s2, 128); const double h3a = harm(L, 600, a0, s2.size()) / harm(L, 200, a0, s2.size());
    run<sat::Drive>("{\"drive\":60,\"mix\":100,\"mode\":\"tube\"}", L, R, s2, 128); const double h3b = harm(L, 600, a0, s2.size()) / harm(L, 200, a0, s2.size());
    check("drive_knob_raises_the_3rd_harmonic (dB, 60% vs 0%)", db(h3b) - db(h3a) > 15, db(h3b) - db(h3a));
    const double h2a = harm(L, 400, a0, s2.size()) / harm(L, 200, a0, s2.size());
    run<sat::Drive>("{\"drive\":60,\"mix\":100,\"mode\":\"tube\",\"bias\":50}", L, R, s2, 128); const double h2b = harm(L, 400, a0, s2.size()) / harm(L, 200, a0, s2.size());
    check("bias_adds_the_2nd_harmonic (dB, bias 50 vs 0)", db(h2b) - db(h2a) > 20, db(h2b) - db(h2a));
    { double m = 0; for (size_t i = a0; i < L.size(); i++) m += L[i]; m /= (L.size() - a0); check("bias_is_dc_blocked (mean)", std::fabs(m) < 2e-3, m); }
    // Tone darkens: a 4 kHz partial at tone 1 kHz
    const auto s4 = sine(4000, 1, .3);
    run<sat::Drive>("{\"drive\":20,\"mix\":100,\"mode\":\"tube\"}", L, R, s4, 128); run<sat::Drive>("{\"drive\":20,\"mix\":100,\"mode\":\"tube\",\"tone\":1000}", L2, R2, s4, 128);
    check("tone_1kHz_darkens_a_4kHz_sine (dB)", db(rms(L2, a0)) - db(rms(L, a0)) < -9, db(rms(L2, a0)) - db(rms(L, a0)));
    // Less fold-back for a hard Clip on a 7 kHz sine (task SE1). The standard is 2x: the 5th harmonic (35 kHz) folds to
    // 13 kHz at the sample rate (light devices, p._sq 'classic') and is filtered away at 2x. High quality is 4x: the 11th
    // (77 kHz) still folds to 19 kHz at 2x and no longer at 4x.
    const auto s7 = sine(7000, 1, .8);
    std::vector<float> L3, R3;
    run<sat::Drive>("{\"drive\":80,\"mix\":100,\"mode\":\"clip\",\"_sq\":\"classic\"}", L3, R3, s7, 128);
    run<sat::Drive>("{\"drive\":80,\"mix\":100,\"mode\":\"clip\"}", L, R, s7, 128); run<sat::Drive>("{\"drive\":80,\"mix\":100,\"mode\":\"clip\",\"_sq\":\"clean\"}", L2, R2, s7, 128);
    { const double a1 = harm(L3, 13000, a0, s7.size()), a2 = harm(L, 13000, a0, s7.size());
      check("the_standard_2x_cuts_the_alias_at_13kHz_of_a_clipped_7kHz_sine (dB vs light)", db(a2) - db(a1) < -20, db(a2) - db(a1)); }
    { const double a1 = harm(L, 19000, a0, s7.size()), a2 = harm(L2, 19000, a0, s7.size());
      check("high_quality_4x_cuts_the_alias_at_19kHz_of_a_clipped_7kHz_sine (dB vs the standard)", db(a2) - db(a1) < -10, db(a2) - db(a1)); }
    { const double f1 = harm(L3, 7000, a0, s7.size()), f2 = harm(L, 7000, a0, s7.size()), f3 = harm(L2, 7000, a0, s7.size());
      check("light_standard_and_high_quality_keep_the_level_of_the_tone (dB apart)", std::fabs(db(f2) - db(f1)) < .5 && std::fabs(db(f3) - db(f1)) < .5, std::max(std::fabs(db(f2) - db(f1)), std::fabs(db(f3) - db(f1)))); }
    // knobs turned while the chord plays: no click
    const std::string base = SP("\"m1\":\"tube\",\"m2\":\"tube\",\"m3\":\"tube\",\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":80");
    run<sat::Saturate>(base, L2, R2, in, 128);
    const double ref = maxStep(L2, a0, in.size());
    const char* turns[] = {"\"d1\":30,\"d2\":90,\"d3\":30,\"mix\":80", "\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":80,\"m2\":\"fold\"", "\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":80,\"bias\":80",
                           "\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":80,\"tone\":800", "\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":80,\"x1\":600,\"x2\":900", "\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":0",
                           "\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":80,\"out\":12", "\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":80,\"l2\":-24", "\"d1\":30,\"d2\":30,\"d3\":30,\"mix\":80,\"_sq\":\"clean\""};
    for (const char* t : turns) {
        const std::string to = SP(t);
        run<sat::Saturate>(base, L, R, in, 128, [&](sat::Saturate& d, size_t i) { if (i == 40064) d.set(jv(to)); });
        const double m = maxStep(L, 40064, 40064 + 4800);
        run<sat::Saturate>(to, L2, R2, in, 128);   // the biggest step of the new setting on its own: a new sound may be sharper
        const double r = std::max(ref, maxStep(L2, a0, in.size()));
        check(std::string("turned_while_playing_no_click {") + t + "} (step vs the bigger of before and after)", finite(L) && m < 1.3 * r + 1e-3, m / r);
    }
    run<sat::Drive>("{\"drive\":40,\"mix\":100,\"mode\":\"tube\"}", L2, R2, in, 128);
    const double rd = maxStep(L2, a0, in.size());
    run<sat::Drive>("{\"drive\":40,\"mix\":100,\"mode\":\"tube\"}", L, R, in, 128, [&](sat::Drive& d, size_t i) { if (i == 40064) d.set(jv("{\"drive\":100,\"mix\":100,\"mode\":\"clip\"}")); });
    check("drive_turned_40_to_100_and_model_switched_while_playing_no_click (step vs none)", maxStep(L, 40064, 44864) < 1.8 * rd, maxStep(L, 40064, 44864) / rd);
    // blocks, runs
    const std::string cr = SP(SAT[5].second);
    run<sat::Saturate>(cr, L, R, in, 32); run<sat::Saturate>(cr, L2, R2, in, 512);
    { double e = 0; for (size_t i = 0; i < L.size(); i++) e = std::max(e, (double)std::fabs(L[i] - L2[i])); check("blocks_of_32_and_512_agree (max diff)", e < 1e-6, e); }
    run<sat::Saturate>(cr, L2, R2, in, 32);
    check("two_runs_give_the_same_bits", L == L2 && R == R2, 0);
    // 4x over full scale, every model, Hi-Fi on: bounded
    const auto hot = chord(1, 1.3);
    double pk = 0; bool fin = true;
    for (const char* mo : MO) { char b[200]; snprintf(b, sizeof b, "{\"drive\":100,\"mix\":100,\"mode\":\"%s\",\"bias\":100,\"_sq\":\"clean\"}", mo); run<sat::Drive>(b, L, R, hot, 128); pk = std::max(pk, peak(L)); fin = fin && finite(L); }
    check("hot_input_every_model_bias_100_stays_bounded (peak)", fin && pk < 4, pk);
    // ---- task SE3 ----
    // the tabled antiderivative against the closed form (log cosh), and against the curve's own slope for the hard shape
    { const dsp::AdCurve& c0 = gdb::curve(0); const dsp::AdCurve& c2 = gdb::curve(2); double e0 = 0, e2 = 0;
      for (int i = 0; i <= 40000; i++) {
          const double u = -10 + i * 0.0005;
          const double ex = std::fabs(u) <= 8 ? sat::lc(u) : sat::lc(8) + std::tanh(8.0) * (std::fabs(u) - 8);
          e0 = std::max(e0, std::fabs(c0.ad(u) - ex));
          const double h = 1e-3, sl = (c2.ad(u + h) - c2.ad(u - h)) / (2 * h), mid = std::fabs(u) < 8 - h ? gdb::shp(2, u) : sl;
          e2 = std::max(e2, std::fabs(sl - mid));
      }
      check("curve_table_tanh_antiderivative_matches_log_cosh (max error)", e0 < 1e-9, e0);
      check("curve_table_hard_shape_slope_is_the_curve (max error, centred difference)", e2 < 1e-5, e2); }
    // a quiet tone keeps its level up to the top: 15 kHz against 1 kHz through the Drive (was -1.06 dB at 2x, -0.26 at 4x)
    for (int hq = 0; hq < 2; hq++) {
        const auto lo = sine(1000, 1, .003), hi = sine(15000, 1, .003);
        const std::string st = std::string("{\"drive\":30,\"mix\":100,\"mode\":\"tube\"") + (hq ? ",\"_sq\":\"clean\"}" : "}");
        run<sat::Drive>(st, L, R, lo, 128); run<sat::Drive>(st, L2, R2, hi, 128);
        const double d = db(harm(L2, 15000, a0, hi.size())) - db(harm(L, 1000, a0, lo.size()));
        check(std::string("drive_keeps_a_quiet_15kHz_tone_at_the_level_of_1kHz") + (hq ? "_high_quality" : "_standard") + " (dB)", std::fabs(d) < .15, d);
    }
    { const auto lo = sine(1000, 1, .003), hi = sine(15000, 1, .003);
      const std::string st = SP("\"m1\":\"tube\",\"m2\":\"tube\",\"m3\":\"tube\",\"d1\":20,\"d2\":20,\"d3\":20,\"_sq\":\"\"");
      run<sat::Saturate>(st, L, R, lo, 128); run<sat::Saturate>(st, L2, R2, hi, 128);
      const double d = db(harm(L2, 15000, a0, hi.size())) - db(harm(L, 1000, a0, lo.size()));
      check("saturate_three_bands_keeps_a_quiet_15kHz_tone_at_the_level_of_1kHz (dB)", std::fabs(d) < .3, d); }
    // the Drum Bus: a hard shape with crunch on a 7 kHz sine; the 5th harmonic folds to 13 kHz at the sample rate
    { const char* Q[3] = {",\"_sq\":\"classic\"}", "}", ",\"_sq\":\"clean\"}"}; double al[3], fu[3]; bool fin = true;
      for (int k = 0; k < 3; k++) {
          run<gdb::Bus>(std::string("{\"drive\":70,\"crunch\":50,\"shape\":\"hard\",\"mix\":100") + Q[k], L, R, s7, 128);
          al[k] = harm(L, 13000, a0, s7.size()); fu[k] = harm(L, 7000, a0, s7.size()); fin = fin && finite(L) && finite(R);
      }
      check("drum_bus_standard_cuts_the_alias_at_13kHz_of_a_7kHz_sine (dB vs light)", fin && db(al[1]) - db(al[0]) < -20, db(al[1]) - db(al[0]));
      check("drum_bus_high_quality_is_no_worse_than_the_standard (dB)", db(al[2]) - db(al[1]) < 3, db(al[2]) - db(al[1]));
      check("drum_bus_light_standard_and_high_quality_keep_the_level (dB apart)", std::fabs(db(fu[1]) - db(fu[0])) < .5 && std::fabs(db(fu[2]) - db(fu[0])) < .5, std::max(std::fabs(db(fu[1]) - db(fu[0])), std::fabs(db(fu[2]) - db(fu[0])))); }
    for (int sh = 0; sh < 3; sh++) {   // every shape on the chord: the level of the standard is the light form's
        const char* SH[3] = {"soft", "medium", "hard"};
        const std::string b0 = std::string("{\"drive\":45,\"crunch\":30,\"shape\":\"") + SH[sh] + "\",\"mix\":100";
        run<gdb::Bus>(b0 + ",\"_sq\":\"classic\"}", L, R, in, 128); run<gdb::Bus>(b0 + "}", L2, R2, in, 128);
        const double d = db(rms(L2, a0)) - db(rms(L, a0));
        check(std::string("drum_bus_") + SH[sh] + "_standard_has_the_light_form's_level (dB)", finite(L2) && std::fabs(d) < .3 && rms(L2) > 1e-3, d);
    }
    { // Dry/wet at 50 % on a quiet 15 kHz tone: the dry side is in step with the filters (out of step it would dip)
      const auto lo = sine(1000, 1, .003), hi = sine(15000, 1, .003);
      run<gdb::Bus>("{\"drive\":20,\"mix\":50}", L, R, lo, 128); run<gdb::Bus>("{\"drive\":20,\"mix\":50}", L2, R2, hi, 128);
      const double d = db(harm(L2, 15000, a0, hi.size())) - db(harm(L, 1000, a0, lo.size()));
      check("drum_bus_half_wet_keeps_a_quiet_15kHz_tone_at_the_level_of_1kHz (dB)", std::fabs(d) < .1, d);
      run<gdb::Bus>("{\"drive\":60,\"crunch\":40,\"shape\":\"medium\",\"mix\":70}", L, R, in, 32); run<gdb::Bus>("{\"drive\":60,\"crunch\":40,\"shape\":\"medium\",\"mix\":70}", L2, R2, in, 512);
      double e = 0; for (size_t i = 0; i < L.size(); i++) e = std::max(e, (double)std::fabs(L[i] - L2[i]));
      check("drum_bus_blocks_of_32_and_512_agree (max diff)", e < 1e-4, e);
      const auto hot2 = chord(1, 1.3);
      run<gdb::Bus>("{\"drive\":100,\"crunch\":100,\"shape\":\"hard\",\"mix\":100,\"_sq\":\"clean\"}", L, R, hot2, 128);
      check("drum_bus_hot_input_stays_bounded (peak)", finite(L) && peak(L) < 4, peak(L)); }
    // the Glue's soft clip: the alias of a clipped 7 kHz sine, the level, and the switch while the chord plays
    { const std::string g0 = "{\"thr\":0,\"makeup\":6,\"clip\":true,\"ratio\":2";
      run<gdb::Glue>(g0 + ",\"_sq\":\"classic\"}", L3, R3, s7, 128); run<gdb::Glue>(g0 + "}", L, R, s7, 128);
      const double a1 = harm(L3, 13000, a0, s7.size()), a2 = harm(L, 13000, a0, s7.size()), f1 = harm(L3, 7000, a0, s7.size()), f2 = harm(L, 7000, a0, s7.size());
      check("glue_soft_clip_standard_cuts_the_alias_at_13kHz (dB vs light)", db(a2) - db(a1) < -20, db(a2) - db(a1));
      check("glue_soft_clip_standard_keeps_the_level (dB)", std::fabs(db(f2) - db(f1)) < .3, db(f2) - db(f1));
      const auto loud = chord(1.5, .35);
      const std::string on = "{\"thr\":0,\"makeup\":3,\"clip\":true}", off = "{\"thr\":0,\"makeup\":3,\"clip\":false}";
      run<gdb::Glue>(on, L, R, loud, 128); run<gdb::Glue>(off, L2, R2, loud, 128);
      const double r = std::max(maxStep(L, a0, loud.size()), maxStep(L2, a0, loud.size()));
      run<gdb::Glue>(off, L, R, loud, 128, [&](gdb::Glue& d, size_t i) { if (i == 40064) d.set(jv(on)); });
      const double m1 = maxStep(L, 40064, 44864);
      run<gdb::Glue>(on, L, R, loud, 128, [&](gdb::Glue& d, size_t i) { if (i == 40064) d.set(jv(off)); });
      const double m2 = maxStep(L, 40064, 44864);
      check("glue_soft_clip_switched_on_while_playing_no_click (step vs the bigger of on and off)", m1 < 1.2 * r + 1e-3, m1 / r);
      check("glue_soft_clip_switched_off_while_playing_no_click (step vs the bigger of on and off)", m2 < 1.2 * r + 1e-3, m2 / r);
      run<gdb::Glue>(off + std::string(""), L, R, in, 128); run<gdb::Glue>("{\"thr\":0,\"makeup\":3,\"clip\":false,\"_sq\":\"classic\"}", L2, R2, in, 128);
      check("glue_without_the_clip_is_the_same_at_every_quality", L == L2 && R == R2, 0); }
    // the Clipper's linear-phase stages (task SE3): the folded sums and the rest on silence against the plain sum of the
    // same taps, on bursts of noise with silence between; then the whole device on a quiet and on a loud chord
    { double eu = 0, ed = 0; int rested = 0, folded = 0;
      for (int st = 0; st < 3; st++) {
          md::ClStage s; s.init(st, true); folded += s.fold;
          std::vector<double> hu(256, 0.0), hd(256, 0.0);   // the test's own histories, newest last
          uint32_t z = 12345u + (uint32_t)st; auto rnd = [&]() { z = z * 1664525u + 1013904223u; return (double)(z >> 8) / (1 << 24) * 2 - 1; };
          for (int n = 0; n < 3000; n++) {
              const bool gap = (n / 250) & 1;
              const double x = rnd(), p0 = gap ? 0 : rnd(), q0 = gap ? 0 : rnd();
              double O[2]; s.up(x, O); hu.push_back(x);
              for (int f = 0; f < 2; f++) { double y = 0; for (auto& t : s.P[f]) y += t.first * hu[hu.size() - 1 - (size_t)t.second]; eu = std::max(eu, std::fabs(y - O[f])); }
              const double dn = s.down(p0, q0); hd.push_back(p0);
              double y = 0; for (auto& t : s.Dn) y += t.first * hd[hd.size() - 1 - (size_t)t.second];
              hd.push_back(q0);
              ed = std::max(ed, std::fabs(y - dn)); if (gap && dn == 0 && y == 0) rested++;
          }
      }
      check("clipper_stages_take_the_folded_sums (of 3)", folded == 3, folded);
      check("clipper_stage_up_equals_the_plain_sum (max diff)", eu < 1e-13, eu);
      check("clipper_stage_down_equals_the_plain_sum_through_bursts_and_silence (max diff)", ed < 1e-13, ed);
      check("clipper_stage_down_rests_on_silence (pairs)", rested > 1000, rested);
      const auto quiet = chord(1, .1), loud = chord(1, .5);
      for (const char* ph : {"lin", "min"}) {
          const std::string c0 = std::string("{\"gain\":0,\"ceil\":-1,\"knee\":0,\"os\":\"4x\",\"ph\":\"") + ph + "\",\"mix\":100,\"tp\":false";
          run<md::Clip>(c0 + "}", L, R, quiet, 128);
          check(std::string("clipper_4x_") + ph + "_leaves_a_quiet_chord_at_its_level (dB)", std::fabs(db(rms(L, a0, quiet.size())) - db(rms(quiet, a0, quiet.size()))) < .01, db(rms(L, a0, quiet.size())) - db(rms(quiet, a0, quiet.size())));
          run<md::Clip>(c0 + ",\"delta\":true}", L2, R2, quiet, 128);
          check(std::string("clipper_4x_") + ph + "_takes_nothing_off_a_quiet_chord (delta peak)", peak(L2) < 1e-9, peak(L2));
          run<md::Clip>(std::string("{\"gain\":12,\"ceil\":-1,\"knee\":0,\"os\":\"4x\",\"ph\":\"") + ph + "\",\"mix\":100,\"tp\":true}", L, R, loud, 128);
          check(std::string("clipper_4x_") + ph + "_holds_a_loud_chord_under_the_ceiling (peak)", finite(L) && peak(L) < 1.0 && peak(L) > .7, peak(L));
      } }
    printf("sat_check: %s %d/%d\n", fails ? "FAIL" : "PASS", total - fails, total);
    return fails ? 1 : 0;
}
