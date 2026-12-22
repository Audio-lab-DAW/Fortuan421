// Fortuan Native: the assistant's measurements (measure.h).
#include "ai/measure.h"

#include "../../dsp/al_biquad.h"
#include "../../dsp/al_fft.h"

#include <algorithm>
#include <cmath>
#include <complex>

#include "ai/mix.h"

namespace fn::ai {

const Zone kZone[kZones] = {{"sub", 20, 60},         {"bass", 60, 120},      {"low-mid", 120, 250},      {"mud", 250, 500},   {"boxy", 500, 1000},
                            {"presence", 1000, 2500}, {"edge", 2500, 5000}, {"brilliance", 5000, 10000}, {"air", 10000, 16000}};

namespace {
constexpr size_t kN = 4096;
constexpr double kGate = .0018;  // a block quieter than this (-55 dBFS) counts as silence

double dbAmp(double v) { return v > 1e-6 ? 20 * std::log10(v) : -120; }

const std::vector<double>& hann(size_t n) {
  static thread_local std::vector<double> w;
  if (w.size() != n) {
    w.resize(n);
    for (size_t i = 0; i < n; ++i) w[i] = .5 - .5 * std::cos(2 * kPi * i / (n - 1));
  }
  return w;
}

std::vector<float> middle(const Audio& a) {
  std::vector<float> m(a.frames());
  for (size_t i = 0; i < m.size(); ++i) m[i] = (a.L()[i] + a.R()[i]) * .5f;
  return m;
}

double energy(const std::vector<float>& x) {
  double e = 0;
  for (float v : x) e += (double)v * v;
  return e;
}

std::vector<float> butter(const std::vector<float>& x, double sr, bool low, double hz) {
  const double f = std::min(hz, sr * .45), q = std::sqrt(.5);
  al::dsp::Biquad b = low ? al::dsp::Biquad::lowpass(f, q, sr) : al::dsp::Biquad::highpass(f, q, sr);
  std::vector<float> y = x;
  b.run(y.data(), y.size());
  return y;
}

// levels (dB) of blocks of ms
std::vector<double> levels(const std::vector<float>& x, double sr, double ms) {
  const size_t n = std::max<size_t>(1, (size_t)std::lround(sr * ms / 1000));
  std::vector<double> o;
  for (size_t i = 0; i + n <= x.size(); i += n) {
    double s = 0;
    for (size_t j = i; j < i + n; ++j) s += (double)x[j] * x[j];
    o.push_back(dbPow(s / n));
  }
  return o;
}
std::vector<double> above(const std::vector<double>& v, double floor) {
  std::vector<double> o;
  for (double x : v) if (x > floor) o.push_back(x);
  return o;
}

// K-weighted loudness of 400 ms, every 100 ms
std::vector<double> momentary(const Audio& a) {
  const auto k = kWeighted(a);
  const size_t seg = std::max<size_t>(1, (size_t)std::lround(a.sr * .1)), n = a.frames() / seg;
  std::vector<double> p(n, 0), o;
  for (size_t c = 0; c < std::max<size_t>(2, k.size()); ++c) {  // a mono file plays on both sides
    const auto& x = k[std::min(c, k.size() - 1)];
    for (size_t s = 0; s < n; ++s)
      for (size_t i = s * seg; i < (s + 1) * seg; ++i) p[s] += (double)x[i] * x[i] / seg;
  }
  for (size_t s = 0; s + 4 <= n; ++s) o.push_back(-.691 + dbPow((p[s] + p[s + 1] + p[s + 2] + p[s + 3]) / 4));
  return o;
}
double gated(const std::vector<double>& mom) {
  auto mean = [&](double floor) {
    double s = 0;
    int n = 0;
    for (double l : mom) if (l > floor) { s += std::pow(10, l / 10); ++n; }
    return n ? 10 * std::log10(s / n) : -70;
  };
  const double a = mean(-70);
  return a <= -70 ? -70 : std::max(-70., mean(std::max(-70., a - 10)));
}
}  // namespace

double dbPow(double p) { return p > 1e-12 ? 10 * std::log10(p) : -120; }
double percentile(std::vector<double> v, double p) {
  if (v.empty()) return -120;
  const size_t i = std::min(v.size() - 1, (size_t)std::max(0., p * (double)(v.size() - 1)));
  std::nth_element(v.begin(), v.begin() + (long)i, v.end());
  return v[i];
}
std::vector<float> lowpass(const std::vector<float>& x, double sr, double hz) { return butter(butter(x, sr, true, hz), sr, true, hz); }
std::vector<float> highpass(const std::vector<float>& x, double sr, double hz) { return butter(butter(x, sr, false, hz), sr, false, hz); }
Audio monoOf(const Audio& a) {
  Audio m;
  m.sr = a.sr;
  if (a.frames()) m.ch.assign(2, middle(a));
  return m;
}

Heard::Heard() {
  for (int i = 0; i < kZones; ++i) { band[i] = den[i] = -120; top[i] = 0; }
}

Heard hear(const Audio& a) {
  Heard h;
  const size_t n = a.frames();
  if (!n) return h;
  const double sr = a.sr;
  const float *L = a.L(), *R = a.R();
  double pk = 0, ll = 0, rr = 0, lr = 0;
  for (size_t i = 0; i < n; ++i) {
    pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i])));
    ll += (double)L[i] * L[i];
    rr += (double)R[i] * R[i];
    lr += (double)L[i] * R[i];
  }
  h.peak = dbAmp(pk);
  h.rms = dbPow((ll + rr) / 2 / n);
  h.crest = h.peak - h.rms;
  const std::vector<double> mom = momentary(a);
  h.lufs = gated(mom);
  if (const auto s = above(mom, -70); !s.empty()) h.mom = percentile(s, .95);
  {
    const size_t seg = std::max<size_t>(1, (size_t)std::lround(sr * .4));
    std::vector<double> st;
    for (size_t i = 0; i + seg <= n; i += seg) {
      double s = 0;
      for (size_t j = i; j < i + seg; ++j) s += ((double)L[j] * L[j] + (double)R[j] * R[j]) / 2;
      st.push_back(dbPow(s / seg));
    }
    h.loud = percentile(st, .9);
  }
  // the spectrum of the blocks that sound
  std::vector<double> pw(kN / 2, 0);
  al::dsp::RealFft<double> fft(kN);
  std::vector<double> x(kN);
  std::vector<std::complex<double>> X(fft.bins());
  const auto& w = hann(kN);
  const size_t F = n / kN;
  h.act.assign(F, 0);
  size_t on = 0;
  for (size_t f = 0; f < F; ++f) {
    double e = 0;
    for (size_t i = 0; i < kN; ++i) {
      const double v = (L[f * kN + i] + R[f * kN + i]) * .5;
      e += v * v;
      x[i] = v * w[i];
    }
    if (std::sqrt(e / kN) < kGate) continue;
    h.act[f] = 1;
    ++on;
    fft.forward(x.data(), X.data());
    for (size_t k = 1; k < kN / 2; ++k) pw[k] += al::dsp::power(X[k]);
  }
  h.frac = F ? (double)on / F : 0;
  const double hz = sr / kN;
  if (on) {
    for (int z = 0; z < kZones; ++z) {
      double s = 0, v = 0;
      size_t c = 0, at = 0;
      for (size_t k = std::max<size_t>(1, (size_t)std::ceil(kZone[z].lo / hz)); k < kN / 2 && k * hz < kZone[z].hi; ++k, ++c) {
        s += pw[k];
        if (pw[k] > v) { v = pw[k]; at = k; }
      }
      h.top[z] = (int)std::lround(at * hz);
      h.band[z] = 10 * std::log10(s / on + 1e-12);
      h.den[z] = c ? 10 * std::log10(s / on / c + 1e-12) : -120;
    }
    size_t lk = 0;
    double lv = 0, num = 0, den = 0, sub = 0;
    for (size_t k = (size_t)std::ceil(30 / hz); k < kN / 2 && k * hz < 250; ++k) if (pw[k] > lv) { lv = pw[k]; lk = k; }
    h.low = lk * hz;
    if (lk > 1) {
      const double p = pw[lk - 1], q = pw[lk], r = pw[lk + 1], d = p - 2 * q + r;
      if (d < 0) h.low = (lk + .5 * (p - r) / d) * hz;
    }
    for (size_t k = 1; k < kN / 2; ++k) {
      num += k * hz * pw[k];
      den += pw[k];
      if (k * hz < 60) sub += pw[k];
    }
    h.cent = den > 0 ? num / den : 0;
    h.lowShare = den > 0 ? sub / den : 0;
  }
  // stereo: middle and side, all and under 150 Hz
  const std::vector<float> m = middle(a), ml = lowpass(m, sr, 150);
  std::vector<float> s(n);
  for (size_t i = 0; i < n; ++i) s[i] = (L[i] - R[i]) * .5f;
  const double em = energy(m), es = energy(s), eml = energy(ml), esl = es > 0 ? energy(lowpass(s, sr, 150)) : 0, emh = energy(highpass(m, sr, 150)), st = (ll + rr) / 2;
  h.corr = ll > 0 && rr > 0 ? lr / std::sqrt(ll * rr) : 1;
  h.drop = st > 0 ? std::min(0., dbPow(em / st)) : 0;
  h.side = em > 0 ? dbPow(es / em) : es > 0 ? 60 : -120;
  h.sideLow = eml > 0 ? dbPow(esl / eml) : -120;
  h.lowPow = eml / n;
  h.highPow = emh / n;
  h.phone = em > 0 ? dbPow(emh / em) : 0;
  return h;
}

