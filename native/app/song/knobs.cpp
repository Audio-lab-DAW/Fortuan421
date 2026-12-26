// Fortuan Native: every knob a lane or a modulator can move (knobs.h).
#include "song/knobs.h"
#include "song/mod_dials.h"
#include "song/morph.h"
#include "song/sigil.h"
#include "song/tide_mod.h"
#include "song/weather.h"
#include "song/web.h"
#include "song/vector_map.h"
#include "../engine/core/mod_watch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "devices/catalog.h"
#include "devices/main_dials.h"
#include "devices/plug_face.h"
#include "devices/song_link.h"
#include "json.h"
#include "scene.h"

namespace fn::song {
namespace {
using fm::Value;
constexpr double kPi = 3.14159265358979323846;

std::string jnum(double v) {
  std::string s;
  fm::json::writeNumber(s, std::isfinite(v) ? std::round(v * 1e9) / 1e9 : 0);
  return s;
}
std::string jstr(const std::string& s) { return fm::json::toText(Value::str(s)); }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }
double num(const Value& o, const char* k, double d) {
  Value v = o.get(k);
  return v.isNum() ? v.num() : v.isBool() ? (v.boolean() ? 1 : 0) : d;
}
const double kTaper[][2] = {{0, -60}, {.05, -52}, {.15, -40}, {.29, -24}, {.45, -12}, {.63, -6}, {.82, 0}, {1, 6}};
constexpr int kTaperN = 8;

int trackAt(const Value& T, const std::string& id) {
  for (size_t i = 0; i < T.size(); ++i) if (text(T.at(i).get("id")) == id) return (int)i;
  return -1;
}
double paramValue(const Value& o, const dev::ParamDef& q) {
  Value v = o.get(q.k);
  return v.isNum() ? v.num() : q.def;
}
Knob trackKnob(const Value& t, int ti, const std::string& id, const std::string& key) {
  Knob k;
  k.kind = key == "vol" ? Knob::Vol : Knob::Pan;
  k.pid = "t:" + id + ":" + key;
  k.track = id; k.key = key; k.ti = ti;
  k.label = key == "vol" ? "Volume" : "Pan";
  k.value = num(t, key.c_str(), key == "vol" ? 0.8 : 0);
  return k;
}
bool splitOn(const Value& t) { return fm::scene::truthy(t.get("split").get("on")); }
// split stereo pan: one channel's place; the kind is a pan's, so its travel and its text are too
Knob sideKnob(const Value& t, int ti, const std::string& id, const std::string& key) {
  Knob k = trackKnob(t, ti, id, "pan");
  k.pid = "t:" + id + ":" + key;
  k.key = key;
  k.label = key == "panl" ? "Pan left channel" : "Pan right channel";
  k.value = std::clamp(num(t.get("split"), key == "panl" ? "l" : "r", key == "panl" ? -1 : 1), -1.0, 1.0);
  return k;
}
Knob sendKnob(const Value& T, int ti, const std::string& id, const std::string& rid) {
  Knob k;
  int ri = trackAt(T, rid);
  if (ri < 0 || ri == ti) return k;
  k.kind = Knob::Send;
  k.pid = "t:" + id + ":sd-" + rid;
  k.track = id; k.key = rid; k.ti = ti;
  k.label = "Send to " + text(T.at((size_t)ri).get("name"));
  k.value = std::max(0.0, num(T.at((size_t)ti).get("sends"), rid.c_str(), 0));
  return k;
}
// a track's place in the Stage's room: key "sx", "sy" or "sz". The value is metres from the listener's ears (docs/stage-space.md);
// the lane's travel is al::stage::laneToMetres. For the engine it is a knob of the track's 'stage' device (scene.h).
int stageAxis(const std::string& key) { return key == "x" ? 0 : key == "y" ? 1 : 2; }
Knob stageKnob(const Value& T, const Value& t, int ti, const std::string& id, const std::string& key) {
  Knob k;
  if (text(t.get("kind")) == "return") return k;
  k.kind = Knob::Stage;
  k.pid = "t:" + id + ":" + key;
  k.track = id; k.key = key.substr(1); k.ti = ti;
  k.device = "Stage";
  k.label = key == "sx" ? "Left / right" : key == "sy" ? "Front / back" : "Height";
  k.value = num(t.get("sp"), k.key.c_str(), key == "sx" ? fm::scene::kStageX : key == "sy" ? fm::scene::kStageY : fm::scene::kStageZ);
  const fm::scene::Builder b(fm::objWith(fm::emptyObj(), fm::key("tracks"), T));
  k.fx = b.staged(t) ? fm::scene::Builder::stageFxAt(t) : -1;
  return k;
}
// the track's own Gain and Width: for the engine two 'util' devices of the scene, found by their ids (scene.h)
const dev::ParamDef& ownDef(bool gain) {
  static const dev::ParamDef defs[2] = {
      [] { dev::ParamDef d; d.k = "width"; d.label = "Width"; d.unit = "%"; d.lo = 0; d.hi = 200; d.def = 100; d.tip = "How wide the track is: 0 % is mono, 100 % as it was made"; return d; }(),
      [] { dev::ParamDef d; d.k = "gain"; d.label = "Gain"; d.unit = "dB"; d.lo = -24; d.hi = 24; d.def = 0; d.tip = "How loud the track goes into its devices"; return d; }()};
  return defs[gain];
}
Knob ownKnob(const Value& t, int ti, const std::string& id, const std::string& key) {
  using B = fm::scene::Builder;
  Knob k;
  k.kind = Knob::Own;
  k.pid = "t:" + id + ":" + key;
  k.track = id; k.key = key; k.ti = ti;
  k.def = &ownDef(key == "gain");
  k.label = k.def->label;
  k.front = key == "gain" && B::gainFront(t);
  k.value = key == "gain" ? B::ownGain(t) : num(t, "width", 100);
  const B b(fm::objWith(fm::emptyObj(), fm::key("tracks"), fm::makeArr({t})));
  k.fx = (k.front ? b.ownBefore(t) : b.ownBehind(t)) ? 0 : -1;
  return k;
}
Knob deviceKnob(int ti, const std::string& id, const dev::DeviceDef& d, const dev::ParamDef& q, const std::string& fxId, int fx, const Value& vals) {
  Knob k;
  k.kind = d.inst ? Knob::Inst : Knob::Fx;
  k.pid = d.inst ? "i:" + id + ":" + q.k : "f:" + id + ":" + fxId + ":" + q.k;
  k.track = id; k.key = q.k; k.ti = ti; k.fx = fx;
  k.label = q.label; k.device = d.name; k.def = &q;
  k.value = paramValue(vals, q);
  return k;
}
// a plug-in's Gain, Mix or cuts: the chain's, not the plug-in's, so the song has its value
const dev::ParamDef* plugCommon(const Value& dv, bool inst, const std::string& key) {
  const dev::DeviceDef* def = key.size() == 2 || key.size() == 3 ? dev::defOf(dv, inst) : nullptr;
  if (def) for (const dev::ParamDef* q : def->common()) if (q->k == key) return q;
  return nullptr;
}
// a parameter of a plug-in; devs: the instrument or the effect as the song has it
Knob plugKnobOf(int ti, const std::string& id, const Value& devs, const dev::ParamDef& q, bool inst, const std::string& fxId, int fx) {
  Knob k;
  const Value p = dev::songPlug(devs);
  k.plug = text(p.get("key"));
  k.kind = inst ? Knob::Inst : Knob::Fx;
  k.pid = inst ? "i:" + id + ":" + q.k : "f:" + id + ":" + fxId + ":" + q.k;
  k.track = id; k.key = q.k; k.ti = ti; k.fx = fx;
  k.label = q.label; k.device = text(p.get("name")); k.def = &q;
  const dev::PlugFace* f = dev::plugFace(k.plug);
  k.value = q.def;
  k.known = false;
  if (f && f->def) {
    auto b = f->base.find(q.k), v = f->v.find(q.k);
    k.known = b != f->base.end() || v != f->v.end();
    if (k.known) k.value = b != f->base.end() ? b->second : v->second;
  }
  return k;
}
// a dial of a modulator; key: a dial's, or "d@<knob>" of one of its routes
Knob modKnob(const Value& T, int ti, const std::string& id, const Value& M, int mi, const std::string& key) {
  Knob k;
  const Value m = M.at((size_t)mi);
  const std::string type = text(m.get("type"));
  const ModDial* q = modDial(type, key);
  if (!q) return k;
  k.label = q->def.label;
  if (key.size() > 2 && key[1] == '@') {
    const std::string to = key.substr(2);
    bool has = false;
    for (size_t r = 0; r < m.get("routes").size(); ++r) has = has || text(m.get("routes").at(r).get("pid")) == to;
    if (!has) return k;
    const Knob t = findKnob(T, to);
    k.label += " on " + (t ? t.name() : to);
  }
  k.kind = Knob::Mod;
  k.pid = modPid(id, text(m.get("id")), key);
  k.track = id; k.key = key; k.ti = ti; k.mod = type;
  k.device = modTypeName(type) + " " + std::to_string(mi + 1);
  k.def = &q->def;
  k.value = modDialValue(m, key);
  return k;
}
bool noteDial(const Knob& k) { return k.kind == Knob::Mod && k.key == "sync"; }
std::string fxIdOf(const Value& f, size_t i) { return f.get("id").isStr() ? text(f.get("id")) : "fx" + std::to_string(i); }

// the engine's formulas (core/mod_graph.h), for the dot on the dial
double hsh(double k, double sd) { double x = std::sin(k * 12.9898 + sd * 78.233) * 43758.5453; return (x - std::floor(x)) * 2 - 1; }
double smo(double c, double sd) { double k = std::floor(c), ph = c - k, a = hsh(k - 1, sd), z = hsh(k, sd); return a + (z - a) * (.5 - .5 * std::cos(ph * kPi)); }
double depthOf(const Value& r) { return std::clamp(num(r, "d", 0.35), -1.0, 1.0); }
bool uniOf(const std::string& ty, const Value& p) { return ty == "steps" ? num(p, "bi", 0) == 0 : num(p, "uni", 0) != 0; }
bool withPart(const Value& p) { return (int)num(p, "rt", 0) == 3; }
double periodOf(const std::string& ty, const Value& p) {
  if (ty == "lfo" && num(p, "syn", 1) == 0) return 0;
  const double per = std::max(0.0, num(p, "sync", ty == "lfo" ? 4 : 1));
  return per > 0 || withPart(p) ? per : ty == "lfo" ? 4 : 1;  // 0 = once a part
}
}  // namespace

