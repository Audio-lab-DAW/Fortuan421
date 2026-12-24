// Fortuan Native (task RECB): see takes.h.
#include "arrange/takes.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>

#include "edits.h"

namespace fn::takes {
using fm::Value;
using pr::TakePass;
using pr::Takes;
using pr::TakeSeg;
using Tempo = song::TempoMap;

namespace {
constexpr double kFade = 0.015;  // beats, where two audio takes meet
constexpr double kTol = 0.011;   // a cut closer than this to a clip's edge is that edge (Song::cutClip)

Value N(double d) { return Value::num(d); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, fm::key(k)); }
double r6(double d) { return std::round(d * 1e6) / 1e6; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }
std::vector<Value> items(const Value& a) {
  std::vector<Value> r;
  for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i));
  return r;
}
double startOf(const Value& c) { return num(c.get("start")); }
double lenOf(const Value& c) { return num(c.get("len"), 4); }
double shiftOf(const Value& c) { return c.get("ltD").isNum() ? startOf(c) - num(c.get("off")) - num(c.get("ltD")) : 0; }
bool isNotes(const Value& c) { return c.get("notes").isArr(); }
bool sounds(const Value& c, bool notes) {  // something to keep as a take
  if (c.get("mute").isBool() && c.get("mute").boolean()) return false;
  return notes ? c.get("notes").size() > 0 && !c.get("steps").isObj() : !isNotes(c) && !text(c.get("buf")).empty();
}
bool over(const Value& c, double a, double b) { return startOf(c) < b - kTol && startOf(c) + lenOf(c) > a + kTol; }
Value untag(const Value& c) { return without(without(without(c, "ltTk"), "ltPass"), "ltD"); }
Value relative(const Value& c, double a) {
  return with(without(without(without(without(untag(c), "id"), "rg"), "rgL"), "link"), "start", N(r6(startOf(c) - a)));
}

// the parts of `c` before a, in a..b and after b
void cut(const Value& c, double a, double b, std::vector<Value>& in, std::vector<Value>& out, const Tempo& m) {
  if (!over(c, a, b)) { out.push_back(c); return; }
  Value k = c, l, r;
  if (song::Song::cutClip(k, a, l, r, m)) { out.push_back(l); k = r; }
  if (song::Song::cutClip(k, b, l, r, m)) { out.push_back(r); k = l; }
  in.push_back(k);
}

std::vector<Takes> setsOf(const Value& track) {
  std::vector<Takes> r;
  const Value v = track.get("tk");
  auto one = [&](const Value& x) { Takes t = pr::takesFrom(x); if (t.ok()) r.push_back(std::move(t)); };
  if (v.isArr()) for (size_t i = 0; i < v.size(); ++i) one(v.at(i)); else one(v);
  return r;
}
bool isTakeLane(const Value& l) { return text(l).rfind("tk:", 0) == 0; }
Value lanesShown(const Value& track, const std::vector<Takes>& sets, bool on) {
  std::vector<int> ks;
  if (on) for (auto& t : sets) for (auto& p : t.P) if (std::find(ks.begin(), ks.end(), p.k) == ks.end()) ks.push_back(p.k);
  std::sort(ks.rbegin(), ks.rend());  // newest on top
  std::vector<Value> out;
  for (int k : ks) out.push_back(Value::str("tk:" + std::to_string(k)));
  for (const Value& l : items(track.get("lanes"))) if (!isTakeLane(l)) out.push_back(l);
  return with(track, "lanes", fm::makeArr(std::move(out)));
}
bool lanesOn(const Value& track) {
  for (const Value& l : items(track.get("lanes"))) if (isTakeLane(l)) return true;
  return false;
}
Value withSets(Value track, const std::vector<Takes>& sets, bool show) {
  std::vector<Value> v;
  for (auto& t : sets) v.push_back(pr::takesValue(t));
  if (v.empty()) track = without(track, "tk");
  else track = with(track, "tk", v.size() == 1 ? v[0] : fm::makeArr(std::move(v)));
  return lanesShown(track, sets, show);
}

