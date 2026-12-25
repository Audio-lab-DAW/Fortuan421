// Fortuan Native: the Web modulator's settings (web.h).
#include "song/web.h"

#include <algorithm>
#include <cmath>

namespace fn::song {
using fm::Value;
namespace wb = al::web;

const WbName kWbNets[wb::KINDS] = {{"orb", "Spider web", "A middle, two rings and spokes: a pull spreads evenly"},
                                   {"rope", "Rope", "One knot after the other: a pull runs along it like a wave"},
                                   {"mesh", "Net", "Rows and columns: neighbours on four sides"},
                                   {"star", "Star", "Arms from one middle: the ends swing the longest"},
                                   {"ring", "Ring", "A round of knots: a pull runs both ways and meets behind"}};
const WbName kWbValues[wb::VALUES] = {{"d", "Pull", "How far the knot is from its rest. Only pushes one way"},
                                      {"x", "Left and right", "The knot to the left or right of its rest. Moves both ways"},
                                      {"y", "Up and down", "The knot above or below its rest. Moves both ways"}};

namespace {
struct Preset { const char *id, *name, *net, *by; std::vector<std::pair<const char*, double>> v; };
const std::vector<Preset>& presets() {
  static const std::vector<Preset> P = {
      {"rubber", "Rubber", "orb", "g", {}},
      {"old", "Old web", "orb", "g", {{"sync", 4}, {"sw", 9}, {"wi", .6}, {"pg", 0}, {"ho", .3}}},
      {"tramp", "Trampoline", "mesh", "g", {{"sync", .5}, {"sw", 3}, {"pg", 1}, {"pl", .8}, {"ho", .6}}},
      {"kick", "Kicked", "orb", "s", {{"sync", .5}, {"sw", 2}, {"pl", .9}, {"pk", 0}}},
      {"played", "Played", "star", "n", {{"sync", 1}, {"sw", 4}, {"pl", .7}}},
      {"rope", "Whip", "rope", "g", {{"num", 12}, {"sync", 2}, {"sw", 5}, {"pg", 4}, {"pk", 0}, {"pl", 1}, {"ho", 1}}},
      {"bridge", "Rope bridge", "rope", "g", {{"num", 10}, {"sync", 8}, {"sw", 6}, {"wi", .45}, {"pg", 0}, {"ho", .7}}},
      {"bell", "Slow bell", "ring", "g", {{"sync", 4}, {"sw", 12}, {"pg", 16}, {"pl", .9}, {"pk", 0}, {"ho", .55}}},
      {"grass", "Tall grass", "mesh", "g", {{"num", 16}, {"sync", 2}, {"sw", 2}, {"wi", .8}, {"pg", 0}, {"ho", .25}}},
      {"tight", "Snare skin", "ring", "g", {{"sync", .25}, {"sw", 2}, {"pg", 2}, {"pl", 1}, {"ho", .8}}},
      {"swell", "Long swell", "star", "g", {{"num", 7}, {"sync", 32}, {"sw", 4}, {"pg", 32}, {"pl", .9}, {"wi", .25}}},
      {"alone", "Everyone alone", "orb", "g", {{"ho", 0}, {"sync", 1}, {"sw", 3}, {"pg", .5}, {"pl", .7}}}};
  return P;
}
const std::pair<const char*, double> kAll[] = {{"num", 8}, {"sync", 1}, {"hz", 2}, {"sw", 4}, {"ho", .5}, {"wi", 0}, {"pl", .6}, {"pg", 2}, {"pk", -1}, {"gk", 0}, {"gx", 0}, {"gy", 0}, {"amt", 1}};
// the order the knots are used in: a net with a middle keeps that for the end, a rope begins at its left end
int p0(const Value& m, int i, int n) { const int k = wbKind(m.get("p")); return k == wb::ORB || k == wb::STAR ? (i + 1) % n : i; }
double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : v.isBool() ? (v.boolean() ? 1 : 0) : d; }
}  // namespace

