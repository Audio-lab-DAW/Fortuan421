// dsp_check (task NB, N1/N5): 'does it work' checks of the shared DSP toolkit (native/dsp/). No references, no
// sound card. Prints one JSON object; exit code 1 when any check fails.
#include "../dsp/al_dsp.h"
#include "../dsp/al_biquad.h"
#include "../dsp/al_fft.h"
#include "../dsp/al_level.h"
#include "../dsp/al_peaks.h"
#include "../dsp/al_loudness.h"
#include "../dsp/al_resample.h"
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace al::dsp;
static const double SR = 48000;
static int fails = 0;
static std::string out;
static void check(const char* name, bool ok, double v) {
    char b[256]; snprintf(b, sizeof b, "%s\n  {\"check\":\"%s\",\"ok\":%s,\"value\":%.6g}", out.empty() ? "" : ",", name, ok ? "true" : "false", v);
    out += b; if (!ok) fails++;
}
// gain in dB of a sine through f (skips the first 0.2 s)
template <class F> static double sineGain(double hz, F&& f, double sr = SR) {
    double si = 0, so = 0; const int N = (int)(sr * 0.6), skip = (int)(sr * 0.2);
    for (int i = 0; i < N; i++) {
        const double x = 0.5 * std::sin(kTau * hz * i / sr), y = f(x);
        if (!std::isfinite(y)) return 999;
        if (i >= skip) { si += x * x; so += y * y; }
    }
    return 10 * std::log10(std::max(so, 1e-30) / si);
}
template <class F> static double usPerSecond(F&& f) {
    auto t0 = std::chrono::steady_clock::now(); double acc = 0;
    for (int i = 0; i < (int)SR; i++) acc += f(0.3 * std::sin(i * 0.01));
    auto t1 = std::chrono::steady_clock::now();
    if (acc == 12345.678) printf(" ");
    return std::chrono::duration<double, std::micro>(t1 - t0).count();
}