// the clips of one piece of the comp
std::vector<Value> pieceClips(const Takes& T, size_t i, const Tempo& m) {
  std::vector<Value> out, away;
  const TakeSeg& s = T.comp[i];
  const TakePass* p = T.pass(s.k);
  if (!p) return out;
  const double A = T.a + s.x0, B = T.a + s.x1;
  const bool lj = i > 0 && std::fabs(T.comp[i - 1].x1 - s.x0) < 1e-9, rj = i + 1 < T.comp.size() && std::fabs(T.comp[i + 1].x0 - s.x1) < 1e-9;
  for (const Value& q : p->cl) {
    Value c = with(q, "start", N(T.a + startOf(q)));
    if (over(c, A, B)) cut(c, A, B, out, away, m);
  }
  std::stable_sort(out.begin(), out.end(), [](const Value& x, const Value& y) { return startOf(x) < startOf(y); });
  std::string base = T.name;
  if (base.size() > 5 && base.compare(base.size() - 5, 5, " take") == 0) base.resize(base.size() - 5);
  for (Value& c : out) {
    c = with(c, "id", Value::str(fm::edits::newId()));
    if (text(c.get("name")).empty()) c = with(c, "name", Value::str(base + " · take " + std::to_string(T.number(s.k))));
    if (!isNotes(c)) {
      const double f = std::min(kFade, lenOf(c) / 4);
      if (lj && std::fabs(startOf(c) - A) < kTol) c = with(c, "fi", N(std::max(num(c.get("fi")), f)));
      if (rj && std::fabs(startOf(c) + lenOf(c) - B) < kTol) c = with(c, "fo", N(std::max(num(c.get("fo")), f)));
    }
    c = with(with(with(c, "ltTk", Value::str(T.id)), "ltPass", N(s.k)), "ltD", N(startOf(c) - num(c.get("off"))));
  }
  return out;
}

double moved(const std::vector<Value>& clips, const std::string& id) {  // the whole comp was dragged by this much
  double d = 0;
  bool first = true;
  for (const Value& c : clips) {
    if (text(c.get("ltTk")) != id) continue;
    const double x = shiftOf(c);
    if (first) d = x; else if (std::fabs(x - d) > 1e-6) return 0;
    first = false;
  }
  return std::fabs(d) < 1e-6 ? 0 : d;
}

bool sameClips(std::vector<Value> a, std::vector<Value> b) {
  if (a.size() != b.size()) return false;
  auto by = [](const Value& x, const Value& y) { return startOf(x) < startOf(y); };
  std::stable_sort(a.begin(), a.end(), by);
  std::stable_sort(b.begin(), b.end(), by);
  for (size_t i = 0; i < a.size(); ++i) if (!fm::equal(without(a[i], "id"), without(b[i], "id"))) return false;
  return true;
}

// takes the set's comp clips out of `clips` (into `was`): what was edited in them goes back into the takes, copies and
// pieces dragged away stay as ordinary clips, a piece whose clips were deleted leaves the comp
void sync(Takes& T, std::vector<Value>& clips, std::vector<Value>& was, const Tempo& m) {
  const double d = moved(clips, T.id);
  std::vector<Value> keep, mine;
  for (Value& c : clips) {
    if (text(c.get("ltTk")) != T.id) { keep.push_back(c); continue; }
    if (std::fabs(shiftOf(c) - d) > 1e-6) { keep.push_back(untag(c)); continue; }
    mine.push_back(d != 0 ? with(c, "ltD", N(startOf(c) - num(c.get("off")))) : c);
  }
  T.a += d;
  std::vector<TakeSeg> comp;
  std::vector<bool> used(mine.size(), false);
  for (size_t i = 0; i < T.comp.size(); ++i) {
    const TakeSeg s = T.comp[i];
    const double A = T.a + s.x0, B = T.a + s.x1;
    std::vector<Value> now;
    for (size_t j = 0; j < mine.size(); ++j) {
      const double mid = startOf(mine[j]) + lenOf(mine[j]) / 2;
      if (used[j] || (int)num(mine[j].get("ltPass"), -1) != s.k || mid < A || mid >= B) continue;
      used[j] = true;
      now.push_back(mine[j]);
    }
    if (now.empty()) continue;
    comp.push_back(s);
    if (sameClips(now, pieceClips(T, i, m))) continue;
    std::vector<Value> in, out, cl;
    for (const Value& c : now) cut(c, A, B, in, out, m);
    for (const Value& c : out) keep.push_back(untag(c));
    for (TakePass& p : T.P) {
      if (p.k != s.k) continue;
      std::vector<Value> gone;
      for (const Value& q : p.cl) cut(with(q, "start", N(T.a + startOf(q))), A, B, gone, cl, m);
      for (Value& c : cl) c = with(c, "start", N(r6(startOf(c) - T.a)));
      for (Value c : in) {
        if (!isNotes(c)) {  // the short fades where takes meet are not part of the take
          if (num(c.get("fi")) <= kFade + 1e-9 && std::fabs(startOf(c) - A) < kTol) c = with(c, "fi", N(0));
          if (num(c.get("fo")) <= kFade + 1e-9 && std::fabs(startOf(c) + lenOf(c) - B) < kTol) c = with(c, "fo", N(0));
        }
        cl.push_back(relative(c, T.a));
      }
      p.cl = std::move(cl);
    }
  }
  for (size_t j = 0; j < mine.size(); ++j) { if (used[j]) was.push_back(mine[j]); else keep.push_back(untag(mine[j])); }
  T.comp = std::move(comp);
  clips = std::move(keep);
}

