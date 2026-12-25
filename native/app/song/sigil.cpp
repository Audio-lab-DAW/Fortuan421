// Fortuan Native: the Sigil modulator's settings (sigil.h).
#include "song/sigil.h"

#include <algorithm>
#include <cmath>

namespace fn::song {
using fm::Value;
namespace sg = al::sigil;

const SgShape kSgShapes[sg::KINDS] = {
    {"circle", "Circle"}, {"triangle", "Triangle"}, {"square", "Square"}, {"diamond", "Diamond"}, {"star", "Star"}, {"hexagon", "Hexagon"},
    {"infinity", "Infinity"}, {"flower", "Flower"}, {"spiral", "Spiral"}, {"serpent", "Serpent"}, {"eye", "Eye"}, {"ankh", "Ankh"},
    {"pyramid", "Pyramid"}, {"cartouche", "Cartouche"}, {"heart", "Heart"}, {"crescent", "Crescent"}};

const SgValue kSgValues[sg::VALUES] = {
    {"x", "X", "Where the dot is between left and right. The middle is zero, so the control moves both ways"},
    {"y", "Y", "How high the dot is. The middle is zero, so the control moves both ways"},
    {"d", "Distance", "How far the dot is from the middle. Only pushes one way"},
    {"g", "Diagonal", "X and Y together: highest at the top right, lowest at the bottom left"}};

namespace {
struct Preset { const char *id, *name, *a, *b; char dir; std::vector<std::pair<const char*, double>> v; };
const std::vector<Preset>& presets() {
  static const std::vector<Preset> P = {
      {"round", "Slow round", "circle", "", 'f', {{"sync", 16}}},
      {"corners", "Four corners", "square", "", 'f', {{"sync", 4}, {"re", .8}}},
      {"starfall", "Turning star", "star", "", 'f', {{"sync", 8}, {"turn", 1}}},
      {"breath", "Breathing eye", "eye", "", 'p', {{"sync", 16}, {"ro", .4}}},
      {"steps", "Pyramid steps", "pyramid", "", 'f', {{"sync", 8}, {"re", .7}}},
      {"bloom", "Flower and spiral", "flower", "spiral", 'f', {{"sync", 32}, {"mo", .5}, {"turn", .5}}},
      {"snake", "Fast serpent", "serpent", "", 'f', {{"sync", 1}, {"size", .8}}},
      {"tide", "Two ways to infinity", "infinity", "circle", 'p', {{"sync", 8}, {"mo", .25}, {"ro", .5}}},
      {"dust", "Restless diamond", "diamond", "", 'b', {{"sync", 8}, {"sk", .5}, {"turn", -2}}},
      {"drum", "Kicked by the drums", "cartouche", "", 'f', {{"sync", 32}, {"pu", .6}}}};
  return P;
}
const std::pair<const char*, double> kDials[] = {{"sync", 4}, {"hz", .5}, {"turn", 0}, {"ang", 0}, {"size", 1}, {"str", 0}, {"ro", 0},
                                                 {"re", 0}, {"mo", 0}, {"sk", 0}, {"ph", 0}, {"pu", 0}, {"amt", 1}};
double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : v.isBool() ? (v.boolean() ? 1 : 0) : d; }
}  // namespace

const std::vector<std::pair<std::string, std::string>>& sgPresets() {
  static const std::vector<std::pair<std::string, std::string>> L = [] {
    std::vector<std::pair<std::string, std::string>> o;
    for (const Preset& p : presets()) o.push_back({p.id, p.name});
    return o;
  }();
  return L;
}

Value sgWith(const Value& old, const std::string& id) {
  const Preset* P = &presets()[0];
  for (const Preset& p : presets()) if (id == p.id) P = &p;
  Value o = old.isObj() ? old : fm::emptyObj();
  auto set = [&](const char* k, Value v) { o = fm::objWith(o, fm::key(k), std::move(v)); };
  set("syn", Value::boolean(true));
  set("rt", Value::num(0));
  set("dir", Value::str(std::string(1, P->dir)));
  set("sa", Value::str(P->a));
  set("sb", Value::str(P->b));
  set("pre", Value::str(P->id));
  for (auto& [k, d] : kDials) {
    double v = d;
    for (auto& [q, x] : P->v) if (std::string(q) == k) v = x;
    set(k, Value::num(v));
  }
  return o;
}
Value sgDefaults(const std::string& id) { return fm::objWith(sgWith(Value(), id), fm::key("src"), Value::str("")); }

std::vector<double> sgPoints(const Value& p, char which) {
  const Value A = p.get(which == 'b' ? "db" : "da");
  std::vector<double> o;
  for (size_t i = 0; i < A.size() && i < 2 * sg::MAXPTS; ++i) o.push_back(A.at(i).isNum() ? std::clamp(A.at(i).num(), -1.0, 1.0) : 0);
  if (o.size() % 2) o.pop_back();
  return o;
}
std::string sgShapeName(const Value& p, char which) {
  const std::string_view id = p.get(which == 'b' ? "sb" : "sa").str();
  if (id == "own") return "Own drawing";
  for (auto& s : kSgShapes) if (id == s.id) return s.name;
  return which == 'b' ? "" : "Circle";
}
std::shared_ptr<const sg::Path> sgPath(const Value& p, char which) {
  const std::string_view id = p.get(which == 'b' ? "sb" : "sa").str();
  if (id == "own") return sg::shape(sgPoints(p, which));
  for (int k = 0; k < sg::KINDS; ++k) if (id == kSgShapes[k].id) return sg::shape(k);
  return which == 'b' ? nullptr : sg::shape(sg::CIRCLE);
}
sg::Look sgLook(const Value& p) {
  sg::Look L;
  L.ang = num(p, "ang", 0); L.size = std::clamp(num(p, "size", 1), 0.0, 2.0); L.str = std::clamp(num(p, "str", 0), -1.0, 1.0);
  auto one = [&](const char* k) { return std::clamp(num(p, k, 0), 0.0, 1.0); };
  L.ro = one("ro"); L.re = one("re"); L.mo = one("mo"); L.sk = one("sk");
  return L;
}
int sgDir(const Value& p) { const std::string_view d = p.get("dir").str(); return d == "b" ? sg::BACKWARD : d == "p" ? sg::BOTH : sg::FORWARD; }

