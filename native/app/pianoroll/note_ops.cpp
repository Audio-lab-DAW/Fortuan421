// Fortuan Native (task NUI stage 10): note operations (see note_ops.h).
#include "pianoroll/note_ops.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numeric>
#include <random>

namespace fn::pr {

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
  return s + (o.mod == 't' ? "T" : o.mod == 'd' ? "." : o.mod == '5' ? " Q" : o.mod == '7' ? " S" : "");
}

std::vector<Note> quantize(const std::vector<Note>& in, const std::vector<int>& which, const QOpts& o, double snapStep, int* strums) {
  std::vector<Note> ns = in;
  std::vector<int> ix = pick(ns, which);
  if (strums) *strums = 0;
  if (ix.empty()) return ns;
  const double step = gridStep(o, snapStep);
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
  for (auto& g : groups) avg += ns[g[0]].s - nearest(ns[g[0]].s, step, o.sw);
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
  for (auto& g : groups) {
    const int a = g[0];
    double s0 = ns[a].s;
    double ds = 0;
    if (o.st) {
      double tgt = nearest(s0, step, o.sw) + keep;
      if (!skip(s0 - tgt)) ds = (tgt - s0) * strength(tgt);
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

}  // namespace fn::pr
