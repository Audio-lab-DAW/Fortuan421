// Fortuan Native (task NGP clipfx): see effects.h.
#include "clipfx/effects.h"

#include "../../dsp/al_biquad.h"

#include <algorithm>
#include <cmath>

namespace fn::clipfx {

namespace {

void eq(const FxSpec& f, Buf& b) {
  for (auto& c : b.ch) {
    using al::dsp::Biquad;
    auto at = [&](double hz) { return std::clamp(hz, 10.0, b.sr * 0.45); };
    Biquad lo = Biquad::lowShelf(at(120), 0.707, f.get("lo", 0), b.sr);
    Biquad mid = Biquad::bell(at(f.get("mf", 1000)), 1.0, f.get("mid", 0), b.sr);
    Biquad hi = Biquad::highShelf(at(8000), 0.707, f.get("hi", 0), b.sr);
    for (float& x : c) x = (float)hi.run(mid.run(lo.run(x)));
  }
}

void comp(const FxSpec& f, Buf& b) {
  const double thr = f.get("thr", -18), ratio = std::max(1.0, f.get("ratio", 4)), mk = f.get("mk", 0);
  const double at = std::exp(-1 / (std::max(0.1, f.get("att", 10)) * 1e-3 * b.sr)), rl = std::exp(-1 / (std::max(1.0, f.get("rel", 120)) * 1e-3 * b.sr));
  double env = 0;  // gain reduction, dB (>= 0)
  const size_t n = b.frames();
  for (size_t i = 0; i < n; ++i) {
    float pk = 0;
    for (auto& c : b.ch) pk = std::max(pk, std::fabs(c[i]));
    double lv = 20 * std::log10(std::max(1e-9f, pk)), over = lv - thr, want = over > 0 ? over * (1 - 1 / ratio) : 0;
    env = want > env ? at * env + (1 - at) * want : rl * env + (1 - rl) * want;
    float g = (float)std::pow(10, (mk - env) / 20);
    for (auto& c : b.ch) c[i] *= g;
  }
}

struct Comb {
  std::vector<float> d; size_t i = 0; float st = 0;
  float run(float x, float fb, float damp) { float y = d[i]; st = y * (1 - damp) + st * damp; d[i] = x + st * fb; if (++i >= d.size()) i = 0; return y; }
};
struct Allpass {
  std::vector<float> d; size_t i = 0;
  float run(float x) { float y = d[i]; d[i] = x + y * 0.5f; if (++i >= d.size()) i = 0; return y - x; }
};

void reverb(const FxSpec& f, Buf& b) {
  static const int kComb[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617}, kAp[4] = {556, 441, 341, 225};
  const float fb = (float)(0.7 + 0.28 * std::clamp(f.get("size", 0.6), 0.0, 1.0)), damp = (float)std::clamp(f.get("damp", 0.4), 0.0, 1.0) * 0.4f;
  const float mix = (float)std::clamp(f.get("mix", 0.3), 0.0, 1.0);
  const double k = b.sr / 44100.0;
  b.stereo();
  const size_t n = b.frames();
  std::vector<float> in(n);
  for (size_t i = 0; i < n; ++i) in[i] = (b.ch[0][i] + b.ch[1][i]) * 0.015f;
  for (int c = 0; c < 2; ++c) {
    Comb cb[8];
    Allpass ap[4];
    for (int q = 0; q < 8; ++q) cb[q].d.assign((size_t)std::max(1.0, (kComb[q] + 23 * c) * k), 0.f);
    for (int q = 0; q < 4; ++q) ap[q].d.assign((size_t)std::max(1.0, (kAp[q] + 23 * c) * k), 0.f);
    auto& o = b.ch[c];
    for (size_t i = 0; i < n; ++i) {
      float s = 0;
      for (auto& q : cb) s += q.run(in[i], fb, damp);
      for (auto& q : ap) s = q.run(s);
      o[i] = o[i] * (1 - mix) + s * mix * 3.f;
    }
  }
}

void delay(const FxSpec& f, Buf& b, double spb) {
  const size_t D = (size_t)std::max(1.0, std::clamp(f.get("time", 0.75), 1 / 16.0, 8.0) * spb * b.sr);
  const float fb = (float)std::clamp(f.get("fb", 0.35), 0.0, 0.95), mix = (float)std::clamp(f.get("mix", 0.3), 0.0, 1.0);
  for (auto& c : b.ch) {
    std::vector<float> line(D, 0.f);
    size_t w = 0;
    for (float& x : c) {
      float y = line[w];
      line[w] = x + y * fb;
      if (++w >= D) w = 0;
      x = x * (1 - mix) + y * mix;
    }
  }
}
}  // namespace

void runFx(const FxSpec& f, Buf& b, double spb) {
  if (!f.on || b.frames() == 0) return;
  if (f.type == "eq") eq(f, b);
  else if (f.type == "comp") comp(f, b);
  else if (f.type == "reverb") reverb(f, b);
  else if (f.type == "delay") delay(f, b, spb);
}

const std::vector<FxParam>& fxParams(const std::string& type) {
  static const std::vector<FxParam> e = {{"lo", "Low", -18, 18, "dB"}, {"mid", "Mid", -18, 18, "dB"}, {"mf", "Mid freq", 200, 6000, "Hz"}, {"hi", "High", -18, 18, "dB"}};
  static const std::vector<FxParam> c = {{"thr", "Threshold", -60, 0, "dB"}, {"ratio", "Ratio", 1, 20, ":1"}, {"att", "Attack", 0.1, 100, "ms"}, {"rel", "Release", 10, 1000, "ms"}, {"mk", "Makeup", 0, 24, "dB"}};
  static const std::vector<FxParam> r = {{"size", "Size", 0, 1, ""}, {"damp", "Damp", 0, 1, ""}, {"mix", "Mix", 0, 1, ""}};
  static const std::vector<FxParam> d = {{"time", "Time", 0.0625, 4, "beats"}, {"fb", "Feedback", 0, 0.95, ""}, {"mix", "Mix", 0, 1, ""}};
  static const std::vector<FxParam> none;
  return type == "eq" ? e : type == "comp" ? c : type == "reverb" ? r : type == "delay" ? d : none;
}

}  // namespace fn::clipfx