void shift(Heard& h, double d) {
  for (double* v : {&h.peak, &h.rms, &h.lufs, &h.mom, &h.loud}) *v += d;
  for (int z = 0; z < kZones; ++z) { h.band[z] += d; h.den[z] += d; }
  h.lowPow *= std::pow(10, d / 10);
  h.highPow *= std::pow(10, d / 10);
}

std::vector<Clash> clashes(const std::vector<Heard>& T) {
  static const double weight[kZones] = {1, 1, .8, .8, .6, .9, .9, 0, 0};  // the top two never count
  std::vector<Clash> out;
  for (size_t i = 0; i < T.size(); ++i)
    for (size_t j = i + 1; j < T.size(); ++j) {
      const Heard &a = T[i], &b = T[j];
      if (a.silent() || b.silent()) continue;
      size_t both = 0, any = 0;
      for (size_t k = 0; k < std::min(a.act.size(), b.act.size()); ++k) { both += a.act[k] && b.act[k]; any += a.act[k] || b.act[k]; }
      const double together = any ? (double)both / any : 0;
      if (together < .25) continue;
      const double am = *std::max_element(a.band, a.band + kZones), bm = *std::max_element(b.band, b.band + kZones);
      Clash best;
      for (int z = 0; z < kZones; ++z) {
        const double da = am - a.band[z], db = bm - b.band[z], gap = std::fabs(a.band[z] - b.band[z]);
        if (da > 9 || db > 9 || gap > 8) continue;  // both must have their own weight there, at about the same level
        const double sc = weight[z] * (1 - gap / 8) * (1 - std::max(da, db) / 12) * together;
        if (sc > .12 && sc > best.score) best = {(int)i, (int)j, z, gap, sc};
      }
      if (best.score > 0) out.push_back(best);
    }
  std::stable_sort(out.begin(), out.end(), [](const Clash& x, const Clash& y) { return x.score > y.score; });
  if (out.size() > 8) out.resize(8);
  return out;
}

