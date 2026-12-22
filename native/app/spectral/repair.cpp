#include "spectral/repair.h"

#include "../../dsp/al_fft.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace fn::spectral {

const std::vector<ModuleDef>& repairModules() {
  static const std::vector<ModuleDef> m = {
      {"click", "De-click", "Finds short clicks and fills them from both sides",
       {{"s", "Sensitivity", 0, 100, 55, "%"}, {"ml", "Longest click", 1, 20, 4, "ms"}}},
      {"hum", "De-hum", "Mains hum (50 / 60 Hz) and its harmonics",
       {{"f", "Hum (0 = find it)", 0, 60, 0, "Hz"}, {"h", "Harmonics", 1, 12, 4, ""}, {"d", "Depth", 0, 60, 30, "dB"}, {"w", "Width", 2, 40, 12, ""}}},
      {"noise", "De-noise", "Spectral gate against a learned or found noise print",
       {{"r", "Reduction", 0, 40, 12, "dB"}, {"s", "Strength", 0, 100, 60, "%"}, {"sm", "Smoothing", 0, 100, 30, "%"}}},
      {"verb", "De-reverb", "Pulls down the room tail",
       {{"a", "Amount", 0, 100, 50, "%"}, {"t", "Room decay", 0.1, 5, 1.2, "s"}, {"r", "Max cut", 0, 30, 12, "dB"}}},
      {"ess", "De-ess", "Turns sharp S sounds down",
       {{"f", "From", 2000, 12000, 6000, "Hz"}, {"th", "Threshold", -60, 0, -30, "dB"}, {"r", "Max cut", 0, 24, 8, "dB"}}},
  };
  return m;
}

double Module::get(const std::string& k) const {
  for (auto& kv : p) if (kv.first == k) return kv.second;
  for (auto& md : repairModules())
    for (auto& pd : md.params) if (k == pd.key) return pd.def;
  return 0;
}

static Module parseModule(const frame::Json* j, const ModuleDef& d) {
  Module m;
  for (auto& pd : d.params) m.p.emplace_back(pd.key, pd.def);
  if (!j || j->type != frame::Json::Obj) return m;
  const frame::Json* on = j->find("on");
  const frame::Json* ab = j->find("ab");
  bool before = ab && ((ab->type == frame::Json::Num && ab->n != 0) || (ab->type == frame::Json::Bool && ab->b));
  m.on = !(on && on->type == frame::Json::Bool && !on->b) && !before;
  m.amt = std::clamp(j->getNum("amt", 1), 0.0, 1.0);
  if (const frame::Json* p = j->find("p")) {
    for (auto& kv : m.p)
      if (const frame::Json* v = p->find(kv.first); v && v->type == frame::Json::Num) kv.second = v->n;
    if (const frame::Json* np = p->find("np"); np && np->type == frame::Json::Arr && np->a.size() == 64)
      for (auto& v : np->a) m.np.push_back((float)v.num(-120));
    if (const frame::Json* dl = p->find("dl")) m.p.emplace_back("dl", dl->type == frame::Json::Bool ? (dl->b ? 1 : 0) : dl->num());
  }
  return m;
}

Repair parseRepair(const frame::Json& sp) {
  Repair r;
  const frame::Json* rp = sp.find("rp");
  auto& M = repairModules();
  Module* dst[5] = {&r.click, &r.hum, &r.noise, &r.verb, &r.ess};
  for (int i = 0; i < 5; ++i) {
    const frame::Json* j = rp ? rp->find(M[i].key) : nullptr;
    *dst[i] = parseModule(j, M[i]);
    if (!j) dst[i]->on = false;
  }
  return r;
}

frame::Json defaultModuleJson(const std::string& key) {
  frame::Json o = frame::Json::object(), p = frame::Json::object();
  for (auto& md : repairModules())
    if (key == md.key)
      for (auto& pd : md.params) p.set(pd.key, pd.def);
  o.set("on", true).set("p", p);
  return o;
}

// ---- De-click (the page's cdrWClicks: bursts in the second difference far above their surroundings)

