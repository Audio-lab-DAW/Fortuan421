// Fortuan Native: the Automation editor's shapes. See auto_shapes.h.
#include "arrange/auto_shapes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

#include "song/shape.h"

namespace fn::ui {

namespace {
using song::Pt;
using Dots = std::vector<Pt>;
constexpr double kJump = 1e-3;
constexpr double kRound = -0.82;  // how steep the S-curve is that comes closest to a sine
Pt P(double b, double v, std::string s = "", double c = 0) { Pt p; p.b = b; p.v = v; p.s = std::move(s); p.c = c; return p; }

}  // namespace

const std::vector<AutoShape>& autoShapes() {
  using S = ShapeParam;
  static const char *W = "Waves", *O = "Once over the range", *R = "Random", *B = "Rhythm";
  static const S curve{S::Curve, "Curve", "Bends the lines of the shape: slow at first, or fast at first", -1, 1, 0};
  static const S peak{S::Form, "Peak", "Where the highest point is: early or late in each cycle", 0.05, 0.95, 0.5};
  static const S ease{S::Form, "Strength", "How strongly it speeds up or slows down", 0, 1, 0.25};
  static const S stairs{S::Count, "Stairs", "How many stairs there are", 2, 16, 4};
  static const std::vector<AutoShape> v = {
      {"sine", "Sine", W, "Cycles", 4, {peak}},
      {"tri", "Triangle", W, "Cycles", 4, {peak, curve}},
      {"sawup", "Saw up", W, "Cycles", 4, {curve}},
      {"sawdn", "Saw down", W, "Cycles", 4, {curve}},
      {"square", "Square", W, "Cycles", 4, {{S::Form, "Width", "How long it stays up in each cycle", 0.03, 0.97, 0.5}, {S::Curve, "Edges", "Softer edges: slow ones, or steps that lean in", -1, 1, 0}}},
      {"rampup", "Ramp up", O, nullptr, 1, {curve}},
      {"rampdn", "Ramp down", O, nullptr, 1, {curve}},
      {"swell", "Swell", O, nullptr, 1, {peak, {S::Curve, "Fullness", "A slim or a broad hill", -1, 1, 0}}},
      {"flat", "Flat", O, nullptr, 1, {}},
      {"random", "Random steps", R, "Steps", 16, {{S::Curve, "Edges", "Softer edges: slow ones, or steps that lean in", -1, 1, 0}}},
      {"smooth", "Random waves", R, "Points", 8, {}},
      {"pump", "Pump", B, "Cycles", 4, {{S::Form, "Recover", "How long it takes to come back up", 0.05, 0.99, 0.45}, curve}},
      {"pluck", "Pluck", B, "Cycles", 4, {{S::Form, "Decay", "How long it rings", 0.03, 0.95, 0.3}}},
      {"bounce", "Bounce", B, "Cycles", 1, {{S::Count, "Bounces", "How often it bounces", 1, 10, 4}, {S::Form, "Bounciness", "How high it comes back each time", 0.1, 0.92, 0.45}}},
      {"heart", "Heartbeat", B, "Cycles", 4, {{S::Form, "2nd beat", "How strong the second beat is", 0, 1, 0.7}}},
      {"easein", "Ease in", B, "Cycles", 1, {ease}},
      {"easeout", "Ease out", B, "Cycles", 1, {ease}},
      {"stairsu", "Stairs up", B, "Cycles", 1, {stairs}},
      {"stairsd", "Stairs down", B, "Cycles", 1, {stairs}},
      {"risecut", "Rise and cut", B, "Cycles", 1, {{S::Form, "Cut at", "Where it is cut off", 0.05, 0.97, 0.7}, curve}}};
  return v;
}
const AutoShape* autoShape(const std::string& id) {
  static const AutoShape own{"mine", "Your shape", "Yours", "Repeats", 1, {}};
  if (id == own.id) return &own;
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
  const AutoShape* sh = autoShape(g);
  if (!sh) return r;
  const ShapeParam *fp = sh->param(ShapeParam::Form), *cp = sh->param(ShapeParam::Count);
  const double form = fp ? (o.form < 0 ? fp->rest : std::clamp(o.form, fp->lo, fp->hi)) : 0;
  const int count = cp ? std::clamp(o.count > 0 ? o.count : (int)cp->rest, (int)cp->lo, (int)cp->hi) : 0;
  if (g == "flat") return {P(a, (lo + hi) / 2), P(b, (lo + hi) / 2)};
  if (g == "rampup" || g == "rampdn") return {P(a, g == "rampup" ? lo : hi, "", cv), P(b, g == "rampup" ? hi : lo)};
  if (g == "swell") {
    for (int i = 0; i <= 48; ++i) {
      const double u = i / 48.0, h = u < form ? u / form / 2 : 0.5 + (u - form) / (1 - form) / 2;
      r.push_back(P(a + len * u, up(std::pow(std::sin(3.14159265358979 * h), 1 + (cv > 0 ? cv * 50 / 30 : cv * 0.6)))));
    }
    return song::fitPts(r, a, b, 0.004);
  }
  if (g == "random" || g == "smooth") {
    std::mt19937 rng(0x421u + 977u * (unsigned)o.seed);
    std::uniform_real_distribution<double> d(lo, hi);
    const bool sm = g == "smooth";
    for (int k = 0; k < whole; ++k) r.push_back(P(a + L * k, d(rng), sm ? "sc" : "h", sm ? -1 : 0));
    r.push_back(P(a + L * whole, sm ? d(rng) : r.back().v));
  } else {
    std::vector<Pt> one;  // one cycle, time 0..1; what follows on its end is the next one's start
    double end = -1;      // the value at the very end, if that is not the start
    auto at = [&](double t, double v, const char* s = "", double c = 0) { one.push_back(P(t, v, s, c)); };
    const double j = e / L;  // a jump
    if (g == "mine") { for (const Pt& p : o.mine) { one.push_back(p); one.back().b = std::min(p.b, 1 - j); } if (!one.empty()) end = o.mine.back().v; }
    else if (g == "sine") { at(0, 0, "sc", kRound); at(form, 1, "sc", kRound); }
    else if (g == "tri") { at(0, 0, "", cv); at(form, 1, "", -cv); }
    else if (g == "sawup") { at(0, 0, "", cv); at(1 - j, 1); }
    else if (g == "sawdn") { at(0, 1, "", cv); at(1 - j, 0); }
    else if (g == "square") { at(0, 1, "h"); at(form, 0, "h"); end = 0; }
    else if (g == "pump") { at(0, 0.05, "", cv); at(form, 0.95); at(1 - j, 0.95); }
    else if (g == "pluck") { at(0, 0); at(0.02, 1, "", -0.45); at(0.02 + 0.98 * form, 0.04); at(1 - j, 0); }
    else if (g == "heart") { at(0, .1); at(.08, 1); at(.16, .15); at(.26, .1 + .9 * form); at(.4, .1); at(1 - j, .1); }
    else if (g == "easein" || g == "easeout") {
      const double p = 1.35 + 2.6 * form;  // a bent line says the same as a power (song/shape.h, crvF)
      at(0, 0, "", (g == "easein" ? 1 : -1) * (p - 1) / 4);
      at(1 - j, 1);
    } else if (g == "stairsu" || g == "stairsd") {
      for (int k = 0; k < count; ++k) at((double)k / count, 0.1 + 0.8 * (g == "stairsu" ? k : count - 1 - k) / (count - 1), "h");
      end = g == "stairsu" ? 0.9 : 0.1;
    } else if (g == "risecut") { at(0, 0.05, "", cv); at(form, 0.95); at(std::min(form + 0.02, 1 - j), 0.05); at(1 - j, 0.05); }
    else if (g == "bounce") {  // it falls from the top; every bounce is `form` times as high and lasts the root of that as long
      double t = 1, sum = 1, h = 1, x = 1;
      const double q = std::sqrt(form);
      for (int k = 0; k < count; ++k) { t *= q; sum += 2 * t; }
      const double unit = 0.97 / sum;
      at(0, 1, "", 0.25);  // c 0.25 = a square: a falling thing
      double b0 = unit;
      for (int k = 0; k < count; ++k) {
        h *= form;
        x *= q;
        at(b0, 0, "", -0.25);
        at(b0 + unit * x, h, "", 0.25);
        b0 += 2 * unit * x;
      }
      at(b0, 0);
      at(1 - j, 0);
    }
    if (one.empty()) return r;
    for (int k = 0; k < whole; ++k) for (const Pt& p : one) { r.push_back(p); r.back().b = a + L * (k + p.b); r.back().v = up(p.v); }
    r.push_back(P(a + L * whole, up(end >= 0 ? end : one.size() > 1 && one.back().b >= 1 - 2 * j ? one.back().v : one[0].v)));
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

// the part of a lane from a to b, with a dot on each edge. A bent line that an edge cuts keeps its course there (cutLine)
Dots autoSlice(const Dots& p, double a, double b) {
  if (p.empty()) return {};
  Dots q;
  for (size_t i = 0; i < p.size(); ++i) {
    if (i + 1 < p.size() && p[i].s != "h" && (!p[i].s.empty() || p[i].c != 0)) {
      std::vector<double> at;
      for (double e : {a, b}) if (e > p[i].b + 1e-9 && e < p[i + 1].b - 1e-9 && (at.empty() || e > at.back() + 1e-9)) at.push_back(e);
      if (!at.empty()) { Dots f = song::cutLine(p[i], p[i + 1], at); q.insert(q.end(), f.begin(), f.end() - 1); continue; }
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

// ================================================================================================ the other controls

double autoBendWeight(const AutoBend& d, double u) {
  const double at = std::clamp(d.at, 0.0, 1.0), w = std::clamp(d.width, 0.01, 1.0);
  auto soft = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
  if (d.kind == AutoBend::Start) return 1 - soft((u - at) / w + 0.5);
  if (d.kind == AutoBend::End) return soft((u - at) / w + 0.5);
  // a hill never reaches over the range's ends, so the line goes on there without a jump
  const double side = u < at ? std::min(w, at) : std::min(w, 1 - at), off = std::fabs(u - at);
  if (side < 1e-9) return off < 1e-9 ? 1 : 0;
  if (off >= side) return 0;
  const double t = 1 - off / side;
  return d.kind == AutoBend::Spike ? t * t : 0.5 - 0.5 * std::cos(3.14159265358979 * t);
}

namespace {
// one line of the lane as straight pieces, n of them where it is bent
Dots plain(const Pt& a, const Pt& z, int n) {
  if (!a.s.empty()) return song::bake({a, z});
  Dots r;
  for (int k = 0; k <= n; ++k) r.push_back(P(a.b + (z.b - a.b) * k / n, a.v + (z.v - a.v) * song::segF((double)k / n, a)));
  return r;
}
// every shaped and bent line as straight pieces, none longer than `most` (what is worked out in between; fitPts makes few lines of it)
Dots straight(const Dots& p, double most) {
  Dots r;
  for (size_t i = 0; i + 1 < p.size(); ++i) {
    Dots f = plain(p[i], p[i + 1], p[i].c != 0 ? 8 : 1);
    for (size_t k = 0; k + 1 < f.size(); ++k) {
      const int n = most > 0 ? std::clamp((int)std::ceil((f[k + 1].b - f[k].b) / most), 1, 256) : 1;
      for (int j = 0; j < n; ++j) r.push_back(P(f[k].b + (f[k + 1].b - f[k].b) * j / n, f[k].v + (f[k + 1].v - f[k].v) * j / n));
    }
  }
  if (!p.empty()) r.push_back(P(p.back().b, p.back().v));
  return r;
}
}  // namespace

Dots autoWork(const AutoControls& o, Dots mid, double a, double b) {
  const double len = b - a;
  if (mid.empty() || len <= 0) return mid;
  if (o.slide != 0) {
    const double by = std::fmod(std::fmod(o.slide, len) + len, len);
    if (by > 1e-6 && by < len - 1e-6) {
      Dots tail = autoSlice(mid, b - by, b), front = autoSlice(mid, a, b - by);
      for (Pt& p : tail) p.b -= len - by;
      for (Pt& p : front) p.b += by;
      if (std::fabs(tail.back().v - front.front().v) < 1e-6) tail.pop_back();
      else front.front().b += std::min(kJump, front.size() > 1 ? (front[1].b - front[0].b) / 2 : kJump);
      tail.insert(tail.end(), front.begin(), front.end());
      mid = std::move(tail);
    }
  }
  if (o.shift != 0) {
    const double pw = std::pow(2, -o.shift * 2.5);
    for (Pt& p : mid) p.b = a + len * std::pow(std::clamp((p.b - a) / len, 0.0, 1.0), pw);
  }
  auto middle = [&] {
    double mn = 1, mx = 0;
    for (const Pt& p : mid) { mn = std::min(mn, p.v); mx = std::max(mx, p.v); }
    return (mn + mx) / 2;
  };
  if (o.scale != 0) { const double m = middle(); for (Pt& p : mid) p.v = m + (p.v - m) * (1 + o.scale); }
  for (Pt& p : mid) p.v = std::clamp(p.v + o.offset, 0.0, 1.0);
  if (o.ramp != 0 || o.bent()) {
    const size_t was = mid.size();
    double fine = len / 64;  // a narrow bend needs shorter pieces
    for (const AutoBend& d : o.bends) if (d.amt != 0) fine = std::min(fine, len * std::max(0.02, d.width) / 12);
    mid = straight(mid, o.bent() ? fine : 0);
    const double m = middle();
    for (Pt& p : mid) {
      const double u = (p.b - a) / len;
      double pull = 0, swing = 0;
      for (const AutoBend& d : o.bends) (d.kind == AutoBend::Swing ? swing : pull) += d.amt * autoBendWeight(d, u);
      if (swing != 0) p.v = std::clamp(m + (p.v - m) * (swing > 0 ? 1 + 3 * swing : std::max(0.0, 1 + swing)), 0.0, 1.0);
      p.v = std::clamp(p.v + o.ramp * 2 * (u - .5), 0.0, 1.0);
      pull = std::clamp(pull, -1.0, 1.0);
      p.v += pull >= 0 ? (1 - p.v) * pull : p.v * pull;
    }
    if (mid.size() > was) mid = song::fitPts(mid, a, b, 0.003);
  }
  if (o.flip) { const double m = middle(); for (Pt& p : mid) p.v = std::clamp(2 * m - p.v, 0.0, 1.0); }
  if (o.reverse) {
    Dots r(mid.rbegin(), mid.rend());
    for (Pt& x : r) x.b = a + b - x.b;
    // a segment's shape sits on its first dot: after the turn that is the dot at its other end
    for (size_t k = 0; k + 1 < r.size(); ++k) { const Pt& q = mid[mid.size() - 2 - k]; r[k].s = q.s; r[k].c = -q.c; }
    r.back().s.clear();
    r.back().c = 0;
    // a hold keeps the value of its first dot, which is the later one now: two dots instead
    Dots h;
    for (size_t k = 0; k < r.size(); ++k) {
      if (r[k].s != "h" || k + 1 >= r.size()) { h.push_back(r[k]); continue; }
      Pt q = r[k];
      const double v = r[k + 1].v, e = std::min(kJump, (r[k + 1].b - q.b) / 4);
      q.s.clear();
      if (std::fabs(v - q.v) < 1e-9 || e <= 0) { h.push_back(q); continue; }
      h.push_back(q);
      h.push_back(P(q.b + e, v));
    }
    mid = std::move(h);
  }
  if (o.simplify > 0) {
    const double tol = 0.002 * std::pow(50.0, o.simplify);
    Dots s = song::simplifyPts(mid, tol), f = song::fitPts(song::bake(mid), a, b, tol);
    mid = f.size() < s.size() ? f : s;
  }
  return mid;
}

}  // namespace fn::ui
