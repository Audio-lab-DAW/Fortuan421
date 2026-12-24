// Fortuan Native (task NUI stage 10): note operations (see note_ops.h).
#include "pianoroll/note_ops.h"
#include "pianoroll/extras.h"
#include "pianoroll/feel.h"

#include <algorithm>
#include <set>
#include <cmath>
#include <functional>
#include <map>
#include <numeric>
#include <random>

namespace fn::pr {

void eachPart(std::vector<Note>& ns, std::vector<char>& sel, const std::function<void(std::vector<Note>&, std::vector<char>&)>& f) {
  sel.resize(ns.size(), 0);
  std::vector<int> parts;
  for (const Note& n : ns) if (std::find(parts.begin(), parts.end(), n.part) == parts.end()) parts.push_back(n.part);
  if (parts.size() < 2) { f(ns, sel); return; }
  const bool some = std::find(sel.begin(), sel.end(), 1) != sel.end();
  std::vector<Note> all = ns;
  std::vector<char> on = sel;
  bool sized = true;  // every clip kept its number of notes: they stay in their places
  std::vector<std::pair<std::vector<Note>, std::vector<char>>> out;
  for (int p : parts) {
    std::vector<Note> n;
    std::vector<char> s;
    for (size_t i = 0; i < all.size(); ++i) if (all[i].part == p) { n.push_back(all[i]); s.push_back(on[i]); }
    const size_t was = n.size();
    if (!some || std::find(s.begin(), s.end(), 1) != s.end()) f(n, s);
    s.resize(n.size(), 0);
    for (Note& x : n) x.part = p;
    sized &= n.size() == was;
    out.push_back({std::move(n), std::move(s)});
  }
  if (sized) {
    std::vector<size_t> at(parts.size(), 0);
    for (size_t i = 0; i < all.size(); ++i) {
      const size_t k = (size_t)(std::find(parts.begin(), parts.end(), all[i].part) - parts.begin());
      ns[i] = out[k].first[at[k]];
      sel[i] = out[k].second[at[k]++];
    }
    return;
  }
  ns.clear();
  sel.clear();
  for (auto& [n, s] : out) {
    ns.insert(ns.end(), n.begin(), n.end());
    sel.insert(sel.end(), s.begin(), s.end());
  }
}

namespace {
std::vector<int> pick(const std::vector<Note>& ns, const std::vector<int>& which) {
  if (!which.empty()) return which;
  std::vector<int> a(ns.size());
  std::iota(a.begin(), a.end(), 0);
  return a;
}
double modFactor(char m) { return m == 't' ? 2.0 / 3 : m == 'd' ? 1.5 : m == '5' ? 4.0 / 5 : m == '7' ? 4.0 / 7 : 1; }
// the grid point nearest b, with swing (every second step later)
double nearest(double b, double step, int sw) {
  double sh = (sw - 50) / 50.0 * step;  // 75 % = half a step late
  double k = std::floor(b / (2 * step));
  double base = k * 2 * step, best = base, bd = 1e9;
  for (double c : {base, base + step + sh, base + 2 * step, base - step + sh}) {
    double d = std::fabs(c - b);
    if (d < bd) { bd = d; best = c; }
  }
  return best;
}
// Auto: each beat (two steps when the grid is wider) takes the grid its notes lie closer to, straight or triplet
struct AutoGrid {
  double step = 0.25, span = 1;
  int sw = 50;
  std::set<long> tri;
  AutoGrid(const std::vector<Note>& ns, const std::vector<int>& ix, double st, int swing) : step(st), span(std::max(1.0, st * 2)), sw(swing) {
    std::map<long, std::pair<double, double>> err;
    for (int i : ix) {
      const double s = ns[i].s;
      const long k = (long)std::floor(s / span + 1e-9);
      auto& e = err[k];
      const double x = s - k * span;
      e.first += std::fabs(nearest(x, step, sw) - x);
      e.second += std::fabs(nearest(x, step * 2 / 3, 50) - x);
    }
    for (auto& [k, e] : err) if (e.second < e.first - 1e-6) tri.insert(k);
  }
  double to(double x) const {
    const long k = (long)std::floor(x / span + 1e-9);
    const bool t = tri.count(k) > 0;
    return k * span + nearest(x - k * span, t ? step * 2 / 3 : step, t ? 50 : sw);
  }
};
}  // namespace

double gridStep(const QOpts& o, double snapStep) {
  if (o.g <= 0) return std::max(1 / 64.0, snapStep);
  return 4.0 / o.g * modFactor(o.mod);
}

std::string gridName(const QOpts& o, double snapStep) {
  if (o.g <= 0) {
    int d = (int)std::lround(4 / std::max(1 / 64.0, snapStep));
    return "1/" + std::to_string(d);
  }
  std::string s = "1/" + std::to_string(o.g);
  return s + (o.mod == 't' ? "T" : o.mod == 'd' ? "." : o.mod == '5' ? " Q" : o.mod == '7' ? " S" : o.mod == 'a' ? " auto" : "");
}

int nearestGrid(double snapStep) {
  int best = 16;
  for (int g : {4, 8, 16, 32, 64}) if (std::fabs(std::log(4.0 / g / snapStep)) < std::fabs(std::log(4.0 / best / snapStep))) best = g;
  return best;
}

std::vector<Note> quantize(const std::vector<Note>& in, const std::vector<int>& which, const QOpts& o, double snapStep, int* strums) {
  std::vector<Note> ns = in;
  std::vector<int> ix = pick(ns, which);
  if (strums) *strums = 0;
  if (ix.empty()) return ns;
  const double step = gridStep(o, snapStep);
  const bool au = o.mod == 'a' && o.g > 0;
  const AutoGrid ag(ns, au ? ix : std::vector<int>(), step, o.sw);
  auto gridAt = [&](double x) { return au ? ag.to(x) : nearest(x, step, o.sw); };
  const double ms = o.bpm / 60000;
  // strums: notes starting within a 1/32 of each other (and of the first) move as one, by the first note's move
  std::vector<int> byT = ix;
  std::sort(byT.begin(), byT.end(), [&](int a, int b) { return ns[a].s < ns[b].s; });
  std::vector<std::vector<int>> groups;
  const double win = std::min(step * 0.45, 0.125);
  for (int i : byT) {
    if (o.ch && o.st && !groups.empty() && ns[i].s - ns[groups.back()[0]].s < win) groups.back().push_back(i);
    else groups.push_back({i});
  }
  if (strums) for (auto& g : groups) if (g.size() > 1) {
    double lo = 1e9, hi = -1e9;
    for (int i : g) { lo = std::min(lo, ns[i].s); hi = std::max(hi, ns[i].s); }
    if (hi - lo > 1e-6) ++*strums;
  }
  // keep feel: the average early/late of the group starts
  double avg = 0;
  for (auto& g : groups) avg += ns[g[0]].s - gridAt(ns[g[0]].s);
  avg /= groups.size();
  const double keep = avg * o.kf / 100.0;
  auto strength = [&](double target) {
    double s = o.str / 100.0;
    if (o.ob > 0) {  // off the beat: looser
      double fr = target - std::floor(target + 1e-9);
      if (fr > 1e-6 && fr < 1 - 1e-6) s *= 1 - o.ob / 100.0;
    }
    return s;
  };
  auto skip = [&](double d) { return o.rg > 0 && std::fabs(d) < o.rg / 100.0 * step / 2; };
  auto target = [&](double x) {
    if (o.src == 1 && o.gv >= 0 && o.gv < (int)grooves().size()) return grooveTarget(grooves()[o.gv], x, o.base);
    if (o.src == 2) return hitTarget(o.hits, x, step, o.sw);
    return gridAt(x);
  };
  SeedRng R("q" + std::to_string(o.seed));
  for (auto& g : groups) {
    const int a = g[0];
    double s0 = ns[a].s;
    double ds = 0;
    if (o.st) {
      double tgt = target(s0) + keep;
      const double rnd = (R() * 2 - 1) * o.hum * ms;  // drawn for every note, so one that stays does not change the others
      if (!skip(s0 - tgt)) ds = (tgt + o.push * ms + rnd - s0) * strength(tgt);
    }
    for (int i : g) {
      Note& n = ns[i];
      double os = n.s, ol = n.l;
      n.s = std::max(0.0, n.s + ds);
      double e = os + ol;  // the end stays where it was unless ends or lengths are on
      if (o.en) {
        double te = nearest(e, step, 50);
        if (!skip(e - te)) e += (te - e) * strength(te);
      }
      n.l = o.st && !o.en ? ol : std::max(1 / 64.0, e - n.s);
      if (o.ln) n.l = std::max(step, std::round(n.l / step) * step);
      n.qo += os - n.s;
      n.ql += ol - n.l;
    }
  }
  return ns;
}

std::vector<double> gridPoints(const std::vector<Note>& ns, const std::vector<int>& which, const QOpts& o, double snapStep, double from, double to) {
  std::vector<double> r;
  const double step = gridStep(o, snapStep);
  if (o.src == 1 && o.gv >= 0 && o.gv < (int)grooves().size()) {
    for (double k = std::floor((o.base + from) / 0.25) - 1; k * 0.25 - o.base <= to + 0.25; ++k) r.push_back(grooveTarget(grooves()[o.gv], k * 0.25 - o.base, o.base));
  } else if (o.src == 2 && !o.hits.empty()) {
    for (double h : o.hits) r.push_back(h);
  } else if (o.mod == 'a' && o.g > 0) {
    const AutoGrid ag(ns, pick(ns, which), step, o.sw);
    for (long k = (long)std::floor(from / ag.span) - 1; k * ag.span <= to; ++k) {
      const bool t = ag.tri.count(k) > 0;
      const double st = t ? step * 2 / 3 : step;
      const int n = (int)std::lround(ag.span / st);
      for (int i = 0; i < n; ++i) r.push_back(k * ag.span + i * st + (i % 2 && !t ? (o.sw - 50) / 50.0 * st : 0));
    }
  } else {
    for (double k = std::floor(from / step) - 1; k * step <= to + step; ++k)
      r.push_back(k * step + (std::fmod(std::fabs(k), 2) == 1 ? (o.sw - 50) / 50.0 * step : 0));
  }
  r.erase(std::remove_if(r.begin(), r.end(), [&](double x) { return x < from - 1e-6 || x > to + 1e-6; }), r.end());
  return r;
}

std::vector<Note> quantizePanel(const std::vector<Note>& base, std::vector<char>& sel, const QOpts& o0, const QLen& l, bool timing, double snapStep, int* strums) {
  std::vector<Note> ns = base;
  sel.resize(ns.size(), 0);
  const bool all = std::find(sel.begin(), sel.end(), 1) == sel.end();
  const double step = gridStep(o0, snapStep), ms = o0.bpm / 60000;
  auto chosen = [&] {
    std::vector<int> ix;
    for (int i = 0; i < (int)ns.size(); ++i) if (all || sel[i]) ix.push_back(i);
    return ix;
  };
  if (ns.empty()) return ns;
  if (l.glue) noteFx(ns, sel, Fx::Glue, step);
  std::vector<int> ix = chosen();
  if (timing) {
    for (int i : ix) { ns[i].s = std::max(0.0, ns[i].s + ns[i].qo); ns[i].qo = 0; }
    QOpts o = o0;
    o.st = true;
    o.en = o.ln = false;
    ns = quantize(ns, ix, o, snapStep, strums);
  }
  std::vector<double> l0(ns.size());
  for (size_t i = 0; i < ns.size(); ++i) l0[i] = ns[i].l;
  if (l.mode != QLen::Keep) {
    std::vector<double> starts;
    for (int i : ix) starts.push_back(ns[i].s);
    std::sort(starts.begin(), starts.end());
    QOpts grid = o0;
    grid.src = 0;
    const AutoGrid ag(ns, grid.mod == 'a' && grid.g > 0 ? ix : std::vector<int>(), step, grid.sw);
    for (int i : ix) {
      Note& n = ns[i];
      double t = n.l;
      if (l.mode == QLen::Ends) {
        const double e = n.s + n.l;
        double te = grid.mod == 'a' && grid.g > 0 ? ag.to(e) : nearest(e, step, grid.sw);
        t = te > n.s + step * 0.25 ? te - n.s : step;
      } else if (l.mode == QLen::Steps) t = std::max(step, std::round(n.l / step) * step);
      else if (l.mode == QLen::One) t = step;
      else if (l.mode == QLen::Legato) {  // up to the next start; notes of one strum or chord (30 ms) count as one start
        auto it = std::upper_bound(starts.begin(), starts.end(), n.s + 30 * ms);
        if (it != starts.end()) t = *it - n.s - l.gap * ms;
      }
      n.l = std::max(1 / 64.0, n.l + (t - n.l) * l.pull / 100.0);
    }
  }
  if (l.scale != 100) for (int i : ix) ns[i].l = std::max(1 / 64.0, ns[i].l * l.scale / 100.0);
  if (l.trim) {
    std::vector<int> by = ix;
    std::sort(by.begin(), by.end(), [&](int a, int b) { return ns[a].p != ns[b].p ? ns[a].p < ns[b].p : ns[a].s < ns[b].s; });
    for (size_t k = 0; k + 1 < by.size(); ++k) {
      Note &a = ns[by[k]], &b = ns[by[k + 1]];
      if (a.p == b.p && b.s > a.s + 1e-6 && a.s + a.l > b.s) a.l = std::max(1 / 64.0, b.s - a.s);
    }
  }
  for (int i : ix) ns[i].ql += l0[i] - ns[i].l;
  if (l.accents && o0.src == 1 && o0.gv >= 0 && o0.gv < (int)grooves().size()) {
    const Groove& g = grooves()[o0.gv];
    for (int i : ix) {
      const long st = std::lround((o0.base + ns[i].s) / 0.25);
      ns[i].v = std::clamp(ns[i].v * (1 + (g.v[(st % 16 + 16) % 16] - 1) * l.accents / 100.0), 0.05, 1.0);
    }
  }
  if (l.loud) {
    SeedRng R("l" + std::to_string(o0.seed));
    for (int i : ix) ns[i].v = std::clamp(ns[i].v * (1 + (R() * 2 - 1) * l.loud / 100.0), 0.05, 1.0);
  }
  if (l.chop) {
    noteFx(ns, sel, Fx::Chop, step);
    if (all) std::fill(sel.begin(), sel.end(), 0);
  }
  return ns;
}

std::vector<Note> played(const std::vector<Note>& in, const std::vector<int>& which) {
  std::vector<Note> ns = in;
  for (int i : pick(ns, which)) {
    Note& n = ns[i];
    n.s = std::max(0.0, n.s + n.qo);
    n.l = std::max(1 / 64.0, n.l + n.ql);
    n.qo = n.ql = 0;
  }
  return ns;
}

QStat quantizeStat(const std::vector<Note>& ns, const std::vector<int>& which, const QOpts& o, double snapStep, double bpm) {
  QStat st;
  std::vector<int> ix = pick(ns, which);
  if (ix.empty()) return st;
  double step = gridStep(o, snapStep), ms = 60000.0 / std::max(1.0, bpm), sum = 0, sq = 0;
  std::vector<double> D;
  for (int i : ix) {
    double d = ns[i].s - nearest(ns[i].s, step, o.sw);
    D.push_back(d);
    sum += d;
    if (std::fabs(d) > 1e-4) { st.off++; st.furthestMs = std::max(st.furthestMs, std::fabs(d) * ms); }
    if (ns[i].qo != 0 || ns[i].ql != 0) st.remembered++;
  }
  double a = sum / D.size();
  for (double d : D) sq += (d - a) * (d - a);
  st.avgMs = a * ms;
  st.scatterMs = std::sqrt(sq / D.size()) * ms;
  return st;
}

void velocity(std::vector<Note>& ns, const std::vector<int>& which, Vel how, double value) {
  std::vector<int> ix = pick(ns, which);
  if (ix.empty()) return;
  std::vector<int> byT = ix;
  std::sort(byT.begin(), byT.end(), [&](int a, int b) { return ns[a].s < ns[b].s || (ns[a].s == ns[b].s && ns[a].p < ns[b].p); });
  double avg = 0;
  for (int i : ix) avg += ns[i].v;
  avg /= ix.size();
  std::mt19937 rng(ix.size() * 7919u + (unsigned)(avg * 1000));
  std::uniform_real_distribution<double> U(-0.12, 0.12);
  const int N = (int)byT.size();
  for (int k = 0; k < N; ++k) {
    Note& n = ns[byT[k]];
    double f = N > 1 ? k / double(N - 1) : 1;
    switch (how) {
      case Vel::Louder: n.v *= 1.12; break;
      case Vel::Softer: n.v /= 1.12; break;
      case Vel::Set: n.v = value; break;
      case Vel::Even: n.v = avg + (n.v - avg) * 0.5; break;
      case Vel::FadeIn: n.v = 0.3 + 0.7 * f; break;
      case Vel::FadeOut: n.v = 0.3 + 0.7 * (1 - f); break;
      case Vel::Random: n.v += U(rng); break;
    }
    n.v = std::clamp(n.v, 0.05, 1.0);
  }
}

void length(std::vector<Note>& ns, const std::vector<int>& which, Len how, double grid) {
  std::vector<int> ix = pick(ns, which);
  for (int i : ix) {
    Note& n = ns[i];
    if (how == Len::Grid) n.l = grid;
    else if (how == Len::Half) n.l = std::max(1 / 64.0, n.l / 2);
    else if (how == Len::Double) n.l *= 2;
  }
  if (how == Len::Legato) {  // each note reaches the next start (any pitch) of the chosen notes
    std::vector<int> byT = ix;
    std::sort(byT.begin(), byT.end(), [&](int a, int b) { return ns[a].s < ns[b].s; });
    for (size_t k = 0; k < byT.size(); ++k) {
      double next = -1;
      for (size_t j = k + 1; j < byT.size(); ++j) if (ns[byT[j]].s > ns[byT[k]].s + 1e-6) { next = ns[byT[j]].s; break; }
      if (next > 0) ns[byT[k]].l = next - ns[byT[k]].s;
    }
  }
}

void transpose(std::vector<Note>& ns, const std::vector<int>& which, int semis) {
  for (int i : pick(ns, which)) ns[i].p = std::clamp(ns[i].p + semis, 0, 127);
}

void nudge(std::vector<Note>& ns, const std::vector<int>& which, double d) {
  std::vector<int> ix = pick(ns, which);
  double lo = 1e9;
  for (int i : ix) lo = std::min(lo, ns[i].s);
  d = std::max(d, -lo);
  for (int i : ix) ns[i].s += d;
}

int slice(std::vector<Note>& ns, const std::vector<int>& which, double at) {
  int cut = 0;
  std::vector<Note> add;
  for (int i : pick(ns, which)) {
    Note& n = ns[i];
    if (at <= n.s + 1e-6 || at >= n.s + n.l - 1e-6) continue;
    Note b = n;
    b.l = n.s + n.l - at;
    b.s = at;
    b.qo = b.ql = 0;
    n.l = at - n.s;
    add.push_back(b);
    ++cut;
  }
  ns.insert(ns.end(), add.begin(), add.end());
  return cut;
}

void erase(std::vector<Note>& ns, std::vector<int> which) {
  std::sort(which.begin(), which.end(), std::greater<int>());
  which.erase(std::unique(which.begin(), which.end()), which.end());
  for (int i : which) if (i >= 0 && i < (int)ns.size()) ns.erase(ns.begin() + i);
}

int cutNotes(std::vector<Note>& ns, std::vector<char>& sel, const std::vector<Cut>& cuts, CutSel how) {
  if (cuts.empty()) return 0;
  sel.resize(ns.size(), 0);
  if (how != CutSel::Keep) std::fill(sel.begin(), sel.end(), 0);
  int n = 0;
  for (const Cut& k : cuts) {
    if (k.i < 0 || k.i >= (int)ns.size()) continue;
    const Note a = ns[k.i];
    if (k.at <= a.s + 1e-9 || k.at >= a.s + a.l - 1e-9) continue;
    Note b = a;
    b.s = k.at;
    b.l = a.s + a.l - k.at;
    b.qo = b.ql = 0;
    ns[k.i].l = k.at - a.s;
    const char was = sel[k.i];
    if (how == CutSel::Both) sel[k.i] = 1;
    ns.push_back(b);
    sel.push_back(how == CutSel::Keep ? was : 1);
    ++n;
  }
  return n;
}

void nudgeBy(std::vector<Note>& ns, const std::vector<int>& which, Nudge how, int dir, double step, double grid) {
  if (which.empty()) return;
  if (how == Nudge::Length) {
    for (int i : which) ns[i].l = std::max(1 / 64.0, ns[i].l + dir * step);
    return;
  }
  double a = 1e9;
  for (int i : which) a = std::min(a, ns[i].s);
  double d = dir * step;
  if (how == Nudge::Line) d = (dir > 0 ? std::floor(a / grid + 1e-6) * grid + grid : std::ceil(a / grid - 1e-6) * grid - grid) - a;
  d = std::max(-a, d);
  for (int i : which) ns[i].s += d;
}

void noteFx(std::vector<Note>& ns, std::vector<char>& sel, Fx how, double g) {
  sel.resize(ns.size(), 0);
  std::vector<int> ix;
  for (size_t i = 0; i < sel.size(); ++i) if (sel[i]) ix.push_back((int)i);
  if (ix.empty()) ix = pick(ns, {});
  if (ix.empty()) return;
  static std::mt19937 rng{std::random_device{}()};
  std::uniform_real_distribution<double> U(-0.5, 0.5);
  auto human = [&](double dv, double ds) {
    for (int i : ix) { ns[i].v = std::clamp(ns[i].v + U(rng) * dv, 0.05, 1.0); ns[i].s = std::max(0.0, ns[i].s + U(rng) * ds); }
  };
  switch (how) {
    case Fx::Half50: for (int i : ix) ns[i].s = std::max(0.0, ns[i].s + (std::round(ns[i].s / g) * g - ns[i].s) * 0.5); break;
    case Fx::Ends: for (int i : ix) ns[i].l = std::max(ns[i].s + g, std::round((ns[i].s + ns[i].l) / g) * g) - ns[i].s; break;
    case Fx::Humanize: human(0.3, 0.03); break;
    case Fx::HumanizeMore: human(0.5, 0.07); break;
    case Fx::Legato: length(ns, ix, Len::Legato, g); break;
    case Fx::Half: for (int i : ix) ns[i].l = std::max(1 / 32.0, ns[i].l / 2); break;
    case Fx::Double: for (int i : ix) ns[i].l *= 2; break;
    case Fx::OctaveUp: transpose(ns, ix, 12); break;
    case Fx::OctaveDown: transpose(ns, ix, -12); break;
    case Fx::Flip: {
      int lo = 127, hi = 0;
      for (int i : ix) { lo = std::min(lo, ns[i].p); hi = std::max(hi, ns[i].p); }
      for (int i : ix) ns[i].p = lo + hi - ns[i].p;
      break;
    }
    case Fx::Reverse: {
      double a = 1e9, z = -1e9;
      for (int i : ix) { a = std::min(a, ns[i].s); z = std::max(z, ns[i].s + ns[i].l); }
      for (int i : ix) ns[i].s = a + z - (ns[i].s + ns[i].l);
      break;
    }
    case Fx::Strum: {
      std::sort(ix.begin(), ix.end(), [&](int a, int b) { return std::fabs(ns[a].s - ns[b].s) > 1e-4 ? ns[a].s < ns[b].s : ns[a].p < ns[b].p; });
      double at = -1e9;
      int k = 0;
      for (int i : ix) {
        if (std::fabs(ns[i].s - at) > 1e-4) { at = ns[i].s; k = 0; }
        ns[i].s += k * 0.04;
        ns[i].l = std::max(0.05, ns[i].l - k * 0.04);
        ++k;
      }
      break;
    }
    case Fx::Chop: {
      for (int i : ix) {
        const Note a = ns[i];
        if (a.l <= g + 1e-6) continue;
        ns[i].l = g;
        for (int k = 1; a.s + k * g < a.s + a.l - 1e-6; ++k) {
          Note b = a;
          b.s = a.s + k * g;
          b.l = std::min(g, a.s + a.l - b.s);
          b.qo = b.ql = 0;
          ns.push_back(b);
          sel.push_back(sel[i]);
        }
      }
      break;
    }
    case Fx::Glue: {
      std::sort(ix.begin(), ix.end(), [&](int a, int b) { return ns[a].p != ns[b].p ? ns[a].p < ns[b].p : ns[a].s < ns[b].s; });
      std::vector<int> gone;
      int last = -1;
      for (int i : ix) {
        if (last >= 0 && ns[last].p == ns[i].p && ns[i].s <= ns[last].s + ns[last].l + 1e-3) {
          ns[last].l = std::max(ns[last].l, ns[i].s + ns[i].l - ns[last].s);
          gone.push_back(i);
        } else last = i;
      }
      std::sort(gone.begin(), gone.end(), std::greater<int>());
      for (int i : gone) { ns.erase(ns.begin() + i); sel.erase(sel.begin() + i); }
      break;
    }
  }
}

const std::vector<const char*>& stampNames() {
  static const std::vector<const char*> n = {"none", "major", "minor", "7th", "maj7", "min7", "sus4", "power"};
  return n;
}

int lockPitch(int p, int root, unsigned mask) {
  if (!mask) return p;
  for (int d = 0; d < 12; ++d) {
    if (inScale(p + d, root, mask)) return std::clamp(p + d, 0, 127);
    if (inScale(p - d, root, mask)) return std::clamp(p - d, 0, 127);
  }
  return p;
}

std::vector<int> stampPitches(int p, int chord, bool lock, int root, unsigned mask) {
  static const std::vector<std::vector<int>> iv = {{0}, {0, 4, 7}, {0, 3, 7}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 5, 7}, {0, 7, 12}};
  static const std::vector<std::vector<int>> st = {{0}, {0, 2, 4}, {0, 2, 4}, {0, 2, 4, 6}, {0, 2, 4, 6}, {0, 2, 4, 6}, {0, 3, 4}, {0, 4, 7}};
  chord = std::clamp(chord, 0, (int)iv.size() - 1);
  const bool keyed = lock && mask != 0xFFF && mask;
  if (keyed) p = lockPitch(p, root, mask);
  std::vector<int> r;
  int count = 0;
  for (int k = 0; k < 12; ++k) count += mask >> k & 1;
  if (keyed && count >= 7) {  // stacked on the key's own steps
    for (int s : st[chord]) {
      int q = p, left = s;
      while (left > 0 && q < 200) if (inScale(++q, root, mask)) --left;
      r.push_back(std::clamp(q, 0, 127));
    }
    return r;
  }
  for (int d : iv[chord]) r.push_back(std::clamp(p + d, 0, 127));
  return r;
}

