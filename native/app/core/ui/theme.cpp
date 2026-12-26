// Fortuan Native: see theme.h.
#include "core/ui/theme.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "core/ui/theme_maker.h"

namespace fn::ui {

SkColor mix(SkColor a, SkColor b, float t) {
  auto m = [t](unsigned x, unsigned y) { return (U8CPU)std::clamp(x * t + y * (1 - t) + 0.5f, 0.f, 255.f); };
  return SkColorSetARGB(m(SkColorGetA(a), SkColorGetA(b)), m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)),
                        m(SkColorGetB(a), SkColorGetB(b)));
}
SkColor shade(SkColor c, float f) { return withAlpha(mix(f < 0 ? SK_ColorBLACK : SK_ColorWHITE, c, std::min(1.f, std::fabs(f))), SkColorGetA(c) / 255.f); }
// A colour at another lightness and strength, its hue kept (OKLCH, where equal lightness looks equally light for every hue).
// Yellows get a little more light, or they turn to mustard. Greys stay grey.
static SkColor banded(SkColor c, float bandL, float bandC, float yellow = 0.05f) {
  auto lin = [](unsigned v) { const float f = v / 255.f; return f <= 0.04045f ? f / 12.92f : std::pow((f + 0.055f) / 1.055f, 2.4f); };
  const float r = lin(SkColorGetR(c)), g = lin(SkColorGetG(c)), b = lin(SkColorGetB(c));
  const float l = std::cbrt(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b), m = std::cbrt(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b),
              s = std::cbrt(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
  const float A = 1.9779984951f * l - 2.428592205f * m + 0.4505937099f * s, B = 0.0259040371f * l + 0.7827717662f * m - 0.808675766f * s;
  const float had = std::sqrt(A * A + B * B), hue = std::atan2(B, A);
  const float dy = (hue - 1.64f) / 0.61f;  // 94 degrees, 35 wide
  const float L = bandL + yellow * std::exp(-dy * dy);
  float C = had < 0.02f ? 0 : bandC;
  SkColor out = c;
  for (int i = 0; i < 40; ++i, C *= 0.95f) {  // less strength until the colour fits the screen
    const float a2 = C * std::cos(hue), b2 = C * std::sin(hue);
    const float l3 = std::pow(L + 0.3963377774f * a2 + 0.2158037573f * b2, 3), m3 = std::pow(L - 0.1055613458f * a2 - 0.0638541728f * b2, 3),
                s3 = std::pow(L - 0.0894841775f * a2 - 1.291485548f * b2, 3);
    const float rgb[3] = {4.0767416621f * l3 - 3.3077115913f * m3 + 0.2309699292f * s3, -1.2684380046f * l3 + 2.6097574011f * m3 - 0.3413193965f * s3,
                          -0.0041960863f * l3 - 0.7034186147f * m3 + 1.707614701f * s3};
    auto u8 = [](float v) { v = std::clamp(v, 0.f, 1.f); return (U8CPU)std::lround((v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f) * 255); };
    out = SkColorSetARGB(SkColorGetA(c), u8(rgb[0]), u8(rgb[1]), u8(rgb[2]));
    if (C == 0 || (rgb[0] >= -0.0005f && rgb[0] <= 1.0005f && rgb[1] >= -0.0005f && rgb[1] <= 1.0005f && rgb[2] >= -0.0005f && rgb[2] <= 1.0005f)) break;
  }
  return out;
}

SkColor Theme::tone(SkColor c, float lighter, float strength) const {
  if (toneL <= 0) return c;
  struct Seen { SkColor in = 0, out = 0; float l = 0, k = 0; };  // as in trackCol
  static Seen seen[128];
  const float l = std::clamp(toneL + lighter, 0.05f, 0.97f), k = toneC * strength;
  Seen& e = seen[(c ^ (c >> 7) ^ (c >> 15) ^ (unsigned)(l * 977) ^ (unsigned)(k * 7919)) & 127];
  if (e.in != c || e.l != l || e.k != k || e.out == 0) e = {c, banded(c, l, k, 0), l, k};
  return e.out;
}

SkColor Theme::clipCol(SkColor c) const { return toneL > 0 ? tone(c) : lkBandL > 0 ? trackCol(c) : lkMixA > 0 ? mix(lkMix, c, lkMixA) : c; }

SkColor Theme::trackCol(SkColor c) const {
  if (lkBandL <= 0) return c;
  // a song has a handful of track colours and every clip of every frame asks: remember the last ones (the UI thread only)
  struct Seen { SkColor in = 0, out = 0; float l = 0, k = 0, m = 0; };
  static Seen seen[32];
  Seen& e = seen[(c ^ (c >> 7) ^ (c >> 15)) & 31];
  if (e.in != c || e.l != lkBandL || e.k != lkBandC || e.m != lkBandMix || e.out == 0)
    e = {c, mix(banded(c, lkBandL, lkBandC), c, lkBandMix), lkBandL, lkBandC, lkBandMix};
  return e.out;
}
SkColor withAlpha(SkColor c, float a) { return SkColorSetA(c, (U8CPU)std::clamp(a * 255 + 0.5f, 0.f, 255.f)); }

static float luma(SkColor c) {
  auto l = [](unsigned v) { const float f = v / 255.f; return f <= 0.04045f ? f / 12.92f : std::pow((f + 0.055f) / 1.055f, 2.4f); };
  return 0.2126f * l(SkColorGetR(c)) + 0.7152f * l(SkColorGetG(c)) + 0.0722f * l(SkColorGetB(c));
}
static float contrast(SkColor a, SkColor b) { const float x = luma(a), y = luma(b); return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f); }
SkColor litColor(const Theme& t, SkColor own) {
  if (!t.flat) return own;
  const int r = SkColorGetR(own), g = SkColorGetG(own), b = SkColorGetB(own);
  if (t.safe) {
    if (own == kSoloBlue) return 0xff2f8fd6;
    if (own == 0xffe0a03b) return 0xffedc82f;                      // Mute, and bypass
    if (own == 0xffd8404a || own == 0xffef4b4b) return 0xffb10b69;  // Record in the track headers and in the Mixer: a deep magenta
  }
  return own == 0 || (r <= 100 && b > r + 90 && b > g + 50) ? t.accentFill : own;
}
SkColor inkOn(SkColor face) { return contrast(SK_ColorWHITE, face) >= 3 ? SK_ColorWHITE : 0xff0b0c0f; }

