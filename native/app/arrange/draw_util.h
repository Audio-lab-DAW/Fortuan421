// Fortuan Native (task NUI stage 6/7): small drawing helpers the arrangement's files share.
#pragma once
#include <cstdio>
#include <string>

#include "core/ui/view.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {
inline SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
inline SkPaint lineP(SkColor c, float w = 1) { SkPaint p; p.setColor(c); p.setStroke(true); p.setStrokeWidth(w); p.setAntiAlias(false); return p; }

inline void textAt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool mono = false, bool bold = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  c->drawSimpleText(s.data(), s.size(), SkTextEncoding::kUTF8, px, py, f, fillP(col));
}
void linkMark(SkCanvas* c, float x, float y, float right);  // the chain of a linked clip, 13 x 10 (link_mark.cpp); nothing when it does not fit
inline float textW(const Ctx& x, const std::string& s, float size, bool mono = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  return f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8);
}
// the beat step between drawn lines so they stay at least minPx apart (16ths, beats, bars, 2/4/8/16... bars)
inline double gridStep(double ppb, double minPx) {
  for (double s : {0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, 128.0, 256.0})
    if (s * ppb >= minPx) return s;
  return 512;
}
inline std::string fmtBpm(double b) { char t[32]; std::snprintf(t, sizeof t, "%.2f", b); return t; }
}  // namespace fn::ui
