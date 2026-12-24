// Fortuan Native: what the effects' pictures show of the sound that passes (InstPic::told and ::move; 24 Dec 2026). While a
// picture can be seen, the engine tells what its effect does right now (Processor::drRead in native/engine/core); the parts here
// are drawn over the still picture. One look for all of them: white is the sound, amber what is taken away from it. A delay and a
// reverb show the sound on its way through them: it lights every echo as loud as that echo sounds now.
#pragma once
#include <algorithm>
#include <memory>
#include <vector>

#include "devices/heard.h"
#include "devices/inst_pics_kit.h"

namespace fn::dev::pic {

constexpr float kQuiet = 3e-4f;  // a peak below it (-70 dB) is silence: the picture rests
inline double dbOf(double lin) { return lin > 1e-6 ? 20 * std::log10(lin) : -120; }

// The sound that went into a delay or a reverb, for a picture whose axis is the time since then: how loud it was `ago` seconds
// ago. The engine tells {the peak of what the effect adds, the peak of what goes in} (ChainSlot::wetTap in engine/core/graph.h).
struct Past {
  struct At { double t; float db; };
  std::vector<At> v;  // the oldest first
  double now = 0;
  double db(double ago) const {  // -120: nothing was heard then
    const double t = now - ago;
    if (v.empty() || t < v.front().t || t > now) return -120;
    const auto i = std::lower_bound(v.begin(), v.end(), t, [](const At& a, double q) { return a.t < q; });
    if (i == v.end()) return v.back().db;
    if (i == v.begin()) return i->db;
    const At& p = i[-1];
    return p.db + (i->db - p.db) * (t - p.t) / std::max(1e-6, i->t - p.t);
  }
  double lit(double ago) const { return clampd((db(ago) + 48) / 48, 0, 1); }  // the same as a height
};

// what falling() and past() need from one frame to the next
struct LiveKept { std::vector<double> v; double t = 0; Past past; };
inline LiveKept& liveKept(const PicArgs& a) {
  if (!a.heard->kept) a.heard->kept = std::make_shared<LiveKept>();
  return *std::static_pointer_cast<LiveKept>(a.heard->kept);
}

// Each value goes up at once and falls by at most `fall` a second, like a level meter's.
struct Drop { double v, fall; };
inline const std::vector<double>& falling(const PicArgs& a, const std::vector<Drop>& x) {
  LiveKept& k = liveKept(a);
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

inline double litOf(double lin) { return clampd((dbOf(lin) + 48) / 48, 0, 1); }
// once a frame; `keep`: as many seconds as the picture shows; `in`: how loud it is now, in dB
inline const Past& past(const PicArgs& a, double keep, double in) {
  Past& p = liveKept(a).past;
  p.now = a.heard->now;
  if (p.v.empty() || p.now > p.v.back().t) p.v.push_back({p.now, (float)in});
  size_t old = 0;
  while (old + 1 < p.v.size() && p.v[old + 1].t < p.now - keep) ++old;
  p.v.erase(p.v.begin(), p.v.begin() + (long)old);
  return p;
}
inline const Past& past(const PicArgs& a, double keep) { return past(a, keep, dbOf(a.heard->rep(1))); }
inline bool addsTold(const std::vector<float>& r) { return r.size() >= 2 && (r[0] > kQuiet || r[1] > kQuiet); }
// an echo's bar `r`, lit from its foot as far as the sound of `ago` seconds ago was loud
inline void liveLight(SkCanvas* c, const Past& p, const SkRect& r, double ago, float alpha = .9f) {
  if (const float h = r.height() * (float)p.lit(ago); h > .5f) c->drawRect(SkRect::MakeLTRB(r.left(), r.bottom() - h, r.right(), r.bottom()), fill(white(alpha)));
}
// the sound on its way through the picture: from x0 to x1, `ago` the time at a place, up to `h` over the line (and under it too)
template <class Ago>
void liveTrail(SkCanvas* c, const Past& p, float x0, float x1, float base, float h, bool both, Ago&& ago) {
  SkPathBuilder up;
  up.moveTo(x0, base);
  const int n = std::max(2, (int)((x1 - x0) / 3));
  std::vector<float> y((size_t)n + 1);
  for (int i = 0; i <= n; ++i) up.lineTo(x0 + (x1 - x0) * i / n, base - (y[(size_t)i] = h * (float)p.lit(ago(x0 + (x1 - x0) * i / n))));
  if (both) for (int i = n; i >= 0; --i) up.lineTo(x0 + (x1 - x0) * i / n, base + y[(size_t)i]);
  else up.lineTo(x1, base);
  up.close();
  c->drawPath(up.detach(), fill(white(.2f)));
}

}  // namespace fn::dev::pic