// the theme's greys, by how light the page's grey is (Orbit night's own tokens sit at these places)
struct Stop { float l; SkColor c; };
struct Ramp { bool on = false, light = false; SkColor accent = 0; Stop stop[11]; };
static Ramp gRamp, gScreenRamp;
static int gScreen = 0;  // > 0: a dark screen is being painted
static float lum(SkColor c) { return (0.299f * SkColorGetR(c) + 0.587f * SkColorGetG(c) + 0.114f * SkColorGetB(c)) / 255; }

static Ramp rampOf(const Theme& t) {
  Ramp r;
  r.on = t.id != "classic";
  r.light = t.light;
  r.accent = t.accent;
  const SkColor well = t.well;
  const SkColor top = t.light ? mix(t.ink, SK_ColorBLACK, 0.7f) : mix(t.ink, SK_ColorWHITE, 0.4f);
  const Stop s[] = {{0, well}, {0.045f, well}, {0.07f, t.bg}, {0.098f, t.chrome}, {0.153f, t.strip}, {0.26f, t.line},
                                       {0.49f, t.dis}, {0.625f, t.mut}, {0.735f, t.lab}, {0.925f, t.ink}, {1, top}};
  for (int i = 0; i < 11; ++i) r.stop[i] = s[i];
  return r;
}

static SkColor map(const Ramp& r, SkColor c) {
  if (!r.on) return c;
  const int R = SkColorGetR(c), G = SkColorGetG(c), B = SkColorGetB(c), chroma = std::max({R, G, B}) - std::min({R, G, B});
  const float l = lum(c);
  SkColor o = c;
  if (chroma <= 50) {
    int i = 1;
    while (i < 10 && r.stop[i].l < l) ++i;
    const auto &a = r.stop[i - 1], &z = r.stop[i];
    o = mix(z.c, a.c, std::clamp((l - a.l) / (z.l - a.l), 0.f, 1.f));
  } else if (B > R + 90 && B > G + 50) {
    o = r.accent;
  } else if (r.light && l > 0.5f) {
    o = mix(c, SK_ColorBLACK, 0.55f);  // pastel inks are unreadable on paper
  }
  return SkColorSetA(o, SkColorGetA(c));
}
ThemeFlags themeFlags;
static Theme& pageSlot() { static Theme t = Theme::load(Theme::kDefault); return t; }
void setPageTheme(const Theme& t) {
  gRamp = rampOf(t);
  if (t.screen) gScreenRamp = rampOf(*t.screen);
  pageSlot() = t;
}
const Theme& pageTheme() {
  const Theme& t = pageSlot();
  return gScreen && t.screen ? *t.screen : t;
}
ScreenColours::ScreenColours() { ++gScreen; }
ScreenColours::~ScreenColours() { --gScreen; }
SkColor flatRun(SkColor a, SkColor b) {  // each counts by how solid it is: a run into nothing keeps its colour
  const float x = (float)SkColorGetA(a), y = (float)SkColorGetA(b), sum = x + y;
  auto ch = [&](unsigned p, unsigned q) { return sum > 0 ? (U8CPU)std::lround((p * x + q * y) / sum) : 0u; };
  return SkColorSetARGB((U8CPU)std::lround(sum / 2), ch(SkColorGetR(a), SkColorGetR(b)), ch(SkColorGetG(a), SkColorGetG(b)), ch(SkColorGetB(a), SkColorGetB(b)));
}
SkColor pageC(SkColor c) { return map(gScreen && pageSlot().screen ? gScreenRamp : gRamp, c); }

