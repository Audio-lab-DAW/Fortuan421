// Fortuan Native (task NUI stage 9): device changes into the song (one undo step per change; a dial drag is one step).
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "devices/plug_face.h"
#include "edits.h"
#include "song/knobs.h"
#include "song/mod_dials.h"
#include "song/auto_colours.h"
#include "song/song.h"

namespace fn::song {

bool Song::setTrackDevices(int track, const char* key, fm::Value v, bool live) {
  if (track < -1 || track >= (int)tracks.size()) return false;
  std::string k(key);
  if (track < 0) {  // the master: effects only
    if (k != "fx") return false;
    fm::Tx t = tx("Change master effects", live);
    t.set({fm::Seg::key(fm::key("mfx"))}, std::move(v));
    return done(t, live);
  }
  const char* label = k == "inst" ? "Change instrument" : k == "mods" ? "Change modulators" : k == "macro" ? "Macro" : k == "slide" ? "Slide on the pads" : "Change effects";
  fm::Tx t = tx(label, live);
  const fm::Path at{fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)track)};
  if (v.isNull()) t.erase(at, fm::key(key));  // (the macro device removed)
  else putMix(t, track, key, std::move(v));
  return done(t, live);
}

bool Song::setEffects(const std::vector<std::pair<int, fm::Value>>& perTrack, const char* label) {
  for (auto& [t, v] : perTrack) if (t < -1 || t >= (int)tracks.size()) return false;  // -1 = the Master
  fm::Tx t = tx(label, false);
  for (auto& [i, v] : perTrack) putMix(t, i, i < 0 ? "mfx" : "fx", v);
  return done(t, false);
}

bool Song::setKnob(const std::string& pid, double v, bool live) {
  using fm::Seg;
  using fm::Value;
  const Value T = knobTracks(shown(), pid);
  const Knob k = findKnob(T, pid);
  if (!k || !std::isfinite(v)) return false;
  if (!k.plug.empty()) { dev::turnPlug(k.plug, k.key, std::clamp(v, 0.0, 1.0)); return true; }  // the plug-in keeps it, not the song
  const bool master = k.ti >= (int)tracks.size();
  if (master && k.kind != Knob::Fx) return false;
  if (k.kind == Knob::Vol || k.kind == Knob::Pan) return setTrackValue(k.ti, k.key.c_str(), v, live);
  auto with = [](Value o, const std::string& key, double x) {
    if (!o.isObj()) o = fm::emptyObj();
    const Value* old = o.find(key);
    return fm::objWith(o, fm::key(key), old && old->isBool() ? Value::boolean(x >= .5) : Value::num(x));
  };
  const Value t = T.at((size_t)k.ti);
  if (k.kind == Knob::Stage) return setPlace(k.ti, k.key.c_str(), Value::num(v), live);  // its place in the Stage's room
  if (k.kind == Knob::Own) {  // its own Gain or Width
    const bool gain = k.key == "gain";
    fm::Tx x = tx(gain ? "Track gain" : "Track width", live);
    putMix(x, k.ti, gain ? "trim" : "width", Value::num(std::round(std::clamp(v, k.def->lo, k.def->hi) * 100) / 100));
    if (gain && !t.find("trimIn")) putMix(x, k.ti, "trimIn", Value::boolean(k.front));  // it stays where it is, also through 0
    return done(x, live);
  }
  if (k.kind == Knob::Inst) return setTrackDevices(k.ti, "inst", with(t.get("inst"), k.key, v), live);
  if (k.kind == Knob::Mod) {  // a dial of a modulator
    std::string tr, id, key;
    const Value M = t.get("mods");
    if (!modPidParts(pid, tr, id, key)) return false;
    std::vector<Value> xs;
    for (size_t i = 0; i < M.size(); ++i) xs.push_back(M.at(i).get("id").str() == id ? modDialSet(M.at(i), key, v) : M.at(i));
    return setTrackDevices(k.ti, "mods", fm::makeArr(std::move(xs)), live);
  }
  if (k.kind == Knob::Send) {
    fm::Tx x = tx("Send", live);
    putMix(x, k.ti, "sends", with(t.get("sends"), k.key, std::clamp(v, 0.0, 1.0)));
    return done(x, live);
  }
  const std::string head = "f:" + k.track + ":";  // "f:<track>:<effect id>:<key>"
  const std::string fid = pid.substr(head.size(), pid.size() - head.size() - k.key.size() - 1);
  const Value F = t.get("fx");
  std::vector<Value> xs;
  for (size_t i = 0; i < F.size(); ++i) {
    const Value f = F.at(i);
    const std::string id = f.get("id").isStr() ? std::string(f.get("id").str()) : "fx" + std::to_string(i);
    xs.push_back(id == fid ? fm::objWith(f, fm::key("p"), with(f.get("p"), k.key, v)) : f);
  }
  return setTrackDevices(master ? -1 : k.ti, "fx", fm::makeArr(std::move(xs)), live);
}

