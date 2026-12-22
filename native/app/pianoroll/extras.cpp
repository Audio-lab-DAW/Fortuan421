// Fortuan Native (task NUI stage 10b): step clips, grooves, follow tracks, takes (see extras.h).
#include "pianoroll/extras.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace fn::pr {
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
double r6(double d) { return std::round(d * 1e6) / 1e6; }
}  // namespace

// ---------------------------------------------------------------- step clips
void Steps::set(int r, int i, const Step* s) {
  fit();
  if (r < 0 || r >= (int)on.size() || i < 0 || i >= n) return;
  if (!s) { on[r][i] = 0; return; }
  if (on[r][i]) cells[on[r][i] - 1] = *s;
  else { cells.push_back(*s); on[r][i] = (int)cells.size(); }
}

void Steps::fit() {
  on.resize(rows.size());
  for (auto& a : on) {
    const size_t old = a.size();
    a.resize(n, 0);
    if (old) for (size_t i = old; i < (size_t)n; ++i) a[i] = a[i % old];
  }
}

Steps newSteps(bool drums, int root, unsigned mask) {
  Steps s;
  s.mode = drums ? "drums" : "key";
  s.gate = drums ? 0.5 : 0.85;
  if (drums) {
    for (int i = 15; i >= 0; --i) s.rows.push_back({36 + i, noteName(36 + i)});
  } else {
    std::vector<int> deg;
    if (!mask) mask = 0x5AD;  // natural minor when no key is chosen (the page's default)
    for (int k = 0; k < 12; ++k) if (mask & (1u << k)) deg.push_back(k);
    const int L = (int)deg.size();
    for (int i = 7; i >= 0; --i) {
      int p = 12 * (s.oct + 2) + root + deg[i % L] + 12 * (i / L);
      s.rows.push_back({p, noteName(p) + (i % L == 0 ? " (root)" : "")});
    }
  }
  s.fit();
  return s;
}

Steps stepsFrom(const Value& v) {
  Steps s;
  if (!v.isObj()) return s;
  s.n = std::clamp((int)num(v.get("n"), 16), 1, 64);
  s.res = std::max(1 / 64.0, num(v.get("res"), 0.25));
  if (v.get("mode").isStr()) s.mode = std::string(v.get("mode").str());
  s.oct = (int)num(v.get("oct"), 3);
  s.gate = num(v.get("gate"), 0.85);
  Value R = v.get("rows");
  for (size_t i = 0; i < R.size(); ++i) s.rows.push_back({(int)num(R.at(i).get("p"), 60), std::string(R.at(i).get("nm").str())});
  s.fit();
  Value G = v.get("g");
  for (size_t r = 0; r < G.size() && r < s.rows.size(); ++r)
    for (size_t i = 0; i < G.at(r).size() && i < (size_t)s.n; ++i) {
      Value q = G.at(r).at(i);
      if (!q.isObj()) continue;
      Step st;
      st.lv = num(q.get("lv"), 0.75);
      st.ac = num(q.get("ac")) != 0 || q.get("ac").boolean();
      st.sl = num(q.get("sl")) != 0 || q.get("sl").boolean();
      st.ch = num(q.get("ch"), 1);
      st.rt = std::clamp((int)num(q.get("rt"), 1), 1, 4);
      s.set((int)r, (int)i, &st);
    }
  return s;
}

Value stepsValue(const Steps& in) {
  Steps s = in;
  s.fit();
  std::vector<Value> rows, g;
  for (const auto& r : s.rows) rows.push_back(with(with(fm::emptyObj(), "p", N(r.p)), "nm", Value::str(r.nm)));
  for (size_t r = 0; r < s.rows.size(); ++r) {
    std::vector<Value> a;
    for (int i = 0; i < s.n; ++i) {
      const Step* q = s.at((int)r, i);
      if (!q) { a.push_back(Value()); continue; }
      Value o = with(fm::emptyObj(), "lv", N(r6(q->lv)));
      if (q->ac) o = with(o, "ac", N(1));
      if (q->sl) o = with(o, "sl", N(1));
      if (q->ch < 1) o = with(o, "ch", N(r6(q->ch)));
      if (q->rt > 1) o = with(o, "rt", N(q->rt));
      a.push_back(o);
    }
    g.push_back(fm::makeArr(std::move(a)));
  }
  Value v = fm::emptyObj();
  v = with(v, "v", N(1));
  v = with(v, "n", N(s.n));
  v = with(v, "res", N(s.res));
  v = with(v, "mode", Value::str(s.mode));
  v = with(v, "oct", N(s.oct));
  v = with(v, "gate", N(s.gate));
  v = with(v, "rows", fm::makeArr(std::move(rows)));
  v = with(v, "g", fm::makeArr(std::move(g)));
  return v;
}