Phase kickBass(const Audio& kick, const Audio& bass, double maxMs) {
  Phase P;
  const int D = 8;
  const double sd = kick.sr / D;
  auto prep = [&](const Audio& a) {
    const std::vector<float> y = lowpass(middle(a), a.sr, 150);
    std::vector<double> o(y.size() / D);
    for (size_t i = 0; i < o.size(); ++i) o[i] = y[i * D];
    return o;
  };
  if (!kick.frames() || !bass.frames() || kick.sr != bass.sr) return P;
  const std::vector<double> k = prep(kick), b = prep(bass);
  const int n = (int)std::min(k.size(), b.size()), ML = (int)std::lround(maxMs * sd / 1000);
  // the moments the kick sounds
  std::vector<double> env((size_t)std::max(n, 0));
  const double fall = std::exp(-1 / (sd * .03));
  double e = 0, pk = 0;
  for (int i = 0; i < n; ++i) { e = std::max(std::fabs(k[(size_t)i]), e * fall); env[(size_t)i] = e; pk = std::max(pk, e); }
  std::vector<int> G;
  double Ek = 0;
  for (int i = ML; i < n - ML; ++i) if (env[(size_t)i] > pk * .1) { G.push_back(i); Ek += k[(size_t)i] * k[(size_t)i]; }
  if (G.size() < 200 || Ek < 1e-6) return P;
  auto sum = [&](double Eb, double C, int s) { return Ek + Eb > 0 ? dbPow((Ek + Eb + 2 * s * C) / (Ek + Eb)) : 0; };
  double bassThere = 0;
  P.nudge.db = P.both.db = -999;
  P.both.flip = P.flip.flip = true;
  for (int l = -ML; l <= ML; ++l) {
    double Eb = 0, C = 0;
    for (int i : G) { const double v = b[(size_t)(i - l)]; Eb += v * v; C += k[(size_t)i] * v; }
    const double plus = sum(Eb, C, 1), minus = sum(Eb, C, -1), ms = l * 1000 / sd;
    if (l == 0) {
      P.asIs.db = plus;
      P.flip.db = minus;
      P.corr = Eb > 0 ? C / std::sqrt(Ek * Eb) : 0;
      bassThere = Eb;
    }
    if (plus > P.nudge.db) { P.nudge.db = plus; P.nudge.ms = ms; }
    if (minus > P.both.db) { P.both.db = minus; P.both.ms = ms; }
  }
  if (bassThere < Ek * 1e-4) return P;  // no bass under the hits
  P.ok = true;
  // the simplest way wins when it is nearly as good
  P.best = P.asIs;
  double top = P.asIs.db;
  for (auto [w, cost] : {std::pair{P.flip, 0.}, {P.nudge, .25}, {P.both, .5}}) if (w.db - cost > top) { top = w.db - cost; P.best = w; }
  return P;
}

