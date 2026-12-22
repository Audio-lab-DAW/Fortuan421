// Fortuan Native: the colour schemes of the Mixer's pictures (pic_colors.h).
#include "core/ui/pic_colors.h"

#include <algorithm>
#include <cmath>
#include <vector>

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
void fft(float* re, float* im, size_t n) {
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
  }
  for (size_t len = 2; len <= n; len <<= 1) {
    const double a = -2 * 3.14159265358979323846 / (double)len;
    const float wr = (float)std::cos(a), wi = (float)std::sin(a);
    for (size_t i = 0; i < n; i += len) {
      float cr = 1, ci = 0;
      for (size_t k = 0; k < len / 2; ++k) {
        const size_t u = i + k, v = u + len / 2;
        const float tr = re[v] * cr - im[v] * ci, ti = re[v] * ci + im[v] * cr;
        re[v] = re[u] - tr; im[v] = im[u] - ti;
        re[u] += tr; im[u] += ti;
        const float nr = cr * wr - ci * wi;
        ci = cr * wi + ci * wr;
        cr = nr;
      }
    }
  }
}
}  // namespace

void spectrumFft(std::vector<float>& re, std::vector<float>& im) { fft(re.data(), im.data(), std::min(re.size(), im.size())); }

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
  float re[256], im[256] = {};
  const size_t f0 = frames - n;
  for (size_t i = 0; i < n; ++i) {  // one Hann window of the line's last frames (mono)
    const float w = 0.5f - 0.5f * (float)std::cos(2 * 3.14159265358979323846 * (double)i / (double)(n - 1));
    re[i] = w * (sc[2 * (f0 + i)] + sc[2 * (f0 + i) + 1]) / 254.f;
  }
  fft(re, im, n);
  const float norm = 4.f / (float)n * peak;  // the frames are scaled to their own peak: back to the real level
  for (int b = 0; b < kPicBands; ++b) {
    size_t lo = (size_t)std::lround(std::pow(n / 2.0, (double)b / kPicBands)), hi = (size_t)std::lround(std::pow(n / 2.0, (double)(b + 1) / kPicBands));
    lo = std::max<size_t>(1, lo);
    hi = std::max(lo + 1, std::min(hi, n / 2));
    float m = 0;
    for (size_t k = lo; k < hi; ++k) m = std::max(m, std::sqrt(re[k] * re[k] + im[k] * im[k]));
    const float db = m * norm > 1e-6f ? 20 * std::log10(m * norm) : -120;
    out[b] = std::clamp((db + 72) / 72, 0.f, 1.f);
  }
}

PicBands picThree(const float b[kPicBands]) {
  PicBands r;
  for (int i = 0; i < kPicBands; ++i) { float& x = i < 6 ? r.lo : i < 15 ? r.mid : r.hi; x = std::max(x, b[i]); }
  return r;
}

}  // namespace fn::ui
