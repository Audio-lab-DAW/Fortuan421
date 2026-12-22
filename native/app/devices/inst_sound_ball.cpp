// Fortuan Native: the way of Bounce's ball, for its picture (see inst_sound.h).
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
#include "../../instruments/bounce.cpp"

namespace fn::dev::sound {

BallPath ball(const Vals& v, const std::string& sync, const std::string& mode, double bpm) {
  using namespace fn_pic_al::inst;
  auto at = [&](const char* k, double d) { auto it = v.find(k); return it == v.end() ? d : it->second; };
  Motion m{};
  m.grav = at("grav", 1); m.mass = at("mass", 1); m.fric = at("fric", 20); m.speed = at("speed", 1);
  m.life = at("life", 8); m.vh = at("vh", 50); m.rdir = at("rdir", 0); m.seed = (int)at("seed", 1);
  m.sy = sync == "off" ? 0 : sdiv(sync);
  m.bpm = bpm;
  m.bm = mode == "steady" ? BM_STEADY : mode == "half" ? BM_HALF : mode == "third" ? BM_THIRD : mode == "round" ? BM_ROUND : BM_FREE;
  Path p{};
  makePath(m, .9, p);
  BallPath o;
  o.h0 = p.h0; o.g = p.g; o.e = p.e; o.sp = p.sp; o.end = p.end;
  o.tk.assign(p.tk, p.tk + p.n);
  o.vk.assign(p.vk, p.vk + p.n);
  return o;
}

double BallPath::y(double t) const {
  if (tk.empty() || t < tk[0]) return std::max(0.0, h0 - g * t * t / 2);
  size_t k = tk.size() - 1;
  while (k > 0 && tk[k] > t) --k;
  const double u = t - tk[k];
  return std::max(0.0, vk[k] * e * u - g * u * u / 2);
}

}  // namespace fn::dev::sound
