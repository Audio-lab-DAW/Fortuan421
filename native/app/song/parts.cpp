// Fortuan Native: the parts Live plays (Ilja, 25 Dec 2026; docs/native-ui/live-engine.md). A part is a section of the song. One
// with `side` stands beside the song: behind its end, on the same tracks and the same time line, so every tool of the arrangement
// works on it. Normal Play and every export know nothing of it (withoutSides); only while Live is on the engine has it too.
// Song::sideFrom is where they begin: a clip, a dot or a marker from there on belongs to them.
#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>

#include "../../engine/core/rand_range.h"
#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/arrange_time.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
Value Str(std::string_view s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, K(k)) : o; }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) {
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) { std::string o; fm::json::writeNumber(o, v.num()); return o; }
  return "";
}
std::vector<Value> items(const Value& a) {
  std::vector<Value> r;
  for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i));
  return r;
}
fm::Path rootKey(const char* k) { return {Seg::key(K(k))}; }
fm::Path clipsP(size_t t) { return {Seg::key(K("tracks")), Seg::idx((uint32_t)t), Seg::key(K("clips"))}; }
double r6(double v) { return std::round(v * 1e6) / 1e6; }
std::string rid() { return fm::edits::newId(); }
std::string colour(size_t i) {
  const SkColor c = sectionColors()[i % sectionColors().size()];
  char t[16];
  std::snprintf(t, sizeof t, "#%02x%02x%02x", SkColorGetR(c), SkColorGetG(c), SkColorGetB(c));
  return t;
}
using fm::scene::truthy;

constexpr double kGapSong = 2, kGapSide = 1;  // bars before the first part beside the song, and between two of them
constexpr double kNone = Song::kNoSide;
double sidesAt(const Value& root) {
  const Value L = root.get("sections");
  double r = kNone;
  for (size_t i = 0; i < L.size(); ++i) if (truthy(L.at(i).get("side"))) r = std::min(r, num(L.at(i).get("start")));
  return r;
}
// the end of what starts before `from` (the song's own), or of everything
double endOf(const Value& root, double from) {
  double e = 0;
  const Value T = root.get("tracks"), Q = root.get("sections");
  auto look = [&](const Value& x) { if (const double s = num(x.get("start")); s < from - 1e-6) e = std::max(e, s + num(x.get("len"), 4)); };
  for (size_t i = 0; i < T.size(); ++i) { const Value C = T.at(i).get("clips"); for (size_t j = 0; j < C.size(); ++j) look(C.at(j)); }
  for (size_t i = 0; i < Q.size(); ++i) if (!truthy(Q.at(i).get("side")) || from >= kNone) look(Q.at(i));
  return e;
}
}  // namespace

Value Song::withoutSides(const Value& root) {
  const double from = sidesAt(root);
  if (from >= kNone) return root;
  const Value T = root.get("tracks");
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    std::vector<Value> keep;
    for (size_t j = 0; j < C.size(); ++j) if (num(C.at(j).get("start")) < from - 1e-6) keep.push_back(C.at(j));
    out.push_back(keep.size() == C.size() ? T.at(i) : with(T.at(i), "clips", fm::makeArr(std::move(keep))));
  }
  return with(root, "tracks", fm::makeArr(std::move(out)));
}

// ------------------------------------------------------------------------------------------------ the song grows

