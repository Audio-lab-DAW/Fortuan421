// Fortuan Native: see theme_maker.h. The numbers were judged by eye on the try-it page (docs/native-ui/themes.md); the
// default code gives the colours of docs/native-ui/design-language.md.
#include "core/ui/theme_maker.h"

#include <algorithm>
#include <cmath>

namespace fn::ui {

namespace {
constexpr float kRad = 3.14159265f / 180;
float lin(unsigned v) { const float f = (float)v / 255; return f <= 0.04045f ? f / 12.92f : std::pow((f + 0.055f) / 1.055f, 2.4f); }
U8CPU gam(float v) {
  v = std::clamp(v, 0.f, 1.f);
  return (U8CPU)std::lround((v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f) * 255);
}
float luma(SkColor c) { return 0.2126f * lin(SkColorGetR(c)) + 0.7152f * lin(SkColorGetG(c)) + 0.0722f * lin(SkColorGetB(c)); }
float apart(float a, float b) { const float d = std::fabs(std::fmod(a - b + 540.f, 360.f) - 180.f); return d; }  // degrees between two hues
}  // namespace

float contrastOf(SkColor a, SkColor b) { const float x = luma(a), y = luma(b); return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f); }

void toOklch(SkColor c, float& L, float& C, float& h) {
  const float r = lin(SkColorGetR(c)), g = lin(SkColorGetG(c)), b = lin(SkColorGetB(c));
  const float l = std::cbrt(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b), m = std::cbrt(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b),
              s = std::cbrt(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
  const float A = 1.9779984951f * l - 2.428592205f * m + 0.4505937099f * s, B = 0.0259040371f * l + 0.7827717662f * m - 0.808675766f * s;
  L = 0.2104542553f * l + 0.793617785f * m - 0.0040720468f * s;
  C = std::sqrt(A * A + B * B);
  h = std::fmod(std::atan2(B, A) / kRad + 360.f, 360.f);
}

SkColor fromOklch(float L, float C, float h) {
  L = std::clamp(L, 0.f, 1.f);
  const float ch = std::cos(h * kRad), sh = std::sin(h * kRad);
  float rgb[3] = {0, 0, 0};
  for (int i = 0; i < 40; ++i, C *= 0.95f) {
    const float a = C * ch, b = C * sh;
    const float l = std::pow(L + 0.3963377774f * a + 0.2158037573f * b, 3.f), m = std::pow(L - 0.1055613458f * a - 0.0638541728f * b, 3.f),
                s = std::pow(L - 0.0894841775f * a - 1.291485548f * b, 3.f);
    rgb[0] = 4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s;
    rgb[1] = -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s;
    rgb[2] = -0.0041960863f * l - 0.7034186147f * m + 1.707614701f * s;
    bool in = true;
    for (float v : rgb) in &= v >= -0.0005f && v <= 1.0005f;
    if (in) break;
  }
  return SkColorSetRGB(gam(rgb[0]), gam(rgb[1]), gam(rgb[2]));
}

// Viénot, Brettel and Mollon 1999 for the first two, on linear light; the third after Brettel's plane, simplified
SkColor asColourBlind(SkColor c, int kind) {
  const float r = lin(SkColorGetR(c)), g = lin(SkColorGetG(c)), b = lin(SkColorGetB(c));
  static const float k[3][9] = {{0.11238f, 0.88762f, 0, 0.11238f, 0.88762f, 0, 0.00401f, -0.00401f, 1},
                                {0.29275f, 0.70725f, 0, 0.29275f, 0.70725f, 0, -0.02234f, 0.02234f, 1},
                                {1, 0.1446f, -0.1446f, 0, 0.8592f, 0.1408f, 0, 0.8592f, 0.1408f}};
  const float* q = k[std::clamp(kind, 0, 2)];
  return SkColorSetARGB(SkColorGetA(c), gam(q[0] * r + q[1] * g + q[2] * b), gam(q[3] * r + q[4] * g + q[5] * b), gam(q[6] * r + q[7] * g + q[8] * b));
}

// ---- the code

bool parseThemeCode(const std::string& text, ThemeCode& out) {
  size_t i = 0, e = text.size();
  auto space = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
  while (i < e && space(text[i])) ++i;
  while (e > i && space(text[e - 1])) --e;
  if (e - i < 3 || (text[i] | 32) != 'f' || (text[i + 1] | 32) != 't' || text[i + 2] != '-') return false;
  i += 3;
  int v[6] = {0, 0, 0, 0, 0, 0}, n = 0;
  while (true) {
    if (n == 6) return false;
    const bool minus = i < e && text[i] == '-';
    if (minus) ++i;
    int num = 0, digits = 0;
    while (i < e && text[i] >= '0' && text[i] <= '9' && digits < 4) { num = num * 10 + (text[i++] - '0'); ++digits; }
    if (!digits || digits > 3) return false;
    v[n++] = minus ? -num : num;
    if (i == e) break;
    if (text[i++] != '.') return false;
  }
  if (n < 5) return false;
  const int lo[6] = {0, 0, -100, 0, 0, 0}, hi[6] = {100, 100, 100, 100, 360, 4};
  for (int k = 0; k < 6; ++k) if (v[k] < lo[k] || v[k] > hi[k]) return false;
  out = {v[0], v[1], v[2], v[3], v[4], v[5]};
  return true;
}

std::string printThemeCode(const ThemeCode& c) {
  std::string s = "FT-";
  for (int v : {c.b, c.c, c.w, c.k}) s += std::to_string(v) + ".";
  s += std::to_string(c.a);
  if (c.x) s += "." + std::to_string(c.x);
  return s;
}

// ---- the colours

Theme makeTheme(const ThemeCode& code, const ThemeFlags& flags) {
  Theme t;
  t.id = t.name = printThemeCode(code);
  t.light = code.light();
  t.flat = t.lk = true;
  const bool light = t.light;
  const float k = 0.6f + 0.9f * (float)code.c / 100;  // how far the steps are apart; 1.05 in the middle

  // the ground. Between 38 and 74 no writing reads well on it (a mid grey is too light for white and too dark for black),
  // so the slider eases up to the lightest dark ground and goes on from the darkest light one.
  const float b = (float)code.b;
  float L = b <= 38 ? 0.0092f * b : light ? 0.67f + 0.25f * (b - 55) / 45 : 0.3496f + 0.035f * (b - 38) / 16;

  // the greys' faint colour: a hint of blue in the middle, more of it to the cool side, amber to the warm side
  const float w = (float)code.w / 100;
  struct { float a, b; } tint{};
  auto add = [&](float c, float h) { tint.a += c * std::cos(h * kRad); tint.b += c * std::sin(h * kRad); };
  if (code.x == kGroundBlueprint) add(light ? 0.02f : 0.074f, 258);
  else if (code.x == kGroundChalk) add(0.027f, 156);
  else add(0.003f * (1 - std::fabs(w)), 260);
  add(std::fabs(w) * 0.018f, w < 0 ? 255.f : 70.f);
  const float tc = std::sqrt(tint.a * tint.a + tint.b * tint.b), th = std::atan2(tint.b, tint.a) / kRad;
  auto grey = [&](float l, float share = 1) { return fromOklch(std::clamp(l, 0.f, 1.f), tc * share, th); };

  SkColor well = 0, ground = 0, panel = 0, control = 0, line = 0, line2 = 0;
  for (int i = 0; i < 40; ++i) {  // strong contrast lifts the controls: the ground gives way until writing can read 7:1 on them
    ground = grey(L);
    if (!light) {
      well = grey(L - 0.0328f * k);
      panel = grey(L + 0.0341f * k);
      control = grey(L + 0.0788f * k);
      line = grey(L + 0.093f * k);
      line2 = grey(L + 0.1673f * k);
    } else {
      const float p = std::min(0.99f, L + 0.06f);
      well = grey(L - 0.05f * k);
      panel = grey(p);
      control = grey(p - 0.05f * k);
      line = grey(p - 0.13f * k);
      line2 = grey(p - 0.23f * k);
    }
    if (contrastOf(light ? SK_ColorBLACK : SK_ColorWHITE, control) >= 7.3f && (!light || contrastOf(SK_ColorBLACK, ground) >= 7.6f)) break;
    L += light ? 0.006f : -0.006f;
  }

  if (!light) {  // close to black equal steps can no longer be told apart: panels, controls and lines keep a least distance
    const float more = k / 1.05f;
    auto lift = [&](SkColor& c, float from, SkColor under, float need) {
      for (int i = 0; i < 60 && contrastOf(c, under) < need; ++i) c = grey(from += 0.006f);
    };
    lift(panel, L + 0.0341f * k, ground, 1 + 0.05f * more);
    lift(control, L + 0.0788f * k, panel, 1 + 0.1f * more);
    lift(line, L + 0.093f * k, panel, 1 + 0.19f * more);
    lift(line2, L + 0.1673f * k, panel, 1 + 0.45f * more);
  }

  // writing: from the contrast setting, then further until it reads
  float il = light ? 0.27f - 0.14f * (k - 1.05f) : 0.92f + 0.07f * (k - 1.05f);
  SkColor ink = grey(il, 0.6f);
  for (int i = 0; i < 80 && std::min(contrastOf(ink, control), contrastOf(ink, ground)) < 7.05f; ++i) { il = std::clamp(il + (light ? -0.01f : 0.01f), 0.f, 1.f); ink = grey(il, 0.6f); }
  const float soft = std::pow(k / 1.05f, -0.6f);
  auto quiet = [&](float share, float least) {  // the writing mixed towards the panel, never below `least` : 1 on it
    share *= soft;
    SkColor c = mix(panel, ink, share);
    while (share > 0.02f && contrastOf(c, panel) < least) { share *= 0.94f; c = mix(panel, ink, share); }
    return c;
  };
  t.well = t.display = well;
  t.bg = ground;
  t.chrome = t.panel = t.glass = panel;
  t.strip = control;
  t.panel2 = mix(control, panel, 0.5f);
  t.line = line;
  t.ink = ink;
  t.lab = quiet(0.285f, 5.f);
  t.mut = quiet(0.49f, 3.6f);
  t.dis = quiet(0.685f, 2.f);
  t.tip = control;
  t.tipInk = ink;
  t.tipEdge = line2;

  // the one accent. The blue around 262 is Orbit night's own, a little deeper than what the other hues get.
  const bool noColour = code.x == kGroundInk && flags.accentHue < 0;
  if (noColour) {
    t.accent = t.accentFill = ink;
    t.onAccent = light ? SK_ColorWHITE : well;
  } else {
    const float hue = flags.accentHue >= 0 ? flags.accentHue : (float)code.a, away = apart(hue, 262) / 28, own = std::exp(-away * away);
    const float shift = -2 * own;  // 262 on the slider is his blue, 260
    t.accent = light ? fromOklch(0.55f - 0.01f * own, 0.17f + 0.02f * own, hue + shift) : fromOklch(0.69f - 0.032f * own, 0.17f + 0.0122f * own, hue + shift);
    float fl = light ? 0.5f + 0.05f * own : 0.57f - 0.001f * own;
    const float fc = 0.17f + 0.0217f * own;
    t.accentFill = fromOklch(fl, fc, hue + shift * 0.6f);
    t.onAccent = SK_ColorWHITE;
    for (int i = 0; i < 20 && contrastOf(t.onAccent, t.accentFill) < 4.5f; ++i) t.accentFill = fromOklch(fl -= 0.008f, fc, hue + shift * 0.6f);
    if (!light && hue == 262) { t.accent = 0xff4c8dff; t.accentFill = 0xff2f6fe6; }  // Orbit night's blue to the letter
    // as a line and as writing it must be seen on a panel
    float al = light ? 0.54f : 0.69f;
    for (int i = 0; i < 30 && contrastOf(t.accent, panel) < 3.6f; ++i) t.accent = fromOklch(al += light ? -0.01f : 0.01f, 0.17f, hue + shift);
  }
  t.sel = t.accent;
  t.unit = t.lab;

  // the states with a meaning. As marks and writing they need more depth on a light panel.
  auto state = [&](float l, float c, float h, float deep) { return fromOklch(light ? deep : l, c, h); };
  t.rec = t.over = flags.safe ? state(0.62f, 0.2f, 355, 0.56f) : state(0.66f, 0.185f, 25, 0.57f);
  t.warn = flags.safe ? state(0.83f, 0.14f, 92, 0.62f) : state(0.81f, 0.125f, 84, 0.6f);
  t.ok = flags.safe ? state(0.74f, 0.12f, 240, 0.55f) : state(0.75f, 0.125f, 156, 0.56f);
  t.safe = flags.safe;
  if (flags.safe) {  // blue, light yellow, magenta: apart for every kind of eyes, by lightness as well as by hue
    t.meter[0] = fromOklch(0.42f, 0.11f, 250);
    t.meter[1] = fromOklch(0.66f, 0.13f, 245);
    t.meter[2] = fromOklch(0.9f, 0.14f, 98);
    t.meter[3] = fromOklch(0.6f, 0.23f, 350);
  }

  // controls: one grey, switched on the accent and nothing else
  t.btnTop = t.btnBot = control;
  t.btnTopHi = t.btnBotHi = mix(control, light ? SK_ColorBLACK : SK_ColorWHITE, 0.93f);
  t.btnEdge = light ? mix(ink, panel, 0.35f) : well;
  t.btnInk = ink;
  t.onTop = t.onBot = t.accentFill;
  t.onEdge = mix(SK_ColorBLACK, t.accentFill, 0.45f);

  // the arrangement
  t.lkPage = t.lkLane = ground;
  t.lkSel = mix(panel, ground, 0.6f);
  t.lkSep = mix(line, ground, 0.55f);
  t.lkRuler = panel;
  t.lkRulerLine = line2;
  t.lkRulerTxt = t.lab;
  t.lkHint = t.dis;
  t.lkPlay = ink;
  t.lkGrid = light ? SK_ColorBLACK : SK_ColorWHITE;
  t.lkGridK = (light ? 1.1f : 0.8f) * k / 1.05f;
  t.lkMix = 0xff808080;
  t.lkMixA = 0;
  t.lkClipA = light ? 0.42f : 0.36f;
  t.lkRadius = 1;
  t.lkHead = 0;  // the title bar has the track's own colour, as its header (Ilja's pick CL3, 26 Dec 2026)
  t.lkDarkInk = light;
  if (code.x == kGroundVivid) {  // the clips stand out: nearly their full colour
    t.lkClipA = light ? 0.72f : 0.66f;
    t.lkRadius = 2;
  }

  // the track colours: at 100 the song's own, below 70 all in one band of lightness and strength, between the two on the way
  t.toneL = 0.64f;
  t.toneC = 0.165f;
  if (code.k < 100) {
    t.lkBandL = light ? 0.62f : 0.72f;
    t.lkBandC = 0.025f + 0.15f * (float)code.k / 100;
    t.lkBandMix = std::clamp((100 - (float)code.k) / 30, 0.f, 1.f);
    t.toneC *= t.lkBandC / 0.175f;
  }
  static const std::vector<SkColor> pal = {0xff4874c7, 0xff45ab88, 0xffcdb107, 0xffe44165, 0xffca8a48, 0xffa17ffe, 0xff20c3e5, 0xfffe73c4};
  t.palette = pal;

  // the one sharp corner scale
  t.radius = 1;
  t.radiusL = 3;
  t.radiusW = 4;
  if (light) {  // its small screens are dark, a touch darker than the Dark theme so that they read as screens on paper
    ThemeCode d = code;
    d.b = 20;
    t.screen = std::make_shared<Theme>(makeTheme(d, flags));
    t.display = t.screen->display;
  }
  return t;
}

// ---- the saved themes

const std::vector<SavedTheme>& builtInThemes() {
  // Five with a practical reason; the colours of the big programs people come from; the colours of the themes
  // Fortuan had before 1.853 (their ids are the old ones, so a saved choice stays). A new line here is a new theme.
  static const std::vector<SavedTheme> v = {
      {"dark", "Dark", 0, "FT-22.50.0.100.262"},
      {"bright-dark", "Bright dark", 0, "FT-30.90.-6.100.262.4"},
      {"light", "Light", 0, "FT-100.50.0.62.262"},
      {"contrast", "High contrast", 0, "FT-6.100.0.100.262"},
      {"stage", "Stage", 0, "FT-0.32.0.52.262"},
      {"studio-ableton", "Live style", 1, "FT-38.44.0.78.78"},
      {"studio-logic", "Logic style", 1, "FT-19.52.0.72.255"},
      {"studio-fl", "FL style", 1, "FT-25.50.-62.74.62"},
      {"studio-cubase", "Cubase style", 1, "FT-23.50.-78.66.238"},
      {"studio-bitwig", "Bitwig style", 1, "FT-18.55.34.76.55"},
      {"studio-reaper", "Reaper style", 1, "FT-23.46.0.64.176"},
      {"studio-protools", "Pro Tools style", 1, "FT-27.48.-12.60.148"},
      {"orbit", "Orbit night", 2, "FT-18.62.-30.100.262"},
      {"space", "Space Race", 2, "FT-14.70.-90.100.258"},
      {"blueprint", "Blueprint", 2, "FT-26.70.0.100.240.1"},
      {"blueprint-light", "Blueprint white", 2, "FT-98.55.-95.100.263"},
      {"chalk", "Chalkboard", 2, "FT-25.55.0.80.250.2"},
      {"chart", "Chart paper", 2, "FT-94.55.100.90.264"},
      {"cutaway", "Cutaway nucleus", 2, "FT-20.65.-100.100.256"},
      {"patent", "Patent drawing", 2, "FT-100.70.0.70.0.3"},
      {"patent-dark", "Patent photostat", 2, "FT-14.70.0.70.0.3"},
      {"rutherford", "Rutherford scattering", 2, "FT-14.62.-70.100.82"},
  };
  return v;
}

const SavedTheme* builtInTheme(const std::string& id) {
  for (auto& s : builtInThemes()) if (id == s.id) return &s;
  return id == "flat" ? &builtInThemes()[0] : nullptr;  // Fortuan flat became Dark
}

ThemeCode themeCodeOf(const std::string& idOrCode) {
  ThemeCode c;
  if (parseThemeCode(idOrCode, c)) return c;
  if (const SavedTheme* s = builtInTheme(idOrCode)) parseThemeCode(s->code, c);
  return c;
}

}  // namespace fn::ui
