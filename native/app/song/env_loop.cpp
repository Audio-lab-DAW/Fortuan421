// Fortuan Native: looping envelopes with their own length (the old app's odkEnv*, a stage of its loop dock). A docked loop's Volume,
// Pan, Filter cutoff and Resonance envelope (env[k], dots in beats) may repeat every envLoop[k] beats instead of with the loop:
// shorter = it repeats inside the loop, longer = it runs on across the loop's repeats. Both count from the launch point.
// The engine knows nothing of it: every copy the launcher sends, and every copy laid into the song, gets its own window of the
// envelope as plain dots (bakeLoopEnv).
#include <algorithm>
#include <cmath>

#include "edits.h"
#include "scene.h"
#include "song/env_layers.h"
#include "song/shape.h"
#include "song/song.h"

namespace fn::song {
using fm::Value;

namespace {
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o.isObj() ? o : fm::emptyObj(), fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.isObj() ? fm::objWithout(o, fm::key(k)) : o; }
// o[key] = v, or key away when it is empty then
Value put(const Value& o, const char* map, const char* k, Value v) {
  Value m = o.get(map);
  m = v.isNull() ? without(m, k) : with(m, k, std::move(v));
  return m.isObj() && m.obj()->size() ? with(o, map, m) : without(o, map);
}
}  // namespace

const std::vector<std::string>& loopEnvKeys() {
  static const std::vector<std::string> k = {"vol", "pan", "cut", "res"};
  return k;
}
double envLoopLen(const Clip& c, const std::string& k) { auto i = c.envLoop.find(k); return i != c.envLoop.end() && i->second > 0 ? i->second : c.len; }

std::vector<Pt> loopEnvWindow(const std::vector<Pt>& shaped, double L, double ph, double len) {
  constexpr double E = 1e-4;
  const std::vector<Pt> P = bake(shaped);
  std::vector<Pt> r;
  L = std::max(1 / 64.0, L);
  ph = std::fmod(std::fmod(ph, L) + L, L);
  if (L - ph < E) ph = 0;
  auto dot = [&](double b, double v, double c = 0) { Pt q; q.b = b; q.v = v; q.c = c; r.push_back(q); };
  for (double o = -ph; o < len - 1e-6 && r.size() < 20000; o += L) {
    const double lo = std::max(0.0, -o), hi = std::min(L, len - o);
    dot(o + lo, ptsAt(P, lo, 0.5));
    for (const Pt& q : P) if (q.b > lo + E && q.b < hi - E) { dot(o + q.b, q.v, q.c); r.back().r = q.r; }
    dot(o + hi - E, ptsAt(P, hi - E, 0.5));
  }
  return r;
}

Value bakeLoopEnv(const Value& clip, double from) {
  const Value L = clip.get("envLoop");
  if (!L.isObj() || !L.obj()->size()) return clip;
  const Clip c = Song::clipFrom(clip);
  Value out = clip;
  for (const std::string& k : loopEnvKeys()) {
    auto e = c.env.find(k);
    if (e == c.env.end() || !c.envLoop.count(k)) continue;
    out = put(out, "env", k.c_str(), ptsValue(loopEnvWindow(e->second, c.envLoop.at(k), from, c.len)));
    out = put(out, "envLoop", k.c_str(), Value());
    out = put(out, "envL", k.c_str(), Value());
  }
  return out;
}

std::vector<Pt> loopEnvShape(const std::string& k, const std::string& shape, double L) {
  const double lo = k == "vol" || k == "cut" ? 0.3 : 0.12, hi = k == "vol" ? 0.75 : k == "cut" ? 1 : 0.88;
  std::vector<Pt> r;
  auto dot = [&](double b, double v) { Pt q; q.b = b; q.v = v; r.push_back(q); };
  if (shape == "up") { dot(0, lo); dot(L, hi); }
  else if (shape == "down") { dot(0, hi); dot(L, lo); }
  else if (shape == "tri") { dot(0, lo); dot(L / 2, hi); dot(L, lo); }
  else if (shape == "gate") { dot(0, hi); dot(L / 2 - 0.01, hi); dot(L / 2, lo); dot(L, lo); }
  else if (shape == "sine") for (int i = 0; i <= 8; ++i) dot(L * i / 8, lo + (hi - lo) * (0.5 - 0.5 * std::cos(i / 8.0 * 2 * 3.14159265358979)));
  else dot(0, envRest(k));
  return r;
}

bool Song::setSlotEnv(const std::string& track, const std::string& scene, const std::string& k, const std::vector<Pt>& pts, double L, bool off, const char* label, bool live) {
  Value c = slotValue(track, scene);
  if (!c.isObj()) return false;
  const double len = c.get("len").isNum() ? c.get("len").num() : 4;
  c = put(c, "env", k.c_str(), pts.empty() ? Value() : ptsValue(pts));
  c = put(c, "envL", k.c_str(), Value());  // one plain list of dots
  c = put(c, "envLoop", k.c_str(), pts.empty() || !(L > 0) || std::fabs(L - len) < 1e-6 ? Value() : Value::num(L));
  c = put(c, "envOff", k.c_str(), off && !pts.empty() ? Value::num(1) : Value());
  return putSlot(track, scene, c, label, live);
}

}  // namespace fn::song
