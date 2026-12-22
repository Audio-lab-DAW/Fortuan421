// Fortuan Native (task NUI stage 15): mix analyser (mix.h).
#include "ai/mix.h"

#include "../../dsp/al_fft.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fn::ai {

const double kBandEdges[kBands + 1] = {20, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 20000};
const char* kBandNames[kBands] = {"sub", "bass", "upper bass", "low-mid", "mid", "upper mid", "presence", "brilliance", "air"};

namespace {
struct Biquad {
  double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
  float run(float x) {
    const double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return (float)y;
  }
};
// BS.1770 K-weighting at any rate (the RBJ shelf + high-pass the standard's 48 kHz coefficients come from)
void kWeight(double sr, Biquad& shelf, Biquad& hp) {
  {
    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
    const double K = std::tan(kPi * f0 / sr), Vh = std::pow(10, G / 20), Vb = std::pow(Vh, 0.4996667741545416);
    const double a0 = 1 + K / Q + K * K;
    shelf = {(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0, 2 * (K * K - 1) / a0,
             (1 - K / Q + K * K) / a0};
  }
  {
    const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan(kPi * f0 / sr), a0 = 1 + K / Q + K * K;
    hp = {1, -2, 1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0};
  }
}
double db(double p) { return 10 * std::log10(std::max(p, 1e-12)); }
std::string f1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }
}  // namespace

double integratedLufs(const Audio& a) {
  if (!a.frames()) return -120;
  const size_t n = a.frames(), blk = (size_t)(a.sr * .4), hop = (size_t)(a.sr * .1);
  std::vector<std::vector<float>> k(a.ch.size(), std::vector<float>(n));
  for (size_t c = 0; c < a.ch.size(); ++c) {
    Biquad s, h;
    kWeight(a.sr, s, h);
    for (size_t i = 0; i < n; ++i) k[c][i] = h.run(s.run(a.ch[c][i]));
  }
  std::vector<double> z;
  for (size_t o = 0; o + blk <= n; o += hop) {
    double sum = 0;
    for (auto& c : k) { double q = 0; for (size_t i = o; i < o + blk; ++i) q += (double)c[i] * c[i]; sum += q / blk; }
    z.push_back(sum);
  }
  if (z.empty()) {
    double sum = 0;
    for (auto& c : k) { double q = 0; for (float v : c) q += (double)v * v; sum += q / n; }
    z.push_back(sum);
  }
  auto L = [](double p) { return -0.691 + 10 * std::log10(std::max(p, 1e-12)); };
  double s = 0;
  int c = 0;
  for (double p : z) if (L(p) > -70) { s += p; ++c; }
  if (!c) return -120;
  const double rel = L(s / c) - 10;
  s = 0; c = 0;
  for (double p : z) if (L(p) > -70 && L(p) > rel) { s += p; ++c; }
  return c ? L(s / c) : -120;
}

TrackStats measure(const Audio& a, const std::string& id, const std::string& name) {
  TrackStats t;
  t.id = id;
  t.name = name;
  const size_t n = a.frames();
  if (!n) return t;
  const double pk = peakOf(a);
  if (pk < 1e-5) return t;
  t.silent = false;
  t.peakDb = 20 * std::log10(pk);
  t.lufs = integratedLufs(a);
  std::vector<float> m = mono(a);
  t.crest = t.peakDb - rmsDb(m.data(), n);
  // spectrum: averaged 4096-point frames (up to 200)
  const size_t N = 4096, hop = std::max<size_t>(N, n / 200);
  std::vector<double> pw(N / 2, 0.0), pwS(N / 2, 0.0);
  al::dsp::RealFft<double> fft(N);
  std::vector<double> x(N), xs(N);
  std::vector<std::complex<double>> b(N / 2 + 1), bs(N / 2 + 1);
  int frames = 0;
  for (size_t o = 0; o + N <= std::max(n, N); o += hop) {
    for (size_t i = 0; i < N; ++i) {
      const double w = 0.5 - 0.5 * std::cos(2 * kPi * i / (N - 1));
      const size_t q = o + i;
      const double l = q < n ? a.L()[q] : 0, r = q < n ? a.R()[q] : 0;
      x[i] = (l + r) * .5 * w;
      xs[i] = (l - r) * .5 * w;
    }
    fft.forward(x.data(), b.data());
    fft.forward(xs.data(), bs.data());
    for (size_t k = 1; k < N / 2; ++k) { pw[k] += al::dsp::power(b[k]); pwS[k] += al::dsp::power(bs[k]); }
    ++frames;
    if (o + N >= n) break;
  }
  const double hz = a.sr / N;
  double tot = 0, cen = 0, side = 0, mx = -1e9;
  double band[kBands] = {}, bandS[kBands] = {};
  for (size_t k = 1; k < N / 2; ++k) {
    const double f = k * hz;
    tot += pw[k];
    cen += pw[k] * f;
    side += pwS[k];
    for (int i = 0; i < kBands; ++i)
      if (f >= kBandEdges[i] && f < kBandEdges[i + 1]) { band[i] += pw[k]; bandS[i] += pwS[k]; }
  }
  t.centroid = tot > 0 ? cen / tot : 0;
  for (int i = 0; i < kBands; ++i) { t.bandAbs[i] = db(band[i] / std::max(1, frames)); mx = std::max(mx, t.bandAbs[i]); }
  for (int i = 0; i < kBands; ++i) t.bands[i] = t.bandAbs[i] - mx;
  // lowest busy frequency: where the cumulative energy passes 2 %
  double acc = 0;
  for (size_t k = 1; k < N / 2; ++k) { acc += pw[k]; if (acc >= tot * .02) { t.lowHz = k * hz; break; } }
  t.width = tot + side > 0 ? side / (tot + side) : 0;
  // mono loss: the level of L+R against the level of L and R heard apart
  t.monoLossDb = std::max(0.0, db((tot + side)) - db(tot));
  return t;
}

