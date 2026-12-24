// Fortuan Native: a sung line and the notes Sing makes of it, for its picture (see inst_sound.h). The voice is drawn by hand
// here; the notes come from the engine's own note finder with the same settings as in the effect (engine/core/dev_midi.h, Sing).
#include <algorithm>
#include <cmath>
#include <map>

#include "devices/inst_sound.h"

#define al fn_pic_al  // as in inst_sound.cpp
#include "../../instruments/sing_front.h"

namespace fn::dev::sound {
namespace {
// what is sung: from, to (seconds), where it starts and ends (semitones over the first note), how loud (dB). Between two that
// touch the voice slides over; the soft breath at the end of the second phrase is there for the Gate
struct Sung { double t0, t1, a, b, db; };
constexpr Sung kLine[] = {{.12, .52, -2.4, .1, -20}, {.58, .92, 3.25, 3.1, -26}, {.92, 1.34, 5.2, 4.9, -18}, {1.62, 1.98, 7.3, 7.1, -14}, {2.2, 2.46, 3.8, 3.6, -38}, {2.52, 2.86, .2, -.2, -24}};
double smooth(double u) { u = std::clamp(u, 0., 1.); return u * u * (3 - 2 * u); }
}  // namespace

SungLine sungLine(const Vals& v, const Texts& s, int mask, int root) {
  auto num = [&](const char* k, double d) { auto it = v.find(k); return it == v.end() ? d : it->second; };
  auto text = [&](const char* k, const char* d) { auto it = s.find(k); return it == s.end() || it->second.empty() ? std::string(d) : it->second; };
  const std::string range = text("range", "mid"), resp = text("resp", "fast");
  const double base = range == "low" ? 45 : range == "high" ? 76 : 57;
  SungLine o;
  const int n = (int)std::lround(3 / SungLine::kStep);
  o.pitch.assign((size_t)n, 0);
  o.level.assign((size_t)n, -74);
  o.bend.assign((size_t)n, 0);
  for (int i = 0; i < n; ++i) {
    const double t = i * SungLine::kStep;
    o.level[(size_t)i] = (float)(-66 + 1.5 * std::sin(t * 31) + std::sin(t * 77));  // the room
    for (size_t k = 0; k < std::size(kLine); ++k) {
      const Sung& q = kLine[k];
      if (t < q.t0 || t >= q.t1) continue;
      const bool tied = k > 0 && kLine[k - 1].t1 == q.t0;
      const double u = t - q.t0, from = tied ? kLine[k - 1].b : q.a;
      double m = tied ? from + (q.a - from) * smooth(u / .06) + (q.b - q.a) * smooth(u / (q.t1 - q.t0)) : q.a + (q.b - q.a) * smooth(u / (k ? q.t1 - q.t0 : .09));
      m += .28 * smooth((u - .16) / .12) * std::sin(u * 2 * 3.14159265 * 5.5);  // vibrato, once it is held
      o.pitch[(size_t)i] = (float)(base + m);
      const double in = tied ? 1 : smooth(u / .03), out = smooth((q.t1 - t) / .05);
      o.level[(size_t)i] = (float)(-66 + (q.db + 66) * std::min(in, k + 1 < std::size(kLine) && kLine[k + 1].t0 == q.t1 ? 1. : out) - (tied ? 5 * (1 - smooth(u / .05)) : 0));
    }
  }
  fn_pic_al::sng::Seg g;
  int r2 = 12;  // as Sing::parse
  if (resp == "instant") { g.o.on = 1; g.o.ch = 3; } else if (resp == "steady") { g.o.on = 5; g.o.ch = 6; r2 = 15; }
  g.o.rel = std::max(r2, (int)std::lround(num("rel", 60) / 4));
  g.o.gate = num("gate", -48);
  g.o.snap = text("key", "free") == "project" && mask;
  g.o.mask = (uint16_t)mask;
  g.o.root = root;
  const double a = num("vel", 100) / 100, glide = num("glide", 0) / 100;
  auto velocity = [&](double db) { return std::clamp(.85 * (1 - a) + a * std::clamp((db + 50) / 40, .3, 1.), .05, 1.); };
  double left = 0;  // when the voice was last heard
  bool open = false;
  for (int i = 0; i < n + 90; ++i) {  // on until the last note has rung out
    const double t = i * SungLine::kStep;
    const bool in = i < n;
    const double m = in ? o.pitch[(size_t)i] : 0, db = in ? o.level[(size_t)i] : -74;
    g.frame(m, m > 0, db);
    if (m > 0 && db > g.o.gate) left = t + SungLine::kStep;
    for (int k = 0; k < g.evN; ++k) {
      const auto& e = g.ev[k];
      if (e.k != 0 && open) { o.notes.back().t1 = t; o.notes.back().voiceEnd = std::min(t, left); open = false; }
      if (e.k != 1) { o.notes.push_back({t, t, e.p, velocity(e.k == 0 ? e.db : db), t}); open = true; }
    }
    if (open && in && m > 0 && glide > 0) o.bend[(size_t)i] = (float)((m - g.tune - o.notes.back().p) * glide);
  }
  if (open) { o.notes.back().t1 = 3; o.notes.back().voiceEnd = left; }
  return o;
}
}  // namespace fn::dev::sound
