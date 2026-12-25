// Fortuan Native: the Morph pad of a device (morph.h).
#include "song/morph.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "devices/catalog.h"
#include "devices/plug_face.h"
#include "devices/song_link.h"
#include "json.h"
#include "song/knobs.h"

namespace fn::song {
using fm::Value;
namespace mp = al::morph;

namespace {
double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
double round6(double v) { return std::round(v * 1e6) / 1e6; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }
Value obj(const std::map<std::string, Value>& m) { fm::ObjBuilder b; for (auto& [k, v] : m) b.set(fm::key(k), v); return b.build(); }
bool same(const Value& a, const Value& b) { return fm::json::toText(a) == fm::json::toText(b); }

// the device the pad belongs to: its place in the track's effects, -1 = the instrument, -2 = gone
int deviceAt(const Value& t, const Value& m) {
  const std::string id = text(m.get("dev"));
  if (id == "inst") return t.get("inst").isObj() ? -1 : -2;
  const Value F = t.get("fx");
  for (size_t i = 0; i < F.size(); ++i) if (text(F.at(i).get("id")) == id) return (int)i;
  return -2;
}
std::string pidHead(const Value& t, const Value& m) {
  const std::string id = text(m.get("dev"));
  return id == "inst" ? "i:" + text(t.get("id")) + ":" : "f:" + text(t.get("id")) + ":" + id + ":";
}
struct Device {
  Value whole, own;                 // the device in the song, and where its settings are
  const dev::DeviceDef* def = nullptr;
  bool inst = false, plug = false;
};
Device deviceOf(const Value& t, const Value& m) {
  Device D;
  const int at = deviceAt(t, m);
  if (at == -2) return D;
  D.inst = at < 0;
  D.whole = D.inst ? t.get("inst") : t.get("fx").at((size_t)at);
  D.own = D.inst ? D.whole : D.whole.get("p");
  D.plug = dev::songPlug(D.whole).isObj();
  D.def = dev::defOf(D.whole, D.inst);
  return D;
}
Value choiceNow(const Value& own, const dev::ChoiceDef& c) {
  if (const Value v = own.get(c.k); !v.isNull()) return v;
  const std::string d = !c.def.empty() ? c.def : c.opts.empty() ? "" : c.opts[0].first;
  if (c.check) return Value::boolean(d == "1" || d == "true");
  if (c.number) return Value::num(std::atof(d.c_str()));
  return Value::str(d);
}
// the device's own settings: its dials by travel, its choices as the song has them
void readOwn(const Value& T, int ti, const Value& m, const Device& D, std::map<std::string, Value>& v, std::map<std::string, Value>& s) {
  if (!D.def || !D.def->automates()) return;
  const std::string head = pidHead(T.at((size_t)ti), m);
  for (const dev::ParamDef& q : D.def->params) {
    if (q.k.find(':') != std::string::npos) continue;  // of the drum pad that is selected now
    if (const Knob k = findKnob(T, head + q.k); k && k.known) v[q.k] = Value::num(round6(k.base()));
  }
  if (!D.inst && !D.plug)
    for (const dev::ChoiceDef& c : D.def->choices) if (!c.action() && !c.presets() && mpLive(D.def->type, c.k)) s[c.k] = choiceNow(D.own, c);
}
Value routesOf(const Value& t, const Value& m) {
  const Value P = m.get("p"), dots = P.get("dots"), o = P.get("o").get("v");
  std::set<std::string> keys;
  for (size_t i = 0; i < dots.size(); ++i) {
    const Value v = dots.at(i).get("v");
    if (v.isObj()) for (uint32_t q = 0; q < v.obj()->size(); ++q) keys.insert(std::string(fm::keyText(v.obj()->keyAt(q))));
  }
  std::vector<Value> rs;
  for (const std::string& k : keys) {
    bool moves = false;
    for (size_t i = 0; i < dots.size(); ++i) moves = moves || std::fabs(num(dots.at(i).get("v"), k.c_str(), num(o, k.c_str(), 0)) - num(o, k.c_str(), 0)) > 2e-6;
    if (!moves) continue;
    fm::ObjBuilder r;
    r.set(fm::key("pid"), Value::str(pidHead(t, m) + k));
    r.set(fm::key("d"), Value::num(1));
    rs.push_back(r.build());
  }
  return fm::makeArr(std::move(rs));
}
Value putMod(const Value& t, const Value& m) {
  const Value M = t.get("mods");
  std::vector<Value> xs;
  for (size_t i = 0; i < M.size(); ++i) xs.push_back(M.at(i).get("id").str() == m.get("id").str() ? m : M.at(i));
  return fm::objWith(t, fm::key("mods"), fm::makeArr(std::move(xs)));
}
Value modOf(const Value& t, const std::string& id) {
  const Value M = t.get("mods");
  for (size_t i = 0; i < M.size(); ++i) if (M.at(i).get("id").str() == id) return M.at(i);
  return Value();
}
}  // namespace

// A choice stays the device's own where it only shows or lets one listen to a part, holds the sound that is in the device, or lays out
// much memory anew (measured on every effect, 25 Dec 2026: Pro EQ's linear phase, the Clipper's phase and the Limiter's style)
bool mpLive(const std::string& type, const std::string& key) {
  static const std::set<std::string> no = {"an", "listen", "solo", "delta", "hold", "freeze", "lin", "clip/ph", "limit/style"};
  return !no.count(key) && !no.count(type + "/" + key);
}

Value mpDefaults() {
  fm::ObjBuilder p;
  p.set(fm::key("px"), Value::num(.5)); p.set(fm::key("py"), Value::num(.5)); p.set(fm::key("amt"), Value::num(1));
  p.set(fm::key("dots"), fm::emptyArr());
  return p.build();
}
mp::Pad mpPad(const Value& p) {
  mp::Pad o;
  const Value d = p.get("dots");
  o.n = (int)std::min(kMpDots, d.size());
  for (int i = 0; i < o.n; ++i) { o.x[i] = std::clamp(num(d.at((size_t)i), "x", .5), 0.0, 1.0); o.y[i] = std::clamp(num(d.at((size_t)i), "y", .5), 0.0, 1.0); }
  return o;
}
void mpWeights(const Value& p, double x, double y, double* w) { mp::weights(mpPad(p), x, y, w); }

std::string mpKey(const Value& m, const std::string& pid) {
  const std::string d = text(m.get("dev"));
  if (d == "inst") { const size_t a = pid.find(':', 2); return pid.rfind("i:", 0) == 0 && a != std::string::npos ? pid.substr(a + 1) : ""; }
  const std::string mid = ":" + d + ":";
  const size_t a = pid.rfind("f:", 0) == 0 ? pid.find(mid, 2) : std::string::npos;
  return a == std::string::npos ? "" : pid.substr(a + mid.size());
}
double mpValue(const Value& m, const std::string& pid, double x, double y) {
  const Value P = m.get("p"), dots = P.get("dots");
  const std::string k = mpKey(m, pid);
  if (k.empty() || !dots.size()) return 0;
  double w[kMpDots], v = 0;
  mpWeights(P, x, y, w);
  const double o = num(P.get("o").get("v"), k.c_str(), 0);
  for (size_t i = 0; i < std::min(kMpDots, dots.size()); ++i) v += w[i] * (num(dots.at(i).get("v"), k.c_str(), o) - o);
  return v * num(P, "amt", 1);
}
void mpReach(const Value& m, const std::string& pid, double& lo, double& hi) {
  const Value P = m.get("p"), dots = P.get("dots");
  const std::string k = mpKey(m, pid);
  const double o = num(P.get("o").get("v"), k.c_str(), 0), amt = num(P, "amt", 1);
  lo = hi = 0;
  for (size_t i = 0; i < std::min(kMpDots, dots.size()); ++i) {
    const double v = (num(dots.at(i).get("v"), k.c_str(), o) - o) * amt;
    lo = i ? std::min(lo, v) : v;
    hi = i ? std::max(hi, v) : v;
  }
}
std::vector<MpChoice> mpChoices(const Value& t, const Value& m) {
  std::vector<MpChoice> out;
  const Device D = deviceOf(t, m);
  const Value P = m.get("p"), dots = P.get("dots"), o = P.get("o").get("s");
  if (!D.def || D.inst || D.plug || !dots.size()) return out;
  for (const dev::ChoiceDef& c : D.def->choices) {
    const Value ref = o.get(c.k);
    if (ref.isNull() || !mpLive(D.def->type, c.k) || !same(choiceNow(D.own, c), ref)) continue;  // changed by hand: that one holds
    MpChoice q{c.k, {}};
    bool moves = false;
    for (size_t i = 0; i < std::min(kMpDots, dots.size()); ++i) {
      const Value v = dots.at(i).get("s").get(c.k);
      q.vals.push_back(v.isNull() ? ref : v);
      moves = moves || !same(q.vals.back(), ref);
    }
    if (moves) out.push_back(std::move(q));
  }
  return out;
}

Value mpDotSet(const Value& p, size_t dot, const char* key, Value v) {
  const Value d = p.get("dots");
  std::vector<Value> xs;
  for (size_t i = 0; i < d.size(); ++i) xs.push_back(i == dot ? fm::objWith(d.at(i), fm::key(key), v) : d.at(i));
  return fm::objWith(p, fm::key("dots"), fm::makeArr(std::move(xs)));
}
Value mpWithout(const Value& t, const std::string& id, size_t dot) {
  Value m = modOf(t, id);
  if (!isMp(m)) return Value();
  Value P = m.get("p");
  const Value d = P.get("dots");
  std::vector<Value> xs;
  for (size_t i = 0; i < d.size(); ++i) if (i != dot) xs.push_back(d.at(i));
  P = fm::objWith(P, fm::key("dots"), fm::makeArr(std::move(xs)));
  m = fm::objWith(m, fm::key("p"), P);
  return putMod(t, fm::objWith(m, fm::key("routes"), routesOf(t, m)));
}
Value mpStore(const Value& T, int ti, const std::string& id, int dot, double x, double y, double fx, double fy) {
  if (ti < 0 || (size_t)ti >= T.size()) return Value();
  Value t = T.at((size_t)ti), m = modOf(t, id);
  if (!isMp(m)) return Value();
  const Device D = deviceOf(t, m);
  Value P = m.get("p");
  const Value dots = P.get("dots");
  if (!D.def || (dot < 0 ? dots.size() >= kMpDots : (size_t)dot >= dots.size())) return Value();
  std::map<std::string, Value> v, s;
  readOwn(T, ti, m, D, v, s);
  if (v.empty() && s.empty()) return Value();
  const std::string head = pidHead(t, m);
  const bool first = !dots.size();
  Value own = D.own.isObj() ? D.own : fm::emptyObj();
  bool changed = false;
  if (first) {
    fm::ObjBuilder o;
    o.set(fm::key("v"), obj(v)); o.set(fm::key("s"), obj(s));
    P = fm::objWith(P, fm::key("o"), o.build());
  } else {
    const Value o = P.get("o");
    const double amt = num(P, "amt", 1);
    std::map<std::string, Value> backV, backS;
    for (auto& [k, q] : v) {
      const Value was = o.get("v").get(k);
      if (was.isNull()) continue;                        // a dial that is new since then: as it is
      const double own = q.num();
      const double heard = std::clamp(own + mpValue(m, head + k, fx, fy), 0.0, 1.0);
      q = Value::num(round6(std::clamp(amt > .01 ? was.num() + (heard - was.num()) / amt : heard, 0.0, 1.0)));  // the dot gives that through the Amount
      if (std::fabs(own - was.num()) > 2e-6) backV[k] = was;
    }
    const int c = mp::closest(mpPad(P), fx, fy);
    for (auto& [k, q] : s) {
      const Value was = o.get("s").get(k);
      if (was.isNull()) continue;
      if (!same(q, was)) backS[k] = was; else if (const Value h = dots.at((size_t)c).get("s").get(k); !h.isNull()) q = h;
    }
    // its own dials back to where the dots count from
    for (auto& [k, q] : backV) {
      const Knob kn = findKnob(T, head + k);
      if (D.plug) dev::turnPlug(kn.plug, k, q.num());    // the plug-in keeps it, not the song
      else if (const Value* had = own.find(k); had && had->isBool()) own = fm::objWith(own, fm::key(k), Value::boolean(kn.real(q.num()) >= .5));
      else own = fm::objWith(own, fm::key(k), Value::num(kn.real(q.num())));
    }
    for (auto& [k, q] : backS) own = fm::objWith(own, fm::key(k), q);
    changed = !backV.empty() || !backS.empty();
  }
  for (auto& [k, q] : s) if (own.get(k).isNull()) { own = fm::objWith(own, fm::key(k), P.get("o").get("s").get(k).isNull() ? q : P.get("o").get("s").get(k)); changed = true; }  // said aloud: the engine then only changes it
  if (!D.plug && changed) {
    if (D.inst) t = fm::objWith(t, fm::key("inst"), own);
    else {
      const Value F = t.get("fx");
      std::vector<Value> xs;
      for (size_t i = 0; i < F.size(); ++i) xs.push_back((int)i == deviceAt(t, m) ? fm::objWith(F.at(i), fm::key("p"), own) : F.at(i));
      t = fm::objWith(t, fm::key("fx"), fm::makeArr(std::move(xs)));
    }
  }
  const Value old = dot < 0 ? Value() : dots.at((size_t)dot);
  if (dot >= 0) { x = num(old, "x", .5); y = num(old, "y", .5); }
  std::string name = text(old.get("name"));
  for (int n = 0; name.empty(); ++n) {                   // the first free letter
    name = std::string(1, (char)('A' + n));
    for (size_t i = 0; i < dots.size(); ++i) if (text(dots.at(i).get("name")) == name) { name.clear(); break; }
  }
  fm::ObjBuilder q;
  q.set(fm::key("x"), Value::num(round6(std::clamp(x, 0.0, 1.0)))); q.set(fm::key("y"), Value::num(round6(std::clamp(y, 0.0, 1.0))));
  q.set(fm::key("name"), Value::str(name)); q.set(fm::key("v"), obj(v)); q.set(fm::key("s"), obj(s));
  std::vector<Value> xs;
  for (size_t i = 0; i < dots.size(); ++i) xs.push_back((int)i == dot ? q.build() : dots.at(i));
  if (dot < 0) xs.push_back(q.build());
  P = fm::objWith(P, fm::key("dots"), fm::makeArr(std::move(xs)));
  P = fm::objWith(fm::objWith(P, fm::key("px"), Value::num(round6(std::clamp(x, 0.0, 1.0)))), fm::key("py"), Value::num(round6(std::clamp(y, 0.0, 1.0))));
  m = fm::objWith(m, fm::key("p"), P);
  return putMod(t, fm::objWith(m, fm::key("routes"), routesOf(t, m)));
}

namespace {
// what the ready-made pads turn: a group of dials by the words in their names, "" = all
struct Fill { const char *id, *name, *tip; double wide; const char* words; };
const Fill kFills[] = {
    {"pre", "From its presets", "Five of the device's presets, spread over its list", 0, ""},
    {"pre2", "From other presets", "Five more of them", 0, ""},
    {"soft", "Close relatives", "Your sound in the middle, four small variations around it", .1, ""},
    {"mid", "Cousins", "Your sound in the middle, four clear variations", .22, ""},
    {"wild", "Strangers", "Your sound in the middle, four bold variations", .5, ""},
    {"one", "One dial each", "Every corner turns other dials: the pad mixes them", .4, ""},
    {"tone", "Tone only", "Only dials for the tone: frequency, cutoff, colour, damping", .4, "freq|cut|tone|colo|damp|bright|tilt|high|low|reson|q|f"},
    {"time", "Time only", "Only dials for time: length, decay, delay, rate, size", .4, "time|decay|attack|release|rate|speed|size|length|delay|hold"},
    {"mix", "Dry to wet", "From left to right more of the effect, upwards more of its strength", 1, "mix|wet|amount|drive|depth|feed|send"},
    {"up", "Bottom to top", "Every dial lower at the bottom and higher at the top", .3, ""},
    {"side", "Left and right", "Half of the dials go one way, the others the opposite way", .3, ""},
    {"home", "Back home", "The device's start settings in the corners, your sound in the middle", 0, ""}};
double hash(const std::string& a, int n) {  // -1..1, the same for the same dial
  uint32_t h = 2166136261u + (uint32_t)n * 7919u;
  for (char c : a) h = (h ^ (uint8_t)c) * 16777619u;
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
  return h / 2147483647.5 - 1;
}
bool speaks(const dev::ParamDef& q, const std::string& words) {
  std::string l = q.label;
  for (char& c : l) c = (char)std::tolower((unsigned char)c);
  for (size_t a = 0; a < words.size();) {
    const size_t b = std::min(words.find('|', a), words.size());
    const std::string w = words.substr(a, b - a);
    if (w.size() < 3 ? l == w : l.find(w) != std::string::npos) return true;
    a = b + 1;
  }
  return false;
}
}  // namespace

const std::vector<MpFillKind>& mpFills() {
  static const std::vector<MpFillKind> L = [] { std::vector<MpFillKind> o; for (const Fill& f : kFills) o.push_back({f.id, f.name, f.tip}); return o; }();
  return L;
}
Value mpFill(const Value& T, int ti, const std::string& id, const std::string& kind) {
  const Fill* F = nullptr;
  for (const Fill& f : kFills) if (kind == f.id) F = &f;
  if (!F || ti < 0 || (size_t)ti >= T.size()) return Value();
  // the sound as it is becomes the middle: the one dot of a pad that had none
  Value t = T.at((size_t)ti), m = modOf(t, id);
  if (!isMp(m)) return Value();
  const double fx = num(m.get("p"), "px", .5), fy = num(m.get("p"), "py", .5);
  if (m.get("p").get("dots").size()) {
    t = mpStore(T, ti, id, 0, 0, 0, fx, fy);
    if (!t.isObj()) return Value();
    m = modOf(t, id);
    m = fm::objWith(m, fm::key("p"), fm::objWith(m.get("p"), fm::key("dots"), fm::makeArr({fm::objWith(m.get("p").get("dots").at(0), fm::key("name"), Value::str("A"))})));
    t = putMod(t, m);
  } else {
    t = mpStore(T, ti, id, -1, .5, .5, fx, fy);
    if (!t.isObj()) return Value();
    m = modOf(t, id);
  }
  const Device D = deviceOf(t, m);
  const Value was = m.get("p").get("dots").at(0);
  std::map<std::string, Value> v0, s0;
  for (const dev::ParamDef& q : D.def->params) if (const Value x = was.get("v").get(q.k); !x.isNull()) v0[q.k] = x;
  for (const dev::ChoiceDef& c : D.def->choices) if (const Value x = was.get("s").get(c.k); !x.isNull()) s0[c.k] = x;
  static const double kX[] = {.12, .88, .88, .12, .5}, kY[] = {.85, .85, .15, .15, .5};
  std::vector<Value> dots;
  auto add = [&](int i, const std::string& name, const std::map<std::string, Value>& v, const std::map<std::string, Value>& s) {
    fm::ObjBuilder b;
    b.set(fm::key("x"), Value::num(kX[i])); b.set(fm::key("y"), Value::num(kY[i])); b.set(fm::key("name"), Value::str(name));
    b.set(fm::key("v"), obj(v)); b.set(fm::key("s"), obj(s));
    dots.push_back(b.build());
  };
  // its Gain stays, and so does a dial that switches: those would jump in level
  auto free = [&](const dev::ParamDef& q) { return q.k != "og" && v0.count(q.k) && (*F->words == 0 || speaks(q, F->words)); };
  if (kind == "pre" || kind == "pre2" || kind == "home") {
    std::vector<const dev::Preset*> L;
    if (!D.plug) for (const dev::Preset& p : D.def->presets) if (p.twin < 0) L.push_back(&p);
    if (kind != "home" && L.size() < 2) return Value();
    const int n = kind == "home" ? 4 : (int)std::min(L.size(), kMpDots);
    for (int i = 0; i < n; ++i) {
      dev::DeviceState S = dev::DeviceState::fresh(*D.def, "x");
      std::string name = "Start";
      if (kind != "home") {
        const size_t off = kind == "pre2" ? std::max<size_t>(1, L.size() / (2 * (size_t)n)) : 0;
        const dev::Preset& p = *L[((size_t)i * L.size() / (size_t)n + off) % L.size()];
        S.apply(*D.def, p);
        name = p.name;
      } else if (i) name += " " + std::to_string(i + 1);
      auto v = v0, s = s0;
      for (const dev::ParamDef& q : D.def->params) if (v0.count(q.k)) v[q.k] = Value::num(round6(std::clamp(q.toNorm(S.get(*D.def, q.k)), 0.0, 1.0)));
      for (const dev::ChoiceDef& c : D.def->choices)
        if (s0.count(c.k)) if (auto it = S.s.find(c.k); it != S.s.end())
          s[c.k] = s0[c.k].isBool() ? Value::boolean(it->second == "1" || it->second == "true") : s0[c.k].isNum() ? Value::num(std::atof(it->second.c_str())) : Value::str(it->second);
      add(i, name, v, s);
    }
    if (kind == "home") add(4, "Yours", v0, s0);
  } else {
    bool some = false;
    int nth = 0;
    std::vector<std::map<std::string, Value>> c(4, v0);
    for (const dev::ParamDef& q : D.def->params) {
      if (!free(q)) continue;
      some = true;
      const double at = v0[q.k].num();
      for (int i = 0; i < 4; ++i) {
        double x = at + hash(q.k, i + 1) * F->wide;
        if (kind == "one") x = nth % 4 == i ? at + (at < .5 ? 1 : -1) * F->wide : at;
        if (kind == "up") x = at + (kY[i] > .5 ? 1 : -1) * F->wide;
        if (kind == "side") x = at + (kX[i] > .5 ? 1 : -1) * (nth % 2 ? -1 : 1) * F->wide;
        if (kind == "mix") {
          const bool level = speaks(q, "mix|wet");
          x = level ? (kX[i] > .5 ? 1 : 0) : at + (kY[i] > .5 ? .25 : -.25);
        }
        c[(size_t)i][q.k] = Value::num(round6(std::clamp(x, 0.0, 1.0)));
      }
      ++nth;
    }
    if (!some) return Value();
    for (int i = 0; i < 4; ++i) add(i, std::string(1, (char)('A' + i)), c[(size_t)i], s0);
    add(4, "Yours", v0, s0);
  }
  Value P = fm::objWith(m.get("p"), fm::key("dots"), fm::makeArr(std::move(dots)));
  P = fm::objWith(fm::objWith(P, fm::key("px"), Value::num(.5)), fm::key("py"), Value::num(.5));
  m = fm::objWith(m, fm::key("p"), P);
  return putMod(t, fm::objWith(m, fm::key("routes"), routesOf(t, m)));
}

}  // namespace fn::song