std::vector<Note> stepsNotes(const Steps& in, double cover) {
  Steps s = in;
  s.fit();
  std::vector<Note> out;
  const double d = s.res, P = s.n * d;
  const int reps = std::max(1, (int)std::ceil(cover / P - 1e-9));
  int gi = 0;
  for (int k0 = 0; k0 < reps; ++k0)
    for (size_t r = 0; r < s.rows.size(); ++r)
      for (int i = 0; i < s.n; ++i) {
        const Step* q = s.at((int)r, i);
        if (!q) continue;
        const double s0 = k0 * P + i * d;
        const int rt = std::clamp(q->rt, 1, 4);
        const double v = q->ac ? std::min(1.0, q->lv * 1.2 + 0.1) : q->lv;
        ++gi;
        for (int k = 0; k < rt; ++k) {
          Note n;
          n.p = s.rows[r].p;
          n.s = r6(s0 + k * d / rt);
          n.l = r6(rt > 1 ? d / rt * 0.8 : q->sl ? d * 1.05 : d * s.gate);
          n.v = std::clamp(v, 0.05, 1.0);
          Value raw = fm::emptyObj();
          if (q->ac) raw = with(raw, "ac", N(1));
          if (q->sl && k == rt - 1) raw = with(raw, "sl", N(1));
          if (q->ch < 1) { raw = with(raw, "ch", N(q->ch)); raw = with(raw, "cg", N(gi)); }
          n.raw = raw;
          out.push_back(n);
        }
      }
  std::stable_sort(out.begin(), out.end(), [](const Note& a, const Note& b) { return a.s < b.s || (a.s == b.s && a.p < b.p); });
  return out;
}

Steps stepsFromNotes(const std::vector<Note>& ns, int n, double res) {
  Steps s;
  s.n = n;
  s.res = res;
  s.mode = "key";
  std::vector<int> ps;
  for (const auto& x : ns) if (x.s < n * res - 1e-9 && std::find(ps.begin(), ps.end(), x.p) == ps.end()) ps.push_back(x.p);
  std::sort(ps.rbegin(), ps.rend());
  for (int p : ps) s.rows.push_back({p, noteName(p)});
  s.fit();
  for (const auto& x : ns) {
    if (x.s >= n * res - 1e-9) continue;
    int r = (int)(std::find(ps.begin(), ps.end(), x.p) - ps.begin());
    int i = std::clamp((int)std::round(x.s / res), 0, n - 1);
    Step st;
    st.lv = x.v;
    st.sl = x.l > res * 1.01;
    s.set(r, i, &st);
  }
  return s;
}

// ---------------------------------------------------------------- grooves
const std::vector<Groove>& grooves() {
  static const std::vector<Groove> G = [] {
    std::vector<Groove> g;
    auto make = [&](const char* nm, const char* kind, auto tf, auto vf) {
      Groove x{nm, kind, {}, {}};
      for (int i = 0; i < 16; ++i) { x.t[i] = tf(i); x.v[i] = vf(i); }
      g.push_back(x);
    };
    auto one = [](int) { return 1.0; };
    auto zero = [](int) { return 0.0; };
    auto sw8 = [](double p) { return [p](int i) { return i % 4 == 2 ? (p - 50) / 100 * 4 : 0.0; }; };
    auto sw16 = [](double p) { return [p](int i) { return i % 2 ? (p - 50) / 100 * 2 : 0.0; }; };
    auto v16 = [](int i) { return i % 2 ? 0.88 : 1.0; };
    auto gz = [](std::vector<double> a) { return [a](int i) { return a[i % a.size()]; }; };
    make("Straight", "Reference", zero, one);
    make("Swing 8 · 58%", "Swing", sw8(58), one);
    make("Swing 8 · 66%", "Swing", sw8(66), one);
    make("Triplet shuffle", "Swing", sw8(66.7), one);
    make("MPC 16 · 54%", "MPC", sw16(54), v16);
    make("MPC 16 · 58%", "MPC", sw16(58), v16);
    make("MPC 16 · 62%", "MPC", sw16(62), v16);
    make("Laid back snare", "Feel", gz({0, 0, 0, 0, .12, 0, 0, 0}), gz({1, .8, .9, .8, 1, .8, .9, .8}));
    make("Pushed hats", "Feel", [](int i) { return i % 2 ? -.1 : 0.0; }, [](int i) { return i % 2 ? .75 : 1.0; });
    make("House offbeat", "Accent", zero, gz({.7, .55, 1, .55}));
    make("Psy rolling bass", "Accent", zero, gz({.35, 1, .85, .95}));
    make("Dembow", "Accent", zero, gz({1, .6, .6, .9, .6, .6, 1, .6, 1, .6, .6, .9, .6, .6, 1, .6}));
    return g;
  }();
  return G;
}

