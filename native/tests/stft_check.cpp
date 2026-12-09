// for: task NB FX
// The spectral effects (dev_stft.h, task NB FX run 45): Resonance Suppressor, Pitch Shifter, Pitch Correction.
// Every preset of the page: finite, not silent, a sane level, no click at the start; the output is exactly 2048 frames
// late (what the page's fxLat sends to delay compensation); the suppressor pulls a resonance down inside its range and
// leaves it outside; the shifter moves a tone by its interval (octave, fifth, down); correction moves 455 Hz to A# in
// Chromatic and to A in C major, and Amount 0 leaves it; knobs turned while a tone plays make no click; blocks of 32
// and 512 give the same bits as 128; two runs give the same bits; under ASan+UBSan too.
//   build/alstftcheck
#include "../engine/core/dev_stft.h"
#include "../engine/core/json_value.h"
#include <cstdio>
#include <cstdlib>
#include <functional>

using namespace al;
static const double SR = 48000;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-84s %.6g\n", ok ? "ok  " : "FAIL", name.c_str(), v); }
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
static double harm(const std::vector<float>& x, double hz, size_t a, size_t b) {
    const double w = 2 * M_PI * hz / SR, cw = 2 * std::cos(w); double s1 = 0, s2 = 0;
    for (size_t i = a; i < b; i++) { const double s = x[i] + cw * s1 - s2; s2 = s1; s1 = s; }
    return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - cw * s1 * s2)) / ((b - a) / 2.0);
}
// the strongest frequency between lo and hi (1 Hz steps), over [a, b)
static double strongest(const std::vector<float>& x, double lo, double hi, size_t a, size_t b) {
    double bf = lo, bv = -1; for (double f = lo; f <= hi; f += 1) { const double v = harm(x, f, a, b); if (v > bv) { bv = v; bf = f; } } return bf;
}
static std::vector<float> tone(double hz, double secs, double amp, int harmonics = 1) {
    std::vector<float> t((size_t)(secs * SR));
    for (size_t i = 0; i < t.size(); i++) { double s = 0; for (int h = 1; h <= harmonics; h++) s += std::sin(2 * M_PI * hz * h * i / SR) / h; t[i] = (float)(amp * s * std::min(1.0, i / (0.005 * SR))); }
    return t;
}
// a voice-like mix: a 150 Hz buzz with harmonics, noise, and one loud narrow resonance at 3 kHz
static std::vector<float> harsh(double secs) {
    std::vector<float> t((size_t)(secs * SR)); uint32_t s = 12345;
    for (size_t i = 0; i < t.size(); i++) {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5; const double nz = (double)s / 4294967296.0 - .5;
        double b = 0; for (int h = 1; h <= 20; h++) b += std::sin(2 * M_PI * 150 * h * i / SR) / h;
        t[i] = (float)(.08 * b + .05 * nz + .25 * std::sin(2 * M_PI * 3000 * i / SR));
    }
    return t;
}
static std::string RS(double d, double sel, double sh, double lo, double hi, double at, double rl, double mx, const char* mode) {
    char b[300]; snprintf(b, sizeof b, "{\"depth\":%g,\"sel\":%g,\"sharp\":%g,\"lo\":%g,\"hi\":%g,\"att\":%g,\"rel\":%g,\"max\":%g,\"mode\":\"%s\"}", d, sel, sh, lo, hi, at, rl, mx, mode); return b;
}
static std::string PS(double pitch, double formant, bool keep, double fine = 0, double mix = 100) {
    char b[200]; snprintf(b, sizeof b, "{\"pitch\":%g,\"formant\":%g,\"keep\":%s,\"fine\":%g,\"mix\":%g}", pitch, formant, keep ? "true" : "false", fine, mix); return b;
}
static std::string PC(const char* sc, int key, double speed, double amount, bool keep = true, double tune = 0) {
    char b[300]; snprintf(b, sizeof b, "{\"scaleN\":\"%s\",\"key\":%d,\"speed\":%g,\"amount\":%g,\"keep\":%s,\"tune\":%g,\"cus\":false}", sc, key, speed, amount, keep ? "true" : "false", tune); return b;
}
int main() {
    std::vector<float> L, R, L2, R2;
    const size_t LAT = 2048;
    // ---- Resonance Suppressor ----
    struct RP { const char* n; double d, s, sh, lo, hi, a, r, m; const char* mode; };
    const std::vector<RP> RPRE = {{"voc", 55, 1, 8, 150, 12000, 8, 120, 12, "hard"}, {"harsh", 75, 1.4, 6, 1500, 9000, 5, 90, 18, "hard"}, {"nas", 60, 1.6, 10, 600, 2200, 10, 140, 14, "hard"},
        {"sib", 50, 1, 8, 4000, 14000, 4, 60, 10, "soft"}, {"box", 60, 1.2, 8, 150, 700, 15, 200, 12, "hard"}, {"gtr", 50, 1.1, 8, 200, 8000, 10, 130, 12, "hard"},
        {"pian", 55, 1.5, 10, 250, 5000, 12, 160, 12, "hard"}, {"syn", 70, 1.2, 6, 500, 12000, 5, 100, 16, "hard"}, {"drum", 55, 1.3, 8, 300, 10000, 6, 100, 12, "hard"},
        {"bass", 65, 1.5, 12, 40, 400, 20, 250, 14, "hard"}, {"str", 55, 1.2, 8, 1500, 9000, 8, 120, 12, "hard"}, {"bus", 25, .8, 10, 100, 14000, 12, 180, 6, "soft"},
        {"mst", 18, .7, 12, 150, 16000, 15, 200, 4, "soft"}, {"hard", 85, 1.8, 5, 100, 14000, 4, 80, 24, "hard"}, {"air", 40, .9, 8, 3000, 16000, 6, 100, 8, "soft"},
        {"dehar", 60, 1.2, 8, 2000, 5500, 6, 100, 12, "hard"}};
    const auto hv = harsh(3);
    const size_t a0 = (size_t)(1.5 * SR), a1 = (size_t)(2.5 * SR);
    const double res0 = harm(hv, 3000, a0 - LAT, a1 - LAT);
    for (const auto& p : RPRE) {
        run<stft::Reson>(RS(p.d, p.s, p.sh, p.lo, p.hi, p.a, p.r, p.m, p.mode), L, R, hv, 128);
        const double lv = db(rms(L, LAT)) - db(rms(hv)), cut = db(harm(L, 3000, a0, a1)) - db(res0);
        const bool inRange = p.lo <= 3000 && p.hi >= 3000;
        const bool ok = finite(L) && finite(R) && rms(L) > 1e-3 && lv > -20 && lv < 1 && peak(L) < 2 && maxStep(L, 0, LAT + 2000) < .2 && (inRange ? cut < -1.5 : cut > -1);
        check(std::string("reson preset ") + p.n + ": finite, sound, level, 3 kHz resonance (dB change; down only in range)", ok, cut);
        if (!ok) printf("     level %.2f dB, peak %.3f, start step %.3f\n", lv, peak(L), maxStep(L, 0, LAT + 2000));
    }
    run<stft::Reson>(RS(0, 1, 8, 80, 12000, 10, 120, 18, "hard"), L, R, hv, 128);
    { double m = 0; for (size_t i = LAT; i < hv.size(); i++) m = std::max(m, (double)std::fabs(L[i] - hv[i - LAT])); check("reson depth 0: the input exactly 2048 frames late (max diff)", m < 1e-5, m); }
    run<stft::Reson>(RS(50, 1, 8, 80, 12000, 10, 120, 18, "hard"), L, R, hv, 128);
    run<stft::Reson>(RS(100, 1, 8, 80, 12000, 10, 120, 30, "hard"), L2, R2, hv, 128);
    check("reson depth 100 / max 30 cuts deeper than depth 50 / max 18 (dB at 3 kHz)", harm(L2, 3000, a0, a1) < harm(L, 3000, a0, a1) * .8, db(harm(L2, 3000, a0, a1)) - db(harm(L, 3000, a0, a1)));
    run<stft::Reson>(RS(50, 1, 8, 80, 12000, 10, 120, 18, "soft"), L2, R2, hv, 128);
    check("reson soft mode cuts less than hard (dB at 3 kHz, soft minus hard)", harm(L2, 3000, a0, a1) > harm(L, 3000, a0, a1), db(harm(L2, 3000, a0, a1)) - db(harm(L, 3000, a0, a1)));
    {   // a knob turned while it plays: depth 20 -> 90, lo 80 -> 5000
        run<stft::Reson>(RS(20, 1, 8, 80, 12000, 10, 120, 18, "hard"), L, R, hv, 128);
        const double base = maxStep(L, LAT + 1000, L.size());
        for (const auto& to : {RS(90, 1, 8, 80, 12000, 10, 120, 18, "hard"), RS(20, 1, 8, 5000, 12000, 10, 120, 18, "hard"), RS(20, 3, 20, 80, 12000, 1, 20, 30, "hard")}) {
            run<stft::Reson>(to, L2, R2, hv, 128); const double base2 = std::max(base, maxStep(L2, LAT + 1000, L2.size()));
            run<stft::Reson>(RS(20, 1, 8, 80, 12000, 10, 120, 18, "hard"), L2, R2, hv, 128, [&](stft::Reson& d, size_t i) { if (i == (size_t)(1.2 * SR) / 128 * 128) d.set(jv(to)); });
            check("reson turned while playing, no click (largest step / plain): " + to.substr(0, 40), finite(L2) && maxStep(L2, LAT + 1000, L2.size()) < base2 * 1.6 + .01, maxStep(L2, LAT + 1000, L2.size()) / base2);
        }
    }
    // ---- Pitch Shifter ----
    struct PP { const char* n; double pitch, formant; bool keep; double fine, mix; };
    const std::vector<PP> PPRE = {{"up12", 12, 0, true, 0, 100}, {"dn12", -12, 0, true, 0, 100}, {"up7", 7, 0, true, 0, 100}, {"dn5", -5, 0, true, 0, 100},
        {"up3", 3, 0, true, 0, 100}, {"dn1", -1, 0, true, 0, 100}, {"up2", 2, 0, true, 0, 100}, {"chip", 7, 5, false, 0, 100}, {"giant", -7, -6, false, 0, 100},
        {"f2m", -4, -3, true, 0, 100}, {"m2f", 4, 3, true, 0, 100}, {"child", 5, 6, true, 0, 100}, {"deep", -3, -2, true, 0, 100}, {"robot", 0, 8, true, 0, 100},
        {"alien", 0, -8, true, 0, 100}, {"detune", 0, 0, true, 14, 50}, {"detdn", 0, 0, true, -12, 50}, {"harm", -12, 0, true, 0, 50}, {"harmup", 12, 0, true, 0, 40},
        {"dream", 7, 0, true, 0, 45}, {"tape", -5, 0, false, 0, 100}};
    const auto saw = tone(220, 2.5, .3, 12);
    const size_t b0 = (size_t)(1.0 * SR), b1 = (size_t)(2.0 * SR);
    for (const auto& p : PPRE) {
        run<stft::PitchShifter>(PS(p.pitch, p.formant, p.keep, p.fine, p.mix), L, R, saw, 128);
        const double lv = db(rms(L, b0, b1)) - db(rms(saw, b0, b1));
        const double want = 220 * std::exp2(p.pitch / 12 + p.fine / 1200), got = strongest(L, want * .8, want * 1.25, b0, b1);
        const bool ok = finite(L) && finite(R) && rms(L, b0, b1) > 1e-3 && lv > -9 && lv < 6 && peak(L) < 2 && maxStep(L, 0, LAT + 2000) < .3 && std::fabs(got / want - 1) < .012;
        check(std::string("pshift preset ") + p.n + ": finite, sound, level (dB vs dry), the new fundamental (Hz)", ok, got);
    }
    const auto sn = tone(300, 2.5, .3);
    for (double st : {12.0, 7.0, -12.0, -5.0}) {
        run<stft::PitchShifter>(PS(st, 0, true), L, R, sn, 128);
        const double want = 300 * std::exp2(st / 12), w = harm(L, want, b0, b1), o = harm(L, 300, b0, b1);
        check("pshift " + std::to_string((int)st) + " st: a 300 Hz sine comes out at " + std::to_string((int)want) + " Hz (dB new vs old)", w > .05 && db(w) - db(o) > 20, db(w) - db(o));
    }
    run<stft::PitchShifter>(PS(0, 0, false, 0, 0), L, R, saw, 128);
    { double m = 0; for (size_t i = LAT; i < saw.size(); i++) m = std::max(m, (double)std::fabs(L[i] - saw[i - LAT])); check("pshift mix 0: the input exactly 2048 frames late (max diff)", m < 1e-6, m); }
    run<stft::PitchShifter>(PS(0, 0, true), L, R, saw, 128);
    run<stft::PitchShifter>(PS(0, 8, true), L2, R2, saw, 128);
    check("pshift formant +8 changes the tone (brighter: 2.2 kHz harmonic dB, +8 minus 0)", db(harm(L2, 2200, b0, b1)) - db(harm(L, 2200, b0, b1)) > 1.5, db(harm(L2, 2200, b0, b1)) - db(harm(L, 2200, b0, b1)));
    {
        run<stft::PitchShifter>(PS(0, 0, true), L, R, sn, 128);
        const double base = maxStep(L, LAT + 1000, L.size());
        for (const auto& to : {PS(7, 0, true), PS(-12, 0, true), PS(0, 6, true), PS(0, 0, true, 0, 30)}) {
            run<stft::PitchShifter>(to, L2, R2, sn, 128); const double base2 = std::max(base, maxStep(L2, LAT + 1000, L2.size()));
            run<stft::PitchShifter>(PS(0, 0, true), L2, R2, sn, 128, [&](stft::PitchShifter& d, size_t i) { if (i == (size_t)(1.2 * SR) / 128 * 128) d.set(jv(to)); });
            check("pshift turned while playing, no click (largest step / plain): " + to.substr(0, 44), finite(L2) && maxStep(L2, LAT + 1000, L2.size()) < base2 * 1.6 + .01, maxStep(L2, LAT + 1000, L2.size()) / base2);
        }
    }
    // ---- Pitch Correction ----
    struct CP { const char* n; const char* sc; int key; double speed, amount; bool keep; double tune; };
    const std::vector<CP> CPRE = {{"subtle", "chrom", 0, 90, 60, true, 0}, {"light", "chrom", 0, 45, 100, true, 0}, {"major", "major", 0, 50, 100, true, 0}, {"minor", "minor", 9, 50, 100, true, 0},
        {"pent", "pentmaj", 0, 40, 100, true, 0}, {"hard", "chrom", 0, 1, 100, false, 0}, {"hardc", "major", 0, 1, 100, false, 0}, {"hardam", "minor", 9, 1, 100, false, 0},
        {"robot", "pentmin", 0, 1, 100, false, 0}, {"steps", "major", 0, 12, 100, true, 0}, {"rap", "minor", 0, 5, 100, true, 0}, {"a432", "chrom", 0, 30, 100, true, -32},
        {"pop", "chrom", 0, 25, 85, true, 0}, {"choir", "major", 0, 70, 70, true, 0}};
    const auto v = tone(455, 2.5, .25, 6);
    for (const auto& p : CPRE) {
        run<stft::PitchCorrect>(PC(p.sc, p.key, p.speed, p.amount, p.keep, p.tune), L, R, v, 128);
        const double lv = db(rms(L, b0, b1)) - db(rms(v, b0, b1));
        check(std::string("pcorr preset ") + p.n + ": finite, sound, level (dB vs dry)", finite(L) && finite(R) && rms(L, b0, b1) > 1e-3 && lv > -9 && lv < 6 && peak(L) < 2 && maxStep(L, 0, LAT + 2000) < .3, lv);
    }
    run<stft::PitchCorrect>(PC("chrom", 0, 1, 100), L, R, v, 128);
    { const double f = strongest(L, 420, 500, b0, b1); check("pcorr chromatic: 455 Hz is moved to A#4 466.2 Hz (Hz)", std::fabs(f - 466.16) < 3, f); }
    run<stft::PitchCorrect>(PC("major", 0, 1, 100), L, R, v, 128);
    { const double f = strongest(L, 420, 500, b0, b1); check("pcorr C major: 455 Hz is moved to A4 440 Hz (Hz)", std::fabs(f - 440) < 3, f); }
    run<stft::PitchCorrect>(PC("major", 2, 1, 100), L, R, v, 128);
    { const double f = strongest(L, 420, 500, b0, b1); check("pcorr D major (key 2): 455 Hz is moved to A4 440 Hz (Hz)", std::fabs(f - 440) < 3, f); }
    run<stft::PitchCorrect>("{\"scaleN\":\"chrom\",\"key\":0,\"speed\":1,\"amount\":100,\"keep\":true,\"tune\":0,\"cus\":true,\"mask\":[false,false,false,false,false,false,false,false,false,false,false,true]}", L, R, v, 128);
    { const double f = strongest(L, 420, 520, b0, b1); check("pcorr custom notes (only B): 455 Hz is moved to B4 493.9 Hz (Hz)", std::fabs(f - 493.88) < 4, f); }
    run<stft::PitchCorrect>(PC("chrom", 0, 1, 0), L, R, v, 128);
    { const double f = strongest(L, 420, 500, b0, b1); check("pcorr amount 0 leaves 455 Hz (Hz)", std::fabs(f - 455) < 3, f); }
    run<stft::PitchCorrect>(PC("chrom", 0, 1, 100, true, -32), L, R, v, 128);
    { const double f = strongest(L, 420, 500, b0, b1), want = 466.16 * std::exp2(-.32 / 12); check("pcorr tuning offset -32 ct: A# lands 32 cents low (Hz)", std::fabs(f - want) < 3, f); }
    {
        run<stft::PitchCorrect>(PC("chrom", 0, 40, 100), L, R, v, 128);
        const double base = maxStep(L, LAT + 1000, L.size());
        for (const auto& to : {PC("major", 0, 40, 100), PC("chrom", 0, 1, 100), PC("chrom", 0, 40, 0)}) {
            run<stft::PitchCorrect>(to, L2, R2, v, 128); const double base2 = std::max(base, maxStep(L2, LAT + 1000, L2.size()));
            run<stft::PitchCorrect>(PC("chrom", 0, 40, 100), L2, R2, v, 128, [&](stft::PitchCorrect& d, size_t i) { if (i == (size_t)(1.2 * SR) / 128 * 128) d.set(jv(to)); });
            check("pcorr turned while playing, no click (largest step / plain): " + to.substr(0, 40), finite(L2) && maxStep(L2, LAT + 1000, L2.size()) < base2 * 1.6 + .01, maxStep(L2, LAT + 1000, L2.size()) / base2);
        }
    }
    // ---- block sizes, repeatability ----
    run<stft::PitchCorrect>(PC("major", 0, 20, 100), L, R, v, 128);
    run<stft::PitchCorrect>(PC("major", 0, 20, 100), L2, R2, v, 128);
    check("pcorr two runs give the same bits (sum of differences)", diffSum(L, L2) == 0, diffSum(L, L2));
    for (int bl : {32, 512}) { run<stft::PitchCorrect>(PC("major", 0, 20, 100), L2, R2, v, bl); check("pcorr blocks of " + std::to_string(bl) + " give the same bits as 128", diffSum(L, L2) == 0, diffSum(L, L2)); }
    run<stft::Reson>(RS(60, 1.2, 8, 150, 12000, 10, 120, 12, "hard"), L, R, hv, 128);
    for (int bl : {32, 512}) { run<stft::Reson>(RS(60, 1.2, 8, 150, 12000, 10, 120, 12, "hard"), L2, R2, hv, bl); check("reson blocks of " + std::to_string(bl) + " give the same bits as 128", diffSum(L, L2) == 0, diffSum(L, L2)); }
    // ---- task NB 1.35: the display report (the meter line's "dr") of both pitch devices ----
    {
        float o[64]; uint32_t sq = 0, sq0 = 0; int n = 0; double lastF = 0, lastT = 0; int seqs = 0;
        run<stft::PitchCorrect>(PC("chrom", 0, 1, 100), L, R, v, 128, [&](stft::PitchCorrect& d, size_t) { n = d.drRead(o, sq); if (sq != sq0) { seqs++; sq0 = sq; } lastF = o[0]; lastT = o[1]; });
        check("pcorr dr: 3 numbers", n == 3, n);
        check("pcorr dr: about one report every 3 hops (reports in 2.5 s)", seqs > 70 && seqs < 85, seqs);
        check("pcorr dr: f0 = the input 455 Hz (Hz)", std::fabs(lastF - 455) < 4, lastF);
        check("pcorr dr: target note = A#4 (MIDI 70)", std::fabs(lastT - 70) < .01, lastT);
        run<stft::PitchShifter>(PS(7, 0, true), L, R, v, 128, [&](stft::PitchShifter& d, size_t) { n = d.drRead(o, sq); lastF = o[0]; lastT = o[1]; });
        const double m = 69 + 12 * std::log2(455.0 / 440);
        check("pshift dr: f0 = the input 455 Hz (Hz)", n == 3 && std::fabs(lastF - 455) < 4, lastF);
        check("pshift dr: the shifted note = input + 7 (MIDI)", std::fabs(lastT - (m + 7)) < .1, lastT);
        std::vector<float> sil(v.size(), 0.f);
        run<stft::PitchShifter>(PS(7, 0, true), L, R, sil, 128, [&](stft::PitchShifter& d, size_t) { d.drRead(o, sq); lastF = o[0]; });
        check("pshift dr: silence = no pitch (f0 0)", lastF == 0, lastF);
    }
    printf("stft_check: %s %d/%d\n", fails ? "FAIL" : "PASS", total - fails, total);
    return fails ? 1 : 0;
}
