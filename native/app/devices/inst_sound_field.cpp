// Fortuan Native: the particles of Vector FM and Orbit, for their pictures (see inst_sound.h).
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
#include "../../instruments/particle_fm.cpp"

#include "devices/inst_sound_feed.h"

namespace fn::dev::sound {
namespace {
using namespace fn_pic_al;
template <class I>
void begin(I& fm, bool orbit, const Vals& v, const Texts& s, const std::string& balls, const std::string& masses) {
  if (orbit && (!balls.empty() || !masses.empty())) {
    const std::string text = "{\"balls\":" + (balls.empty() ? "[]" : balls) + ",\"bm\":" + (masses.empty() ? "[]" : masses) + "}";
    JValue o;
    std::string err;
    if (parseJson(text, o, err)) fm.setJson(o);
  }
  feed(fm, v, s);
  fm.prepare(48000);
  press(fm);
}
template <class I>
struct FieldRun final : Swarm {
  I fm;
  bool orbit;
  FieldRun(bool orb, const Vals& v, const Texts& s, const std::string& balls, const std::string& masses) : orbit(orb) { begin(fm, orb, v, s, balls, masses); }
  void set(const Vals& v, const Texts& s) override { feed(fm, v, s); }
  void step(double t) override {
    fm.glance(t);
    std::map<int, Dot> o;
    fm.eachParticle([&](int slot, const double* q, double x, double y, double vx, double vy) {
      Dot& d = o[slot];
      d.slot = slot; d.mass = (float)q[4];
      d.x = (float)(orbit ? x : q[0]); d.y = (float)(orbit ? y : q[1]);
      d.vx = (float)vx; d.vy = (float)vy;
    });
    follow(dots, o);
    ops.clear();
    fm.eachOperator([&](int slot, bool heard, double hz, double index) { ops.push_back({slot, heard, (float)hz, (float)index}); });
  }
};
template <class I>
FmField run(I& fm, bool orbit, const Vals& v, const Texts& s, const std::string& balls, const std::string& masses) {
  begin(fm, orbit, v, s, balls, masses);
  std::map<int, Dot> o;
  fm.glance(.6);
  for (int step = 0; step < 14; ++step) {
    fm.glance(.025);
    fm.eachParticle([&](int slot, const double* q, double x, double y, double vx, double vy) {
      Dot& d = o[slot];
      if (step) d.trail.insert(d.trail.begin(), {d.x, d.y});
      d.slot = slot; d.mass = (float)q[4];
      d.x = (float)(orbit ? x : q[0]); d.y = (float)(orbit ? y : q[1]);
      d.vx = (float)vx; d.vy = (float)vy;
    });
  }
  FmField f;
  for (auto& [k, d] : o) f.dots.push_back(std::move(d));
  fm.eachOperator([&](int slot, bool heard, double hz, double index) { f.ops.push_back({slot, heard, (float)hz, (float)index}); });
  return f;
}
}  // namespace

FmField fmField(bool orbit, const Vals& v, const Texts& s, const std::string& balls, const std::string& masses) {
  if (orbit) { auto I = std::make_unique<inst::ParticleFM<inst::OrbPhys, true>>(); return run(*I, true, v, s, balls, masses); }
  auto I = std::make_unique<inst::ParticleFM<inst::VecPhys, false>>();
  return run(*I, false, v, s, "", "");
}

std::shared_ptr<Swarm> fieldSwarm(bool orbit, const Vals& v, const Texts& s, const std::string& balls, const std::string& masses) {
  if (orbit) return std::make_shared<FieldRun<inst::ParticleFM<inst::OrbPhys, true>>>(true, v, s, balls, masses);
  return std::make_shared<FieldRun<inst::ParticleFM<inst::VecPhys, false>>>(false, v, s, "", "");
}

}  // namespace fn::dev::sound