void build(Takes& T, std::vector<Value>& clips, const std::vector<Value>& was, const Tempo& m) {
  T = pr::takesFrom(pr::takesValue(T));  // as it will be read again
  for (size_t i = 0; i < T.comp.size(); ++i)
    for (Value& c : pieceClips(T, i, m)) {
      for (const Value& o : was)  // a clip that stays keeps its id (selection, open editor)
        if (std::fabs(startOf(o) - startOf(c)) < 1e-6 && num(o.get("ltPass")) == num(c.get("ltPass"))) c = with(c, "id", o.get("id"));
      clips.push_back(c);
    }
}

bool edit(song::Song& s, int ti, const std::string& set, const char* label, const std::function<bool(Takes&)>& f) {
  return s.editTrack(ti, label, [&](Value& t) {
    std::vector<Takes> sets = setsOf(t);
    for (size_t i = 0; i < sets.size(); ++i) {
      if (sets[i].id != set) continue;
      std::vector<Value> clips = items(t.get("clips")), was;
      sync(sets[i], clips, was, s.tempo);
      if (!f(sets[i])) return false;
      build(sets[i], clips, was, s.tempo);
      const bool on = lanesOn(t);
      if (sets[i].P.size() < 2) {  // one take left: an ordinary clip again
        for (Value& c : clips) if (text(c.get("ltTk")) == set) c = untag(c);
        sets.erase(sets.begin() + (long)i);
      }
      t = withSets(with(t, "clips", fm::makeArr(std::move(clips))), sets, on);
      return true;
    }
    return false;
  });
}
}  // namespace

std::vector<Takes> of(const song::Song& s, int ti) {
  std::vector<Takes> r;
  if (ti < 0 || ti >= (int)s.tracks.size()) return r;
  const Value t = s.trackValue(ti);
  r = setsOf(t);
  if (r.empty()) return r;
  const std::vector<Value> clips = items(t.get("clips"));
  for (Takes& T : r) T.a += moved(clips, T.id);
  return r;
}

bool stacks(const song::Song& s, int ti, double a, double b, bool notes) {
  if (ti < 0 || ti >= (int)s.tracks.size()) return false;
  for (const Value& c : items(s.trackValue(ti).get("clips"))) if (sounds(c, notes) && over(c, a, b)) return true;
  return false;
}