std::vector<std::pair<int64_t, int64_t>> findClicks(const Chans& ch, double sr, double sens, double maxMs) {
  std::vector<std::pair<int64_t, int64_t>> out;
  if (ch.empty()) return out;
  const int64_t n = (int64_t)ch[0].size();
  if (n < 8) return out;
  auto mono = [&](int64_t i) { double s = 0; for (auto& c : ch) s += c[i]; return s / (double)ch.size(); };
  std::vector<double> e((size_t)n, 0.0), cs((size_t)n + 1, 0.0);
  for (int64_t i = 2; i < n; ++i) e[i] = std::fabs(mono(i) - 2 * mono(i - 1) + mono(i - 2));
  for (int64_t i = 0; i < n; ++i) cs[i + 1] = cs[i] + e[i];
  const int64_t W = std::max<int64_t>(8, (int64_t)std::lround(sr * 0.01));
  const double k = 25 * std::pow(4.0 / 25.0, std::clamp(sens, 0.0, 100.0) / 100.0);
  const int64_t maxL = std::max<int64_t>(4, (int64_t)std::lround(sr * maxMs / 1000));
  const int64_t gap = std::max<int64_t>(2, (int64_t)std::lround(sr * 0.0005));
  const int64_t pad = std::max<int64_t>(3, (int64_t)std::lround(sr * 0.0003));
  auto localMean = [&](int64_t i) {
    int64_t lo = std::max<int64_t>(0, i - W), hi = std::min<int64_t>(n, i + W);
    return (cs[hi] - cs[lo]) / (double)(hi - lo);
  };
  int64_t i = 2;
  while (i < n) {
    if (e[i] > k * localMean(i) && e[i] > 2e-4) {
      int64_t j = i, last = i;
      while (j < n && j - last <= gap) { if (e[j] > k * 0.5 * localMean(j)) last = j; ++j; }
      if (last - i <= maxL) out.emplace_back(std::max<int64_t>(0, i - pad), std::min<int64_t>(n, last + pad));
      i = last + gap + 1;
    } else {
      ++i;
    }
  }
  return out;
}

// LPC coefficients a[0..p] (a[0] = 1) of x by autocorrelation + Levinson-Durbin; false when x is silent
static bool lpc(const double* x0, int len, int p, std::vector<double>& a) {
  std::vector<double> r(p + 1, 0.0), x(len);
  for (int i = 0; i < len; ++i) x[i] = x0[i] * (0.54 - 0.46 * std::cos(2 * kPi * i / std::max(1, len - 1)));
  for (int l = 0; l <= p; ++l) {
    double s = 0;
    for (int i = l; i < len; ++i) s += x[i] * x[i - l];
    r[l] = s;
  }
  r[0] *= 1.0001;
  if (r[0] < 1e-12) return false;
  a.assign(p + 1, 0.0);
  a[0] = 1;
  std::vector<double> t(p + 1);
  double E = r[0];
  for (int i = 1; i <= p; ++i) {
    double k = -r[i];
    for (int j = 1; j < i; ++j) k -= a[j] * r[i - j];
    k /= E;
    t = a;
    for (int j = 1; j < i; ++j) a[j] = t[j] + k * t[i - j];
    a[i] = k;
    E *= 1 - k * k;
    if (E <= 0) break;
  }
  return true;
}

// fills x[a, b) by predicting forward from before and backward from after, cross-faded
static void fillGap(std::vector<float>& x, int64_t a, int64_t b) {
  const int64_t n = (int64_t)x.size(), g = b - a;
  if (g <= 0) return;
  const int p = (int)std::clamp<int64_t>(g / 2, 8, 24);
  const int64_t ctx = std::max<int64_t>(8 * g, 512);
  std::vector<double> fwd((size_t)g, 0.0), bwd((size_t)g, 0.0);
  bool hasF = false, hasB = false;
  {  // forward
    int64_t s = std::max<int64_t>(0, a - ctx);
    int len = (int)(a - s);
    if (len > p * 2) {
      std::vector<double> h(x.begin() + s, x.begin() + a), coef;
      if (lpc(h.data(), len, p, coef)) {
        hasF = true;
        std::vector<double> buf(h);
        for (int64_t i = 0; i < g; ++i) {
          double v = 0;
          for (int j = 1; j <= p; ++j) v -= coef[j] * buf[buf.size() - j];
          buf.push_back(v);
          fwd[i] = v;
        }
      }
    }
  }
  {  // backward (the reversed signal after the gap)
    int64_t e = std::min<int64_t>(n, b + ctx);
    int len = (int)(e - b);
    if (len > p * 2) {
      std::vector<double> h(x.rbegin() + (n - e), x.rbegin() + (n - b)), coef;  // reversed x[b, e)
      if (lpc(h.data(), len, p, coef)) {
        hasB = true;
        std::vector<double> buf(h);
        for (int64_t i = 0; i < g; ++i) {
          double v = 0;
          for (int j = 1; j <= p; ++j) v -= coef[j] * buf[buf.size() - j];
          buf.push_back(v);
          bwd[g - 1 - i] = v;
        }
      }
    }
  }
  double va = a > 0 ? x[a - 1] : 0, vb = b < n ? x[b] : 0;
  for (int64_t i = 0; i < g; ++i) {
    double u = (i + 1.0) / (g + 1.0), wf = 0.5 + 0.5 * std::cos(kPi * u);
    double f = hasF ? fwd[i] : va, bk = hasB ? bwd[i] : vb;
    if (!hasF && !hasB) { f = va + (vb - va) * u; bk = f; }
    double v = f * wf + bk * (1 - wf);
    x[a + i] = (float)std::clamp(v, -4.0, 4.0);
  }
}