const std::vector<Scale>& scales() {
  static const std::vector<Scale> s = {
      {"Chromatic", 0xFFF},        {"Major", 0xAB5},           {"Minor", 0x5AD},
      {"Dorian", 0x6AD},           {"Phrygian", 0x5AB},        {"Lydian", 0xAD5},
      {"Mixolydian", 0x6B5},       {"Locrian", 0x56B},         {"Harmonic minor", 0x9AD},
      {"Melodic minor", 0xAAD},    {"Major pentatonic", 0x295}, {"Minor pentatonic", 0x4A9},
      {"Blues", 0x4E9},
  };
  return s;
}

bool inScale(int p, int root, unsigned mask) { return mask >> (((p - root) % 12 + 12) % 12) & 1; }

int snapToScale(int p, int root, unsigned mask) {
  if (!mask) return p;
  for (int d = 0; d < 12; ++d) {
    if (inScale(p - d, root, mask)) return p - d;
    if (inScale(p + d, root, mask)) return p + d;
  }
  return p;
}

std::vector<int> chordOf(int p, int root, unsigned mask, int size) {
  std::vector<int> deg;  // the scale's pitches from p up, two octaves
  int q = snapToScale(p, root, mask);
  for (int x = q; x < q + 25 && (int)deg.size() < 7; ++x) if (inScale(x, root, mask)) deg.push_back(x);
  std::vector<int> c;
  if (mask == 0xFFF || deg.size() < 5) {  // chromatic: a major / major seventh shape
    for (int iv : {0, 4, 7, 11}) if ((int)c.size() < size) c.push_back(q + iv);
    return c;
  }
  for (int k = 0; k < size && 2 * k < (int)deg.size(); ++k) c.push_back(deg[2 * k]);
  return c;
}

