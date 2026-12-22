// Fortuan Native (task NTE): editing the song's chord lane (see chord_lane.h).
#include "pianoroll/chord_lane.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace fn::pr {
namespace {
constexpr double kEps = 1e-6;
double r5(double x) { return std::round(x * 1e5) / 1e5; }
int pc(int x) { return ((x % 12) + 12) % 12; }
bool has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}  // namespace

Lane laneNorm(Lane l) {
  std::stable_sort(l.begin(), l.end(), [](const LaneChord& a, const LaneChord& b) { return a.b < b.b; });
  for (size_t i = 0; i + 1 < l.size(); ++i)
    if (l[i].b + l[i].l > l[i + 1].b + kEps) l[i].l = r5(l[i + 1].b - l[i].b);
  l.erase(std::remove_if(l.begin(), l.end(), [](const LaneChord& c) { return c.l <= 1e-3; }), l.end());
  return l;
}

Lane lanePlace(const Lane& l, const LaneChord& c) {
  Lane out;
  const double e = c.b + c.l;
  for (const LaneChord& x : l) {
    const double xe = x.b + x.l;
    if (xe <= c.b + kEps || x.b >= e - kEps) { out.push_back(x); continue; }
    if (x.b < c.b - kEps) { LaneChord a = x; a.l = r5(c.b - x.b); out.push_back(a); }
    if (xe > e + kEps) { LaneChord z = x; z.b = r5(e); z.l = r5(xe - e); out.push_back(z); }
  }
  out.push_back(c);
  return laneNorm(std::move(out));
}

int laneFind(const Lane& l, double b) {
  for (size_t i = 0; i < l.size(); ++i) if (std::fabs(l[i].b - b) < 1e-4) return (int)i;
  return -1;
}
int laneAt(const Lane& l, double b) {
  for (size_t i = 0; i < l.size(); ++i) if (b >= l[i].b - 1e-9 && b < l[i].b + l[i].l - 1e-9) return (int)i;
  return -1;
}

Key7 key7(int root, int scale) {
  Key7 k;
  k.root = pc(root);
  const Scale& s = scales()[(size_t)std::clamp(scale, 0, (int)scales().size() - 1)];
  for (int i = 0; i < 12; ++i) if (s.mask & (1u << i)) k.steps.push_back(i);
  k.minor = k.steps.size() < 12 && has(k.steps, 3) && !has(k.steps, 4);
  if (k.steps.size() != 7) k.steps = k.minor ? std::vector<int>{0, 2, 3, 5, 7, 8, 10} : std::vector<int>{0, 2, 4, 5, 7, 9, 11};
  return k;
}

LaneChord degree(const Key7& k, int deg, bool sevenths) {
  const int d = pc(deg - 1 + 7 * 12) % 7;
  auto at = [&](int i) { return k.steps[(size_t)((d + i) % 7)] + (d + i >= 7 ? 12 : 0); };
  auto iv = [&](int i) { return pc(at(i) - at(0)); };
  const int t = iv(2), f = iv(4), s = iv(6);
  LaneChord c;
  c.r = pc(k.root + at(0));
  c.q = t == 4 && f == 8 ? "aug" : t == 3 && f == 6 ? "dim" : t == 3 && f == 7 ? "min" : t == 4 ? "maj" : "min";
  if (sevenths) {
    if (c.q == "maj" && s == 11) c.q = "maj7";
    else if (c.q == "maj" && s == 10) c.q = "dom7";
    else if (c.q == "min" && s == 10) c.q = "min7";
  }
  return c;
}

std::string roman(const Key7& k, const LaneChord& c) {
  static const char* kMaj[] = {"I", "bII", "II", "bIII", "III", "IV", "bV", "V", "bVI", "VI", "bVII", "VII"};
  static const char* kMin[] = {"I", "bII", "II", "III", "#III", "IV", "bV", "V", "VI", "#VI", "VII", "#VII"};
  std::string s = (k.minor ? kMin : kMaj)[pc(c.r - k.root)];
  const auto& iv = chordQ(c.q).iv;
  if (has(iv, 3) && !has(iv, 4)) for (char& ch : s) { if (ch == 'I') ch = 'i'; else if (ch == 'V') ch = 'v'; }
  return s + (has(iv, 6) && has(iv, 3) && !has(iv, 7) ? "°" : "");
}

int chordJob(const Key7& k, const LaneChord& c) {
  static const std::vector<int> kJobs[2][3] = {{{0, 9, 4}, {5, 2}, {7, 11}}, {{0, 3}, {5, 8, 2}, {7, 10, 11}}};
  const int st = pc(c.r - k.root);
  for (int j = 0; j < 3; ++j) if (has(kJobs[k.minor ? 1 : 0][j], st)) return j;
  return 3;
}

