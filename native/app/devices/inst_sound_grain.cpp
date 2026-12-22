// Fortuan Native: Vector Grain's particles, for its picture (see inst_sound.h).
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
#include "../../instruments/vgrain.cpp"

#include "devices/inst_sound_feed.h"

namespace fn::dev::sound {

std::vector<Dot> grains(const Vals& v, const Texts& s, double bpm) {
  fn_pic_al::inst::VectorGrain I;
  feed(I, v, s);
  I.setTempo(bpm);
  I.prepare(16000);
  press(I);
  std::map<int, Dot> o;
  I.glance(.6);
  for (int step = 0; step < 14; ++step) {  // the trail: a point every 25 ms
    I.glance(.025);
    I.eachParticle([&](int slot, const double* q, double start, double size) {
      Dot& d = o[slot];
      if (step) d.trail.insert(d.trail.begin(), {d.x, d.y});
      d.slot = slot; d.x = (float)q[0]; d.y = (float)q[1]; d.mass = (float)q[4];
      d.start = (float)start; d.size = (float)size;
    });
  }
  std::vector<Dot> out;
  for (auto& [k, d] : o) out.push_back(std::move(d));
  return out;
}

namespace {
struct GrainRun final : Swarm {
  fn_pic_al::inst::VectorGrain I;
  GrainRun(const Vals& v, const Texts& s, double bpm) { feed(I, v, s); I.setTempo(bpm); I.prepare(16000); press(I); }
  void set(const Vals& v, const Texts& s) override { feed(I, v, s); }
  void step(double t) override {
    I.glance(t);
    std::map<int, Dot> o;
    I.eachParticle([&](int slot, const double* q, double start, double size) {
      Dot& d = o[slot];
      d.slot = slot; d.x = (float)q[0]; d.y = (float)q[1]; d.mass = (float)q[4];
      d.start = (float)start; d.size = (float)size;
    });
    follow(dots, o);
  }
};
}  // namespace
std::shared_ptr<Swarm> grainSwarm(const Vals& v, const Texts& s, double bpm) { return std::make_shared<GrainRun>(v, s, bpm); }

}  // namespace fn::dev::sound