int declick(Chans& ch, double sr, const Module& m) {
  auto L = findClicks(ch, sr, m.get("s"), m.get("ml"));
  for (auto& c : ch) {
    std::vector<float> dry;
    if (m.amt < 1) dry = c;
    for (auto& iv : L) fillGap(c, iv.first, iv.second);
    if (m.amt < 1)
      for (size_t i = 0; i < c.size(); ++i) c[i] = (float)(dry[i] + (c[i] - dry[i]) * m.amt);
  }
  return (int)L.size();
}

// ---- De-hum: peaking cuts on the fundamental and harmonics, run forward and backward (no phase shift)

double detectHum(const Chans& ch, double sr) {
  if (ch.empty() || ch[0].empty()) return 50;
  int64_t n = std::min<int64_t>((int64_t)ch[0].size(), (int64_t)(sr * 10));
  std::vector<float> mono((size_t)n);
  for (int64_t i = 0; i < n; ++i) { double s = 0; for (auto& c : ch) s += c[i]; mono[i] = (float)(s / ch.size()); }
  auto energy = [&](double f0) {
    double e = 0;
    for (int h = 1; h <= 4; ++h) e += std::pow(10.0, toneDb(mono, sr, f0 * h) / 10);
    return e;
  };
  return energy(60) > energy(50) ? 60 : 50;
}

double dehum(Chans& ch, double sr, const Module& m) {
  double f0 = m.get("f") > 0 ? m.get("f") : detectHum(ch, sr);
  int H = std::clamp((int)m.get("h"), 1, 12);
  double db = -std::fabs(m.get("d")) / 2, Q = 100.0 / std::max(2.0, m.get("w"));
  Chans dry;
  if (m.amt < 1) dry = ch;
  for (int k = 1; k <= H; ++k) {
    double f = f0 * k;
    if (f > sr * 0.45) break;
    double A = std::pow(10.0, db / 40), w0 = 2 * kPi * f / sr, al = std::sin(w0) / (2 * Q), c = std::cos(w0);
    double a0 = 1 + al / A, b0 = (1 + al * A) / a0, b1 = -2 * c / a0, b2 = (1 - al * A) / a0, a1 = -2 * c / a0, a2 = (1 - al / A) / a0;
    for (auto& x : ch)
      for (int dir : {1, -1}) {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        const int64_t n = (int64_t)x.size();
        for (int64_t j = 0; j < n; ++j) {
          int64_t i = dir > 0 ? j : n - 1 - j;
          double v = x[i], y = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
          x2 = x1; x1 = v; y2 = y1; y1 = y;
          x[i] = (float)y;
        }
      }
  }
  if (m.amt < 1)
    for (size_t c = 0; c < ch.size(); ++c)
      for (size_t i = 0; i < ch[c].size(); ++i) ch[c][i] = (float)(dry[c][i] + (ch[c][i] - dry[c][i]) * m.amt);
  return f0;
}

// ---- noise prints: 64 log bands from 30 Hz to Nyquist, dB of the per-bin power (n = 2048, a full-scale sine ~ 0 dB)