double taperDb(double n) {
  if (n <= 0) return -60;
  if (n >= 1) return 6;
  for (int i = 1; i < kTaperN; ++i)
    if (n <= kTaper[i][0]) return kTaper[i - 1][1] + (n - kTaper[i - 1][0]) / (kTaper[i][0] - kTaper[i - 1][0]) * (kTaper[i][1] - kTaper[i - 1][1]);
  return 6;
}
double taperPos(double db) {
  if (db <= -60) return 0;
  if (db >= 6) return 1;
  for (int i = 1; i < kTaperN; ++i)
    if (db <= kTaper[i][1]) return kTaper[i - 1][0] + (db - kTaper[i - 1][1]) / (kTaper[i][1] - kTaper[i - 1][1]) * (kTaper[i][0] - kTaper[i - 1][0]);
  return 1;
}
double gainPos(double g) { return g <= 0.001 ? 0 : taperPos(20 * std::log10(g)); }

double Knob::norm(double v) const {
  switch (kind) {
    case Vol: return gainPos(v);
    case Pan: return std::clamp((v + 1) / 2, 0.0, 1.0);
    case Send: return std::clamp(v, 0.0, 1.0);
    case Stage: return al::stage::metresToLane(stageAxis(key), v);
    default: return noteDial(*this) ? noteNorm(mod, v) : def ? std::clamp(def->toNorm(v), 0.0, 1.0) : 0;
  }
}
double Knob::real(double n) const {
  n = std::clamp(n, 0.0, 1.0);
  switch (kind) {
    case Vol: return n <= 0.001 ? 0 : std::pow(10, taperDb(n) / 20);
    case Pan: return n * 2 - 1;
    case Send: return n;
    case Stage: return al::stage::laneToMetres(stageAxis(key), n);
    default: return noteDial(*this) ? modNotes(mod)[(size_t)noteAt(mod, n)].beats : def ? def->fromNorm(n) : n;
  }
}
std::string Knob::text(double n) const {
  char b[32];
  if (kind == Vol) {
    if (n <= 0.001) return "-inf dB";
    std::snprintf(b, sizeof b, "%.1f dB", taperDb(n));
    return b;
  }
  if (kind == Pan) {
    int p = (int)std::lround((n * 2 - 1) * 50);
    if (!p) return "C";
    std::snprintf(b, sizeof b, "%s%d", p < 0 ? "L" : "R", std::abs(p));
    return b;
  }
  if (kind == Stage) {  // "2.4 m left", "middle", "3.0 m behind", "1.2 m high" (height: above the floor)
    const int ax = stageAxis(key);
    const double m = real(n) + (ax == 2 ? al::stage::kEar : 0);
    if (ax != 2 && std::fabs(m) < 0.05) return "middle";
    std::snprintf(b, sizeof b, "%.1f m %s", std::fabs(m), ax == 0 ? (m < 0 ? "left" : "right") : ax == 1 ? (m < 0 ? "behind" : "in front") : "high");
    return b;
  }
  if (!plug.empty()) return dev::plugText(plug, key, n);
  if (noteDial(*this)) return modNotes(mod)[(size_t)noteAt(mod, n)].name;
  if (def) return def->format(real(n));
  std::snprintf(b, sizeof b, "%d %%", (int)std::lround(n * 100));
  return b;
}