double phraseLevel(const Audio& a) {
  const auto v = above(levels(middle(a), a.sr, 300), -60);
  return v.empty() ? -60 : percentile(v, .5);
}

VoiceTake voiceOf(const Audio& a) {
  VoiceTake V;
  const size_t n = a.frames();
  const double sr = a.sr, hz = sr / kN;
  std::vector<double> pw(kN / 2, 0);
  al::dsp::RealFft<double> fft(kN);
  std::vector<double> l(kN), r(kN);
  std::vector<std::complex<double>> X(fft.bins()), Y(fft.bins());
  const auto& w = hann(kN);
  size_t on = 0;
  for (size_t o = 0; o + kN <= n; o += kN) {
    double e = 0;
    for (size_t i = 0; i < kN; ++i) {
      e += ((double)a.L()[o + i] * a.L()[o + i] + (double)a.R()[o + i] * a.R()[o + i]) / 2;
      l[i] = a.L()[o + i] * w[i];
      r[i] = a.R()[o + i] * w[i];
    }
    if (std::sqrt(e / kN) < kGate) continue;
    ++on;
    fft.forward(l.data(), X.data());
    fft.forward(r.data(), Y.data());
    for (size_t k = 1; k < kN / 2; ++k) pw[k] += (al::dsp::power(X[k]) + al::dsp::power(Y[k])) / 2;
  }
  const Heard h = hear(a);
  V.lufs = h.lufs;
  if (!on || V.lufs < -60) return V;
  struct G { double f, d; };
  std::vector<G> g;
  for (double f = 60; f <= 16000; f *= std::pow(2, 1. / 24)) {
    double s = 0;
    int c = 0;
    for (size_t k = std::max<size_t>(1, (size_t)std::floor(f * std::pow(2, -1. / 48) / hz)); k < kN / 2 && k <= std::ceil(f * std::pow(2, 1. / 48) / hz); ++k, ++c) s += pw[k];
    g.push_back({f, 10 * std::log10(s / std::max(1, c) / on + 1e-15)});
  }
  double best = -999;
  for (auto& q : g) if (q.f >= 80 && q.f <= 400 && q.d > best) { best = q.d; V.f0 = q.f; }
  // finer: the pitch whose first eight harmonics carry the most
  {
    const double about = V.f0;
    double top = -1e9;
    for (double f = about * .95; f <= about * 1.05; f *= 1.002) {
      double s = 0;
      for (int k = 1; k <= 8; ++k) {
        const double at = k * f / hz;
        const size_t i = (size_t)at;
        if (i + 1 < pw.size()) s += 10 * std::log10((pw[i] * (1 - (at - i)) + pw[i + 1] * (at - i)) / on + 1e-15);
      }
      if (s > top) { top = s; V.f0 = f; }
    }
  }
  V.lower = V.f0 < 165;
  V.hp = std::round(std::clamp(V.f0 * .75, 70., 140.));
  // narrow peaks over the octave around them ring; a sung note and its first harmonics are the voice and stay
  std::vector<std::pair<double, double>> cand;
  for (size_t i = 1; i + 1 < g.size(); ++i) {
    const double k = std::round(g[i].f / V.f0);
    if (g[i].f < 200 || g[i].f > 6000 || (k >= 1 && k <= 12 && std::fabs(g[i].f - k * V.f0) < std::max(.035 * g[i].f, 2.2 * hz))) continue;
    double s = 0;
    int c = 0;
    for (size_t j = i > 12 ? i - 12 : 0; j < g.size() && j <= i + 12; ++j, ++c) s += g[j].d;
    const double over = g[i].d - s / c;
    if (over > 4 && g[i].d >= g[i - 1].d && g[i].d >= g[i + 1].d) cand.push_back({g[i].f, over});
  }
  std::stable_sort(cand.begin(), cand.end(), [](auto& p, auto& q) { return p.second > q.second; });
  for (auto& c : cand) {
    bool apart = V.rings.size() < 2;
    for (auto& r : V.rings) apart = apart && std::fabs(std::log2(r.first / c.first)) > .5;
    if (apart) V.rings.push_back(c);
  }
  auto sum = [&](double lo, double hi) {
    double s = 0;
    for (size_t k = std::max<size_t>(1, (size_t)std::ceil(lo / hz)); k < kN / 2 && k * hz < hi; ++k) s += pw[k];
    return s;
  };
  auto den = [&](double lo, double hi) { return 10 * std::log10(sum(lo, hi) / on / ((hi - lo) / hz) + 1e-15); };
  V.mud = den(250, 500);
  V.mid = den(1000, 2500);
  V.presence = den(3000, 5000);
  V.air = den(10000, 16000);
  double sv = -999;
  for (auto& q : g) if (q.f >= 4500 && q.f <= 10000 && q.d > sv) { sv = q.d; V.sibHz = q.f; }
  V.sibDb = 10 * std::log10(sum(5000, 10000) / std::max(1e-15, sum(1000, 4000)) + 1e-12);
  const std::vector<float> m = middle(a);
  V.sibThr = std::round(std::clamp(percentile(above(levels(highpass(m, sr, std::min(4500., V.sibHz * .75)), sr, 5), -80), .99) - 6, -50., -10.));
  const std::vector<double> fast = levels(m, sr, 10);
  V.peak = percentile(above(fast, std::max(-70., percentile(fast, .98) - 30)), .98);
  V.med = phraseLevel(a);
  return V;
}

