// for: task NB FX
// Clouds (dev_cld.h, task NB FX run 51, lane L's SND-19): every preset of the page (twelve) with Hi-Fi on and off on a chord is
// finite, not silent, at a sane level and changes the sound; Mix 0 is the dry sound; each knob changes the sound; Pitch +12
// moves a 220 Hz tone to 440 Hz; Freeze keeps a drone after the input stops, also when it
// was on before the first sound; unfrozen without feedback the cloud dies away and
// the device sleeps (exact zeros); knobs turned while the chord plays make no click; blocks of 32 and 512 give the same bits;
// two runs with the same device id give the same bits (playback = bounce), another id other grains; a 4x over-full-scale
// input with 95 % feedback stays bounded. Run under ASan+UBSan too.
//   build/alcldcheck
#include "../engine/core/dev_cld.h"
#include "../engine/core/json_value.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>

using namespace al;
static const double SR = 48000;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-78s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
static void run(const std::string& init, std::vector<float>& oL, std::vector<float>& oR, const std::vector<float>& in, int block,
                std::function<void(cld::Clouds&, size_t)> hook = nullptr) {
    RenderContext c; c.sampleRate = SR; cld::Clouds d(c); d.init(jv(init)); d.ready();
    oL.assign(in.size(), 0); oR.assign(in.size(), 0);
    for (size_t i = 0; i < in.size(); i += block) {
        if (hook) hook(d, i);
        const int m = (int)std::min<size_t>(block, in.size() - i);
        d.process(&in[i], &in[i], &oL[i], &oR[i], m);
    }
}
static bool finite(const std::vector<float>& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static double rms(const std::vector<float>& x, size_t a = 0, size_t b = 0) { if (!b) b = x.size(); double s = 0; for (size_t i = a; i < b; i++) s += (double)x[i] * x[i]; return std::sqrt(s / std::max<size_t>(1, b - a)); }
static double peak(const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max(p, (double)std::fabs(v)); return p; }
static double db(double v) { return 20 * std::log10(std::max(v, 1e-12)); }
static double maxStep(const std::vector<float>& x, size_t a, size_t b) { double m = 0; for (size_t i = a + 1; i < b; i++) m = std::max(m, (double)std::fabs(x[i] - x[i - 1])); return m; }
static double diffMax(const std::vector<float>& a, const std::vector<float>& b) { double s = 0; for (size_t i = 0; i < a.size(); i++) s = std::max(s, (double)std::fabs(a[i] - b[i])); return s; }
static std::vector<float> chord(double secs, double amp = .2, double until = 1e9) {
    std::vector<float> t((size_t)(secs * SR));
    for (size_t i = 0; i < t.size() && i < until * SR; i++) { const double e = std::min(1.0, i / (0.01 * SR)); t[i] = (float)(e * amp * (std::sin(2 * M_PI * 110 * i / SR) + std::sin(2 * M_PI * 277 * i / SR) + std::sin(2 * M_PI * 1330 * i / SR))); }
    return t;
}
static std::vector<float> sine(double hz, double secs, double amp) {
    std::vector<float> t((size_t)(secs * SR)); for (size_t i = 0; i < t.size(); i++) t[i] = (float)(amp * std::min(1.0, i / (0.01 * SR)) * std::sin(2 * M_PI * hz * i / SR)); return t;
}
static double harm(const std::vector<float>& x, double hz, size_t a, size_t b) {
    const double w = 2 * M_PI * hz / SR, cw = 2 * std::cos(w); double s1 = 0, s2 = 0;
    for (size_t i = a; i < b; i++) { const double s = x[i] + cw * s1 - s2; s2 = s1; s1 = s; }
    return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - cw * s1 * s2)) / ((b - a) / 2.0);
}
static std::string CP(const std::string& o) {   // sndCldP: the page's defaults, then the preset's own values
    return "{\"freeze\":0,\"pos\":400,\"size\":120,\"dens\":20,\"pitch\":0,\"scat\":30,\"pj\":0,\"rev\":0,\"smooth\":80,\"chaos\":50,\"spread\":70,\"fb\":20,\"mix\":50,\"out\":0,\"_sq\":\"clean\",\"_nbid\":\"fx7\"" + (o.empty() ? "" : "," + o) + "}";
}

