// Fortuan Native: what the effects' pictures show of the sound that passes (InstPic::told and ::move; 24 Dec 2026). While a
// picture can be seen, the engine tells what its effect does right now (Processor::drRead in native/engine/core); the parts here
// are drawn over the still picture. One look for all of them: white is the sound, amber what is taken away from it.
#pragma once
#include <memory>
#include <vector>

#include "devices/heard.h"
#include "devices/inst_pics_kit.h"

namespace fn::dev::pic {

constexpr float kQuiet = 3e-4f;  // a peak below it (-70 dB) is silence: the picture rests
inline double dbOf(double lin) { return lin > 1e-6 ? 20 * std::log10(lin) : -120; }

// Each value goes up at once and falls by at most `fall` a second, like a level meter's.
struct Drop { double v, fall; };
inline const std::vector<double>& falling(const PicArgs& a, const std::vector<Drop>& x) {
  struct Kept { std::vector<double> v; double t = 0; };
  if (!a.heard->kept) a.heard->kept = std::make_shared<Kept>();
  Kept& k = *std::static_pointer_cast<Kept>(a.heard->kept);
  const double dt = std::max(0., a.heard->now - k.t);
  const bool begins = k.v.size() != x.size();
  if (begins) k.v.resize(x.size());
  for (size_t i = 0; i < x.size(); ++i) k.v[i] = begins ? x[i].v : std::max(x[i].v, k.v[i] - dt * x[i].fall);
  k.t = a.heard->now;
  return k.v;
}

// where the sound is: a white dot; from `was` to it what the effect takes away
inline void liveSpot(SkCanvas* c, float x, float was, float y, SkColor dot = SK_ColorWHITE) {
  if (std::fabs(was - y) > 1) c->drawLine(x, was, x, y, stroke(fxc::kAmber, 2.5f));
  c->drawCircle(x, y, 5, fill(withAlpha(SK_ColorBLACK, .6f)));
  c->drawCircle(x, y, 3.2f, fill(dot));
}
// how much it takes away now, in dB; `db` is above 0
inline void liveDb(SkCanvas* c, const PicArgs& a, double db, float right, float y) {
  if (db > .05) text(c, a, fmt("%.1f dB", -db), right, y, fxc::kAmber, 9.5f, 2, true);
}
// a level bar 3 pt wide standing on `base`
inline void liveBar(SkCanvas* c, float x, float base, float y, SkColor col) {
  if (y < base - .5f) c->drawRect(SkRect::MakeLTRB(x, y, x + 3, base), fill(col));
}

}  // namespace fn::dev::pic
