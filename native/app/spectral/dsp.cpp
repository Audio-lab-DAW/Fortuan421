#include "spectral/dsp.h"

#include <algorithm>
#include <cmath>

namespace fn::spectral {

void Fft::init(int n) {
  fN = n;
  if (n <= 0) return;
  int bits = 0;
  while ((1 << bits) < n) ++bits;
  fRev.assign(n, 0);
  for (int i = 0; i < n; ++i) {
    int r = 0;
    for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
    fRev[i] = r;
  }
  fCos.resize(n / 2);
  fSin.resize(n / 2);
  for (int i = 0; i < n / 2; ++i) { fCos[i] = std::cos(2 * kPi * i / n); fSin[i] = -std::sin(2 * kPi * i / n); }
}

void Fft::run(double* re, double* im, bool inverse) const {
  const int n = fN;
  for (int i = 0; i < n; ++i) {
    int j = fRev[i];
    if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
  }
  for (int len = 2; len <= n; len <<= 1) {
    int half = len >> 1, step = n / len;
    for (int s = 0; s < n; s += len)
      for (int k = 0; k < half; ++k) {
        double wr = fCos[k * step], wi = inverse ? -fSin[k * step] : fSin[k * step];
        int a = s + k, b = a + half;
        double tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
        re[b] = re[a] - tr; im[b] = im[a] - ti;
        re[a] += tr; im[a] += ti;
      }
  }
  if (inverse)
    for (int i = 0; i < n; ++i) { re[i] /= n; im[i] /= n; }
}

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
  Fft fft(n);
  std::vector<double> w = hann(n);
  const int64_t start = lo - n + hop;
  const int frames = (int)((hi - start + hop - 1) / hop);
  const int64_t len = hi - lo;
  std::vector<std::vector<double>> acc(C, std::vector<double>((size_t)len, 0.0));
  std::vector<double> wsum((size_t)len, 0.0);
  std::vector<char> touched((size_t)len, 0);
  std::vector<std::vector<double>> re(C, std::vector<double>(n)), im(C, std::vector<double>(n));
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
        im[c][i] = 0;
      }
      fft.run(re[c].data(), im[c].data(), false);
      for (int k = 0; k <= h; ++k) P[k] += float((re[c][k] * re[c][k] + im[c][k] * im[c][k]) / C);
    }
    std::fill(G.begin(), G.end(), 1.f);
    bool changed = fn(f, pos, P.data(), G.data());
    for (int c = 0; c < C; ++c) {
      if (changed) {
        for (int k = 0; k <= h; ++k) {
          re[c][k] *= G[k]; im[c][k] *= G[k];
          if (k && k < h) { re[c][n - k] *= G[k]; im[c][n - k] *= G[k]; }
        }
        fft.run(re[c].data(), im[c].data(), true);
      } else {
        const float* x = ch[c].data();
        for (int i = 0; i < n; ++i) { int64_t q = pos + i; re[c][i] = q >= 0 && q < L ? x[q] * w[i] : 0.0; }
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
  Fft fft(n);
  std::vector<double> w = hann(n), re(n), im(n);
  const double norm = 4.0 / ((double)n * n * 0.25);  // a full-scale sine reads about 1 (0 dB)
  for (int f = 0; f < s.frames; ++f) {
    int64_t pos = lo + (int64_t)f * hop - n / 2;
    for (int i = 0; i < n; ++i) {
      int64_t q = pos + i;
      double v = 0;
      if (q >= lo && q < hi) { for (auto& c : ch) v += c[q]; v /= (double)ch.size(); }
      re[i] = v * w[i]; im[i] = 0;
    }
    fft.run(re.data(), im.data(), false);
    for (int k = 0; k < s.bins; ++k) s.pow[(size_t)f * s.bins + k] = (float)((re[k] * re[k] + im[k] * im[k]) * norm);
  }
  return s;
}

double rmsDb(const std::vector<float>& x, int64_t a, int64_t b) {
  if (b < 0 || b > (int64_t)x.size()) b = (int64_t)x.size();
  if (b <= a) return -200;
  double s = 0;
  for (int64_t i = a; i < b; ++i) s += (double)x[i] * x[i];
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