std::string noteName(int p) {
  static const char* NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return std::string(NN[((p % 12) + 12) % 12]) + std::to_string(p / 12);
}

// ---- chords

const std::vector<ChordQ>& chordQualities() {
  static const std::vector<ChordQ> Q = {
      {"maj", "", {0, 4, 7}},       {"min", "m", {0, 3, 7}},       {"dim", "dim", {0, 3, 6}},
      {"aug", "aug", {0, 4, 8}},    {"sus2", "sus2", {0, 2, 7}},   {"sus4", "sus4", {0, 5, 7}},
      {"maj7", "maj7", {0, 4, 7, 11}}, {"min7", "m7", {0, 3, 7, 10}}, {"dom7", "7", {0, 4, 7, 10}},
      // the rest of Chord Match's kinds: the lane holds them, listening (detectChords) keeps to the nine above
      {"m7b5", "m7b5", {0, 3, 6, 10}}, {"6", "6", {0, 4, 7, 9}},        {"m6", "m6", {0, 3, 7, 9}},
      {"9", "9", {0, 4, 7, 10, 14}}, {"add9", "add9", {0, 4, 7, 14}},   {"7sus4", "7sus4", {0, 5, 7, 10}},
      {"dim7", "dim7", {0, 3, 6, 9}}, {"madd9", "madd9", {0, 3, 7, 14}}, {"maj9", "maj9", {0, 4, 7, 11, 14}},
      {"m9", "m9", {0, 3, 7, 10, 14}}, {"5", "5", {0, 7}},              {"69", "69", {0, 4, 7, 9, 14}},
      {"mmaj7", "mMaj7", {0, 3, 7, 11}}, {"7b9", "7b9", {0, 4, 7, 10, 13}}, {"7#9", "7#9", {0, 4, 7, 10, 15}},
      {"7#5", "7#5", {0, 4, 8, 10}}, {"9sus4", "9sus4", {0, 5, 7, 10, 14}}, {"13", "13", {0, 4, 10, 14, 21}},
      {"m11", "m11", {0, 3, 10, 14, 17}}, {"maj7#11", "maj7#11", {0, 4, 7, 11, 18}}};
  return Q;
}

