// What the Mixer's channels are drawn with (mixer.cpp, levels.cpp): text without paragraphs, wells, flat buttons, numbers.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "arrange/loudness.h"
#include "core/safe_text.h"
#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "mixer/mixer.h"
#include "yoga/Yoga.h"

namespace fn::ui::strip {

inline constexpr SkColor kWellBlack = 0xff0a0b0e;

inline SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
inline SkPaint strokeP(SkColor c, float w = 1) { SkPaint p; p.setColor(c); p.setStroke(true); p.setStrokeWidth(w); p.setAntiAlias(true); return p; }

// text without paragraphs (strips repaint often): left / centre, clipped to maxW with an ellipsis
inline void drawTxt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, float maxW = 1e9f,
          bool centre = false, bool mono = false, bool bold = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  std::string t = s;
  float w = utf8::width(f, t);
  if (w > maxW) {
    while (!t.empty() && w > maxW) {
      utf8::pop(t);
      std::string e = t + "…";
      w = utf8::width(f, e);
    }
    t += "…";
  }
  if (centre) px -= w / 2;
  utf8::draw(c, t, px, py, f, fillP(col));
}

inline void placeAt(View* v, const SkRect& r) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, r.left());
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, r.top());
  v->width(std::max(0.f, r.width())).height(std::max(0.f, r.height()));
}
inline float txtW(const Ctx& x, const std::string& s, float size, bool bold = false, bool mono = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  return utf8::width(f, s);
}

// the web Mixer's dark rounded buttons (M / S, the Master's tools); on = lit
inline void flatBtn(Lit& lit, SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& label, bool on, SkColor onCol, SkColor onInk) {
  const Theme& th = x.th;
  lit.button(r, {.on = on, .onColor = onCol, .radius = 3});
  drawTxt(c, x, label, r.centerX(), r.centerY() + 3.6f, 10, on ? onInk : th.btnInk, r.width() - 2, true, false, true);
}

inline const LoudTarget& targetOf(const MixerOpts& o) {
  for (const LoudTarget& t : loudTargets()) if (o.loudTarget == t.id) return t;
  return loudTargets()[0];
}
inline std::string signedText(float v, bool on, int decimals = 1) {
  if (!on) return "–";
  char b[16];
  std::snprintf(b, sizeof b, "%+.*f", decimals, v);
  return b;
}
inline std::string peakText(float v) {  // "+1.2", "-6.0", or a dash before anything was heard
  if (v <= 3.2e-5f) return "–";
  char b[16];
  std::snprintf(b, sizeof b, "%+.1f", 20 * std::log10(v));
  return b[0] == '+' && v <= 1 ? b + 1 : b;
}
// a level (linear) as a height of the meters: -60 dB at the bottom, +6 dB at the top
inline float levelPos(float v) { return v <= 1e-6f ? 0 : std::clamp((20 * std::log10(v) + 60) / 66, 0.f, 1.f); }

}  // namespace fn::ui::strip
