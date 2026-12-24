// Small labels that are drawn, not laid out (Ilja, 24 Dec 2026, his pick LB1: labels without capitals). One capital first
// letter and semibold; an abbreviation or a unit inside a name stays as it is written (LUFS, MIDI, dB, Hz).
// A label keeps the room its capitals had: with `room` a longer one is set smaller, never wider.
#pragma once
#include <algorithm>
#include <string>

#include "core/safe_text.h"
#include "core/text.h"
#include "core/ui/view.h"

namespace fn::ui {
inline std::string labelCase(std::string s) {
  if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
  return s;
}
// the font a label of this size is set in, so that it fits `room` (0 = no limit)
inline SkFont labelFont(const TextKit& t, const std::string& s, float size, float room = 0) {
  SkFont f = t.inter(600, size);
  if (room > 0)
    if (const float w = utf8::width(f, s); w > room) f.setSize(std::max(7.f, size * room / w));
  return f;
}
// draws it on the baseline at (px, py); returns its width
inline float labelAt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, float room = 0) {
  const SkFont f = labelFont(x.text, s, size, room);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  utf8::draw(c, s, px, py, f, p);
  return utf8::width(f, s);
}
}  // namespace fn::ui
