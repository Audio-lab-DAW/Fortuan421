#include "song/measure.h"

#include <algorithm>
#include <cmath>

namespace fn::song {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr int kPairN = 4096;
constexpr double kBandHz[5] = {20, 150, 1000, 5000, 20000};
}  // namespace

void SoundReader::ask(const MeasureAsk& a) {
  if (a.fft != fAsk.fft) fFft.reset();
  fAsk = a;
}

bool SoundReader::feed(const float* lr, size_t frames, double rate, DeviceMeasure& out) {
  if (!frames || rate <= 0) return false;
  for (size_t i = 0; i < frames; ++i, ++fAt) {
    const size_t k = (size_t)(fAt & (kLongest - 1));
    fL[k] = lr[2 * i];
    fR[k] = lr[2 * i + 1];
    if (std::fabs(fL[k]) > 1e-6f || std::fabs(fR[k]) > 1e-6f) fLoudAt = fAt;
  }
  if (fAt - fLoudAt > (uint64_t)std::max(4096, fAsk.fft)) return false;  // silence: nothing is worked out, the picture comes to rest
  // a long transform moves slowly anyway: about 23 a second for the longest one, 30 for the others
  const double every = std::max(rate / 31, fAsk.fft / 16.0);
  if ((double)(fAt - fDone) < every) return false;
  fDone = fAt;
  out.sound = true;
  out.lo = fAsk.lo;
  out.hi = fAsk.hi;
  if (fAsk.fft > 0 && fAsk.points > 1) spectrum(rate, out);
  if (fAsk.bands) bands(rate, out);
  if (fAsk.dots) {
    constexpr int n = 256, step = 4;
    out.dots.resize(2 * n);
    for (int i = 0; i < n; ++i) {
      const size_t k = (size_t)((fAt - (uint64_t)(n - i) * step) & (kLongest - 1));
      out.dots[(size_t)(2 * i)] = fL[k];
      out.dots[(size_t)(2 * i + 1)] = fR[k];
    }
  }
  if (fAsk.pitch) {
    const int n = rate > 70000 ? 8192 : 4096;
    fX.resize((size_t)n);
    double both = 0, left = 0;
    for (int i = 0; i < n; ++i) {
      const size_t k = (size_t)((fAt - (uint64_t)(n - i)) & (kLongest - 1));
      const float m = fX[(size_t)i] = .5f * (fL[k] + fR[k]);
      both += (double)m * m;
      left += (double)fL[k] * fL[k];
    }
    if (both < .05 * left)  // the two sides cancel each other out: the left one alone
      for (int i = 0; i < n; ++i) fX[(size_t)i] = fL[(size_t)((fAt - (uint64_t)(n - i)) & (kLongest - 1))];
    out.hz = pitch(fX.data(), n, rate, &out.clear);
  }
  return true;
}

// the levels over the asked range. Between two bins (the low end) the curve goes through them smoothly, where a point holds
// several bins it shows the loudest, so that a tone keeps its height at any zoom
void SoundReader::spectrum(double rate, DeviceMeasure& out) {
  const int n = std::clamp(fAsk.fft, 256, kLongest), half = n / 2;
  if (!fFft || (int)fFft->size() != n) {
    fFft = std::make_unique<al::dsp::RealFft<float>>((size_t)n);
    fWin.resize((size_t)n);
    for (int i = 0; i < n; ++i) fWin[(size_t)i] = float((.5 - .5 * std::cos(2 * kPi * i / n)) * 4 / n);  // Hann; a sine at full scale: 1
    fOut.resize((size_t)half + 1);
    fDb.resize((size_t)half + 1);
  }
  fX.resize((size_t)n);
  for (int i = 0; i < n; ++i) {
    const size_t k = (size_t)((fAt - (uint64_t)(n - i)) & (kLongest - 1));
    fX[(size_t)i] = .5f * (fL[k] + fR[k]) * fWin[(size_t)i];
  }
  fFft->forward(fX.data(), fOut.data());
  for (int k = 0; k <= half; ++k) fDb[(size_t)k] = 10 * std::log10(std::max(1e-20f, std::norm(fOut[(size_t)k])));
  const double per = std::log(fAsk.hi / fAsk.lo) / (fAsk.points - 1), bin = rate / n;
  out.db.resize((size_t)fAsk.points);
  for (int i = 0; i < fAsk.points; ++i) {
    const double f = fAsk.lo * std::exp(per * i) / bin;
    const int a = (int)std::ceil(f * std::exp(-per / 2)), b = std::min(half, (int)std::floor(f * std::exp(per / 2)));
    float v = -200;
    if (b > a) for (int k = std::max(1, a); k <= b; ++k) v = std::max(v, fDb[(size_t)k]);
    else if (f < half - 2) {
      const int k = (int)f;
      const float t = float(f - k), p0 = fDb[(size_t)std::max(1, k - 1)], p1 = fDb[(size_t)std::max(1, k)], p2 = fDb[(size_t)k + 1], p3 = fDb[(size_t)k + 2];
      v = p1 + .5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
      v = std::clamp(v, std::min(p1, p2) - 1, std::max(p1, p2) + 1.5f);
    }
    out.db[(size_t)i] = std::max(-200.f, v);
  }
  peaks(rate, out);
}

