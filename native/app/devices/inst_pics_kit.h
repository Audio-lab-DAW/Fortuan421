// Fortuan Native: values, pens and grab points shared by the instruments' own pictures (inst_pics.cpp, inst_pics2.cpp).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/text.h"
#include "core/ui/flat.h"
#include "core/ui/theme.h"
#include "devices/inst_pics.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/effects/SkGradientShader.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn::dev::pic {
using ui::cornered;
using ui::flatCorner;
using ui::flatPage;
using ui::wellGround;
using ui::withAlpha;

inline double clampd(double v, double a, double b) { return std::min(b, std::max(a, v)); }

// ------------------------------------------------------------------------------------------------- values
struct V {
  const DeviceDef& d;
  const DeviceState& s;
  double operator()(const char* k, double dflt = 0) const {  // the value, the catalog's default, or the one given
    auto it = s.v.find(k);
    if (it != s.v.end()) return it->second;
    if (d.choice(k))  // a choice whose names stand for numbers (FM6's Algorithm)
      if (auto c = s.s.find(k); c != s.s.end() && !c->second.empty()) {
        char* end = nullptr;
        const double x = std::strtod(c->second.c_str(), &end);
        if (end && !*end) return x;
      }
    const ParamDef* p = d.param(k);
    return p ? p->def : dflt;
  }
  std::string text(const char* k, const char* dflt) const {
    auto it = s.s.find(k);
    return it == s.s.end() || it->second.empty() ? dflt : it->second;
  }
};
inline double lo(const DeviceDef& d, const char* k, double f) { const ParamDef* p = d.param(k); return p ? p->lo : f; }
inline double hi(const DeviceDef& d, const char* k, double f) { const ParamDef* p = d.param(k); return p ? p->hi : f; }

template <class... A>
inline std::string fmt(const char* f, A... a) {
  char b[120];
  std::snprintf(b, sizeof b, f, a...);
  return b;
}
inline std::string hzText(double f) { return f >= 1000 ? fmt(f >= 10000 ? "%.1f kHz" : "%.2f kHz", f / 1000) : fmt("%.0f Hz", f); }
inline std::string msText(double s) { return s >= 1 ? fmt("%.2f s", s) : fmt("%.0f ms", s * 1000); }
inline std::string pct(double v) { return fmt("%.0f%%", v); }
inline std::string noteName(int p) {  // C3 = 60, as everywhere in the app
  static const char* N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return std::string(N[((p % 12) + 12) % 12]) + std::to_string((int)std::floor(p / 12.0) - 2);
}
inline double noteBeats(const std::string& s) {  // a note length by its name in the engines' lists; 0: not one (free)
  static const struct { const char* k; double b; } N[] = {{"1/32", .125}, {"1/16", .25}, {"1/16 dotted", .375}, {"1/8 triplet", 1. / 3}, {"1/8", .5},
      {"1/8 dotted", .75}, {"1/4 triplet", 2. / 3}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}, {"4 bars", 16}};
  for (const auto& n : N) if (s == n.k) return n.b;
  return 0;
}
inline double beatSecs() { return 60 / std::max(20., picTempo()); }
inline double hzOf(double n) { return 440 * std::pow(2.0, (n - 69) / 12); }

