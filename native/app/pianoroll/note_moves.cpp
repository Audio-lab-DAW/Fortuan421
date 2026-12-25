// Moves that rewrite the selected notes (see note_moves.h).
#include "pianoroll/note_moves.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <random>

namespace fn::pr {
namespace {
constexpr double kLeastLen = 1 / 64.0;

std::vector<int> chosen(const std::vector<Note>& ns, const std::vector<char>& sel) {
  std::vector<int> ix;
  for (size_t i = 0; i < std::min(ns.size(), sel.size()); ++i) if (sel[i]) ix.push_back((int)i);
  if (ix.empty()) { ix.resize(ns.size()); std::iota(ix.begin(), ix.end(), 0); }
  return ix;
}
double endOf(const Note& n) { return n.s + n.l; }

// an order of 0..n-1; the same number = the same order on every computer (std::shuffle is not)
std::vector<int> orderOf(int n, std::mt19937& rng) {
  std::vector<int> o((size_t)n);
  std::iota(o.begin(), o.end(), 0);
  for (int i = n - 1; i > 0; --i) std::swap(o[(size_t)i], o[rng() % (unsigned)(i + 1)]);
  return o;
}

// deals `was` out again: never exactly as it was when there is anything to change; `bad` counts what an order does wrong
template <class T, class Bad>
std::vector<T> deal(const std::vector<T>& was, unsigned seed, const Bad& bad) {
  if (std::adjacent_find(was.begin(), was.end(), std::not_equal_to<T>()) == was.end()) return was;
  std::mt19937 rng(seed * 2654435761u + 7);
  std::vector<T> best = was;
  int least = 1 << 30;
  for (int tries = 0; tries < 60 && least > 0; ++tries) {
    const std::vector<int> o = orderOf((int)was.size(), rng);
    std::vector<T> now(was.size());
    for (size_t i = 0; i < was.size(); ++i) now[i] = was[(size_t)o[i]];
    if (now == was) continue;
    if (const int b = bad(now); b < least) { least = b; best = now; }
  }
  return best;
}
}  // namespace

int arpeggiate(std::vector<Note>& ns, std::vector<char>& sel, const Arp& a) {
  sel.resize(ns.size(), 0);
  const bool some = std::find(sel.begin(), sel.end(), 1) != sel.end();
  std::vector<int> ix = chosen(ns, sel);
  std::stable_sort(ix.begin(), ix.end(), [&](int x, int y) { return ns[(size_t)x].s < ns[(size_t)y].s; });
  std::vector<std::vector<int>> chords;
  for (size_t i = 0; i < ix.size();) {
    std::vector<int> g = {ix[i]};
    const double s0 = ns[(size_t)ix[i]].s;
    double shared = endOf(ns[(size_t)ix[i]]);  // all of them sound until here
    size_t k = i + 1;
    for (; k < ix.size() && ns[(size_t)ix[k]].s - s0 < 0.125 && ns[(size_t)ix[k]].s < shared - 1e-6; ++k) {
      g.push_back(ix[k]);
      shared = std::min(shared, endOf(ns[(size_t)ix[k]]));
    }
    if (g.size() > 1) chords.push_back(std::move(g));
    i = k;
  }
  if (chords.empty()) return 0;
  const double step = std::max(kLeastLen, a.step);
  std::vector<char> gone(ns.size(), 0);
  std::vector<Note> made;
  for (size_t c = 0; c < chords.size(); ++c) {
    std::vector<int> g = chords[c];
    const double from = ns[(size_t)g[0]].s;
    double till = 0;
    for (int i : g) { till = std::max(till, endOf(ns[(size_t)i])); gone[(size_t)i] = 1; }
    if (c + 1 < chords.size()) till = std::min(till, ns[(size_t)chords[c + 1][0]].s);
    if (a.order != Arp::Played) std::stable_sort(g.begin(), g.end(), [&](int x, int y) { return ns[(size_t)x].p < ns[(size_t)y].p; });
    if (a.order == Arp::Down) std::reverse(g.begin(), g.end());
    if (a.order == Arp::UpDown) for (int i = (int)g.size() - 2; i > 0; --i) g.push_back(g[(size_t)i]);
    const int steps = std::clamp((int)std::ceil((till - from) / step - 1e-6), 1, 4096);
    for (int k = 0; k < steps; ++k) {
      Note n = ns[(size_t)g[(size_t)k % g.size()]];
      n.s = from + k * step;
      n.l = std::max(kLeastLen, std::min(step * a.gate / 100.0, till - n.s));
      n.qo = n.ql = 0;
      if (n.raw.isObj()) n.raw = fm::objWithout(n.raw, fm::key("nex"));  // a slide belongs to the long note
      made.push_back(n);
    }
  }
  std::vector<Note> out;
  std::vector<char> on;
  for (size_t i = 0; i < ns.size(); ++i) if (!gone[i]) { out.push_back(ns[i]); on.push_back(sel[i]); }
  for (const Note& n : made) { out.push_back(n); on.push_back(some); }
  ns = std::move(out);
  sel = std::move(on);
  return (int)chords.size();
}

void shuffle(std::vector<Note>& ns, const std::vector<char>& sel, const Shuffle& s) {
  const std::vector<int> ix = chosen(ns, sel);
  if (ix.size() < 2) return;
  auto at = [&](size_t k) -> Note& { return ns[(size_t)ix[k]]; };
  if (s.pitch) {
    std::vector<int> v;
    for (size_t k = 0; k < ix.size(); ++k) v.push_back(at(k).p);
    std::vector<size_t> by(ix.size());  // in the order they start: chords are neighbours
    std::iota(by.begin(), by.end(), size_t{0});
    std::sort(by.begin(), by.end(), [&](size_t a, size_t b) { return at(a).s < at(b).s; });
    v = deal(v, s.pitch, [&](const std::vector<int>& now) {
      int twice = 0;
      for (size_t i = 0; i < by.size(); ++i)
        for (size_t j = i + 1; j < by.size() && at(by[j]).s < at(by[i]).s + 0.03; ++j) twice += now[by[i]] == now[by[j]];
      return twice;
    });
    for (size_t k = 0; k < ix.size(); ++k) at(k).p = v[k];
  }
  if (s.vel) {
    std::vector<double> v;
    for (size_t k = 0; k < ix.size(); ++k) v.push_back(at(k).v);
    v = deal(v, s.vel, [](const std::vector<double>&) { return 0; });
    for (size_t k = 0; k < ix.size(); ++k) at(k).v = v[k];
  }
  if (s.len) {
    std::vector<double> v;
    for (size_t k = 0; k < ix.size(); ++k) v.push_back(at(k).l);
    v = deal(v, s.len, [](const std::vector<double>&) { return 0; });
    for (size_t k = 0; k < ix.size(); ++k) { at(k).l = v[k]; at(k).ql = 0; }
  }
  if (!s.pitch && !s.len) return;
  // a longer note or another pitch must not run into the next note of its own pitch
  std::vector<int> by(ns.size());
  std::iota(by.begin(), by.end(), 0);
  std::sort(by.begin(), by.end(), [&](int a, int b) { return ns[(size_t)a].p != ns[(size_t)b].p ? ns[(size_t)a].p < ns[(size_t)b].p : ns[(size_t)a].s < ns[(size_t)b].s; });
  std::vector<char> mine(ns.size(), 0);
  for (int i : ix) mine[(size_t)i] = 1;
  for (size_t k = 0; k + 1 < by.size(); ++k) {
    Note& a = ns[(size_t)by[k]];
    const Note& b = ns[(size_t)by[k + 1]];
    if (mine[(size_t)by[k]] && a.p == b.p && b.s > a.s + 1e-6 && endOf(a) > b.s) a.l = std::max(kLeastLen, b.s - a.s);
  }
}

double Warp::at(double was) const {
  if (straight() || was <= 0 || was >= 1) return was;
  // y(u) = 2u(1-u) hy + u² goes up all the way: solve it for u, then x(u)
  const double a = 1 - 2 * y, b = 2 * y;
  const double u = std::fabs(a) < 1e-9 ? was / b : (-b + std::sqrt(std::max(0.0, b * b + 4 * a * was))) / (2 * a);
  return std::clamp(2 * u * (1 - u) * x + u * u, 0.0, 1.0);
}

void Warp::amount(double a) {
  a = std::clamp(a, -1.0, 1.0) * (0.5 - kLeast);
  x = 0.5 + a;
  y = 0.5 - a;
}
double Warp::amount() const { return std::clamp((x - y) / (1 - 2 * kLeast), -1.0, 1.0); }

void warp(std::vector<Note>& ns, const std::vector<char>& sel, const Warp& w) {
  const std::vector<int> ix = chosen(ns, sel);
  if (w.straight() || ix.empty()) return;
  double a = 1e18, z = -1e18;
  for (int i : ix) { a = std::min(a, ns[(size_t)i].s); z = std::max(z, endOf(ns[(size_t)i])); }
  if (z - a < 1e-6) return;
  auto to = [&](double b) { return a + w.at((b - a) / (z - a)) * (z - a); };
  for (int i : ix) {
    Note& n = ns[(size_t)i];
    const double e = to(endOf(n)), s = to(n.s), l0 = n.l;
    n.s = s;
    if (w.lengths) n.l = std::max(kLeastLen, e - s);
    n.qo *= n.l / l0;
    n.ql *= n.l / l0;
  }
}

int flam(std::vector<Note>& ns, std::vector<char>& sel, const Flam& f, double bpm, double first) {
  sel.resize(ns.size(), 0);
  const std::vector<int> ix = chosen(ns, sel);
  const double gap = std::max(1.0, f.early) / 60000 * std::max(1.0, bpm);
  const size_t was = ns.size();
  int none = 0;
  for (int i : ix) {
    const Note n = ns[(size_t)i];
    const int p = n.p + f.semis;
    int prev = -1;  // the note of that pitch before this one
    for (size_t k = 0; k < was; ++k) {
      const Note& q = ns[k];
      if ((int)k != i && q.p == p && q.s < n.s - 1e-6 && (prev < 0 || q.s > ns[(size_t)prev].s)) prev = (int)k;
    }
    const double room = prev >= 0 ? std::max(first, ns[(size_t)prev].s + kLeastLen) : first;
    int put = 0;
    if (p >= 0 && p <= 127)
      for (int k = 1; k <= f.count && n.s - k * gap > room - 1e-6; ++k, ++put) {
        Note g;
        g.p = p;
        g.s = std::max(first, n.s - k * gap);
        g.l = std::max(1 / 256.0, gap);
        g.v = std::clamp(n.v * f.soft / 100.0 * std::pow(0.85, k - 1), 1 / 127.0, 1.0);  // the further back, the softer
        g.m = n.m;
        g.part = n.part;
        ns.push_back(g);
        sel.push_back(sel[(size_t)i]);
      }
    if (!put) { ++none; continue; }
    if (prev >= 0) if (Note& q = ns[(size_t)prev]; endOf(q) > n.s - put * gap) q.l = std::max(kLeastLen, n.s - put * gap - q.s);
  }
  return none;
}

}  // namespace fn::pr