double grooveTarget(const Groove& g, double x, double base) {
  const double ab = base + x;
  const long st = std::lround(ab / 0.25);
  const int i = (int)(((st % 16) + 16) % 16);
  return st * 0.25 + g.t[i] * 0.25 - base;
}

double hitTarget(const std::vector<double>& H, double x, double step, double sw) {
  auto grid = [&](double v) {
    if (sw == 50) return std::round(v / step) * step;
    const double pair = step * 2, k = std::floor(v / pair), a = k * pair, b = a + pair * sw / 100, c = a + pair;
    double best = a;
    for (double q : {b, c}) if (std::fabs(q - v) < std::fabs(best - v)) best = q;
    return best;
  };
  if (H.empty()) return grid(x);
  auto it = std::lower_bound(H.begin(), H.end(), x);
  double h = it == H.end() ? H.back() : *it;
  if (it != H.begin() && std::fabs(*(it - 1) - x) < std::fabs(h - x)) h = *(it - 1);
  return std::fabs(h - x) <= step / 2 ? h : grid(x);
}

// ---------------------------------------------------------------- follow tracks
Follow followFrom(const Value& v) {
  Follow f;
  if (!v.isObj()) return f;
  if (v.get("m").isStr()) f.m = std::string(v.get("m").str());
  f.o = (int)num(v.get("o"), 3);
  f.r = num(v.get("r"), 0);
  if (v.get("cid").isStr()) f.cid = std::string(v.get("cid").str());
  f.p = v.get("p").boolean() || num(v.get("p")) != 0;
  return f;
}

Value followValue(const Follow& f) {
  Value v = fm::emptyObj();
  v = with(v, "m", Value::str(f.m));
  v = with(v, "o", N(f.o));
  v = with(v, "r", N(f.r));
  if (!f.cid.empty()) v = with(v, "cid", Value::str(f.cid));
  if (f.p) v = with(v, "p", Value::boolean(true));
  return v;
}

std::vector<Note> followNotes(const std::vector<LaneChord>& lane, const Follow& f, double from) {
  std::vector<Note> out;
  const int low = 12 * (f.o + 2);  // octave 3 = middle C (60)
  for (const auto& k : lane) {
    const double b = k.b - from;
    if (b + k.l <= 0) continue;
    auto add = [&](int p, double s, double l, double v) {
      if (s < 0 || l <= 0) return;
      Note n; n.p = std::clamp(p, 0, 127); n.s = r6(s); n.l = r6(l); n.v = v;
      out.push_back(n);
    };
    std::vector<int> tones = chordPitches(k.r, k.q, low);
    if (f.m == "bass") {
      const int root = low - 24 + ((k.r - (low % 12)) + 12) % 12;
      const double step = f.r > 0 ? f.r : k.l;
      for (double t = 0; t < k.l - 1e-9; t += step) add(root, b + t, std::min(step, k.l - t) * (f.r > 0 ? 0.9 : 1), t == 0 ? 0.85 : 0.75);
    } else if (f.m == "arp") {
      const double step = f.r > 0 ? f.r : 0.5;
      int i = 0;
      for (double t = 0; t < k.l - 1e-9; t += step, ++i) add(tones[i % tones.size()] + 12 * (int)((i / tones.size()) % 2), b + t, step * 0.9, i % 2 ? 0.7 : 0.8);
    } else {  // chords
      const double step = f.r > 0 ? f.r : k.l;
      for (double t = 0; t < k.l - 1e-9; t += step)
        for (int p : tones) add(p, b + t, std::min(step, k.l - t) * (f.r > 0 ? 0.9 : 0.98), 0.72);
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const Note& a, const Note& b) { return a.s < b.s || (a.s == b.s && a.p < b.p); });
  return out;
}

std::string notesHash(const std::vector<Note>& ns) {
  unsigned h = 0;
  char b[96];
  for (const auto& n : ns) {
    std::snprintf(b, sizeof b, "%d,%.4f,%.4f,%.3f", n.p, n.s, n.l, n.v);
    for (const char* c = b; *c; ++c) h = h * 31 + (unsigned char)*c;
  }
  return std::to_string(h) + ":" + std::to_string(ns.size());
}

