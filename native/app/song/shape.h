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
    r.back().r = a.r;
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
  for (size_t i = 0; i < p.size(); ++i) if (p[i].r > 0) keep[i] = true;  // a random range is never thinned away
  for (size_t a = 0, i = 1; i < p.size(); ++i) if (keep[i]) { rdpPts(p, a, i, tol, keep); a = i; }
  std::vector<Pt> o;
  for (size_t i = 0; i < p.size(); ++i) if (keep[i]) o.push_back(p[i]);
  return o;
}

// the bend that puts a segment's middle at t (0..1 of the way): the inverse of crvF(0.5, c)
inline double bendFor(double t) {
  t = std::clamp(t, 0.001, 0.999);
  const double c = t < 0.5 ? (std::log(t) / std::log(0.5) - 1) / 4 : -(std::log(1 - t) / std::log(0.5) - 1) / 4;
  return std::fabs(c) < 0.01 ? 0 : std::clamp(c, -1.0, 1.0);
}

// the page's asmFit: the fewest lines, each bent, that stay within tol of the dots. Greedy: every line reaches as far as it can.
inline double fitErr(const std::vector<Pt>& S, size_t i, size_t j, double c) {
  const double d = S[j].b - S[i].b, dv = S[j].v - S[i].v;
  double m = 0;
  if (d <= 1e-9) return 0;
  for (size_t k = i + 1; k < j; ++k) m = std::max(m, std::fabs(S[i].v + dv * crvF((S[k].b - S[i].b) / d, c) - S[k].v));
  return m;
}
inline double fitSeg(const std::vector<Pt>& S, size_t i, size_t j, double tol, double& c) {
  c = 0;
  const double e0 = fitErr(S, i, j, 0);
  if (e0 <= tol || std::fabs(S[j].v - S[i].v) < 1e-6) return e0;
  const double g = 0.618034;
  double lo = -1, hi = 1, x1 = hi - g * (hi - lo), x2 = lo + g * (hi - lo), f1 = fitErr(S, i, j, x1), f2 = fitErr(S, i, j, x2);
  for (int n = 0; n < 22; ++n) {
    if (f1 < f2) { hi = x2; x2 = x1; f2 = f1; x1 = hi - g * (hi - lo); f1 = fitErr(S, i, j, x1); }
    else { lo = x1; x1 = x2; f1 = f2; x2 = lo + g * (hi - lo); f2 = fitErr(S, i, j, x2); }
  }
  const double cc = std::round((lo + hi) * 500) / 1000, e = fitErr(S, i, j, cc);
  if (e >= e0) return e0;
  c = cc;
  return e;
}
// the dots from a to b become fewer; the ones just outside are fixed ends, so nothing outside moves. Shaped and bent lines stay.
inline std::vector<Pt> fitPts(const std::vector<Pt>& P, double a, double b, double tol) {
  size_t i0 = 0;
  while (i0 < P.size() && P[i0].b < a - 1e-6) ++i0;
  size_t i1 = i0;
  while (i1 < P.size() && P[i1].b <= b + 1e-6) ++i1;   // one past
  if (i0) --i0;
  if (i1 < P.size()) ++i1;
  if (i1 < i0 + 3) return P;
  std::vector<Pt> out(P.begin(), P.begin() + (long)i0);
  size_t i = i0;
  while (i + 1 < i1) {
    // a jump, a bent or a shaped line is a line of its own, and so is one from a random dot
    auto fixed = [&](size_t k) { return !P[k].s.empty() || P[k].c != 0 || P[k].r > 0 || P[k + 1].b - P[k].b < 1e-7; };
    Pt q = P[i];
    if (fixed(i)) { out.push_back(q); ++i; continue; }
    size_t end = i + 1;
    while (end + 1 < i1 && !fixed(end) && end - i < 3000) ++end;
    size_t good = i + 1, step = 1, bad = 0;
    double c = 0, cg = 0;
    while (good < end) {
      const size_t j = std::min(end, good + step);
      if (fitSeg(P, i, j, tol, c) <= tol) { good = j; cg = c; step *= 2; } else { bad = j; break; }
    }
    while (bad > good + 1) {
      const size_t m = (good + bad) / 2;
      if (fitSeg(P, i, m, tol, c) <= tol) { good = m; cg = c; } else bad = m;
    }
    q.c = cg;
    out.push_back(q);
    i = good;
  }
  out.insert(out.end(), P.begin() + (long)i, P.end());
  return out;
}
// plain dots as few bent lines, found from one end to the other: while dots are added at the far end, the lines before the last stay
inline std::vector<Pt> fitFrom(std::vector<Pt> S, bool fromRight, double tol) {
  auto turn = [](std::vector<Pt>& p) {  // seen from the other side a bend is its opposite, and belongs to the line's other dot
    std::reverse(p.begin(), p.end());
    for (size_t i = 0; i < p.size(); ++i) { p[i].b = -p[i].b; p[i].c = i + 1 < p.size() ? -p[i + 1].c : 0; }
  };
  if (fromRight) turn(S);
  S = fitPts(S, -1e9, 1e9, tol);
  if (fromRight) turn(S);
  return S;
}

// the line from a to z with a dot at each beat of `at` (inside it, in order): every piece is a few bent lines, within 0.2 %
inline std::vector<Pt> cutLine(const Pt& a, const Pt& z, const std::vector<double>& at) {
  const double L = z.b - a.b;
  auto dot = [&](double b) {
    Pt q;
    q.b = b;
    q.v = b >= z.b ? z.v : a.v + (z.v - a.v) * segF((b - a.b) / std::max(1e-9, L), a);
    return q;
  };
  const std::vector<Pt> shape = a.s.empty() ? std::vector<Pt>{} : bake({a, z});
  std::vector<Pt> r;
  double x = a.b;
  for (size_t i = 0; i <= at.size(); ++i) {
    const double y = i < at.size() ? at[i] : z.b;
    std::vector<Pt> S{dot(x)};
    if (!a.s.empty()) { for (const Pt& q : shape) if (q.b > x + 1e-9 && q.b < y - 1e-9) S.push_back(q); }
    else if (a.c != 0) for (int k = 1; k < 32; ++k) S.push_back(dot(x + (y - x) * k / 32));
    S.push_back(dot(y));
    S = fitPts(S, -1e9, 1e9, 0.002);
    if (!r.empty()) r.pop_back();
    r.insert(r.end(), S.begin(), S.end());
    x = y;
  }
  r.front().r = a.r;
  r.front().raw = a.raw;
  return r;
}

// Simplify: runs of small straight lines become bent ones; the bent lines themselves are only fitted again where that takes fewer dots
inline std::vector<Pt> fewerPts(const std::vector<Pt>& P, double tol) {
  std::vector<Pt> open;
  for (size_t i = 0; i < P.size(); ++i) {
    open.push_back(P[i]);
    if (i + 1 >= P.size() || !P[i].s.empty() || P[i].c == 0) continue;
    open.back().c = 0;
    for (int k = 1; k < 16; ++k) { Pt q; q.b = P[i].b + (P[i + 1].b - P[i].b) * k / 16; q.v = P[i].v + (P[i + 1].v - P[i].v) * crvF(k / 16.0, P[i].c); open.push_back(q); }
  }
  std::vector<Pt> f = fitPts(P, -1e9, 1e9, tol), g = fitPts(open, -1e9, 1e9, tol);
  return g.size() < f.size() ? g : f;
}

}  // namespace fn::song
