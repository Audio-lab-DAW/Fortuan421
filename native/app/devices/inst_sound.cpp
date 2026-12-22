// Fortuan Native: the sound behind an instrument's picture (see inst_sound.h).
#include "devices/inst_sound.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <memory>

// The engine library is built with other flags than the app (another std::string on Linux), so its inline code must not
// share names with this copy: here namespace al is fn_pic_al, and the instruments do not register themselves.
#define al fn_pic_al
#include "../../instruments/instrument.h"
#undef REGISTER_AL_INSTRUMENT
#define REGISTER_AL_INSTRUMENT(preset, Type) static_assert(true, "")
#include "../../instruments/kick_hit.h"
#include "../../instruments/pzdrums.cpp"
#include "../../instruments/sbass.cpp"

namespace fn::dev::sound {

namespace {
double at(const Vals& v, const char* k, double d) {
  auto it = v.find(k);
  return it == v.end() ? d : it->second;
}
}  // namespace

std::vector<float> kick(const Vals& v, const std::string& click, const Curve& pitch, const Curve& level, double sr) {
  al::kick2::Params p;
  p.tune = at(v, "tune", 30);
  p.start = at(v, "start", 900);
  p.sweep = at(v, "sweep", .045);
  p.bend = at(v, "bend", 55);
  p.len = at(v, "len", .32);
  p.tail = at(v, "tail", 35);
  p.click = at(v, "click", 40);
  p.drive = at(v, "drive", 20);
  p.ctype = click.empty() ? "tick" : click;
  p.pc = pitch;
  p.ac = level;
  return al::kick2::render(p, sr);
}

std::vector<float> drum(const std::string& type, const Vals& v, double sr) {
  const auto ty = type == "zsnare" ? al::inst::pzSnare : type == "zclap" ? al::inst::pzClap : type == "zhat" ? al::inst::pzHat : al::inst::pzTom;
  return al::inst::renderPz(ty, v, sr, 0, 1);
}

Overtones sub(const Vals& v, const std::string& wave, int pitch) {
  static al::inst::SubBass s;
  static bool ready = false;
  if (!ready) { s.prepare(48000); ready = true; }
  for (auto& q : s.params()) s.set(q.key, at(v, q.key.c_str(), q.def));
  s.setText("wv", wave);
  Overtones o;
  o.n = s.spectrum(pitch, o.a, o.b, o.f);
  return o;
}

}  // namespace fn::dev::sound