double spreadOf(const Audio& a) {
  const auto v = above(momentary(monoOf(a)), -55);
  return v.size() > 5 ? percentile(v, .9) - percentile(v, .1) : 0;
}

Ride rideOf(const Audio& a, double amount, double range) {
  Ride r;
  const std::vector<double> m = momentary(monoOf(a)), act = above(m, -55);
  if (act.size() < 6) return r;
  r.ok = true;
  r.target = percentile(act, .5);
  r.spread = percentile(act, .9) - percentile(act, .1);
  // towards the target; breaths and gaps are not lifted, the ride goes back to nothing there
  std::vector<double> g;
  double last = 0;
  for (double l : m) g.push_back(last = l > -55 && l > r.target - 14 ? std::clamp((r.target - l) * amount, -range, range) : last * .7);
  for (size_t i = 1; i < g.size(); ++i) g[i] = g[i - 1] + (g[i] - g[i - 1]) * .55;  // smoothed both ways, so it does not lag
  for (size_t i = g.size() - 1; i-- > 0;) g[i] = g[i + 1] + (g[i] - g[i + 1]) * .55;
  // only the corners stay: nowhere more than half a dB from the smooth curve
  std::vector<uint8_t> keep(g.size(), 0);
  std::vector<std::pair<size_t, size_t>> todo = {{0, g.size() - 1}};
  keep.front() = keep.back() = 1;
  while (!todo.empty()) {
    auto [p, q] = todo.back();
    todo.pop_back();
    double isFar = .5;
    size_t at = 0;
    for (size_t i = p + 1; i < q; ++i) {
      const double d = std::fabs(g[i] - (g[p] + (g[q] - g[p]) * (double)(i - p) / (double)(q - p)));
      if (d > isFar) { isFar = d; at = i; }
    }
    if (at) { keep[at] = 1; todo.push_back({p, at}); todo.push_back({at, q}); }
  }
  for (size_t i = 0; i < g.size(); ++i) if (keep[i]) r.pts.push_back({.1 * (double)i + .2, g[i]});
  return r;
}