const ChordQ& chordQ(const std::string& id) {
  for (const ChordQ& q : chordQualities()) if (id == q.id) return q;
  if (id == "7") return chordQualities()[8];
  if (id == "m7") return chordQualities()[7];
  if (id == "m") return chordQualities()[1];
  return chordQualities()[0];
}

std::string chordName(int root, const std::string& q) {
  static const char* NN[] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
  return std::string(NN[((root % 12) + 12) % 12]) + chordQ(q).suffix;
}

std::vector<int> chordPitches(int root, const std::string& q, int low) {
  int r = low + ((((root - low) % 12) + 12) % 12);
  std::vector<int> ps;
  for (int iv : chordQ(q).iv) ps.push_back(std::clamp(r + iv, 0, 127));
  return ps;
}

std::vector<LaneChord> detectChords(const std::vector<Note>& ns, double songOff, double from, double to, double every) {
  std::vector<LaneChord> out;
  if (every <= 0 || to <= from) return out;
  const auto& Q = chordQualities();
  for (double w = std::floor((from + songOff) / every) * every; w < to + songOff - 1e-9; w += every) {
    double a = std::max(w, from + songOff), z = std::min(w + every, to + songOff);
    if (z - a < 1e-6) continue;
    double wt[12] = {0}, tot = 0;
    int low = 999;
    for (const Note& n : ns) {
      if (n.m) continue;
      double s = n.s + songOff, e = s + n.l, ov = std::min(e, z) - std::max(s, a);
      if (ov <= 1e-9) continue;
      double x = ov * (0.4 + 0.6 * n.v);
      wt[((n.p % 12) + 12) % 12] += x;
      tot += x;
      low = std::min(low, n.p);
    }
    if (tot <= 0) continue;
    double best = -1e9;
    LaneChord k;
    for (int r = 0; r < 12; ++r)
      for (size_t qi = 0; qi < 9; ++qi) {
        const auto& iv = Q[qi].iv;
        double in = 0;
        bool seventh = iv.size() > 3;
        for (int d : iv) in += wt[(r + d) % 12];
        if (seventh && wt[(r + iv[3]) % 12] < 0.15 * tot) continue;  // a seventh chord only when the seventh is heard
        if (wt[r] <= 0) continue;                                    // the root must sound
        double sc = in - (tot - in) * 1.2 + (low < 999 && low % 12 == r ? 0.25 * tot : 0) - (seventh ? 0.05 * tot : 0);
        if (qi == 3 || qi == 4 || qi == 5) sc -= 0.08 * tot;         // aug / sus only when clearly better
        if (qi == 2) sc -= 0.04 * tot;
        if (sc > best + 1e-9) { best = sc; k.r = r; k.q = Q[qi].id; }
      }
    k.b = a;
    k.l = z - a;
    if (!out.empty() && out.back().r == k.r && out.back().q == k.q && std::fabs(out.back().b + out.back().l - k.b) < 1e-6) out.back().l += k.l;
    else out.push_back(k);
  }
  return out;
}

