// Fortuan Native: the Vector Map modulator's settings (vector_map.h).
#include "song/vector_map.h"
#include "song/sigil.h"
#include "song/tide_mod.h"
#include "song/weather.h"
#include "song/web.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace fn::song {
using fm::Value;

const VmAttr kVmAttrs[5] = {
    {"x", "X", "Where the particle is between left and right. The middle is zero, so the control moves both ways"},
    {"y", "Y", "How high the particle is. The middle is zero, so the control moves both ways"},
    {"d", "Distance", "How far the particle is from the middle. Only pushes one way"},
    {"s", "Speed", "How fast the particle moves. Only pushes one way"},
    {"a", "Direction", "The direction the particle is flying in. Right is zero, up and down push opposite ways"}};

const std::vector<VmKey>& vmKeys() {
  static const std::vector<VmKey> K = {
      {"num", "Particles", 1, 16, 4, 'n', "How many particles move in the field. Every output follows one of them."},
      {"spd", "Speed", 0, 400, 100, '%', "How fast the particles move. At 0 % they stand still and the outputs stop moving."},
      {"sc", "Scale", 0, 200, 100, '%', "Makes the positions of the particles bigger or smaller as seen from the middle. A bigger scale makes the outputs swing further."},
      {"mass", "Mass", .2, 5, 1, 'x', "How heavy the particles are. Heavy ones pull harder and turn more slowly."},
      {"rm", "Rnd > Mass", 0, 100, 30, '%', "How different the particles' masses are."},
      {"grav", "Gravity", -100, 100, 30, '%', "The particles pull each other. Below zero they push each other away."},
      {"mag", "Magnet", 0, 100, 0, '%', "Every second particle is the other pole: unlike poles pull, like poles push."},
      {"cen", "Center", 0, 100, 40, '%', "How strongly the middle pulls the particles."},
      {"flow", "Flow", 0, 100, 50, '%', "How strongly the stream carries the particles."},
      {"det", "Detail", 0, 100, 30, '%', "How many small whirls the stream has."},
      {"dri", "Drift", 0, 100, 30, '%', "How fast the stream itself changes."},
      {"drag", "Drag", 0, 100, 0, '%', "How quickly the particles lose their speed. With Forces and Drag above 0 % the movement dies down after a while, so keep it at 0 % for a movement that lasts the whole song."},
      {"kick", "Start speed", 0, 100, 50, '%', "How fast the particles start."},
      {"seed", "Seed", 1, 99, 1, 'n', "Where the particles start: every number is another movement."}};
  return K;
}
const VmKey& vmKey(const std::string& k) {
  for (const VmKey& q : vmKeys()) if (k == q.k) return q;
  return vmKeys()[0];
}

namespace {
struct Preset { const char *id, *name; bool flow; std::vector<std::pair<const char*, double>> v; };
const std::vector<Preset>& presets() {
  static const std::vector<Preset> P = {
      {"orbit", "Orbits", false, {{"num", 4}, {"cen", 45}, {"grav", 10}, {"kick", 60}, {"rm", 30}}},
      {"swarm", "Swarm", false, {{"num", 8}, {"grav", 30}, {"cen", 35}, {"drag", 0}, {"kick", 70}, {"rm", 60}, {"spd", 120}}},
      {"magnet", "Magnets", false, {{"num", 6}, {"grav", 0}, {"mag", 70}, {"cen", 55}, {"drag", 0}, {"kick", 40}, {"rm", 80}}},
      {"river", "River", true, {{"num", 6}, {"flow", 55}, {"det", 60}, {"dri", 100}, {"drag", 45}}},
      {"slow", "Slow drift", true, {{"num", 3}, {"flow", 40}, {"det", 50}, {"dri", 100}, {"drag", 40}, {"spd", 50}}},
      {"wide", "Wide circles", false, {{"num", 2}, {"cen", 25}, {"grav", 0}, {"kick", 90}, {"drag", 0}, {"sc", 120}, {"spd", 70}}}};
  return P;
}
double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
}  // namespace

const std::vector<std::pair<std::string, std::string>>& vmPresets() {
  static const std::vector<std::pair<std::string, std::string>> L = [] {
    std::vector<std::pair<std::string, std::string>> o;
    for (const Preset& p : presets()) o.push_back({p.id, p.name});
    return o;
  }();
  return L;
}

