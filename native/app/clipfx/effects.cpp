// Fortuan Native (task NGP clipfx): see effects.h.
#include "clipfx/effects.h"

#include <algorithm>
#include <cmath>

namespace fn::clipfx {

namespace {

struct Biquad {
  double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
  float run(float x) {
    double y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return (float)y;
  }
  // RBJ cookbook: 0 low shelf, 1 bell, 2 high shelf
  void set(int kind, double f, double q, double db, double sr) {
    double A = std::pow(10, db / 40), w = 2 * kPi * std::clamp(f, 10.0, sr * 0.45) / sr, cs = std::cos(w), sn = std::sin(w), al = sn / (2 * q);
    double B0, B1, B2, A0, A1, A2;
    if (kind == 1) {
      B0 = 1 + al * A; B1 = -2 * cs; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cs; A2 = 1 - al / A;
    } else {
      double s = 2 * std::sqrt(A) * al;
      if (kind == 0) {
        B0 = A * ((A + 1) - (A - 1) * cs + s); B1 = 2 * A * ((A - 1) - (A + 1) * cs); B2 = A * ((A + 1) - (A - 1) * cs - s);
        A0 = (A + 1) + (A - 1) * cs + s; A1 = -2 * ((A - 1) + (A + 1) * cs); A2 = (A + 1) + (A - 1) * cs - s;
      } else {
        B0 = A * ((A + 1) + (A - 1) * cs + s); B1 = -2 * A * ((A - 1) + (A + 1) * cs); B2 = A * ((A + 1) + (A - 1) * cs - s);
        A0 = (A + 1) - (A - 1) * cs + s; A1 = 2 * ((A - 1) - (A + 1) * cs); A2 = (A + 1) - (A - 1) * cs - s;
      }
    }
    b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
  }
  // the browser's low pass and high pass: Q in dB of resonance
  void pass(bool high, double f, double qDb, double sr) {
    const double w = 2 * kPi * std::clamp(f, 10.0, sr * 0.49) / sr, cs = std::cos(w), al = std::sin(w) / (2 * std::pow(10, qDb / 20)), k = high ? 1 + cs : 1 - cs, A0 = 1 + al;
    b0 = b2 = k / 2 / A0; b1 = (high ? -k : k) / A0; a1 = -2 * cs / A0; a2 = (1 - al) / A0;
  }
};

// a delay line read between two samples
struct Line {
  std::vector<float> d;
  size_t w = 0;
  explicit Line(double most) : d((size_t)std::max(4.0, std::ceil(most) + 4), 0.f) {}
  float read(double back) const {
    back = std::clamp(back, 1.0, (double)d.size() - 2);
    const size_t n = (size_t)back, i = (w + d.size() - n) % d.size(), j = (i + d.size() - 1) % d.size();
    const float f = (float)(back - (double)n);
    return d[i] * (1 - f) + d[j] * f;
  }
  void write(float x) { d[w] = x; if (++w >= d.size()) w = 0; }
};

void eq(const FxSpec& f, Buf& b) {
  for (auto& c : b.ch) {
    Biquad lo, mid, hi;
    lo.set(0, 120, 0.707, f.get("lo", 0), b.sr);
    mid.set(1, f.get("mf", 1000), 1.0, f.get("mid", 0), b.sr);
    hi.set(2, 8000, 0.707, f.get("hi", 0), b.sr);
    for (float& x : c) x = hi.run(mid.run(lo.run(x)));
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

// the old app's Drive: x / (1 + |x|), averaged between samples (its antiderivative) against harsh aliasing, full scale stays full scale
void drive(const FxSpec& f, Buf& b) {
  const double amt = std::clamp(f.get("drive", 30), 0.0, 100.0), mix = std::clamp(f.get("mix", 100), 0.0, 100.0) / 100;
  const double g = .05 + 1.5 * amt, out = (1 + g) / g / (1 + amt / 60), R = 1 - 2 * kPi * 3 / b.sr;
  for (auto& c : b.ch) {
    double x0 = 0, F0 = 0, dx = 0, dy = 0;
    for (float& s : c) {
      const double u = g * s, a = std::fabs(u), F = a - std::log1p(a), d = u - x0, m = .5 * (u + x0);
      const double y = (std::fabs(d) > 1e-5 ? (F - F0) / d : m / (1 + std::fabs(m))) * out;
      x0 = u; F0 = F;
      dy = y - dx + R * dy;  // no DC
      dx = y;
      s = (float)(s * (1 - mix) + dy * mix);
    }
  }
}

void filter(const FxSpec& f, Buf& b) {
  for (auto& c : b.ch) {
    Biquad q;
    q.pass(false, f.get("freq", 2500), f.get("q", 1), b.sr);
    for (float& x : c) x = q.run(x);
  }
}

// the old app's Timeless delay: each echo goes through a high pass, a low pass and a soft clip, with a slow wobble like tape
void tapeDelay(const FxSpec& f, Buf& b, double spb) {
  b.stereo();
  const double T = std::clamp(f.get("time", 1.5), 1 / 16.0, 8.0) * spb * b.sr, wd = std::clamp(f.get("width", 60), 0.0, 100.0) / 100, wow = std::clamp(f.get("wow", 30), 0.0, 100.0) / 100 * .004 * b.sr;
  const double k = 1 + std::clamp(f.get("drive", 35), 0.0, 100.0) / 100 * 6, tk = std::tanh(k), dw = 2 * kPi * f.get("rate", .6) / b.sr;
  const float fb = (float)(std::clamp(f.get("fb", 45), 0.0, 98.0) / 100), mix = (float)(std::clamp(f.get("mix", 28), 0.0, 100.0) / 100);
  const bool ping = f.get("ping", 0) >= .5;
  const double time[2] = {T, T * (1 + wd * .06)}, wob[2] = {wow, -wow * wd};
  Line L[2] = {Line(time[0] + wow + 2), Line(time[1] + wow + 2)};
  Biquad hp[2], lp[2];
  for (int c = 0; c < 2; ++c) { hp[c].pass(true, f.get("lowcut", 180), 1, b.sr); lp[c].pass(false, f.get("highcut", 4500), 1, b.sr); }
  for (size_t i = 0; i < b.frames(); ++i) {
    const double lfo = std::sin(dw * (double)i);
    float y[2];
    for (int c = 0; c < 2; ++c) y[c] = (float)(std::tanh(std::clamp((double)lp[c].run(hp[c].run(L[c].read(time[c] + wob[c] * lfo))), -1.0, 1.0) * k) / tk);
    for (int c = 0; c < 2; ++c) {
      const float x = b.ch[(size_t)c][i];
      L[c].write((ping && c ? 0 : x) + y[ping ? 1 - c : c] * fb);
      b.ch[(size_t)c][i] = x + y[c] * mix;
    }
  }
}

// the old app's Blur: four short loops of slightly different length feed each other and smear the sound
void blur(const FxSpec& f, Buf& b) {
  static const double R[4] = {1, 1.31, 1.73, 2.07};
  b.stereo();
  const double size = std::clamp(f.get("size", .35), .03, 1.5) * b.sr, sp = .25 + std::clamp(f.get("blur", 70), 0.0, 100.0) / 100 * .75, wob = .0025 * b.sr, dw = 2 * kPi * .23 / b.sr;
  const float hold = (float)(std::clamp(f.get("hold", 40), 0.0, 99.0) / 100 * .25), mix = (float)(std::clamp(f.get("mix", 40), 0.0, 100.0) / 100 * 1.4);
  std::vector<Line> L;
  double at[4];
  for (int j = 0; j < 4; ++j) { at[j] = size * (1 + (R[j] - 1) * sp); L.emplace_back(at[j] + wob + 2); }
  Biquad lp;
  lp.pass(false, f.get("tone", 5000), 1, b.sr);
  for (size_t i = 0; i < b.frames(); ++i) {
    const double lfo = wob * std::sin(dw * (double)i);
    float y[2] = {0, 0}, sum = 0;
    for (int j = 0; j < 4; ++j) { const float v = L[(size_t)j].read(at[j] + (j % 2 ? lfo : -lfo)); y[j % 2] += v; sum += v; }
    const float in = .5f * (b.ch[0][i] + b.ch[1][i]) + lp.run(sum * hold);
    for (Line& l : L) l.write(in);
    for (int c = 0; c < 2; ++c) b.ch[(size_t)c][i] += y[c] * mix;
  }
}
}  // namespace

void runFx(const FxSpec& f, Buf& b, double spb) {
  if (!f.on || b.frames() == 0) return;
  if (f.type == "eq") eq(f, b);
  else if (f.type == "comp") comp(f, b);
  else if (f.type == "reverb") reverb(f, b);
  else if (f.type == "delay") delay(f, b, spb);
  else if (f.type == "drive") drive(f, b);
  else if (f.type == "filter") filter(f, b);
  else if (f.type == "tdelay") tapeDelay(f, b, spb);
  else if (f.type == "blur") blur(f, b);
}

const std::vector<FxParam>& fxParams(const std::string& type) {
  static const std::vector<FxParam> e = {{"lo", "Low", -18, 18, "dB"}, {"mid", "Mid", -18, 18, "dB"}, {"mf", "Mid freq", 200, 6000, "Hz"}, {"hi", "High", -18, 18, "dB"}};
  static const std::vector<FxParam> c = {{"thr", "Threshold", -60, 0, "dB"}, {"ratio", "Ratio", 1, 20, ":1"}, {"att", "Attack", 0.1, 100, "ms"}, {"rel", "Release", 10, 1000, "ms"}, {"mk", "Makeup", 0, 24, "dB"}};
  static const std::vector<FxParam> r = {{"size", "Size", 0, 1, ""}, {"damp", "Damp", 0, 1, ""}, {"mix", "Mix", 0, 1, ""}};
  static const std::vector<FxParam> d = {{"time", "Time", 0.0625, 4, "beats"}, {"fb", "Feedback", 0, 0.95, ""}, {"mix", "Mix", 0, 1, ""}};
  static const std::vector<FxParam> dr = {{"drive", "Drive", 0, 100, "%"}, {"mix", "Mix", 0, 100, "%"}};
  static const std::vector<FxParam> fi = {{"freq", "Cutoff", 40, 18000, "Hz"}, {"q", "Resonance", 0.1, 18, ""}};
  static const std::vector<FxParam> td = {{"time", "Time", 0.0625, 4, "beats"}, {"fb", "Feedback", 0, 98, "%"}, {"mix", "Mix", 0, 100, "%"}, {"lowcut", "Low cut", 20, 2000, "Hz"}, {"highcut", "High cut", 800, 20000, "Hz"},
                                          {"drive", "Drive", 0, 100, "%"}, {"wow", "Wow", 0, 100, "%"}, {"rate", "Rate", 0.05, 8, "Hz"}, {"width", "Width", 0, 100, "%"}, {"ping", "Ping-pong", 0, 1, ""}};
  static const std::vector<FxParam> bl = {{"size", "Size", 0.03, 1.5, "s"}, {"blur", "Blur", 0, 100, "%"}, {"hold", "Hold", 0, 99, "%"}, {"tone", "Tone", 500, 16000, "Hz"}, {"mix", "Mix", 0, 100, "%"}};
  static const std::vector<FxParam> none;
  if (type == "drive") return dr;
  if (type == "filter") return fi;
  if (type == "tdelay") return td;
  if (type == "blur") return bl;
  return type == "eq" ? e : type == "comp" ? c : type == "reverb" ? r : type == "delay" ? d : none;
}

}  // namespace fn::clipfx
