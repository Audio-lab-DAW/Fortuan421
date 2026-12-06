// for: task EQS S1
// The Pro EQ's live spectrum (core/eqs_spec.h, alengine 0.80): the EQ's sound is bit for bit the same with the spectrum on or
// off (normal, mid/side, linear phase, mono, odd call sizes); a 1 kHz sine shows its peak at the 1 kHz point (within one
// point) at the web analyser's level; pre and post differ by the EQ's curve; nothing is written or sent while the display
// is not shown, nothing while the EQ does not play, nothing from an export's EQ; the cost per report.   build/aleqspeccheck
#include "../engine/core/dev_eq.h"
#include "../engine/core/json_value.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace al;
static double SR = 48000;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-84s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
static std::vector<float> sine(double hz, double secs, double amp) { std::vector<float> t((size_t)(secs * SR)); for (size_t i = 0; i < t.size(); i++) t[i] = (float)(amp * std::sin(2 * M_PI * hz * i / SR)); return t; }
static std::string EQ(const std::string& bands, bool lin, const std::string& id) { return "{\"bands\":[" + bands + "],\"gs\":100,\"out\":-2,\"lin\":" + (lin ? "true" : "false") + (id.empty() ? "" : ",\"_nbid\":\"" + id + "\"") + "}"; }
static const std::string BELL = "{\"on\":true,\"t\":\"peaking\",\"f\":1000,\"q\":1,\"g\":6}";
static const std::string FULL = "{\"on\":true,\"t\":\"highpass\",\"f\":60,\"q\":.7,\"g\":0,\"sl\":24},{\"on\":true,\"t\":\"lowshelf\",\"f\":200,\"q\":.7,\"g\":-3},"
                                "{\"on\":true,\"t\":\"peaking\",\"f\":1000,\"q\":1.5,\"g\":6},{\"on\":true,\"t\":\"highshelf\",\"f\":8000,\"q\":.7,\"g\":4,\"pl\":\"s\"},{\"on\":true,\"t\":\"lowpass\",\"f\":16000,\"q\":.7,\"g\":0,\"sl\":12}";
static double dbOf(uint8_t b) { return 12 - b / 2.0; }
static int pointOf(double hz) { const double s = std::log(eqs::F1 / eqs::F0) / (eqs::P - 1); return (int)std::lround(std::log(hz / eqs::F0) / s); }

// renders x through one EQ; taps: the playing project's context; show: the page shows its display
static std::shared_ptr<eqs::Ring> run(const std::string& p, const std::vector<float>& L, const std::vector<float>& R, std::vector<float>& oL, std::vector<float>& oR,
                                      int block, bool taps, bool show, bool mono = false) {
    RenderContext c; c.sampleRate = SR; c.taps = taps;
    eq::ProEQ d(c); d.init(jv(p)); d.ready();
    if (d.eqsR) d.eqsR->on.store(show);
    oL.assign(L.size(), 0); oR.assign(L.size(), 0);
    for (size_t i = 0; i < L.size(); i += block) {
        const int m = (int)std::min<size_t>(block, L.size() - i);
        d.monoIn = mono; d.process(&L[i], mono ? &L[i] : &R[i], &oL[i], &oR[i], m);
    }
    return d.eqsR;
}

