// Fortuan Native: a plug-in's parameters for the devices, the lanes and the modulators (plug_face.h).
#include "devices/plug_face.h"

#include <cmath>
#include <memory>
#include <vector>

#include "devices/song_link.h"

namespace fn::dev {
std::function<void(const std::string&)> plugWanted;
std::function<void(const std::string&, const std::string&, double)> plugSet;
std::function<void(const std::string&, const std::string&)> plugPreset;
std::function<void(const std::string&, std::function<void(std::string)>)> plugSettings;
std::function<void(const std::string&, const std::string&)> plugLoad;

namespace {
std::map<std::string, PlugFace>& faces() {
  static std::map<std::string, PlugFace> m;
  return m;
}
std::vector<std::unique_ptr<DeviceDef>>& defs() {  // panels hold on to a description: none is thrown away before all are
  static std::vector<std::unique_ptr<DeviceDef>> v;
  return v;
}
std::string at(const std::map<std::string, std::string>& m, const std::string& k) {
  auto it = m.find(k);
  return it == m.end() ? "" : it->second;
}
}  // namespace

PlugFace* plugFace(const std::string& key) {
  auto it = faces().find(key);
  return it == faces().end() ? nullptr : &it->second;
}
PlugFace& makePlugFace(const std::string& key) { return faces()[key]; }

void setFaceDef(const std::string& key, DeviceDef d) {
  defs().push_back(std::make_unique<DeviceDef>(std::move(d)));
  faces()[key].def = defs().back().get();
}

void clearPlugFaces() { faces().clear(); }

bool plugParam(const std::string& k) {
  return k.size() > 1 && k[0] == 'p' && k.find_first_not_of("0123456789", 1) == std::string::npos;
}

std::string plugText(const std::string& plug, const std::string& key, double n) {
  if (const PlugFace* f = plugFace(plug)) {
    auto v = f->v.find(key);
    auto t = f->text.find(key);
    if (v != f->v.end() && t != f->text.end() && !t->second.empty() && std::fabs(v->second - n) < 1e-6) return t->second;
  }
  return std::to_string((int)std::lround(n * 100)) + " %";
}

std::string plugKind(const DeviceState& s) { return plugType(at(s.s, "path"), at(s.s, "uid")); }

const DeviceDef* defOf(const DeviceState& s) {
  if (s.type != "vst3") return Catalog::get().find(s.type, s.inst);
  const PlugFace* f = plugFace(at(s.s, "key"));
  return f ? f->def : nullptr;
}

const DeviceDef* defOf(const fm::Value& d, bool inst) {
  if (const fm::Value p = songPlug(d); p.isObj()) {
    const PlugFace* f = p.get("key").isStr() ? plugFace(std::string(p.get("key").str())) : nullptr;
    return f ? f->def : nullptr;
  }
  return Catalog::get().find(std::string(d.get(inst ? "preset" : "type").str()), inst);
}

const ParamDef* plugKnob(const std::string& plug, const std::string& key) {
  if (!plugParam(key)) return nullptr;
  if (const PlugFace* f = plugFace(plug); f && f->def) return f->def->param(key);
  static std::map<std::string, ParamDef> plain;
  ParamDef& q = plain[key];
  if (q.k.empty()) { q.k = key; q.label = "Parameter " + key.substr(1); }
  return &q;
}

void turnPlug(const std::string& plug, const std::string& key, double v) {
  if (PlugFace* f = plugFace(plug)) {
    if (f->s.count(key)) f->s[key] = v >= 0.5 ? "1" : "0";
    else f->v[key] = v;
    if (auto b = f->base.find(key); b != f->base.end()) b->second = v;
    f->preset.clear();
  }
  if (plugSet) plugSet(plug, key, v);
}

}  // namespace fn::dev
