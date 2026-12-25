// Fortuan Native: the macros, the XY pad and the Fill of Live's parts (part_macros.h).
#include "song/part_macros.h"

#include <algorithm>
#include <cmath>

#include "edits.h"
#include "json.h"
#include "song/arrange_time.h"
#include "song/knobs.h"
#include "song/song.h"

namespace fn::song {
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
double num(const Value& v, double d) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
double unit(const Value& v, double d) { return std::clamp(num(v, d), 0.0, 1.0); }
double r4(double v) { return std::round(std::clamp(v, 0.0, 1.0) * 1e4) / 1e4; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }
}  // namespace

double MacroTo::back(double x) const { return fixed() ? 0 : std::clamp((x - a) / (b - a), 0.0, 1.0); }

std::vector<PartMacro> readPartMacros(const Value& s) {
  std::vector<PartMacro> r((size_t)kPartHands);
  const Value M = s.get("macros"), P = s.get("xy");
  for (int i = 0; i < kPartHands; ++i) {
    const Value m = i < kPartMacros ? M.at((size_t)i) : P.at((size_t)(i - kPartMacros));
    PartMacro& o = r[(size_t)i];
    o.name = text(m.get("n"));
    o.v = unit(m.get("v"), i < kPartMacros ? 0 : 0.5);
    const Value T = m.get("to");
    for (size_t k = 0; k < T.size(); ++k) {
      const std::string id = text(T.at(k).get("id"));
      if (!id.empty() && !o.find(id)) o.to.push_back({id, unit(T.at(k).get("a"), 0), unit(T.at(k).get("b"), 1)});
    }
  }
  return r;
}

Value partMacroValue(const PartMacro& m) {
  std::vector<Value> to;
  for (const MacroTo& t : m.to) {
    fm::ObjBuilder o;
    o.set(K("id"), Value::str(t.id));
    o.set(K("a"), Value::num(r4(t.a)));
    o.set(K("b"), Value::num(r4(t.b)));
    to.push_back(o.build());
  }
  fm::ObjBuilder o;
  if (!m.name.empty()) o.set(K("n"), Value::str(m.name));
  o.set(K("v"), Value::num(r4(m.v)));
  o.set(K("to"), fm::makeArr(std::move(to)));
  return o.build();
}

void linkMacro(PartMacro& m, const std::string& id, double now) {
  if (m.find(id)) return;
  now = std::clamp(now, 0.0, 1.0);
  MacroTo t{id, 0, 1};
  if (m.to.empty()) m.v = now;
  else if (now <= m.v) t.b = m.v > 1e-6 ? std::min(1.0, now / m.v) : 1;
  else { t.b = 1; t.a = std::max(0.0, (now - m.v) / (1 - m.v)); }
  m.to.push_back(t);
}

// ------------------------------------------------------------------------------------------------ in the song

std::vector<PartMacro> Song::partMacros(int i) const {
  return readPartMacros(i >= 0 && i < (int)sections.size() ? value().get("sections").at((size_t)i) : Value());
}

bool Song::setPartMacro(int i, int m, const PartMacro& x, const char* label, bool live) {
  if (i < 0 || i >= (int)sections.size() || m < 0 || m >= kPartHands) return false;
  const bool pad = m >= kPartMacros;
  const char* key = pad ? "xy" : "macros";
  const size_t n = pad ? 2 : kPartMacros, at = (size_t)(pad ? m - kPartMacros : m);
  const Value was = partValue(i, key);
  std::vector<Value> L;
  bool any = false;
  for (size_t k = 0; k < n; ++k) {
    L.push_back(k == at ? partMacroValue(x) : was.at(k).isObj() ? was.at(k) : partMacroValue(PartMacro{"", pad ? 0.5 : 0, {}}));
    any = any || L.back().get("to").size() > 0 || !text(L.back().get("n")).empty();
  }
  return setPartValue(i, key, any ? fm::makeArr(std::move(L)) : Value(), label, live);
}

std::vector<FillTo> Song::liveFill() const {
  std::vector<FillTo> r;
  const Value F = value().get("liveFill");
  for (size_t i = 0; i < F.size(); ++i) if (const std::string id = text(F.at(i).get("id")); !id.empty()) r.push_back({id, unit(F.at(i).get("v"), 1)});
  return r;
}
bool Song::setLiveFill(const std::vector<FillTo>& f, const char* label, bool live) {
  std::vector<Value> L;
  for (const FillTo& t : f) {
    fm::ObjBuilder o;
    o.set(K("id"), Value::str(t.id));
    o.set(K("v"), Value::num(r4(t.v)));
    L.push_back(o.build());
  }
  fm::Tx t = tx(label, live);
  if (L.empty()) t.erase({}, K("liveFill"));
  else t.set({fm::Seg::key(K("liveFill"))}, fm::makeArr(std::move(L)));
  return done(t, live);
}

const std::map<std::string, double>& Song::partBrings(int i) const {
  static const std::map<std::string, double> none;
  if (i < 0 || i >= (int)sections.size()) return none;
  const Value S = value().get("sections");
  if (!fBringsOf.sameNode(S)) {  // worked out once for a state of the parts: every dial on the screen asks for it
    fBringsOf = S;
    fBrings.assign(S.size(), {});
    for (size_t k = 0; k < S.size(); ++k) {
      if (S.at(k).get("macros").isNull() && S.at(k).get("xy").isNull()) continue;
      for (const PartMacro& m : readPartMacros(S.at(k))) for (const MacroTo& t : m.to) fBrings[k][t.id] = t.at(m.v);
    }
  }
  return (size_t)i < fBrings.size() ? fBrings[(size_t)i] : none;
}

// every knob a part or the Fill moves
std::vector<std::string> Song::livePids() const {
  std::vector<std::string> r;
  auto add = [&](const std::string& id) { if (!std::count(r.begin(), r.end(), id)) r.push_back(id); };
  for (int i = 0; i < (int)sections.size(); ++i) for (const auto& [id, v] : partBrings(i)) add(id);
  for (const FillTo& f : liveFill()) add(f.id);
  std::sort(r.begin(), r.end());
  return r;
}

// a knob's line with what the parts bring laid over it: each holds its value from its start to its end; the Fill lies on top of
// the stretch that is heard now, so it ends exactly where the next part takes over
std::vector<Pt> Song::partSteps(const std::string& id, std::vector<Pt> pts, double base, const PartsAuto& how) const {
  if (pts.empty()) { Pt p; p.v = base; pts.push_back(p); }
  std::vector<double> seams;
  auto hold = [&](double a, double b, double v) {
    if (b - a < 1e-6) return;
    seams.push_back(a);
    seams.push_back(b);
    Pt x, y;
    x.v = y.v = v;
    y.b = b - a;
    pts = layPoints(pts, {x, y}, a, b - a, base);
  };
  for (int i : partOrder())
    if (const auto& B = partBrings(i); !B.empty())
      if (const auto it = B.find(id); it != B.end()) hold(sections[(size_t)i].start, sections[(size_t)i].start + sections[(size_t)i].len, it->second);
  if (how.fill && how.span)
    for (const FillTo& f : liveFill())
      if (double a, b; f.id == id && how.span(trackIndex(pidTrack(id)), a, b)) hold(a, b, f.v);
  // the dots before a seam stand on it: at the end of its last moment a part still has its own value, so nothing bends towards
  // the next part's and a glide starts from where the sound is
  for (Pt& p : pts) for (double e : seams) if (p.b < e && p.b > e - 2e-3) p.b = e;
  return pts;
}

}  // namespace fn::song
