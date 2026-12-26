// Fortuan Native: glides of notes (see glide.h).
#include "pianoroll/glide.h"

#include <algorithm>
#include <cmath>

namespace fn::pr {
using fm::Value;

namespace {
constexpr double kLeast = 1 / 64.0;  // beats: the shortest slide and the shortest note
double num(const Value& v) { return v.isNum() && std::isfinite(v.num()) ? v.num() : 0; }
double r6(double x) { return std::round(x * 1e6) / 1e6; }
Value nexOf(const Note& n) {
  return n.raw.isObj() ? n.raw.get("nex") : Value();
}
Value ptsOf(const Note& n, const char* key) {
  const Value x = nexOf(n);
  return x.isObj() ? x.get(key) : Value();
}
Glide read(const Value& p) {
  Glide g;
  for (size_t i = 0; i < p.size(); ++i) {
    const Value q = p.at(i);
    g.push_back({num(q.at(0)), num(q.at(1)), num(q.at(2)) != 0});
  }
  return g;
}
Value write(const Glide& g) {
  std::vector<Value> v;
  for (const GlidePt& p : g) {
    if (p.soft) v.push_back(fm::makeArr({Value::num(r6(p.t)), Value::num(r6(p.v)), Value::num(1)}));
    else v.push_back(fm::makeArr({Value::num(r6(p.t)), Value::num(r6(p.v))}));
  }
  return fm::makeArr(std::move(v));
}
// the paths that stretch with the note: its pressure and its place on the pad; where none is drawn, and what else is kept of one
struct Along { const char* key; double none; std::initializer_list<const char*> drop; };
const Along kAlong[] = {{"pp", 1, {"pk", "pd"}}, {"pt", .5, {"tk", "ta"}}};
void put(Note& n, const char* key, const Glide& g, std::initializer_list<const char*> drop) {
  const Value raw = n.raw.isObj() ? n.raw : fm::emptyObj(), was = raw.get("nex");
  Value x = was.isObj() ? was : fm::emptyObj();
  for (const char* k : drop) x = fm::objWithout(x, fm::key(k));
  x = g.empty() ? fm::objWithout(x, fm::key(key)) : fm::objWith(x, fm::key(key), write(g));
  n.raw = x.get("ps").isArr() || x.get("pp").isArr() || x.get("pt").isArr() ? fm::objWith(raw, fm::key("nex"), x) : fm::objWithout(raw, fm::key("nex"));
}
double at(const Glide& g, double t, double none) {
  if (g.empty()) return none;
  if (t <= g.front().t) return g.front().v;
  for (size_t i = 1; i < g.size(); ++i)
    if (t < g[i].t) {
      double f = (t - g[i - 1].t) / std::max(1e-9, g[i].t - g[i - 1].t);
      if (g[i].soft) f = f * f * (3 - 2 * f);
      return g[i - 1].v + (g[i].v - g[i - 1].v) * f;
    }
  return g.back().v;
}
// the path between two of its times, as a path of its own; a soft part that is cut goes on as short straight ones
Glide part(const Glide& g, double a, double b, double none) {
  Glide r;
  if (g.empty() || b - a < 1e-9) return r;
  auto add = [&](double t, bool soft) { r.push_back({(t - a) / (b - a), at(g, t, none), soft}); };
  add(a, false);
  for (size_t i = 0; i < g.size(); ++i) {
    const double t0 = i ? g[i - 1].t : a, t1 = g[i].t;
    if (t1 <= a + 1e-9) continue;
    const double l = std::max(a, t0), q = std::min(b, t1);
    if (l >= b - 1e-9) break;
    const bool whole = l <= t0 + 1e-9 && q >= t1 - 1e-9;
    if (g[i].soft && !whole) for (int k = 1; k < 5; ++k) add(l + (q - l) * k / 5, false);
    add(q, g[i].soft && whole);
  }
  if (r.back().t < 1 - 1e-9) add(b, false);
  return r;
}
Glide shifted(Glide g, double v) { for (GlidePt& p : g) p.v += v; return g; }
Glide mirrored(const Glide& g) {
  Glide r;
  for (size_t i = g.size(); i-- > 0;) r.push_back({1 - g[i].t, g[i].v, i + 1 < g.size() && g[i + 1].soft});
  return r;
}
void fuse(Note& a, const Note& b, double slide, bool soft);
}  // namespace

bool hasGlide(const Note& n) { return n.raw.isObj() && ptsOf(n, "ps").size() > 0; }
Glide glideOf(const Note& n) { return n.raw.isObj() ? read(ptsOf(n, "ps")) : Glide{}; }
double glideAt(const Glide& g, double t) { return at(g, t, 0); }

Glide padOf(const Note& n) { return n.raw.isObj() ? read(ptsOf(n, "pt")) : Glide{}; }
double padAt(const Glide& g, double t) { return at(g, t, .5); }
void setPad(Note& n, Glide g) {
  for (GlidePt& p : g) { p.t = std::clamp(p.t, 0.0, 1.0); p.v = std::clamp(p.v, 0.0, 1.0); }
  if (std::all_of(g.begin(), g.end(), [](const GlidePt& p) { return std::fabs(p.v - .5) < 1e-6; })) g.clear();
  put(n, "pt", g, {"tk", "ta"});
}

void setGlide(Note& n, Glide g) {
  for (GlidePt& p : g) { p.t = std::clamp(p.t, 0.0, 1.0); p.v = std::clamp(p.v, -kGlideMost, kGlideMost); }
  std::stable_sort(g.begin(), g.end(), [](const GlidePt& a, const GlidePt& b) { return a.t < b.t; });
  if (!g.empty() && g.front().t > 1e-9) g.insert(g.begin(), {0, g.front().v, false});
  while (g.size() > 1 && g.back().t >= 1 - 1e-9 && g.back().v == g[g.size() - 2].v) g.pop_back();  // it stays there anyway
  if (g.size() == 1 && g[0].v == 0) g.clear();
  put(n, "ps", g, {"sk", "sa"});
}

void glideSpan(const Note& n, int& lo, int& hi) {
  lo = std::min(lo, n.p);
  hi = std::max(hi, n.p);
  if (!hasGlide(n)) return;
  for (const GlidePt& p : glideOf(n)) {
    lo = std::clamp(std::min(lo, n.p + (int)std::floor(p.v + 1e-6)), 0, 127);
    hi = std::clamp(std::max(hi, n.p + (int)std::ceil(p.v - 1e-6)), 0, 127);
  }
}

double glidePeak(const Glide& g) {
  double v = 0;
  for (const GlidePt& p : g) if (std::fabs(p.v) >= std::fabs(v)) v = p.v;
  return v;
}

void reframe(Note& n, double s, double l) {
  const double a = n.s, z = n.l;
  l = std::max(l, 1e-6);
  if (n.raw.isObj() && z > 0 && (std::fabs(a - s) > 1e-9 || std::fabs(z - l) > 1e-9))
    for (const char* k : {"ps", "pp"}) {
      const Glide g = read(ptsOf(n, k));
      if (g.empty()) continue;
      const bool shape = nexOf(n).get(k[1] == 's' ? "sk" : "pk").isStr();
      if (shape || k[1] == 'p') continue;  // a ready-made shape and the pressure stretch with the note
      put(n, k, part(g, (s - a) / z, (s + l - a) / z, 0), {});
      setGlide(n, glideOf(n));
    }
  n.s = s;
  n.l = l;
}

Note splitNote(Note& n, double beat) {
  Note b = n;
  const double k = std::clamp((beat - n.s) / std::max(1e-9, n.l), 0.0, 1.0), end = n.s + n.l;
  const Glide g = glideOf(n);
  b.s = beat;
  b.l = end - beat;
  b.qo = b.ql = 0;
  n.l = beat - n.s;
  if (!g.empty()) {
    const int up = std::clamp(n.p + (int)std::lround(at(g, k, 0)), 0, 127) - n.p;
    b.p = n.p + up;
    setGlide(n, part(g, 0, k, 0));
    setGlide(b, shifted(part(g, k, 1, 0), -up));
  }
  for (const Along& w : kAlong)
    if (const Glide path = read(ptsOf(n, w.key)); !path.empty()) {
      put(n, w.key, part(path, 0, k, w.none), w.drop);
      put(b, w.key, part(path, k, 1, w.none), w.drop);
    }
  return b;
}

bool canJoin(const Note& a, const Note& b) {
  return b.s > a.s + kLeast && b.s + b.l > a.s + a.l * 0.5 && std::fabs(b.p + glideAt(glideOf(b), 0) - a.p - glideAt(glideOf(a), 1)) > 0.01 &&
         std::abs(a.p - b.p) <= kGlideMost;
}

bool joinNotes(Note& a, const Note& b, double slide, bool soft) {
  if (!canJoin(a, b)) return false;
  fuse(a, b, slide, soft);
  return true;
}

void glueNotes(Note& a, const Note& b) {
  if (b.s + b.l <= a.s + a.l) return;
  if (hasGlide(a) || hasGlide(b)) fuse(a, b, 0, false);
  else a.l = b.s + b.l - a.s;
}

void turnGlide(Note& n) {
  Glide g = glideOf(n);
  if (g.empty()) return;
  for (GlidePt& p : g) p.v = -p.v;
  setGlide(n, g);
}

void backGlide(Note& n) {
  if (hasGlide(n)) setGlide(n, mirrored(glideOf(n)));
  for (const Along& w : kAlong) if (const Glide p = read(ptsOf(n, w.key)); !p.empty()) put(n, w.key, mirrored(p), w.drop);
}

namespace {
void fuse(Note& a, const Note& b, double slide, bool soft) {
  const Glide ga = glideOf(a), gb = shifted(glideOf(b), b.p - a.p);
  const double s = a.s, wasL = a.l, L = std::max(b.s + b.l, s + kLeast * 2) - s, on = (b.s - s) / L;
  const double from = std::max(on - std::max(kLeast, slide) / L, 0.0);
  Glide g;
  for (const GlidePt& p : ga) if (const double t = p.t * wasL / L; t < from - 1e-9) g.push_back({t, p.v, p.soft});
  if (g.empty()) g.push_back({0, glideAt(ga, 0), false});
  if (from > 1e-9) g.push_back({from, glideAt(ga, std::min(1.0, from * L / wasL)), false});
  g.push_back({on, gb.empty() ? double(b.p - a.p) : gb.front().v, soft});
  for (size_t i = 1; i < gb.size(); ++i) g.push_back({on + gb[i].t * (1 - on), gb[i].v, gb[i].soft});
  a.l = L;
  a.ql = 0;
  setGlide(a, g);
  for (const Along& w : kAlong) {
    const Glide pa = read(ptsOf(a, w.key)), pb = read(ptsOf(b, w.key));
    if (pa.empty() && pb.empty()) continue;
    Glide p;
    const double end = std::min(on, wasL / L), none = w.none;
    if (pa.empty()) p = {{0, none, false}, {on, none, false}};
    for (const GlidePt& q : pa) if (q.t * wasL / L < on) p.push_back({q.t * wasL / L, q.v, q.soft});
    if (!pa.empty()) p.push_back({end, at(pa, 1, none), false});
    if (pb.empty()) p.push_back({on, none, false});
    for (const GlidePt& q : pb) p.push_back({on + q.t * (1 - on), q.v, q.soft});
    put(a, w.key, p, w.drop);
  }
}
}  // namespace

void scoop(Note& n, double b0, double v, double b1, bool soft) {
  const double was = n.s, end = n.s + n.l;
  if (b0 < n.s - 1e-9) {
    reframe(n, std::max(0.0, b0), end - std::max(0.0, b0));
    b1 = std::max(b1, was);
  }
  const Glide g = glideOf(n);
  const double t = std::clamp((std::clamp(b1, n.s + kLeast, std::max(n.s + kLeast, end)) - n.s) / n.l, 0.0, 1.0);
  Glide r = {{0, v, false}, {t, glideAt(g, t), soft}};
  for (const GlidePt& p : g) if (p.t > t + 1e-6) r.push_back(p);
  setGlide(n, r);
}

void fall(Note& n, double b0, double v, double b1, bool soft) {
  b0 = std::clamp(b0, n.s, n.s + std::max(0.0, n.l - kLeast));
  b1 = std::max(b1, b0 + kLeast);
  if (b1 > n.s + n.l) reframe(n, n.s, b1 - n.s);
  const Glide g = glideOf(n);
  const double t0 = (b0 - n.s) / n.l, t1 = std::min(1.0, (b1 - n.s) / n.l);
  Glide r;
  for (const GlidePt& p : g) if (p.t < t0 - 1e-6) r.push_back(p);
  if (r.empty() && t0 > 1e-6) r.push_back({0, glideAt(g, 0), false});
  r.push_back({t0, glideAt(g, t0), false});
  r.push_back({t1, v, soft});
  setGlide(n, r);
}

}  // namespace fn::pr
