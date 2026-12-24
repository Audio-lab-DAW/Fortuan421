// Fortuan Native: similar sounds, the sounds the app makes itself (see sounds.h).
#include "similar/sounds.h"

#include <algorithm>
#include <map>
#include <unordered_set>

#include "devices/panel.h"
#include "devices/song_link.h"
#include "similar/prints.h"

namespace fn::sim {
using fm::Value;

namespace {
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
double num(const Value& v, double d) { return v.isNum() ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
bool oneOf(const std::string& t, std::initializer_list<const char*> l) {
  return std::any_of(l.begin(), l.end(), [&](const char* k) { return t == k; });
}
// keys of an instrument that are not its sound
const std::unordered_set<std::string>& notSound() {
  static const std::unordered_set<std::string> k = {"ipk", "psel"};
  return k;
}
}  // namespace

bool playsSample(const std::string& type) { return oneOf(type, {"sampler", "emit", "vgrain"}); }

bool canListen(const dev::DeviceDef& d) {
  return d.inst && !d.plug() && !oneOf(d.type, {"vst3", "vxsyn", "vxkit", "cortex"});
}

std::string instKey(const Value& inst) {
  const std::string type = text(inst.get("preset"));
  const dev::DeviceDef* d = type.empty() ? nullptr : dev::Catalog::get().inst(type);
  if (!d || !canListen(*d)) return "";
  return "i:" + type + ":" + hashText(canon(inst, &notSound()));
}

Sound soundOfInst(const Value& inst) {
  Sound s;
  s.key = instKey(inst);
  if (s.key.empty()) return s;
  s.inst = inst;
  const std::string type = text(inst.get("preset"));
  const dev::DeviceDef* d = dev::Catalog::get().inst(type);
  if (type == "drums") { s.kit = true; s.pitch = 36; s.hold = 0.2; return s; }
  if (d->group.find("rum") != std::string::npos || oneOf(type, {"kick", "zsnare", "zclap", "zhat", "ztom", "perc", "quasar"})) { s.hold = 0.25; return s; }
  if (d->group.find("ass") != std::string::npos || oneOf(type, {"acid", "psyb", "sbass", "crk", "acen"})) s.pitch = 36;
  return s;
}

Value padSoundOf(const Value& pad) {
  const std::string type = pad.get("type").isStr() ? text(pad.get("type")) : "off";
  fm::ObjBuilder b;
  b.set(fm::key("type"), Value::str(type));
  if (type == "off") return b.build();
  b.set(fm::key("tune"), Value::num(num(pad.get("tune"), 0)));
  b.set(fm::key("dec"), Value::num(num(pad.get("dec"), 1)));
  b.set(fm::key("tone"), Value::num(num(pad.get("tone"), .5)));
  if (type == "kick") b.set(fm::key("kp"), Value::str(pad.get("kp").isStr() ? text(pad.get("kp")) : "house"));
  if (type == "kd" && pad.get("k").isObj()) b.set(fm::key("k"), pad.get("k"));
  if (type == "smp") {
    for (const char* k : {"buf", "s", "e"}) if (!pad.get(k).isNull()) b.set(fm::key(k), pad.get(k));
  }
  return b.build();
}

std::string padKey(const Value& pad) {
  const std::string type = pad.get("type").isStr() ? text(pad.get("type")) : "off";
  if (type == "off" || type == "smp") return "";
  return "p:" + hashText(canon(padSoundOf(pad)));
}

Sound soundOfPad(const Value& pad) {
  Sound s;
  s.key = padKey(pad);
  if (!s.key.empty()) s.pad = padSoundOf(pad);
  return s;
}

Value padWith(const Value& pad, const Value& sound, const std::string& name) {
  Value p = pad.isObj() ? pad : fm::emptyObj();
  for (const char* k : {"type", "tune", "dec", "tone", "kp", "k", "buf", "s", "e"}) p = fm::objWithout(p, fm::key(k));
  if (const fm::ObjRep* r = sound.obj())
    for (uint32_t i = 0; i < r->size(); ++i) p = fm::objWith(p, r->keyAt(i), r->valAt(i));
  if (!name.empty()) p = with(p, "name", Value::str(name));
  for (auto [k, v] : {std::pair{"lvl", .8}, {"pan", 0.0}})
    if (!p.get(k).isNum()) p = with(p, k, Value::num(v));
  if (!p.get("mute").isBool()) p = with(p, "mute", Value::boolean(false));
  return p;
}

const std::vector<PadChoice>& padChoices() {
  static const std::vector<PadChoice> L = [] {
    std::vector<PadChoice> out;
    std::unordered_set<std::string> seen;
    auto add = [&](const Value& pad, const std::string& name, const std::string& from) {
      PadChoice c;
      c.key = padKey(pad);
      if (c.key.empty() || !seen.insert(c.key).second) return;
      c.name = name;
      c.from = from;
      c.sound = padSoundOf(pad);
      out.push_back(std::move(c));
    };
    const dev::Catalog& cat = dev::Catalog::get();
    if (const dev::DeviceDef* d = cat.inst("drums")) {
      for (auto& p : d->presets) {
        const Value pads = p.full.get("pads");
        for (size_t i = 0; i < pads.size(); ++i) add(pads.at(i), text(pads.at(i).get("name")), p.name);
      }
      if (const dev::ChoiceDef* kp = d->choice("pad:kp"))
        for (auto& [v, label] : kp->opts) {
          fm::ObjBuilder b;
          b.set(fm::key("type"), Value::str("kick"));
          b.set(fm::key("kp"), Value::str(v));
          add(b.build(), label, "Kick");
        }
    }
    if (const dev::DeviceDef* k = cat.inst("kick"))
      for (auto& p : k->presets) {
        if (!p.full.isObj()) continue;
        Value set = p.full;
        for (const char* key : {"preset", "ipk", "gain"}) set = fm::objWithout(set, fm::key(key));
        fm::ObjBuilder b;
        b.set(fm::key("type"), Value::str("kd"));
        b.set(fm::key("k"), set);
        add(b.build(), p.name, "Kick designer");
      }
    return out;
  }();
  return L;
}

std::vector<PresetChoice> presetChoices(const dev::DeviceDef& d, const dev::OwnPresets* own) {
  std::vector<PresetChoice> out;
  if (!canListen(d) || playsSample(d.type)) return out;
  static std::map<const dev::DeviceDef*, std::vector<PresetChoice>> kept;  // the app's own presets never change while it runs
  auto it = kept.find(&d);
  if (it == kept.end()) {
    std::vector<PresetChoice> L;
    for (auto& p : d.presets) {
      PresetChoice c;
      c.inst = dev::newDevice(d, "inst", p);
      c.key = instKey(c.inst);
      if (c.key.empty()) continue;
      c.id = p.id;
      c.name = p.name;
      L.push_back(std::move(c));
    }
    it = kept.emplace(&d, std::move(L)).first;
  }
  out = it->second;
  if (own)
    for (auto& n : own->names(d.type, true)) {
      if (!own->sounds(d.type, true, n).empty()) continue;  // it brings a recording along: not played on the side
      PresetChoice c;
      c.inst = own->apply(d.type, true, n, dev::newInst(d));
      c.key = instKey(c.inst);
      if (c.key.empty()) continue;
      c.id = dev::kOwnPreset + n;
      c.name = n;
      out.push_back(std::move(c));
    }
  return out;
}

}  // namespace fn::sim