int main() {
    // ---- state-variable filter ----
    {
        Svf f; f.set(1000, 0.707, SR, Svf::LP);
        const double pass = sineGain(100, [&](double x) { return f.tickMode(x, Svf::LP); });
        f.reset(); const double stop = sineGain(10000, [&](double x) { return f.tickMode(x, Svf::LP); });
        check("svf_lp_pass_100Hz_dB", std::fabs(pass) < 0.1, pass);
        check("svf_lp_stop_10kHz_dB", stop < -38, stop);
        Svf h; h.set(1000, 0.707, SR, Svf::HP);
        const double hs = sineGain(100, [&](double x) { return h.tickMode(x, Svf::HP); });
        check("svf_hp_stop_100Hz_dB", hs < -38, hs);
        Svf b; b.set(2000, 1, SR, Svf::Bell, 6);
        const double bell = sineGain(2000, [&](double x) { return b.tickMode(x, Svf::Bell); });
        check("svf_bell_+6dB_at_centre", std::fabs(bell - 6) < 0.1, bell);
        Svf ls; ls.set(200, 0.707, SR, Svf::LowShelf, -9);
        const double shelf = sineGain(30, [&](double x) { return ls.tickMode(x, Svf::LowShelf); });
        check("svf_lowshelf_-9dB_at_30Hz", std::fabs(shelf + 9) < 0.5, shelf);
        // modulated every sample from 20 Hz to 20 kHz at high Q: stays finite and bounded
        Svf m; double peak = 0; Noise n;
        for (int i = 0; i < (int)SR; i++) {
            m.set(20 * std::pow(1000.0, 0.5 + 0.5 * std::sin(i * 0.002)), 20, SR, Svf::LP);
            const double y = m.tickMode(n.next() * 0.5, Svf::LP);
            peak = std::max(peak, std::isfinite(y) ? std::fabs(y) : 1e9);
        }
        check("svf_fast_sweep_bounded", peak < 50, peak);
    }
    // ---- ladder ----
    {
        Ladder l; l.set(1000, 0, SR);
        const double pass = sineGain(60, [&](double x) { return l.tick(x); });
        l.reset(); const double stop = sineGain(8000, [&](double x) { return l.tick(x); });
        check("ladder_pass_60Hz_dB", pass > -1.5 && pass < 0.5, pass);
        check("ladder_24dB_per_octave_at_8kHz", stop < -65, stop);
        // self-oscillation: a click, then it sings on its own, bounded
        Ladder s; s.set(880, 1.02, SR); double pk = 0, late = 0;
        for (int i = 0; i < (int)SR; i++) { const double y = s.tick(i == 0 ? 0.5 : 0); pk = std::max(pk, std::fabs(y)); if (i > SR * 0.9) late = std::max(late, std::fabs(y)); }
        check("ladder_self_oscillates", late > 0.05, late);
        check("ladder_self_osc_bounded", pk < 2 && std::isfinite(pk), pk);
    }
    // ---- oscillator ----
    {
        Osc o; o.setFreq(110, SR); double mn = 0, mx = 0, sum = 0, s2 = 0; const int N = (int)SR;
        for (int i = 0; i < N; i++) { const double y = o.tick(Osc::Saw); mn = std::min(mn, y); mx = std::max(mx, y); sum += y; s2 += y * y; }
        check("osc_saw_dc", std::fabs(sum / N) < 0.01, sum / N);
        check("osc_saw_rms", std::fabs(std::sqrt(s2 / N) - 0.577) < 0.02, std::sqrt(s2 / N));
        check("osc_saw_bounded", mx < 1.2 && mn > -1.2, mx);
        // aliasing: a 7.3 kHz saw; energy away from its harmonics (aliases) relative to the total, by DFT bins
        auto aliasRatio = [](bool blep) {
            const int N = 16384; std::vector<double> y(N); double ph = 0, dt = 7300.0 / SR;
            for (int i = 0; i < N; i++) { y[i] = 2 * ph - 1 - (blep ? polyBlep(ph, dt) : 0); ph += dt; if (ph >= 1) ph -= 1; }
            // energy at a non-harmonic frequency band (3.1 kHz .. 3.5 kHz, below the fundamental): only aliases live there
            double e = 0, tot = 0;
            for (int k = 1; k < N / 2; k += 3) {
                double re = 0, im = 0;
                for (int i = 0; i < N; i += 1) { const double w = 0.5 - 0.5 * std::cos(kTau * i / N); re += y[i] * w * std::cos(kTau * k * i / N); im -= y[i] * w * std::sin(kTau * k * i / N); }
                const double p = re * re + im * im, hz = k * SR / N; tot += p;
                if (hz > 3100 && hz < 3500) e += p;
                if (k > 1800) break;
            }
            return 10 * std::log10(e / tot);
        };
        const double naive = aliasRatio(false), bl = aliasRatio(true);
        check("osc_polyblep_cuts_aliasing_dB", bl < naive - 10, bl - naive);
        Lfo l; l.setRate(2, SR); double lm = 0;
        for (int i = 0; i < (int)SR; i++) lm = std::max(lm, std::fabs(l.tick(Lfo::Sine)));
        check("lfo_sine_peak", std::fabs(lm - 1) < 0.01, lm);
    }
    // ---- oversampling ----
    {
        Oversample2x<16> os;
        const double pass = sineGain(1000, [&](double x) { return os.process(x, [](double v) { return v; }); });
        check("os2x_passband_1kHz_dB", std::fabs(pass) < 0.01, pass);
        os.reset();
        const double edge = sineGain(19000, [&](double x) { return os.process(x, [](double v) { return v; }); });
        check("os2x_passband_19kHz_dB", std::fabs(edge) < 0.1, edge);
        // an impulse comes out exactly `latency` frames later (the round trip's peak)
        os.reset(); int at = -1; double best = 0;
        for (int i = 0; i < 200; i++) { const double y = os.process(i == 0 ? 1 : 0, [](double v) { return v; }); if (std::fabs(y) > best) { best = std::fabs(y); at = i; } }
        check("os2x_latency_frames", at == Oversample2x<16>::latency(), at);
        // down sampler rejects what lies above the outer Nyquist: a 30 kHz tone at 96 kHz
        Down2x<16> d; double so = 0; const int N = 48000;
        for (int i = 0; i < N; i++) { const double a = std::sin(kTau * 30000 * (2 * i) / 96000.0), b = std::sin(kTau * 30000 * (2 * i + 1) / 96000.0); const double y = d.process(a, b); if (i > 1000) so += y * y; }
        const double rej = 10 * std::log10(so / ((N - 1001) * 0.5));
        check("os2x_down_rejects_30kHz_dB", rej < -75, rej);
        // a hard clip at 2x aliases less than at 1x: tone at 5.1 kHz, clipped hard, energy at 600 Hz (an alias spot)
    }
    // ---- smoother and ramp ----
    {
        Smoother s; s.setTime(10, SR); s.snap(0); s.set(1); int n99 = 0;
        for (int i = 0; i < (int)SR; i++) if (s.tick() >= 0.99 && !n99) n99 = i;
        check("smoother_99pct_ms", std::fabs(n99 / SR * 1000 - 46) < 2, n99 / SR * 1000);
        Ramp r; r.setTime(5, SR); r.snap(0); r.set(1); int n = 0; while (r.moving()) { r.tick(); n++; }
        check("ramp_exact_length", n == 240 && r.v == 1, n);
    }
    // ---- envelopes ----
    {
        Adsr e; e.setSampleRate(SR); e.set(0.01, 0.1, 0.5, 0.2, 0.6); e.gateOn();
        int tPeak = -1; double pk = 0;
        for (int i = 0; i < (int)(SR * 0.5); i++) { const double v = e.tick(); if (v > pk) { pk = v; tPeak = i; } }
        check("adsr_attack_ms", std::fabs(tPeak / SR * 1000 - 10) < 1, tPeak / SR * 1000);
        check("adsr_sustain", std::fabs(e.v - 0.5) < 1e-9, e.v);
        e.gateOff(); int tr = 0; while (e.active() && tr < SR) { e.tick(); tr++; }
        check("adsr_release_ms", std::fabs(tr / SR * 1000 - 200) < 5, tr / SR * 1000);
        // a retrigger mid-release continues from where it is (no jump)
        e.gateOn(); for (int i = 0; i < 2000; i++) e.tick(); e.gateOff(); for (int i = 0; i < 500; i++) e.tick();
        const double before = e.v; e.gateOn(); const double after = e.tick();
        check("adsr_retrigger_no_jump", std::fabs(after - before) < 0.01, after - before);
        Adsr lin; lin.setSampleRate(SR); lin.set(0.001, 0.05, 0.3, 0.05, 0); lin.gateOn(); double mx = 0;
        for (int i = 0; i < 9600; i++) mx = std::max(mx, lin.tick());
        check("adsr_linear_peak", std::fabs(mx - 1) < 1e-9 && std::fabs(lin.v - 0.3) < 1e-9, mx);
        Follower f; f.set(1, 100, SR); double v = 0;
        for (int i = 0; i < 4800; i++) v = f.tickPeak(0.8);
        check("follower_peak_reaches", std::fabs(v - 0.8) < 1e-3, v);
        for (int i = 0; i < 4800; i++) v = f.tickPeak(0);   // 100 ms: 1/e
        check("follower_release_tau", std::fabs(v / 0.8 - 0.3679) < 0.01, v / 0.8);
    }
    // ---- saturation ----
    {
        Adaa a; a.setCurve(Adaa::Tanh); double mx = 0; bool fin = true;
        for (int i = 0; i < (int)SR; i++) { const double y = a.tick(8 * std::sin(kTau * 3000 * i / SR)); mx = std::max(mx, std::fabs(y)); fin &= std::isfinite(y); }
        check("adaa_tanh_bounded", mx <= 1.0 + 1e-9 && fin, mx);
        Adaa h; h.setCurve(Adaa::Hard); double small = 0;
        h.tick(0); for (int i = 1; i < 100; i++) small = std::max(small, std::fabs(h.tick(0.3 * std::sin(i * 0.05)) - 0.3 * std::sin((i - 0.5) * 0.05)));
        check("adaa_hard_linear_below_1", small < 1e-3, small);
        check("sat_soft_continuous_at_1.5", std::fabs(sat::soft(1.4999999) - 1) < 1e-6, sat::soft(1.4999999));
    }
    // ---- delay line ----
    {
        DelayLine d; d.allocate(48000); for (int i = 0; i < 1000; i++) d.push(i);
        check("delay_whole", d.at(10) == 990, d.at(10));
        check("delay_fraction", std::fabs(d.read(10.5) - 989.5) < 1e-9, d.read(10.5));
    }
    // ---- denormals: an impulse, then 20 s of silence through every recursive block, nothing tiny left ----
    {
        Svf s; s.set(200, 0.7, SR, Svf::LP); Ladder l; l.set(300, 0.5, SR); OnePole o; o.set(50, SR); DcBlock dc; Follower f; f.set(1, 50, SR);
        for (int i = 0; i < (int)(SR * 20); i++) { const double x = i == 0 ? 1 : 0; s.tickMode(x, Svf::LP); l.tick(x); o.tick(x); dc.tick(x); f.tickPeak(x); }
        const bool zero = s.ic1 == 0 && s.ic2 == 0 && l.s[3] == 0 && o.s == 0 && dc.y1 == 0 && f.env == 0;
        check("denormal_state_flushed_to_zero", zero, zero);
    }
    // ---- CPU: microseconds for one second of mono audio ----
    {
        Svf s; s.set(800, 2, SR); Ladder l; l.set(800, 0.6, SR); Oversample2x<16> os; Adaa a;
        const double us1 = usPerSecond([&](double x) { s.tick(x); return s.lp; });
        const double us2 = usPerSecond([&](double x) { return l.tick(x); });
        const double us3 = usPerSecond([&](double x) { return os.process(x, [&](double v) { return std::tanh(3 * v); }); });
        const double us4 = usPerSecond([&](double x) { return a.tick(3 * x); });
        check("cpu_svf_us_per_s", us1 < 20000, us1);
        check("cpu_ladder_us_per_s", us2 < 40000, us2);
        check("cpu_os2x_tanh_us_per_s", us3 < 60000, us3);
        check("cpu_adaa_us_per_s", us4 < 60000, us4);
    }
    // ---- the shared FFT (al_fft.h) against the definition, and back ----
    {
        double worst = 0, back = 0;
        for (size_t n : {8, 256, 1024, 1920, 4096}) {
            RealFft<double> f(n); std::vector<double> x(n), y(n); std::vector<std::complex<double>> X(f.bins());
            for (size_t i = 0; i < n; i++) x[i] = std::sin(i * 0.37) + 0.5 * std::cos(i * i * 0.01) + (i % 7 == 3 ? 0.3 : 0);
            f.forward(x.data(), X.data());
            for (size_t k : {(size_t)0, (size_t)1, n / 4 + 1, n / 2 - 1, n / 2}) {
                std::complex<double> s = 0; for (size_t i = 0; i < n; i++) s += x[i] * std::polar(1.0, -kTau * (double)(k * i % n) / (double)n);
                worst = std::max(worst, std::abs(s - X[k]) / n);
            }
            f.inverse(X.data(), y.data());
            for (size_t i = 0; i < n; i++) back = std::max(back, std::fabs(x[i] - y[i]));
        }
        check("fft: bins equal the plain sum", worst < 1e-13, worst);
        check("fft: inverse gives the input back", back < 1e-13, back);
    }
    // ---- the shared converter (al_resample.h): a tone keeps its level and place, one above the new top vanishes ----
    {
        auto tone = [](double from, double to, double hz, double& level) {   // returns the rest (dB) once the tone is taken out
            const size_t n = (size_t)from, m = (size_t)to; std::vector<float> x(n), y(m);
            for (size_t i = 0; i < n; i++) x[i] = (float)(0.5 * std::sin(kTau * hz * i / from));
            resample(x.data(), n, 1, from, to, y.data(), m);
            const size_t a = m / 4, b = a + m / 2; double e = 0, p = 0;
            for (size_t i = a; i < b; i++) { const double s = hz < to / 2 ? 0.5 * std::sin(kTau * hz * i / to) : 0; e += (y[i] - s) * (y[i] - s); p += (double)y[i] * y[i]; }
            level = 10 * std::log10(p / (b - a) / 0.125 + 1e-20);
            return 10 * std::log10(e / (b - a) / 0.125 + 1e-20);
        };
        double lv, worst = -200;
        for (double hz : {100.0, 1000.0, 10000.0, 18000.0}) { worst = std::max(worst, tone(44100, 48000, hz, lv)); worst = std::max(worst, tone(48000, 44100, hz, lv)); worst = std::max(worst, tone(96000, 48000, hz, lv)); }
        check("resample: tones to 18 kHz stay the same (dB of the difference)", worst < -80, worst);
        tone(44100, 48000, 19800, lv); check("resample: 19.8 kHz at 44.1 kHz keeps its level (dB)", std::fabs(lv) < 0.1, lv);
        tone(48000, 44100, 23000, lv); check("resample: above the new top is gone (dB)", lv < -80, lv);
        tone(44100, 47999.5, 10000, lv); check("resample: an odd ratio keeps the level (dB)", std::fabs(lv) < 0.01, lv);
        std::vector<float> dc(3000, 0.25f), y(3265); resample(dc.data(), dc.size(), 1, 44100, 48000, y.data(), y.size());
        check("resample: a steady level stays", std::fabs(y[1600] - 0.25f) < 1e-6, y[1600]);
        resample(dc.data(), 5, 1, 44100, 48000, y.data(), y.size());
        check("resample: silence after the end", y[3000] == 0, y[3000]);
    }
    // ---- the complex transform: against the plain sum, and there and back (352 = Cortex's size at 44.1 kHz) ----
    for (int n : {64, 352, 2048}) {
        ComplexFft<double> f(n); std::vector<double> re(n), im(n);
        for (int i = 0; i < n; i++) { re[i] = std::sin(i * 0.7) + 0.3 * std::cos(i * i * 0.01); im[i] = std::cos(i * 0.31) - 0.2; }
        const std::vector<double> r0 = re, i0 = im; f.run(re.data(), im.data(), false);
        double worst = 0, back = 0;
        for (int k : {0, 1, 7, n / 2, n - 3}) {
            double a = 0, b = 0;
            for (int i = 0; i < n; i++) { const double w = -2 * 3.14159265358979323846 * ((long long)k * i % n) / n, c = std::cos(w), d = std::sin(w); a += r0[i] * c - i0[i] * d; b += r0[i] * d + i0[i] * c; }
            worst = std::max({worst, std::fabs(a - re[k]), std::fabs(b - im[k])});
        }
        f.run(re.data(), im.data(), true);
        for (int i = 0; i < n; i++) back = std::max({back, std::fabs(re[i] - r0[i]), std::fabs(im[i] - i0[i])});
        check("complex FFT: every bin as the plain sum", worst < 1e-9, worst);
        check("complex FFT: there and back", back < 1e-12, back);
    }
    // ---- the shared biquad (al_biquad.h) ----
    {
        Biquad b = Biquad::bell(1000, 1, 6, SR); double g = sineGain(1000, [&](double x) { return b.run(x); });
        check("biquad: bell +6 dB at its centre", std::fabs(g - 6) < 0.05, g);
        b = Biquad::lowShelf(200, 0.707, -9, SR); g = sineGain(30, [&](double x) { return b.run(x); });
        check("biquad: low shelf -9 dB far below", std::fabs(g + 9) < 0.1, g);
        b = Biquad::highShelf(4000, 0.707, 5, SR); g = sineGain(18000, [&](double x) { return b.run(x); });
        check("biquad: high shelf +5 dB far above", std::fabs(g - 5) < 0.1, g);
        b = Biquad::lowpass(1000, std::sqrt(0.5), SR); g = sineGain(1000, [&](double x) { return b.run(x); });
        check("biquad: low pass -3 dB at its corner", std::fabs(g + 3.01) < 0.05, g);
        b = Biquad::highpass(1000, std::sqrt(0.5), SR); g = sineGain(100, [&](double x) { return b.run(x); });
        check("biquad: high pass -40 dB a decade below", std::fabs(g + 40) < 0.5, g);
        b = Biquad::bandpass(1000, 4, SR); g = sineGain(1000, [&](double x) { return b.run(x); });
        check("biquad: band pass 0 dB at its centre", std::fabs(g) < 0.05, g);
        b = Biquad::allpass(700, 0.7, SR); g = sineGain(1000, [&](double x) { return b.run(x); });
        check("biquad: all-pass keeps the level", std::fabs(g) < 0.05, g);
    }
    // ---- loudness and true peak (al_loudness.h) ----
    for (double sr : {44100.0, 48000.0, 96000.0}) {   // EBU Tech 3341: 1 kHz on both channels reads its own dBFS
        const size_t n = (size_t)(sr * 5); std::vector<float> x(n); for (size_t i = 0; i < n; i++) x[i] = (float)(std::pow(10, -23 / 20.0) * std::sin(kTau * 1000 * i / sr));
        const double st = integratedLufs(x.data(), x.data(), n, sr), mo = integratedLufs(x.data(), nullptr, n, sr);
        check("loudness: 1 kHz at -23 dBFS reads -23 LUFS", std::fabs(st + 23) < 0.1, st);
        check("loudness: on one channel 3 LU less", std::fabs(st - mo - 3.01) < 0.01, mo);
        LoudnessMeter m(sr); for (size_t i = 0; i < n; i++) m.push(x[i], x[i]);
        check("loudness: the running meter and the whole buffer agree", m.integrated() == st && std::fabs(m.momentary() - st) < 0.05 && std::fabs(m.shortTerm() - st) < 0.05, m.shortTerm());
        const double s = integratedLufs(x.data(), x.data(), (size_t)(sr * 0.2), sr);
        check("loudness: a 200 ms sound is measured too", std::fabs(s + 23) < 0.5, s);
    }
    {
        const size_t n = 48000; std::vector<float> x(n), env(n, 0.f); for (size_t i = 0; i < n; i++) x[i] = (float)(0.5 * std::sin(kPi / 2 * i + kPi / 4) * std::sin(kPi * i / n));
        truePeakEnvelope(x.data(), n, env.data());
        const double sp = peak(x.data(), n), tp = peak(env.data(), n);
        check("true peak: a tone at sr / 4 between its samples (dBTP)", std::fabs(gainToDb(tp) + 6.02) < 0.3 && gainToDb(sp) < -8.9, gainToDb(tp));
        bool over = true; for (size_t i = 0; i < n; i++) over = over && env[i] >= std::fabs(x[i]) - 1e-7f;
        check("true peak: the envelope is never under the samples", over, 0);
        check("loudness: silence", integratedLufs(std::vector<float>(n).data(), nullptr, n, SR) == kNoLoudness, 0);
        double s = 0; float p = 0; for (size_t i = 0; i < 1003; i++) { s += (double)x[i + 5] * x[i + 5]; p = std::max(p, std::fabs(x[i + 5])); }
        check("level: peak and power of an odd run", peak(x.data() + 5, 1003) == p && std::fabs(sumSquares(x.data() + 5, 1003) - s) < 1e-12 * s, p);
    }
    // ---- waveform levels (al_peaks.h) ----
    {
        const size_t n = 100003; std::vector<float> l(n), r(n); uint32_t g = 7;
        for (size_t i = 0; i < n; i++) { g = g * 1664525 + 1013904223; l[i] = (float)((int32_t)g / 2147483648.0 * (i % 5000) / 5000); r[i] = 0.3f * l[i]; }
        for (bool stereo : {false, true}) {
            PeakLevels p; p.build(l.data(), stereo ? r.data() : nullptr, n);
            bool same = p.levels.size() > 4 && p.levels.back().n() <= PeakLevels::kStep;
            for (auto& v : p.levels) {
                const size_t per = (size_t)v.frames;
                same = same && (size_t)v.n() == (n + per - 1) / per;
                for (int b = 0; same && b < v.n(); b++) {
                    float lo = 0, hi = 0;
                    for (size_t i = b * per; i < std::min(n, (b + 1) * per); i++) { const float x = stereo ? 0.5f * (l[i] + r[i]) : l[i]; lo = std::min(lo, x); hi = std::max(hi, x); }
                    same = v.mm[2 * b] == peak16(lo) && v.mm[2 * b + 1] == peak16(hi);
                }
            }
            check("waveform levels: every pair is the lowest and highest sample", same, (double)p.levels.size());
        }
        {   // the loudness beside the peaks: a steady tone fills its peak, one short click hardly shows, silence is 0
            const size_t m = 96000; std::vector<float> t(m), k(m);
            for (size_t i = 0; i < m; i++) t[i] = 0.5f * std::sin(6.283185307f * 440 * (float)i / 48000);
            k[48000] = 1;
            PeakLevels a, b; a.build(t.data(), nullptr, m, 48000); b.build(k.data(), nullptr, m, 48000);
            bool ok = true;
            for (auto& v : a.levels) { ok = ok && (int)v.loud.size() == v.n(); for (auto q : v.loud) ok = ok && std::fabs(q / 32767.0 - 0.5) < 0.02; }
            check("waveform levels: a steady tone is as loud as its peak", ok, a.levels[0].loud[700] / 32767.0);
            const auto& c = b.levels[0]; const int at = 48000 / 64;
            check("waveform levels: a click has a high peak and little loudness, around it on both sides", c.mm[2 * at + 1] == 32767 && c.loud[at] > 0 && c.loud[at] < 2500 && c.loud[at - 5] == c.loud[at + 5] && c.loud[at - 40] == 0 && c.loud[at + 40] == 0, c.loud[at] / 32767.0);
        }
        {   // how hard a hit lands
            const size_t m = 48000 * 3; std::vector<float> t(m), k(m), z(m), d(m); uint32_t s = 5;
            for (size_t i = 0; i < m; i++) {
                s = s * 1664525 + 1013904223;
                t[i] = 0.5f * std::sin(6.283185307f * 110 * (float)i / 48000);
                z[i] = 0.3f * (float)((int32_t)s / 2147483648.0);
                d[i] = 0.8f * std::exp(-(float)(i % 24000) / 48000 * 18) * std::sin(6.283185307f * 90 * (float)(i % 24000) / 48000);
            }
            const std::vector<size_t> at = {12000, 50000, 100001};
            for (size_t i : at) k[i] = 0.9f;
            auto most = [&](const std::vector<float>& x, double a, double b) { PeakLevels q; q.build(x.data(), nullptr, m, 48000); return q.impact(a, b); };
            check("impact: a steady tone and silence have none, steady noise next to none", most(t, 0, m) == 0 && most(std::vector<float>(m), 0, m) == 0 && most(z, 0, m) < 0.2f, most(z, 0, m));
            bool ok = true; float before = 0, after = 1, tail = 0;
            for (size_t i : at) {
                after = std::min(after, most(k, (double)i, (double)i + 480)); before = std::max(before, most(k, (double)i - 4000, (double)i - 1600));
                tail = std::max(tail, most(k, (double)i + 48000 * 0.17, (double)i + 48000 * 0.18));
            }
            check("impact: full at a click", after >= 0.8f, after);
            check("impact: none just before a click, a third 170 ms after it", before < 0.1f && tail > 0.2f && tail < 0.45f, tail);
            for (size_t i = 0; i < m; i += 24000) ok = ok && most(d, (double)i, (double)i + 960) > 0.8f;
            check("impact: every drum of a loop, the one it starts on too", ok, most(d, 0, 480));
        }
        PeakLevels p; check("waveform levels: nothing built, nothing to draw", !p.pick(100), 0);
        p.build(l.data(), nullptr, n); bool fit = p.pick(1) == &p.levels[0];
        for (double f = 45; f < 60000; f *= 1.1) { const double w = p.pick(f)->frames / f; fit = fit && w <= 1.5 && (w > 1.5 / PeakLevels::kStep - 1e-9 || p.pick(f) == &p.levels.back()); }
        check("waveform levels: 0.375 to 1.5 pixels per pair", fit, 0);
    }
    printf("{\"tool\":\"dsp_check\",\"ok\":%s,\"failed\":%d,\"checks\":[%s\n]}\n", fails ? "false" : "true", fails, out.c_str());
    return fails ? 1 : 0;
}
