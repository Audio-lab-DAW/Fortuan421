// Fortuan Native: the Tide modulator's settings (tide_mod.h).
#include "song/tide_mod.h"

#include <algorithm>
#include <cmath>

#include "../model/scene.h"
#include "devices/catalog.h"
#include "song/knobs.h"

namespace fn::song {
using fm::Value;
namespace tm = al::tidemod;

const TmValue kTmValues[tm::VALUES] = {
    {"h", "Height", "How high the float is. The middle is zero, so the control moves both ways"},
    {"r", "Rise", "How fast the float goes up or down: ahead of the height by a quarter of a wave"},
    {"o", "Over the line", "Only what stands over the middle. Pushes one way, and rests in the troughs"}};

namespace {
struct Preset { const char *id, *name; char dir, by; std::vector<std::pair<const char*, double>> v; };
const std::vector<Preset>& presets() {
  static const std::vector<Preset> P = {
      {"swell", "Slow swell", 'r', 'n', {{"sync", 16}}},
      {"open", "Open sea", 'r', 'n', {{"sync", 32}, {"wa", 2.5}, {"ri", .8}, {"de", 1}}},
      {"shallow", "Shallow, one after the other", 'r', 'n', {{"sync", 4}, {"wa", 1}, {"ri", 0}, {"de", 0}}},
      {"back", "Pulling back", 'l', 'n', {{"sync", 8}, {"wa", 1}, {"ri", .5}}},
      {"standing", "Standing wave", 'r', 'n', {{"sync", 8}, {"wa", 2}, {"re", 1}, {"ri", .2}}},
      {"locks", "Locks, step by step", 'r', 'n', {{"sync", 4}, {"q", 5}, {"wa", .75}, {"ri", .4}}},
      {"chop", "Choppy eighths", 'r', 'n', {{"sync", .5}, {"wa", .5}, {"ri", .6}}},
      {"pond", "A stone for every note", 'r', 'n', {{"sync", 32}, {"wa", .5}, {"ri", 0}, {"lv", -.6}, {"st", .8}, {"wh", 0}, {"amt", .9}}},
      {"rain", "Rain from the drums", 'r', 's', {{"sync", 16}, {"wa", 1.5}, {"lv", -.4}, {"st", .7}, {"sp", 1.6}, {"ca", .6}}},
      {"harbour", "Harbour, rings come back", 'r', 's', {{"sync", 32}, {"wa", .5}, {"ri", 0}, {"re", .9}, {"lv", -.5}, {"st", .9}, {"sp", .5}, {"ca", 4}}}};
  return P;
}
const std::pair<const char*, double> kDials[] = {{"sync", 4}, {"hz", .25}, {"wa", 1.5}, {"ri", .3}, {"de", .5}, {"re", 0}, {"lv", 0}, {"q", 0},
                                                 {"ph", 0}, {"st", 0}, {"wh", .5}, {"sp", .8}, {"ca", 1.2}, {"amt", 1}};
double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : v.isBool() ? (v.boolean() ? 1 : 0) : d; }
int gScale = 0;
}  // namespace

const std::vector<std::pair<std::string, std::string>>& tmPresets() {
  static const std::vector<std::pair<std::string, std::string>> L = [] {
    std::vector<std::pair<std::string, std::string>> o;
    for (const Preset& p : presets()) o.push_back({p.id, p.name});
    return o;
  }();
  return L;
}

Value tmWith(const Value& old, const std::string& id) {
  const Preset* P = &presets()[0];
  for (const Preset& p : presets()) if (id == p.id) P = &p;
  Value o = old.isObj() ? old : fm::emptyObj();
  auto set = [&](const char* k, Value v) { o = fm::objWith(o, fm::key(k), std::move(v)); };
  set("syn", Value::boolean(true));
  set("rt", Value::num(0));
  set("dir", Value::str(std::string(1, P->dir)));
  set("by", Value::str(std::string(1, P->by)));
  set("pre", Value::str(P->id));
  for (auto& [k, d] : kDials) {
    double v = d;
    for (auto& [q, x] : P->v) if (std::string(q) == k) v = x;
    set(k, Value::num(v));
  }
  return o;
}
Value tmDefaults(const std::string& id) {
  return fm::objWith(fm::objWith(tmWith(Value(), id), fm::key("src"), Value::str("")), fm::key("key"), Value::boolean(false));
}

