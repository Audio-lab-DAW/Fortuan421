// for: task NB FX
// The analysis devices (dev_tap.h, task NB FX run 47): Loudness, Spectrum, Tuner and Meter pass the sound bit for bit (any
// block size, mono or stereo); a device of the playing project with an id hands every frame to its ring, an export's
// (taps off) or one without an id does not; the readings: a 1 kHz sine at -20 dBFS in both channels reads -20 LUFS
// momentary, short-term and integrated (within 0.3 LU), true peak -20 dBTP, correlation +1 (and -1 with the right channel
// inverted); a sine at fs/4 with a 45 degree phase reads its true peak, not its lower sample peak (BS.1770 Annex 2); the gate
// leaves a long silence out of the integrated value; two levels give a loudness range near their distance; Reset starts
// again; silence reads -90; 44.1 kHz too; no NaN.
//   build/altapcheck
#include "../engine/core/dev_tap.h"
#include "../engine/core/json_value.h"
#include <cstdio>
#include <cstdlib>

using namespace al;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-96s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }

struct Last { double M = 0, S = 0, I = 0, LRA = 0, tpL = 0, tpR = 0, pkL = 0, corr = 0; int msgs = 0; bool finite = true; };
static Last feed(tap::Meter& m, const std::vector<float>& L, const std::vector<float>& R, Last last = Last()) {
    for (size_t i = 0; i < L.size(); i++) {
        m.push(L[i], R[i]);
        if (!m.out.empty()) {
            const std::string s = m.out; m.out.clear();
            if (s.find("nan") != std::string::npos || s.find("inf") != std::string::npos) last.finite = false;
            JValue v = jv(s);
            last.M = v["M"].n; last.S = v["S"].n; last.I = v["I"].n; last.LRA = v["LRA"].n; last.tpL = v["tpL"].n; last.tpR = v["tpR"].n; last.pkL = v["pkL"].n; last.corr = v["corr"].n; last.msgs++;
        }
    }
    return last;
}
static void sine(std::vector<float>& L, std::vector<float>& R, double sr, double hz, double db, double secs, double ph = 0, double rsign = 1) {
    const size_t n = (size_t)(sr * secs); const double a = std::pow(10, db / 20);
    L.resize(n); R.resize(n);
    for (size_t i = 0; i < n; i++) { const double v = a * std::sin(2 * M_PI * hz * i / sr + ph); L[i] = (float)v; R[i] = (float)(v * rsign); }
}

