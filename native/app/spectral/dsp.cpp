#include "spectral/dsp.h"
#include "../../dsp/al_level.h"
#include "../../dsp/al_fft.h"

#include <algorithm>
#include <cmath>

namespace fn::spectral {

std::vector<double> hann(int n) {
  std::vector<double> w(n);
  for (int i = 0; i < n; ++i) w[i] = 0.5 - 0.5 * std::cos(2 * kPi * i / n);
  return w;
}

void stftGains(Chans& ch, int n, int hop, const FrameFn& fn, int64_t lo, int64_t hi, const std::function<bool(int)>& want) {
  if (ch.empty() || !isPow2(n) || hop <= 0) return;
  const int64_t L = (int64_t)ch[0].size();
  if (hi < 0 || hi > L) hi = L;
  lo = std::max<int64_t>(0, lo);
  if (hi <= lo) return;
  const int h = n / 2, C = (int)ch.size();
  al::dsp::RealFft<double> fft(n);
  std::vector<double> w = hann(n);
  const int64_t start = lo - n + hop;
  const int frames = (int)((hi - start + hop - 1) / hop);
  const int64_t len = hi - lo;
  std::vector<std::vector<double>> acc(C, std::vector<double>((size_t)len, 0.0));
  std::vector<double> wsum((size_t)len, 0.0);
  std::vector<char> touched((size_t)len, 0);
  std::vector<std::vector<double>> re(C, std::vector<double>(n));
  std::vector<std::vector<std::complex<double>>> X(C, std::vector<std::complex<double>>(h + 1));
  std::vector<float> P(h + 1), G(h + 1);
  for (int f = 0; f < frames; ++f) {
    const int64_t pos = start + (int64_t)f * hop;
    if (want && !want(f)) continue;
    std::fill(P.begin(), P.end(), 0.f);
    for (int c = 0; c < C; ++c) {
      const float* x = ch[c].data();
      for (int i = 0; i < n; ++i) {
        int64_t q = pos + i;
        re[c][i] = q >= 0 && q < L ? x[q] * w[i] : 0.0;
      }
      fft.forward(re[c].data(), X[c].data());
      for (int k = 0; k <= h; ++k) P[k] += float(al::dsp::power(X[c][k]) / C);
    }
    std::fill(G.begin(), G.end(), 1.f);
    bool changed = fn(f, pos, P.data(), G.data());
    for (int c = 0; c < C; ++c) {
      if (changed) {
        for (int k = 0; k <= h; ++k) X[c][k] *= (double)G[k];
        fft.inverse(X[c].data(), re[c].data());
      }
      for (int i = 0; i < n; ++i) {
        int64_t q = pos + i - lo;
        if (q < 0 || q >= len) continue;
        acc[c][q] += re[c][i] * w[i];
        if (c == 0) { wsum[q] += w[i] * w[i]; touched[q] = 1; }
      }
    }
  }
  for (int c = 0; c < C; ++c) {
    float* x = ch[c].data();
    for (int64_t q = 0; q < len; ++q)
      if (touched[q] && wsum[q] > 1e-9) x[lo + q] = (float)(acc[c][q] / wsum[q]);
  }
}

Spectrogram spectrogram(const Chans& ch, double sr, int n, int hop, int64_t lo, int64_t hi) {
  Spectrogram s;
  s.n = n; s.hop = hop; s.sr = sr; s.bins = n / 2 + 1;
  if (ch.empty() || !isPow2(n)) return s;
  const int64_t L = (int64_t)ch[0].size();
  if (hi < 0 || hi > L) hi = L;
  if (hi <= lo) return s;
  s.frames = (int)std::max<int64_t>(1, (hi - lo + hop - 1) / hop);
  s.pow.assign((size_t)s.frames * s.bins, 0.f);
  al::dsp::RealFft<double> fft(n);
  std::vector<double> w = hann(n), re(n);
  std::vector<std::complex<double>> X(s.bins);
  const double norm = 4.0 / ((double)n * n * 0.25);  // a full-scale sine reads about 1 (0 dB)
  for (int f = 0; f < s.frames; ++f) {
    int64_t pos = lo + (int64_t)f * hop - n / 2;
    for (int i = 0; i < n; ++i) {
      int64_t q = pos + i;
      double v = 0;
      if (q >= lo && q < hi) { for (auto& c : ch) v += c[q]; v /= (double)ch.size(); }
      re[i] = v * w[i];
    }
    fft.forward(re.data(), X.data());
    for (int k = 0; k < s.bins; ++k) s.pow[(size_t)f * s.bins + k] = (float)(al::dsp::power(X[k]) * norm);
  }
  return s;
}

double rmsDb(const std::vector<float>& x, int64_t a, int64_t b) {
  if (b < 0 || b > (int64_t)x.size()) b = (int64_t)x.size();
  if (b <= a) return -200;
  const double s = al::dsp::sumSquares(x.data() + a, (size_t)(b - a));
  return 10 * std::log10(std::max(1e-20, s / (double)(b - a)));
}

double toneDb(const std::vector<float>& x, double sr, double hz, int64_t a, int64_t b) {
  if (b < 0 || b > (int64_t)x.size()) b = (int64_t)x.size();
  if (b <= a) return -200;
  // Hann-windowed single-bin DFT: amplitude of a sine at hz
  double re = 0, im = 0, ws = 0;
  const double N = (double)(b - a);
  for (int64_t i = a; i < b; ++i) {
    double t = (double)(i - a);
    double w = 0.5 - 0.5 * std::cos(2 * kPi * t / N);
    double ph = 2 * kPi * hz * (double)i / sr;
    re += x[i] * w * std::cos(ph);
    im -= x[i] * w * std::sin(ph);
    ws += w;
  }
  double amp = 2 * std::sqrt(re * re + im * im) / ws;
  return 20 * std::log10(std::max(1e-12, amp));
}

}  // namespace fn::spectral