std::vector<Finding> findings(const std::vector<TrackStats>& tr, const TrackStats* master) {
  std::vector<Finding> out;
  for (auto& t : tr) {
    if (t.silent) continue;
    if (t.peakDb > -1) out.push_back({"hot", t.name + " peaks at " + f1(t.peakDb) + " dBFS: lower its Gain by " + f1(t.peakDb + 6) + " dB to leave 6 dB headroom.", {t.id}, t.peakDb});
    if (t.lufs < -40) out.push_back({"quiet", t.name + " is very quiet (" + f1(t.lufs) + " LUFS): raise its Gain or check its devices.", {t.id}, t.lufs});
    if (t.lowHz > 0 && t.lowHz > 180 && t.bands[0] < -30 && t.bands[1] < -24)
      out.push_back({"highpass", t.name + " has nothing useful below " + f1(t.lowHz * .7) + " Hz: a gentle high-pass there clears room.", {t.id}, t.lowHz * .7});
    if (t.monoLossDb > 3) out.push_back({"mono", t.name + " loses " + f1(t.monoLossDb) + " dB in mono (width " + f1(t.width * 100) + " %).", {t.id}, t.monoLossDb});
  }
  // clashes: two tracks loud in the same low band (sub..low-mid), within 3 dB of each other and both near their own top
  for (int b = 0; b < 4; ++b)
    for (size_t i = 0; i < tr.size(); ++i)
      for (size_t j = i + 1; j < tr.size(); ++j) {
        auto& A = tr[i];
        auto& B = tr[j];
        if (A.silent || B.silent) continue;
        if (A.bands[b] > -4 && B.bands[b] > -4 && std::fabs(A.bandAbs[b] - B.bandAbs[b]) < 3)
          out.push_back({"clash", A.name + " and " + B.name + " both sit in the " + kBandNames[b] + " (" + std::to_string((int)kBandEdges[b]) + "-" +
                                      std::to_string((int)kBandEdges[b + 1]) + " Hz): duck one with a sidechain or carve it with an EQ.",
                         {A.id, B.id}, (double)b});
      }
  if (master && !master->silent) {
    if (master->peakDb > -0.3)
      out.push_back({"headroom", "The mix peaks at " + f1(master->peakDb) + " dBFS: no headroom left for the master chain.", {}, master->peakDb});
    if (master->bands[0] > -2)
      out.push_back({"balance", "The sub band is the mix's loudest: the low end may be heavy (" + f1(master->bands[1]) + " dB bass).", {}, master->bands[0]});
  }
  return out;
}

std::string report(const std::vector<TrackStats>& tr, const TrackStats* master) {
  std::string s = "track | peak dBFS | LUFS | crest dB | low Hz | centroid Hz | mono loss dB\n";
  auto row = [&](const TrackStats& t) {
    if (t.silent) { s += t.name + " | silent\n"; return; }
    s += t.name + " | " + f1(t.peakDb) + " | " + f1(t.lufs) + " | " + f1(t.crest) + " | " + f1(t.lowHz) + " | " + f1(t.centroid) + " | " +
         f1(t.monoLossDb) + "\n";
  };
  for (auto& t : tr) row(t);
  if (master) row(*master);
  return s;
}

}  // namespace fn::ai
