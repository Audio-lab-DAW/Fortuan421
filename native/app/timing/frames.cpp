// Fortuan Native: see frames.h.
#include "timing/frames.h"

#include <algorithm>
#include <cmath>
#include <complex>

#include "../../dsp/al_fft.h"

namespace fn::timing {

Frames framesOf(const float* L, const float* R, size_t n, double sr, double hop) {
  Frames f;
  f.hop = hop;
  if (!L || !n || sr <= 0) return f;
  if (!R) R = L;
  size_t N = 256;
  while (N < sr * 0.02) N *= 2;  // 21 ms at 48 kHz
  al::dsp::RealFft<float> fft(N);
  std::vector<float> w(N), x(N);
  std::vector<std::complex<float>> X(N / 2 + 1);
  for (size_t i = 0; i < N; ++i) w[i] = 0.5f - 0.5f * std::cos(6.2831853f * (float)i / (float)N);
  std::vector<size_t> edge(Frames::kBands + 1);
  for (int b = 0; b <= Frames::kBands; ++b) {
    const double hz = 80 * std::pow(100.0, (double)b / Frames::kBands);
    edge[(size_t)b] = std::min(N / 2, (size_t)std::lround(hz * (double)N / sr));
    if (b && edge[(size_t)b] <= edge[(size_t)b - 1]) edge[(size_t)b] = std::min(N / 2, edge[(size_t)b - 1] + 1);
  }
  edge[0] = 1;  // a kick or a low bass note is in the lowest band too
  const int count = (int)((double)n / sr / hop) + 1;
  f.band.resize((size_t)count * Frames::kBands);
  f.level.resize((size_t)count);
  const float g = 4.f / ((float)N * (float)N);
  for (int k = 0; k < count; ++k) {
    const long a = std::lround(k * hop * sr) - (long)N / 2;
    for (size_t i = 0; i < N; ++i) {
      const long q = a + (long)i;
      x[i] = q < 0 || q >= (long)n ? 0.f : (L[q] + R[q]) * 0.5f * w[i];
    }
    fft.forward(x.data(), X.data());
    float all = 0;
    for (int b = 0; b < Frames::kBands; ++b) {
      float e = 0;
      for (size_t i = edge[(size_t)b]; i < edge[(size_t)b + 1]; ++i) e += al::dsp::power(X[i]);
      all += e;
      f.band[(size_t)k * Frames::kBands + (size_t)b] = 10.f * std::log10(e * g + 1e-10f);
    }
    f.level[(size_t)k] = 10.f * std::log10(all * g + 1e-10f);
  }
  return f;
}

}  // namespace fn::timing