std::vector<std::string> Theme::ids() {
  std::vector<std::string> v;
  for (auto& s : builtInThemes()) v.push_back(s.id);
  return v;
}

// Orbit night as it was before the flat look (theme.h)
static Theme classic() {
  Theme t;
  t.bg = 0xff101214;
  t.chrome = 0xff17191c;
  t.panel = 0xff121216;
  t.panel2 = 0xff18181d;
  t.strip = 0xff24272e;
  t.display = 0xff0b0c10;
  t.glass = 0xff1a1a22;
  t.line = 0xff25252c;
  t.ink = 0xffececf1;
  t.lab = 0xffbabac5;
  t.mut = 0xff9f9fab;
  t.dis = 0xff7b7d88;
  t.accent = 0xff4c8dff;
  t.onAccent = 0xffffffff;
  t.accentFill = 0xff2f6fe6;
  t.sel = 0xfff5c84c;
  t.unit = 0xffffb547;
  t.rec = 0xffff4d4d;
  t.over = 0xffff6b6b;
  t.warn = 0xfff5c84c;
  t.ok = 0xff3ecf8e;
  t.tip = 0xff2a2a33;
  t.tipInk = 0xffececf1;
  t.tipEdge = 0xff737583;
  return t;
}

Theme Theme::load(const std::string& want) {
  if (want == "classic") return classic();
  ThemeCode c;
  if (parseThemeCode(want, c)) return makeTheme(c, themeFlags);
  const SavedTheme* s = builtInTheme(want);
  if (!s) s = builtInTheme(kDefault);
  parseThemeCode(s->code, c);
  Theme t = makeTheme(c, themeFlags);
  t.id = s->id;
  t.name = s->name;
  // the track colours a program is known by: for new tracks and "Also recolour the tracks in this project"
  static const std::map<std::string, std::vector<SkColor>> pals = {
      {"studio-ableton", {0xfffd95a7, 0xfffda43a, 0xfff7f384, 0xffc0f932, 0xff39fdaa, 0xff65fee8, 0xff8dc6fd, 0xff93a9fc, 0xffd670e2, 0xffe3569f, 0xfff46c20, 0xff44c121}},
      {"studio-bitwig", {0xffd92e24, 0xffff5706, 0xffd99d10, 0xff739814, 0xff009d47, 0xff00a694, 0xff0099d9, 0xff5761c6, 0xff9549cb, 0xffd93871, 0xffa37943, 0xffc9c9c9}},
      {"studio-cubase", {0xff5b8fd6, 0xff4bb3c9, 0xff57b88a, 0xff9cc456, 0xffe0c64b, 0xffe89a44, 0xffde5b4d, 0xffd160a0, 0xff9a6bd3, 0xff8fa1b3}},
      {"studio-fl", {0xff7fa6b8, 0xff6fbf8f, 0xffc98aa0, 0xffd6a565, 0xff8f9fe0, 0xffb18fd6, 0xffd97b7b, 0xff6fc2c9}},
      {"studio-logic", {0xff3d8fe0, 0xff4fc267, 0xffe5c344, 0xffe0574f, 0xffe8873d, 0xffa5d04c, 0xff3dc6c0, 0xff6a73e0, 0xffb065d6, 0xffd95c9f}},
      {"studio-protools", {0xff4a6fd6, 0xff3fa65a, 0xff9b5bc9, 0xffc94f9b, 0xffc8423a, 0xffe0a23a, 0xff3fb5c4, 0xff8bc34a, 0xffd66b3a}},
      {"studio-reaper", {0xff818989, 0xff8f9a9a, 0xff7c8c88, 0xff9a9790, 0xff868c9a, 0xff958a8f, 0xff79908f, 0xffa0a096}}};
  if (const auto it = pals.find(t.id); it != pals.end()) t.palette = it->second;
  return t;
}

}  // namespace fn::ui