SgOut sgOut(const Value& m, size_t i) {
  const Value r = m.get("routes").at(i);
  SgOut o;
  o.d = std::clamp(num(r, "d", .35), -1.0, 1.0);
  o.c = std::clamp(num(r, "c", 0), -1.0, 1.0);
  o.s = std::clamp(num(r, "s", 0), 0.0, 1.0);
  o.x = std::clamp((int)std::lround(num(r, "x", 0)), -kSgFast, kSgFast);
  o.at = (int)(i % sg::VALUES);
  for (int k = 0; k < sg::VALUES; ++k) if (r.get("at").str() == kSgValues[k].id) o.at = k;
  return o;
}

void sgWay(const Value& m, const SgOut* o, double beat, double sec, double* laps, double* turned) {
  const Value p = m.get("p");
  const double per = num(p, "syn", 1) != 0 ? std::max(0.0, num(p, "sync", 4)) : 0, turn = num(p, "turn", 0);
  const double x = per > 0 ? beat / per : sec * num(p, "hz", .5);
  *turned = per > 0 ? beat / 16 * turn : sec / 8 * turn;
  *laps = x * (o ? std::exp2(o->x) : 1) + num(p, "ph", 0) + (o ? o->s : 0);
}
sg::Pos sgPlace(const Value& m, const SgOut* o, double beat, double sec) {
  const Value p = m.get("p");
  double laps, turned;
  sgWay(m, o, beat, sec, &laps, &turned);
  const auto A = sgPath(p, 'a'), B = sgPath(p, 'b');
  return sg::place(*A, B.get(), sgLook(p), laps, turned, sgDir(p));
}

Value sgFix(const Value& m) {
  const Value R = m.get("routes");
  bool need = false;
  for (size_t r = 0; r < R.size(); ++r) need = need || !R.at(r).get("at").isStr();
  if (!need) return m;
  std::vector<Value> rs;
  int used[sg::VALUES] = {};
  for (size_t r = 0; r < R.size(); ++r) if (R.at(r).get("at").isStr()) ++used[sgOut(m, r).at];
  for (size_t r = 0; r < R.size(); ++r) {
    Value v = R.at(r);
    if (!v.get("at").isStr()) {  // a new one follows the value that the fewest others follow
      const int k = (int)(std::min_element(used, used + sg::VALUES) - used);
      ++used[k];
      v = fm::objWith(v, fm::key("at"), Value::str(kSgValues[k].id));
    }
    rs.push_back(std::move(v));
  }
  return fm::objWith(m, fm::key("routes"), fm::makeArr(std::move(rs)));
}

std::vector<double> sgSimple(const std::vector<double>& xy) {
  const int n = (int)xy.size() / 2;
  std::vector<double> best;
  if (n < 3) return xy;
  auto X = [&](int i) { return xy[(size_t)i * 2]; };
  auto Y = [&](int i) { return xy[(size_t)i * 2 + 1]; };
  for (double off = .012; off < 1; off *= 1.4) {  // the farthest point from each piece stays, until every piece is close enough
    std::vector<char> keep((size_t)n, 0);
    keep[0] = keep[(size_t)n - 1] = 1;
    std::vector<std::pair<int, int>> todo{{0, n - 1}};
    while (!todo.empty()) {
      const auto [a, b] = todo.back();
      todo.pop_back();
      const double dx = X(b) - X(a), dy = Y(b) - Y(a), l = std::hypot(dx, dy);
      double most = off;
      int at = -1;
      for (int i = a + 1; i < b; ++i) {
        const double d = l < 1e-9 ? std::hypot(X(i) - X(a), Y(i) - Y(a)) : std::fabs((X(i) - X(a)) * dy - (Y(i) - Y(a)) * dx) / l;
        if (d > most) { most = d; at = i; }
      }
      if (at < 0) continue;
      keep[(size_t)at] = 1;
      todo.push_back({a, at});
      todo.push_back({at, b});
    }
    best.clear();
    for (int i = 0; i < n; ++i) if (keep[(size_t)i]) { best.push_back(std::round(X(i) * 1000) / 1000); best.push_back(std::round(Y(i) * 1000) / 1000); }
    if (best.size() > 6 && std::hypot(best[0] - best[best.size() - 2], best[1] - best[best.size() - 1]) < .08) best.resize(best.size() - 2);  // it came back to where it began
    if (best.size() <= 2 * sg::MAXPTS) break;
  }
  best.resize(std::min<size_t>(best.size(), 2 * sg::MAXPTS));
  return best;
}

}  // namespace fn::song