Tone toneOf(const Audio& a) {
  Tone t;
  const size_t N = 8192, hop = 4096, n = a.frames();
  if (n < N) return t;
  double pk = 0;
  for (size_t i = 0; i < n; ++i) pk = std::max(pk, (double)std::max(std::fabs(a.L()[i]), std::fabs(a.R()[i])));
  t.peak = dbAmp(pk);
  t.lufs = gated(momentary(a));
  t.mono = a.ch.size() < 2;
  int zone[4097];
  for (size_t k = 0; k <= N / 2; ++k) {
    const double f = k * a.sr / N, i = f > 0 ? std::round(3 * std::log2(f / 31.25)) : -1;
    zone[k] = i >= 0 && i < kThirds ? (int)i : -1;
  }
  al::dsp::RealFft<double> fft(N);
  std::vector<double> m(N), s(N);
  std::vector<std::complex<double>> M(fft.bins()), S(fft.bins());
  const auto& w = hann(N);
  size_t on = 0;
  for (size_t o = 0; o + N <= n; o += hop) {
    double e = 0;
    for (size_t i = 0; i < N; ++i) {
      const double l = a.L()[o + i], r = a.R()[o + i];
      e += l * l + r * r;
      m[i] = (l + r) * .5 * w[i];
      s[i] = (l - r) * .5 * w[i];
    }
    if (std::sqrt(e / (2 * N)) < .003) continue;
    ++on;
    fft.forward(m.data(), M.data());
    fft.forward(s.data(), S.data());
    for (size_t k = 1; k < N / 2; ++k) {
      if (zone[k] < 0) continue;
      t.mid[zone[k]] += al::dsp::power(M[k]);
      t.side[zone[k]] += al::dsp::power(S[k]);
    }
  }
  for (int i = 0; on && i < kThirds; ++i) { t.mid[i] /= on; t.side[i] /= on; }
  t.ok = on > 0 && t.lufs > -60;
  return t;
}

}  // namespace fn::ai
