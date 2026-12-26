// Fortuan Native: loops kept by name (Ilja's pick LN3, 26 Dec 2026). S.loops = [{id, name, a, b}] in beats, by their start, beside
// S.markers. They are places in the song: every edit that moves time takes them along (song/arrange_time.cpp), and they lie
// across the sections as they like. The loop that plays (S.loopRange) knows nothing of them.
#include <algorithm>
#include <cmath>

#include "edits.h"
#include "scene.h"
#include "song/arrange_time.h"
#include "song/song.h"

namespace fn::song {
using fm::Value;

namespace {
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }
Value beat(double b) { return Value::num(std::round(b * 1e6) / 1e6); }
Value moved(const Value& l, double a, double b) { return with(with(l, "a", beat(a)), "b", beat(b)); }
Value anew(const Value& l) { return with(l, "id", Value::str(fm::edits::newId())); }
std::vector<Value> items(const Value& a) {
  std::vector<Value> r;
  for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i));
  return r;
}
Value inOrder(std::vector<Value> L) {
  std::stable_sort(L.begin(), L.end(), [](const Value& x, const Value& y) { return num(x.get("a")) < num(y.get("a")); });
  return fm::makeArr(std::move(L));
}
fm::Path rootKey(const char* k) { return {fm::Seg::key(fm::key(k))}; }
constexpr double kEps = 1e-6;
}  // namespace

// ---- time that moves

Value relayKept(const Value& loops, const std::vector<TimeSeg>& segs) {
  if (!loops.isArr() || !loops.size()) return {};
  struct P { double at, len, sa, sb; };
  std::vector<Value> out;
  for (const Value& l : items(loops)) {
    const double a = num(l.get("a")), b = num(l.get("b"));
    std::vector<P> ps;
    for (const TimeSeg& g : segs) {
      const double lo = std::max(a, g.a), hi = std::min(b, g.b);
      if (g.copy) {
        if (hi - lo >= b - a - kEps && b > a) out.push_back(anew(moved(l, g.to + a - g.a, g.to + b - g.a)));
      } else if (hi - lo > 0.01 || (b > a && hi - lo >= b - a - kEps)) ps.push_back({g.to + lo - g.a, hi - lo, lo, hi});
    }
    if (ps.empty()) continue;  // its time was deleted
    std::sort(ps.begin(), ps.end(), [](const P& x, const P& y) { return x.at < y.at; });
    std::vector<P> one;
    for (const P& p : ps) {
      // what followed on follows on again (time opened between them is inside the loop), and pieces that touch are one range
      if (!one.empty() && (std::fabs(one.back().sb - p.sa) < kEps || std::fabs(one.back().at + one.back().len - p.at) < kEps)) {
        one.back().len = p.at + p.len - one.back().at;
        one.back().sb = p.sb;
      } else one.push_back(p);
    }
    const P& big = *std::max_element(one.begin(), one.end(), [](const P& x, const P& y) { return x.len < y.len - kEps; });
    out.push_back(moved(l, big.at, big.at + big.len));
  }
  return inOrder(std::move(out));
}

std::vector<Value> keptIn(const Value& loops, double a, double b) {
  std::vector<Value> r;
  for (const Value& l : items(loops))
    if (const double x = num(l.get("a")), y = num(l.get("b")); x >= a - kEps && y <= b + kEps && y > x) r.push_back(moved(l, x - a, y - a));
  return r;
}

Value withKept(const Value& loops, const std::vector<Value>& more, double at) {
  std::vector<Value> L = items(loops);
  for (const Value& l : more) L.push_back(anew(moved(l, at + num(l.get("a")), at + num(l.get("b")))));
  return inOrder(std::move(L));
}

// ---- the song's own

void Song::readKeptLoops() {
  loops.clear();
  for (const Value& l : items(value().get("loops"))) {
    KeptLoop k{text(l.get("id")), text(l.get("name")), std::max(0.0, num(l.get("a"))), num(l.get("b"))};
    if (k.b > k.a && !k.id.empty()) loops.push_back(std::move(k));
  }
}