int add(song::Song& s, int ti, const std::vector<NewTake>& in, const char* label, const std::string& dropClip) {
  if (in.empty() || in[0].clips.empty()) return 0;
  const bool notes = isNotes(in[0].clips[0]);
  double A = 1e300, B = -1e300;
  for (auto& n : in) { A = std::min(A, n.a); B = std::max(B, n.b); }
  int count = 0;
  s.editTrack(ti, label, [&](Value& t) {
    std::vector<Value> clips = items(t.get("clips")), was;
    clips.erase(std::remove_if(clips.begin(), clips.end(), [&](const Value& c) { return !dropClip.empty() && text(c.get("id")) == dropClip; }), clips.end());
    std::vector<Takes> sets = setsOf(t);
    int at = -1;
    for (size_t i = 0; i < sets.size();) {
      const double a = sets[i].a + moved(clips, sets[i].id);
      const bool hit = a < B - kTol && a + sets[i].L > A + kTol && !sets[i].P[0].cl.empty() && isNotes(sets[i].P[0].cl[0]) == notes;
      if (hit && at < 0) at = (int)i;
      else if (hit) {  // a second set under this recording: its comp becomes ordinary clips, kept as one take below
        for (Value& c : clips) if (text(c.get("ltTk")) == sets[i].id) c = untag(c);
        sets.erase(sets.begin() + (long)i);
        continue;
      }
      ++i;
    }
    if (at >= 0) sync(sets[(size_t)at], clips, was, s.tempo);
    // older clips under the recording
    std::vector<Value> keep, under;
    for (const Value& c : clips) {
      if (!c.get("ltTk").isStr() && sounds(c, notes)) cut(c, A, B, under, keep, s.tempo); else keep.push_back(c);
    }
    if (at < 0 && under.empty() && in.size() == 1) {
      for (Value c : in[0].clips) {
        if (text(c.get("id")).empty()) c = with(c, "id", Value::str(fm::edits::newId()));
        if (text(c.get("name")).empty()) c = with(c, "name", t.get("name"));
        clips.push_back(c);
      }
      t = with(t, "clips", fm::makeArr(std::move(clips)));
      return true;
    }
    if (at < 0) {
      Takes n;
      n.id = fm::edits::newId();
      n.name = text(t.get("name"));
      n.a = A;
      n.L = B - A;
      sets.push_back(n);
      at = (int)sets.size() - 1;
    }
    Takes& T = sets[(size_t)at];
    const double a = std::min(T.a, A), d = T.a - a;  // the set grows to hold the recording
    T.L = std::max(T.a + T.L, B) - a;
    T.a = a;
    if (d > 0) {
      for (TakePass& p : T.P) { p.x0 += d; p.x1 += d; for (Value& c : p.cl) c = with(c, "start", N(r6(startOf(c) + d))); }
      for (TakeSeg& g : T.comp) { g.x0 += d; g.x1 += d; }
    }
    int k = 0;
    for (auto& p : T.P) k = std::max(k, p.k);
    if (!under.empty()) {
      TakePass p;
      p.k = ++k;
      p.x0 = 1e300; p.x1 = 0;
      for (const Value& c : under) {
        p.x0 = std::min(p.x0, std::max(0.0, startOf(c) - a));
        p.x1 = std::max(p.x1, startOf(c) + lenOf(c) - a);
        p.cl.push_back(relative(c, a));
      }
      T.P.push_back(p);
      pr::takesUse(T, p.k, p.x0, p.x1);
    }
    int play = 0;
    bool full = false;
    for (auto& n : in) {
      TakePass p;
      p.k = ++k;
      p.x0 = n.a - a; p.x1 = n.b - a;
      for (const Value& c : n.clips) p.cl.push_back(relative(c, a));
      T.P.push_back(p);
      const bool f = n.a <= A + 1e-6 && n.b >= B - 1e-6;
      if (f || !full) play = p.k;
      full |= f;
    }
    pr::takesUse(T, play, -1e9, 1e9);
    count = (int)T.P.size();
    build(T, keep, was, s.tempo);
    t = withSets(with(t, "clips", fm::makeArr(std::move(keep))), sets, true);
    return true;
  });
  return count;
}

int recorded(song::Song& s, int ti, const std::string& id, bool loop, double la, double lb, const char* label) {
  Value c = s.clipValue(id);
  if (!c.isObj()) return 0;
  const double a = startOf(c), b = a + lenOf(c), off = num(c.get("off"));
  if (!loop || !(lb > la) || a >= lb - kTol || b <= lb + 1e-6) {
    if (loop && b > lb && a < lb) return 0;
    double under = 0;  // only when it lies over something
    for (const Value& o : items(s.trackValue(ti).get("clips"))) if (text(o.get("id")) != id && sounds(o, false) && over(o, a, b)) under = 1;
    if (under == 0) return 0;
    return add(s, ti, {{a, b, {without(c, "name")}}}, label, id);
  }
  auto part = [&](double from, double x, double len) { return with(with(with(without(without(from > 0 ? without(c, "early") : c, "id"), "name"), "start", N(x)), "len", N(len)), "off", N(r6(off + from))); };
  // the recording runs at its own speed: counted in beats of the first tempo (the same as song beats without tempo changes)
  const Tempo& m = s.tempo;
  const double wa = m.line(a), wla = m.line(la), wlb = m.line(lb);
  std::vector<NewTake> in;
  for (const TakePass& p : pr::loopPasses(m.line(b) - wa, wlb - wla, wlb - wa)) {
    const double from = (wlb - wa) + (p.k - 1) * (wlb - wla) + p.x0;  // into the recording
    const double x0 = m.on() ? r6(m.unline(wla + p.x0)) : la + p.x0, x1 = m.on() ? r6(m.unline(wla + p.x1)) : la + p.x1;
    in.push_back({x0, x1, {part(from, x0, x1 - x0)}});
  }
  int n = 0;
  if (a < la - 1 / 64.0) {  // it started before the loop: that part is a recording of its own
    n = add(s, ti, {{a, la, {part(0, a, la - a)}}}, label, id);
    if (in.empty()) return n;
    return std::max(n, add(s, ti, in, label));
  }
  return in.empty() ? 0 : add(s, ti, in, label, id);
}

