// Fortuan Native: the Weather modulator's settings (weather.h).
#include "song/weather.h"

#include <algorithm>
#include <cmath>

#include "../model/scene.h"
#include "song/song.h"

namespace fn::song {
using fm::Value;
namespace wt = al::weather;

const WtValue kWtValues[wt::VALUES] = {
    {"wind", "Wind", "How hard it blows. Rises as a low comes. Only pushes one way"},
    {"warm", "Warmth", "Warm before a low, cold behind it. The middle is zero, so the control moves both ways"},
    {"press", "Pressure", "Falls before a storm and rises after it. The middle is zero, so the control moves both ways"},
    {"rain", "Rain", "How much it rains, right behind a low. Dry most of the time. Only pushes one way"},
    {"drops", "Drops", "Single drops, the more it rains the more. Each one jumps up and fades. Only pushes one way"},
    {"dir", "Direction", "Where the wind blows to: turns round as a low passes. Good for left and right. Moves both ways"}};

namespace {
struct Preset { const char *id, *name; std::vector<std::pair<const char*, double>> v; };
const std::vector<Preset>& presets() {
  static const std::vector<Preset> P = {
      {"change", "Changing skies", {}},
      {"calm", "Calm sea", {{"storm", .05}, {"rain", .2}, {"gust", 0}, {"sync", 64}, {"sky", 60}}},
      {"storm", "Hurricane", {{"storm", 1}, {"rain", .85}, {"gust", .7}, {"sync", 8}, {"sky", 80}}},
      {"april", "April", {{"storm", .6}, {"rain", .65}, {"gust", .35}, {"sync", 8}, {"sky", 4}}},
      {"drizzle", "Drizzle", {{"storm", .3}, {"rain", .9}, {"gust", .1}, {"dg", .25}, {"dlen", .15}, {"sky", 12}}},
      {"roof", "Rain on the roof", {{"storm", .55}, {"rain", .8}, {"gust", 0}, {"dg", .125}, {"dlen", .1}, {"lo", 1}, {"sync", 32}, {"sky", 21}}},
      {"desert", "Desert wind", {{"storm", .75}, {"rain", 0}, {"gust", .9}, {"px", .3}, {"py", .2}, {"sync", 16}, {"sky", 33}}},
      {"monsoon", "Monsoon", {{"storm", .8}, {"rain", 1}, {"gust", .3}, {"dg", .5}, {"dlen", .5}, {"sync", 32}, {"sky", 45}}},
      {"north", "Far north", {{"storm", .7}, {"rain", .4}, {"gust", .4}, {"py", .85}, {"sync", 16}, {"sky", 52}}},
      {"eye", "Eye of the storm", {{"storm", .9}, {"rain", .5}, {"gust", .15}, {"py", .56}, {"sync", 8}, {"sky", 71}}},
      {"flicker", "Restless hour", {{"storm", .65}, {"rain", .6}, {"gust", .5}, {"sync", 2}, {"dg", .25}, {"dlen", .2}, {"sky", 88}}},
      {"season", "Slow season", {{"storm", .8}, {"rain", .5}, {"gust", .05}, {"sync", 128}, {"dg", 1}, {"dlen", 1}, {"sky", 95}}}};
  return P;
}
const std::pair<const char*, double> kAll[] = {{"sky", 30}, {"sync", 16}, {"hz", .1}, {"storm", .45}, {"rain", .5}, {"gust", .2}, {"dg", .25}, {"dlen", .4},
                                               {"lo", 0}, {"px", .5}, {"py", .4}, {"ph", 0}, {"amt", 1}};
double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : v.isBool() ? (v.boolean() ? 1 : 0) : d; }
}  // namespace

const std::vector<std::pair<std::string, std::string>>& wtPresets() {
  static const std::vector<std::pair<std::string, std::string>> L = [] {
    std::vector<std::pair<std::string, std::string>> o;
    for (const Preset& p : presets()) o.push_back({p.id, p.name});
    return o;
  }();
  return L;
}
Value wtWith(const Value& old, const std::string& id) {
  const Preset* P = &presets()[0];
  for (const Preset& p : presets()) if (id == p.id) P = &p;
  Value o = old.isObj() ? old : fm::emptyObj();
  auto set = [&](const char* k, Value v) { o = fm::objWith(o, fm::key(k), std::move(v)); };
  set("syn", Value::boolean(true));
  set("rt", Value::num(0));
  set("pre", Value::str(P->id));
  for (auto& [k, d] : kAll) {
    double v = d;
    for (auto& [q, x] : P->v) if (std::string(q) == k) v = x;
    set(k, Value::num(v));
  }
  return o;
}
Value wtDefaults(const std::string& id) { return wtWith(Value(), id); }

wt::Look wtLook(const Value& p) {
  auto one = [&](const char* k, double d) { return std::clamp(num(p, k, d), 0.0, 1.0); };
  return {one("storm", .45), one("rain", .5), one("gust", .2), one("px", .5), one("py", .4)};
}
int wtSky(const Value& p) { return std::clamp((int)std::lround(num(p, "sky", 30)), 1, wt::SKIES); }

