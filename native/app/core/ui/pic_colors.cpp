// Fortuan Native: the colour schemes of the Mixer's pictures (pic_colors.h).
#include "core/ui/pic_colors.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

#include "../../../dsp/al_fft.h"
#include "core/ui/theme.h"

namespace fn::ui {
namespace {
struct Stop { float at; SkColor c; };
struct Info { const char *id, *name; };
constexpr Info kInfo[] = {{"", "As the theme has it"}, {"heat", "Temperature heat map"}, {"tri", "Three bands: bass red, mids green, treble blue"},
                          {"bass", "Bass heat"}, {"fire", "Fire"}, {"ice", "Ice"}, {"spectral", "Purple spectral"}, {"white", "Mono white"},
                          {"track", "Track colour"}, {"zones", "Green / yellow / red zones"}, {"rainbow", "Rainbow by frequency"}, {"logo", "Fortuan colours"}};
constexpr Stop kHeat[] = {{0, 0xff1b2a6b}, {.22f, 0xff2f6bff}, {.45f, 0xff25d0c8}, {.65f, 0xffffd23f}, {.85f, 0xffff8a1f}, {1, 0xffff5f46}};
constexpr Stop kFire[] = {{0, 0xff1a0603}, {.3f, 0xff7a1608}, {.55f, 0xffe2420f}, {.78f, 0xffffa21f}, {1, 0xfffff2b0}};
constexpr Stop kIce[] = {{0, 0xff06122a}, {.35f, 0xff1f4fa8}, {.65f, 0xff3fb5e8}, {.85f, 0xffa8ecff}, {1, 0xffffffff}};
constexpr Stop kSpectral[] = {{0, 0xff0b0420}, {.3f, 0xff3b0f73}, {.55f, 0xff8a2bd1}, {.78f, 0xffe04fd6}, {1, 0xffffd1f4}};
constexpr Stop kLogo[] = {{0, 0xff0d1a3a}, {.35f, 0xff4c8dff}, {.62f, 0xff4cc9f0}, {.85f, 0xff3ecf8e}, {1, 0xffdceaf8}};

template <size_t N> SkColor along(const Stop (&st)[N], float v) {
  v = std::clamp(v, 0.f, 1.f);
  size_t i = 1;
  while (i < N - 1 && v > st[i].at) ++i;
  return mix(st[i].c, st[i - 1].c, std::clamp((v - st[i - 1].at) / (st[i].at - st[i - 1].at), 0.f, 1.f));
}
SkColor ofTrack(SkColor c, float v) {
  return v < .6f ? mix(c, 0xff08090c, std::clamp(v / .6f, 0.f, 1.f)) : mix(mix(SK_ColorWHITE, c, .6f), c, std::clamp((v - .6f) / .4f, 0.f, 1.f));
}
SkColor three(const PicBands& b, float v) {
  const float m = std::max({b.lo, b.mid, b.hi, 1e-4f}), r = b.lo / m, g = b.mid / m, t = b.hi / m, k = .3f + .7f * std::clamp(v, 0.f, 1.f);
  auto q = [k](float x) { return (U8CPU)std::clamp(std::lround(x * k), 0L, 255L); };
  return SkColorSetRGB(q(r * 255 + g * 50), q(g * 215 + r * 35 + t * 25), q(t * 255 + g * 20));
}
}  // namespace

PicScheme picScheme(const std::string& id) {
  for (size_t i = 1; i < std::size(kInfo); ++i) if (id == kInfo[i].id) return (PicScheme)i;
  return PicScheme::Default;
}
const char* picSchemeId(PicScheme s) { return kInfo[(size_t)s].id; }
const char* picSchemeName(PicScheme s) { return kInfo[(size_t)s].name; }

SkColor picColor(PicScheme s, float v, SkColor track, const PicBands& b) {
  switch (s) {
    case PicScheme::White: return 0xffe8ecf4;
    case PicScheme::Track: return track;
    case PicScheme::Tri: return three(b, v);
    case PicScheme::Bass: return along(kHeat, b.lo * .85f + v * .15f);
    case PicScheme::Fire: return along(kFire, v);
    case PicScheme::Ice: return along(kIce, v);
    case PicScheme::Spectral: return along(kSpectral, v);
    case PicScheme::Logo: return along(kLogo, v);
    default: return along(kHeat, v);
  }
}

SkColor picPosColor(PicScheme s, float pos, float v, SkColor track) {
  switch (s) {
    case PicScheme::Tri: {
      PicBands b;
      b.lo = std::clamp(1 - pos / .42f, 0.f, 1.f);
      b.hi = std::clamp((pos - .5f) / .35f, 0.f, 1.f);
      b.mid = std::clamp(1 - b.lo - b.hi, 0.f, 1.f);
      return three(b, v);
    }
    case PicScheme::Bass: return along(kHeat, v * (pos < .3f ? 1 : .42f));
    case PicScheme::White: return mix(0xfff2f4f8, 0xff16181e, std::clamp(v, 0.f, 1.f));
    case PicScheme::Track: return ofTrack(track, v);
    case PicScheme::Rainbow: { const SkScalar hsv[3] = {(1 - pos) * 270, .8f, .65f + v * .35f}; return SkHSVToColor(hsv); }
    default: return picColor(s, v, track, {});
  }
}

void picSpectrum(const std::vector<int8_t>& sc, float peak, float out[kPicBands]) {
  const size_t frames = sc.size() / 2, n = frames >= 256 ? 256 : frames >= 128 ? 128 : 0;
  std::fill(out, out + kPicBands, 0.f);
  if (!n) return;
  float re[256];
  std::complex<float> X[129];
  const size_t f0 = frames - n;
  for (size_t i = 0; i < n; ++i) {  // one Hann window of the line's last frames (mono)
    const float w = 0.5f - 0.5f * (float)std::cos(2 * 3.14159265358979323846 * (double)i / (double)(n - 1));
    re[i] = w * (sc[2 * (f0 + i)] + sc[2 * (f0 + i) + 1]) / 254.f;
  }
  static thread_local std::map<size_t, al::dsp::RealFft<float>> plans;  // a power of two up to 256
  plans.try_emplace(n, n).first->second.forward(re, X);
  const float norm = 4.f / (float)n * peak;  // the frames are scaled to their own peak: back to the real level
  for (int b = 0; b < kPicBands; ++b) {
    size_t lo = (size_t)std::lround(std::pow(n / 2.0, (double)b / kPicBands)), hi = (size_t)std::lround(std::pow(n / 2.0, (double)(b + 1) / kPicBands));
    lo = std::max<size_t>(1, lo);
    hi = std::max(lo + 1, std::min(hi, n / 2));
    float m = 0;
    for (size_t k = lo; k < hi; ++k) m = std::max(m, std::sqrt(al::dsp::power(X[k])));
    const float db = m * norm > 1e-6f ? 20 * std::log10(m * norm) : -120;
    out[b] = std::clamp((db + 72) / 72, 0.f, 1.f);
  }
}

namespace {
// the line's last 256 frames, one side or both (side 0 left, 1 right, 2 the two together), under a Hann window
bool windowed(const std::vector<int8_t>& sc, int side, float* re, size_t n) {
  const size_t frames = sc.size() / 2;
  if (frames < n) return false;
  const size_t f0 = frames - n;
  for (size_t i = 0; i < n; ++i) {
    const float w = 0.5f - 0.5f * (float)std::cos(2 * 3.14159265358979323846 * (double)i / (double)(n - 1));
    const float l = sc[2 * (f0 + i)] / 127.f, r = sc[2 * (f0 + i) + 1] / 127.f;
    re[i] = w * (side == 0 ? l : side == 1 ? r : (l + r) / 2);
  }
  return true;
}
al::dsp::RealFft<float>& plan(size_t n) {
  static thread_local std::map<size_t, al::dsp::RealFft<float>> plans;
  return plans.try_emplace(n, n).first->second;
}
float onScale(float amp, float floorDb) {
  const float db = amp > 1e-6f ? 20 * std::log10(amp) : -120;
  return std::clamp((db - floorDb) / -floorDb, 0.f, 1.f);
}
}  // namespace

void picTone(const std::vector<int8_t>& sc, float peak, float out[3]) {
  constexpr size_t n = 256;
  out[0] = out[1] = out[2] = 0;
  float re[n];
  std::complex<float> X[n / 2 + 1];
  if (!windowed(sc, 2, re, n)) return;
  plan(n).forward(re, X);
  // a part's level: the power of all its bins (the window spreads one tone over 1.5 of them)
  static constexpr size_t kFrom[4] = {0, 3, 21, n / 2 + 1};
  const float norm = 4.f / (float)n * peak;
  for (int b = 0; b < 3; ++b) {
    float e = 0;
    for (size_t k = kFrom[b]; k < kFrom[b + 1]; ++k) e += al::dsp::power(X[k]) * (k == 0 ? 0.25f : 1.f);
    out[b] = onScale(std::sqrt(e / 1.5f) * norm, -54);
  }
}

void picFine(const std::vector<int8_t>& sc, float peak, float out[kPicFine]) {
  constexpr size_t n = 256, N = 1024;  // the frames, and the same with silence after them: four times as many points to read from
  std::fill(out, out + kPicFine, 0.f);
  float re[N] = {};
  std::complex<float> X[N / 2 + 1];
  if (!windowed(sc, 2, re, n)) return;
  plan(N).forward(re, X);
  float mag[N / 2 + 1];
  for (size_t k = 0; k <= N / 2; ++k) mag[k] = std::sqrt(al::dsp::power(X[k]));
  const float norm = 4.f / (float)n * peak;
  constexpr double b0 = 2.5, b1 = 448;  // about 120 Hz .. 21 kHz at 48 kHz
  auto bin = [&](double row) { return b0 * std::pow(b1 / b0, row / (kPicFine - 1)); };
  for (int r = 0; r < kPicFine; ++r) {
    const double lo = bin(r - 0.5), hi = bin(r + 0.5), at = bin(r);
    float m;
    if (hi - lo < 1) {  // between two points
      const size_t k = (size_t)at;
      const float t = (float)(at - (double)k);
      m = mag[k] * (1 - t) + mag[std::min(k + 1, N / 2)] * t;
    } else {
      m = 0;
      for (size_t k = (size_t)std::ceil(lo); k <= (size_t)hi && k <= N / 2; ++k) m = std::max(m, mag[k]);
    }
    out[r] = onScale(m * norm, -72);
  }
}

void picStereoBands(const std::vector<int8_t>& sc, float peak, int nb, float* level, float* wide, float* lean) {
  constexpr size_t n = 256;
  for (int b = 0; b < nb; ++b) level[b] = wide[b] = lean[b] = 0;
  float re[n];
  std::complex<float> L[n / 2 + 1], R[n / 2 + 1];
  if (!windowed(sc, 0, re, n)) return;
  plan(n).forward(re, L);
  windowed(sc, 1, re, n);
  plan(n).forward(re, R);
  const float norm = 4.f / (float)n * peak;
  for (int b = 0; b < nb; ++b) {
    size_t lo = (size_t)std::lround(std::pow(n / 2.0, (double)b / nb)), hi = (size_t)std::lround(std::pow(n / 2.0, (double)(b + 1) / nb));
    if (b == 0) lo = 0;
    hi = std::max(lo + 1, std::min(hi, n / 2));
    float el = 0, er = 0, em = 0, es = 0;
    for (size_t k = lo; k < hi; ++k) {
      el += al::dsp::power(L[k]);
      er += al::dsp::power(R[k]);
      em += al::dsp::power(L[k] + R[k]);
      es += al::dsp::power(L[k] - R[k]);
    }
    level[b] = onScale(std::sqrt((el + er) / 2 / std::max<size_t>(1, std::min<size_t>(hi - lo, 2))) * norm, -60);
    wide[b] = em + es > 1e-9f ? std::sqrt(es / (em + es)) : 0;
    lean[b] = el + er > 1e-9f ? (er - el) / (er + el) : 0;
  }
}

PicBands picThree(const float b[kPicBands]) {
  PicBands r;
  for (int i = 0; i < kPicBands; ++i) { float& x = i < 6 ? r.lo : i < 15 ? r.mid : r.hi; x = std::max(x, b[i]); }
  return r;
}

}  // namespace fn::ui
