// Fortuan Native: one amount for all selected clips (24 Dec 2026, number 2 of the advanced gestures). A drag on one clip's edge,
// fade, bend or gain changes the others by the same amount. Every step works from the clips as they were at the press, so a clip
// that reached its limit is back in step when the hand comes back.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "edits.h"
#include "scene.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
double num(const Value& v, double d = 0) { return v.isNum() ? v.num() : d; }
Value N(double v) { return Value::num(std::round(v * 1e6) / 1e6); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, fm::key(k)) : o; }
bool isMidi(const Value& c) { return c.get("notes").isArr(); }
fm::Path clipP(int t, int c) { return {Seg::key(fm::key("tracks")), Seg::idx((uint32_t)t), Seg::key(fm::key("clips")), Seg::idx((uint32_t)c)}; }
}  // namespace

bool Song::openGroup(const std::vector<std::string>& ids, const std::string& pressed, Group& g) const {
  g = Group();
  std::set<int> seen;
  for (const std::string& id : freeOf(ids)) {
    int a, b;
    if (g.bodies.count(id) || !findClip(id, a, b)) continue;
    const Clip& c = tracks[(size_t)a].clips[(size_t)b];
    if (c.chain < 0) {
      g.was.push_back({id, value().get("tracks").at((size_t)a).get("clips").at((size_t)b)});
      g.in.insert(id);
      g.out.insert(id);
      g.bodies.insert(id);
      continue;
    }
    if (!seen.insert(c.chain).second) continue;
    Group::Chain q;
    if (!openRepeats(id, q.from)) continue;
    q.now = q.from;
    const bool here = std::find(q.from.ids.begin(), q.from.ids.end(), pressed) != q.from.ids.end();
    g.in.insert(here ? pressed : q.from.ids.front());  // the pressed repeat is the one that shows the fade in the hand
    g.out.insert(here ? pressed : q.from.ids.back());
    g.bodies.insert(q.from.ids.begin(), q.from.ids.end());
    g.chains.push_back(std::move(q));
  }
  // the fades and the gain of repeats start from what each of them has
  for (const Group::Chain& q : g.chains)
    for (const std::string& id : q.from.ids) if (int a, b; findClip(id, a, b)) g.reps.push_back({id, value().get("tracks").at((size_t)a).get("clips").at((size_t)b)});
  return g.size() > 1;
}

bool Song::eachWas(const Group& g, const std::set<std::string>* who, const char* label, bool live, const std::function<Value(const Value&)>& f) {
  fm::Tx t = tx(label, live);
  bool any = false;
  for (const auto* list : {&g.was, &g.reps}) {
    if (!who && list == &g.reps) break;
    for (const auto& [id, c] : *list) {
      int a, b;
      if ((who && !who->count(id)) || !findClip(id, a, b)) continue;
      t.set(clipP(a, b), f(c));
      any = true;
    }
  }
  return any && done(t, live);
}

bool Song::groupEdges(Group& g, double d, bool left, bool live) {
  bool any = eachWas(g, nullptr, "Resize clips", live, [&](const Value& c) {
    const double s = num(c.get("start")), l = num(c.get("len"), 4);
    const double by = left ? std::clamp(d, -s, std::max(0.0, l - 1 / 16.0)) : std::max(d, std::min(0.0, 1 / 16.0 - l));
    return edged(c, left ? s + by : s, left ? l - by : l + by, left);
  });
  for (Group::Chain& q : g.chains) {
    const double n = (q.from.b - q.from.a) / q.from.l;  // how many repeats: stays
    any = resizeRepeats(q.from, q.now, std::max(1 / 16.0, q.from.l + (left ? -d : d) / n), left, live) || any;
  }
  return any;
}

bool Song::groupFades(const Group& g, double d, bool in, bool live) {
  return eachWas(g, in ? &g.in : &g.out, "Fades", live, [&](const Value& c) {
    if (isMidi(c)) return c;
    const double len = num(c.get("len"), 4), other = num(c.get(in ? "fo" : "fi")), was = num(c.get(in ? "fi" : "fo"));
    return with(c, in ? "fi" : "fo", N(std::clamp(was + d, 0.0, std::max(was, len - other))));
  });
}

bool Song::groupCurve(const Group& g, double d, bool in, bool live) {
  return eachWas(g, in ? &g.in : &g.out, "Fade curves", live, [&](const Value& c) {
    if (isMidi(c) || num(c.get(in ? "fi" : "fo")) <= 0) return c;
    double v = std::clamp(num(c.get(in ? "fic" : "foc")) + d, -1.0, 1.0);
    if (std::fabs(v) < 0.06) v = 0;  // straight again, as for one clip
    return with(without(c, in ? "fis" : "fos"), in ? "fic" : "foc", N(std::round(v * 100) / 100));
  });
}

bool Song::groupGain(const Group& g, double d, bool live) {
  return eachWas(g, &g.bodies, "Clip gain", live, [&](const Value& c) {
    if (isMidi(c)) return c;
    const double was = num(c.get("gain"));
    return with(c, "gain", N(std::round(std::clamp(was + d, std::min(was, -24.0), std::max(was, 6.0)) * 100) / 100));
  });
}

}  // namespace fn::song
