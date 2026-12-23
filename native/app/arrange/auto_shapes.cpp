// Fortuan Native: the Automation editor's shapes. See auto_shapes.h.
#include "arrange/auto_shapes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>

#include "song/shape.h"

namespace fn::ui {

namespace {
using song::Pt;
using Dots = std::vector<Pt>;
constexpr double kJump = 1e-3;
Pt P(double b, double v, std::string s = "", double c = 0) { Pt p; p.b = b; p.v = v; p.s = std::move(s); p.c = c; return p; }

// shapes of a few dots, one cycle: time and value 0..1 (the page's ASMXD)
const std::map<std::string, std::vector<std::pair<double, double>>>& drawn() {
  static const std::map<std::string, std::vector<std::pair<double, double>>> m = {
      {"pump", {{0, .05}, {.45, .95}, {.999, .95}}},
      {"stairsu", {{0, .1}, {.249, .1}, {.25, .37}, {.499, .37}, {.5, .63}, {.749, .63}, {.75, .9}, {.999, .9}}},
      {"stairsd", {{0, .9}, {.249, .9}, {.25, .63}, {.499, .63}, {.5, .37}, {.749, .37}, {.75, .1}, {.999, .1}}},
      {"easein", {{0, 0}, {.25, .06}, {.5, .25}, {.75, .56}, {.999, 1}}},
      {"easeout", {{0, 0}, {.25, .44}, {.5, .75}, {.75, .94}, {.999, 1}}},
      {"bounce", {{0, 1}, {.3, 0}, {.45, .45}, {.58, 0}, {.67, .2}, {.75, 0}, {.8, .08}, {.84, 0}, {.999, 0}}},
      {"heart", {{0, .1}, {.08, 1}, {.16, .15}, {.26, .7}, {.4, .1}, {.999, .1}}},
      {"gate31", {{0, .95}, {.749, .95}, {.75, .05}, {.999, .05}}},
      {"pluck", {{0, 0}, {.02, 1}, {.3, .35}, {.999, .05}}},
      {"risecut", {{0, .05}, {.7, .95}, {.72, .05}, {.999, .05}}}};
  return m;
}
}  // namespace

const std::vector<AutoShape>& autoShapes() {
  static const std::vector<AutoShape> v = {
      {"sine", "Sine", true, false, true}, {"tri", "Triangle", true, true, true}, {"sawup", "Saw up", true, true, true}, {"sawdn", "Saw down", true, true, true},
      {"square", "Square", true, true, true}, {"random", "Random", true, true, true}, {"rampup", "Ramp up", false, true, true}, {"rampdn", "Ramp down", false, true, true},
      {"swell", "Swell", false, true, true}, {"smooth", "Smooth random", true, false, true}, {"flat", "Flat", false, false, true},
      {"pump", "Pump", true, false, false}, {"bounce", "Bounce", true, false, false}, {"pluck", "Pluck", true, false, false},
      {"heart", "Heartbeat", true, false, false}, {"easein", "Ease in", true, false, false}, {"easeout", "Ease out", true, false, false},
      {"stairsu", "Stairs up", true, false, false}, {"stairsd", "Stairs down", true, false, false}, {"gate31", "Gate 3:1", true, false, false}, {"risecut", "Rise and cut", true, false, false}};
  return v;
}
const AutoShape* autoShape(const std::string& id) {
  for (const AutoShape& s : autoShapes()) if (id == s.id) return &s;
  return nullptr;
}

Dots autoGenerate(const AutoControls& o, double a, double b, double n) {
  Dots r;
  const std::string& g = o.gen;
  const double lo = std::min(o.lo, o.hi), hi = std::max(o.lo, o.hi), len = b - a, cv = o.curve;
  n = std::clamp(n, 1.0 / 64, 2000.0);
  auto up = [&](double u) { return lo + (hi - lo) * u; };
  const double L = len / n, e = std::min(kJump, L / 1e4);
  const int whole = (int)std::ceil(n - 1e-6);
  if (g == "mine") {
    for (const Pt& p : o.mine) { Pt q = p; q.b = a + len * p.b; q.v = up(p.v); r.push_back(q); }
    return r;
  }
  if (g == "flat") return {P(a, (lo + hi) / 2), P(b, (lo + hi) / 2)};
  if (g == "rampup" || g == "rampdn") return {P(a, g == "rampup" ? lo : hi, "", cv), P(b, g == "rampup" ? hi : lo)};
  if (g == "swell") {
    for (int i = 0; i <= 48; ++i) r.push_back(P(a + len * i / 48, up(std::pow(std::sin(3.14159265358979 * i / 48), 1 + (cv > 0 ? cv * 50 / 30 : cv * 0.6)))));
    return song::fitPts(r, a, b, 0.004);
  }
  if (g == "random" || g == "smooth") {
    std::mt19937 rng(0x421u + (unsigned)n + 977u * (unsigned)o.seed);
    std::uniform_real_distribution<double> d(lo, hi);
    const bool sm = g == "smooth";
    const int k1 = (int)std::ceil(n * (sm ? 1 : 4) - 1e-6);
    const double step = L / (sm ? 1 : 4);
    for (int k = 0; k < k1; ++k) r.push_back(P(a + step * k, d(rng), sm ? "sc" : "h", sm ? -1 : 0));
    r.push_back(P(a + step * k1, sm ? d(rng) : r.back().v));
  } else if (auto it = drawn().find(g); it != drawn().end()) {
    for (int k = 0; k < whole; ++k) for (auto [t, v] : it->second) r.push_back(P(a + L * (k + t), up(v)));
    r.push_back(P(a + L * whole, up(it->second.back().second)));
  } else {
    for (int k = 0; k < whole; ++k) {
      const double s = a + L * k;
      if (g == "sine") { r.push_back(P(s, lo, "sc", -1)); r.push_back(P(s + L / 2, hi, "sc", -1)); }
      else if (g == "tri") { r.push_back(P(s, lo, "", cv)); r.push_back(P(s + L / 2, hi, "", -cv)); }
      else if (g == "sawup") { r.push_back(P(s, lo, "", cv)); r.push_back(P(s + L - e, hi)); }
      else if (g == "sawdn") { r.push_back(P(s, hi, "", cv)); r.push_back(P(s + L - e, lo)); }
      else if (g == "square") { r.push_back(P(s, hi, "h")); r.push_back(P(s + L / 2, lo, "h")); }
    }
    if (!r.empty()) r.push_back(P(a + L * whole, g == "sawdn" ? hi : lo));
  }
  if (cv != 0 && (g == "square" || g == "random")) {  // softer edges: to the right they get slower, to the left the steps lean in
    Dots q;
    for (size_t i = 0; i + 1 < r.size(); ++i) {
      const double w = (r[i + 1].b - r[i].b) * std::fabs(cv) * 0.9;
      q.push_back(P(r[i].b, r[i].v));
      q.push_back(P(r[i + 1].b - w, r[i].v, "", cv > 0 ? 0 : 0.5));
    }
    q.push_back(P(r.back().b, r.back().v));
    r = std::move(q);
  }
  if (std::fabs(n - whole) > 1e-6 && !r.empty()) r = autoSlice(r, a, b);  // the last cycle is cut where the range ends
  if (!r.empty()) r.back().b = std::min(r.back().b, b);
  if (std::fabs(o.speed) > 1e-3) {  // speed ~ exp(k(1 - 2u)): the first cycles are up to 400 times faster than the last, or the other way round
    const double k = o.speed * 3, E = 1 - std::exp(-2 * k);
    for (Pt& p : r) p.b = a + len * std::clamp(-std::log(1 - std::clamp((p.b - a) / len, 0.0, 1.0) * E) / (2 * k), 0.0, 1.0);
  }
  return r;
}

namespace {
// the line between p[i] and p[i + 1] as plain dots, both ends too
Dots plain(const Pt& a, const Pt& z, int n) {
  if (!a.s.empty()) return song::bake({a, z});
  Dots r;
  for (int k = 0; k <= n; ++k) r.push_back(P(a.b + (z.b - a.b) * k / n, a.v + (z.v - a.v) * song::segF((double)k / n, a)));
  return r;
}

}  // namespace

// the part of a lane from a to b, with a dot on each edge. A bent line that an edge cuts turns into short straight ones
Dots autoSlice(const Dots& p, double a, double b) {
  if (p.empty()) return {};
  Dots q;
  for (size_t i = 0; i < p.size(); ++i) {
    if (i + 1 < p.size() && p[i].s != "h" && (!p[i].s.empty() || p[i].c != 0)) {
      auto cuts = [&](double e) { return e > p[i].b + 1e-9 && e < p[i + 1].b - 1e-9; };
      if (cuts(a) || cuts(b)) { Dots f = plain(p[i], p[i + 1], 16); q.insert(q.end(), f.begin(), f.end() - 1); continue; }
    }
    q.push_back(p[i]);
  }
  Dots r;
  size_t i = 0;
  while (i < q.size() && q[i].b < a - 1e-9) ++i;
  if (i >= q.size() || q[i].b > a + 1e-9) r.push_back(P(a, song::ptsAt(q, a, 0), i > 0 && i < q.size() ? q[i - 1].s : ""));
  for (; i < q.size() && q[i].b <= b + 1e-9; ++i) r.push_back(q[i]);
  if (r.back().b < b - 1e-9) r.push_back(P(b, song::ptsAt(q, b, 0)));
  else if (b > a) { r.back().s.clear(); r.back().c = 0; }
  return r;
}

// one shape a line: name TAB time,value,bend,look;...
std::vector<SavedShape> readShapes(const std::string& text) {
  std::vector<SavedShape> r;
  for (size_t i = 0; i < text.size();) {
    size_t e = text.find('\n', i);
    if (e == std::string::npos) e = text.size();
    const std::string l = text.substr(i, e - i);
    i = e + 1;
    const size_t t = l.find('\t');
    if (t == std::string::npos) continue;
    SavedShape s;
    s.name = l.substr(0, t);
    const char* p = l.c_str() + t + 1;
    while (*p) {
      double v[3] = {0, 0, 0};
      char* q = nullptr;
      bool ok = true;
      for (double& x : v) { x = std::strtod(p, &q); if (q == p || *q != ',' || !std::isfinite(x)) { ok = false; break; } p = q + 1; }
      if (!ok) break;
      std::string look;
      while (*p && *p != ';') look += *p++;
      if (*p == ';') ++p;
      s.pts.push_back(P(std::clamp(v[0], 0.0, 1.0), std::clamp(v[1], 0.0, 1.0), look, std::clamp(v[2], -1.0, 1.0)));
    }
    if (s.pts.size() > 1) r.push_back(std::move(s));
  }
  return r;
}
std::string writeShapes(const std::vector<SavedShape>& all) {
  std::string r;
  for (const SavedShape& s : all) {
    for (char c : s.name) r += c == '\t' || c == '\n' || c == '\r' ? ' ' : c;
    r += '\t';
    for (const Pt& p : s.pts) { char t[96]; std::snprintf(t, sizeof t, "%.6g,%.5g,%.4g,%s;", p.b, p.v, p.c, p.s.c_str()); r += t; }
    r += '\n';
  }
  return r;
}

}  // namespace fn::ui