namespace {
// an object whose keys are knob ids (or "p:" + one): the moved ones under their new name, their values through f
fm::Value moveKeys(const fm::Value& o, const std::map<std::string, const Song::KnobGoes*>& to, const std::map<std::string, std::string>& name,
                   const std::function<fm::Value(const fm::Value&, const Song::KnobGoes&)>& f) {
  const fm::ObjRep* r = o.obj();
  if (!r) return o;
  auto bare = [](const std::string& k) { return k.rfind("p:", 0) == 0 ? k.substr(2) : k; };
  std::set<std::string> taken;  // a waiting lane under a name that comes in now makes room
  bool any = false;
  for (uint32_t i = 0; i < r->size(); ++i) {
    const std::string k = fm::keyText(r->keyAt(i));
    if (auto it = to.find(bare(k)); it != to.end()) { any = true; taken.insert((k == bare(k) ? "" : "p:") + name.at(it->first)); }
  }
  if (!any) return o;
  fm::Value out = fm::emptyObj();
  for (uint32_t i = 0; i < r->size(); ++i) {
    const std::string k = fm::keyText(r->keyAt(i));
    auto it = to.find(bare(k));
    if (it != to.end()) out = fm::objWith(out, fm::key((k == bare(k) ? "" : "p:") + name.at(it->first)), f(r->valAt(i), *it->second));
    else if (!taken.count(k)) out = fm::objWith(out, r->keyAt(i), r->valAt(i));
  }
  return out;
}
}  // namespace