std::string pidTrack(const std::string& pid) {
  size_t a = pid.find(':');
  if (a == std::string::npos) return "";
  size_t b = pid.find(':', a + 1);
  return b == std::string::npos ? "" : pid.substr(a + 1, b - a - 1);
}
bool pidUses(const std::string& pid, const std::string& id) {
  if (pidTrack(pid) == id) return true;
  const std::string s = ":sd-" + id;
  return pid.size() > s.size() && pid.compare(pid.size() - s.size(), s.size(), s) == 0;
}

std::string splitLabel(const std::string& pid) {
  const std::string e = pid.size() > 5 ? pid.substr(pid.size() - 5) : "";
  return e == ":panl" ? "Pan left channel (split is off)" : e == ":panr" ? "Pan right channel (split is off)" : pid;
}

Knob findKnob(const Value& T, const std::string& pid) {
  Knob none;
  const std::string id = pidTrack(pid);
  if (id.empty() || pid.size() < id.size() + 4) return none;
  const std::string rest = pid.substr(id.size() + 3);
  const int ti = trackAt(T, id);
  if (ti < 0 || pid[1] != ':') return none;
  Value t = T.at((size_t)ti);
  if (pid[0] == 't') {
    if (rest == "vol" || rest == "pan") return trackKnob(t, ti, id, rest);
    if (rest == "panl" || rest == "panr") return splitOn(t) ? sideKnob(t, ti, id, rest) : none;
    if (rest == "gain" || rest == "width") return ownKnob(t, ti, id, rest);
    if (rest == "sx" || rest == "sy" || rest == "sz") return stageKnob(T, t, ti, id, rest);
    return rest.rfind("sd-", 0) == 0 ? sendKnob(T, ti, id, rest.substr(3)) : none;
  }
  if (pid[0] == 'i') {
    if (const Value p = dev::songPlug(t.get("inst")); p.isObj()) {
      if (const dev::ParamDef* q = plugCommon(t.get("inst"), true, rest)) return deviceKnob(ti, id, *dev::defOf(t.get("inst"), true), *q, "", -1, t.get("inst"));
      const dev::ParamDef* q = dev::plugKnob(text(p.get("key")), rest);
      return q ? plugKnobOf(ti, id, t.get("inst"), *q, true, "", -1) : none;
    }
    const dev::DeviceDef* d = dev::Catalog::get().inst(text(t.get("inst").get("preset")));
    const dev::ParamDef* q = d && d->automates() ? d->param(rest) : nullptr;
    return q ? deviceKnob(ti, id, *d, *q, "", -1, t.get("inst")) : none;
  }
  if (pid[0] == 'm') {
    const size_t c = rest.find(':');
    const Value M = t.get("mods");
    const int mi = c == std::string::npos ? -1 : modIndex(M, rest.substr(0, c));
    return mi < 0 ? none : modKnob(T, ti, id, M, mi, rest.substr(c + 1));
  }
  if (pid[0] != 'f') return none;
  const size_t c = rest.find(':');
  if (c == std::string::npos) return none;
  const std::string fid = rest.substr(0, c), key = rest.substr(c + 1);
  Value F = t.get("fx");
  for (size_t i = 0; i < F.size(); ++i) {
    if (fxIdOf(F.at(i), i) != fid) continue;
    if (const Value p = dev::songPlug(F.at(i)); p.isObj()) {
      const int at = dev::sceneFxIndex(F, (int)i, fm::scene::truthy(t.get("fxByp")));
      if (const dev::ParamDef* q = plugCommon(F.at(i), false, key)) return deviceKnob(ti, id, *dev::defOf(F.at(i), false), *q, fid, at, p);
      const dev::ParamDef* q = dev::plugKnob(text(p.get("key")), key);
      return q ? plugKnobOf(ti, id, F.at(i), *q, false, fid, dev::sceneFxIndex(F, (int)i, fm::scene::truthy(t.get("fxByp")))) : none;
    }
    const dev::DeviceDef* d = dev::Catalog::get().fx(text(F.at(i).get("type")));
    const dev::ParamDef* q = d && d->automates() ? d->param(key) : nullptr;
    return q ? deviceKnob(ti, id, *d, *q, fid, dev::sceneFxIndex(F, (int)i, fm::scene::truthy(t.get("fxByp"))), F.at(i).get("p")) : none;
  }
  return none;
}

Value knobTracks(const Value& song, const std::string& pid) {
  return pidTrack(pid) == dev::kMasterId ? dev::tracksAndMaster(song) : song.get("tracks");
}

std::vector<Knob> knobsOf(const Value& T, int ti, bool mainFirst) {
  std::vector<Knob> o;
  if (ti < 0 || (size_t)ti >= T.size()) return o;
  Value t = T.at((size_t)ti);
  const std::string id = text(t.get("id"));
  o.push_back(trackKnob(t, ti, id, "vol"));
  o.push_back(trackKnob(t, ti, id, "pan"));
  if (splitOn(t)) for (const char* key : {"panl", "panr"}) o.push_back(sideKnob(t, ti, id, key));
  for (const char* key : {"gain", "width"}) o.push_back(ownKnob(t, ti, id, key));
  if (text(t.get("kind")) != "return")
    for (size_t i = 0; i < T.size(); ++i)
      if (text(T.at(i).get("kind")) == "return")
        if (Knob k = sendKnob(T, ti, id, text(T.at(i).get("id")))) o.push_back(std::move(k));
  if (fm::scene::truthy(t.get("sp").get("on")))  // in the Stage's room: where it stands can be drawn and recorded as lanes
    for (const char* key : {"sx", "sy", "sz"})
      if (Knob k = stageKnob(T, t, ti, id, key)) o.push_back(std::move(k));
  const dev::Catalog& cat = dev::Catalog::get();
  auto dials = [&](const dev::DeviceDef& d) {
    if (mainFirst) return dev::dialOrder(d);
    std::vector<const dev::ParamDef*> r;
    for (const dev::ParamDef& q : d.params) r.push_back(&q);
    return r;
  };
  auto plugKnobs = [&](const Value& d, bool inst, const std::string& fxId, int fx) {
    if (!dev::songPlug(d).isObj()) return false;
    if (const dev::DeviceDef* def = dev::defOf(d, inst)) {
      for (const dev::ParamDef& q : def->params) o.push_back(plugKnobOf(ti, id, d, q, inst, fxId, fx));
      for (const dev::ParamDef* q : def->common()) o.push_back(deviceKnob(ti, id, *def, *q, fxId, fx, inst ? d : dev::songPlug(d)));
    }
    return true;
  };
  if (t.get("inst").isObj() && !plugKnobs(t.get("inst"), true, "", -1))
    if (const dev::DeviceDef* d = cat.inst(text(t.get("inst").get("preset"))); d && d->automates()) {
      for (const dev::ParamDef* q : dials(*d))
        if (q->k.find(':') == std::string::npos)  // "pad:tune": the dials of the drum pad selected now, no knob of their own
          o.push_back(deviceKnob(ti, id, *d, *q, "", -1, t.get("inst")));
      for (const dev::ParamDef* q : d->common()) o.push_back(deviceKnob(ti, id, *d, *q, "", -1, t.get("inst")));
    }
  Value F = t.get("fx");
  for (size_t i = 0; i < F.size(); ++i)
    if (plugKnobs(F.at(i), false, fxIdOf(F.at(i), i), dev::sceneFxIndex(F, (int)i, fm::scene::truthy(t.get("fxByp"))))) continue;
    else if (const dev::DeviceDef* d = cat.fx(text(F.at(i).get("type"))); d && d->automates()) {
      const int at = dev::sceneFxIndex(F, (int)i, fm::scene::truthy(t.get("fxByp")));
      for (const dev::ParamDef* q : dials(*d)) o.push_back(deviceKnob(ti, id, *d, *q, fxIdOf(F.at(i), i), at, F.at(i).get("p")));
      for (const dev::ParamDef* q : d->common()) o.push_back(deviceKnob(ti, id, *d, *q, fxIdOf(F.at(i), i), at, F.at(i).get("p")));
    }
  const Value M = t.get("mods");
  for (size_t i = 0; i < M.size(); ++i) {
    const Value m = M.at(i);
    for (const ModDial& q : modDials(text(m.get("type")))) if (modDialShows(m, q)) o.push_back(modKnob(T, ti, id, M, (int)i, q.def.k));
    for (size_t r = 0; r < m.get("routes").size(); ++r)
      for (const char* k : {"d@", "c@", "s@"}) if (modDial(text(m.get("type")), k + std::string("x"))) if (Knob d = modKnob(T, ti, id, M, (int)i, k + text(m.get("routes").at(r).get("pid")))) o.push_back(std::move(d));
  }
  return o;
}

