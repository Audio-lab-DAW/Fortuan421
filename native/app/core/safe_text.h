// Fortuan Native: text that is drawn or measured straight with an SkFont (no paragraph), and cutting names.
//
// Skia on the Mac ends the app when it is given text that is not whole UTF-8 (1.821: a track called "Riff 169
// (bounced) · Other", cut one byte at a time to fit its row, left half of the "·"). Linux and Windows do not. So:
//   - cut a name with cut() or pop(), never with substr() or pop_back(): they keep characters whole;
//   - draw and measure with draw() and width(), never with SkCanvas/SkFont directly: they repair broken text first and
//     count it, and the tests check that count is 0.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkTypeface.h"

namespace fn::utf8 {
// how long the character at i is, 0 when the bytes there are not a whole one
inline size_t charLen(std::string_view s, size_t i) {
  const auto b = [&](size_t k) { return k < s.size() ? (unsigned char)s[k] : 0u; };
  const unsigned a = b(i), n = b(i + 1);
  const size_t len = a < 0x80 ? 1 : a >= 0xC2 && a <= 0xDF ? 2 : (a & 0xF0) == 0xE0 ? 3 : a >= 0xF0 && a <= 0xF4 ? 4 : 0;
  for (size_t k = 1; k < len; ++k)
    if ((b(i + k) & 0xC0) != 0x80) return 0;
  // too long a spelling, half of a UTF-16 pair, above the last character
  if ((a == 0xE0 && n < 0xA0) || (a == 0xED && n > 0x9F) || (a == 0xF0 && n < 0x90) || (a == 0xF4 && n > 0x8F)) return 0;
  return len;
}
inline bool valid(std::string_view s) {
  for (size_t i = 0; i < s.size();) {
    const size_t n = charLen(s, i);
    if (!n) return false;
    i += n;
  }
  return true;
}
// every broken byte becomes the replacement sign
inline std::string fix(std::string_view s) {
  std::string o;
  for (size_t i = 0; i < s.size();) {
    const size_t n = charLen(s, i);
    if (n) o.append(s.substr(i, n)); else o += "\xEF\xBF\xBD";
    i += n ? n : 1;
  }
  return o;
}
// broken texts that reached draw() or width() so far
inline std::atomic<int>& broken() { static std::atomic<int> n{0}; return n; }

// the first maxBytes bytes at most, in whole characters
inline std::string cut(const std::string& s, size_t maxBytes) {
  if (s.size() <= maxBytes) return s;
  size_t k = maxBytes;
  while (k > 0 && ((unsigned char)s[k] & 0xC0) == 0x80) --k;
  return s.substr(0, k);
}
// takes the last character off
inline void pop(std::string& s) {
  while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();
  if (!s.empty()) s.pop_back();
}

// ---- the number font
// Values and read-outs were set in a typewriter face until 24 Dec 2026; Ilja's pick NU1 sets them in the text typeface.
// TextKit::mono() is that typeface under an id of its own (numberFace), and width() and draw() give a text in it what
// the typewriter face gave a number by itself: every digit stands in a cell of one width, the widest digit's, so a number
// that runs does not shake and numbers under each other line up. Spaces before the first sign (a number filled up to a
// width) are such cells too. Every other sign keeps its own width. The callers did not change.
// Cost: the glyphs and their widths are asked once per text, as SkCanvas::drawSimpleText does itself, and the text is
// drawn in one call; the digits' glyphs and cell are kept for the last fonts used.
inline std::atomic<uint32_t>& numberFace() { static std::atomic<uint32_t> id{0}; return id; }  // the typeface's id, 0 = none
inline bool numberFont(const SkFont& f) {
  const uint32_t id = numberFace().load(std::memory_order_relaxed);
  return id && f.getTypeface() && f.getTypeface()->uniqueID() == id;
}
namespace detail {
struct Digits { uint32_t face = 0; float size = -1, scaleX = 0; SkGlyphID digit[10] = {}, space = 0; float cell = 0; };
inline const Digits& digitsOf(const SkFont& f) {
  thread_local Digits kept[8];
  thread_local unsigned next = 0;
  const uint32_t face = f.getTypeface() ? f.getTypeface()->uniqueID() : 0;
  for (const Digits& d : kept) if (d.face == face && d.size == f.getSize() && d.scaleX == f.getScaleX()) return d;
  Digits& d = kept[next++ % 8];
  d.face = face; d.size = f.getSize(); d.scaleX = f.getScaleX();
  SkGlyphID g[11] = {};
  f.textToGlyphs("0123456789 ", 11, SkTextEncoding::kUTF8, {g, 11});
  float w[10] = {};
  f.getWidths({g, 10}, {w, 10});
  std::copy(g, g + 10, d.digit);
  d.space = g[10];
  d.cell = *std::max_element(w, w + 10);
  return d;
}
// lays a whole text out in the number font: its glyphs and where each one begins; returns the text's width
struct NumberRun {
  static constexpr int kOwn = 64;  // longer texts take memory of their own (rare: read-outs are short)
  SkGlyphID ownG[kOwn];
  SkPoint ownAt[kOwn];
  std::vector<SkGlyphID> moreG;
  std::vector<SkPoint> moreAt;
  SkGlyphID* g = ownG;
  SkPoint* at = ownAt;
  int n = 0;
  float width = 0;
  NumberRun(const SkFont& f, std::string_view s) {
    if (s.size() > (size_t)kOwn) { moreG.resize(s.size()); moreAt.resize(s.size()); g = moreG.data(); at = moreAt.data(); }
    n = (int)f.textToGlyphs(s.data(), s.size(), SkTextEncoding::kUTF8, {g, s.size()});
    float ownW[kOwn];
    std::vector<float> moreW;
    float* w = ownW;
    if (n > kOwn) { moreW.resize((size_t)n); w = moreW.data(); }
    f.getWidths({g, (size_t)n}, {w, (size_t)n});
    const Digits& d = digitsOf(f);
    bool lead = true;
    for (int i = 0; i < n; ++i) {
      const bool digit = std::find(d.digit, d.digit + 10, g[i]) != d.digit + 10;
      const bool cell = digit || (lead && g[i] == d.space);
      at[i] = {width + (digit ? (d.cell - w[i]) / 2 : 0), 0};
      width += cell ? d.cell : w[i];
      lead = lead && g[i] == d.space;
    }
  }
};
}  // namespace detail

inline float width(const SkFont& f, std::string_view s) {
  if (!valid(s)) {
    ++broken();
    const std::string t = fix(s);
    return numberFont(f) ? detail::NumberRun(f, t).width : f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8);
  }
  return numberFont(f) ? detail::NumberRun(f, s).width : f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8);
}
inline void draw(SkCanvas* c, std::string_view s, float x, float y, const SkFont& f, const SkPaint& p) {
  std::string t;
  if (!valid(s)) { ++broken(); t = fix(s); s = t; }
  if (numberFont(f)) {
    const detail::NumberRun r(f, s);
    if (r.n > 0) c->drawGlyphs({r.g, (size_t)r.n}, {r.at, (size_t)r.n}, {x, y}, f, p);
    return;
  }
  c->drawSimpleText(s.data(), s.size(), SkTextEncoding::kUTF8, x, y, f, p);
}

