// Which dials change a device's sound the most? The list behind native/app/devices/main_dials.inc (the two main dials of every
// instrument and effect, and the dial that a finger's slide on the pads moves).
// Every dial, from the settings a new device starts with and from some of its presets, is moved a quarter of its way down and up
// (along its own scale, as the app shows it); the two sounds are compared in 24 bands over time. An overall change of level counts a
// quarter: that is what the Level dials are for. For an instrument it is done twice: over a whole note, and while a note is held
// (what the slide needs: a dial that is only read when a note starts scores 0 there).
//   python3 tools/native-lab/main_dials.py BUILD_DIR [type ...]        writes the input, builds this and prints the tables
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include "../../native/instruments/instrument.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
namespace al { void registerCoreDevices(); }
using namespace al;

struct Dial { std::string k; double lo, hi, def; bool log; };
static double norm(const Dial& d, double v) { v = std::clamp(v, d.lo, d.hi); return d.log && d.lo > 0 ? std::log(v / d.lo) / std::log(d.hi / d.lo) : (v - d.lo) / (d.hi - d.lo); }
static double real(const Dial& d, double t) { t = std::clamp(t, 0.0, 1.0); return d.log && d.lo > 0 ? d.lo * std::pow(d.hi / d.lo, t) : d.lo + (d.hi - d.lo) * t; }
static JValue num(double v) { JValue j; j.t = JValue::Number; j.n = v; return j; }
static void put(JValue& o, const std::string& k, JValue v) { for (auto& d : o.o) if (d.first == k) { d.second = v; return; } o.o.push_back({k, v}); }

constexpr int FFT = 2048, HOP = 2400, BANDS = 24;
constexpr double SR = 48000;
using Pic = std::vector<float>;  // frames x BANDS, dB
static void fft(std::vector<std::complex<float>>& a) {
  const size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
  for (size_t l = 2; l <= n; l <<= 1) {
    const std::complex<float> w = std::polar(1.f, (float)(-2 * M_PI / (double)l));
    for (size_t i = 0; i < n; i += l) { std::complex<float> x = 1; for (size_t k = 0; k < l / 2; ++k, x *= w) { const auto u = a[i + k], v = a[i + k + l / 2] * x; a[i + k] = u + v; a[i + k + l / 2] = u - v; } }
  }
}
static Pic picture(const std::vector<float>& x) {
  Pic P;
  std::vector<std::complex<float>> a(FFT);
  for (size_t f = 0; f + FFT <= x.size(); f += HOP) {
    for (int i = 0; i < FFT; ++i) { const float s = x[f + (size_t)i]; a[(size_t)i] = (std::isfinite(s) ? s : 0) * (.5f - .5f * (float)std::cos(2 * M_PI * i / FFT)); }
    fft(a);
    double e[BANDS] = {};
    for (int i = 1; i < FFT / 2; ++i) { const int b = (int)(std::log2(std::max(1.0, i * SR / FFT / 40)) / 9 * BANDS); if (b < BANDS) e[b] += std::norm(a[(size_t)i]); }
    for (double v : e) P.push_back((float)(10 * std::log10(v + 1e-9)));
  }
  return P;
}
static double apart(const Pic& a, const Pic& b) {  // dB, over the bands that are heard in one of them
  float top = -200;
  for (float v : a) top = std::max(top, v);
  for (float v : b) top = std::max(top, v);
  if (top < -60) return 0;
  const float floor = top - 60;
  double sum = 0, lev = 0; int n = 0;
  auto at = [&](float v) { return std::max(v, floor); };
  for (size_t i = 0; i < a.size() && i < b.size(); ++i) if (a[i] > floor || b[i] > floor) { lev += at(a[i]) - at(b[i]); ++n; }
  if (n < 20) return 0;
  lev /= n;
  for (size_t i = 0; i < a.size() && i < b.size(); ++i) if (a[i] > floor || b[i] > floor) sum += std::fabs(at(a[i]) - at(b[i]) - lev);
  return sum / n + std::fabs(lev) / 4;
}

