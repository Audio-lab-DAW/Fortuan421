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
SkColor Theme::clipCol(SkColor c) const { return lkMixA > 0 ? mix(lkMix, c, lkMixA) : c; }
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
void setPageTheme(const Theme& t) { gRamp = rampOf(t); }
SkColor pageC(SkColor c) { return map(gRamp, c); }

std::vector<std::string> Theme::ids() {
  static const char* order[] = {"rutherford", "orbit", "chart", "space", "chalk", "blueprint", "cutaway", "patent",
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
  t.focusIn = hex(m, "focusIn", 0xff4c8dff);
  t.focusOut = hex(m, "focusOut", 0xff0b0c10);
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
    t.lkGridK = num("lkGridK", 1);
    t.lkMixA = num("lkMixA", 0);
    t.lkClipA = num("lkClipA", 1);
    t.lkRadius = num("lkRadius", 4);
    t.lkHead = num("lkHead", 0);
    t.lkDarkInk = num("lkDarkInk", 0) > 0;
    t.lkFader = (int)num("lkFader", 0);
    if (num("lkSharp", 0) > 0) { t.radius = 0; t.radiusL = 2; }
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
