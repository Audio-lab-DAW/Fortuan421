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

namespace {
struct EmitRun final : Swarm {
  fn_pic_al::inst::Emit I;
  EmitRun(const Vals& v, const Texts& s) { feed(I, v, s); I.prepare(16000); press(I); I.glance(.4); }
  void set(const Vals& v, const Texts& s) override { feed(I, v, s); }
  void step(double t) override {
    I.glance(t);
    dots.clear();
    I.eachParticle([&](int e, double x, double y, double a) {
      Dot d;
      d.slot = e; d.x = (float)x; d.y = (float)y; d.a = (float)a;
      dots.push_back(d);
    });
  }
};
}  // namespace
std::shared_ptr<Swarm> emitSwarm(const Vals& v, const Texts& s) { return std::make_shared<EmitRun>(v, s); }

void follow(std::vector<Dot>& dots, std::map<int, Dot>& now) {
  for (Dot& was : dots) {
    auto it = now.find(was.slot);
    if (it == now.end()) continue;
    it->second.trail = std::move(was.trail);
    it->second.trail.insert(it->second.trail.begin(), {was.x, was.y});
    if (it->second.trail.size() > 13) it->second.trail.resize(13);
  }
  dots.clear();
  for (auto& [k, d] : now) dots.push_back(std::move(d));
}

}  // namespace fn::dev::sound
