// Fortuan Native: the trim of an automation lane (see auto_trim.h).
#include "song/auto_trim.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "song/arrange_time.h"
#include "song/knobs.h"
#include "song/shape.h"

namespace fn::song {
using fm::Value;

bool trimInDb(const std::string& pid) { return pid.size() > 4 && pid.compare(pid.size() - 4, 4, ":vol") == 0 && pid.rfind("t:", 0) == 0; }
double trimMost(const std::string& pid) { return trimInDb(pid) ? 48 : 1; }
double trimFader(const std::string& pid) { return trimInDb(pid) ? 12 : 0.5; }

double AutoTrim::at(double b) const {
  if (dots.empty()) return level;
  if (b <= dots.front().b) return level + dots.front().v;
  for (size_t i = 1; i < dots.size(); ++i)
    if (b <= dots[i].b) {
      const Pt &p = dots[i - 1], &q = dots[i];
      const double t = (b - p.b) / std::max(1e-9, q.b - p.b);
      return level + p.v + (q.v - p.v) * t * t * (3 - 2 * t);
    }
  return level + dots.back().v;
}

double trimmed(double v, double by, bool db) {
  if (by == 0) return v;
  if (!db) return std::clamp(v + by, 0.0, 1.0);
  if (v <= 0.001) return v;  // silence stays silence
  return std::clamp(taperPos(taperDb(v) + by), 0.0, 1.0);
}
double trimFor(double from, double to, bool db) {
  if (!db) return to - from;
  return from <= 0.001 ? 0 : taperDb(std::max(0.002, to)) - taperDb(from);
}
std::string trimText(double by, bool db) {
  char b[32];
  if (db) std::snprintf(b, sizeof b, "%+.1f dB", std::fabs(by) < 0.05 ? 0.0 : by);
  else std::snprintf(b, sizeof b, "%+d %%", (int)std::lround(by * 100));
  std::string s = b;
  if (s.compare(0, 4, "+0.0") == 0 || s.compare(0, 3, "+0 ") == 0) s.erase(0, 1);
  if (s[0] == '-') s = "\xE2\x88\x92" + s.substr(1);
  return s;
}

// The dots drawn by hand all stay dots. New ones come only where the trim line bends, as few as follow it.
std::vector<Pt> trimBake(const std::vector<Pt>& base, const AutoTrim& t, bool db) {
  if (base.empty() || t.none()) return base;
  bool random = false;
  for (const Pt& p : base) random = random || p.r > 0;
  std::vector<Pt> out;
  if (t.dots.empty() || random) {  // (a random dot's range hangs on its dot: only the dots move)
    out = base;
    for (Pt& p : out) p.v = trimmed(p.v, t.at(p.b), db);
    return out;
  }
  auto flat = [&](double a, double b) {
    const double v = t.at(a);
    if (std::fabs(t.at(b) - v) > 1e-9) return false;
    for (const Pt& d : t.dots) if (d.b > a && d.b < b && std::fabs(t.level + d.v - v) > 1e-9) return false;
    return true;
  };
  // one stretch without a dot of either line inside: fine steps, then the fewest bent lines through them
  auto stretch = [&](double a, double b, const std::function<double(double)>& of, const Pt& first) {
    const int n = std::clamp((int)std::ceil((b - a) * 4), 8, 48);
    std::vector<Pt> s;
    for (int i = 0; i <= n; ++i) {
      Pt q;
      if (i == 0) q.raw = first.raw;
      q.b = a + (b - a) * i / n;
      q.v = trimmed(of(q.b), t.at(q.b), db);
      s.push_back(q);
    }
    s = fitPts(s, a, b, 0.003);
    s.pop_back();  // the next stretch begins with it
    out.insert(out.end(), s.begin(), s.end());
  };
  auto along = [&](double a, double b, const std::function<double(double)>& of, const Pt& first) {
    double from = a;
    Pt f = first;
    for (const Pt& d : t.dots)
      if (d.b > from + 1e-6 && d.b < b - 1e-6) { stretch(from, d.b, of, f); from = d.b; f = Pt(); }
    stretch(from, b, of, f);
  };
  const std::vector<Pt> P = bake(base);
  const double t0 = t.dots.front().b, t1 = t.dots.back().b;
  if (t0 < P.front().b - 1e-6) { const double v = P.front().v; along(std::max(0.0, t0), P.front().b, [v](double) { return v; }, Pt()); }
  for (size_t i = 0; i < P.size(); ++i) {
    const Pt& a = P[i];
    if (i + 1 < P.size() && P[i + 1].b - a.b > 1e-3 && !flat(a.b, P[i + 1].b)) {
      const Pt z = P[i + 1];
      along(a.b, z.b, [a, z](double b) { return a.v + (z.v - a.v) * segF((b - a.b) / (z.b - a.b), a); }, a);
      continue;
    }
    Pt q = a;
    q.v = trimmed(q.v, t.at(q.b), db);
    out.push_back(q);
  }
  if (t1 > P.back().b + 1e-6) {
    const double v = P.back().v;
    out.pop_back();
    along(P.back().b, t1, [v](double) { return v; }, P.back());
    Pt q;
    q.b = t1;
    q.v = trimmed(v, t.at(t1), db);
    out.push_back(q);
  }
  return out;
}

std::vector<Pt> trimLift(const std::vector<Pt>& line, const AutoTrim& t, bool db) {
  std::vector<Pt> r = line;
  for (Pt& p : r) p.v = trimmed(p.v, -t.at(p.b), db);
  return r;
}

bool sameLine(const std::vector<Pt>& a, const std::vector<Pt>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (std::fabs(a[i].b - b[i].b) > 1e-4 || std::fabs(a[i].v - b[i].v) > 1e-3 || std::fabs(a[i].c - b[i].c) > 1e-3 || a[i].s != b[i].s) return false;
  return true;
}

// the trim line's dots are kept as places 0..1 (0.5 = nothing), like every other line of the song
Value trimValue(const AutoTrim& t, bool db) {
  const double most = db ? 48 : 1;
  std::vector<Pt> d = t.dots;
  for (Pt& p : d) p.v = 0.5 + p.v / (4 * most);
  Value o = fm::objWith(fm::emptyObj(), fm::key("l"), Value::num(std::round(t.level * 1e4) / 1e4));
  if (!d.empty()) {
    std::vector<Value> q;
    for (const Pt& p : d) q.push_back(fm::objWith(fm::objWith(fm::emptyObj(), fm::key("b"), Value::num(std::round(p.b * 1e6) / 1e6)), fm::key("v"), Value::num(std::round(p.v * 1e7) / 1e7)));
    o = fm::objWith(o, fm::key("d"), fm::makeArr(std::move(q)));
  }
  return fm::objWith(o, fm::key("o"), pointsValue(t.base));
}
AutoTrim readTrim(const Value& v, bool db) {
  AutoTrim t;
  const double most = db ? 48 : 1;
  if (!v.isObj()) return t;
  if (v.get("l").isNum()) t.level = std::clamp(v.get("l").num(), -most, most);
  t.dots = pointsOf(v.get("d"));
  for (Pt& p : t.dots) { p.v = std::clamp((p.v - 0.5) * 4 * most, -2 * most, 2 * most); p.raw = Value(); }
  t.base = pointsOf(v.get("o"));
  return t;
}

// ---------------------------------------------------------------------------------------------------- in the song

AutoTrim Song::trimOf(const std::string& pid) const {
  const bool db = trimInDb(pid);
  AutoTrim t;
  const auto it = pauto.find(pid);
  if (it == pauto.end() || it->second.empty()) return t;
  t = readTrim(value().get("pautoT").get(pid.c_str()), db);
  if (t.none()) t.base = it->second;
  else if (t.base.empty() || !sameLine(trimBake(t.base, t, db), it->second)) t.base = trimLift(it->second, t, db);  // edited since
  return t;
}

bool Song::setTrim(int track, const std::string& pid, const AutoTrim& t, const char* label) {
  const auto it = pauto.find(pid);
  if (track < 0 || track >= (int)tracks.size() || t.base.empty()) return false;
  (void)it;
  const bool db = trimInDb(pid);
  fm::Tx x = tx(label, false);
  const Value PA = x.root().get("pauto").isObj() ? x.root().get("pauto") : fm::emptyObj();
  x.set({fm::Seg::key(fm::key("pauto"))}, fm::objWith(PA, fm::key(pid), pointsValue(trimBake(t.base, t, db))));
  const Value PT = x.root().get("pautoT").isObj() ? x.root().get("pautoT") : fm::emptyObj();
  if (!t.none()) x.set({fm::Seg::key(fm::key("pautoT"))}, fm::objWith(PT, fm::key(pid), trimValue(t, db)));
  else if (PT.find(pid)) x.set({fm::Seg::key(fm::key("pautoT"))}, fm::objWithout(PT, fm::key(pid)));
  return done(x, false);
}

bool Song::keepTrim(const std::string& pid) {  // the line stays as it is heard, the trim is back at 0
  const Value PT = value().get("pautoT");
  if (!PT.isObj() || !PT.find(pid)) return false;
  fm::Tx x = tx("Keep the trim", false);
  x.set({fm::Seg::key(fm::key("pautoT"))}, fm::objWithout(PT, fm::key(pid)));
  return done(x, false);
}

}  // namespace fn::song