// Numbers that count (a clock, a tempo, a position) in the text typeface: every digit and every space stands in a cell
// of one width, the widest digit's, so a number that runs does not shake. Other signs keep their own width.
inline float digitCell(const SkFont& f) {
  float w = 0;
  for (char d = '0'; d <= '9'; ++d) w = std::max(w, f.measureText(&d, 1, SkTextEncoding::kUTF8));
  return w;
}
inline float digitsWidth(const SkFont& f, std::string_view s) {
  const float cell = digitCell(f);
  float w = 0;
  for (char ch : s) w += (ch >= '0' && ch <= '9') || ch == ' ' ? cell : f.measureText(&ch, 1, SkTextEncoding::kUTF8);
  return w;
}
inline void drawDigits(SkCanvas* c, std::string_view s, float x, float y, const SkFont& f, const SkPaint& p) {
  const float cell = digitCell(f);
  for (char ch : s) {
    if (ch == ' ') { x += cell; continue; }
    const float w = f.measureText(&ch, 1, SkTextEncoding::kUTF8);
    const bool digit = ch >= '0' && ch <= '9';
    c->drawSimpleText(&ch, 1, SkTextEncoding::kUTF8, digit ? x + (cell - w) / 2 : x, y, f, p);
    x += digit ? cell : w;
  }
}
}  // namespace fn::utf8