const LaneChord* chordAt(const std::vector<LaneChord>& lane, double b) {
  for (const LaneChord& k : lane) if (b >= k.b - 1e-9 && b < k.b + k.l - 1e-9) return &k;
  return nullptr;
}

int fitToChords(std::vector<Note>& ns, const std::vector<int>& which, const std::vector<LaneChord>& lane, double songOff) {
  int moved = 0;
  auto one = [&](Note& n) {
    const LaneChord* k = chordAt(lane, n.s + songOff);
    if (!k) return;
    const auto& iv = chordQ(k->q).iv;
    int best = n.p, bd = 99;
    for (int d = 0; d <= 6 && bd == 99; ++d)
      for (int p : {n.p - d, n.p + d}) {  // down first on a tie
        int pc = (((p - k->r) % 12) + 12) % 12;
        if (std::any_of(iv.begin(), iv.end(), [&](int i) { return i % 12 == pc; })) { best = p; bd = d; break; }
      }
    if (best != n.p) { n.p = std::clamp(best, 0, 127); ++moved; }
  };
  if (which.empty()) for (Note& n : ns) one(n);
  else for (int i : which) if (i >= 0 && i < (int)ns.size()) one(ns[i]);
  return moved;
}

const std::vector<ChordSet>& chordSets() {
  static const std::vector<ChordSet> S = {
      {"Pop: I V vi IV", {{0, "maj"}, {7, "maj"}, {9, "min"}, {5, "maj"}}},
      {"Sad: vi IV I V", {{9, "min"}, {5, "maj"}, {0, "maj"}, {7, "maj"}}},
      {"Fifties: I vi IV V", {{0, "maj"}, {9, "min"}, {5, "maj"}, {7, "maj"}}},
      {"Jazz: ii V I vi", {{2, "min7"}, {7, "dom7"}, {0, "maj7"}, {9, "min7"}}},
      {"Blues: I IV V", {{0, "dom7"}, {5, "dom7"}, {7, "dom7"}}},
      {"Dark: i VI III VII", {{9, "min"}, {5, "maj"}, {0, "maj"}, {7, "maj"}}},
      {"Dreamy: Imaj7 IVmaj7", {{0, "maj7"}, {5, "maj7"}, {9, "min7"}, {4, "min7"}}},
      {"Every chord of the key", {{0, "maj"}, {2, "min"}, {4, "min"}, {5, "maj"}, {7, "maj"}, {9, "min"}, {11, "dim"}, {0, "maj7"}}}};
  return S;
}

std::vector<int> easyNotes(int root, const std::string& q, int keyRoot, unsigned keyMask) {
  const auto& iv = chordQ(q).iv;
  std::set<int> pcs;
  for (int d : iv) pcs.insert((root + d) % 12);
  for (int d : iv) {
    int x = (root + d + 2) % 12;
    int rel = ((x - root) % 12 + 12) % 12;
    if (rel == 6) continue;                                            // no tritone from the root
    int third = iv.size() > 1 ? iv[1] : 4;
    if ((((x - root - third) % 12) + 12) % 12 == 6) continue;          // nor from the third
    if (!inScale(x, keyRoot, keyMask)) continue;
    pcs.insert(x);
  }
  std::vector<int> out(pcs.begin(), pcs.end());
  std::sort(out.begin(), out.end(), [&](int a, int b) { return ((a - root + 12) % 12) < ((b - root + 12) % 12); });
  return out;
}

}  // namespace fn::pr