bool modOff(const Value& m) { return num(m, "off", 0) != 0; }

ModTwist modTwist(const Value& m) {
  const std::string_view how = m.get("p").get("how").str();
  const std::string ty = text(m.get("type"));
  ModTwist t;
  if (how.empty() || !modCopies(ty)) return t;
  t.up = how == "up";
  if (how == "fast" && ty != "side" && ty != "prs") t.fast = 2;
  if (how == "later") { t.later = std::clamp(num(m.get("p"), "by", .25), 0.0, 1.0); t.most = modLater(ty); }
  return t;
}
double keySpan(const Knob& k) { return k.def && k.def->unit != "ct" ? tmSpan(k) : 0; }
int modKeyed(const Value& m) {
  const std::string_view t = m.get("type").str();
  return t == "lfo" || t == "rnd" || t == "steps" || t == "env" ? std::clamp((int)num(m.get("p"), "key", 0), 0, 2) : 0;
}

ModWave::ModWave(const Value& m, bool plain) {
  const std::string ty = text(m.get("type"));
  const Value p = m.get("p");
  fType = ty == "pass" ? Pass : ty == "steps" ? Steps : ty == "lfo" ? Lfo : ty == "rnd" ? Rnd : None;
  if (fType == None) return;
  fN = fType == Pass ? std::clamp((int)std::lround(num(p, "n", 4)), 2, 64) : std::clamp((int)std::lround(num(p, "n", 16)), 2, 16);
  fSh = fType == Pass ? num(p, "mode", 0) != 0 : (int)(fType == Lfo ? num(p, "sh", 0) : num(p, "mode", 1));
  if (fType == Pass) return;
  fGl = num(p, "gl", 0);
  fSd = modSeed(m);
  fPh = fType == Lfo ? num(p, "ph", 0) : 0;
  fSa = num(p, "sa", al::shop::kShape);
  fUni = uniOf(ty, p);
  const Value st = p.get("st");
  for (size_t i = 0; i < 16 && i < st.size(); ++i) fSt[i] = st.at(i).isNum() ? st.at(i).num() : 0;
  if (!plain) fPar = modShop(m);
  const ModTwist t = modTwist(m);
  fFast = t.fast; fLater = t.later * t.most; fUp = t.up;
}
double ModWave::wave(double x) const {
  if (fType == Steps) {
    const double k = std::floor(x), fr = x - k;
    const int s = (int)((((long long)k % fN) + fN) % fN);
    return (fr < 1 - fGl || fGl == 0 ? fSt[s] : fSt[s] + (fSt[(s + 1) % fN] - fSt[s]) * ((fr - (1 - fGl)) / fGl)) * 2 - 1;
  }
  const double c = x + fPh, k = std::floor(c), ph = c - k;
  if (fType == Rnd) return fSh == 0 ? hsh(k, fSd) : fSh == 1 ? smo(c, fSd) : std::clamp(.65 * smo(c, fSd) + .45 * smo(c * 2.71 + 17.3, fSd + 7), -1.0, 1.0);
  switch (fSh) {
    case 0: return std::sin(ph * 2 * kPi);
    case 1: return 1 - 4 * std::fabs(ph - .5);
    case 2: return ph * 2 - 1;
    case 3: return 1 - ph * 2;
    case 4: return ph < .5 ? 1 : -1;
    case 5: return hsh(k, fSd);
    case 6: return smo(c, fSd);
    default: return al::shop::shape(std::min(fSh - 7, al::shop::SHAPES - 1), ph, (long long)k, fSa, (unsigned)(int)fSd);
  }
}
double ModWave::at(double x) {
  if (fType == None) return 0;
  if (fType == Pass) {  // x: the rounds before this one
    const int k = std::max(0, (int)std::lround(x));
    return double(fSh ? k % fN : std::min(k, fN - 1)) / (fN - 1);
  }
  double v = fShop.at([this](double t) { return wave(t); }, x * fFast - fLater, fPar);
  if (fUni) v = v * .5 + .5;
  return fUp ? -v : v;
}
double modAt(const Value& m, double x) { return ModWave(m).at(x); }

bool modByPart(const Value& m) { return text(m.get("type")) == "pass" || withPart(m.get("p")); }

double modCycles(const Value& m, double beat, const PartAt* part) {
  const std::string ty = text(m.get("type"));
  const Value p = m.get("p");
  if (ty == "pass") return part && part->len > 0 ? part->round - 1 : 0;
  if ((ty == "lfo" || ty == "rnd" || ty == "steps") && withPart(p)) {
    if (ty == "lfo" && num(p, "syn", 1) == 0) return -1;
    const double per = periodOf(ty, p), len = part && part->len > 0 ? part->len : 4;
    return (beat - (part ? part->a : 0)) / (per > 0 ? per : len);
  }
  if ((ty != "lfo" && ty != "rnd" && ty != "steps") || (int)num(p, "rt", 0) != 0) return -1;
  const double per = periodOf(ty, p);
  return per > 0 ? beat / per : -1;
}

