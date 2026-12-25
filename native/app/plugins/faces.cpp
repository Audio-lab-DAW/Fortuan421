// Fortuan Native: the song's plug-ins as the device panels show them (faces.h).
#include "plugins/faces.h"

#include <algorithm>
#include <cstdlib>

#include "devices/plug_face.h"
#include "devices/plug_presets.h"
#include "yoga/Yoga.h"

namespace fn::plug {

Faces::Faces(PluginHost& h) : fH(h) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  width(0).height(0);
  dev::plugWanted = [this](const std::string& key) { want(key); };
  dev::plugSet = [this](const std::string& key, const std::string& p, double v) {
    fH.set(key, (uint32_t)std::strtoul(p.c_str() + 1, nullptr, 10), v, [this, key](std::vector<Value> x) { take(key, x, true); });
  };
  dev::plugPreset = [this](const std::string& key, const std::string& id) {
    dev::makePlugFace(key).preset = id;
    fH.preset(key, id, [this, key](std::vector<Value> v, std::string err) {
      if (!err.empty()) { if (window()) window()->notify("Preset: " + err, 2); return; }
      take(key, v, true);
      values(key);
    });
  };
  dev::plugSettings = [this](const std::string& key, std::function<void(std::string)> done) { fH.state(key, std::move(done)); };
  dev::plugLoad = [this](const std::string& key, const std::string& state) {
    fH.load(key, state, [this, key](std::string err) {
      if (!err.empty()) { if (window()) window()->notify("Preset: " + err, 2); return; }
      read(key);
    });
  };
}

Faces::~Faces() {
  dev::plugWanted = nullptr;
  dev::plugSet = nullptr;
  dev::plugPreset = nullptr;
  dev::plugLoad = nullptr;
  dev::plugSettings = nullptr;
  if (&fH == PluginHost::current()) fH.unlisten(this);
  dev::clearPlugFaces();
}

void Faces::want(const std::string& key) {
  if (key.empty() || fH.safeMode()) return;
  dev::makePlugFace(key);
  if (fHeard.insert(key).second)
    fH.listen(key, this, {[this, key](const std::string& k, uint32_t id) {
                            if (k == "begin" || k == "end") fTurned[key].insert(id);
                            if (k == "begin") { dev::makePlugFace(key).preset.clear(); fHand.insert(key); wakeAt(now()); }
                            else if (k == "end") fHand.erase(key);
                            if (k == "restart" || k == "state") read(key);
                            else values(key);
                          },
                          {}});
  fTry.erase(key);
  read(key);
}

void Faces::forget() {
  fH.unlisten(this);
  fHeard.clear(); fShape.clear(); fPar.clear(); fTry.clear(); fHand.clear(); fAsked.clear(); fTurned.clear(); fType.clear(); fStock.clear();
  dev::clearPlugFaces();
}

namespace {
std::string stock(const std::string& type) {
  const auto& v = dev::plugPresets(type);
  return std::to_string(v.size()) + (dev::presetsTidied() ? "t" : "") + (v.empty() ? "" : v.back().id);
}
}  // namespace

void Faces::presetsMoved() {
  for (auto& k : std::set<std::string>(fHeard)) if (fShape.count(k) && fStock[k] != stock(fType[k])) read(k);
}

void Faces::read(const std::string& key) {
  fH.params(key, [this, key](std::vector<Param> ps, std::vector<PresetRef> pr, std::string err, std::string cameWith) {
    dev::PlugFace& f = dev::makePlugFace(key);
    if (!err.empty()) {  // the song is just being loaded, or the plug-in is not on this computer
      Try& t = fTry[key];
      if (t.n >= 6) { f.why = err; if (onMoved && !f.def) onMoved(key, false); return; }
      t.at = -2 - 0.25 * (1 << t.n++);  // so long after the next frame: after a rest now() is old
      wakeAt(now());
      return;
    }
    fTry.erase(key);
    f.why.clear();
    std::string name, vendor, type;
    bool inst = false;
    if (onName) onName(key, name, vendor, inst, type);
    fType[key] = type;
    std::string shape = fStock[key] = stock(type);
    auto& par = fPar[key];
    par.clear();
    for (auto& p : ps) { shape += std::to_string(p.id) + p.name + (p.steps == 1 ? "!" : p.ro ? "-" : ";"); par[p.id] = p; }
    for (auto& p : pr) shape += "|" + p.name;
    const bool other = !f.def || fShape[key] != shape;
    if (other) {
      // what the plug-in lists itself, with the names the Browser shows; the Browser may know more of them
      dev::DeviceDef d = pluginDef(name, vendor, inst, ps, pr);
      if (const auto& known = dev::plugPresets(type); !known.empty()) {
        std::vector<dev::Preset> own = std::move(d.presets);
        d.presets.clear();
        takePresets(d, known);
        std::set<std::string> had;
        for (auto& p : d.presets) had.insert(p.id);
        for (auto& p : own) if (!had.count(p.id)) d.presets.push_back(std::move(p));
      }
      if (!f.def && f.preset.empty()) f.preset = cameWith;
      dev::setFaceDef(key, std::move(d));
      fShape[key] = shape;
      f.v.clear(); f.s.clear(); f.text.clear();
    }
    std::vector<Value> v;
    for (auto& p : ps) v.push_back({p.id, p.v, p.text});
    take(key, v);
    if (other && onMoved) onMoved(key, true);
  });
}

void Faces::values(const std::string& key) {
  if (!fAsked.insert(key).second) return;
  fH.values(key, [this, key](std::vector<Value> v, bool) {
    fAsked.erase(key);
    auto& t = fTurned[key];
    std::vector<Value> mine, rest;
    for (auto& x : v) (t.count(x.id) ? mine : rest).push_back(x);
    if (!fHand.count(key)) t.clear();
    take(key, mine, true);
    take(key, rest);
  });
}

void Faces::take(const std::string& key, const std::vector<Value>& vals, bool hand) {
  dev::PlugFace* f = dev::plugFace(key);
  if (!f || vals.empty()) return;
  auto& par = fPar[key];
  for (auto& x : vals) {
    auto p = par.find(x.id);
    if (p == par.end()) continue;
    const std::string k = "p" + std::to_string(x.id);
    if (p->second.steps == 1) f->s[k] = x.v >= 0.5 ? "1" : "0";
    else {
      if (auto b = f->base.find(k); b != f->base.end()) {
        if (!hand) continue;
        b->second = x.v;
      }
      f->v[k] = x.v;
    }
    // "50% [-9.0 dB]" (Serum 2): under a dial there is room for the first of the two
    if (const size_t at = x.text.find(" ["); at != std::string::npos && at > 0 && x.text.back() == ']') { f->text[k] = x.text.substr(0, at); continue; }
    f->text[k] = x.text.empty() || p->second.unit.empty() ? x.text : x.text + " " + p->second.unit;
  }
  if (onMoved) onMoved(key, false);
}

void Faces::wake(double t) {
  double next = -1;
  auto soon = [&](double x) { next = next < 0 ? x : std::min(next, x); };
  for (auto& k : fHand) { values(k); soon(t + 1.0 / 30); }
  std::vector<std::string> due;
  for (auto& [k, x] : fTry) {
    if (x.at <= -2) x.at = t + (-2 - x.at);
    if (x.at < 0) continue;  // asked, no answer yet
    if (t >= x.at - 1e-6) { x.at = -1; due.push_back(k); }
    else soon(x.at);
  }
  for (auto& k : due) read(k);
  if (next >= 0) wakeAt(next);
}

}  // namespace fn::plug