bool Song::swapDevice(int track, const std::string& id, fm::Value v, const std::vector<KnobGoes>& moves, const char* label) {
  using fm::Seg;
  using fm::Value;
  if (track < -1 || track >= (int)tracks.size() || !v.isObj()) return false;
  auto swapIn = [&](const Value& F) {
    std::vector<Value> xs;
    for (size_t i = 0; i < F.size(); ++i) {
      const Value f = F.at(i);
      const std::string fid = f.get("id").isStr() ? std::string(f.get("id").str()) : "fx" + std::to_string(i);
      xs.push_back(fid == id ? v : f);
    }
    return fm::makeArr(std::move(xs));
  };
  if (track < 0) return setTrackDevices(-1, "fx", swapIn(value().get("mfx")), false);
  const std::string tid = tracks[(size_t)track].id, head = id == "inst" ? "i:" + tid + ":" : "f:" + tid + ":" + id + ":";
  std::map<std::string, const KnobGoes*> to;
  std::map<std::string, std::string> name;
  for (auto& m : moves) { to[head + m.from] = &m; name[head + m.from] = head + m.to; }
  auto points = [](const Value& a, const KnobGoes& m) {  // [{b, v, ...}]
    if (!a.isArr()) return a;
    std::vector<Value> xs;
    for (size_t i = 0; i < a.size(); ++i) {
      const Value q = a.at(i);
      xs.push_back(q.get("v").isNum() ? fm::objWith(q, fm::key("v"), Value::num(std::round(m.norm(q.get("v").num()) * 1e4) / 1e4)) : q);
    }
    return fm::makeArr(std::move(xs));
  };
  auto same = [](const Value& x, const KnobGoes&) { return x; };
  // a link { pid, ... } of a modulator or a macro
  auto links = [&](const Value& R, const std::function<Value(Value, const KnobGoes&, const std::string&)>& f) {
    std::vector<Value> xs;
    std::set<std::string> coming;
    for (size_t i = 0; i < R.size(); ++i) if (auto it = name.find(std::string(R.at(i).get("pid").str())); it != name.end()) coming.insert(it->second);
    if (coming.empty()) return R;
    for (size_t i = 0; i < R.size(); ++i) {
      const std::string pid(R.at(i).get("pid").str());
      auto it = to.find(pid);
      if (it != to.end()) xs.push_back(f(fm::objWith(R.at(i), fm::key("pid"), Value::str(name.at(pid))), *it->second, pid));
      else if (!coming.count(pid)) xs.push_back(R.at(i));
    }
    return fm::makeArr(std::move(xs));
  };
  auto eachLink = [&](const Value& L, const std::function<Value(Value, const KnobGoes&, const std::string&)>& f) {
    std::vector<Value> xs;
    bool ch = false;
    for (size_t j = 0; j < L.size(); ++j) {
      const Value R = L.at(j).get("routes"), n = R.size() ? links(R, f) : R;
      xs.push_back(n.sameNode(R) ? L.at(j) : fm::objWith(L.at(j), fm::key("routes"), n));
      ch = ch || !n.sameNode(R);
    }
    return ch ? fm::makeArr(std::move(xs)) : L;
  };
  auto num = [](const Value& o, const char* k, double d) { return o.get(k).isNum() ? o.get(k).num() : d; };
  auto depth = [&](Value r, const KnobGoes& m, const std::string& pid) {  // as far from where the knob stands
    const Knob k = findKnob(knobTracks(shown(), pid), pid);
    const double d = num(r, "d", 0), n = k ? k.base() : .5;
    const double moved = m.norm(std::clamp(n + d, 0.0, 1.0)) - m.norm(n);
    return std::fabs(m.norm(n) - n) < 1e-6 && std::fabs(m.norm(0)) < 1e-6 && std::fabs(m.norm(1) - 1) < 1e-6 ? r : fm::objWith(r, fm::key("d"), Value::num(moved));
  };
  auto ends = [&](Value r, const KnobGoes& m, const std::string&) {
    return fm::objWith(fm::objWith(r, fm::key("a"), Value::num(m.norm(num(r, "a", 0)))), fm::key("b"), Value::num(m.norm(num(r, "b", 1))));
  };
  fm::Tx t = tx(label, false);
  const Value before = t.root();  // still with the old device: the names and colours of its lanes
  if (id != "inst") putMix(t, track, "fx", swapIn(shown().get("tracks").at((size_t)track).get("fx")));  // (the same device with other settings: into the section's mix)
  const Value R = t.root(), T = R.get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value was = T.at(i);
    Value k = was;
    if ((int)i == track) {
      k = id == "inst" ? fm::objWith(k, fm::key("inst"), v) : k;
      for (const char* key : {"lanes", "lanesPrev"}) {
        const Value L = k.get(key);
        if (!L.isArr()) continue;
        std::vector<Value> xs;
        std::set<std::string> have;
        for (size_t j = 0; j < L.size(); ++j) {
          std::string s(L.at(j).str());
          if (s.rfind("p:", 0) == 0) if (auto it = name.find(s.substr(2)); it != name.end()) s = "p:" + it->second;
          if (!L.at(j).isStr() || have.insert(s).second) xs.push_back(L.at(j).isStr() ? Value::str(s) : L.at(j));
        }
        k = fm::objWith(k, fm::key(key), fm::makeArr(std::move(xs)));
      }
      const Value C = k.get("clips");
      std::vector<Value> cs;
      bool ch = false;
      for (size_t j = 0; j < C.size(); ++j) {
        Value c = C.at(j);
        for (const char* f : {"env", "envL", "envOff", "envLoop"}) {
          if (!c.get(f).isObj()) continue;
          const bool layers = std::string(f) == "envL", dots = std::string(f) == "env";
          const Value n = moveKeys(c.get(f), to, name, [&](const Value& x, const KnobGoes& m) {
            if (dots) return points(x, m);
            if (!layers || !x.isArr()) return x;
            std::vector<Value> ls;
            for (size_t l = 0; l < x.size(); ++l) ls.push_back(fm::objWith(x.at(l), fm::key("pts"), points(x.at(l).get("pts"), m)));
            return fm::makeArr(std::move(ls));
          });
          if (!n.sameNode(c.get(f))) { c = fm::objWith(c, fm::key(f), n); ch = true; }
        }
        cs.push_back(c);
      }
      if (ch) k = fm::objWith(k, fm::key("clips"), fm::makeArr(std::move(cs)));
    }
    if (const Value M = k.get("mods"); M.size() && !to.empty()) {
      const Value n = eachLink(M, depth);
      if (!n.sameNode(M)) k = fm::objWith(k, fm::key("mods"), n);
    }
    if (const Value I = k.get("macro").get("items"); I.size() && !to.empty()) {
      const Value n = eachLink(I, ends);
      if (!n.sameNode(I)) k = fm::objWith(k, fm::key("macro"), fm::objWith(k.get("macro"), fm::key("items"), n));
    }
    if (!k.sameNode(was)) t.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)i)}, k);
  }
  Value names = R.get("pautoL");
  if (const fm::ObjRep* o = R.get("pauto").obj())  // a lane that waits still says what it was for
    for (uint32_t i = 0; i < o->size(); ++i) {
      const std::string pid = fm::keyText(o->keyAt(i));
      if (pid.rfind(head, 0) != 0 || to.count(pid) || (names.isObj() && names.find(pid))) continue;
      if (const Knob k = findKnob(before.get("tracks"), pid)) names = fm::objWith(names.isObj() ? names : fm::emptyObj(), o->keyAt(i), Value::str(tracks[(size_t)track].name + " \xC2\xB7 " + k.name()));
    }
  for (const char* key : {"pauto", "pautoL", "pautoOff"}) {
    const Value O = std::string(key) == "pautoL" ? names : R.get(key);
    const std::string kk = key;
    const Value n = moveKeys(O, to, name, [&](const Value& x, const KnobGoes& m) {
      return kk == "pauto" ? points(x, m) : kk == "pautoL" ? Value::str(tracks[(size_t)track].name + " \xC2\xB7 " + m.device + " \xC2\xB7 " + m.label) : same(x, m);
    });
    if (O.isObj() && !n.sameNode(R.get(key))) t.set({Seg::key(fm::key(key))}, n);
  }
  Value AC = R.get("acol");
  for (const auto& [id, c] : autoColours(before))  // a lane that goes to the new knob keeps its colour
    if (auto it = name.find(id); it != name.end()) {
      char h[8];
      std::snprintf(h, sizeof h, "#%06x", c & 0xffffffu);
      AC = fm::objWith(AC.isObj() ? AC : fm::emptyObj(), fm::key("p:" + it->second), Value::str(h));
    }
  if (AC.isObj() && !AC.sameNode(R.get("acol"))) t.set({Seg::key(fm::key("acol"))}, AC);
  return done(t, false);
}

}  // namespace fn::song
