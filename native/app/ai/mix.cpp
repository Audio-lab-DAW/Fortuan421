// Fortuan Native (task NUI stage 15): mix analyser (mix.h).
#include "ai/mix.h"

#include "../../dsp/al_fft.h"
#include "../../dsp/al_loudness.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fn::ai {

const double kBandEdges[kBands + 1] = {20, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 20000};
const char* kBandNames[kBands] = {"sub", "bass", "upper bass", "low-mid", "mid", "upper mid", "presence", "brilliance", "air"};

namespace {
double db(double p) { return 10 * std::log10(std::max(p, 1e-12)); }
std::string f1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }
}  // namespace

std::vector<std::vector<float>> kWeighted(const Audio& a) {
  std::vector<std::vector<float>> k(a.ch.size(), std::vector<float>(a.frames()));
  for (size_t c = 0; c < a.ch.size(); ++c) {
    al::dsp::Biquad s, h;
    al::dsp::kWeighting(a.sr, s, h);
    for (size_t i = 0; i < k[c].size(); ++i) k[c][i] = (float)h.run(s.run(a.ch[c][i]));
  }
  return k;
}

double integratedLufs(const Audio& a) {
  return a.ch.empty() ? al::dsp::kNoLoudness : al::dsp::integratedLufs(a.L(), a.ch.size() > 1 ? a.R() : nullptr, a.frames(), a.sr);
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
