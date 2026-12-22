// Fortuan Native: Emit's particles, for its picture (see inst_sound.h).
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
#include "../../instruments/emit.cpp"

#include "devices/inst_sound_feed.h"

namespace fn::dev::sound {

std::vector<Dot> emit(const Vals& v, const Texts& s) {
  auto I = std::make_unique<fn_pic_al::inst::Emit>();
  feed(*I, v, s);
  I->prepare(16000);
  press(*I);
  I->glance(1.5);
  std::vector<Dot> o;
  I->eachParticle([&](int e, double x, double y, double a) {
    Dot d;
    d.slot = e; d.x = (float)x; d.y = (float)y; d.a = (float)a;
    o.push_back(d);
  });
  return o;
}

}  // namespace fn::dev::sound
