// Fortuan Native (task NUI stage 9): device changes into the song (one undo step per change; a dial drag is one step).
#include <algorithm>
#include <cmath>

#include "edits.h"
#include "song/knobs.h"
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
  const char* label = k == "inst" ? "Change instrument" : k == "mods" ? "Change modulators" : k == "macro" ? "Macro" : "Change effects";
  fm::Tx t = tx(label, live);
  const fm::Path at{fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)track)};
  if (v.isNull()) t.erase(at, fm::key(key));  // (the macro device removed)
  else t.set({at[0], at[1], fm::Seg::key(fm::key(key))}, std::move(v));
  return done(t, live);
}

bool Song::setEffects(const std::vector<std::pair<int, fm::Value>>& perTrack, const char* label) {
  for (auto& [t, v] : perTrack) if (t < 0 || t >= (int)tracks.size()) return false;
  fm::Tx t = tx(label, false);
  for (auto& [i, v] : perTrack) t.set({fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)i), fm::Seg::key(fm::key("fx"))}, v);
  return done(t, false);
}

bool Song::setKnob(const std::string& pid, double v, bool live) {
  using fm::Seg;
  using fm::Value;
  const Value T = knobTracks(value(), pid);
  const Knob k = findKnob(T, pid);
  if (!k || !std::isfinite(v)) return false;
  const bool master = k.ti >= (int)tracks.size();
  if (master && k.kind != Knob::Fx) return false;
  if (k.kind == Knob::Vol || k.kind == Knob::Pan) return setTrackValue(k.ti, k.key.c_str(), v, live);
  auto with = [](Value o, const std::string& key, double x) {
    if (!o.isObj()) o = fm::emptyObj();
    const Value* old = o.find(key);
    return fm::objWith(o, fm::key(key), old && old->isBool() ? Value::boolean(x >= .5) : Value::num(x));
  };
  const Value t = T.at((size_t)k.ti);
  if (k.kind == Knob::Inst) return setTrackDevices(k.ti, "inst", with(t.get("inst"), k.key, v), live);
  if (k.kind == Knob::Send) {
    fm::Tx x = tx("Send", live);
    x.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)k.ti), Seg::key(fm::key("sends"))}, with(t.get("sends"), k.key, std::clamp(v, 0.0, 1.0)));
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

}  // namespace fn::song
