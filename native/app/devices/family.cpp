// Fortuan Native (task W2-A): device families (see family.h).
#include "devices/family.h"

#include <algorithm>
#include <cmath>

#include "devices/song_link.h"
#include "devices/track_pick.h"

namespace fn::dev {

const std::vector<DeviceFamily>& families() {
  static const std::vector<DeviceFamily> F = {
      {"Duck", false, {
          {"side", "Song pump", "Ducks on every beat of the song, no other track needed"},
          {"duck", "Another track", "Ducks when another track plays: pick it with Sidechain"},
          {"ftvs", "Drawn curve", "Ducks along a curve you draw"}}},
      {"Shaper", false, {
          {"shaper", "One curve", "One drawn curve moves the volume, a filter or the pan"},
          {"ftms", "Four curves", "Filter, pan, width and crush, each with a curve of its own"}}},
      {"Filter", false, {
          {"filter", "Low-pass", "A plain low-pass: cutoff and resonance"},
          {"afilt", "Moving", "A filter with an LFO and an envelope follower"},
          {"filter2", "Models", "Filters modelled on old synths"}}},
      {"Saturate", false, {
          {"drive", "Simple", "One drive for the whole sound"},
          {"sat", "Three bands", "Low, mid and high driven apart"}}},
      {"Echo", false, {
          {"delay", "Clean", "Repeats that stay as they are"},
          {"tdelay", "Tape", "Repeats that wobble and wear like tape"}}},
      {"Reverb", false, {
          {"reverb", "Room", "The simple room"},
          {"hall", "Hall", "A big hall with movement and shimmer", "mode", "hall"},
          {"hall", "Plate", "A dense metal plate", "mode", "plate"}}},
      {"Step FX", false, {
          {"ftsf", "Steps", "An effect per step of the bar"},
          {"tstop", "Tape Stop", "Tape stop, half speed, reverse and stutter"}}},
      {"Meter", false, {
          {"measure", "Everything", "All meters in one"},
          {"spec", "Spectrum", "Only the spectrum"},
          {"loud", "Loudness", "Only the loudness"}}},
      {"Analog", true, {
          {"saw", "Saw lead", ""}, {"square", "Square lead", ""}, {"sub", "Sub bass", ""}, {"bass", "Square bass", ""},
          {"reese", "Reese bass", ""}, {"pad", "Soft pad", ""}, {"strings", "Strings", ""}, {"pluck", "Pluck", ""},
          {"keys", "Soft keys", ""}}},
      {"Drum designer", true, {
          {"kick", "Kick", ""}, {"zsnare", "Snare", ""}, {"zclap", "Clap", ""}, {"zhat", "Hat", ""}, {"ztom", "Tom", ""}}},
  };
  return F;
}

const DeviceFamily* familyOfType(const std::string& type, bool inst) {
  for (auto& f : families())
    if (f.inst == inst)
      for (auto& m : f.modes) if (m.type == type) return &f;
  return nullptr;
}

int modeOf(const DeviceFamily& f, const DeviceState& s) {
  int at = 0;
  for (int i = (int)f.modes.size() - 1; i >= 0; --i) {
    const FamilyMode& m = f.modes[(size_t)i];
    if (m.type != s.type) continue;
    at = i;
    if (m.key.empty()) break;
    auto it = s.s.find(m.key);
    if (it != s.s.end() && it->second == m.value) break;
  }
  return at;
}

double KnobMove::norm(double n) const { return std::clamp(b->toNorm(std::clamp(a->fromNorm(n), b->lo, b->hi)), 0.0, 1.0); }

namespace {
// the same knob under another name ("type.key"); knobs with the same key are the same knob anyway
const std::vector<std::vector<std::string>> kSame = {
    {"side.depth", "duck.amt", "ftvs.depth"},
    {"drive.drive", "sat.d2"},
    {"reverb.predelay", "hall.pdl"},
    {"loud.target", "measure.tlufs"},
    {"loud.tpmax", "measure.ttp"},
};
std::string counterpart(const std::string& from, const std::string& key, const std::string& to) {
  for (auto& g : kSame)
    if (std::find(g.begin(), g.end(), from + "." + key) != g.end())
      for (auto& x : g) if (x.rfind(to + ".", 0) == 0) return x.substr(to.size() + 1);
  return key;
}
bool nearly(double a, double b) { return std::fabs(a - b) <= 1e-6 * std::max(1.0, std::fabs(a)); }
}  // namespace

std::vector<KnobMove> knobMoves(const std::string& from, const std::string& to, bool inst) {
  std::vector<KnobMove> out;
  const DeviceDef *a = Catalog::get().find(from, inst), *b = Catalog::get().find(to, inst);
  if (!a || !b || from == to) return out;
  for (auto& p : a->params) {
    KnobMove m;
    m.from = p.k;
    m.to = counterpart(from, p.k, to);
    m.a = &p;
    m.b = b->param(m.to);
    if (m.b) out.push_back(std::move(m));
  }
  return out;
}

DeviceState stateOf(const fm::Value& device, bool inst) {
  fm::ObjBuilder t;
  if (inst) t.set(fm::key("inst"), device);
  else t.set(fm::key("fx"), fm::makeArr({device}));
  auto L = devicesOfTrack(t.build());
  return L.empty() ? DeviceState() : std::move(L[0]);
}

fm::Value inMode(const fm::Value& old, const DeviceFamily& f, int mode, const fm::Value& was) {
  if (mode < 0 || mode >= (int)f.modes.size()) return old;
  const FamilyMode& m = f.modes[(size_t)mode];
  const DeviceDef* d = Catalog::get().find(m.type, f.inst);
  const DeviceState o = stateOf(old, f.inst);
  if (!d || o.type.empty()) return old;
  if (o.type == m.type) {  // the same type: only its choice turns
    if (m.key.empty()) return old;
    DeviceState s = o;
    s.s[m.key] = m.value;
    s.preset.clear();
    return f.inst ? instValue(old, s) : fxValue(old, s);
  }
  if (f.inst) return was.isObj() ? was : newInst(*d);
  const bool back = was.isObj();
  const fm::Value base = back ? was : newFx(*d, o.id);
  DeviceState s = stateOf(base, false);
  s.id = o.id;
  s.on = o.on;
  if (!m.key.empty()) s.s[m.key] = m.value;
  if (auto og = o.v.find("og"); og != o.v.end()) s.v["og"] = og->second;
  else if (s.v.count("og")) s.v["og"] = 0;
  if (hasSidechain(o.type) && hasSidechain(m.type)) { s.keySrc = o.keySrc; s.keyPre = o.keyPre; }
  const DeviceDef* od = Catalog::get().find(o.type, false);
  const auto moves = knobMoves(o.type, m.type, false);
  std::vector<RemotePage> pages = o.rc;
  for (auto& p : pages)
    for (auto& k : p.s) {
      auto it = std::find_if(moves.begin(), moves.end(), [&](const KnobMove& x) { return x.from == k; });
      k = it == moves.end() ? "" : it->to;
    }
  if (!back) s.rc = std::move(pages);
  for (auto& x : moves) {
    const double v = o.get(*od, x.from), mine = s.get(*d, x.to);
    if (back && nearly(std::clamp(mine, x.a->lo, x.a->hi), v)) continue;  // not touched meanwhile: exactly as it was left
    if (nearly(mine, v)) continue;
    s.v[x.to] = std::clamp(v, x.b->lo, x.b->hi);
    s.preset.clear();
    if (o.type == "drive" && x.to == "d2") s.v["d1"] = s.v["d3"] = s.v["d2"];
  }
  // choices that mean the same in both modes go along, as the knobs above do: the Echo's note value and ping-pong
  static const struct { const char* a; const char* b; const char* key; } kSame[] = {{"delay", "tdelay", "sync"}, {"delay", "tdelay", "ping"}};
  for (auto& q : kSame) {
    if (!((o.type == q.a && m.type == q.b) || (o.type == q.b && m.type == q.a)) || !d->choice(q.key)) continue;
    const auto it = o.s.find(q.key);
    if (it == o.s.end()) continue;
    if (const auto mine = s.s.find(q.key); mine == s.s.end() || mine->second != it->second) { s.s[q.key] = it->second; s.preset.clear(); }
  }
  fm::Value out = fxValue(base, s);
  if (const fm::ObjRep* r = old.obj())  // what else the slot keeps
    for (uint32_t i = 0; i < r->size(); ++i) {
      const std::string k = fm::keyText(r->keyAt(i));
      if (k != "id" && k != "type" && k != "on" && k != "p" && k != "rc") out = fm::objWith(out, r->keyAt(i), r->valAt(i));
    }
  return out;
}

}  // namespace fn::dev
