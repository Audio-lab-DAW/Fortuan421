// Fortuan Native (task NUI stage 4): animation helpers. No timers: a view that animates calls animate() and reads its
// tweens in tick(now) / paint() with the window's frame time, so every animation runs on the one frame clock.
#pragma once
#include <algorithm>
#include <cmath>

namespace fn::ui {

inline float easeOut(float t) { return 1 - (1 - t) * (1 - t) * (1 - t); }
inline float easeInOut(float t) { return t < 0.5f ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3.f) / 2; }

struct Tween {
  inline static bool instant = false;  // Settings > Look > Fewer animations: every fade and slide ends at once
  float from = 0, to = 0;
  double t0 = 0, dur = 0;
  void start(float a, float b, double now, double d) { from = a; to = b; t0 = now; dur = instant ? 0 : d; }
  void jump(float v) { from = to = v; dur = 0; }
  float at(double now) const {
    if (dur <= 0 || now >= t0 + dur) return to;
    float k = (float)std::clamp((now - t0) / dur, 0.0, 1.0);
    return from + (to - from) * easeOut(k);
  }
  bool running(double now) const { return dur > 0 && now < t0 + dur; }
};

// A tween that starts on the frame clock. aim() only notes where it goes; the first tick after it starts it at that frame's
// time (at rest the window's clock is the time of a frame long ago, so a tween started from now() would be over at once).
struct Glide {
  Tween w;
  float to = 0;
  double dur = 0;
  bool pend = false;
  bool aim(float v, double d) { if (v == to) return false; to = v; dur = d; pend = true; return true; }
  bool step(double now) { if (pend) { w.start(w.at(now), to, now, dur); pend = false; } return w.running(now); }
  float at(double now) const { return w.at(now); }
  void end() { w.jump(to); pend = false; }
};

}  // namespace fn::ui