const std::vector<Progression>& progressions() {
  static const std::vector<Progression> p = {
      {"Pop: I V vi IV", {1, 5, 6, 4}},          {"Sad: vi IV I V", {6, 4, 1, 5}},
      {"50s: I vi IV V", {1, 6, 4, 5}},          {"Epic: i VI III VII", {1, 6, 3, 7}},
      {"Andalusian: i VII VI V", {1, 7, 6, 5}},  {"Jazz turn: ii V I I", {2, 5, 1, 1}},
      {"Psy: i i VI VII", {1, 1, 6, 7}}};
  return p;
}

Lane fillBars(const Lane& pattern, double from, double to) {
  Lane out;
  if (pattern.empty()) return out;
  size_t i = 0;
  for (double a = from; a < to - kEps && i < 512; ++i) {
    const double e = std::min(to, (std::floor(a / 4 + kEps) + 1) * 4);
    LaneChord c = pattern[i % pattern.size()];
    c.b = r5(a);
    c.l = r5(e - a);
    out.push_back(c);
    a = e;
  }
  return out;
}

Lane replaceRange(const Lane& l, double from, double to, const Lane& with) {
  Lane out = with;
  for (const LaneChord& x : l) {
    const double xe = x.b + x.l;
    if (x.b < from - kEps) { LaneChord a = x; a.l = r5(std::min(xe, from) - x.b); out.push_back(a); }
    if (xe > to + kEps) { LaneChord z = x; z.b = r5(std::max(x.b, to)); z.l = r5(xe - z.b); out.push_back(z); }
  }
  return laneNorm(std::move(out));
}

bool splitChord(Lane& l, int i) {
  if (i < 0 || i >= (int)l.size() || l[(size_t)i].l < 0.5) return false;
  LaneChord& c = l[(size_t)i];
  LaneChord n = c;
  c.l = r5(c.l / 2);
  n.b = r5(c.b + c.l);
  n.l = r5(n.l - c.l);
  l.push_back(n);
  l = laneNorm(std::move(l));
  return true;
}

int repeatChord(Lane& l, int i) {
  if (i < 0 || i >= (int)l.size()) return -1;
  LaneChord n = l[(size_t)i];
  n.b = r5(n.b + n.l);
  l = lanePlace(l, n);
  return laneFind(l, n.b);
}

int addChordAt(Lane& l, double b, const Key7& k) {
  const double a = std::floor(std::max(0.0, b) / 4 + kEps) * 4;
  LaneChord c = degree(k, 1);
  c.b = a;
  double e = a + 4;
  for (const LaneChord& x : l) {
    if (x.b < a) { c.r = x.r; c.q = x.q; }
    else if (x.b > a + kEps) e = std::min(e, x.b);
  }
  c.l = r5(e - a);
  l = lanePlace(l, c);
  return laneFind(l, a);
}

std::vector<Note> chordNotes(const LaneChord& c, int voicing, int octave) {
  std::vector<Note> out;
  const auto& iv = chordQ(c.q).iv;
  const int base = 12 * (octave + 1) + c.r - (c.r >= 6 ? 12 : 0);
  auto add = [&](int p, double s, double l, double v) {
    if (l <= 0) return;
    Note n;
    n.p = std::clamp(p, 0, 127); n.s = r5(s); n.l = r5(l); n.v = v;
    out.push_back(n);
  };
  if (voicing == 3) { add(std::max(24, 36 + c.r - (c.r >= 7 ? 12 : 0)), 0, c.l * 0.95, 0.9); return out; }
  if (voicing == 2) {
    const int n = (int)iv.size();
    for (int i = 0; i * 0.5 < c.l - 1e-9; ++i) add(base + iv[(size_t)(i % n)] + (i % (n * 2) >= n ? 12 : 0), i * 0.5, std::min(0.45, c.l - i * 0.5), i % 2 ? 0.6 : 0.8);
    return out;
  }
  for (size_t i = 0; i < iv.size(); ++i) {
    const double d = voicing == 1 ? i * 0.06 : 0;
    add(base + iv[i], d, c.l * 0.98 - d, 0.75);
  }
  return out;
}

std::vector<Note> laneNotes(const Lane& l, int voicing, int octave, double from, double to) {
  std::vector<Note> out;
  for (const LaneChord& h : l) {
    const double a = std::max(h.b, from), e = std::min(h.b + h.l, to);
    if (e - a < kEps) continue;
    LaneChord c = h;
    c.l = e - a;
    for (Note n : chordNotes(c, voicing, octave)) { n.s = r5(n.s + a - from); out.push_back(n); }
  }
  return out;
}

}  // namespace fn::pr