const std::vector<std::pair<std::string, std::string>>& wbPresets() {
  static const std::vector<std::pair<std::string, std::string>> L = [] {
    std::vector<std::pair<std::string, std::string>> o;
    for (const Preset& p : presets()) o.push_back({p.id, p.name});
    return o;
  }();
  return L;
}
Value wbWith(const Value& old, const std::string& id) {
  const Preset* P = &presets()[0];
  for (const Preset& p : presets()) if (id == p.id) P = &p;
  Value o = old.isObj() ? old : fm::emptyObj();
  auto set = [&](const char* k, Value v) { o = fm::objWith(o, fm::key(k), std::move(v)); };
  set("syn", Value::boolean(true));
  set("net", Value::str(P->net));
  set("by", Value::str(P->by));
  set("pre", Value::str(P->id));
  for (auto& [k, d] : kAll) {
    double v = d;
    for (auto& [q, x] : P->v) if (std::string(q) == k) v = x;
    set(k, Value::num(v));
  }
  return o;
}
Value wbDefaults(const std::string& id) { return fm::objWith(wbWith(Value(), id), fm::key("src"), Value::str("")); }

int wbKind(const Value& p) { for (int k = 0; k < wb::KINDS; ++k) if (p.get("net").str() == kWbNets[k].id) return k; return 0; }
int wbKnots(const Value& p) { return std::clamp((int)std::lround(num(p, "num", 8)), 3, wb::MOST); }
std::shared_ptr<const wb::Net> wbNet(const Value& p) { return wb::net(wbKind(p), wbKnots(p)); }
wb::Look wbLook(const Value& p) {
  wb::Look L;
  L.per = num(p, "syn", 1) != 0 ? std::max(.05, num(p, "sync", 1)) : 1 / std::max(.01, num(p, "hz", 2));
  L.swings = std::clamp(num(p, "sw", 4), .5, 16.0);
  L.hold = std::clamp(num(p, "ho", .5), 0.0, 1.0); L.wind = std::clamp(num(p, "wi", 0), 0.0, 1.0); L.pluck = std::clamp(num(p, "pl", .6), 0.0, 1.0);
  return L;
}
WbOut wbOut(const Value& m, size_t i) {
  const Value r = m.get("routes").at(i);
  WbOut o;
  o.d = std::clamp(num(r, "d", .35), -1.0, 1.0);
  o.c = std::clamp(num(r, "c", 0), -1.0, 1.0);
  o.kn = std::clamp((int)std::lround(num(r, "kn", (double)i)), 0, wb::MOST - 1);
  for (int k = 0; k < wb::VALUES; ++k) if (r.get("at").str() == kWbValues[k].id) o.at = k;
  return o;
}
Value wbFix(const Value& m) {
  const Value R = m.get("routes");
  bool need = false;
  for (size_t r = 0; r < R.size(); ++r) need = need || !R.at(r).get("kn").isNum();
  if (!need) return m;
  const int n = wbKnots(m.get("p"));
  int used[wb::MOST] = {};
  for (size_t r = 0; r < R.size(); ++r) if (R.at(r).get("kn").isNum()) ++used[wbOut(m, r).kn];
  std::vector<Value> rs;
  for (size_t r = 0; r < R.size(); ++r) {
    Value v = R.at(r);
    if (!v.get("kn").isNum()) {  // the next one hangs on a free knot, a spider web's middle last
      int k = -1;
      for (int i = 0; i < n; ++i) { const int q = p0(m, i, n); if (k < 0 || used[q] < used[k]) k = q; }
      ++used[k];
      v = fm::objWith(fm::objWith(v, fm::key("kn"), Value::num(k)), fm::key("at"), Value::str("d"));
    }
    rs.push_back(std::move(v));
  }
  return fm::objWith(m, fm::key("routes"), fm::makeArr(std::move(rs)));
}

}  // namespace fn::song