int Song::loopKept(double a, double b) const {
  for (size_t i = 0; i < loops.size(); ++i) if (std::fabs(loops[i].a - a) < kEps && std::fabs(loops[i].b - b) < kEps) return (int)i;
  return -1;
}

int Song::loopById(const std::string& id) const {
  for (size_t i = 0; i < loops.size(); ++i) if (loops[i].id == id) return (int)i;
  return -1;
}

std::string Song::nextLoopName() const {
  for (size_t n = loops.size() + 1;; ++n) {
    const std::string name = "Loop " + std::to_string(n);
    if (std::none_of(loops.begin(), loops.end(), [&](const KeptLoop& k) { return k.name == name; })) return name;
  }
}

std::string Song::addLoop(const std::string& name, double a, double b) {
  a = std::max(0.0, a);
  if (!(b > a)) return "";
  fm::Tx t = tx("Keep loop", false);
  const std::string id = fm::edits::newId();
  fm::ObjBuilder o;
  o.set(fm::key("id"), Value::str(id));
  o.set(fm::key("name"), Value::str(name.empty() ? nextLoopName() : name));
  o.set(fm::key("a"), beat(a));
  o.set(fm::key("b"), beat(b));
  std::vector<Value> L = items(t.root().get("loops"));
  L.push_back(o.build());
  t.set(rootKey("loops"), inOrder(std::move(L)));
  return t.commit() ? id : "";
}

bool Song::setKeptLoop(const std::string& id, const std::string& name, double a, double b) {
  fm::Tx t = tx(b > a ? "Move kept loop" : "Rename loop", false);
  std::vector<Value> L = items(t.root().get("loops"));
  for (Value& l : L) {
    if (text(l.get("id")) != id) continue;
    const Value was = l;
    if (!name.empty() && name != text(l.get("name"))) l = with(l, "name", Value::str(name));
    if (b > a) l = moved(l, std::max(0.0, a), b);
    if (l.sameNode(was)) return false;
    t.set(rootKey("loops"), inOrder(std::move(L)));
    return t.commit();
  }
  return false;
}

bool Song::removeLoop(const std::string& id) {
  fm::Tx t = tx("Remove loop", false);
  std::vector<Value> L = items(t.root().get("loops"));
  const size_t n = L.size();
  L.erase(std::remove_if(L.begin(), L.end(), [&](const Value& l) { return text(l.get("id")) == id; }), L.end());
  if (L.size() == n) return false;
  t.set(rootKey("loops"), fm::makeArr(std::move(L)));
  return t.commit();
}

int Song::sectionFromLoop(const std::string& id) {
  const int k = loopById(id);
  if (k < 0) return -1;
  const KeptLoop l = loops[(size_t)k];
  fm::Tx t = tx("Section from loop", false);
  std::vector<Value> L;
  for (const Value& s : items(t.root().get("sections"))) {
    const double a = num(s.get("start")), b = a + num(s.get("len"), 4);
    const Value side = s.get("side");
    if (b <= l.a + kEps || a >= l.b - kEps || fm::scene::truthy(side)) { L.push_back(s); continue; }  // a part beside the song stays
    const bool before = l.a - a > 0.01;
    if (before) L.push_back(with(s, "len", beat(l.a - a)));
    if (b - l.b > 0.01) {
      const Value r = with(with(s, "start", beat(l.b)), "len", beat(b - l.b));
      L.push_back(before ? anew(r) : r);
    }
  }
  const SkColor c = sectionColors()[sections.size() % sectionColors().size()];
  char hex[16];
  std::snprintf(hex, sizeof hex, "#%02x%02x%02x", SkColorGetR(c), SkColorGetG(c), SkColorGetB(c));
  const auto at = std::upper_bound(L.begin(), L.end(), l.a, [](double x, const Value& s) { return x < num(s.get("start")); });
  const int i = (int)(at - L.begin());
  L.insert(at, fm::edits::section(l.name, l.a, l.b - l.a, hex));
  t.set(rootKey("sections"), fm::makeArr(std::move(L)));
  return t.commit() ? i : -1;
}

}  // namespace fn::song