// Before every step (not while something is dragged: then at its end, settleNow). A section put behind the first part beside the
// song is one of them; and when the song has grown into them, all of them move on by whole bars, with everything that lies there
void Song::settleParts(fm::Tx& t, bool all) const {
  if (fPartsRest || fLive) return;
  const Value R = t.root(), &W = value();
  if (!all && R.get("tracks").sameNode(W.get("tracks")) && R.get("sections").sameNode(W.get("sections"))) return;
  const double from = sidesAt(R);
  if (from >= kNone) return;
  std::vector<Value> L = items(R.get("sections"));
  bool any = false;
  for (Value& s : L)
    if (!truthy(s.get("side")) && num(s.get("start")) >= from - 1e-6) { s = with(s, "side", Value::boolean(true)); any = true; }
  const double end = endOf(any ? with(R, "sections", fm::makeArr(std::vector<Value>(L))) : R, from);
  double d = 0;
  if (end > from + 1e-6) {
    const double bar = std::max(0.25, sigs.pos(from).len);
    d = std::ceil((sigs.barEnd(end) - from) / bar - 1e-6) * bar + kGapSong * bar;
  }
  if (!any && d <= 0) return;
  auto later = [&](const Value& x, const char* k) { const double b = num(x.get(k)); return b >= from - 1e-6 ? with(x, k, N(r6(b + d))) : x; };
  for (Value& s : L) if (d > 0) s = later(s, "start");
  t.set(rootKey("sections"), fm::makeArr(std::move(L)));
  if (d <= 0) return;
  auto list = [&](const fm::Path& p, const Value& in, const char* k) {
    std::vector<Value> out;
    bool ch = false;
    for (size_t i = 0; i < in.size(); ++i) { out.push_back(later(in.at(i), k)); ch = ch || !out.back().sameNode(in.at(i)); }
    if (ch) t.set(p, fm::makeArr(std::move(out)));
  };
  const Value T = R.get("tracks");
  const std::vector<TimeSeg> segs{{0, from, 0}, {from, kSongEnd, from + d}};
  for (size_t i = 0; i < T.size(); ++i) {
    list(clipsP(i), T.at(i).get("clips"), "start");
    if (const Value z = T.at(i).get("frz"); z.isObj()) list({Seg::key(K("tracks")), Seg::idx((uint32_t)i), Seg::key(K("frz")), Seg::key(K("clips"))}, z.get("clips"), "start");
    if (const Value tk = T.at(i).get("tk"); tk.isObj() && tk.get("a").isNum() && num(tk.get("a")) >= from - 1e-6)
      t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)i), Seg::key(K("tk"))}, later(tk, "a"));
    if (const Value tv = relayVersions(T.at(i), segs); tv.isObj()) t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)i), Seg::key(K("tv"))}, tv);
  }
  list(rootKey("markers"), R.get("markers"), "b");
  if (const Value L = relayKept(R.get("loops"), segs); L.isArr()) t.set(rootKey("loops"), L);
  list(rootKey("chords"), R.get("chords"), "b");
  list(rootKey("tempo"), R.get("tempo"), "b");
  list(rootKey("sigs"), R.get("sigs"), "b");
  const Value PA = R.get("pauto");
  if (const fm::ObjRep* o = PA.obj()) {
    Value np = PA;
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::vector<Pt> p = pointsOf(o->valAt(i));
      bool ch = false;
      for (Pt& x : p) if (x.b >= from - 1e-6) { x.b = r6(x.b + d); ch = true; }
      if (ch) np = fm::objWith(np, o->keyAt(i), pointsValue(p));
    }
    if (!np.sameNode(PA)) t.set(rootKey("pauto"), np);
  }
}

std::vector<Value> Song::cutAtSides(const Value& clip) const {
  std::vector<double> cuts;
  for (const Section& s : sections) if (s.side) cuts.push_back(s.start);
  std::sort(cuts.begin(), cuts.end());
  std::vector<Value> r;
  Value c = clip;
  for (double b : cuts) {
    const double at = b - num(c.get("start"));
    if (at <= 0.01 || at >= num(c.get("len"), 4) - 0.01) continue;
    Value l, rest;
    cutClipBy(c, at, l, rest, tempo);
    r.push_back(l);
    c = rest;
  }
  r.push_back(c);
  return r;
}

// the end of a drag: what settleParts would have done after each of its steps, once and in the same undo step
void Song::settleNow() {
  fm::Tx t = fStore.amend();
  settleParts(t, true);
  t.commit();
}

// ------------------------------------------------------------------------------------------------ what plays

