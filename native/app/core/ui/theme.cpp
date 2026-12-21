// Fortuan Native (task NUI stage 4): see theme.h.
#include "core/ui/theme.h"

#include <algorithm>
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
SkColor withAlpha(SkColor c, float a) { return SkColorSetA(c, (U8CPU)std::clamp(a * 255 + 0.5f, 0.f, 255.f)); }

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

std::vector<std::string> Theme::ids() {
  static const char* order[] = {"rutherford", "orbit", "chart", "space", "chalk", "blueprint", "cutaway", "patent",
                                "patent-dark", "blueprint-light"};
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
  if (t.light) {  // light themes: control faces from the theme's own surfaces instead of the page's dark literals
    t.btnTop = mix(0xffffffff, t.panel2, 0.6f);
    t.btnBot = t.panel2;
    t.btnTopHi = 0xffffffff;
    t.btnBotHi = mix(0xffffffff, t.panel2, 0.5f);
    t.btnEdge = mix(t.ink, t.panel, 0.35f);
    t.btnInk = t.ink;
  }
  if (t.id != "orbit") {  // Orbit night keeps the page's literal blue (--blu1/--blu2); other themes take their accent
    t.onTop = mix(0xffffffff, t.accentFill, 0.12f);
    t.onBot = t.accentFill;
    t.onEdge = mix(0xff000000, t.accentFill, 0.45f);
  }
  return t;
}

}  // namespace fn::ui
