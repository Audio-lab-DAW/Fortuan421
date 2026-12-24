// Fortuan Native: Vector Delay's particles, for its picture (see inst_sound.h). They are moved by the effect's own code, at a
// low sample rate and without sound: where each one flies, and the time, the level and the side it gives its echo there.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>

#include "devices/inst_sound.h"

#define al fn_pic_al  // as in inst_sound.cpp
#include "../../engine/core/dev_dly2.h"

namespace fn::dev::sound {
namespace {
struct EchoRun final : Swarm {
  static constexpr double kRate = 2000, kStep = 1 / 375.;  // the engine moves them every 64 frames of 48 kHz: here every 128
  fn_pic_al::RenderContext c;
  fn_pic_al::dly2::VectorDelay D;
  double at = 0;  // beats
  EchoRun(const Vals& v, const Texts& s, double bpm) : c(with(bpm)), D(c) { set(v, s); }
  static fn_pic_al::RenderContext with(double bpm) {
    fn_pic_al::RenderContext c;
    c.sampleRate = kRate;
    c.bpm = std::max(20., bpm);
    return c;
  }
  void set(const Vals& v, const Texts& s) override {
    fn_pic_al::JValue o;
    o.t = fn_pic_al::JValue::Object;
    for (auto& [k, x] : v) {
      fn_pic_al::JValue j;
      j.t = fn_pic_al::JValue::Number;
      j.n = x;
      o.o.emplace_back(k, j);
    }
    for (auto& [k, x] : s) {
      fn_pic_al::JValue j;
      j.t = fn_pic_al::JValue::String;
      j.s = x == "0" ? "" : x;  // a box that is off
      o.o.emplace_back(k, j);
    }
    D.set(o);
    D.targets();
    D.s.gain = D.kGain; D.s.pan = D.kPan; D.s.cut = std::exp(D.kCut);  // where the engine's glides end
  }
  void run(double seconds) {
    const double bps = c.bpm / 60;
    for (int n = (int)std::ceil(std::min(seconds, 20.) / kStep - 1e-9); n > 0; --n) {
      const double b = kStep * bps;
      D.emit(at, b);
      D.sim(kStep * D.s.spd);
      at += b;
    }
  }
  void look() {
    std::map<int, Dot> o;
    for (int i = 0; i < D.NS; ++i) {
      auto& u = D.v[i];
      D.control(u, i);
      if (!u.live || i >= D.s.n) continue;
      Dot& d = o[i];
      d.slot = i;
      d.x = (float)std::clamp(u.x * D.s.sc, -1., 1.);
      d.y = (float)std::clamp(u.y * D.s.sc, -1., 1.);
      d.mass = (float)u.m;
      d.a = (float)(std::hypot(u.tl, u.tr) / 1.41421356);
      d.size = d.a > 1e-6 ? (float)(std::atan2(u.tr, u.tl) * 4 / 3.14159265358979 - 1) : 0;
      d.start = (float)(u.dT / kRate);
    }
    follow(dots, o);
  }
  void step(double t) override {
    if (beat >= 0) {
      const double d = beat - at;
      if (d < 0 || d > 4) { at = beat; D.nextBurst = -1; }  // the song jumped: the emitter takes the grid from there
      else t = d * 60 / c.bpm;
    }
    run(t);
    look();
  }
};
}  // namespace

std::vector<Dot> echoes(const Vals& v, const Texts& s, double bpm) {
  EchoRun R(v, s, bpm);
  auto any = [&] { for (auto& u : R.D.v) if (u.live) return true; return false; };
  R.run(R.D.s.em ? std::min(.6, R.D.s.life * .35 * 60 / R.c.bpm) : .6);
  for (int i = 0; i < 60 && !any(); ++i) R.run(.1);  // an emitter that skipped its first shots
  for (int i = 0; i < 14; ++i) R.step(.025);
  return std::move(R.dots);
}
std::shared_ptr<Swarm> echoSwarm(const Vals& v, const Texts& s, double bpm) { return std::make_shared<EchoRun>(v, s, bpm); }

}  // namespace fn::dev::sound