namespace {
constexpr int kN = 2048, kBands = 64;
constexpr double kF0 = 30;
double printNorm() { return 16.0 / ((double)kN * kN); }
int bandOf(int k, double sr) {
  double f = k * sr / kN, ny = sr / 2;
  if (f <= kF0) return 0;
  return std::clamp((int)(kBands * std::log(f / kF0) / std::log(ny / kF0)), 0, kBands - 1);
}
// per-frame mean power (raw |X|^2 over channels) at hop n/2
std::vector<std::vector<float>> powerFrames(const Chans& ch) {
  std::vector<std::vector<float>> out;
  if (ch.empty()) return out;
  const int64_t L = (int64_t)ch[0].size();
  const int h = kN / 2, hop = kN / 2;
  al::dsp::RealFft<double> fft(kN);
  std::vector<double> w = hann(kN), re(kN);
  std::vector<std::complex<double>> X(h + 1);
  for (int64_t pos = 0; pos + kN <= std::max<int64_t>(L, kN); pos += hop) {
    std::vector<float> P(h + 1, 0.f);
    for (auto& c : ch) {
      for (int i = 0; i < kN; ++i) { int64_t q = pos + i; re[i] = q < L ? c[q] * w[i] : 0; }
      fft.forward(re.data(), X.data());
      for (int k = 0; k <= h; ++k) P[k] += float(al::dsp::power(X[k]) / ch.size());
    }
    out.push_back(std::move(P));
  }
  return out;
}
std::vector<float> toPrint(const std::vector<double>& bin, double sr) {
  std::vector<double> s(kBands, 0.0), c(kBands, 0.0);
  for (int k = 1; k < (int)bin.size(); ++k) { int b = bandOf(k, sr); s[b] += bin[k]; c[b] += 1; }
  std::vector<float> pr(kBands);
  for (int b = 0; b < kBands; ++b) {
    if (c[b] == 0) {  // a band narrower than a bin: borrow the neighbour (filled below)
      pr[b] = NAN;
      continue;
    }
    pr[b] = (float)(10 * std::log10(std::max(1e-30, s[b] / c[b] * printNorm())));
  }
  for (int b = 0; b < kBands; ++b)
    if (std::isnan(pr[b])) {
      int j = b + 1;
      while (j < kBands && std::isnan(pr[j])) ++j;
      pr[b] = j < kBands ? pr[j] : -120.f;
    }
  return pr;
}
std::vector<double> fromPrint(const std::vector<float>& pr, double sr) {
  std::vector<double> bin(kN / 2 + 1);
  for (int k = 0; k <= kN / 2; ++k) bin[k] = std::pow(10.0, pr[bandOf(k, sr)] / 10) / printNorm();
  return bin;
}
}  // namespace

std::vector<float> learnNoise(const Chans& ch, double sr) {
  auto F = powerFrames(ch);
  std::vector<double> m(kN / 2 + 1, 0.0);
  for (auto& P : F) for (int k = 0; k <= kN / 2; ++k) m[k] += P[k] / (double)F.size();
  return toPrint(m, sr);
}

std::vector<float> autoNoise(const Chans& ch, double sr) {
  auto F = powerFrames(ch);
  if (F.empty()) return std::vector<float>(kBands, -120.f);
  std::vector<std::pair<double, int>> e;
  for (int i = 0; i < (int)F.size(); ++i) e.emplace_back(std::accumulate(F[i].begin(), F[i].end(), 0.0), i);
  std::sort(e.begin(), e.end());
  size_t take = std::max<size_t>(1, e.size() / 10);
  std::vector<double> m(kN / 2 + 1, 0.0);
  for (size_t j = 0; j < take; ++j)
    for (int k = 0; k <= kN / 2; ++k) m[k] += F[e[j].second][k] / (double)take;
  return toPrint(m, sr);
}

// ---- De-noise + De-reverb + De-ess in one STFT pass (the page's cdrWSpecRepair)

