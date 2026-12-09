// for: task NB 1.36
// The Vocoder in 421Thalamus (dev_modulation.h Voc, task GEM's Vocoder notes, 9 Dec): (1) the Chord menu's chordName decides the
// carrier's notes (the stale 'chord' array is ignored when chordName is known); (2) the display report carries the modulator's
// band levels (nb numbers, a new report about every 1024 frames, 0 in silence); (3) a wider Band width widens the bands (more of the
// carrier passes each band: louder); single note = no detune.
//   build/alvoccheck
#include "../engine/core/dev_modulation.h"
#include "../engine/core/json_value.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace al;
static const double SR = 48000;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-84s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
static std::vector<float> voice(double secs) {   // a buzzy voice-like source: 150 Hz with harmonics and a little noise
    std::vector<float> t((size_t)(secs * SR)); uint32_t s = 777;
    for (size_t i = 0; i < t.size(); i++) {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5; const double nz = (double)s / 4294967296.0 - .5;
        double b = 0; for (int h = 1; h <= 30; h++) b += std::sin(2 * M_PI * 150 * h * i / SR) / h;
        t[i] = (float)(.15 * b + .02 * nz);
    }
    return t;
}
static double harm(const std::vector<float>& x, double hz, size_t a, size_t b) {
    const double w = 2 * M_PI * hz / SR, cw = 2 * std::cos(w); double s1 = 0, s2 = 0;
    for (size_t i = a; i < b; i++) { const double s = x[i] + cw * s1 - s2; s2 = s1; s1 = s; }
    return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - cw * s1 * s2)) / ((b - a) / 2.0);
}
struct Run { std::vector<float> L, R; int reports = 0, n = 0; float band[64] = {0}; };
static Run run(const std::string& init, const std::vector<float>& in, const char* later = nullptr) {
    RenderContext c; c.sampleRate = SR; c.bpm = 120; mod::Voc d(c); d.set(jv(init));
    Run r; r.L.assign(in.size(), 0); r.R.assign(in.size(), 0); uint32_t sq0 = 0;
    for (size_t i = 0; i < in.size(); i += 128) {
        if (later && i == in.size() / 2) d.set(jv(later));
        c.currentFrame = (double)i;
        d.process(&in[i], &in[i], &r.L[i], &r.R[i], (int)std::min<size_t>(128, in.size() - i));
        uint32_t sq = 0; const int m = d.drRead(r.band, sq); if (sq != sq0) { r.reports++; sq0 = sq; r.n = m; }
    }
    return r;
}
int main() {
    const auto v = voice(2.0);
    const size_t a = (size_t)(.5 * SR), b = (size_t)(2.0 * SR);
    const std::string base = "\"bands\":16,\"pitch\":48,\"detune\":0,\"oct\":0,\"carrier\":\"saw\",\"noise\":0,\"sib\":0,\"formant\":0,\"bw\":1.2,\"att\":3,\"rel\":40,\"mix\":100,\"out\":0";
    // (1) chordName 'fifth' with a stale chord [] = root + fifth: energy at G3 (196 Hz) present; 'single' with a stale [7] = no fifth
    const double C3 = 440 * std::pow(2.0, (48 - 69) / 12.0), G3 = 440 * std::pow(2.0, (55 - 69) / 12.0);
    {
        Run f = run("{" + base + ",\"chordName\":\"fifth\",\"chord\":[]}", v), s = run("{" + base + ",\"chordName\":\"single\",\"chord\":[7]}", v);
        const double ff = harm(f.L, G3, a, b) / std::max(1e-9, harm(f.L, C3, a, b)), sf = harm(s.L, G3, a, b) / std::max(1e-9, harm(s.L, C3, a, b));
        check("chordName fifth (stale chord []) plays the fifth: G3/C3", ff > .2, ff);
        check("chordName single (stale chord [7]) plays no fifth: G3/C3", sf < .02, sf);
        Run m = run("{" + base + ",\"chordName\":\"single\",\"chord\":[]}", v, ("{" + base + ",\"chordName\":\"fifth\",\"chord\":[]}").c_str());
        const double mf = harm(m.L, G3, (size_t)(1.3 * SR), b) / std::max(1e-9, harm(m.L, C3, (size_t)(1.3 * SR), b));
        check("changing the Chord menu while it plays changes the sounding chord", mf > .2, mf);
        Run o = run("{" + base + ",\"chord\":[7]}", v);   // no chordName (older settings): the array still counts
        const double of = harm(o.L, G3, a, b) / std::max(1e-9, harm(o.L, C3, a, b));
        check("no chordName: the 'chord' array is used", of > .2, of);
        // (2) the display report
        check("band report: one number per band (16)", f.n == 16, f.n);
        check("band report: about 1 per 1024 frames (2 s = 93)", f.reports >= 85 && f.reports <= 95, f.reports);
        double mx = 0; for (int k = 0; k < 16; k++) mx = std::max(mx, (double)f.band[k]);
        check("band report: bands move with the voice", mx > .005, mx);
        Run w = run("{" + base + ",\"chordName\":\"single\",\"bands\":24}", v);
        check("band report follows Bands (24)", w.n == 24, w.n);
        std::vector<float> sil(v.size(), 0.f); Run z = run("{" + base + ",\"chordName\":\"single\"}", sil);
        double zm = 0; for (int k = 0; k < 16; k++) zm = std::max(zm, (double)std::fabs(z.band[k]));
        check("band report: silence = 0", zm < 1e-6, zm);
        // single note, detune 30: the carrier stays on C3 (no -30 cents)
        Run dt = run("{" + base + ",\"chordName\":\"single\",\"detune\":30}", v);
        const double on = harm(dt.L, C3, a, b), off = harm(dt.L, C3 * std::pow(2.0, -30 / 1200.0), a, b);
        check("single note with Detune 30: on pitch (C3 vs C3-30ct)", on > off * 1.5, on / std::max(1e-9, off));
    }
    // (3) Band width: wide (2.5) = lower Q than narrow (0.6): energy between carrier harmonics rises relative to on-harmonic
    {
        Run nw = run("{" + base + ",\"chordName\":\"single\",\"bw\":0.6}", v), wd = run("{" + base + ",\"chordName\":\"single\",\"bw\":2.5}", v);
        double ln = 0, lw = 0; for (size_t i = a; i < b; i++) { ln += (double)nw.L[i] * nw.L[i]; lw += (double)wd.L[i] * wd.L[i]; }
        // a wider band passes more of the carrier through each band: the wide setting is louder
        check("wider Band width = wider bands: louder (wide/narrow rms)", lw > ln * 1.3, std::sqrt(lw / std::max(1e-12, ln)));
        bool fin = true; for (float x : wd.L) if (!std::isfinite(x)) fin = false;
        check("finite", fin, 0);
    }
    printf("voc_check: %s (%d of %d)\n", fails ? "FAIL" : "PASS", total - fails, total);
    return fails ? 1 : 0;
}