std::string pressureKnob(const Value& tracks, int track) {
  const Value inst = tracks.at((size_t)track).get("inst");
  const std::string ty = text(inst.get("preset"));
  if (ty.empty() || dev::songPlug(inst).isObj() || ty == "vst3" || ty == "drums" || ty == "pno") return "";  // a plug-in hears the pressure itself, a piano can't be pressed on
  std::vector<std::string> want;
  if (ty == "fila" || ty == "rmat" || ty == "latt") {
    const std::string x = text(inst.get("exc"));
    want = {x == "Bow" || x == "Breath" ? "bpres" : "bright", "hard"};
  } else if (ty == "acen") want = {"charge"};
  else if (ty == "growl") want = {"mouth"};
  else if (ty == "vxsyn" || ty == "cortex") want = {"vib"};
  else want = {"cutoff", "cut", "fc", "bright", "tone", "ei", "mtilt", "hard"};
  const std::vector<Knob> all = knobsOf(tracks, track);
  for (const std::string& w : want) for (const Knob& k : all) if (k.pid.rfind("i:", 0) == 0 && k.key == w) return k.pid;
  return "";
}

// Is it played as a kit, 16 pads and steps? Fortuan's own kits are; a plug-in or an empty track when its name says so. Whole words:
// "Instrument" has "rum" in it.
bool playsAsKit(const std::string& preset, const std::string& name) {
  if (preset == "drums" || preset == "vxkit") return true;
  if (!preset.empty() && preset != "vst3") return false;
  std::string w;
  for (char c : name + " ") {
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    if (c >= 'a' && c <= 'z') { w += c; continue; }
    if (w == "drum" || w == "drums" || w == "kit" || w == "kits") return true;
    w.clear();
  }
  return false;
}

ModReach modReach(const Value& track, const std::string& pid, double beat, double sec, double bps, const PartAt* part) {
  ModReach o;
  const Value M = modsReal(track.get("mods"));
  bool known = true, drawn = true;
  double rough = 0;                                   // the parts of `now` the app only knows roughly
  struct Run { ModWave w; double d, x, perB; };      // an LFO, Random or Steps: its depth, cycles now, beats a cycle
  std::vector<Run> runs;
  for (size_t i = 0; i < M.size(); ++i) {
    Value m = M.at(i), R = m.get("routes"), p = m.get("p");
    if (modOff(m)) continue;
    for (size_t r = 0; r < R.size(); ++r) {
      if (text(R.at(r).get("pid")) != pid) continue;
      const std::string ty = text(m.get("type"));
      if (ty == "morph") {
        double lo, hi;
        mpReach(m, pid, lo, hi);
        o.any = true;
        o.lo += lo; o.hi += hi;
        o.now += mpValue(m, pid, num(p, "px", .5), num(p, "py", .5));
        continue;
      }
      const ModTwist twist = modTwist(m);
      const double d = depthOf(R.at(r)) * num(p, "amt", 1);
      double a = -1, b = 1;
      if (ty == "env" || ty == "prs") a = 0;
      else if (ty == "side") { const bool inv = num(p, "inv", 1) != 0; a = inv ? -1 : 0; b = inv ? 0 : 1; }
      else if (ty == "vmap") a = vmOut(m, r).at == al::vmap::DIST || vmOut(m, r).at == al::vmap::SPEED ? 0 : -1;
      else if (ty == "sigil") a = sgOut(m, r).at == al::sigil::DIST ? 0 : -1;
      else if (ty == "tide") a = tmOut(m, r).at == al::tidemod::OVER ? 0 : -1;
      else if (ty == "weather") a = al::weather::oneWay(wtOut(m, r).at) ? 0 : -1;
      else if (ty == "web") a = al::web::oneWay(wbOut(m, r).at) ? 0 : -1;
      else if (ty == "pass" || uniOf(ty, p)) a = 0;
      if (const al::shop::Par S = modShop(m); S.f[0] == al::shop::SPRING || S.f[1] == al::shop::SPRING) { const bool one = a >= 0; a = one ? .5 - al::shop::kMost / 2 : -al::shop::kMost; b = one ? .5 + al::shop::kMost / 2 : al::shop::kMost; }
      if (twist.up) { std::swap(a, b); a = -a; b = -b; }
      const double c = ty == "sigil" ? sgOut(m, r).c : ty == "tide" ? tmOut(m, r).c : ty == "weather" ? wtOut(m, r).c : ty == "web" ? wbOut(m, r).c : 0;
      o.any = true;
      o.lo += std::min(a * d, b * d) + c;
      o.hi += std::max(a * d, b * d) + c;
      if (ty == "sigil") {
        const SgOut out = sgOut(m, r);
        const double v = al::sigil::value(sgPlace(m, &out, beat, std::max(0.0, sec)), out.at) * d + c;
        if ((int)num(p, "rt", 0) == 0 && num(p, "pu", 0) <= 0) o.now += v; else { rough += v; known = false; }
        continue;
      }
      if (ty == "tide") {  // (In key: the engine tells, it knows the knob)
        const double v = tmValue(m, tmOut(m, r), beat, std::max(0.0, sec));
        if ((int)num(p, "rt", 0) == 0 && num(p, "st", 0) <= 0 && num(p, "key", 0) == 0) o.now += v; else { rough += v; known = false; }
        continue;
      }
      if (ty == "weather") {
        const double v = wtValue(m, wtOut(m, r), beat, std::max(0.0, sec)) * d + c;
        if ((int)num(p, "rt", 0) == 0) o.now += v; else { rough += v; known = false; }
        continue;
      }
      if (ty == "web") {  // springs: only the engine knows, and the picture while it is pulled
        const auto D = al::web::desk(text(m.get("id")));
        const WbOut out = wbOut(m, r);
        const int kn = std::min(out.kn, wbKnots(p) - 1);
        known = false;
        if (D->fresh()) rough += al::web::value(D->x[kn].load(), D->y[kn].load(), out.at) * d + c; else drawn = false;
        continue;
      }
      if (ty == "vmap") {
        const al::vmap::Par P = vmPar(m);
        const VmOut out = vmOut(m, r);
        auto t = sec >= 0 ? al::vmap::find(P) : nullptr;
        if (t) o.now += al::vmap::value(P, t->at(sec, out.pt), out.at) * d;
        else known = drawn = false;
        continue;
      }
      if (ty == "pass") { o.now += modAt(m, modCycles(m, beat, part)) * d; continue; }
      const bool mine = withPart(p);
      double per = periodOf(ty, p), from = 0;
      if (mine && (ty == "lfo" || ty == "rnd" || ty == "steps")) {
        from = part ? part->a : 0;
        if (per <= 0) per = ty == "lfo" && num(p, "syn", 1) == 0 ? (bps > 0 ? bps / std::max(0.001, num(p, "hz", 1)) : 0) : part && part->len > 0 ? part->len : 4;
      }
      if (ty == "env" || ty == "side" || ty == "prs") { known = drawn = false; continue; }  // they follow the sound and the hands: only the engine knows
      const bool exact = per > 0 && (mine || (int)num(p, "rt", 0) == 0);
      const double hz = std::max(0.001, num(p, "hz", 1));
      if (!exact) known = false;
      if (per <= 0 && (bps <= 0 || sec < 0)) { drawn = false; continue; }
      const double x = per > 0 ? (beat - from) / per : sec * hz;
      if (modKeyed(m) && keySpan(findKnob(fm::makeArr({track}), pid)) > 0) known = false;  // in steps of the notes: the engine tells, it knows which one was played
      runs.push_back({ModWave(m), d, x, per > 0 ? per : bps / hz});
      const double v = runs.back().w.at(x) * d;
      if (exact) o.now += v; else rough += v;
    }
  }
  bool moved = false;  // something moves a modulator of this track: only the engine knows
  for (size_t i = 0; o.any && i < M.size() && !moved; ++i) {
    const Value R = M.at(i).get("routes");
    for (size_t r = 0; r < R.size(); ++r) moved = moved || R.at(r).get("pid").str().rfind("m:", 0) == 0;
  }
  if (o.any && (!known || moved))
    if (auto w = al::modWatch(pid, false); w && w->fresh()) {  // the engine is at it: its own number
      o.now = w->v[0].load();
      o.live = o.shown = true;
      return o;
    }
  o.live = o.any && known && !moved;
  o.shown = o.any && drawn;
  if (o.shown && !o.live) o.now += rough;
  if (o.shown && !runs.empty()) {
    double span = 0;
    for (auto& r : runs) span = std::max(span, r.perB);
    span = std::clamp(span, 0.0625, 16.0);
    o.wave = true;
    for (int i = 0; i < ModReach::kWave; ++i) {
      const double off = (double(i) / (ModReach::kWave - 1) - 0.5) * span;
      double v = 0;
      for (auto& r : runs) v += r.w.at(r.x + off / r.perB) * r.d;
      o.w[i] = (float)v;
    }
  }
  return o;
}