int main() {
    std::mt19937 rng(7); std::normal_distribution<float> nd(0, .2f);
    std::vector<float> nL(SR * 1.2), nR(SR * 1.2); for (size_t i = 0; i < nL.size(); i++) { nL[i] = nd(rng); nR[i] = nd(rng); }
    std::vector<float> aL, aR, bL, bR;
    // 1. the sound: bit for bit, spectrum on or off
    for (bool lin : {false, true}) for (int block : {128, 37, 500}) for (bool mono : {false, true}) {
        run(EQ(FULL, lin, ""), nL, nR, aL, aR, block, false, false, mono);
        auto r = run(EQ(FULL, lin, "fx1"), nL, nR, bL, bR, block, true, true, mono);
        const bool same = aL == bL && aR == bR;
        check(std::string("eqs_sound_bit_for_bit") + (lin ? " linear" : " normal") + " block " + std::to_string(block) + (mono ? " mono" : " stereo"), same && r && r->w.load() == nL.size(), r ? (double)r->w.load() : -1);
    }
    // 2. not shown: nothing written; an export's EQ (no taps): no ring; no id: no ring
    { auto r = run(EQ(BELL, false, "fx2"), nL, nR, aL, aR, 128, true, false); check("eqs_not_shown_writes_nothing", r && r->w.load() == 0, r ? (double)r->w.load() : -1); }
    { auto r = run(EQ(BELL, false, "fx3"), nL, nR, aL, aR, 128, false, true); check("eqs_export_has_no_ring", !r, 0); }
    { auto r = run(EQ(BELL, false, ""), nL, nR, aL, aR, 128, true, true); check("eqs_no_id_no_ring", !r, 0); }
    for (double rate : {48000.0, 44100.0}) {
        SR = rate; const std::string at = rate == 48000 ? " 48k" : " 44.1k";
        eqs::Reader q; q.init(); q.table(SR);
        // 3. a 1 kHz sine: the peak at the 1 kHz point, at the web analyser's level (Blackman: A * 0.42 / 2)
        auto x = sine(1000, .5, .5);
        auto r = run(EQ("", false, "s1"), x, x, aL, aR, 128, true, true);
        q.analyse(*r, r->w.load());
        int pk = 0; for (int i = 1; i < eqs::P; i++) if (q.outPost[i] < q.outPost[pk]) pk = i;
        const double want = 20 * std::log10(.5 * .42 / 2) - 2;   // out -2 dB
        check("eqs_1k_sine_peak_at_1k_point (points off)" + at, std::abs(pk - pointOf(1000)) <= 1, pk - pointOf(1000));
        check("eqs_1k_sine_level_as_web_analyser (dB off)" + at, std::fabs(dbOf(q.outPost[pk]) - want) < 1.0, dbOf(q.outPost[pk]) - want);
        check("eqs_1k_sine_pre_level (dB off)" + at, std::fabs(dbOf(q.outPre[pk]) - (want + 2)) < 1.0, dbOf(q.outPre[pk]) - want - 2);
        check("eqs_1k_sine_quiet_far_away (dB at 100 Hz)" + at, dbOf(q.outPost[pointOf(100)]) < want - 60, dbOf(q.outPost[pointOf(100)]));
        // 4. pre and post differ by the EQ's curve: noise through a +6 dB bell at 1 kHz, out -2 (averaged over reports)
        double d1k = 0, d100 = 0, d10k = 0; int nr = 0;
        // the ring holds only the last 8192 frames: one run per window
        for (int k = 0; k < 24; k++) {
            std::vector<float> xL(nL.begin() + k * 1000, nL.begin() + k * 1000 + 9000), xR(nR.begin() + k * 1000, nR.begin() + k * 1000 + 9000);
            auto rr = run(EQ(BELL, false, "s3"), xL, xR, aL, aR, 128, true, true);
            q.analyse(*rr, rr->w.load()); nr++;
            auto avg = [&](int c) { double s = 0; for (int i = c - 2; i <= c + 2; i++) s += dbOf(q.outPost[i]) - dbOf(q.outPre[i]); return s / 5; };
            d1k += avg(pointOf(1000)); d100 += avg(pointOf(100)); d10k += avg(pointOf(10000));
        }
        d1k /= nr; d100 /= nr; d10k /= nr;
        const double c1k = 6 - 2, c100 = -2 + 0.15, c10k = -2 + 0.06;   // the bell's response (Q 1): about +0.15 dB at 100 Hz, +0.06 dB at 10 kHz
        check("eqs_post_minus_pre_at_1k_is_the_curve (dB off)" + at, std::fabs(d1k - c1k) < 1.0, d1k - c1k);
        check("eqs_post_minus_pre_at_100_is_the_curve (dB off)" + at, std::fabs(d100 - c100) < 1.0, d100 - c100);
        check("eqs_post_minus_pre_at_10k_is_the_curve (dB off)" + at, std::fabs(d10k - c10k) < 1.0, d10k - c10k);
    }
    SR = 48000;
    // 5. the meter line: only shown EQs, only while they play, pre only when asked, about every second line
    {
        RenderContext c; c.sampleRate = SR; c.taps = true;
        eq::ProEQ a(c); a.init(jv(EQ(BELL, false, "A"))); a.ready();
        eq::ProEQ b(c); b.init(jv(EQ(BELL, false, "B"))); b.ready();
        auto b64 = [](const uint8_t* p, size_t n) { (void)p; return std::to_string(n); };
        auto js = [](const std::string& s) { return "\"" + s + "\""; };
        eqs::Reader& q = eqs::reader();
        eqs::ask("", "");
        auto play = [&](int frames) { std::vector<float> o(128); std::vector<float> o2(128); for (int i = 0; i + 128 <= frames; i += 128) { a.process(&nL[i], &nR[i], o.data(), o2.data(), 128); b.process(&nL[i], &nR[i], o.data(), o2.data(), 128); } };
        play(8192);
        std::string l1 = q.line(SR, b64, js) + q.line(SR, b64, js);
        check("eqs_line_nothing_when_nothing_shown", l1.empty() && a.eqsR->w.load() == 0 && b.eqsR->w.load() == 0, (double)l1.size());
        eqs::ask("A", "");
        play(8192);
        std::string l2 = q.line(SR, b64, js) + q.line(SR, b64, js);
        check("eqs_line_the_shown_EQ_only_post", l2 == ",\"eqs\":{\"A\":[\"200\"]}" && b.eqsR->w.load() == 0, (double)l2.size());
        std::string l3 = q.line(SR, b64, js) + q.line(SR, b64, js);
        check("eqs_line_nothing_while_it_does_not_play (stopped)", l3.empty(), (double)l3.size());
        eqs::ask("A,B", "B");
        play(8192);
        std::string l4 = q.line(SR, b64, js) + q.line(SR, b64, js);
        check("eqs_line_two_EQs_pre_where_asked", l4 == ",\"eqs\":{\"A\":[\"200\"],\"B\":[\"200\",\"200\"]}", (double)l4.size());
        printf("     %s\n", l4.c_str());
        eqs::ask("", "");
        check("eqs_hidden_again_rings_off", !a.eqsR->on.load() && !b.eqsR->on.load(), 0);
    }
    // 6. the cost: one report (both curves) per shown EQ, about 30 a second
    {
        eqs::Reader q; q.init(); q.table(SR);
        auto r = run(EQ(BELL, false, "c"), nL, nR, aL, aR, 128, true, true);
        const int K = 300; const auto t0 = std::chrono::steady_clock::now();
        for (int k = 0; k < K; k++) q.analyse(*r, r->w.load());
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / K;
        // the device's side: two stores per frame while shown
        std::vector<float> o1, o2, p1, p2; const int REP = 5;
        auto t1 = std::chrono::steady_clock::now(); for (int i = 0; i < REP; i++) run(EQ(FULL, false, "c1"), nL, nR, o1, o2, 128, true, false);
        const double off = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
        t1 = std::chrono::steady_clock::now(); for (int i = 0; i < REP; i++) run(EQ(FULL, false, "c2"), nL, nR, p1, p2, 128, true, true);
        const double on = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
        const double audioSecs = REP * nL.size() / SR, devPct = (on - off) / audioSecs * 100;
        printf("     cost: %.1f us a report -> %.3f %% of one core at 30 reports a second; device side %.4f %% (%.3f s on, %.3f s off for %.1f s of audio)\n", us, us * 30 / 1e4, devPct, on, off, audioSecs);
        check("eqs_cost_under_0.3_percent_of_a_core_per_shown_EQ", us * 30 / 1e4 + std::max(0.0, devPct) < 0.3, us * 30 / 1e4 + std::max(0.0, devPct));
    }
    printf("eqspec_check: %d/%d\n", total - fails, total);
    return fails ? 1 : 0;
}
