// Fortuan Native: Psy Bass's note for its picture (see inst_sound.h). A file of its own: psybass.cpp and pzdrums.cpp use
// different toolkits under the same names.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>

#include "devices/inst_sound.h"

#define al fn_pic_al  // as in inst_sound.cpp
#include "../../instruments/instrument.h"
#undef REGISTER_AL_INSTRUMENT
#define REGISTER_AL_INSTRUMENT(preset, Type) static_assert(true, "")
#include "../../instruments/psybass.cpp"

namespace fn::dev::sound {

PsyNote psy(const Vals& v, const std::string& filter, int pitch, double bpm) {
  PsyNote o;
  al::inst::PsyBass s;
  s.setTempo(bpm);
  s.prepare(o.sr);
  for (auto& [k, x] : v) s.set(k, x);
  s.set("pon", 0);  // one note, not the roll
  if (!filter.empty()) s.setText("ft", filter);
  s.prepare(o.sr);  // the knobs that glide start at their values
  o.step = 60 / bpm / 4;
  const int lat = s.latency(), n = (int)std::lround((o.step + .004) * o.sr), len = (int)std::lround(o.step * .999 * o.sr);
  std::vector<float> l(n + lat), r(n + lat);
  s.noteOn(0, pitch, 1, len);
  s.process(l.data(), r.data(), n + lat);
  o.x.assign(l.begin() + lat, l.end());
  for (int i = n - 1; i >= 0; --i)
    if (std::fabs(o.x[i]) > 1e-6f) { o.last = i; break; }
  // the two envelopes with the note's own settings and gate
  auto g = [&](const char* k) { return s.get(k); };
  auto sw = [&](const char* k, bool d) { auto it = v.find(k); return it == v.end() ? d : it->second >= .5; };
  al::inst::dsp::Adsr A, F;
  const double step = o.step * o.sr;
  const bool go = sw("go", true);
  const int end = go ? std::min(len, std::max(1, (int)std::lround(g("gt") / 100 * step))) : len;
  double rel = g("ar") * o.sr;
  if (go) rel = std::max(1.0, std::min(rel, step - .00025 * o.sr - end));
  A.start((sw("snap", false) ? .0003 : g("aa")) * o.sr, g("ad") * o.sr, g("as"), g("ac") / 100 * 8);
  F.start(g("fa") * o.sr, g("fd") * o.sr, g("fs"), g("fc") / 100 * 8);
  o.amp.resize(n);
  o.flt.resize(n);
  for (int i = 0; i < n; ++i) {
    if (i == end) { A.release(rel); F.release(rel); }
    o.amp[i] = (float)A.tick();
    o.flt[i] = (float)F.tick();
  }
  auto oc = v.find("oc");
  o.f = 440 * std::pow(2.0, (pitch + 12 * (oc == v.end() ? 0 : std::lround(oc->second)) - 69) / 12);
  return o;
}

}  // namespace fn::dev::sound