// ---------------------------------------------------------------- takes
Takes takesFrom(const Value& v) {
  Takes t;
  if (!v.isObj()) return t;
  t.id = std::string(v.get("id").str());
  t.name = std::string(v.get("name").str());
  t.a = num(v.get("a"));
  t.L = num(v.get("L"), 4);
  const Value P = v.get("P"), C = v.get("comp"), buf = v.get("buf");
  const double o = num(v.get("o")), dur = num(v.get("dur"));
  for (size_t i = 0; i < P.size(); ++i) {
    const Value q = P.at(i), cl = q.get("cl"), n = q.get("n");
    TakePass p;
    p.k = (int)num(q.get("k"));
    p.x0 = num(q.get("x0"));
    p.x1 = num(q.get("x1"));
    if (cl.isArr()) {
      for (size_t j = 0; j < cl.size(); ++j) p.cl.push_back(cl.at(j));
    } else {  // the page's loop takes: a part of one buffer, or notes from the loop's start
      Value c = with(with(fm::emptyObj(), "start", N(p.x0)), "len", N(p.x1 - p.x0));
      if (n.isArr()) {
        c = with(with(c, "off", N(p.x0)), "notes", n);
        if (q.get("cc").isObj()) c = with(c, "cc", q.get("cc"));
      } else {
        c = with(with(with(c, "off", N(r6(o + (p.k - 1) * t.L + p.x0))), "buf", buf), "dur", N(dur));
      }
      p.cl.push_back(c);
    }
    t.P.push_back(std::move(p));
  }
  for (size_t i = 0; i < C.size(); ++i) t.comp.push_back({num(C.at(i).get("x0")), num(C.at(i).get("x1")), (int)num(C.at(i).get("k"))});
  return t;
}

Value takesValue(const Takes& t) {
  std::vector<Value> P, C;
  for (const auto& p : t.P)
    P.push_back(with(with(with(with(fm::emptyObj(), "k", N(p.k)), "x0", N(r6(p.x0))), "x1", N(r6(p.x1))), "cl", fm::makeArr(std::vector<Value>(p.cl))));
  for (const auto& s : t.comp) C.push_back(with(with(with(fm::emptyObj(), "x0", N(r6(s.x0))), "x1", N(r6(s.x1))), "k", N(s.k)));
  Value v = fm::emptyObj();
  v = with(v, "id", Value::str(t.id));
  v = with(v, "ftB", N(1));
  v = with(v, "a", N(t.a));
  v = with(v, "L", N(t.L));
  v = with(v, "name", Value::str(t.name));
  v = with(v, "P", fm::makeArr(std::move(P)));
  v = with(v, "comp", fm::makeArr(std::move(C)));
  return v;
}

std::vector<TakePass> loopPasses(double tot, double L, double o) {
  std::vector<TakePass> P;
  if (!(L > 0)) return P;
  const double mn = std::min(1.0, L * 0.25);
  for (int k = 0; k < 4096; ++k) {
    const double s = o + (k - 1) * L;
    if (s >= tot - 1e-9) break;
    const double x0 = std::max(0.0, -s), x1 = std::min(L, tot - s);
    if (x1 - x0 >= mn) P.push_back({k, x0, x1, {}});
  }
  return P;
}

bool takesUse(Takes& T, int k, double x0, double x1) {
  const TakePass* ln = nullptr;
  for (const auto& p : T.P) if (p.k == k) ln = &p;
  if (!ln) return false;
  x0 = std::max(x0, ln->x0);
  x1 = std::min(x1, ln->x1);
  if (x1 - x0 < 1 / 64.0) return false;
  std::vector<TakeSeg> out;
  for (const auto& s : T.comp) {
    if (s.x1 <= x0 || s.x0 >= x1) { out.push_back(s); continue; }
    if (s.x0 < x0) out.push_back({s.x0, x0, s.k});
    if (s.x1 > x1) out.push_back({x1, s.x1, s.k});
  }
  out.push_back({x0, x1, k});
  std::sort(out.begin(), out.end(), [](const TakeSeg& a, const TakeSeg& b) { return a.x0 < b.x0; });
  std::vector<TakeSeg> m;
  for (const auto& s : out) {
    if (!m.empty() && m.back().k == s.k && std::fabs(m.back().x1 - s.x0) < 1e-9) m.back().x1 = s.x1;
    else m.push_back(s);
  }
  m.erase(std::remove_if(m.begin(), m.end(), [](const TakeSeg& s) { return s.x1 - s.x0 <= 1e-9; }), m.end());
  T.comp = m;
  return true;
}

}  // namespace fn::pr