// A lane's dots with an edge where the song ends and at the start of every part beside it: no line runs from one into the next.
// What has no dot of its own plays the knob's value `base`. rnd (random ranges, one entry a dot) stays in step
std::vector<Pt> Song::partEdges(const std::vector<Pt>& pts, std::vector<al::RandPt>& rnd, double base) const {
  std::vector<double> cuts;
  for (const Section& s : sections) if (s.side) cuts.push_back(s.start);
  return partEdgesAt(pts, rnd, base, std::move(cuts));
}
std::vector<Pt> partEdgesAt(const std::vector<Pt>& pts, std::vector<al::RandPt>& rnd, double base, std::vector<double> cuts) {
  if (pts.empty()) return pts;
  std::sort(cuts.begin(), cuts.end());
  std::vector<Pt> r;
  std::vector<al::RandPt> w;
  const bool rn = rnd.size() == pts.size();
  auto put = [&](const Pt& p, const al::RandPt& x) { r.push_back(p); w.push_back(x); };
  auto plain = [&](double b, double v) { Pt p; p.b = b; p.v = v; put(p, {}); };
  size_t i = 0;
  for (size_t k = 0; k <= cuts.size(); ++k) {
    const double a = k ? cuts[k - 1] : 0, z = k < cuts.size() ? cuts[k] : kNone;
    if (k && !r.empty()) { Pt h = r.back(); h.b = a; h.c = 0; h.s.clear(); put(h, w.back()); }  // the one before holds up to here
    const size_t first = i;
    while (i < pts.size() && pts[i].b < z - 1e-6) ++i;
    if (first == i) plain(a, base);
    else if (pts[first].b > a + 1e-6) { Pt h = pts[first]; h.b = a; h.c = 0; h.s.clear(); put(h, rn ? rnd[first] : al::RandPt{}); }
    for (size_t j = first; j < i; ++j) put(pts[j], rn ? rnd[j] : al::RandPt{});
  }
  if (rn) rnd = std::move(w);
  return r;
}

// ------------------------------------------------------------------------------------------------ the parts

int Song::partById(const std::string& id) const {
  if (!id.empty()) for (size_t i = 0; i < sections.size(); ++i) if (sections[i].id == id) return (int)i;
  return -1;
}

std::vector<int> Song::partOrder() const {
  std::vector<int> r(sections.size());
  std::iota(r.begin(), r.end(), 0);
  std::stable_sort(r.begin(), r.end(), [this](int a, int b) { return sections[(size_t)a].start < sections[(size_t)b].start - 1e-9; });
  return r;
}

double Song::sidePlace(const Value& root) const {
  const double from = sidesAt(root), end = endOf(root, kNone);
  const double at = sigs.barEnd(end);
  return at + (from < kNone ? kGapSide : kGapSong) * sigs.pos(at).len;
}

int Song::addSidePart(const std::string& name, double len, SkColor color) {
  fm::Tx t = tx("New part", false);
  std::vector<Value> L = items(t.root().get("sections"));
  char c[16];
  std::snprintf(c, sizeof c, "#%02x%02x%02x", SkColorGetR(color), SkColorGetG(color), SkColorGetB(color));
  Value s = with(fm::edits::section(name, r6(sidePlace(t.root())), std::max(0.25, len), color ? std::string(c) : colour(L.size())), "side", Value::boolean(true));
  const std::string id = text(s.get("id"));
  L.push_back(std::move(s));
  t.set(rootKey("sections"), fm::makeArr(std::move(L)));
  return t.commit() ? partById(id) : -1;
}

int Song::copyBeside(int i, const std::string& name) {
  if (i < 0 || i >= (int)sections.size()) return -1;
  const Section s = sections[(size_t)i];
  const double to = sidePlace(value());
  fPartsRest = true;
  std::string id;
  if (relayTime(blockSegs(s.start, s.start + s.len, to, true), "Copy a part beside the song")) {
    fm::Tx t = fStore.amend();
    std::vector<Value> L;
    for (const Value& v : items(t.root().get("sections"))) {
      if (num(v.get("start")) < to - 1e-6) { L.push_back(v); continue; }
      if (!id.empty() || std::fabs(num(v.get("len")) - s.len) > 1e-3 || text(v.get("name")) != s.name) continue;  // others that lay over it
      id = rid();
      L.push_back(with(with(with(v, "id", Str(id)), "side", Value::boolean(true)), "name", Str(name.empty() ? s.name : name)));
    }
    t.set(rootKey("sections"), fm::makeArr(std::move(L)));
    t.commit();
  }
  fPartsRest = false;
  return partById(id);
}

