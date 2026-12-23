// Fortuan Native: the user's own presets, per device (own_presets.h).
#include "devices/own_presets.h"

#include <algorithm>

#include "devices/track_pick.h"
#include "json.h"

namespace fn::dev {
using fm::Value;

namespace {
fm::KeyId slotKey(const std::string& type, bool inst) { return fm::key((inst ? "inst:" : "fx:") + type); }

// the keys that stay with the song: a sampler's audio, the track a device listens to
std::vector<std::string> songKeys(const std::string& type, bool inst, bool sounds) {
  if (inst && type == "cortex") return {"src"};  // its microphone on or off
  if (inst) return sounds ? std::vector<std::string>{} : std::vector<std::string>{"buf", "sname"};
  if (hasSidechain(type)) return {"sc", "src"};
  return {};
}
Value body(const Value& dev, bool inst) { return inst ? dev : dev.get("p"); }
}  // namespace

std::string OwnPresets::clean(const std::string& name) {
  size_t a = name.find_first_not_of(" \t\r\n"), b = name.find_last_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  std::string s = name.substr(a, b - a + 1);
  if (s.size() <= 60) return s;
  size_t cut = 60;
  while (cut > 0 && ((unsigned char)s[cut] & 0xC0) == 0x80) --cut;  // not inside a UTF-8 character
  return s.substr(0, cut);
}

void OwnPresets::fromText(const std::string& json) {
  Value v;
  std::string err;
  fAll = !json.empty() && fm::json::read(json, v, err) && v.isObj() ? v : Value();
}

std::string OwnPresets::toText() const { return fAll.isObj() ? fm::json::toText(fAll) : ""; }

std::vector<std::string> OwnPresets::names(const std::string& type, bool inst) const {
  std::vector<std::string> o;
  if (!fAll.isObj()) return o;
  const Value* L = fAll.find(slotKey(type, inst));
  for (size_t i = 0; L && i < L->size(); ++i)
    if (L->at(i).get("n").isStr() && L->at(i).get("v").isObj()) o.push_back(std::string(L->at(i).get("n").str()));
  std::sort(o.begin(), o.end());
  return o;
}

Value OwnPresets::find(const std::string& type, bool inst, const std::string& name) const {
  const Value* L = fAll.isObj() ? fAll.find(slotKey(type, inst)) : nullptr;
  for (size_t i = 0; L && i < L->size(); ++i)
    if (L->at(i).get("n").str() == name && L->at(i).get("v").isObj()) return L->at(i).get("v");
  return Value();
}

std::string OwnPresets::sounds(const std::string& type, bool inst, const std::string& name) const {
  const Value* L = fAll.isObj() ? fAll.find(slotKey(type, inst)) : nullptr;
  for (size_t i = 0; L && i < L->size(); ++i)
    if (L->at(i).get("n").str() == name) return std::string(L->at(i).get("snd").str());
  return "";
}

// v null = take the preset away
void OwnPresets::put(const std::string& type, bool inst, const std::string& name, Value v, const std::string& sounds) {
  const fm::KeyId k = slotKey(type, inst);
  std::vector<Value> xs;
  if (const Value* L = fAll.isObj() ? fAll.find(k) : nullptr)
    for (size_t i = 0; i < L->size(); ++i)
      if (L->at(i).get("n").str() != name) xs.push_back(L->at(i));
  if (!v.isNull()) {
    fm::ObjBuilder o;
    o.set(fm::key("n"), Value::str(name));
    o.set(fm::key("v"), std::move(v));
    if (!sounds.empty()) o.set(fm::key("snd"), Value::str(sounds));
    xs.push_back(o.build());
  }
  if (!fAll.isObj()) fAll = fm::emptyObj();
  fAll = xs.empty() ? fm::objWithout(fAll, k) : fm::objWith(fAll, k, fm::makeArr(std::move(xs)));
}

bool OwnPresets::save(const std::string& type, bool inst, const std::string& name, const Value& dev, const std::string& sounds) {
  const std::string n = clean(name);
  Value v = body(dev, inst);
  if (n.empty() || !v.isObj()) return false;
  for (const std::string& k : songKeys(type, inst, !sounds.empty())) v = fm::objWithout(v, fm::key(k));
  put(type, inst, n, v, sounds);
  return true;
}

Value OwnPresets::apply(const std::string& type, bool inst, const std::string& name, const Value& dev) const {
  Value v = find(type, inst, name);
  if (v.isNull()) return dev;
  const Value old = body(dev, inst);
  for (const std::string& k : songKeys(type, inst, !sounds(type, inst, name).empty())) {
    v = fm::objWithout(v, fm::key(k));
    if (const Value* x = old.isObj() ? old.find(k) : nullptr) v = fm::objWith(v, fm::key(k), *x);
  }
  return inst ? v : fm::objWith(dev, fm::key("p"), v);
}

bool OwnPresets::rename(const std::string& type, bool inst, const std::string& from, const std::string& to) {
  const std::string n = clean(to);
  Value v = find(type, inst, from);
  if (n.empty() || v.isNull()) return false;
  if (n == from) return true;
  const std::string snd = sounds(type, inst, from);
  put(type, inst, from, Value());
  put(type, inst, n, v, snd);
  return true;
}

bool OwnPresets::remove(const std::string& type, bool inst, const std::string& name) {
  if (!has(type, inst, name)) return false;
  put(type, inst, name, Value());
  return true;
}

}  // namespace fn::dev
