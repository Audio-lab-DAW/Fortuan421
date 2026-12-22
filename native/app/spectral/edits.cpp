#include "spectral/edits.h"

#include "../../dsp/al_fft.h"

#include <algorithm>
#include <cmath>

namespace fn::spectral {

std::vector<Edit> partsOf(const Edit& e) { return e.k == "sel" ? e.parts : std::vector<Edit>{e}; }

Edit joined(std::vector<Edit> p) {
  if (p.size() == 1 && !p[0].sub) return p[0];
  Edit e;
  e.k = "sel";
  e.parts = std::move(p);
  return e;
}

void moveShape(Edit& e, double db, double q) {
  e.t0 += db; e.t1 += db; e.f0 *= q; e.f1 *= q; e.f *= q;
  for (auto& p : e.pts) { p.first += db; p.second *= q; }
  for (Edit& p : e.parts) moveShape(p, db, q);
}

bool insideShape(const Edit& e, double b, double f, double tol) {
  if (e.k == "sel") {
    bool in = false;
    for (const Edit& p : e.parts) if (insideShape(p, b, f, tol)) in = !p.sub;
    return in;
  }
  double b0, b1, h0, h1;
  e.bounds(b0, b1, h0, h1, 1e9);
  if (b < b0 - tol || b > b1 + tol || f < h0 * .97 || f > h1 * 1.03) return false;
  if (e.k != "harm") return true;
  for (int h = 1; h <= e.n; ++h) if (std::fabs(12 * std::log2(f / (e.f * h))) <= e.w + .3) return true;
  return false;
}

static double num(const frame::Json& j, const char* k, double d) { return j.getNum(k, d); }

Edit parseEdit(const frame::Json& j) {
  Edit e;
  e.id = j.get("id");
  if (const frame::Json* on = j.find("on"); on && on->type == frame::Json::Bool) e.on = on->b;
  e.op = j.get("op", "att");
  if (e.op != "att" && e.op != "erase" && e.op != "heal") e.op = "att";
  e.db = std::fabs(num(j, "db", 24));
  e.k = j.get("k", "box");
  e.t0 = num(j, "t0", 0); e.t1 = num(j, "t1", 0);
  if (e.t1 < e.t0) std::swap(e.t0, e.t1);
  e.f0 = num(j, "f0", 20); e.f1 = num(j, "f1", 20000);
  if (e.f1 < e.f0) std::swap(e.f0, e.f1);
  e.f = num(j, "f", 100); e.n = std::clamp((int)num(j, "n", 8), 1, 64); e.w = num(j, "w", 0.5);
  e.rt = std::max(1e-4, num(j, "rt", 0.05)); e.rf = std::max(0.01, num(j, "rf", 0.15));
  if (const frame::Json* p = j.find("pts"))
    for (auto& q : p->a)
      if (q.a.size() >= 2) e.pts.emplace_back(q.a[0].num(), q.a[1].num());
  if (const frame::Json* sb = j.find("sub")) e.sub = sb->type == frame::Json::Bool && sb->b;
  if (const frame::Json* p = j.find("parts"); p && e.k == "sel")
    for (auto& q : p->a) if (q.type == frame::Json::Obj && q.get("k") != "sel") e.parts.push_back(parseEdit(q));
  return e;
}

static void shapeJson(const Edit& e, frame::Json& o) {
  o.set("k", e.k);
  if (e.k == "box" || e.k == "harm") o.set("t0", e.t0).set("t1", e.t1);
  if (e.k == "box") o.set("f0", e.f0).set("f1", e.f1);
  if (e.k == "harm") o.set("f", e.f).set("n", e.n).set("w", e.w);
  if (e.k == "brush" || e.k == "lasso") {
    frame::Json a = frame::Json::array();
    for (auto& p : e.pts) { frame::Json q = frame::Json::array(); q.push(p.first); q.push(p.second); a.push(q); }
    o.set("pts", a);
    if (e.k == "brush") o.set("rt", e.rt).set("rf", e.rf);
  }
  if (e.k == "sel") {
    frame::Json a = frame::Json::array();
    for (const Edit& p : e.parts) { frame::Json q = frame::Json::object(); shapeJson(p, q); if (p.sub) q.set("sub", true); a.push(q); }
    o.set("parts", a);
  }
}

frame::Json editJson(const Edit& e) {
  frame::Json o = frame::Json::object();
  o.set("id", e.id).set("on", e.on).set("op", e.op);
  if (e.op == "att") o.set("db", e.db);
  shapeJson(e, o);
  return o;
}

std::vector<Edit> parseEdits(const frame::Json& sp, bool soundingOnly) {
  std::vector<Edit> r;
  if (soundingOnly) {
    const frame::Json* eab = sp.find("eab");
    if (eab && ((eab->type == frame::Json::Bool && eab->b) || (eab->type == frame::Json::Num && eab->n != 0))) return r;
  }
  if (const frame::Json* E = sp.find("edits"))
    for (auto& j : E->a) {
      if (j.type != frame::Json::Obj) continue;
      Edit e = parseEdit(j);
      if (soundingOnly && !e.on) continue;
      r.push_back(std::move(e));
    }
  return r;
}

int fftSizeOf(const frame::Json& sp) {
  int n = (int)sp.getNum("n", 2048);
  return n == 1024 || n == 4096 || n == 8192 ? n : 2048;
}

void Edit::bounds(double& b0, double& b1, double& h0, double& h1, double sr) const {
  if (k == "box") { b0 = t0; b1 = t1; h0 = f0; h1 = f1; return; }
  if (k == "harm") { b0 = t0; b1 = t1; h0 = f * std::pow(2.0, -w / 12); h1 = std::min(sr / 2, f * n * std::pow(2.0, w / 12)); return; }
  b0 = 1e30; b1 = -1e30; h0 = 1e30; h1 = -1e30;
  if (k == "sel") {
    for (const Edit& p : parts) {
      if (p.sub) continue;
      double a, b, c, d;
      p.bounds(a, b, c, d, sr);
      b0 = std::min(b0, a); b1 = std::max(b1, b); h0 = std::min(h0, c); h1 = std::max(h1, d);
    }
    if (b0 > b1) { b0 = b1 = 0; h0 = h1 = 0; }
    return;
  }
  for (auto& p : pts) {
    double r = k == "brush" ? rt : 0, o = k == "brush" ? rf : 0;
    b0 = std::min(b0, p.first - r); b1 = std::max(b1, p.first + r);
    h0 = std::min(h0, p.second * std::pow(2.0, -o)); h1 = std::max(h1, p.second * std::pow(2.0, o));
  }
  if (pts.empty()) { b0 = b1 = 0; h0 = h1 = 0; }
}

std::pair<double, double> sampleSpan(const Edit& e, double spb, double sr) {
  double b0, b1, h0, h1;
  e.bounds(b0, b1, h0, h1, sr);
  return {b0 * spb, b1 * spb};
}

// intervals in log2(Hz) the edit covers at sample s
static void intervals(const Edit& e, double spb, double s, double sr, std::vector<std::pair<double, double>>& o) {
  o.clear();
  auto l2 = [](double v) { return std::log2(std::max(1.0, v)); };
  if (e.k == "box") {
    if (s >= e.t0 * spb && s <= e.t1 * spb) o.emplace_back(e.f0 <= 1 ? -10.0 : l2(e.f0), l2(std::max(2.0, e.f1)));
  } else if (e.k == "harm") {
    if (s >= e.t0 * spb && s <= e.t1 * spb)
      for (int i = 1; i <= e.n; ++i) {
        if (e.f * i > sr / 2) break;
        double c = l2(e.f * i);
        o.emplace_back(c - e.w / 12, c + e.w / 12);
      }
  } else if (e.k == "lasso") {
    std::vector<double> xs;
    const auto& P = e.pts;
    for (size_t i = 0; i < P.size(); ++i) {
      auto a = P[i], b = P[(i + 1) % P.size()];
      double sa = a.first * spb, sb = b.first * spb;
      if ((sa <= s && sb > s) || (sb <= s && sa > s)) {
        double u = (s - sa) / (sb - sa);
        xs.push_back(l2(a.second) + (l2(b.second) - l2(a.second)) * u);
      }
    }
    std::sort(xs.begin(), xs.end());
    for (size_t i = 0; i + 1 < xs.size(); i += 2) o.emplace_back(xs[i], xs[i + 1]);
  } else if (e.k == "brush") {
    const double rs = e.rt * spb;
    for (auto& p : e.pts) {
      double d = (s - p.first * spb) / rs;
      if (d * d >= 1) continue;
      double r = e.rf * std::sqrt(1 - d * d), c = l2(p.second);
      o.emplace_back(c - r, c + r);
    }
  }
}

void maskRow(const Edit& e, double spb, double s, int n, double sr, std::vector<float>& row) {
  const int h = n / 2;
  row.assign(h + 1, 0.f);
  if (e.k == "sel") {
    std::vector<float> q;
    for (const Edit& p : e.parts) {
      maskRow(p, spb, s, n, sr, q);
      for (int k = 0; k <= h; ++k) row[k] = p.sub ? row[k] * (1 - q[k]) : std::max(row[k], q[k]);
    }
    return;
  }
  std::vector<std::pair<double, double>> iv;
  intervals(e, spb, s, sr, iv);
  for (auto& [a, z] : iv) {
    // + 1 bin each side: a Hann window spreads a pure tone over its neighbours (the main lobe is +-2 bins)
    double b0 = std::pow(2.0, a) * n / sr - 1, b1 = std::pow(2.0, z) * n / sr + 1;
    if (a <= -9) b0 = -2;
    int k0 = std::max(0, (int)std::floor(b0 - 1.5)), k1 = std::min(h, (int)std::ceil(b1 + 1.5));
    for (int k = k0; k <= k1; ++k) {
      double d = std::max({b0 - k, k - b1, 0.0});
      float m = (float)std::clamp(1.0 - d / 1.5, 0.0, 1.0);
      row[k] = std::max(row[k], m);
    }
  }
}

// mask at a frame centre, smoothed over the frames beside it (soft time edges)
static bool frameMask(const Edit& e, double spb, double sc, int n, int hop, double sr, std::vector<float>& row,
                      std::vector<float>& r1, std::vector<float>& r2) {
  maskRow(e, spb, sc, n, sr, row);
  maskRow(e, spb, sc - hop, n, sr, r1);
  maskRow(e, spb, sc + hop, n, sr, r2);
  bool has = false;
  for (size_t k = 0; k < row.size(); ++k) {
    row[k] = row[k] * 0.5f + r1[k] * 0.25f + r2[k] * 0.25f;
    if (row[k] > 0) has = true;
  }
  return has;
}

// mean power per bin of two frames from p0 (the level just before / after a shape, for Heal)
static std::vector<double> refPower(const Chans& ch, int64_t p0, int n, int hop) {
  const int h = n / 2;
  const int64_t L = (int64_t)ch[0].size();
  al::dsp::RealFft<double> fft(n);
  std::vector<double> w = hann(n), re(n), o(h + 1, 0.0);
  std::vector<std::complex<double>> X(h + 1);
  for (int j = 0; j < 2; ++j) {
    int64_t p = p0 + (int64_t)j * hop;
    for (auto& c : ch) {
      for (int i = 0; i < n; ++i) { int64_t q = p + i; re[i] = q >= 0 && q < L ? c[q] * w[i] : 0; }
      fft.forward(re.data(), X.data());
      for (int k = 0; k <= h; ++k) o[k] += al::dsp::power(X[k]) / (2.0 * ch.size());
    }
  }
  return o;
}

void applyEdits(Chans& ch, double sr, double spb, const std::vector<Edit>& edIn, int n) {
  if (ch.empty() || ch[0].empty() || !isPow2(n)) return;
  std::vector<Edit> E;
  for (auto& e : edIn) if (e.on) E.push_back(e);
  if (E.empty()) return;
  const int h = n / 2, hop = n / 4;
  const int64_t L = (int64_t)ch[0].size();
  struct Span { double s0, s1; std::vector<double> ra, rb; };
  std::vector<Span> sp(E.size());
  double lo = 1e300, hi = -1e300;
  for (size_t i = 0; i < E.size(); ++i) {
    auto [s0, s1] = sampleSpan(E[i], spb, sr);
    sp[i].s0 = s0; sp[i].s1 = s1;
    lo = std::min(lo, s0); hi = std::max(hi, s1);
    if (E[i].op == "heal") {
      sp[i].ra = refPower(ch, (int64_t)std::lround(s0) - n - 2 * hop, n, hop);
      sp[i].rb = refPower(ch, (int64_t)std::lround(s1) + hop, n, hop);
    }
  }
  int64_t a = std::max<int64_t>(0, (int64_t)lo - 2 * n), b = std::min<int64_t>(L, (int64_t)hi + 2 * n);
  if (b <= a) return;
  std::vector<float> row, r1, r2;
  stftGains(ch, n, hop, [&](int, int64_t pos, const float* P, float* G) {
    const double sc = (double)pos + n / 2.0;
    bool any = false;
    for (size_t i = 0; i < E.size(); ++i) {
      if (sc < sp[i].s0 - n || sc > sp[i].s1 + n) continue;
      if (!frameMask(E[i], spb, sc, n, hop, sr, row, r1, r2)) continue;
      any = true;
      if (E[i].op == "heal") {
        double u = std::clamp((sc - sp[i].s0) / std::max(1.0, sp[i].s1 - sp[i].s0), 0.0, 1.0);
        for (int k = 0; k <= h; ++k) {
          float m = row[k];
          if (!m) continue;
          double T = sp[i].ra[k] * (1 - u) + sp[i].rb[k] * u, Pe = P[k] * G[k] * G[k];
          double g = Pe > 1e-20 ? std::min(4.0, std::sqrt(T / Pe)) : 1;
          G[k] *= (float)(1 - m * (1 - g));
        }
      } else {
        double g = E[i].op == "erase" ? 0.0 : dbToGain(-std::fabs(E[i].db));
        for (int k = 0; k <= h; ++k)
          if (row[k]) G[k] *= (float)(1 - row[k] * (1 - g));
      }
    }
    return any;
  }, a, b);
}

Chans extract(const Chans& ch, double sr, double spb, const Edit& sel, int n, bool trim, int64_t* start) {
  Chans out = ch;
  if (ch.empty() || !isPow2(n)) return out;
  const int hop = n / 4;
  const int64_t L = (int64_t)ch[0].size();
  auto [s0, s1] = sampleSpan(sel, spb, sr);
  int64_t a = std::clamp<int64_t>((int64_t)s0 - 2 * n, 0, L), b = std::clamp<int64_t>((int64_t)s1 + 2 * n, 0, L);
  std::vector<float> row, r1, r2;
  stftGains(out, n, hop, [&](int, int64_t pos, const float*, float* G) {
    const double sc = (double)pos + n / 2.0;
    bool has = sc >= s0 - n && sc <= s1 + n && frameMask(sel, spb, sc, n, hop, sr, row, r1, r2);
    for (size_t k = 0; k < row.size(); ++k) G[k] = has ? row[k] : 0.f;
    return true;
  }, a, b);
  for (auto& c : out) {
    std::fill(c.begin(), c.begin() + a, 0.f);
    std::fill(c.begin() + b, c.end(), 0.f);
  }
  if (start) *start = 0;
  if (trim) {
    int64_t t0 = std::clamp<int64_t>((int64_t)s0, 0, L), t1 = std::clamp<int64_t>((int64_t)s1, t0, L);
    for (auto& c : out) c = std::vector<float>(c.begin() + t0, c.begin() + t1);
    if (start) *start = t0;
  }
  return out;
}

Chans renderSelection(const Chans& ch, double sr, double spb, const Edit& sel, int n) {
  Chans o = extract(ch, sr, spb, sel, n, true);
  const int64_t f = (int64_t)(sr * 0.005);
  for (auto& c : o) {
    int64_t L = (int64_t)c.size(), m = std::min(f, L / 2);
    for (int64_t i = 0; i < m; ++i) { float g = float(i) / (float)m; c[i] *= g; c[L - 1 - i] *= g; }
  }
  return o;
}

void spectralStage(Chans& ch, double sr, const frame::Json& sp, double spb) {
  applyEdits(ch, sr, spb, parseEdits(sp, true), fftSizeOf(sp));
}

}  // namespace fn::spectral