void spectralRepair(Chans& ch, double sr, const Module* N, const Module* V, const Module* E) {
  if (ch.empty() || ch[0].size() < 16 || (!N && !V && !E)) return;
  const int n = kN, h = n / 2, hop = n / 4, C = (int)ch.size();
  std::vector<double> nz;
  double fl = 0, fac = 1, smN = 0;
  std::vector<float> Gn;
  bool dl = false;
  if (N) {
    nz = fromPrint(N->np.size() == 64 ? N->np : autoNoise(ch, sr), sr);
    fl = dbToGain(-std::fabs(N->get("r")));
    fac = 0.5 * std::pow(16.0, N->get("s") / 100);
    smN = std::min(0.95, N->get("sm") / 100 * 0.9);
    Gn.assign(h + 1, 1.f);
    for (auto& kv : N->p) if (kv.first == "dl" && kv.second) dl = true;
  }
  int D = 0;
  double dec = 0, amtV = 0, flV = 0;
  std::vector<std::vector<float>> hist;
  std::vector<float> Gv;
  if (V) {
    D = std::max(1, (int)std::lround(0.05 * sr / hop));
    dec = std::exp(-13.8 * D * hop / (sr * std::max(0.1, V->get("t"))));
    amtV = V->get("a") / 100 * 1.5;
    flV = dbToGain(-std::fabs(V->get("r")));
    Gv.assign(h + 1, 1.f);
  }
  int kf = 0;
  double thE = 0, rE = 0, red = 0;
  if (E) {
    kf = (int)std::lround(std::min(sr * 0.45, E->get("f")) * n / sr);
    thE = E->get("th");
    rE = std::fabs(E->get("r"));
  }
  const double rel = std::exp(-hop / (sr * 0.06));
  std::vector<float> Pe(h + 1);
  stftGains(ch, n, hop, [&](int, int64_t, const float* P, float* G) {
    if (N) {
      for (int k = 0; k <= h; ++k) {
        double v = P[k] > 0 ? 1 - fac * nz[k] / P[k] : 0, g = std::max(fl, std::sqrt(std::max(0.0, v)));
        double o = Gn[k], a = g > o ? smN * 0.5 : smN;
        Gn[k] = (float)(o * a + g * (1 - a));
      }
      for (int k = 0; k <= h; ++k) {
        double g = (Gn[std::max(0, k - 1)] + 2 * Gn[k] + Gn[std::min(h, k + 1)]) / 4;
        if (dl) g = 1 - g;
        G[k] *= (float)(1 - N->amt * (1 - g));
      }
    }
    if (V) {
      for (int k = 0; k <= h; ++k) Pe[k] = P[k] * G[k] * G[k];
      hist.push_back(Pe);
      if ((int)hist.size() > D) {
        const std::vector<float>& old = hist.front();
        for (int k = 0; k <= h; ++k) {
          double rv = dec * old[k], v = Pe[k] > 0 ? 1 - amtV * rv / Pe[k] : 0, g = std::max(flV, std::sqrt(std::max(0.0, v)));
          double o = Gv[k], a = g > o ? 0.3 : 0.6;
          Gv[k] = (float)(o * a + g * (1 - a));
          G[k] *= (float)(1 - V->amt * (1 - Gv[k]));
        }
        hist.erase(hist.begin());
      }
    }
    if (E) {
      double s = 0;
      for (int k = kf; k <= h; ++k) s += P[k] * G[k] * G[k];
      double lv = 10 * std::log10(std::max(1e-20, 2 * s / ((double)n * n * 0.375)));
      double want = lv > thE ? std::min(rE, (lv - thE) * 0.6) : 0;
      red = want > red ? want : red * rel + want * (1 - rel);
      if (red > 0.05) {
        double g = dbToGain(-red * E->amt);
        int k0 = std::max(1, (int)std::lround(kf / 1.41));
        for (int k = k0; k <= h; ++k) {
          double u = k >= kf ? 1 : double(k - k0) / std::max(1, kf - k0);
          G[k] *= (float)(1 - u * (1 - g));
        }
      }
    }
    (void)C;
    return true;
  });
}

RepairInfo repair(Chans& ch, double sr, const Repair& r) {
  RepairInfo info;
  if (ch.empty()) return info;
  if (r.click.on) info.clicks = declick(ch, sr, r.click);
  if (r.hum.on) info.humHz = dehum(ch, sr, r.hum);
  if (r.noise.on || r.verb.on || r.ess.on)
    spectralRepair(ch, sr, r.noise.on ? &r.noise : nullptr, r.verb.on ? &r.verb : nullptr, r.ess.on ? &r.ess : nullptr);
  return info;
}

RepairInfo repairStage(Chans& ch, double sr, const frame::Json& sp) { return repair(ch, sr, parseRepair(sp)); }

}  // namespace fn::spectral
