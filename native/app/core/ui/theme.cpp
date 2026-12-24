// Fortuan Native (task NUI stage 4): see theme.h.
#include "core/ui/theme.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

#include "core/ui/resources.h"

namespace fn::ui {

SkColor mix(SkColor a, SkColor b, float t) {
  auto m = [t](unsigned x, unsigned y) { return (U8CPU)std::clamp(x * t + y * (1 - t) + 0.5f, 0.f, 255.f); };
  return SkColorSetARGB(m(SkColorGetA(a), SkColorGetA(b)), m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)),
                        m(SkColorGetB(a), SkColorGetB(b)));
}
SkColor shade(SkColor c, float f) { return withAlpha(mix(f < 0 ? SK_ColorBLACK : SK_ColorWHITE, c, std::min(1.f, std::fabs(f))), SkColorGetA(c) / 255.f); }
// A colour at another lightness and strength, its hue kept (OKLCH, where equal lightness looks equally light for every hue).
// Yellows get a little more light, or they turn to mustard. Greys stay grey.
static SkColor banded(SkColor c, float bandL, float bandC) {
  auto lin = [](unsigned v) { const float f = v / 255.f; return f <= 0.04045f ? f / 12.92f : std::pow((f + 0.055f) / 1.055f, 2.4f); };
  const float r = lin(SkColorGetR(c)), g = lin(SkColorGetG(c)), b = lin(SkColorGetB(c));
  const float l = std::cbrt(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b), m = std::cbrt(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b),
              s = std::cbrt(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
  const float A = 1.9779984951f * l - 2.428592205f * m + 0.4505937099f * s, B = 0.0259040371f * l + 0.7827717662f * m - 0.808675766f * s;
  const float had = std::sqrt(A * A + B * B), hue = std::atan2(B, A);
  const float dy = (hue - 1.64f) / 0.61f;  // 94 degrees, 35 wide
  const float L = bandL + 0.05f * std::exp(-dy * dy);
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

SkColor Theme::clipCol(SkColor c) const { return lkBandL > 0 ? trackCol(c) : lkMixA > 0 ? mix(lkMix, c, lkMixA) : c; }

SkColor Theme::trackCol(SkColor c) const {
  if (lkBandL <= 0) return c;
  // a song has a handful of track colours and every clip of every frame asks: remember the last ones (the UI thread only)
  struct Seen { SkColor in = 0, out = 0; float l = 0, k = 0; };
  static Seen seen[32];
  Seen& e = seen[(c ^ (c >> 7) ^ (c >> 15)) & 31];
  if (e.in != c || e.l != lkBandL || e.k != lkBandC || e.out == 0) e = {c, banded(c, lkBandL, lkBandC), lkBandL, lkBandC};
  return e.out;
}
SkColor withAlpha(SkColor c, float a) { return SkColorSetA(c, (U8CPU)std::clamp(a * 255 + 0.5f, 0.f, 255.f)); }

Shade pageShade;
SkColor shaded(SkColor c, float k) {
  if (pageShade.plain()) return c;
  SkScalar h[3];
  SkColorToHSV(c, h);
  if (pageShade.hue != 215 || pageShade.tint != 25) {  // the tint keeps how light the surface is
    const float light = h[2];
    const SkScalar to[3] = {std::clamp(pageShade.hue, 0.f, 359.9f), std::clamp(pageShade.tint / 100 * 0.62f, 0.f, 1.f) * (light > 0.6f ? 0.35f : 1.f), light};
    c = mix(SkHSVToColor(to), c, k);
  }
  const float d = (pageShade.bright - 35) / 100;
  if (d) c = mix(d > 0 ? 0xffffffff : 0xff000000, c, std::fabs(d) * (d > 0 ? 0.5f : 2.4f) * k);
  return c;
}
static float luma(SkColor c) {
  auto l = [](unsigned v) { const float f = v / 255.f; return f <= 0.04045f ? f / 12.92f : std::pow((f + 0.055f) / 1.055f, 2.4f); };
  return 0.2126f * l(SkColorGetR(c)) + 0.7152f * l(SkColorGetG(c)) + 0.0722f * l(SkColorGetB(c));
}
static float contrast(SkColor a, SkColor b) { const float x = luma(a), y = luma(b); return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f); }
SkColor litColor(const Theme& t, SkColor own) {
  if (!t.flat) return own;
  const int r = SkColorGetR(own), g = SkColorGetG(own), b = SkColorGetB(own);
  return own == 0 || (r <= 100 && b > r + 90 && b > g + 50) ? t.accentFill : own;
}
SkColor inkOn(SkColor face) { return contrast(SK_ColorWHITE, face) >= 3 ? SK_ColorWHITE : 0xff0b0c0f; }

// "name": {"$type": "color", "$value": "#RRGGBB"} pairs and the few strings of $extensions.audiolab we need
static std::map<std::string, std::string> scan(const char* s, size_t n) {
  std::map<std::string, std::string> out;
  std::string t(s, n);
  size_t p = 0;
  while ((p = t.find("\"$value\"", p)) != std::string::npos) {
    size_t q = t.find('"', t.find(':', p) + 1), e = t.find('"', q + 1);
    std::string val = t.substr(q + 1, e - q - 1);
    size_t brace = t.rfind('{', p), ke = t.rfind('"', brace), ks = t.rfind('"', ke - 1);
    out[t.substr(ks + 1, ke - ks - 1)] = val;
    p = e;
  }
  for (std::string k : {"name", "mode"}) {
    size_t a = t.find("\"audiolab\""), f = a == std::string::npos ? a : t.find("\"" + k + "\"", a);
    if (f == std::string::npos) continue;
    size_t q = t.find('"', t.find(':', f) + 1), e = t.find('"', q + 1);
    out["@" + k] = t.substr(q + 1, e - q - 1);
  }
  return out;
}

static SkColor hex(const std::map<std::string, std::string>& m, const char* k, SkColor def) {
  auto it = m.find(k);
  if (it == m.end() || it->second.size() < 7 || it->second[0] != '#') return def;
  return 0xff000000 | (SkColor)std::strtoul(it->second.c_str() + 1, nullptr, 16);
}

// the theme's greys, by how light the page's grey is (Orbit night's own tokens sit at these places)
struct Stop { float l; SkColor c; };
struct Ramp { bool on = false, light = false; SkColor accent = 0; Stop stop[11]; };
static Ramp gRamp;
static float lum(SkColor c) { return (0.299f * SkColorGetR(c) + 0.587f * SkColorGetG(c) + 0.114f * SkColorGetB(c)) / 255; }

static Ramp rampOf(const Theme& t) {
  Ramp r;
  r.on = t.id != "orbit";
  r.light = t.light;
  r.accent = t.accent;
  const SkColor well = t.light ? mix(t.bg, t.line, 0.6f) : t.display;  // a light theme's display colour is dark: wells are not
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
static Theme& pageSlot() { static Theme t = Theme::load("orbit"); return t; }
void setPageTheme(const Theme& t) { gRamp = rampOf(t); pageSlot() = t; }
const Theme& pageTheme() { return pageSlot(); }
SkColor flatRun(SkColor a, SkColor b) {  // each counts by how solid it is: a run into nothing keeps its colour
  const float x = (float)SkColorGetA(a), y = (float)SkColorGetA(b), sum = x + y;
  auto ch = [&](unsigned p, unsigned q) { return sum > 0 ? (U8CPU)std::lround((p * x + q * y) / sum) : 0u; };
  return SkColorSetARGB((U8CPU)std::lround(sum / 2), ch(SkColorGetR(a), SkColorGetR(b)), ch(SkColorGetG(a), SkColorGetG(b)), ch(SkColorGetB(a), SkColorGetB(b)));
}
SkColor pageC(SkColor c) { return map(gRamp, c); }

std::vector<std::string> Theme::ids() {
  static const char* order[] = {"rutherford", "orbit", "flat", "chart", "space", "chalk", "blueprint", "cutaway", "patent",
                                "patent-dark", "blueprint-light",
                                // the looks of other DAWs, in the web app's order
                                "studio-ableton", "studio-fl", "studio-cubase", "studio-logic", "studio-bitwig", "studio-protools", "studio-reaper"};
  std::vector<std::string> v;
  for (const char* id : order)
    if (res::find((std::string("themes/") + id + ".tokens.json").c_str())) v.push_back(id);
  return v;
}

Theme Theme::load(const std::string& want) {
  Theme t;
  // Orbit night (A1) as in the page's TM_THEMES, the fallback for anything a file leaves out
  std::map<std::string, std::string> m;
  const res::Blob* b = res::find(("themes/" + want + ".tokens.json").c_str());
  if (!b) b = res::find("themes/orbit.tokens.json");
  if (b) m = scan((const char*)b->data, b->size);
  t.id = b ? std::string(b->name).substr(7, std::strlen(b->name) - 7 - 12) : "orbit";
  if (m.count("@name")) t.name = m["@name"];
  t.light = m["@mode"] == "light";
  t.bg = hex(m, "bg", 0xff101214);
  t.chrome = hex(m, "chrome", 0xff17191c);
  t.panel = hex(m, "panel", 0xff121216);
  t.panel2 = hex(m, "panel2", 0xff18181d);
  t.strip = hex(m, "strip", 0xff24272e);
  t.display = hex(m, "display", 0xff0b0c10);
  t.glass = hex(m, "glass", 0xff1a1a22);
  t.line = hex(m, "line", 0xff25252c);
  t.ink = hex(m, "ink", 0xffececf1);
  t.lab = hex(m, "lab", 0xffbabac5);
  t.mut = hex(m, "mut", 0xff9f9fab);
  t.dis = hex(m, "dis", 0xff7b7d88);
  t.accent = hex(m, "accent", 0xff4c8dff);
  t.onAccent = hex(m, "onAccent", 0xffffffff);
  t.accentFill = hex(m, "accentFill", 0xff2f6fe6);
  t.sel = hex(m, "sel", 0xfff5c84c);
  t.unit = hex(m, "unit", 0xffffb547);
  t.rec = hex(m, "rec", 0xffff4d4d);
  t.over = hex(m, "over", 0xffff6b6b);
  t.warn = hex(m, "warn", 0xfff5c84c);
  t.ok = hex(m, "ok", 0xff3ecf8e);
  t.tip = hex(m, "tip", 0xff2a2a33);
  t.tipInk = hex(m, "tipInk", 0xffececf1);
  t.tipEdge = hex(m, "tipEdge", 0xff737583);
  if (!pageShade.plain()) {  // a change that would make text hard to read is halved until it reads as well as before
    SkColor* surf[] = {&t.bg, &t.chrome, &t.panel, &t.panel2, &t.strip, &t.display, &t.glass, &t.line};
    for (float k = 1; k > 0.01f; k /= 2) {
      auto reads = [&](SkColor s) { const float want = std::min(4.5f, contrast(t.mut, s)); return contrast(t.mut, shaded(s, k)) >= want - 0.01f; };
      if (!reads(t.panel2) || !reads(t.chrome) || !reads(t.panel)) continue;
      for (SkColor* s : surf) *s = shaded(*s, k);
      break;
    }
  }
  if (t.light) {  // light themes: control faces from the theme's own surfaces instead of the page's dark literals
    t.btnTop = mix(0xffffffff, t.panel2, 0.6f);
    t.btnBot = t.panel2;
    t.btnTopHi = 0xffffffff;
    t.btnBotHi = mix(0xffffffff, t.panel2, 0.5f);
    t.btnEdge = mix(t.ink, t.panel, 0.35f);
    t.btnInk = t.ink;
  }
  if (!t.light && t.id != "orbit") {  // dark themes: the page's button greys in the theme's own greys
    const Ramp r = rampOf(t);
    for (SkColor* k : {&t.btnTop, &t.btnBot, &t.btnTopHi, &t.btnBotHi, &t.btnEdge, &t.btnInk}) *k = map(r, *k);
  }
  if (t.id != "orbit") {  // Orbit night keeps the page's literal blue (--blu1/--blu2); other themes take their accent
    t.onTop = mix(0xffffffff, t.accentFill, 0.12f);
    t.onBot = t.accentFill;
    t.onEdge = mix(0xff000000, t.accentFill, 0.45f);
  }
  if (m.count("lkLane")) {
    auto num = [&](const char* k, float d) { auto it = m.find(k); return it == m.end() ? d : (float)std::atof(it->second.c_str()); };
    t.lk = true;
    t.lkPage = hex(m, "lkPage", t.bg);
    t.lkLane = hex(m, "lkLane", t.bg);
    t.lkSel = hex(m, "lkSel", t.lkLane);
    t.lkSep = hex(m, "lkSep", t.line);
    t.lkRuler = hex(m, "lkRuler", t.chrome);
    t.lkRulerLine = hex(m, "lkRulerLine", t.line);
    t.lkRulerTxt = hex(m, "lkRulerTxt", t.ink);
    t.lkHint = hex(m, "lkHint", t.mut);
    t.lkPlay = hex(m, "lkPlay", t.ink);
    t.lkGrid = hex(m, "lkGrid", SK_ColorWHITE);
    t.lkMix = hex(m, "lkMix", 0xff808080);
    if (!pageShade.plain()) {  // Settings > Look > Background: the lanes as in Orbit night, the ruler as far as its numbers stay readable
      for (SkColor* s : {&t.lkPage, &t.lkLane, &t.lkSel, &t.lkSep}) *s = shaded(*s);
      const float want = std::min(4.5f, contrast(t.lkRulerTxt, t.lkRuler));
      float k = 1;
      while (k > 0.01f && contrast(t.lkRulerTxt, shaded(t.lkRuler, k)) < want - 0.01f) k /= 2;
      if (k > 0.01f) for (SkColor* s : {&t.lkRuler, &t.lkRulerLine}) *s = shaded(*s, k);
    }
    t.lkGridK = num("lkGridK", 1);
    t.lkMixA = num("lkMixA", 0);
    t.lkClipA = num("lkClipA", 1);
    t.lkRadius = num("lkRadius", 4);
    t.lkHead = num("lkHead", 0);
    t.lkDarkInk = num("lkDarkInk", 0) > 0;
    t.lkBandL = num("lkBandL", 0);
    t.lkBandC = num("lkBandC", 0);
    t.flat = num("lkFlat", 0) > 0;
    if (t.flat) {  // the design language: a control's face is one grey, switched on it is the accent and nothing else
      t.btnTop = t.btnBot = t.strip;
      t.btnTopHi = t.btnBotHi = mix(t.strip, SK_ColorWHITE, 0.93f);
      t.btnInk = t.ink;
      t.onTop = t.onBot = t.accentFill;
    }
    t.lkFader = (int)num("lkFader", 0);
    if (num("lkSharp", 0) > 0) { t.radius = 0; t.radiusL = 2; }
    if (num("lkCorner", -1) >= 0) { t.radius = num("lkCorner", t.radius); t.radiusL = num("lkCornerL", t.radiusL); }  // the corner scale of the design language
    t.radiusW = num("lkCornerW", t.radiusW);
    const std::string mt = m["lkMeter"];
    auto set = [&](SkColor a, SkColor b, SkColor c, SkColor d) { t.meter[0] = a; t.meter[1] = b; t.meter[2] = c; t.meter[3] = d; };
    if (mt == "lime") set(0xff008c42, 0xff00ff81, 0xfff0eb46, 0xffff363c);
    if (mt == "blue") set(0xff163e8c, 0xff2f7fd8, 0xffe2c63a, 0xffe0433a);
    if (mt == "mint") set(0xff00808c, 0xff00daad, 0xff00fe95, 0xffd63414);
    std::string p = m["lkPal"];
    for (size_t i = 0; (i = p.find('#', i)) != std::string::npos; ++i) t.palette.push_back(0xff000000 | (SkColor)std::strtoul(p.substr(i + 1, 6).c_str(), nullptr, 16));
  }
  return t;
}

}  // namespace fn::ui