bool Song::sideIntoSong(int i, double at) {
  if (i < 0 || i >= (int)sections.size() || !sections[(size_t)i].side) return false;
  const Section s = sections[(size_t)i];
  at = std::clamp(at, 0.0, sigs.barEnd(endOf(value(), sideFrom)));
  fPartsRest = true;
  const bool ok = relayTime(blockSegs(s.start, s.start + s.len, at, false), "Part into the song");
  if (ok) {
    fm::Tx t = fStore.amend();
    std::vector<Value> L = items(t.root().get("sections"));
    for (Value& v : L) if (text(v.get("id")) == s.id) v = without(v, "side");
    t.set(rootKey("sections"), fm::makeArr(std::move(L)));
    t.commit();
  }
  fPartsRest = false;
  if (ok) settleNow();
  return ok;
}

bool Song::removePart(int i) {
  if (i < 0 || i >= (int)sections.size()) return false;
  if (!sections[(size_t)i].side) return removeSection(i);
  const double a = sections[(size_t)i].start;
  double z = kNone;  // up to the next part beside the song: what lies in the gap goes too
  for (const Section& s : sections) if (s.start > a + 1e-6) z = std::min(z, s.start);
  fm::Tx t = tx("Remove part", false);
  const Value R = t.root(), T = R.get("tracks");
  auto in = [&](double b) { return b >= a - 1e-6 && b < z - 1e-6; };
  std::vector<Value> L = items(R.get("sections"));
  L.erase(L.begin() + i);
  t.set(rootKey("sections"), fm::makeArr(std::move(L)));
  for (size_t k = 0; k < T.size(); ++k) {
    const std::vector<Value> C = items(T.at(k).get("clips"));
    std::vector<Value> keep;
    for (const Value& c : C) if (!in(num(c.get("start")))) keep.push_back(c);
    if (keep.size() != C.size()) t.set(clipsP(k), fm::makeArr(std::move(keep)));
  }
  Value np = R.get("pauto");
  if (const fm::ObjRep* o = R.get("pauto").obj())
    for (uint32_t k = 0; k < o->size(); ++k) {
      std::vector<Pt> p = pointsOf(o->valAt(k));
      const size_t n = p.size();
      p.erase(std::remove_if(p.begin(), p.end(), [&](const Pt& x) { return in(x.b); }), p.end());
      if (p.size() != n) np = fm::objWith(np, o->keyAt(k), pointsValue(p));
    }
  if (!np.sameNode(R.get("pauto"))) t.set(rootKey("pauto"), np);
  return t.commit();
}

Value Song::partValue(int i, const char* key) const {
  return i >= 0 && i < (int)sections.size() ? value().get("sections").at((size_t)i).get(key) : Value();
}

bool Song::setPartValue(int i, const char* key, Value v, const char* label, bool live) {
  fm::Tx t = tx(label, live);
  std::vector<Value> L = items(t.root().get("sections"));
  if (i < 0 || i >= (int)L.size()) return false;
  L[(size_t)i] = v.isNull() ? without(L[(size_t)i], key) : with(L[(size_t)i], key, std::move(v));
  t.set(rootKey("sections"), fm::makeArr(std::move(L)));
  return done(t, live);
}

