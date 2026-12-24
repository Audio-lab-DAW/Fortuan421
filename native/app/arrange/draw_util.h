// Fortuan Native (task NUI stage 6/7): small drawing helpers the arrangement's files share.
#pragma once
#include <cmath>
#include <cstdio>
#include <string>

#include "core/ui/view.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {
inline SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
// an automation line: always one device pixel, no halo. Its level parts and its steps go on whole pixels, or they would be
// smeared over two; slopes and bends stay as they are. The path holds straight pieces only.
inline void hairPath(SkCanvas* c, const SkPath& p, SkColor col, int px = 1) {  // px: its width in device pixels
  static thread_local std::vector<SkPoint> was, to;
  was.resize((size_t)p.countPoints());
  if (was.size() < 2) return;
  p.getPoints({was.data(), was.size()});
  to = was;
  const SkMatrix m = c->getLocalToDeviceAs3x3();
  const float kx = m.getScaleX(), ky = m.getScaleY(), tx = m.getTranslateX(), ty = m.getTranslateY();
  const float mid = px % 2 ? 0.5f : 0.f;  // an even width lies on a pixel edge
  if (kx > 0 && ky > 0)
    for (size_t i = 0; i + 1 < was.size(); ++i) {
      if (std::fabs(was[i].fY - was[i + 1].fY) * ky < 0.01f) to[i].fY = to[i + 1].fY = (std::floor(was[i].fY * ky + ty) + mid - ty) / ky;
      if (std::fabs(was[i].fX - was[i + 1].fX) * kx < 0.01f) to[i].fX = to[i + 1].fX = (std::floor(was[i].fX * kx + tx) + mid - tx) / kx;
    }
  SkPaint q;
  q.setColor(col);
  q.setStroke(true);
  q.setStrokeWidth(px > 1 && kx > 0 ? px / kx : 0);
  q.setAntiAlias(true);
  c->drawPath(SkPath::Polygon({to.data(), to.size()}, false), q);
}
inline SkPaint lineP(SkColor c, float w = 1) { SkPaint p; p.setColor(c); p.setStroke(true); p.setStrokeWidth(w); p.setAntiAlias(false); return p; }

inline void textAt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool mono = false, bool bold = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  utf8::draw(c, s, px, py, f, fillP(col));
}
inline float textW(const Ctx& x, const std::string& s, float size, bool mono = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  return utf8::width(f, s);
}
// what to do first in an empty place: one quiet line, its middle at (px, py); left away where it does not fit
inline bool emptyLine(SkCanvas* c, const Ctx& x, const std::string& s, const SkRect& room, float py) {
  const float w = textW(x, s, 13);
  if (w > room.width() - 24 || py - 14 < room.top() || py + 8 > room.bottom()) return false;
  textAt(c, x, s, std::round(room.centerX() - w / 2), std::round(py), 13, x.th.lk ? x.th.lkRulerTxt : x.th.mut);
  return true;
}
// the shade over what is not the song (before its start, after its end); paper needs far less of it than a dark ground
inline SkColor veilC(float alpha) { return SkColorSetARGB((U8CPU)(pageTheme().light ? alpha * 0.32f : alpha), 0, 0, 0); }
// the Map: its sunk ground and the line between two of its pictures
inline SkColor mapGround(const Theme& th) { return th.flat ? th.display : pageC(0xff0c0e10); }
inline SkColor mapLine(const Theme& th) { return th.flat ? th.line : pageC(0xff1d2024); }
// the beat step between drawn lines so they stay at least minPx apart (16ths, beats, bars, 2/4/8/16... bars)
inline double gridStep(double ppb, double minPx) {
  for (double s : {0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, 128.0, 256.0})
    if (s * ppb >= minPx) return s;
  return 512;
}
inline std::string fmtBpm(double b) { char t[32]; std::snprintf(t, sizeof t, "%.2f", b); return t; }
}  // namespace fn::ui
