// Fortuan Native (stage 7b): automation segment shapes, as the page's crvF / tlShape / tlBake (task TLA, PR 217).
// A segment's look is set on its FIRST dot: c = bend (-1..1, a power curve) or, with s, a shape
//   h hold, sc S-curve, st stairs, sn sine, pu pulse (c = steepness / count).
// 421Thalamus reads b, v, c only: shaped segments go to it baked into plain dots (bake), exactly as the page sends them.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::song {

inline double crvF(double t, double c) {
  if (!c) return t;
  const double pw = 1 + std::fabs(c) * 4;
  return c > 0 ? std::pow(t, pw) : 1 - std::pow(1 - t, pw);
}
inline int shapeK(double c) { return 2 + (int)std::lround((c + 1) * 3.5); }
inline int shapeNs(double c) { return 2 + (int)std::lround((c + 1) * 3); }
inline double shapeF(double t, const std::string& s, double c) {
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  if (s == "h") return t < 1 ? 0 : 1;
  if (s == "sc") { double p = 1.2 + (c + 1) * 2.5, x = std::pow(t, p); return x / (x + std::pow(1 - t, p)); }
  if (s == "st") { int n = shapeNs(c); return t >= 1 ? 1 : std::min(1.0, std::floor(t * n) / (n - 1)); }
  if (s == "sn") return .5 - .5 * std::cos(3.14159265358979 * (2 * shapeK(c) - 1) * t);
  if (s == "pu") { double x = t * (2 * shapeK(c) - 1) / 2; return t >= 1 ? 1 : (x - std::floor(x)) < .5 ? 0 : 1; }
  return crvF(t, c);
}
inline double segF(double t, const Pt& a) { return a.s.empty() ? crvF(t, a.c) : shapeF(t, a.s, a.c); }
inline std::vector<double> shapeEdges(const std::string& s, double c) {
  std::vector<double> r;
  if (s == "st") { int n = shapeNs(c); for (int j = 1; j < n; ++j) r.push_back((double)j / n); }
  else if (s == "pu") { int m = 2 * shapeK(c) - 1; for (int j = 1; j < m; ++j) r.push_back((double)j / m); }
  return r;
}

// the value at beat b (the page's envAt with tlF)
inline double ptsAt(const std::vector<Pt>& p, double b, double def) {
  if (p.empty()) return def;
  if (b <= p[0].b) return p[0].v;
  for (size_t i = 1; i < p.size(); ++i)
    if (b <= p[i].b) {
      double t = (b - p[i - 1].b) / std::max(1e-9, p[i].b - p[i - 1].b);
      return p[i - 1].v + (p[i].v - p[i - 1].v) * segF(t, p[i - 1]);
    }
  return p.back().v;
}

// tlBake: shaped segments become plain dots (bends stay as c)
inline std::vector<Pt> bake(const std::vector<Pt>& P) {
  bool any = false;
  for (const Pt& q : P) any = any || !q.s.empty();
  if (!any) return P;
  std::vector<Pt> r;
  auto push = [&](double b, double v) { Pt q; q.b = b; q.v = v; r.push_back(q); };
  for (size_t i = 0; i < P.size(); ++i) {
    const Pt& a = P[i];
    if (a.s.empty() || i + 1 >= P.size()) { Pt q = a; q.s.clear(); r.push_back(q); continue; }
    const Pt& z = P[i + 1];
    push(a.b, a.v);
    const double L = z.b - a.b;
    if (L <= 1e-9) continue;
    auto at = [&](double t) { return a.v + (z.v - a.v) * shapeF(t, a.s, a.c); };
    if (a.s == "sc" || a.s == "sn") {
      int n = a.s == "sn" ? std::min(1024, 24 * shapeK(a.c)) : 32;
      for (int k = 1; k < n; ++k) push(a.b + L * k / n, at((double)k / n));
    } else {
      const double e = std::min(1e-3, L / 1e4);
      for (double t : shapeEdges(a.s, a.c)) { push(a.b + L * t - e, at(t - 1e-9)); push(a.b + L * t, at(t)); }
      push(z.b - e, at(1 - 1e-9));
    }
  }
  return r;
}

// Ramer-Douglas-Peucker on a lane's dots (Simplify); tolerance in value units. Shapes stay on the dots kept.
inline void rdpPts(const std::vector<Pt>& p, size_t a, size_t b, double tol, std::vector<bool>& keep) {
  if (b <= a + 1) return;
  double best = -1;
  size_t at = a;
  for (size_t i = a + 1; i < b; ++i) {
    double t = (p[i].b - p[a].b) / std::max(1e-9, p[b].b - p[a].b), d = std::fabs(p[i].v - (p[a].v + (p[b].v - p[a].v) * t));
    if (d > best) { best = d; at = i; }
  }
  if (best > tol) { keep[at] = true; rdpPts(p, a, at, tol, keep); rdpPts(p, at, b, tol, keep); }
}
inline std::vector<Pt> simplifyPts(const std::vector<Pt>& p, double tol) {
  if (p.size() < 3) return p;
  std::vector<bool> keep(p.size(), false);
  keep.front() = keep.back() = true;
  rdpPts(p, 0, p.size() - 1, tol, keep);
  std::vector<Pt> o;
  for (size_t i = 0; i < p.size(); ++i) if (keep[i]) o.push_back(p[i]);
  return o;
}

}  // namespace fn::song