bool Song::setPartRule(int i, int times, bool thenStop) {
  times = std::clamp(times, 0, 999);
  Value r;
  if (times) {
    r = with(fm::emptyObj(), "n", N(times));
    if (thenStop) r = with(r, "stop", Value::boolean(true));
  }
  return setPartValue(i, "play", r, "How often a part plays");
}
bool Song::setPartLength(int i, double beats) {
  if (i < 0 || i >= (int)sections.size() || !(beats > 0)) return false;
  const Section s = sections[(size_t)i];
  if (std::fabs(beats - s.len) < 1e-6) return false;
  const double end = s.start + s.len;
  int next = -1;  // the part behind it, of the same kind
  for (int k = 0; k < (int)sections.size(); ++k)
    if (k != i && sections[(size_t)k].side == s.side && sections[(size_t)k].start >= end - 1e-6 && (next < 0 || sections[(size_t)k].start < sections[(size_t)next].start)) next = k;
  if (!s.side) {
    std::vector<SectionEdit> ed;
    double z = s.start + beats;
    if (next >= 0) {
      const Section& n = sections[(size_t)next];
      const double nz = n.start + n.len;
      z = std::min(z, nz - 1);
      const double at = std::fabs(n.start - end) < 1e-6 ? z : std::max(z, n.start);
      if (at != n.start) ed.push_back({next, at, nz - at});
    }
    ed.push_back({i, -1, z - s.start});
    return setSections(ed, "Part length");
  }
  bool moved = false;
  if (next >= 0) {
    const double room = sigs.pos(end).len * kGapSide, need = s.start + beats + room - sections[(size_t)next].start;
    if (need > 1e-6) moved = editTime(0, end, end + need);
  }
  if (moved) amendNext();
  return setSections({{i, -1, beats}}, "Part length") || moved;
}
bool Song::setPartGlide(int i, double beats) { return setPartValue(i, "glide", beats > 0 ? N(r6(beats)) : Value(), "Glide into a part"); }

void Song::nameParts() {
  std::vector<Value> L = items(value().get("sections"));
  bool any = false;
  std::set<std::string> seen;
  for (Value& s : L) if (const std::string id = text(s.get("id")); id.empty() || !seen.insert(id).second) { s = with(s, "id", Str(rid())); any = true; }
  if (any) restate(with(value(), "sections", fm::makeArr(std::move(L))));
}

std::string Song::liveWhen() const {
  const std::string w = text(value().get("lv").get("when"));
  return w == "beat" || w == "end" || w == "now" ? w : "bar";
}
void Song::setLiveWhen(const std::string& when) {
  if (when == liveWhen()) return;
  Value lv = value().get("lv");
  if (!lv.isObj()) lv = fm::emptyObj();
  restate(with(value(), "lv", with(lv, "when", Str(when))));
  fViewDirty = true;
  ++otherEdits;
}

// ------------------------------------------------------------------------------------------------ scenes, Live pages and docked loops