// The peaks stand 6 dB above what lies within half an octave on both sides. Which one is strong is judged with 3 dB more for
// every octave, as music falls off. Three points of a Hann window's peak in dB give its place to about a fiftieth of a bin;
// the first bins are left out, there a peak has no two sides.
void SoundReader::peaks(double rate, DeviceMeasure& out) {
  out.tops.clear();
  const double bin = rate / fAsk.fft;
  const int first = std::max(4, (int)std::ceil(std::max(30., fAsk.lo) / bin)), last = std::min((int)fDb.size() - 3, (int)(std::min(4000., fAsk.hi) / bin));
  auto up = [&](int k) { return fDb[(size_t)k] + 3 * (float)std::log2(k * bin / 1000); };
  float best = -200;
  for (int k = first; k <= last; ++k) best = std::max(best, up(k));
  if (best < -90) return;
  struct Found { float v; int k; };
  std::vector<Found> all;
  for (int k = first; k <= last; ++k) {
    const float v = fDb[(size_t)k];
    if (v < -75 || v <= fDb[(size_t)k - 1] || v < fDb[(size_t)k + 1] || up(k) < best - 30) continue;
    float left = v, right = v;
    bool top = true;
    const int a = std::max(1, (int)(k / 1.41)), b = std::min((int)fDb.size() - 1, (int)(k * 1.41)), next = std::max(3, k / 12);  // no higher one within about a tone and a half
    for (int i = k - 1; i >= a; --i) { left = std::min(left, fDb[(size_t)i]); if (k - i <= next && fDb[(size_t)i] > v) top = false; }
    for (int i = k + 1; i <= b; ++i) { right = std::min(right, fDb[(size_t)i]); if (i - k <= next && fDb[(size_t)i] > v) top = false; }
    if (top && v - left >= 6 && v - right >= 6) all.push_back({up(k), k});
  }
  std::sort(all.begin(), all.end(), [](const Found& x, const Found& y) { return x.v > y.v; });
  if (all.size() > 5) all.resize(5);
  for (const Found& f : all) {
    const double p = fDb[(size_t)f.k - 1], q = fDb[(size_t)f.k], s = fDb[(size_t)f.k + 1], bend = p - 2 * q + s;
    const double off = bend < -1e-6 ? std::clamp(.5 * (p - s) / bend, -.5, .5) : 0;
    out.tops.push_back({(f.k + off) * bin, float(q - .25 * (p - s) * off)});
  }
}

void SoundReader::bands(double rate, DeviceMeasure& out) {
  if (fPair.size() != (size_t)kPairN) fPair.init(kPairN);
  fRe.resize(kPairN);
  fIm.resize(kPairN);
  for (int i = 0; i < kPairN; ++i) {  // the middle and the side in one transform
    const size_t k = (size_t)((fAt - (uint64_t)(kPairN - i)) & (kLongest - 1));
    const float w = float((.5 - .5 * std::cos(2 * kPi * i / kPairN)) * 4 / kPairN);
    fRe[(size_t)i] = .5f * (fL[k] + fR[k]) * w;
    fIm[(size_t)i] = .5f * (fL[k] - fR[k]) * w;
  }
  fPair.run(fRe.data(), fIm.data(), false);
  const double bin = rate / kPairN;
  for (int b = 0; b < 4; ++b) {
    double m = 0, s = 0;
    for (int k = std::max(1, (int)std::lround(kBandHz[b] / bin)); k <= std::min(kPairN / 2 - 1, (int)std::lround(kBandHz[b + 1] / bin)); ++k) {
      const size_t j = (size_t)(kPairN - k);
      const double ar = .5 * (fRe[(size_t)k] + fRe[j]), ai = .5 * (fIm[(size_t)k] - fIm[j]), br = .5 * (fIm[(size_t)k] + fIm[j]), bi = .5 * (fRe[j] - fRe[(size_t)k]);
      m += ar * ar + ai * ai;
      s += br * br + bi * bi;
    }
    fE[2 * b] = .64 * fE[2 * b] + .36 * m;
    fE[2 * b + 1] = .64 * fE[2 * b + 1] + .36 * s;
    out.mid[b] = (float)fE[2 * b];
    out.side[b] = (float)fE[2 * b + 1];
  }
}

