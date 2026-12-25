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
      {"Multiband", false, {
          {"ott", "OTT", "Three bands squashed from above and below at once"},
          {"mband", "Three compressors", "A compressor of its own for the lows, the mids and the highs, or for middle and sides"}}},
      {"Echo", false, {
          {"delay", "Clean", "Repeats that stay as they are"},
          {"tdelay", "Tape", "Repeats that wobble and wear like tape"},
          {"etape", "Machines", "Seven tape and analogue echo machines with their own character"},
          {"bdelay", "Bouncing", "Repeats that come closer and closer together, like a bouncing ball"}}},
      {"Reverb", false, {
          {"reverb", "Room", "The simple room"},
          {"hall", "Hall", "A big hall with movement and shimmer", "mode", "hall"},
          {"hall", "Plate", "A dense metal plate", "mode", "plate"},
          {"conv", "Real spaces", "Eight spaces as a real room answers, or your own recording of one"},
          {"kstone", "In key", "A big reverb that keeps only the notes of the song key or the chord"}}},
      {"Step FX", false, {
          {"pcard", "Punch card", "Holes in a card: back, reverse, half speed, octave up, roll, silence, one on top of the other"},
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

double KnobMove::norm(double n) const { return std::clamp(b->toNorm(std::clamp(a->fromNorm(n) * mul, b->lo, b->hi)), 0.0, 1.0); }

namespace {
// the same knob under another name ("type.key"); knobs with the same key are the same knob anyway
const std::vector<std::vector<std::string>> kSame = {
    {"side.depth", "duck.amt", "ftvs.depth"},
    {"drive.drive", "sat.d2"},
    {"reverb.predelay", "hall.pdl", "conv.pdel", "kstone.pdly"},
    {"reverb.lowcut", "hall.lowcut", "conv.lowcut", "kstone.lo"},
    {"hall.shim", "kstone.shimmer"},
    {"delay.feedback", "tdelay.feedback", "etape.rep", "bdelay.fb"},
    {"delay.mix", "tdelay.mix", "etape.blend", "bdelay.mix"},
    {"delay.lowcut", "tdelay.lowcut", "etape.lowc"},
    {"delay.highcut", "tdelay.highcut", "etape.highc"},
    {"tdelay.wow", "etape.drag"},
    {"tdelay.rate", "etape.drate"},
    {"tdelay.width", "etape.spread"},
    {"ott.lo", "mband.g1"},
    {"ott.mid", "mband.g2"},
    {"ott.hi", "mband.g3"},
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
// What one step of knob a is on knob b: 1 when both count the same thing, 1000 or 0.001 between seconds and milliseconds,
// 0 when they share a key but not a meaning (an Echo's Tone in dB and another's in Hz): then neither stands for the other.
double unitStep(const ParamDef& a, const ParamDef& b) {
  auto base = [](std::string u) {
    if (u.rfind("ph:", 0) == 0) u = u.substr(3);
    while (!u.empty() && u.back() >= '0' && u.back() <= '9') u.pop_back();  // "s1", "ms1": the same unit, another number of decimals
    return u;
  };
  const std::string ua = base(a.unit), ub = base(b.unit);
  if (ua == ub) return 1;
  if (ua == "s" && ub == "ms") return 1000;
  if (ua == "ms" && ub == "s") return 0.001;
  static const char* kMeasures[] = {"s", "ms", "Hz", "dB", "%", "st", "ct", "x"};
  const auto known = [](const std::string& u) { return std::find_if(std::begin(kMeasures), std::end(kMeasures), [&](const char* m) { return u == m; }) != std::end(kMeasures); };
  return known(ua) && known(ub) ? 0 : 1;
}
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
    if (!m.b) continue;
    m.mul = unitStep(p, *m.b);
    if (m.mul != 0) out.push_back(std::move(m));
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
  for (auto [k, rest] : {std::pair{"og", 0.0}, std::pair{"omx", 100.0}})
    if (auto x = o.v.find(k); x != o.v.end()) s.v[k] = x->second;
    else if (s.v.count(k)) s.v[k] = rest;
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
    const double v = o.get(*od, x.from) * x.mul, mine = s.get(*d, x.to);  // both in the new knob's unit
    if (back && nearly(std::clamp(mine, x.a->lo * x.mul, x.a->hi * x.mul), v)) continue;  // not touched meanwhile: exactly as it was left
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
  // the Drive's curve is that of all three bands of Saturate, and comes back from the middle one
  if (const bool one = o.type == "drive" && m.type == "sat"; one || (o.type == "sat" && m.type == "drive")) {
    auto of = [](const DeviceState& x, const char* k, const char* unset) { auto it = x.s.find(k); return it == x.s.end() || it->second.empty() ? std::string(unset) : it->second; };
    const std::string curve = one ? of(o, "mode", "rational") : of(o, "m2", "tube");
    if (of(s, one ? "m2" : "mode", one ? "tube" : "rational") != curve) {
      for (const char* k : {"m1", "m2", "m3", "mode"}) if ((k[1] == 'o') != one) s.s[k] = curve;
      s.preset.clear();
    }
  }
  fm::Value out = fxValue(base, s);
  if (const fm::ObjRep* r = old.obj())  // what else the slot keeps
    for (uint32_t i = 0; i < r->size(); ++i) {
      const std::string k = fm::keyText(r->keyAt(i));
      if (k != "id" && k != "type" && k != "on" && k != "p" && k != "rc" && k != "noteLen") out = fm::objWith(out, r->keyAt(i), r->valAt(i));
    }
  return out;
}

}  // namespace fn::dev