int Song::partsFromOld() {
  if (truthy(value().get("lv").get("old"))) return 0;
  Value R = songView(value());
  const Value SL = R.get("ses").get("sl"), T = R.get("tracks"), P = R.get("live").get("pg");
  std::vector<std::vector<Value>> cl(T.size());
  for (size_t i = 0; i < T.size(); ++i) cl[i] = items(T.at(i).get("clips"));
  std::vector<Value> secs = items(R.get("sections"));
  int n = 0;
  auto part = [&](const std::string& name, double len, auto fill, Value rule) {  // fill(track, start) puts its clips there
    const double at = sidePlace(R), bar = sigs.pos(at).len;
    len = std::max(1.0, std::ceil(len / bar - 1e-6)) * bar;
    for (size_t i = 0; i < T.size(); ++i) fill(i, at, len);
    Value s = with(fm::edits::section(name, r6(at), r6(len), colour(secs.size())), "side", Value::boolean(true));
    if (!rule.isNull()) s = with(s, "play", rule);
    secs.push_back(std::move(s));
    std::vector<Value> tr;
    for (size_t i = 0; i < T.size(); ++i) tr.push_back(cl[i].empty() ? T.at(i) : with(T.at(i), "clips", fm::makeArr(std::vector<Value>(cl[i]))));
    R = with(with(R, "tracks", fm::makeArr(std::move(tr))), "sections", fm::makeArr(std::vector<Value>(secs)));
    ++n;
  };
  auto song = [](Value c) {  // as a clip of the song: no launch options, an id of its own
    for (const char* k : {"pm", "lg", "q", "fa", "link", "rg", "rgL", "rgO"}) c = without(c, k);
    return with(c, "id", Str("c" + rid()));
  };
  const double bar0 = std::max(0.25, sigs.pos(sidePlace(R)).len);
  auto scene = [&](const SesScene& sc, bool dock) {
    std::vector<Value> slot(T.size());
    std::string only;
    Value rule;
    double L = 0;
    int together = 1;
    bool even = true;
    int have = 0;
    for (size_t i = 0; i < T.size(); ++i) {
      const Value c = SL.get(text(T.at(i).get("id")).c_str()).get(sc.id.c_str());
      if (!c.isObj()) continue;
      slot[i] = c;
      ++have;
      only = text(c.get("name"));
      const double len = std::max(1 / 16.0, num(c.get("len"), 4)), bars = len / bar0;
      L = std::max(L, len);
      const int b = (int)std::lround(std::min(bars, 1e6));
      if (b >= 1 && std::fabs(bars - b) < 1e-6) together = std::min(1000, std::lcm(together, b));
      else even = even && std::fabs(1 / bars - std::round(1 / bars)) < 1e-6;  // half a bar goes into every bar
      const Value fa = c.get("fa");
      const std::string then = text(fa.get("a"));
      if (rule.isNull() && (then == "next" || then == "stop") && num(fa.get("p"), 100) >= 100) {
        rule = with(fm::emptyObj(), "n", N(std::clamp(num(fa.get("n"), 1), 1.0, 64.0)));
        if (then == "stop") rule = with(rule, "stop", Value::boolean(true));
      }
    }
    if (!have) return;
    // 3 bars against 4: twelve bars, then every loop ends together; loops that never meet are cut at the longest one's end
    if (even && together <= 32) L = std::max(L, (double)together * bar0);
    if (!rule.isNull() && L > 0) {  // its loops were counted, not the part
      double own = L;
      for (const Value& c : slot) if (c.isObj()) { own = std::max(1 / 16.0, num(c.get("len"), 4)); break; }
      rule = with(rule, "n", N(std::max(1.0, std::round(num(rule.get("n")) * own / L))));
    }
    part(dock && have == 1 && !only.empty() ? only : sc.name.empty() ? "Part" : sc.name, L, [&](size_t i, double at, double len) {
      if (!slot[i].isObj()) return;
      const double l = std::max(1 / 16.0, num(slot[i].get("len"), 4));
      const int reps = std::min(4096, std::max(1, (int)std::ceil(len / l - 1e-6)));
      const std::string rg = reps > 1 && !slot[i].get("envLoop").isObj() ? rid() : "";
      for (int q = 0; q < reps; ++q) {
        Value c = with(song(bakeLoopEnv(slot[i], q * l)), "start", N(r6(at + q * l)));
        if (const double left = len - q * l; left < l - 1e-6) { Value rest, whole = with(c, "len", N(l)); cutClipBy(whole, left, c, rest, tempo); }
        if (!rg.empty()) c = with(with(c, "rg", Str(rg)), "rgL", N(l));
        cl[i].push_back(c);
      }
    }, rule);
  };
  for (const SesScene& sc : ses.scenes) if (!Session::isDock(sc)) scene(sc, false);
  const double pageBar = std::clamp(num(R.get("sigN"), 4), 1.0, 64.0) * 4 / std::clamp(num(R.get("sigD"), 4), 1.0, 64.0);
  for (size_t p = 0; p < P.size(); ++p) {
    const Value page = P.at(p), rows = page.get("t");
    bool some = false;
    for (size_t i = 0; i < T.size(); ++i) some = some || rows.get(text(T.at(i).get("id")).c_str()).size() > 0;
    if (!some) continue;
    const std::string name = text(page.get("n"));
    const double end = std::clamp(num(page.get("bars"), 8), 1.0, 64.0) * pageBar;
    part(name.empty() ? "Live " + text(page.get("id")) : name, end, [&](size_t i, double at, double) {
      for (const Value& c0 : items(rows.get(text(T.at(i).get("id")).c_str()))) {
        const double s = num(c0.get("start")), l = num(c0.get("len"), 4);
        if (s >= end - 1e-6) continue;
        Value c = c0;
        if (s + l > end + 1e-6) { Value rest; cutClipBy(c0, end - s, c, rest, tempo); }
        cl[i].push_back(with(song(c), "start", N(r6(at + s))));
      }
    }, Value());
  }
  for (const SesScene& sc : ses.scenes) if (Session::isDock(sc)) scene(sc, true);
  Value lv = R.get("lv");
  R = with(R, "lv", with(lv.isObj() ? lv : fm::emptyObj(), "old", N(1)));
  if (n) restate(R);
  return n;
}

}  // namespace fn::song