// ------------------------------------------------------------------------------------------------- pen and paper
inline SkPaint stroke(SkColor c, float w, bool dash = false, float a = 3, float b = 3, float phase = 0) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setColor(c);
  if (dash) {
    const SkScalar iv[2] = {a, b};
    p.setPathEffect(SkDashPathEffect::Make(iv, phase));
  }
  return p;
}
inline SkPaint fill(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
// from a at y0 to b at y1; the flat look has no gradients: one colour
inline SkPaint down(float y0, float y1, SkColor a, SkColor b) {
  if (ui::flatLook()) return fill(ui::flatRun(a, b));
  SkPoint q[2] = {{0, y0}, {0, y1}};
  SkColor cs[2] = {a, b};
  SkPaint p;
  p.setAntiAlias(true);
  p.setShader(SkGradientShader::MakeLinear(q, cs, nullptr, 2, SkTileMode::kClamp));
  return p;
}
inline SkColor white(float a) { return withAlpha(SK_ColorWHITE, a); }

// a white line where the sound is now
inline void playline(SkCanvas* c, float x, float y0, float y1, float a = .85f) { c->drawRect(SkRect::MakeLTRB(x, y0, x + 1.5f, y1), fill(white(a))); }
// a line with a soft edge, without a blur; in the flat look the line alone
inline void glowLine(SkCanvas* c, const SkPath& p, SkColor col, float w, float edge = .22f) {
  if (!ui::flatLook()) c->drawPath(p, stroke(withAlpha(col, edge), w + 3));
  c->drawPath(p, stroke(col, w));
}
// a soft light around a spot: three rings, no blur; in the flat look the spot alone, a little larger
inline void spot(SkCanvas* c, float x, float y, float r, SkColor col, float a) {
  if (ui::flatLook()) { c->drawCircle(x, y, r * 1.15f, fill(withAlpha(col, a))); return; }
  c->drawCircle(x, y, r * 2.2f, fill(withAlpha(col, .12f * a)));
  c->drawCircle(x, y, r * 1.5f, fill(withAlpha(col, .25f * a)));
  c->drawCircle(x, y, r, fill(withAlpha(col, a)));
}

// text on its baseline, align 0 left, 1 centre, 2 right of x
// A caption (bold) is written normally, never in capitals, and semibold (Ilja's pick LB1, 24 Dec 2026)
inline float text(SkCanvas* c, const PicArgs& a, const std::string& s, float x, float y, SkColor col, float size, int align = 0, bool bold = false) {
  if (!a.text) return 0;
  fn::TextStyle st;
  st.size = size;
  st.color = col;
  st.weight = bold ? 600 : 400;
  auto p = a.text->layout(s, st, 1000);
  const float w = p->getMaxIntrinsicWidth();
  p->paint(c, x - (align == 1 ? w / 2 : align == 2 ? w : 0), y - p->getAlphabeticBaseline());
  return w;
}
// the area under a line, then the line
inline void area(SkCanvas* c, const SkPathBuilder& line, float x0, float x1, float base, const SkPaint& under, const SkPaint& over) {
  SkPath l = line.snapshot();
  SkPathBuilder f(l);
  f.lineTo(x1, base).lineTo(x0, base).close();
  c->drawPath(f.detach(), under);
  c->drawPath(l, over);
}
inline void vline(SkCanvas* c, float x, float y0, float y1, const SkPaint& p) { c->drawLine(std::round(x) + .5f, y0, std::round(x) + .5f, y1, p); }
inline void hline(SkCanvas* c, float y, float x0, float x1, const SkPaint& p) { c->drawLine(x0, std::round(y) + .5f, x1, std::round(y) + .5f, p); }

// a sound as one column per point: lowest and highest sample of each
inline void wave(SkCanvas* c, const std::vector<float>& d, double perPt, float x0, float x1, float mid, float amp, const SkPaint& p) {
  SkPathBuilder b;
  const int n = (int)(x1 - x0);
  for (int i = 0; i < n; ++i) {
    size_t a = (size_t)(i * perPt), e = std::max(a + 1, (size_t)((i + 1) * perPt));
    float l = 0, h = 0;
    for (size_t k = a; k < e && k < d.size(); ++k) { l = std::min(l, d[k]); h = std::max(h, d[k]); }
    b.moveTo(x0 + i + .5f, mid - h * amp - .4f).lineTo(x0 + i + .5f, mid - l * amp + .4f);
  }
  c->drawPath(b.detach(), p);
}

// a sound is worked out again only when one of its values moved
template <class T>
const T& memo(const std::string& key, const std::function<T()>& make) {
  static std::map<std::string, T> m;
  auto it = m.find(key);
  if (it != m.end()) return it->second;
  if (m.size() > 8) m.clear();
  return m[key] = make();
}
inline std::string keyOf(const DeviceState& s, const std::string& more = {}) {
  std::string k = s.type + more;
  for (auto& [n, v] : s.v) k += fmt("|%.7g", v);
  for (auto& [n, v] : s.s) k += "|" + v;
  for (auto& [n, v] : s.curves) for (auto& q : v) k += fmt("|%.4g,%.4g", q.first, q.second);
  return k;
}

inline PicHandle handle(std::string id, float x, float y, SkColor c, std::string tag, std::vector<std::string> keys,
                 std::function<void(DeviceState&, SkPoint, SkPoint)> set) {
  PicHandle h;
  h.id = std::move(id);
  h.x = x;
  h.y = y;
  h.c = c;
  h.tag = std::move(tag);
  h.keys = std::move(keys);
  h.set = std::move(set);
  return h;
}

// the notes of a scale as the tuning effects name them ("minor", from the key's note on)
struct ScaleNotes {
  int key = 0, mask = 0xfff;
  ScaleNotes() = default;
  ScaleNotes(int k, const std::string& scale) : key(k) {
    static const struct { const char* k; int m; } S[] = {{"major", 0xab5}, {"minor", 0x5ad}, {"pentmaj", 0x295}, {"pentmin", 0x4a9},
        {"harm", 0x9ad}, {"dorian", 0x6ad}, {"blues", 0x4e9}};
    for (const auto& e : S) if (scale == e.k) mask = e.m;
  }
  bool in(int note) const { return (mask >> (((note - key) % 12 + 12) % 12)) & 1; }
  double nearest(double s) const {
    for (int k = 0; k <= 6; ++k) {
      const int dn = (int)std::floor(s) - k, up = (int)std::ceil(s) + k;
      const bool a = in(dn), b = in(up);
      if (a || b) return a && b ? (s - dn <= up - s ? dn : up) : a ? dn : up;
    }
    return std::round(s);
  }
};
inline const char* pitchClass(int note) {
  static const char* const kName[12] = {"C", "C\xE2\x99\xAF", "D", "D\xE2\x99\xAF", "E", "F", "F\xE2\x99\xAF", "G", "G\xE2\x99\xAF", "A", "A\xE2\x99\xAF", "B"};
  return kName[((note % 12) + 12) % 12];
}
inline double throat(double hz) {  // how loud a sung vowel is over its frequencies, 0..1
  const double a = std::log2(hz / 620) / .75, b = std::log2(hz / 2500) / .5, s = std::log2(hz / 7000) / .6;
  return clampd(.12 + .8 * std::exp(-a * a) + .5 * std::exp(-b * b) + .22 * std::exp(-s * s), 0, 1);
}

// The effect pictures' colours beside the device's own, in one place (fx_pics.cpp, fx_pics2.cpp), so that a theme can
// take them over later: a second and a third grab point, a tone line, the bands of a split spectrum.
namespace fxc {
constexpr SkColor kAmber = 0xffffb454, kSoft = 0xff8fb4ff, kTone = 0xff3ecf8e;
constexpr SkColor kBand[3] = {0xffff7b6b, 0xfff5c84c, 0xff4cc9f0};
}  // namespace fxc

}  // namespace fn::dev::pic