namespace {
// what the engine needs to know to write a modulator down
struct ModText {
  const Value& T;
  int ti;
  std::string id;
  Value M;
  double secs, beats;
  const LaneText& lane;
  bool inner = false;                 // some modulator of the track moves a dial of another
  std::vector<std::string> on = {};   // the ones being written: none moves itself in the end

  std::string list(const std::string& pid, bool top) {
    std::string o;
    for (size_t i = 0; i < M.size(); ++i) {
      const Value m = M.at(i), R = m.get("routes");
      const std::string mid = text(m.get("id"));
      if (modOff(m) || std::count(on.begin(), on.end(), mid)) continue;
      for (size_t r = 0; r < R.size(); ++r) {
        if (text(R.at(r).get("pid")) != pid) continue;
        on.push_back(mid);
        const std::string e = one(m, r, top);
        on.pop_back();
        if (!e.empty()) o += (o.empty() ? "" : ",") + e;
      }
    }
    return o;
  }
  // the dials of m that a lane or a modulator moves; pid: the knob this route goes to
  std::string moved(const Value& m, const std::string& pid, bool* depth) {
    if (on.size() > 4) return "";
    std::string o;
    const std::string type = text(m.get("type")), mid = text(m.get("id")), from = text(m.get("from"));  // from: a copy's dials are the first one's
    auto look = [&](const std::string& key, const ModDial& q) {
      const std::string p = modPid(id, key[1] == '@' || key == "by" || from.empty() ? mid : from, key), L = lane ? lane(p) : "", by = inner ? list(p, false) : "";
      if (L.empty() && by.empty()) return;
      if (key[1] == '@' && key[0] == 'd') *depth = true;
      Knob k;
      k.kind = Knob::Mod; k.mod = type; k.key = key; k.def = &q.def;
      o += (o.empty() ? "" : ",") + ("{\"k\":" + jstr(q.eng));
      if (L.find("\"b\":") == std::string::npos) o += ",\"b\":" + jnum(k.norm(modDialValue(m, key)));
      if (!L.empty()) o += "," + L;
      if (q.notes) {
        o += ",\"list\":[";
        for (size_t i = 0; i < modNotes(type).size(); ++i) o += (i ? "," : "") + jnum(modNotes(type)[i].beats);
        o += "]";
      } else {
        o += ",\"lo\":" + jnum(q.def.lo) + ",\"hi\":" + jnum(q.def.hi);
        if (q.def.log) o += ",\"log\":1";
      }
      if (!by.empty()) o += ",\"mods\":[" + by + "]";
      o += "}";
    };
    for (const ModDial& q : modDials(type)) if (modDialShows(m, q)) look(q.def.k, q);
    for (const char* k : {"d@", "c@", "s@"}) if (const ModDial* q = modDial(type, k + pid)) look(k + pid, *q);
    return o;
  }
  std::string one(const Value& m, size_t r, bool top) {
    const Value R = m.get("routes"), p = m.get("p");
    const std::string ty = text(m.get("type")), pid = text(R.at(r).get("pid"));
    std::string e = "{\"t\":";
    auto n = [&](const char* k, double v) { e += std::string(",\"") + k + "\":" + jnum(v); };
    double d = depthOf(R.at(r));
    bool depth = false;
    const std::string pm = moved(m, pid, &depth);
    if (ty == "lfo" || ty == "rnd" || ty == "steps") {
      e += ty == "lfo" ? "0" : ty == "rnd" ? "1" : "2";
      const double per = periodOf(ty, p);
      n("per", per);
      if (per <= 0 && ty == "lfo" && num(p, "syn", 1) == 0) n("hz", std::max(0.001, num(p, "hz", 1)));
      if (ty == "lfo") { n("sh", num(p, "sh", 0)); n("ph", num(p, "ph", 0)); }
      if (ty == "rnd") n("mode", num(p, "mode", 1));
      if (ty == "lfo" && num(p, "sh", 0) >= 7) n("sa", num(p, "sa", al::shop::kShape));
      const al::shop::Par S = modShop(m);
      if (ty == "steps" && S.on()) n("sd", modSeed(m));  // Dice throws by it
      for (int i = 0; i < 2; ++i) if (S.f[i]) { n(i ? "f2" : "f1", S.f[i]); n(i ? "v2" : "v1", S.a[i]); }
      if (ty == "steps") {
        n("n", std::round(num(p, "n", 16))); n("gl", num(p, "gl", 0)); n("bi", uniOf(ty, p) ? 0 : 1);
        Value st = p.get("st");
        e += ",\"st\":[";
        for (int s = 0; s < 16; ++s) e += (s ? "," : "") + jnum((size_t)s < st.size() && st.at((size_t)s).isNum() ? st.at((size_t)s).num() : 0);
        e += "]";
      } else { n("uni", uniOf(ty, p) ? 1 : 0); n("sd", modSeed(m)); }
      n("rt", num(p, "rt", 0));
    } else if (ty == "pass") {
      e += "\"pass\"";
      n("n", std::clamp(std::round(num(p, "n", 4)), 2.0, 64.0)); n("mode", num(p, "mode", 0) != 0 ? 1 : 0);
    } else if (ty == "env") {
      e += "\"env\"";
      n("a", num(p, "a", 10)); n("dc", num(p, "d", 200)); n("su", num(p, "s", .6)); n("rl", num(p, "r", 300));
      if (const double lp = num(p, "loop", 0); lp > 0) n("loop", std::min(2.0, lp));
    } else if (ty == "side") {
      e += "\"side\"";
      n("th", num(p, "th", -40)); n("at", num(p, "at", 5)); n("rl", num(p, "rl", 120)); n("inv", num(p, "inv", 1) != 0 ? 1 : 0);
    } else if (ty == "prs") {  // the old app's feel: 0 as the Settings said (even), 1 soft, 2 even, 3 firm
      e += "\"press\"";
      const int feel = std::clamp((int)num(p, "cv", 2), 0, 3);
      n("sh", feel ? feel - 1 : 1); n("rl", num(p, "sm", 30));
    } else if (ty == "vmap") {
      if (r >= kVmOutputs) return "";
      e += "\"vmap\"";
      double v[al::vmap::Par::COUNT];
      vmPar(m).put(v);
      e += ",\"vp\":[";
      for (int k = 0; k < al::vmap::Par::COUNT; ++k) e += (k ? "," : "") + jnum(v[k]);
      e += "]";
      const VmOut out = vmOut(m, r);
      n("pt", out.pt); n("vat", out.at);
      n("len", (std::ceil(std::max(0.0, secs) / 60) + 1) * 60);  // whole minutes: a longer clip rarely changes the list
    } else if (ty == "sigil") {
      if (r >= kVmOutputs) return "";
      e += "\"sigil\"";
      const SgOut out = sgOut(m, r);
      const al::sigil::Look L = sgLook(p);
      const bool syn = num(p, "syn", 1) != 0;
      n("per", syn ? std::max(.01, num(p, "sync", 4)) : 0);
      if (!syn) n("hz", std::max(.001, num(p, "hz", .5)));
      n("rt", num(p, "rt", 0)); n("dir", sgDir(p)); n("ph", num(p, "ph", 0)); n("tu", num(p, "turn", 0)); n("pu", num(p, "pu", 0));
      n("ang", L.ang); n("size", L.size); n("str", L.str); n("ro", L.ro); n("re", L.re); n("mo", L.mo); n("sk", L.sk);
      for (char w : {'a', 'b'}) {
        const std::string sh = text(p.get(w == 'b' ? "sb" : "sa"));
        if (w == 'b' && sgShapeName(p, 'b').empty()) continue;
        e += std::string(",\"") + w + "\":";
        if (sh == "own") {
          e += "[";
          const std::vector<double> xy = sgPoints(p, w);
          for (size_t i = 0; i < xy.size(); ++i) e += (i ? "," : "") + jnum(xy[i]);
          e += "]";
        } else {
          int k = 0;
          for (int i = 0; i < al::sigil::KINDS; ++i) if (sh == kSgShapes[i].id) k = i;
          e += std::to_string(k);
        }
      }
      n("val", out.at); n("mul", std::exp2(out.x)); n("ah", out.s); n("oc", out.c);
      depth = true;
      if (top) e += ",\"m\":" + jstr(text(m.get("id")));
    } else if (ty == "tide") {
      if (r >= kVmOutputs) return "";
      e += "\"tide\"";
      const TmOut out = tmOut(m, r);
      const al::tidemod::Sea S = tmSea(p);
      const bool syn = num(p, "syn", 1) != 0;
      n("per", syn ? std::max(.01, num(p, "sync", 4)) : 0);
      if (!syn) n("hz", std::max(.001, num(p, "hz", .25)));
      n("rt", num(p, "rt", 0)); n("dir", p.get("dir").str() == "l" ? 1 : 0); n("ph", num(p, "ph", 0)); n("hits", p.get("by").str() == "s" ? 1 : 0);
      n("wa", S.w.waves); n("wr", S.w.ripple); n("wd", S.w.deep); n("wb", S.w.reflect); n("wl", S.level); n("wq", S.steps);
      n("ws", S.stones); n("wp", S.where); n("wv", S.speed); n("wc", S.calm);
      if (const double span = num(p, "key", 0) != 0 && tmScale() ? tmSpan(findKnob(T, pid)) : 0; span > 0) { n("span", span); n("scale", tmScale()); }
      n("val", out.at); n("ah", out.s); n("oc", out.c);
      depth = true;
      if (top) e += ",\"m\":" + jstr(text(m.get("id")));
    } else if (ty == "weather") {
      if (r >= kVmOutputs) return "";
      e += "\"weather\"";
      const WtOut out = wtOut(m, r);
      const al::weather::Look L = wtLook(p);
      const bool syn = num(p, "syn", 1) != 0;
      n("per", syn ? std::max(.01, num(p, "sync", 16)) : 0);
      if (!syn) n("hz", std::max(.001, num(p, "hz", .1)));
      n("rt", num(p, "rt", 0)); n("sd", wtSky(p)); n("ph", num(p, "ph", 0)); n("dg", num(p, "dg", .25)); n("dl", num(p, "dlen", .4)); n("lo", num(p, "lo", 0));
      n("sto", L.storm); n("rn", L.rain); n("gu", L.gust); n("px", L.px); n("py", L.py);
      n("val", out.at); n("ah", out.s); n("oc", out.c);
      if (pm.empty()) n("lb", (std::ceil(std::max(0.0, beats) / 64) + 1) * 64);
      depth = true;
      if (top) e += ",\"m\":" + jstr(text(m.get("id")));
    } else if (ty == "web") {
      if (r >= kWbOutputs) return "";
      e += "\"web\"";
      const WbOut out = wbOut(m, r);
      const bool syn = num(p, "syn", 1) != 0;
      const std::string by = text(p.get("by"));
      n("per", syn ? std::max(.05, num(p, "sync", 1)) : 0);
      if (!syn) n("hz", std::max(.01, num(p, "hz", 2)));
      n("net", wbKind(p)); n("n", wbKnots(p)); n("kn", out.kn); n("val", out.at); n("oc", out.c);
      n("sw", num(p, "sw", 4)); n("ho", num(p, "ho", .5)); n("wi", num(p, "wi", 0)); n("pl", num(p, "pl", .6));
      n("gk", num(p, "gk", 0)); n("gx", num(p, "gx", 0)); n("gy", num(p, "gy", 0)); n("pk", num(p, "pk", -1));
      if (by == "n") n("rt", 1); else if (by == "s") e += ",\"by\":\"s\""; else n("pg", num(p, "pg", 0));
      depth = true;
      e += ",\"m\":" + jstr(text(m.get("id")));
    } else if (ty == "morph") {  // r: past its routes for a choice (morphChoices), then the engine asks for the closest dot
      e += "\"morph\"";
      const al::morph::Pad P = mpPad(p);
      if (!P.n) return "";
      const Value dots = p.get("dots");
      const std::string key = mpKey(m, pid);
      const double o = num(p.get("o").get("v"), key.c_str(), 0);
      e += ",\"pt\":[";
      for (int i = 0; i < P.n; ++i) e += (i ? "," : "") + jnum(P.x[i]) + "," + jnum(P.y[i]);
      e += "]";
      if (r >= R.size()) n("val", 1);
      else {
        e += ",\"mv\":[";
        for (int i = 0; i < P.n; ++i) e += (i ? "," : "") + jnum(num(dots.at((size_t)i).get("v"), key.c_str(), o));
        e += "]";
        n("mo", o);
      }
      n("px", num(p, "px", .5)); n("py", num(p, "py", .5));
      d = 1;
    } else return "";
    if (ty == "side" || ty == "sigil" || ty == "tide" || ty == "web") if (const std::string src = text(p.get("src")); trackAt(T, src) >= 0) e += ",\"src\":" + jstr(src);  // else its own track
    n("amt", num(p, "amt", 1));
    if (const ModTwist t = modTwist(m); p.get("how").isStr()) {
      if (t.up) n("up", 1);
      if (t.fast != 1) n("fast", t.fast);
      if (p.get("how").str() == "later") { n("la", t.later); n("lk", t.most); }
    }
    if (top && modKeyed(m) && keySpan(findKnob(T, pid)) > 0) n("key", modKeyed(m));
    if (depth) { n("od", d); d = 1; }
    n("d", d);
    if (!pm.empty()) { n("lb", (std::ceil(std::max(0.0, beats) / 64) + 1) * 64); e += ",\"pm\":[" + pm + "]"; }
    return e + ",\"on\":" + jstr(id) + "}";
  }
};
}  // namespace