tm::Sea tmSea(const Value& p) {
  tm::Sea S;
  auto in = [&](const char* k, double d, double lo, double hi) { return std::clamp(num(p, k, d), lo, hi); };
  S.w.waves = in("wa", 1.5, .25, 8); S.w.ripple = in("ri", .3, 0, 1); S.w.deep = in("de", .5, 0, 1); S.w.reflect = in("re", 0, 0, 1);
  S.level = in("lv", 0, -1, 1); S.steps = in("q", 0, 0, 16);
  S.stones = in("st", 0, 0, 1); S.where = in("wh", .5, 0, 1); S.speed = in("sp", .8, .05, 4); S.calm = in("ca", 1.2, .1, 10);
  S.w.ready();
  return S;
}

TmOut tmOut(const Value& m, size_t i) {
  const Value r = m.get("routes").at(i);
  TmOut o;
  o.d = std::clamp(num(r, "d", .35), -1.0, 1.0);
  o.c = std::clamp(num(r, "c", 0), -1.0, 1.0);
  o.s = std::clamp(num(r, "s", .5), 0.0, 1.0);
  for (int k = 0; k < tm::VALUES; ++k) if (r.get("at").str() == kTmValues[k].id) o.at = k;
  return o;
}

double tmCycles(const Value& p, double beat, double sec) {
  const double per = num(p, "syn", 1) != 0 ? std::max(0.0, num(p, "sync", 4)) : 0, x = per > 0 ? beat / per : sec * num(p, "hz", .25);
  return (p.get("dir").str() == "l" ? -x : x) + num(p, "ph", 0);
}
double tmValue(const Value& m, const TmOut& o, double beat, double sec) {
  const Value p = m.get("p");
  return tm::value(tmSea(p), o.s, tmCycles(p, beat, sec), 0, o.at) * num(p, "amt", 1) * o.d + o.c;
}

Value tmFix(const Value& m) {
  const Value R = m.get("routes");
  bool need = false;
  for (size_t r = 0; r < R.size(); ++r) need = need || !R.at(r).get("at").isStr() || !R.at(r).get("s").isNum();
  if (!need) return m;
  std::vector<Value> rs;
  std::vector<double> at;
  for (size_t r = 0; r < R.size(); ++r) if (R.at(r).get("s").isNum()) at.push_back(R.at(r).get("s").num());
  for (size_t r = 0; r < R.size(); ++r) {
    Value v = R.at(r);
    if (!v.get("at").isStr()) v = fm::objWith(v, fm::key("at"), Value::str(kTmValues[0].id));
    if (!v.get("s").isNum()) {  // a new float lies where the most room is
      double best = .1, room = -1;
      for (int k = 0; k <= 8; ++k) {
        const double u = .1 + .1 * k;
        double free = 9;
        for (double x : at) free = std::min(free, std::fabs(x - u));
        if (free > room + 1e-6) { room = free; best = u; }
      }
      at.push_back(best);
      v = fm::objWith(v, fm::key("s"), Value::num(std::round(best * 1000) / 1000));
    }
    rs.push_back(std::move(v));
  }
  return fm::objWith(m, fm::key("routes"), fm::makeArr(std::move(rs)));
}

void tmSetScale(const Value& K) { gScale = K.isObj() ? fm::scene::scaleBits(K.get("scale").str()) : 0; }
int tmScale() { return gScale; }
double tmSpan(const Knob& k) {
  if (!k.def || k.kind == Knob::Mod) return 0;
  const auto& d = *k.def;
  if (d.unit == "Hz" && d.log && d.lo >= 15 && d.hi > d.lo) return 12 * std::log2(d.hi / d.lo);  // a filter's frequency, not an LFO's speed
  if (d.log) return 0;
  return d.unit == "st" || d.unit == "semi" ? d.hi - d.lo : d.unit == "ct" ? (d.hi - d.lo) / 100 : 0;
}

}  // namespace fn::song
