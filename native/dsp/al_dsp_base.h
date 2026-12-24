// AudioLab's shared DSP toolkit (task NB, streamline N1): the small things every device and instrument uses.
// Written fresh for AudioLab (no third-party code, AudioLab's own licence). Header only, no allocation, no locks:
// everything here may run on the audio thread. State is double, samples in and out are float or double.
//   al_dsp_base.h     constants, conversions, denormal flush, noise, DC blocker
//   al_smooth.h       parameter smoothers (one pole, linear ramp)
//   al_filters.h      TPT state-variable filter (all modes), one-pole filters, the ZDF ladder
//   al_osc.h          PolyBLEP oscillator, LFO
//   al_oversample.h   halfband FIR, 2x up and down samplers
//   al_env.h          ADSR, AR, envelope follower (peak and RMS)
//   al_sat.h          saturation curves, with first-order antiderivative anti-aliasing
//   al_delayline.h    a delay line with fractional (cubic) reads
//   al_dsp.h          all of the above
// Included one by one:
//   al_biquad.h       fixed biquads (RBJ shapes)
//   al_halfband.h     2x and 4x by an IIR halfband (no latency)
//   al_v2.h           two doubles side by side in one register
//   al_level.h        peak and power of a run of samples
//   al_peaks.h        waveform levels: min / max pairs at every zoom
//   al_loudness.h     LUFS (momentary, short-term, integrated, range) and true peak: the one meter
// Not for the audio thread (tables, buffers), included one by one:
//   al_fft.h          the real FFT for analysis, stems, spectral editing and render jobs
//   al_resample.h     whole buffers from one sample rate to another
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace al {
namespace dsp {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTau = 2 * kPi;

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double mtof(double note) { return 440.0 * std::exp2((note - 69.0) / 12.0); }
inline double dbToGain(double db) { return std::pow(10.0, db * 0.05); }
inline double gainToDb(double g) { return 20.0 * std::log10(std::max(g, 1e-12)); }
// a time constant (seconds to reach 1 - 1/e) as a one-pole coefficient
inline double tauCoef(double sec, double sr) { return sec <= 0 ? 0.0 : std::exp(-1.0 / (sec * sr)); }
// values this small are zero: keeps denormals (and their CPU stalls) out of recursive state
inline double flush(double v) { return (v > -1e-24 && v < 1e-24) ? 0.0 : v; }
inline bool finite(double v) { return std::isfinite(v); }

// white noise in [-1, 1); the same numbers for the same seed (xorshift32)
struct Noise {
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
    double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double)s * (2.0 / 4294967296.0) - 1.0; }
};

// DC blocker: one zero at DC, one pole just inside (about 10 Hz at 48 kHz with the default)
struct DcBlock {
    double r = 0.9987, x1 = 0, y1 = 0;
    void setCutoff(double hz, double sr) { r = std::exp(-kTau * hz / sr); }
    void reset() { x1 = y1 = 0; }
    double tick(double x) { const double y = x - x1 + r * y1; x1 = x; y1 = flush(y); return y; }
};

// equal-power pan, p in [-1, 1]
inline void panGains(double p, double& gl, double& gr) {
    const double a = (clampd(p, -1, 1) + 1) * 0.25 * kPi;
    gl = std::cos(a); gr = std::sin(a);
}

}  // namespace dsp
}  // namespace al