std::string modsJson(const Value& T, int ti, const std::string& pid, double secs, double beats, const LaneText& lane) {
  if (ti < 0 || (size_t)ti >= T.size()) return "";
  const Value t = T.at((size_t)ti);
  ModText w{T, ti, text(t.get("id")), modsReal(t.get("mods")), secs, beats, lane};
  for (size_t i = 0; i < w.M.size(); ++i) {
    const Value R = w.M.at(i).get("routes");
    for (size_t r = 0; r < R.size(); ++r) w.inner = w.inner || R.at(r).get("pid").str().rfind("m:", 0) == 0;
  }
  return w.list(pid, true);
}

std::string morphChoices(const Value& T, int ti, double secs, double beats, const LaneText& lane) {
  std::string o;
  if (ti < 0 || (size_t)ti >= T.size()) return o;
  const Value t = T.at((size_t)ti), F = t.get("fx");
  ModText w{T, ti, text(t.get("id")), t.get("mods"), secs, beats, lane, true};
  for (size_t i = 0; i < w.M.size(); ++i) {
    const Value m = w.M.at(i);
    if (!isMp(m) || modOff(m)) continue;
    int fx = -1;
    for (size_t f = 0; f < F.size(); ++f) if (fxIdOf(F.at(f), f) == text(m.get("dev"))) fx = dev::sceneFxIndex(F, (int)f, fm::scene::truthy(t.get("fxByp")));
    if (fx < 0) continue;
    w.on = {text(m.get("id"))};
    const std::string e = w.one(m, m.get("routes").size(), false);
    for (const MpChoice& c : mpChoices(t, m)) {
      o += (o.empty() ? "" : ",") + ("{\"n\":" + jstr(w.id)) + ",\"k\":\"fx\",\"i\":" + std::to_string(fx) + ",\"key\":" + jstr(c.key) + ",\"pts\":[],\"b\":0,\"mods\":[" + e + "],\"vals\":[";
      for (size_t q = 0; q < c.vals.size(); ++q) o += (q ? "," : "") + fm::json::toText(c.vals[q]);
      o += "]}";
    }
    w.on.clear();
  }
  return o;
}