static std::vector<float> note(const std::string& type, const JValue& state, const Dial* d, double v, bool held) {
  const int B = 128;
  auto I = inst::makeInstrument(type);
  I->prepare(SR); I->setTempo(120); I->setJson(state);
  if (d && !held) I->set(d->k, v);
  std::vector<float> L(B), R(B), out;
  const long on2 = (long)(.9 * SR), off = (long)(1.1 * SR), all = (long)((held ? 1.2 : 1.5) * SR), move = (long)(.35 * SR), from = held ? (long)(.4 * SR) : 0;
  for (long f = 0; f < all; f += B) {
    auto in = [&](long t) { return t >= f && t < f + B; };
    if (in(0)) I->noteOn(0, 48, .8);
    if (!held && in(on2)) I->noteOn(0, 60, .6);
    if (!held && in(off)) { I->noteOff(0, 48); I->noteOff(0, 60); }
    if (d && held && in(move)) I->set(d->k, v);
    std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
    I->process(L.data(), R.data(), B);
    if (f >= from) for (int i = 0; i < B; ++i) out.push_back(.5f * (L[(size_t)i] + R[(size_t)i]) + .25f * (L[(size_t)i] - R[(size_t)i]));
  }
  return out;
}
static std::vector<float> effect(const std::string& type, const JValue& p) {  // a plucked chord, a drum hit, a held tone at two levels
  const int B = 128; const long N = (long)(2.5 * SR);
  RenderContext c; c.sampleRate = SR; c.bpm = 120; AppRandom rnd(std::string("main-dials")); c.appRandom = &rnd;
  auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
  WorkletShell d(std::move(proc), c);
  std::vector<float> iL(B), iR(B), oL(B), oR(B), out;
  uint32_t seed = 1;
  for (long f = 0; f < N; f += B) {
    for (int i = 0; i < B; ++i) {
      const double t = (double)(f + i) / SR, ph = std::fmod(t, .5), w = 2 * M_PI * t;
      seed = seed * 1664525u + 1013904223u;
      const double white = (double)(int32_t)seed / 2147483648.0, pl = t < 1.75 ? std::min(1.0, ph / .003) * std::exp(-ph / .16) : 0, hit = t < 1.75 && ph > .25 ? std::exp(-(ph - .25) / .04) : 0;
      const double x = .25 * pl * (std::sin(110 * w) + .6 * std::sin(220 * w) + .5 * std::sin(331 * w) + .3 * std::sin(1490 * w) + .15 * std::sin(5200 * w)) + .3 * hit * white + (t < 1 ? .03 : t < 1.75 ? .2 : 0) * std::sin(440 * w);
      iL[(size_t)i] = (float)x; iR[(size_t)i] = (float)(x * .9 + .05 * hit * std::sin(900 * w));
    }
    c.currentFrame = (double)f;
    d.process(iL.data(), iR.data(), oL.data(), oR.data(), B);
    for (int i = 0; i < B; ++i) out.push_back(.5f * (oL[(size_t)i] + oR[(size_t)i]) + .25f * (oL[(size_t)i] - oR[(size_t)i]));
  }
  return out;
}

int main(int argc, char** argv) {
  if (argc < 4) { std::fprintf(stderr, "main_dials INPUT.json inst|fx TYPE\n"); return 2; }
  std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue P; std::string err;
  if (!parseJson(ss.str(), P, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 2; }
  const bool ins = std::string(argv[2]) == "inst"; const std::string type = argv[3];
  const JValue& D = P[argv[2]][type];
  if (!ins) { registerCoreDevices(); if (!deviceRegistry().count(type)) { std::printf("%s\n", type.c_str()); return 0; } }
  else if (!inst::makeInstrument(type)) { std::printf("%s\n", type.c_str()); return 0; }
  std::vector<std::tuple<double, double, std::string>> out;
  for (auto& q : D["params"].a) {
    const Dial d{q.a[0].s, q.a[1].n, q.a[2].n, q.a[3].n, q.a[4].n != 0};
    double whole = 0, held = 0;
    for (const JValue& s : D["states"].a) {
      const double v = s[d.k].t == JValue::Number ? s[d.k].n : d.def, t = norm(d, v), lo = real(d, t - .25), hi = real(d, t + .25);
      if (ins) {
        whole += apart(picture(note(type, s, &d, lo, false)), picture(note(type, s, &d, hi, false)));
        held += apart(picture(note(type, s, &d, lo, true)), picture(note(type, s, &d, hi, true)));
      } else {
        JValue a = s, b = s; put(a, d.k, num(lo)); put(b, d.k, num(hi));
        whole += apart(picture(effect(type, a)), picture(effect(type, b)));
      }
    }
    const double n = (double)std::max<size_t>(1, D["states"].a.size());
    out.push_back({whole / n, held / n, d.k});
  }
  std::sort(out.rbegin(), out.rend());
  std::printf("%s", type.c_str());
  for (auto& [w, h, k] : out) if (ins) std::printf(" %s=%.1f/%.1f", k.c_str(), w, h); else std::printf(" %s=%.1f", k.c_str(), w);
  std::printf("\n");
}