bool use(song::Song& s, int ti, const std::string& set, int k, double a, double b) {
  return edit(s, ti, set, "Use take", [&](Takes& T) {
    const std::vector<TakeSeg> before = T.comp;
    if (!pr::takesUse(T, k, a - T.a, b - T.a)) return false;
    bool same = before.size() == T.comp.size();
    for (size_t i = 0; same && i < before.size(); ++i) same = before[i].k == T.comp[i].k && std::fabs(before[i].x0 - T.comp[i].x0) < 1e-9 && std::fabs(before[i].x1 - T.comp[i].x1) < 1e-9;
    return !same;
  });
}

int step(song::Song& s, int ti, double a, double b, int d, int* of) {
  int no = 0;
  for (const Takes& T : takes::of(s, ti)) {
    const double lo = std::max(a, T.a) - T.a, hi = std::min(b, T.a + T.L) - T.a;
    if (hi - lo < kTol) continue;
    std::vector<int> ks;  // the lanes from top to bottom that have something here
    for (const TakePass& p : T.P) if (p.x0 < hi - kTol && p.x1 > lo + kTol) ks.push_back(p.k);
    std::sort(ks.rbegin(), ks.rend());
    if (ks.empty()) continue;
    std::map<int, double> plays;  // how much of it each take plays
    for (const TakeSeg& g : T.comp) if (const double n = std::min(hi, g.x1) - std::max(lo, g.x0); n > 0) plays[g.k] += n;
    int now = -1;
    for (const auto& [k, n] : plays) if (now < 0 || n > plays[now]) now = k;
    const auto it = std::find(ks.begin(), ks.end(), now);
    const int n = (int)ks.size();
    const int at = it == ks.end() ? (d > 0 ? 0 : n - 1) : ((int)(it - ks.begin()) + d % n + n) % n;
    use(s, ti, T.id, ks[(size_t)at], T.a + lo, T.a + hi);
    no = T.number(ks[(size_t)at]);
    if (of) *of = (int)T.P.size();
  }
  return no;
}

bool drop(song::Song& s, int ti, const std::string& set, int k) {
  return edit(s, ti, set, "Delete take", [&](Takes& T) {
    if (!T.pass(k)) return false;
    std::vector<TakeSeg> gaps;
    for (auto& g : T.comp) if (g.k == k) gaps.push_back(g);
    T.comp.erase(std::remove_if(T.comp.begin(), T.comp.end(), [k](const TakeSeg& g) { return g.k == k; }), T.comp.end());
    T.P.erase(std::remove_if(T.P.begin(), T.P.end(), [k](const TakePass& p) { return p.k == k; }), T.P.end());
    for (auto& g : gaps)
      for (auto& p : T.P) pr::takesUse(T, p.k, g.x0, g.x1);  // oldest first: the newest that has this place wins
    return true;
  });
}

bool flatten(song::Song& s, int ti) {
  return s.editTrack(ti, "Flatten takes", [&](Value& t) {
    if (setsOf(t).empty()) return false;
    std::vector<Value> cs = items(t.get("clips"));
    for (Value& c : cs) c = untag(c);
    t = withSets(with(t, "clips", fm::makeArr(std::move(cs))), {}, false);
    return true;
  });
}

bool shown(const song::Song& s, int ti) {
  if (ti < 0 || ti >= (int)s.tracks.size()) return false;
  for (auto& l : s.tracks[(size_t)ti].lanes) if (l.take >= 0) return true;
  return false;
}

bool show(song::Song& s, int ti, bool on) {
  return s.editTrack(ti, on ? "Show take lanes" : "Hide take lanes", [&](Value& t) {
    const std::vector<Takes> sets = setsOf(t);
    if (sets.empty() || lanesOn(t) == on) return false;
    t = lanesShown(t, sets, on);
    return true;
  });
}

}  // namespace fn::takes