int main() {
    const std::vector<std::pair<const char*, std::string>> PRE = {
        {"Soft cloud", ""}, {"Pad maker", "\"size\":300,\"dens\":30,\"scat\":50,\"smooth\":100,\"fb\":45,\"mix\":70"},
        {"Dust", "\"size\":25,\"dens\":60,\"scat\":70,\"chaos\":100,\"smooth\":50,\"mix\":40"},
        {"Tape smear", "\"pos\":150,\"size\":200,\"dens\":16,\"scat\":15,\"chaos\":20,\"pj\":5,\"fb\":35,\"mix\":55"},
        {"Shimmer up", "\"pitch\":12,\"size\":250,\"dens\":24,\"scat\":20,\"fb\":55,\"smooth\":100,\"mix\":45"},
        {"Octave down", "\"pitch\":-12,\"size\":220,\"dens\":20,\"scat\":10,\"chaos\":20,\"fb\":30,\"mix\":55"},
        {"Wobbly pitch", "\"pj\":30,\"size\":150,\"dens\":30,\"scat\":25,\"mix\":50"},
        {"Fifth cloud", "\"pitch\":7,\"size\":180,\"dens\":28,\"scat\":30,\"pj\":0,\"fb\":40,\"mix\":50"},
        {"Reverse wash", "\"rev\":100,\"pos\":900,\"size\":420,\"dens\":10,\"scat\":20,\"smooth\":100,\"fb\":50,\"mix\":60"},
        {"Stutter", "\"pos\":120,\"size\":60,\"dens\":8,\"scat\":0,\"chaos\":0,\"smooth\":30,\"spread\":0,\"fb\":0,\"mix\":60"},
        {"Frozen drone", "\"freeze\":1,\"pos\":300,\"size\":350,\"dens\":24,\"scat\":60,\"smooth\":100,\"fb\":0,\"mix\":100"},
        {"Rain room", "\"size\":15,\"dens\":80,\"scat\":80,\"chaos\":100,\"smooth\":60,\"spread\":100,\"fb\":25,\"mix\":45"}};
    std::vector<float> L, R, L2, R2;
    const auto in = chord(3);
    const size_t a0 = (size_t)(1.0 * SR);
    const double inDb = db(rms(in, a0));
    double worstRT = 1e9;
    for (int hq = 1; hq >= 0; hq--)
        for (auto& pr : PRE) {
            std::string s = CP(pr.second); s = s.substr(0, s.size() - 1) + (hq ? "}" : ",\"_sq\":\"eco\"}");
            const auto t0 = std::chrono::steady_clock::now();
            const bool fz = s.find("\"freeze\":1") != std::string::npos;   // Freeze holds what is in the ring: picked while sound plays
            if (fz) s.replace(s.find("\"freeze\":1"), 10, "\"freeze\":0");
            run(s, L, R, in, 128, [&](cld::Clouds& d, size_t i) { if (fz && i == 384 * 128) d.set(jv("{\"freeze\":1}")); });
            const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            worstRT = std::min(worstRT, 3.0 / std::max(secs, 1e-9));
            const double lv = db(rms(L, a0)) - inDb;
            check(std::string("clouds_preset_") + pr.first + (hq ? "_hifi" : "_eco") + "_works (level dB vs dry)",
                  finite(L) && finite(R) && rms(L, a0) > 1e-3 && lv > -14 && lv < 9 && peak(L) < 3 && diffMax(L, in) > .01, lv);
        }
    check("clouds_runs_faster_than_real_time (worst preset, times real time)", worstRT > 5, worstRT);
    run(CP("\"mix\":0"), L, R, in, 128);
    check("clouds_mix_0_is_the_dry_sound (max difference)", diffMax(L, in) < 1e-6, diffMax(L, in));
    // each knob changes the sound (wet only)
    run(CP("\"mix\":100"), L2, R2, in, 128);
    for (const char* k : {"\"pos\":1200", "\"size\":40", "\"dens\":70", "\"pitch\":5", "\"scat\":90", "\"pj\":60", "\"rev\":100", "\"smooth\":0", "\"chaos\":0", "\"spread\":0", "\"fb\":90", "\"out\":-6"}) {
        run(CP(std::string("\"mix\":100,") + k), L, R, in, 128);
        check(std::string("clouds_knob_changes_the_sound ") + k, diffMax(L, L2) > .01 || diffMax(R, R2) > .01, diffMax(L, L2));
    }
    // Pitch +12 on a 220 Hz tone: 440 Hz is louder than 220 Hz in the wet sound
    const auto s220 = sine(220, 2, .4);
    run(CP("\"mix\":100,\"pitch\":12,\"scat\":0,\"size\":200,\"dens\":30,\"fb\":0,\"spread\":0"), L, R, s220, 128);
    const double h1 = harm(L, 220, SR, 2 * SR), h2 = harm(L, 440, SR, 2 * SR);
    check("clouds_pitch_plus_12_moves_220Hz_to_440Hz (440 / 220 level)", h2 > 4 * h1, h2 / std::max(h1, 1e-12));
    // Freeze: the chord stops at 1 s; frozen at 0.8 s the drone goes on at 4 s; unfrozen without feedback it dies and sleeps
    const auto burst = chord(8, .2, 1.0);
    run(CP("\"mix\":100,\"fb\":0"), L, R, burst, 128, [](cld::Clouds& d, size_t i) { if (i == 300 * 128) d.set(jv("{\"freeze\":1}")); });
    check("clouds_freeze_keeps_a_drone_after_the_input_stops (rms at 4-5 s)", rms(L, 4 * SR, 5 * SR) > 1e-3, rms(L, 4 * SR, 5 * SR));
    {   // a preset with Freeze on at the start of a song: the empty ring takes in the first sound, then holds it
        const std::vector<float> wait = [] { std::vector<float> q((size_t)(.5 * SR), 0.f), t = chord(6, .2, 1.5); q.insert(q.end(), t.begin(), t.end()); return q; }();
        std::vector<float> A, B, C, D;
        const std::string frozen = CP("\"freeze\":1,\"pos\":300,\"size\":350,\"dens\":24,\"scat\":60,\"smooth\":100,\"fb\":0,\"mix\":100");
        run(frozen, A, B, wait, 512); run(frozen, C, D, wait, 32);
        check("clouds_frozen_from_the_start_holds_the_first_sound (rms at 5-6 s)", rms(A, 5 * SR, 6 * SR) > .02, rms(A, 5 * SR, 6 * SR));
        check("clouds_frozen_from_the_start_blocks_32_and_512_the_same", A == C && B == D, diffMax(A, C));
    }
    run(CP("\"mix\":100,\"fb\":0"), L, R, burst, 128);
    check("clouds_dies_away_without_feedback (rms at 4-5 s)", rms(L, 4 * SR, 5 * SR) < 1e-6, rms(L, 4 * SR, 5 * SR));
    bool zeros = true; for (size_t i = (size_t)(7.6 * SR); i < L.size(); i++) if (L[i] != 0 || R[i] != 0) zeros = false;
    check("clouds_sleeps_after_the_ring_is_silent (exact zeros at the end)", zeros, rms(L, (size_t)(7.6 * SR)));
    // knobs turned while the chord plays make no click: the largest step stays near the unturned run's
    run(CP(""), L2, R2, in, 128);
    const double ref = maxStep(L2, a0, in.size());
    for (const char* k : {"{\"pos\":1500}", "{\"size\":20}", "{\"pitch\":-12}", "{\"smooth\":0}", "{\"mix\":100}", "{\"fb\":90}", "{\"out\":12}", "{\"dens\":100}", "{\"spread\":100}", "{\"rev\":100}"}) {
        const std::string ks(k);
        run(CP(""), L, R, in, 128, [&](cld::Clouds& d, size_t i) { if (i == 560 * 128) d.set(jv(ks)); });
        const double st = maxStep(L, 560 * 128, 560 * 128 + (size_t)(.05 * SR));
        const double lim = ks == "{\"out\":12}" ? 4.5 * ref : ks == "{\"mix\":100}" ? 2 * ref : 1.6 * ref;
        check("clouds_no_click_when_turning " + ks + " (step vs unturned largest)", st < lim, st / std::max(ref, 1e-12));
    }
    // blocks of 32 and 512 give the same bits; same id = same grains; another id = other grains
    run(CP(""), L, R, in, 32); run(CP(""), L2, R2, in, 512);
    check("clouds_block_size_does_not_change_the_sound (max difference)", diffMax(L, L2) == 0 && diffMax(R, R2) == 0, diffMax(L, L2));
    run(CP(""), L2, R2, in, 128);
    check("clouds_same_id_same_grains (playback = bounce)", diffMax(L, L2) == 0, diffMax(L, L2));
    std::string other = CP(""); other.replace(other.find("\"fx7\""), 5, "\"fx8\"");
    run(other, L2, R2, in, 128);
    check("clouds_another_device_makes_other_grains", diffMax(L, L2) > .01, diffMax(L, L2));
    // a 4x over-full-scale chord with 95 % feedback stays bounded
    const auto hot = chord(3, 1.3);
    run(CP("\"fb\":95,\"mix\":100,\"dens\":100,\"size\":500"), L, R, hot, 128);
    check("clouds_hot_input_with_95_feedback_stays_bounded (peak)", finite(L) && finite(R) && peak(L) < 12, peak(L));
    printf("cld_check: %d of %d passed\n", total - fails, total);
    return fails ? 1 : 0;
}