WtOut wtOut(const Value& m, size_t i) {
  const Value r = m.get("routes").at(i);
  WtOut o;
  o.d = std::clamp(num(r, "d", .35), -1.0, 1.0);
  o.c = std::clamp(num(r, "c", 0), -1.0, 1.0);
  o.s = std::clamp(num(r, "s", 0), 0.0, 1.0);
  o.at = (int)(i % wt::VALUES);
  for (int k = 0; k < wt::VALUES; ++k) if (r.get("at").str() == kWtValues[k].id) o.at = k;
  return o;
}
double wtWay(const Value& p, double beat, double sec) {
  const double per = num(p, "syn", 1) != 0 ? std::max(.01, num(p, "sync", 16)) : 0;
  return (per > 0 ? beat / per : sec * std::max(.001, num(p, "hz", .1))) + num(p, "ph", 0);
}
double wtValue(const Value& m, const WtOut& o, double beat, double sec) {
  const Value p = m.get("p");
  const int sky = wtSky(p);
  const wt::Look L = wtLook(p);
  const double t = wtWay(p, beat, sec) + o.s;
  const auto T = wt::sky(sky, std::fabs(t));
  if (o.at != wt::DROPS) return wt::value(T->at(t), L, t, sky, o.at);
  const double a = wtWay(p, 1, .5) - wtWay(p, 0, 0);  // lows a beat
  return wt::drops(*T, L, sky, beat, .5, std::max(1 / 16.0, num(p, "dg", .25)), num(p, "dlen", .4), num(p, "lo", 0) != 0, [&](double on) { return t + (on - beat) * a; });
}

std::string wtNotes(Song& s, int track, const Value& m, double from, double to, std::string* why) {
  auto no = [&](const char* t) { if (why) *why = t; return std::string(); };
  if (track < 0 || track >= (int)s.tracks.size() || to <= from) return no("There is no room for notes here");
  for (const Clip& c : s.tracks[(size_t)track].clips) if (c.start < to - 1e-6 && c.start + c.len > from + 1e-6) return no("A clip is here already. Put the playhead or the loop where the track is empty");
  const Value p = m.get("p"), K = s.value().get("prKey");
  const int sky = wtSky(p), root = K.isObj() ? (int)num(K, "root", 0) : 0;
  int bits = K.isObj() ? fm::scene::scaleBits(K.get("scale").str()) : 0;
  if (!bits) bits = 0x295;  // no key: the five black-key steps from C
  const wt::Look L = wtLook(p);
  const double g = std::max(1 / 16.0, num(p, "dg", .25)), len = std::clamp(num(p, "dlen", .4), .05, 4.0);
  const bool loose = num(p, "lo", 0) != 0;
  std::vector<Song::ENote> ns;
  for (long long c = (long long)std::ceil(from / g - 1e-9); (double)c * g < to - 1e-9; ++c) {
    const double on = ((double)c + (loose ? wt::dice((uint32_t)c, (uint32_t)sky + 5000) / 4294967296.0 * .8 : 0)) * g;  // as wt::drops
    const double t = wtWay(p, on, s.tempo.secOf(on));
    const double v = wt::drop(wt::sky(sky, std::fabs(t))->at(t), L, t, sky, c);
    if (v <= 0 || on >= to) continue;
    int q = 60 + (int)(wt::dice((uint32_t)c, (uint32_t)sky + 9000) / 4294967296.0 * 24) + (v < .6 ? 7 : 0);  // small drops are higher
    while (!(bits >> (((q - root) % 12 + 12) % 12) & 1)) ++q;
    Song::ENote n;
    n.s = on - from;
    n.l = std::min(len, to - on);
    n.p = q;
    n.v = .3 + .65 * v;
    ns.push_back(n);
  }
  if (ns.empty()) return no("It stays dry here. Turn Rain up, or choose another place");
  const std::string id = s.addMidiClip(track, from, to - from, "Rain as notes");
  if (id.empty()) return no("This track takes no notes");
  s.amendNext();
  s.setClipNotes(id, ns, false, "Rain as notes");
  return id;
}

Value wtFix(const Value& m) {
  const Value R = m.get("routes");
  bool need = false;
  for (size_t r = 0; r < R.size(); ++r) need = need || !R.at(r).get("at").isStr();
  if (!need) return m;
  std::vector<Value> rs;
  int used[wt::VALUES] = {};
  for (size_t r = 0; r < R.size(); ++r) if (R.at(r).get("at").isStr()) ++used[wtOut(m, r).at];
  for (size_t r = 0; r < R.size(); ++r) {
    Value v = R.at(r);
    if (!v.get("at").isStr()) {  // a new one follows the value that the fewest others follow; the first four before the rest
      const int k = (int)(std::min_element(used, used + 4) - used);
      ++used[k];
      v = fm::objWith(v, fm::key("at"), Value::str(kWtValues[k].id));
    }
    rs.push_back(std::move(v));
  }
  return fm::objWith(m, fm::key("routes"), fm::makeArr(std::move(rs)));
}

}  // namespace fn::song
