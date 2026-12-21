// Fortuan Native (task NGP, worker spectral): the small DSP kit of the repair devices and the spectral editor: a radix-2
// FFT, Hann windows and one STFT pass that hands every frame's power to a callback which writes per-bin gains (the same
// gains for every channel, like the page's cdrWStft), then overlap-adds the result. No library; a few hundred lines.
#pragma once
#include <cmath>
#include <complex>
#include <cstdint>
#include <functional>
#include <vector>

namespace fn::spectral {

using Chans = std::vector<std::vector<float>>;  // channels of equal length (1 = mono, 2 = stereo)
constexpr double kPi = 3.14159265358979323846;

// In-place complex FFT, n = power of two. inverse = true also divides by n.
class Fft {
 public:
  explicit Fft(int n = 0) { init(n); }
  void init(int n);
  int size() const { return fN; }
  void run(double* re, double* im, bool inverse) const;

 private:
  int fN = 0;
  std::vector<int> fRev;
  std::vector<double> fCos, fSin;
};

std::vector<double> hann(int n);  // periodic Hann
inline bool isPow2(int n) { return n > 0 && (n & (n - 1)) == 0; }

// One STFT pass over [lo, hi) of every channel (hi < 0 = the end). Frame f starts at lo - n + hop + f * hop, so the range is
// fully covered. P = the mean power per bin over the channels (h + 1 bins, h = n / 2), G = the gains (start at 1).
// fn returns false when it left G at 1 (the frame is copied without an inverse FFT). Samples outside [lo, hi) stay as they were.
// want(f) = false skips the frame entirely (it keeps the original there): speeds up edits that touch a small part.
using FrameFn = std::function<bool(int frame, int64_t pos, const float* P, float* G)>;
void stftGains(Chans& ch, int n, int hop, const FrameFn& fn, int64_t lo = 0, int64_t hi = -1,
               const std::function<bool(int frame)>& want = {});

// Plain magnitude STFT of the mono mix for pictures and analysis: frames x (n/2 + 1) power values (not dB).
struct Spectrogram {
  int n = 2048, hop = 512, frames = 0, bins = 0;
  double sr = 48000;
  std::vector<float> pow;  // frames * bins
  float at(int f, int k) const { return pow[(size_t)f * bins + k]; }
};
Spectrogram spectrogram(const Chans& ch, double sr, int n, int hop, int64_t lo = 0, int64_t hi = -1);

// helpers for tests and pictures
double rmsDb(const std::vector<float>& x, int64_t a = 0, int64_t b = -1);           // dBFS of the RMS
double toneDb(const std::vector<float>& x, double sr, double hz, int64_t a = 0, int64_t b = -1);  // Goertzel amplitude in dB
inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }

}  // namespace fn::spectral