int main() {
    // pass-through and the ring
    for (const char* kind : {"loud", "spec", "tuner", "measure"}) {
        for (int taps = 0; taps < 2; taps++) for (int withId = 0; withId < 2; withId++) {
            RenderContext c; c.sampleRate = 48000; c.taps = taps;
            std::unique_ptr<tap::Tap> d;
            const std::string k = kind;
            if (k == "loud") d.reset(new tap::Loud(c)); else if (k == "spec") d.reset(new tap::Spec(c)); else if (k == "tuner") d.reset(new tap::Tuner(c)); else d.reset(new tap::Measure(c));
            d->init(jv(withId ? "{\"_nbid\":\"fx" + k + "\",\"target\":-14}" : "{\"target\":-14}")); d->ready();
            std::vector<float> L(48000), R(48000), oL(48000), oR(48000); uint32_t s = 99;
            for (size_t i = 0; i < L.size(); i++) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; L[i] = (float)((double)s / 4294967296.0 - .5); R[i] = i % 7 ? -L[i] : 0.f; }
            L[100] = -0.f; R[200] = 1e-40f;
            int blocks[] = {32, 128, 517, 4096}; size_t i = 0; int bi = 0;
            while (i < L.size()) { const int m = (int)std::min<size_t>(blocks[bi++ % 4], L.size() - i); d->process(&L[i], &R[i], &oL[i], &oR[i], m); i += m; }
            const bool same = std::memcmp(L.data(), oL.data(), L.size() * 4) == 0 && std::memcmp(R.data(), oR.data(), R.size() * 4) == 0;
            check(k + " passes the sound bit for bit (taps " + std::to_string(taps) + ", id " + std::to_string(withId) + ")", same, 0);
            const bool shouldRing = taps && withId;
            check(k + (shouldRing ? " hands every frame to its ring" : " has no ring (an export's, or no id)"), shouldRing ? (d->ring && d->ring->w.load() == L.size() && d->ring->L[47999 & (tap::Ring::N - 1)] == L[47999]) : !d->ring, d->ring ? (double)d->ring->w.load() : -1);
        }
    }
    {   // the registry: only living devices, newest last
        RenderContext c; c.taps = true;
        auto a = std::make_unique<tap::Loud>(c); a->init(jv("{\"_nbid\":\"A\"}")); a->ready();
        { auto b = std::make_unique<tap::Spec>(c); b->init(jv("{\"_nbid\":\"B\"}")); b->ready(); }
        auto& g = tap::registry(); int live = 0; std::string last;
        { std::lock_guard<std::mutex> l(g.m); for (auto& w : g.list) if (auto r = w.lock()) { live++; last = r->id; } }
        check("the registry holds the living devices only (a removed one expires)", live == 1 && last == "A", live);
    }
    for (double sr : {48000.0, 44100.0}) {
        const std::string at = sr == 48000 ? " (48 kHz)" : " (44.1 kHz)";
        tap::Meter m; m.setRate(sr);
        std::vector<float> L, R; sine(L, R, sr, 1000, -20, 6);
        Last r = feed(m, L, R);
        check("1 kHz at -20 dBFS both channels: momentary -20 LUFS" + at, std::fabs(r.M + 20) < 0.3, r.M);
        check("... short-term -20 LUFS" + at, std::fabs(r.S + 20) < 0.3, r.S);
        check("... integrated -20 LUFS" + at, std::fabs(r.I + 20) < 0.3, r.I);
        check("... true peak -20 dBTP" + at, std::fabs(r.tpL + 20) < 0.2 && std::fabs(r.tpR + 20) < 0.2, r.tpL);
        check("... correlation +1" + at, r.corr > 0.99, r.corr);
        check("... a reading every 100 ms" + at, r.msgs == 60, r.msgs);
        check("... every reading finite" + at, r.finite, 0);
        std::vector<float> L2, R2; sine(L2, R2, sr, 1000, -20, 2, 0, -1);
        Last r2 = feed(m, L2, R2);
        check("right channel inverted: correlation -1" + at, r2.corr < -0.95, r2.corr);
        m.reset(); std::vector<float> L3, R3; sine(L3, R3, sr, 1000, -30, 4);
        Last z = feed(m, L3, R3);
        check("Reset, then 4 s at -30: integrated -30 LUFS (the -20 before it is gone)" + at, std::fabs(z.I + 30) < 0.3, z.I);
        std::vector<float> Z((size_t)(sr * 2), 0.f); z = feed(m, Z, Z, z);
        check("then silence: momentary reads nothing (-90)" + at, z.M <= -89, z.M);
    }
    {   // true peak between the samples: fs/4 at 45 degrees, samples at 0.707 of the peak (EBU Tech 3341 style)
        tap::Meter m; m.setRate(48000); std::vector<float> L, R; sine(L, R, 48000, 12000, -6, 2, M_PI / 4);
        Last r = feed(m, L, R);
        check("fs/4 at 45 degrees: true peak about -6 dBTP although the samples peak at -9 dBFS", std::fabs(r.tpL + 6) < 0.5 && r.pkL < -8.5, r.tpL);
    }
    {   // the gate: 10 s at -20, then 30 s of silence: integrated stays -20
        tap::Meter m; m.setRate(48000); std::vector<float> L, R; sine(L, R, 48000, 1000, -20, 10); Last r = feed(m, L, R);
        std::vector<float> Z(48000 * 30, 0.f); r = feed(m, Z, Z, r);
        check("the gate leaves 30 s of silence out: integrated stays -20 LUFS", std::fabs(r.I + 20) < 0.3, r.I);
    }
    {   // loudness range: 20 s at -30 then 20 s at -20: about 10 LU
        tap::Meter m; m.setRate(48000); std::vector<float> L, R; sine(L, R, 48000, 1000, -30, 20); Last r = feed(m, L, R);
        sine(L, R, 48000, 1000, -20, 20); r = feed(m, L, R, r);
        check("two levels 10 dB apart: loudness range about 10 LU", r.LRA > 8 && r.LRA < 10.5, r.LRA);
    }
    {   // the app's way (Meter::to): the same readings as the text says, as plain numbers, and no text at all
        std::vector<float> L, R; sine(L, R, 48000, 440, -12, 6, 0, .5);
        tap::Meter a, b; a.setRate(48000); b.setRate(48000);
        std::vector<tap::Reading> got; b.to = &got;
        std::vector<JValue> said;
        for (size_t i = 0; i < L.size(); i++) { a.push(L[i], R[i]); b.push(L[i], R[i]); if (!a.out.empty()) { said.push_back(jv(a.out)); a.out.clear(); } }
        double worst = 0; bool sizes = got.size() == said.size() && !got.empty();
        for (size_t i = 0; sizes && i < got.size(); i++) {
            const tap::Reading& q = got[i]; const JValue& v = said[i];
            const std::pair<const char*, double> all[] = {{"M", q.M}, {"S", q.S}, {"I", q.I}, {"LRA", q.LRA}, {"tpL", q.tpL}, {"tpR", q.tpR}, {"pkL", q.pkL}, {"pkR", q.pkR}, {"corr", q.corr}, {"btL", q.btL}, {"btR", q.btR}, {"msL", q.msL}, {"msR", q.msR}};
            for (auto& [k, x] : all) worst = std::max(worst, std::fabs(v[k].n - x));
            sizes = q.gc >= 19 && q.wc == 10;   // a point every 250 frames: 19 or 20 in 4,800
        }
        check("the app's readings are the page's, with ten waveform pairs and the stereo points each", sizes && worst < 0.011 && b.out.empty(), worst);
    }
    printf("altapcheck: %d of %d\n", total - fails, total);
    return fails ? 1 : 0;
}
