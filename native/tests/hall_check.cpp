// for: task NB FX
// The Hall reverb (dev_hall.h, task NB FX run 40; rebuilt on the reverbs' ring, dsp/al_ring.h, docs/reverb-ring.md):
// Hall and Plate ring after a burst for about the set decay and stay finite; Freeze holds the tail, for a minute too;
// Shimmer and Duck change the sound, and a shimmering plate rings as long as its Decay says; Size, Decay, Mix,
// Pre-delay and the quality turned while a tone plays glide (no click), and a new Size does not bend the pitch of what
// rings; blocks of any size change nothing; a second note sounds like the first; the same at 96 kHz; two runs give the
// same bits; 30 s decay with shimmer 100 % on loud noise stays bounded. The ring itself: tests/ring_check.cpp.
// Run under ASan+UBSan too. Prints one line per check.   build/alhallcheck
#include "../engine/core/dev_hall.h"
#include "../engine/core/json_value.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <functional>

using namespace al;
static const double SR = 48000;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-66s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }

template <class D> static void run(const std::string& init, std::vector<float>& oL, std::vector<float>& oR, const std::vector<float>& in, int block,
                                   std::function<void(D&, size_t)> hook = nullptr, double bpm = 120, double sr = SR, const std::vector<int>& blocks = {}) {
    RenderContext c; c.sampleRate = sr; c.bpm = bpm; D d(c); d.init(jv(init));
    oL.assign(in.size(), 0); oR.assign(in.size(), 0); size_t k = 0;
    for (size_t i = 0; i < in.size();) {
        if (hook) hook(d, i);
        c.currentFrame = (double)i;
        const int m = (int)std::min<size_t>(blocks.empty() ? (size_t)block : (size_t)blocks[k++ % blocks.size()], in.size() - i);
        d.process(&in[i], &in[i], &oL[i], &oR[i], m); i += (size_t)m;
    }
}
static bool finite(const std::vector<float>& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static double rms(const std::vector<float>& x, size_t a = 0, size_t b = 0) { if (!b) b = x.size(); double s = 0; for (size_t i = a; i < b; i++) s += (double)x[i] * x[i]; return std::sqrt(s / std::max<size_t>(1, b - a)); }
static double peak(const std::vector<float>& x) { double p = 0; for (float v : x) p = std::max(p, (double)std::fabs(v)); return p; }
static double db(double v) { return 20 * std::log10(std::max(v, 1e-12)); }
static std::vector<float> sine(double hz, double secs, double a) {
    std::vector<float> t((size_t)(secs * SR)); for (size_t i = 0; i < t.size(); i++) t[i] = (float)(a * std::min(1.0, i / (0.01 * SR)) * std::sin(2 * M_PI * hz * i / SR)); return t;
}

static std::vector<float> burst(double secs = 6, double sr = SR) { std::vector<float> t((size_t)(secs * sr)); for (size_t i = 0; i < (size_t)(0.01 * sr); i++) t[i] = (float)(.8 * std::sin(2 * M_PI * 1000 * i / sr)); return t; }
// the largest second difference between a and b (a click is a single-sample step) ...
static double jolt(const std::vector<float>& x, size_t a, size_t b) { double w = 0; for (size_t i = std::max<size_t>(a, 2); i < b && i < x.size(); i++) w = std::max(w, std::fabs((double)x[i] - 2 * x[i - 1] + x[i - 2])); return w; }
// ... and the same in windows of 25 ms against what a clean tone of hz at each window's level would have (1: a clean tone)
static double kink(const std::vector<float>& x, double hz, size_t a, size_t b) {
    const double w2 = std::pow(2 * M_PI * hz / SR, 2); const size_t win = (size_t)(0.025 * SR); double worst = 0;
    for (size_t i = a; i + win <= b && i + win <= x.size(); i += win) {
        double pk = 1e-4; for (size_t k = i; k < i + win; k++) pk = std::max(pk, (double)std::fabs(x[k]));
        worst = std::max(worst, jolt(x, i, i + win) / (pk * w2));
    }
    return worst;
}
// the pitch of what sounds between t0 and t1 (seconds), from its zero crossings
static double pitch(const std::vector<float>& x, double t0, double t1) {
    const size_t a = (size_t)(t0 * SR), b = std::min(x.size(), (size_t)(t1 * SR)); int n = 0; double first = -1, last = -1;
    for (size_t i = a + 1; i < b; i++) if (x[i - 1] < 0 && x[i] >= 0) { const double at = (double)i - x[i] / ((double)x[i] - x[i - 1]); if (first < 0) first = at; last = at; n++; }
    return n > 1 ? (n - 1) * SR / (last - first) : 0;
}

int main() {
    std::vector<float> L, R, L2, R2;
    auto bu = burst();
    for (const char* md : {"hall", "plate"}) {
        char b[200]; snprintf(b, sizeof b, "{\"mode\":\"%s\",\"decay\":2,\"mix\":100,\"pdl\":0}", md);
        run<hall::Hall>(b, L, R, bu, 128);
        const double a = rms(L, (size_t)(.1 * SR), (size_t)(.3 * SR)), c = rms(L, (size_t)(2.0 * SR), (size_t)(2.2 * SR));
        check(std::string(md) + "_tail_falls_about_60dB_in_the_decay (dB from 0.2 s to 2.1 s)", finite(L) && finite(R) && db(a) - db(c) > 35 && db(a) - db(c) < 85, db(a) - db(c));
        check(std::string(md) + "_stereo (L and R differ)", rms(L) > 1e-4 && L != R, rms(L));
        check(std::string(md) + "_sleeps_after_the_tail (last 0.5 s exactly 0)", peak(std::vector<float>(L.end() - (size_t)(.5 * SR), L.end())) == 0, 0);
    }
    // a longer decay rings longer
    run<hall::Hall>("{\"decay\":6,\"mix\":100,\"pdl\":0}", L, R, bu, 128); const double d6 = rms(L, (size_t)(2 * SR), (size_t)(2.5 * SR));
    run<hall::Hall>("{\"decay\":1,\"mix\":100,\"pdl\":0}", L2, R2, bu, 128); const double d1 = rms(L2, (size_t)(2 * SR), (size_t)(2.5 * SR));
    check("decay_knob_6s_rings_longer_than_1s (dB at 2 s)", db(d6) - db(d1) > 30, db(d6) - db(d1));
    // Freeze: turned on at 0.3 s, the tail is still there at 5 s
    run<hall::Hall>("{\"decay\":1,\"mix\":100}", L, R, bu, 128, [](hall::Hall& d, size_t i) { if (i == (size_t)(.3 * SR) / 128 * 128) d.set(jv("{\"decay\":1,\"mix\":100,\"freeze\":1}")); });
    check("freeze_holds_the_tail (dB at 5 s vs 0.5 s)", db(rms(L, (size_t)(5 * SR), (size_t)(5.5 * SR))) - db(rms(L, (size_t)(.5 * SR), (size_t)(.7 * SR))) > -12, db(rms(L, (size_t)(5 * SR), (size_t)(5.5 * SR))) - db(rms(L, (size_t)(.5 * SR), (size_t)(.7 * SR))));
    // Shimmer changes the tail; Duck lowers the wet under a held tone
    run<hall::Hall>("{\"decay\":4,\"mix\":100,\"shim\":80}", L, R, bu, 128); run<hall::Hall>("{\"decay\":4,\"mix\":100,\"shim\":0}", L2, R2, bu, 128);
    double dd = 0; for (size_t i = 0; i < L.size(); i++) dd += std::fabs(L[i] - L2[i]);
    check("shimmer_changes_the_tail (sum of differences)", dd > 1, dd);
    auto tone = sine(330, 3, .5);
    run<hall::Hall>("{\"decay\":2,\"mix\":100,\"duck\":100}", L, R, tone, 128); run<hall::Hall>("{\"decay\":2,\"mix\":100,\"duck\":0}", L2, R2, tone, 128);
    check("duck_lowers_the_wet_under_a_tone (dB)", db(rms(L, SR, 2 * SR)) - db(rms(L2, SR, 2 * SR)) < -10, db(rms(L, SR, 2 * SR)) - db(rms(L2, SR, 2 * SR)));
    // knob jumps while a tone plays glide (no click), dry/wet at 50 %
    for (const char* k : {"size", "decay", "mix", "pdl", "out", "width", "damp"}) {
        const std::string a = std::string("{\"mix\":50,\"decay\":2,\"size\":1,\"pdl\":20,\"out\":0,\"width\":100,\"damp\":7000}");
        std::string bj = a; const std::string key = std::string("\"") + k + "\":";
        const size_t pos = bj.find(key) + key.size(), end = bj.find_first_of(",}", pos);
        const char* nv = !strcmp(k, "size") ? "2" : !strcmp(k, "decay") ? "12" : !strcmp(k, "mix") ? "100" : !strcmp(k, "pdl") ? "300" : !strcmp(k, "out") ? "-12" : !strcmp(k, "width") ? "0" : "800";
        bj.replace(pos, end - pos, nv);
        run<hall::Hall>(a, L, R, tone, 128, [&](hall::Hall& d, size_t i) { if (i == 9600) d.set(jv(bj)); });
        std::vector<float> ref, was; run<hall::Hall>(a, ref, R2, tone, 128); run<hall::Hall>(bj, was, R2, tone, 128);
        // compare the jump's neighbourhood with the same moment untouched and with the new value from the start (a
        // louder or brighter wet sound has more of the tone's onset in it): no single-sample step
        const double worst = jolt(L, 9600, 9600 + 4800), base = std::max(jolt(ref, 9600, 9600 + 4800), jolt(was, 9600, 9600 + 4800));
        check(std::string("knob_") + k + "_jump_glides_no_click (2nd-diff ratio)", worst < 3 * base + 1e-4, worst / std::max(base, 1e-9));
    }
    // the quality switched while the tone plays (32 lines to 16 and back): the wet sound fades out and in, no click
    run<hall::Hall>("{\"mix\":50,\"decay\":2}", L, R, tone, 128, [&](hall::Hall& d, size_t i) {
        if (i == 9600) d.set(jv("{\"mix\":50,\"decay\":2,\"_sq\":\"eco\"}"));
        if (i == 48000) d.set(jv("{\"mix\":50,\"decay\":2,\"_sq\":\"clean\"}"));
    });
    check("quality_switch_no_click (kink against a clean tone's)", finite(L) && kink(L, 330, 9600, L.size()) < 2, kink(L, 330, 9600, L.size()));
    // a new Size while a note rings out does not bend its pitch (the old device slid there: up to 2 %, 6.6 Hz here)
    {
        std::vector<float> note = sine(330, 3, .5); for (size_t i = (size_t)SR; i < note.size(); i++) note[i] *= (float)std::max(0.0, 1 - (i - SR) / 480.0);
        run<hall::Hall>("{\"mix\":100,\"decay\":4,\"mod\":0,\"size\":1}", L, R, note, 128, [&](hall::Hall& d, size_t i) { if (i == 57600) d.set(jv("{\"mix\":100,\"decay\":4,\"mod\":0,\"size\":2}")); });
        const double hz = pitch(L, 1.25, 1.75);
        check("size_move_does_not_bend_the_pitch (Hz of a 330 Hz note ringing out)", std::fabs(hz - 330) < 2.5, hz);
    }
    // a shimmering plate rings on while its note climbs (the old one lost half of what went round on every trip: set
    // to 7 s, a low note was 100 dB down after 4 s)
    {
        std::vector<float> note = sine(220, 6, .5); for (size_t i = (size_t)(.2 * SR); i < note.size(); i++) note[i] *= (float)std::max(0.0, 1 - (i - .2 * SR) / 480.0);
        run<hall::Hall>("{\"mode\":\"plate\",\"decay\":7,\"shim\":75,\"mod\":50,\"damp\":12000,\"mix\":100,\"pdl\":0}", L, R, note, 128);
        const double d = db(rms(L, (size_t)(4 * SR), (size_t)(4.5 * SR))) - db(rms(L, (size_t)(.3 * SR), (size_t)(.5 * SR)));
        check("shimmering_plate_still_rings_after_4s (dB at 4 s against 0.4 s)", d > -55, d);
    }
    // Freeze for a minute, the lines swinging: neither fades nor grows
    {
        std::vector<float> lng = burst(61);
        run<hall::Hall>("{\"decay\":2,\"mix\":100,\"mod\":60}", L, R, lng, 128, [](hall::Hall& d, size_t i) { if (i == (size_t)(.3 * SR) / 128 * 128) d.set(jv("{\"decay\":2,\"mix\":100,\"mod\":60,\"freeze\":1}")); });
        const double d = db(rms(L, (size_t)(59 * SR), (size_t)(60 * SR))) - db(rms(L, (size_t)(2 * SR), (size_t)(3 * SR)));
        check("freeze_60s_neither_fades_nor_grows (dB at 60 s against 2 s)", finite(L) && d > -3 && d < 0.2, d);
    }
    // a second note, after the device slept, sounds like the first (the old one's first note rang in a smaller hall:
    // its lines slid to their Size only while it sounded)
    {
        std::vector<float> two = burst(14); for (size_t i = 0; i < 480; i++) two[(size_t)(7 * SR) + i] = two[i];
        run<hall::Hall>("{\"decay\":1,\"size\":2,\"mix\":100,\"mod\":0}", L, R, two, 128);
        double d = 0; for (size_t i = 0; i < (size_t)(2 * SR); i++) d = std::max(d, (double)std::fabs(L[i] - L[(size_t)(7 * SR) + i]));
        check("second_note_sounds_like_the_first (max diff)", d < 1e-6 && peak(L) > 0.01, d);
    }
    // the same at 96 kHz: as loud and as long
    {
        // (a burst of noise: every note of a reverb has its own level, many of them together show the device's)
        std::vector<float> b48((size_t)(6 * SR)), b96((size_t)(6 * 96000.0)), L9, R9; dsp::Noise nz;
        for (size_t i = 0; i < 4800; i++) { b48[i] = (float)(.5 * nz.next()); b96[2 * i] = b96[2 * i + 1] = b48[i]; }
        run<hall::Hall>("{\"decay\":2,\"mix\":100,\"pdl\":0}", L, R, b48, 128);
        run<hall::Hall>("{\"decay\":2,\"mix\":100,\"pdl\":0}", L9, R9, b96, 128, nullptr, 120, 96000);
        auto lev = [](const std::vector<float>& x, double t0, double t1, double sr) { return db(rms(x, (size_t)(t0 * sr), (size_t)(t1 * sr))); };
        const double a = lev(L9, .1, .4, 96000) - lev(L, .1, .4, SR), f = (lev(L9, 1.5, 1.8, 96000) - lev(L9, .1, .4, 96000)) - (lev(L, 1.5, 1.8, SR) - lev(L, .1, .4, SR));
        check("at_96k_as_loud_as_at_48k (dB, 0.1 to 0.4 s)", std::fabs(a) < 1.5, a);
        check("at_96k_rings_as_long_as_at_48k (dB more fall from 0.25 to 1.65 s)", std::fabs(f) < 4, f);
    }
    // block size 32 vs 512, two runs bit identical
    const char* full = "{\"decay\":3,\"mix\":60,\"shim\":40,\"duck\":30,\"mod\":60,\"freeze\":0}";
    run<hall::Hall>(full, L, R, tone, 32); run<hall::Hall>(full, L2, R2, tone, 512);
    double md = 0; for (size_t i = 0; i < L.size(); i++) md = std::max(md, (double)std::fabs(L[i] - L2[i]));
    check("block_32_vs_512 (max diff)", md < 1e-6, md);
    run<hall::Hall>(full, L2, R2, tone, 0, nullptr, 120, SR, {1, 7, 64, 129, 300, 2, 513});
    md = 0; for (size_t i = 0; i < L.size(); i++) md = std::max(md, (double)std::fabs(L[i] - L2[i]) + std::fabs(R[i] - R2[i]));
    check("blocks_of_any_size (max diff)", md < 1e-6, md);
    run<hall::Hall>(full, L2, R2, tone, 32);
    check("two_runs_bit_identical", L == L2 && R == R2, 0);
    // the extreme: 30 s decay, shimmer 100 %, size 2 on loud noise, then 10 s of silence: bounded
    std::vector<float> nz((size_t)(12 * SR)); dsp::Noise n; for (size_t i = 0; i < (size_t)(2 * SR); i++) nz[i] = (float)(0.9 * n.next());
    run<hall::Hall>("{\"decay\":30,\"shim\":100,\"size\":2,\"mix\":100,\"mod\":100,\"diff\":100}", L, R, nz, 128);
    check("extreme_30s_shimmer_100_bounded (peak)", finite(L) && finite(R) && peak(L) < 8, peak(L));
    printf("alhallcheck: %d of %d passed\n", total - fails, total);
    return fails ? 1 : 0;
}