Value vmDefaults(const std::string& id) {
  const Preset* P = &presets()[0];
  for (const Preset& p : presets()) if (id == p.id) P = &p;
  fm::ObjBuilder o;
  o.set(fm::key("mot"), Value::str(P->flow ? "w" : "f"));
  o.set(fm::key("tab"), Value::str("o"));
  for (auto [k, v] : {std::pair<const char*, double>{"x0", 0}, {"x1", 1}, {"y0", 0}, {"y1", 1}}) o.set(fm::key(k), Value::num(v));
  o.set(fm::key("pre"), Value::str(P->id));
  for (const VmKey& q : vmKeys()) {
    double v = q.def;
    for (auto& [k, x] : P->v) if (std::string(k) == q.k) v = x;
    o.set(fm::key(q.k), Value::num(v));
  }
  return o.build();
}

al::vmap::Par vmPar(const Value& m) {
  const Value p = m.get("p");
  auto g = [&](const char* k) { const VmKey& q = vmKey(k); return std::clamp(num(p, k, q.def), q.lo, q.hi); };
  al::vmap::Par P;
  P.seed = (int)std::lround(g("seed"));
  P.n = (int)std::lround(g("num"));
  P.mot = p.get("mot").str() == "w";
  P.sc = g("sc") / 100; P.spd = g("spd") / 100; P.mass = g("mass"); P.rm = g("rm") / 100;
  P.grav = g("grav") / 100; P.mag = g("mag") / 100; P.cen = g("cen") / 100; P.drag = g("drag") / 100;
  P.flow = g("flow") / 100; P.det = g("det") / 100; P.dri = g("dri") / 100; P.kick = g("kick") / 100;
  const double x0 = std::clamp(num(p, "x0", 0), 0.0, .96), x1 = std::clamp(num(p, "x1", 1), x0 + .04, 1.0);
  const double y0 = std::clamp(num(p, "y0", 0), 0.0, .96), y1 = std::clamp(num(p, "y1", 1), y0 + .04, 1.0);
  P.x0 = x0 * 2 - 1; P.x1 = x1 * 2 - 1; P.y0 = y0 * 2 - 1; P.y1 = y1 * 2 - 1;
  return P;
}

VmOut vmOut(const Value& m, size_t i) {
  const Value r = m.get("routes").at(i);
  const int n = std::clamp((int)std::lround(num(m.get("p"), "num", 4)), 1, 16);
  VmOut o{(int)(i % (size_t)n), (int)((i / (size_t)n) % 4)};
  if (!r.get("at").isStr()) return o;
  o.pt = std::clamp((int)num(r, "pt", 0), 0, 15);
  o.at = 0;
  for (int k = 0; k < 5; ++k) if (r.get("at").str() == kVmAttrs[k].id) o.at = k;
  return o;
}

Value vmFix(const Value& mods) {
  bool any = false;
  std::vector<Value> ms;
  for (size_t i = 0; i < mods.size(); ++i) {
    Value m = mods.at(i);
    if (isSg(m) || isTm(m) || isWt(m) || isWb(m)) {
      ms.push_back(isSg(m) ? sgFix(m) : isTm(m) ? tmFix(m) : isWt(m) ? wtFix(m) : wbFix(m));
      any = any || !ms.back().sameNode(m);
      continue;
    }
    const Value R = m.get("routes");
    bool need = false;
    for (size_t r = 0; isVm(m) && r < R.size(); ++r) need = need || !R.at(r).get("at").isStr();
    if (need) {
      std::vector<Value> rs;
      for (size_t r = 0; r < R.size(); ++r) {
        const VmOut o = vmOut(m, r);
        rs.push_back(fm::objWith(fm::objWith(R.at(r), fm::key("pt"), Value::num(o.pt)), fm::key("at"), Value::str(kVmAttrs[o.at].id)));
      }
      m = fm::objWith(m, fm::key("routes"), fm::makeArr(std::move(rs)));
      any = true;
    }
    ms.push_back(m);
  }
  return any ? fm::makeArr(std::move(ms)) : mods;
}

}  // namespace fn::song