std::vector<std::string> modulatedPids(const Value& T) {
  std::vector<std::string> o;
  for (size_t i = 0; i < T.size(); ++i) {
    Value M = T.at(i).get("mods");
    const std::string id = text(T.at(i).get("id"));
    for (size_t m = 0; m < M.size(); ++m) {
      if (modOff(M.at(m))) continue;
      Value R = M.at(m).get("routes");
      for (size_t r = 0; r < R.size(); ++r) {
        std::string pid = text(R.at(r).get("pid"));
        if (pidTrack(pid) == id && std::find(o.begin(), o.end(), pid) == o.end()) o.push_back(pid);  // a track's modulators move its own knobs
      }
    }
  }
  return o;
}

// the track's own devices are found by their ids: their places in the list say nothing
static const char* ownDevice(const Knob& k) { return k.kind == Knob::Stage ? fm::scene::kStageFx : k.front ? fm::scene::kFrontFx : fm::scene::kOwnFx; }

std::string knobAddress(const Knob& k) {
  switch (k.kind) {
    case Knob::Own: case Knob::Stage: return "\"n\":" + jstr(k.track) + ",\"k\":\"fx\",\"d\":\"" + ownDevice(k) + "\",\"key\":" + jstr(k.key);
    case Knob::Vol: case Knob::Pan: return "\"n\":" + jstr(k.track) + ",\"k\":\"" + k.key + "\"";
    case Knob::Send: return "\"n\":" + jstr(k.key) + ",\"k\":\"send\",\"from\":" + jstr(k.track);
    case Knob::Inst: return "\"n\":" + jstr(k.track) + ",\"k\":\"inst\",\"key\":" + jstr(k.key);
    case Knob::Fx: return "\"n\":" + jstr(k.track) + ",\"k\":\"fx\",\"i\":" + std::to_string(k.fx) + ",\"key\":" + jstr(k.key);
    default: return "";
  }
}

std::string knobParam(const Knob& k, double n, double gain) {
  const std::string v = jnum(k.real(n) * (k.kind == Knob::Vol ? gain : 1));
  switch (k.kind) {
    case Knob::Own: case Knob::Stage: return k.kind == Knob::Stage && k.fx < 0 ? "" : "{\"n\":" + jstr(k.track) + ",\"k\":\"fx\",\"d\":\"" + ownDevice(k) + "\",\"p\":{" + jstr(k.key) + ":" + v + "}}";
    case Knob::Vol: case Knob::Pan: return "{\"n\":" + jstr(k.track) + ",\"k\":\"" + k.key + "\",\"v\":" + v + "}";
    case Knob::Send: return "{\"n\":" + jstr(k.key) + ",\"k\":\"send\",\"from\":" + jstr(k.track) + ",\"v\":" + v + "}";
    case Knob::Inst: return "{\"n\":" + jstr(k.track) + ",\"k\":\"inst\",\"p\":{" + jstr(k.key) + ":" + v + "}}";
    case Knob::Fx: return k.fx < 0 ? "" : "{\"n\":" + jstr(k.track) + ",\"k\":\"fx\",\"i\":" + std::to_string(k.fx) + ",\"p\":{" + jstr(k.key) + ":" + v + "}}";
    default: return "";
  }
}

}  // namespace fn::song