double SoundReader::pitch(const float* x, int n, double rate, double* clear) {
  if (clear) *clear = 0;
  double power = 0;
  for (int i = 0; i < n; ++i) power += (double)x[i] * x[i];
  if (n < 256 || power / n < 1e-7) return 0;  // under -70 dB there is nothing to tune
  // the autocorrelation of the whole piece, by a transform of twice its length
  static thread_local std::unique_ptr<al::dsp::RealFft<double>> fft;
  static thread_local std::vector<double> t;
  static thread_local std::vector<std::complex<double>> X;
  if (!fft || (int)fft->size() != 2 * n) fft = std::make_unique<al::dsp::RealFft<double>>((size_t)(2 * n));
  t.assign((size_t)(2 * n), 0);
  X.resize((size_t)n + 1);
  for (int i = 0; i < n; ++i) t[(size_t)i] = x[i];
  fft->forward(t.data(), X.data());
  for (auto& q : X) q = {std::norm(q), 0};
  fft->inverse(X.data(), t.data());
  // normalised: 1 = the piece moved by that lag is the same again
  const int longest = n * 3 / 4;
  static thread_local std::vector<double> d;
  d.assign((size_t)longest + 1, 0);
  double m = 2 * power;
  for (int lag = 0; lag <= longest; ++lag) {
    d[(size_t)lag] = m > 1e-9 * power ? 2 * t[(size_t)lag] / m : 0;
    m -= (double)x[lag] * x[lag] + (double)x[n - 1 - lag] * x[n - 1 - lag];
  }
  const int most = std::min(n / 2, (int)(rate / 24)), least = std::max(2, (int)(rate / 5000));
  auto top = [&](int k, double& v) {  // the peak between the samples around k
    const double a = d[(size_t)k - 1], b = d[(size_t)k], c = d[(size_t)k + 1], q = a - 2 * b + c;
    const double u = std::fabs(q) > 1e-12 ? std::clamp(.5 * (a - c) / q, -1., 1.) : 0;
    v = b - .25 * (a - c) * u;
    return k + u;
  };
  // the highest point of every hill after the first dip under zero; the first one nearly as high as the highest is the period
  std::vector<std::pair<int, double>> hills;
  int k = 1;
  while (k < most && d[(size_t)k] > 0) ++k;
  double best = 0;
  while (k < most) {
    while (k < most && d[(size_t)k] <= 0) ++k;
    int at = k;
    for (; k < most && d[(size_t)k] > 0; ++k) if (d[(size_t)k] > d[(size_t)at]) at = k;
    if (at >= least && at + 1 < most && d[(size_t)at] > 0) { double v = 0; top(at, v); hills.push_back({at, v}); best = std::max(best, v); }
  }
  if (hills.empty() || best < .6) return 0;
  int first = hills[0].first;
  for (auto& [at, v] : hills) if (v >= .92 * best) { first = at; break; }
  double sure = 0, lag = top(first, sure);
  // the same period, counted over two, four, eight ... of them
  for (int times = 2; lag * times < longest - 2; times *= 2) {
    const int mid = (int)std::lround(lag * times), room = std::max(2, (int)(lag / 6));
    int at = mid;
    for (int j = std::max(2, mid - room); j <= std::min(longest - 2, mid + room); ++j) if (d[(size_t)j] > d[(size_t)at]) at = j;
    double v = 0;
    const double there = top(at, v);
    if (v < .8 * sure || std::fabs(there / times - lag) > lag * .02) break;
    lag = there / times;
  }
  if (clear) *clear = std::clamp(sure, 0., 1.);
  return sure > .6 ? rate / lag : 0;
}

}  // namespace fn::song
